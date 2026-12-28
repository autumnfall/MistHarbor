#include "app.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>
using namespace mh;

namespace {
Game launch(int who=Gunner,int supply=NoSupply,int style=0,int difficulty=Calm,
            unsigned rules=NavProfile) {
    Game g;
    auto& m=g.meta;
    m.voyages=m.wins=1;m.flags=8;
    m.station=2;
    if(style) {
        int id=classId(who,style-1);
        m.marks[id]=syllabus[id].marks;
        m.light=syllabus[id].fee;
        assert(m.study(id));
    }
    g.run.begin(975831u,who,m,difficulty,supply,rules);
    assert(check(g));
    return g;
}
Path line(Run& r,const char* str,bool cast=false) {
    for(auto& t:r.board)t={Fix,0};
    Path p;p.cast=cast;
    for(int n=0;str[n];++n) {
        const int i=n/N*N+(n/N%2?N-1-n%N:n%N);
        const char s=str[n];
        r.board[i]={s=='p'?Shot:s=='w'?Ward:s=='g'?Coin:s=='c'?Crab:Fix,s=='c'?6:0};
        p.cell[p.len++]=i;
    }
    return p;
}
void save(const Game& g,int version=7) {
    unsigned char buf[SaveSize],again[SaveSize];Game copy;
    if(!check(g))std::fprintf(stderr,"bad checkpoint v%d day%d stage%d who%d style%d hp%d foe%d flags%u practiced%u credited%u buoy%d\n",version,g.run.day,int(g.run.stage),g.run.captain,g.run.course,g.run.hp,g.run.enemy,g.run.magic,g.run.practiced,g.run.credited,g.run.buoySpent);
    assert(check(g) && encode(g,buf,SaveSize) && buf[4]==version);
    assert(decode(copy,buf,SaveSize) && !std::memcmp(&g,&copy,sizeof g));
    assert(encode(copy,again,SaveSize) && !std::memcmp(buf,again,SaveSize));
    buf[4]=version==7?6:7;
    assert(!decode(copy,buf,SaveSize));
    buf[4]=version;
    buf[16+60+offsetof(Run,course)]^=1;
    assert(!decode(copy,buf,SaveSize));
}
Forecast apply(Game& g,const Path& p) {
    const auto original=g;
    Report a,b;
    const auto expected=g.run.preview(p,&a);
    assert(!std::memcmp(&original,&g,sizeof g));
    Forecast f;
    assert(g.run.resolve(p,g.meta,f,&b) && f.valid());
    assert(!std::memcmp(&expected,&f,sizeof f) && !std::memcmp(&a,&b,sizeof a));
    const int value[]={f.hit,f.counter,f.shield,f.hurt,f.heal,f.coinDelta,f.nextMana-original.run.mana};
    for(int k=0;k<Report::Metrics;++k) {
        int sum=0;
        for(int j=0;j<Report::Sources;++j) {
            int term=b.amount[k][j];
            if(term)assert(*b.label(j,g.run.captain));
            sum+=term;
        }
        assert(sum==value[k]);
    }
    assert(check(g));
    return f;
}
void provisionsTest() {
    for(int old:{0,1})for(int supply=0;supply<=RepairKit;++supply) {
        Game g=launch(Corsair,supply,0,High,old?ManaRules|LinkRules:NavProfile);
        g.audio=3;
        auto& r=g.run;
        assert(r.gold==4+5*(supply==AdvancePay));
        r.enter(0);
        assert(r.shuffle==1+(old && supply==FreshDeck) && r.mana==0);
        save(g,old?6:7);
        r.triggers=0;r.day=Leg-1;r.hp=14;r.arrive();
        assert(r.hp==14+5*(old && supply==RepairKit));
        save(g,old?6:7);
    }
    auto g=launch(Gunner,FreshDeck);
    auto& r=g.run;
    r.add(Purser);r.gold=20;
    for(int day=0;day<Stops;++day) {
        r.day=day;
        for(int i=0;i<r.lanes();++i) {
            auto copy=g;auto& b=copy.run;
            const int n=r.route[day][i];
            if(!battleNode(n))continue;
            const bool ready=b.atGate() || (n==Elite && !b.elitesCleared());
            b.enter(i);
            assert(b.mana==2+FlaskMana*ready && b.openingMana()==b.mana);
            save(copy);
            if(n==Elite)r.choice[day]=i;
        }
    }
    auto floatGame=launch(Warden,RepairKit);
    auto& b=floatGame.run;
    b.enter(0);b.life=b.maxLife=150;
    b.hp=20;
    auto f=apply(floatGame,line(b,"ggg"));
    assert(f.incoming==8 && !f.blocked && f.hurt==4 && b.hp==16 && f.buoy==4);
    assert(b.buoyLeft()==FloatCapacity-4 && !f.fullBlock && !f.counter);
    save(floatGame);
    b.round=0;b.hp=1;
    f=apply(floatGame,line(b,"www"));
    assert(f.buoy==2 && f.hurt==0 && !f.fullBlock && b.hp==1 && f.blocked==6 && f.counter==3);
    b.round=0;b.hp=17;
    f=apply(floatGame,line(b,"rrr"));
    assert(f.heal==6 && f.buoy==1 && f.hurt==7 && b.hp==16);
    b.triggers=0;b.day=Leg-1;b.arrive();
    assert(b.buoySpent==7 && b.hp==16 && b.sail(floatGame.meta) && b.buoyLeft()==FloatCapacity);
    save(floatGame);
    b.enter(0);b.round=0;b.hp=1;b.enemy=0;b.life=b.maxLife=150;b.add(Bell);
    f=apply(floatGame,line(b,"ggg"));
    assert(f.buoy==8 && b.hp==1 && !f.rescued && !b.aid);
    b.round=0;f=apply(floatGame,line(b,"ggg"));
    assert(f.rescued && b.hp==10 && b.aid && !b.buoyLeft());
    std::puts("PASS v6 provisions and v7 coins, flask openings, partial float usage, repair, bell and sea reset");
}
void subjectsTest() {
    const char* lines[Studies]={"ppppp","pppcwww","ppp","wwww","pppcwww","rrr","pppcggg","gggg","ggg"};
    for(int id=0;id<Studies;++id) {
        int who=id/Courses,slot=id%Courses;
        const auto& subject=syllabus[id];
        auto g=launch(who);auto& r=g.run;auto& m=g.meta;
        m.light=500;
        assert(!m.study(id));
        m.marks[id]=subject.marks;
        m.light=subject.fee-1;
        assert(!m.eligible(id) && !m.study(id));
        ++m.light;
        assert(m.study(id) && m.knows(id) && !m.light && m.completed()==1 && r.course==0);
        r.begin(77,who,m,Calm,NoSupply,NavProfile);
        assert(r.activeCourse()==id && m.study(id) && !m.selected[who] && r.activeCourse()==id);
        save(g);
        assert(m.study(id) && m.selected[who]==slot+1 && !m.light);
        r.enter(0);r.life=r.maxLife=250;r.hp=24;r.mana=id==DoubleShot?3:0;
        const bool cast=id==DoubleShot || id==Feint;
        auto p=line(r,lines[id],cast);
        auto base=r;base.course=0;
        auto old=base.preview(p);
        auto f=apply(g,p);
        assert(f.skill && (r.practiced&(1u<<slot)));
        if(id==LongGun || id==BlackFlag)assert(f.hit==old.hit+4);
        if(id==Grapple || id==Lifeboat || id==GoldSail)assert(f.shield==old.shield+4);
        if(id==DoubleShot)assert(f.refund==3 && f.nextMana==3);
        if(id==SpikedShield)assert(f.counter==old.counter+6);
        if(id==ShieldRam)assert(f.hit==old.hit+7);
        if(id==Feint)assert(f.hit==old.hit+3 && f.incoming==old.incoming-3 && f.stolenAttack==7);
        save(g);
        r.round=0;r.hp=24;r.mana=id==DoubleShot?3:0;
        assert(!apply(g,line(r,lines[id],cast)).skill);
        r.life=1;
        apply(g,line(r,"ppp"));
        assert(r.stage==Prize && !r.practiced && (r.credited&(1u<<slot)));
        save(g);
    }
    std::puts("PASS all nine captain tactics, lamp spending, switching, once-per-fight triggers and exact reports");
}
void marksTest() {
    Game g=launch();auto& r=g.run;auto& m=g.meta;
    for(int sea=0;sea<2;++sea) {
        r.day=sea*Leg;
        for(int n=0;n<2;++n) {
            int lane=0;
            while(lane<r.lanes() && !battleNode(r.route[r.day][lane]))++lane;
            assert(lane<r.lanes());
            r.enter(lane);r.life=r.maxLife=100;
            auto p=line(r,"ppppp");
            for(int i=0;i<10;++i)assert(r.preview(p).practiced==1 && !r.practiced);
            apply(g,p);assert(r.practiced==1);
            save(g);
            if(!n) {
                auto lost=g;
                assert(lost.meta.marks[LongGun]==sea);
                lost.run.finish(lost.meta,false);
                assert(!lost.run.practiced && lost.meta.marks[LongGun]==sea);
                save(lost);
            }
            r.life=1;
            apply(g,line(r,"ppp"));
            assert(r.stage==Prize && m.marks[LongGun]==sea+1);
            assert(r.pick(0,m));
            save(g);
        }
        r.day=(sea+1)*Leg-1;r.arrive();
        assert(r.credited && r.sail(m) && !r.credited);
    }
    const int id=LongGun;
    m.light=100;assert(m.study(id));
    save(g);
    auto bad=g;bad.meta.selected[1]=1;assert(!check(bad));
    bad=g;bad.meta.marks[id]=1;assert(!check(bad));
    bad=g;bad.meta.marks[id]=99;assert(!check(bad));
    bad=g;bad.meta.learned|=1u<<Studies;assert(!check(bad));
    bad=g;bad.run.practiced=1;assert(!check(bad));
    bad=g;bad.run.credited=8;assert(!check(bad));
    bad=g;bad.run.course=2;assert(!check(bad));
    bad=g;bad.run.buoySpent=1;assert(!check(bad));
    bad=g;bad.run.supply=RepairKit;bad.run.buoySpent=FloatCapacity+1;assert(!check(bad));
    bad=g;bad.run.magic=NavRules|ManaRules;assert(!check(bad));
    auto old=launch(Gunner,RepairKit,0,BlackTide,ManaRules|LinkRules);
    old.audio=3;old.run.enter(0);save(old,6);
    const auto keep=old.run;
    old.meta=m;save(old);
    assert(!std::memcmp(&old.run,&keep,sizeof keep) && !old.run.navRules() && !old.run.buoyLeft());
    std::puts("PASS victory-only marks, unique per sea, persistent unlocks, rejected v7 corruption and in-flight v6");
}
void wavesTest() {
    int count=0;
    for(int hard:{Calm,High,BlackTide})for(int sea=0;sea<3;++sea)for(int clears=0;clears<=5;++clears) {
        auto g=launch(Gunner,FreshDeck,0,hard);
        auto& r=g.run;
        int chosen=0;
        for(int d=sea*Leg;d<(sea+1)*Leg-1;++d) {
            r.day=d;
            for(int i=0;i<r.lanes();++i) {
                if(!battleNode(r.route[d][i]))continue;
                int strength[3]={};
                for(int j=0;j<3;++j)strength[j]=r.openingAttack(i,j);
                int hp=r.encounterLife(i);
                auto candidate=g;
                auto& a=candidate.run;
                a.enter(i);
                assert(a.maxLife==hp && a.flood()==0);
                for(int j=0;j<3;++j){a.round=j;assert(a.damage()==strength[j]);}
                a.round=0;
                save(candidate);
                ++count;
            }
            for(int i=0;i<r.lanes();++i)if(r.route[d][i]==Elite)
                r.choice[d]=chosen++<clears?i:(i+1)%r.lanes();
        }
        r.day=(sea+1)*Leg-1;
        assert(r.elitesCleared()==clears);
        const int before=r.openingAttack(0,0);
        const int pursuit=hard==BlackTide && sea==2?hi(0,clears-2):0;
        assert(r.pursuit()==pursuit);
        const int bonus=hard==BlackTide?hi(0,2-clears)*2+pursuit:0;
        assert(r.bossBoost()==bonus);
        r.enter(0);
        assert(before==r.damage() && r.mana==FlaskMana);
        const int pulse=hard && sea?(hard==BlackTide?10:8):0;
        assert(r.flood()==pulse);
        if(!pulse)continue;
        assert(r.responsePiece()==Coin && r.responseLength()==3 && r.links({}).count>=2);
        save(g);
        for(int mode=0;mode<3;++mode) {
            auto test=g;auto& a=test.run;
            auto p=line(a,mode==1?"ggg":"ppp",mode==2);
            auto next=a.nextHit();
            auto f=apply(test,p);
            assert(f.surgeCut==(mode?pulse:0) && f.incoming==before-f.surgeCut);
            if(f.hull)assert(a.damage()==next.attack && !a.flood());
        }
        r.round=2;r.life=r.maxLife;
        auto next=r.nextHit();
        r.round=3;
        assert(next.attack==r.damage() && r.flood()==pulse);
        for(int j=0;j<12;++j) {
            r.shuffle=1;
            assert(r.mix() && r.links({}).count>=2);
            save(g);
        }
    }
    std::printf("PASS %d v7 lane previews, escalation, interruptible swell, next-hit forecast and shuffle\n",count);
}
void academyUI() {
    for(int h:{0,592,840}) {
        App a;a.resize(h);auto& m=a.game.meta;
        m.light=100;m.station=2;
        assert(a.act(Op::Port) && a.act(Op::Next) && a.act(Op::Academy));
        assert(a.page==Page::Academy && a.act(Op::Topic,2) && !a.act(Op::Learn) && m.light==100);
        a.key(Key::B);assert(a.page==Page::Port && a.sheet==1);
        assert(a.act(Op::Back) && a.act(Op::Start) && a.act(Op::Choose,Warden) && a.act(Op::Academy));
        assert(a.sheet==Warden);
        a.key(Key::Right);assert(a.sheet==Corsair);
        a.key(Key::Left);assert(a.sheet==Warden);
        m.marks[ShieldRam]=syllabus[ShieldRam].marks;
        auto tap=[&](Op op,int i=0) {
            auto list=a.buttons();
            int index=list.find(op,i);
            assert(index>=0 && list.items[index].enabled);
            auto box=list.items[index].rect;
            for(auto phase:{Touch::Down,Touch::Up})a.touch(phase,box.cx(),box.cy()+a.layout.offset());
        };
        tap(Op::Topic,1);assert(m.light==100 && a.topicId()==ShieldRam);
        tap(Op::Learn);
        assert(m.selected[Warden]==2 && m.light==100-syllabus[ShieldRam].fee && a.dirty);
        tap(Op::Back);assert(a.who==Warden && a.page==Page::Select);
        tap(Op::Depart);tap(Op::Academy);tap(Op::Back);
        assert(a.page==Page::Supplies);
        tap(Op::Pack,RepairKit);
        auto& r=a.game.run;
        assert(r.course==2 && r.buoyLeft()==ImprovedFloat && r.stage==Chart);
        auto original=r;
        tap(Op::Menu);tap(Op::Home);tap(Op::Port);tap(Op::Academy);
        assert(a.sheet==Warden && a.topicId()==ShieldRam);
        tap(Op::Learn);
        assert(!m.selected[Warden] && !std::memcmp(&original,&r,sizeof r));
        save(a.game,12);
    }
    std::puts("PASS Academy on both screens, controller, touch, purchases, ship selection and loadout snapshot");
}
}
int main() {
    provisionsTest();subjectsTest();marksTest();wavesTest();academyUI();
}
