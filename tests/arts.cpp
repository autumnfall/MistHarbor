#include "app.hpp"
#include "task_fixture.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>
using namespace mh;

namespace {
void restore(Game& g,int format=13) {
    unsigned char save[SaveSize],copy[SaveSize];
    Game after{};
    assert(check(g) && encode(g,save,SaveSize) && save[4]==format);
    if(format==13)assert(save[8]+256*save[9]==2024);
    if(format==12)assert(save[8]+256*save[9]==2015);
    assert(decode(after,save,SaveSize) && !std::memcmp(&g,&after,sizeof g));
    assert(encode(after,copy,SaveSize) && !std::memcmp(save,copy,sizeof save));
    g=after;
}
Game previous(const char* name) {
    unsigned char data[SaveSize],copy[SaveSize];
    char path[128];
    std::snprintf(path,sizeof path,"tests/fixtures/v12-%s.bin",name);
    auto file=std::fopen(path,"rb");
    assert(file && std::fread(data,1,SaveSize,file)==SaveSize && std::fgetc(file)==EOF);
    std::fclose(file);
    Game g{};
    assert(data[4]==12 && decode(g,data,SaveSize));
    assert(!g.run.artRules() && !g.run.form && !g.meta.hasArts());
    assert(encode(g,copy,SaveSize) && !std::memcmp(data,copy,SaveSize));
    return g;
}
void legacy() {
    for(auto name:{"career","mission","ambush","held","spent","flag","powder","debit","commission","claim"}) {
        auto g=previous(name);
        restore(g,12);
        char csv[CsvCapacity];
        assert(g.csv(csv,sizeof csv)>0 && !std::strstr(csv,"主动技能"));
        const int hero=g.run.captain;
        auto old=g.run;
        g.meta.mastery[hero]=2;g.meta.light=ArtPrice;
        assert(g.meta.train(hero,2));
        restore(g);
        assert(!std::memcmp(&old,&g.run,sizeof old));
        assert(g.csv(csv,sizeof csv)>0 && std::strstr(csv,"主动技能") && !std::strstr(csv,ability(hero,2).name));
    }
    for(bool cast:{false,true}) {
        auto g=previous("ambush");
        auto expected=previous(cast?"spent":"held");
        Path path;path.cast=cast;Forecast f{};
        for(int j:{6,7,8})assert(g.run.push(path,j)==None);
        assert(g.run.resolve(path,g.meta,f));
        assert(!std::memcmp(&g,&expected,sizeof g));
        restore(g,12);
    }
    std::puts("PASS ten synthetic v12 files, byte-exact mid-raid actions and a v13 harbor with an unchanged v12 voyage");
}
void unlocks() {
    Game g;
    auto& m=g.meta;
    m.light=6*ArtPrice;
    for(int hero=0;hero<3;++hero) {
        assert(m.knowsArt(hero,0) && !m.train(hero,0));
        for(int level=0;level<2;++level) {
            m.mastery[hero]=level;
            for(int s:{1,2})assert(!m.train(hero,s) && !m.equip(hero,s));
        }
        m.mastery[hero]=2;
        for(int s:{1,2}) {
            const int bank=m.light;
            m.light=ArtPrice-1;
            assert(!m.train(hero,s) && m.light==ArtPrice-1);
            m.light=bank;
            assert(m.train(hero,s) && m.forms[hero]==s && m.knowsArt(hero,s));
            assert(!m.train(hero,s) && !m.equip(hero,s) && m.light==bank-ArtPrice);
            restore(g);
            assert(m.equip(hero,0) && m.equip(hero,s) && m.light==bank-ArtPrice);
        }
    }
    assert(m.trained==63 && !m.light);
    for(int j:{-1,3,7,129}) {
        assert(!m.equip(j,0) && !m.knowsArt(j,1) && !m.train(j,1));
        assert(!m.equip(0,j) && !m.knowsArt(0,j) && !m.train(0,j));
    }
    for(int j=0;j<44;++j) {
        const int hero=j%3,form=j/3%3;
        if(m.forms[hero]!=form)assert(m.equip(hero,form));
        g.run.begin(1300+j,hero,m,Calm);
        assert(g.run.artRules() && g.run.form==form && g.run.detail.edition==ArtEdition);
        assert(m.equip(hero,(form+1)%3));
        restore(g);
        assert(g.run.form==form && g.entry(0).form==unsigned(form));
        g.run.finish(m,false);
        restore(g);
        for(int i=0;i<m.recorded();++i) {
            const int turn=j-i;
            assert(g.entry(i).captain==turn%3 && g.entry(i).form==unsigned(turn/3%3));
        }
        assert(m.career().total()==j+1);
    }
    char csv[CsvCapacity];
    assert(g.csv(csv,sizeof csv)>0 && std::strstr(csv,",主动技能\r\n"));
    for(auto& skill:abilities)assert(std::strstr(csv,skill.name));
    std::puts("PASS six one-time unlocks, free switching, per-run snapshots, 44 settlements and all nine skill names in CSV");
}
Game arena(int hero,int form,int mana=0,int course=0) {
    Game g;
    auto& m=g.meta;auto& r=g.run;
    m.light=600;m.mastery[hero]=2;
    if(form)assert(m.train(hero,form));
    if(course) {
        const int id=classId(hero,course-1);
        m.marks[id]=syllabus[id].marks;
        assert(m.study(id));
    }
    r.begin(3823,hero,m,Calm);
    r.day=20;r.enter(0);
    assert(r.stage==Fight && r.artRules());
    r.enemy=0;r.life=r.maxLife=240;r.gold=25;r.mana=mana;
    r.triggers=ReefRules|TideRules;
    assert(check(g));
    return g;
}
Path paint(Run& r,const char* tiles,bool armed=true) {
    for(auto& t:r.board)t={Fix,0};
    Path p;p.cast=armed;
    for(int i=0;tiles[i];++i) {
        int j=i/N*N+(i/N%2?N-1-i%N:i%N);
        char c=tiles[i];
        r.board[j]={c=='p'?Shot:c=='w'?Ward:c=='g'?Coin:c=='c'?Crab:Fix,c=='c'?6:0};
        assert(r.push(p,j)==None);
    }
    return p;
}
Forecast play(Game& g,const Path& p) {
    auto& r=g.run;
    const auto before=g;
    Report report{},after{};
    auto f=r.preview(p,&report);
    assert(f.valid() && !std::memcmp(&g,&before,sizeof g));
    const int delta[]={f.hit,f.counter,f.shield,f.hurt,f.heal,f.coinDelta,f.nextMana-r.mana};
    static_assert(sizeof delta/sizeof *delta==Report::Metrics);
    for(int j=0;j<Report::Metrics;++j) {
        int n=0;
        for(int i=0;i<Report::Sources;++i)if(int v=report.amount[j][i]) {
            assert(*report.label(i,r.captain,r.form));n+=v;
        }
        assert(n==delta[j]);
    }
    Forecast actual;
    assert(r.resolve(p,g.meta,actual,&after));
    assert(!std::memcmp(&report,&after,sizeof report) && !std::memcmp(&f,&actual,sizeof f));
    assert(!f.gain && r.mana==(r.stage==Fight?f.nextMana:0));
    restore(g);
    return f;
}
void spans() {
    int count=0;
    for(int h=0;h<3;++h)for(int s=0;s<3;++s)for(int mana=0;mana<=9;++mana)
    for(bool cast:{false,true})for(auto tiles:{"ppp","pppp","www","rrr","ggg","gggggg","pppc","ppppcwww","ppppcgggg","pppcpppcggg"}) {
        auto g=arena(h,s,mana);
        auto& r=g.run;
        const auto& kit=r.spell();
        auto p=paint(r,tiles,cast);
        const int attack=r.damage(),balance=r.gold;
        auto f=play(g,p);
        const int tier=cast?lo(3,(mana+f.charge)/3):0;
        assert(f.spellTier()==tier && r.gold==balance);
        assert(f.salvoCut==(r.art()==Suppression && f.kinds[Shot]>=4?lo(attack,kit.bonus[tier]):0));
        assert(f.artRefund==((r.art()==ChainFire && f.combo) || r.art()==Reflux?kit.bonus[tier]:0));
        if(h==Warden) {
            assert(f.shield==kit.power[tier]+2*f.kinds[Ward]);
            assert(f.relief==(r.art()==Relief?kit.bonus[tier]:0));
            assert(f.relief==r.delayedShield());
        }
        if(h==Corsair) {
            assert(f.stolenAttack==lo(attack,kit.power[tier]));
            assert(f.pincer==(r.art()==Crossfire && f.kinds[Coin]>=3?f.stolenAttack:0));
        }
        ++count;
    }
    std::printf("PASS %d cast and hold cases, all three tiers, passive-only turns, two-crab chains, preview, receipts and reload\n",count);
}
void effects() {
    for(int tier=1;tier<=3;++tier) {
        auto g=arena(Gunner,1,3*tier);
        auto& r=g.run;
        r.add(Penetrator);
        auto p=paint(r,"pppp");r.board[35]={Crab,6};
        const int hit=r.damage(),claw=r.clawDamage();
        auto f=play(g,p);
        assert(f.suppressed==4 && f.salvoCut==lo(hit-4,r.spell().bonus[tier]));
        assert(f.incoming==claw+hit-4-f.salvoCut && f.incoming>=claw);
        g=arena(Gunner,2,3*tier,3);
        f=play(g,paint(r,"ppppcwww"));
        assert(f.skill && f.artRefund==r.spell().bonus[tier] && f.refund==3+f.artRefund);
        assert(r.mana==f.refund && !r.taskWitness);
        f=play(g,paint(r,"ppppc"));
        assert(!f.skill && f.cost && !f.artRefund && !f.refund);
        g=arena(Warden,1,3*tier,1);
        p=paint(r,"wwww");
        Report trace{};f=r.preview(p,&trace);
        assert(f.blocked>=8 && trace.amount[Report::Counter][Report::Spell]==r.spell().bonus[tier]);
        assert(trace.amount[Report::Counter][Report::Skill]==6);
        r.enemy=2;
        f=r.preview(p,&trace);
        assert(f.blocked<8 && !trace.amount[Report::Counter][Report::Spell]);
        g=arena(Warden,2,3*tier);
        r.add(Tank);r.add(Hourglass);
        f=play(g,paint(r,"rrr"));
        const int coming=r.spell().bonus[tier];
        assert(!f.instant && f.relief==coming && r.delayedShield()==coming);
        const int kept=r.bank;
        assert(kept==lo(6,f.shield-f.blocked));
        r.hp-=2;
        int turn=r.round;
        f=play(g,paint(r,"rrr"));
        assert(f.instant && r.round==turn && r.delayedShield()==coming);
        p=paint(r,"ppp",false);r.preview(p,&trace);
        assert(trace.amount[Report::Shield][Report::Reinforcements]==coming);
        f=play(g,p);
        assert(f.shield==coming+kept && !f.reserve && !r.bank && !r.delayedShield());
        r.mana=3*tier;r.life=1;
        f=play(g,paint(r,"ppp"));
        assert(!f.foe && !f.relief && r.stage==Prize && !r.delayedShield());
        g=arena(Corsair,1,3*(tier-1),3);
        p=paint(r,"ggg");r.board[35]={Crab,6};
        const int foe=r.damage(),claws=r.clawDamage();
        f=r.preview(p);
        assert(f.stolenAttack==lo(foe,r.spell().power[tier]+3*(tier==1)));
        assert(f.incoming==foe+claws-f.stolenAttack && f.pincer==f.stolenAttack);
        auto unarmed=p;unarmed.cast=false;
        assert(f.hit==r.preview(unarmed).hit+2*f.stolenAttack);
        r.life=f.hit;f=play(g,p);
        assert(!f.foe && !f.incoming && !f.raidCost && f.pincer);
        g=arena(Corsair,2,3*tier);
        r.add(Invoice);r.gold=RefluxGold-1;
        p=paint(r,"www");
        assert(!r.preview(p).artRefund);
        ++r.gold;
        f=play(g,p);
        assert(f.artRefund==r.spell().bonus[tier] && f.refund==f.artRefund+2*(tier>=2));
        assert(r.gold==RefluxGold);
    }
    std::puts("PASS six advanced skills with courses, Penetrator, counter threshold, Glass, Tank, Invoice, Feint and living claws");
}
void nights() {
    // Bring the actual final boss to the second beat. At every escort
    // level, choose a mid-tier cast which needs its refund to stop the raid.
    int n=0;
    for(int tide:{High,BlackTide})for(int hunts=2;hunts<=5;++hunts)for(int who:{Gunner,Corsair}) {
        Game g;
        auto& m=g.meta;auto& r=g.run;
        m.wins=m.voyages=2;m.flags=9;m.level[0]=2;
        m.light=200;m.mastery[who]=2;m.station=2;
        assert(m.train(who,2));
        if(who==Gunner && hunts<5) {
            m.marks[DoubleShot]=syllabus[DoubleShot].marks;
            assert(m.study(DoubleShot));
        }
        r.begin(87510u,who,m,tide,FreshDeck);
        int selected=0;
        for(int j=2*Leg;j<Stops-1;++j) {
            int hunt=-1,avoid=0;
            for(int i=0;i<Lanes;++i) {
                if(r.route[j][i]==Elite)hunt=i;else avoid=i;
            }
            if(hunt>=0 && selected<hunts){r.choice[j]=hunt;++selected;}
            else r.choice[j]=avoid;
        }
        assert(selected==hunts);
        r.day=Stops-1;r.enter(0);r.round=1;r.gold=RefluxGold;
        r.add(Bell);
        if(who==Corsair && hunts<5)r.add(Invoice);
        const int need=r.raidNeed(),fee=r.raidCost();
        assert(r.raid() && need==3+5-hunts && fee==(tide==BlackTide?5-hunts:0));
        const int refund=who==Gunner?1:2;
        const int other=hunts==5?0:who==Gunner?3:2;
        r.mana=3+need-refund-other;
        auto p=paint(r,who==Gunner?"ppppcggg":"ggg");
        const auto f=r.preview(p);
        assert(f.foe && f.cost==6 && f.charge==3 && f.artRefund==refund && f.refund==other+refund);
        assert(f.raidCut && f.raidCost==fee && f.nextMana==need-fee);
        if(who==Corsair) {
            auto low=g;
            --low.run.gold;
            auto miss=play(low,p);
            assert(!miss.artRefund && !miss.raidCut && !miss.raidCost && miss.nextMana==need-refund);
        }
        assert(play(g,p).raidCut==f.raidCut && r.bosses.repelled==1);
        ++n;
    }
    std::printf("PASS %d refund thresholds against real final raids, stacked refunds, failed holds and payments\n",n);
}
void payments() {
    int n=0;
    for(int height:{0,592,720,840})for(int form=0;form<SpellForms;++form)
    for(int gold=RefluxGold-1;gold<=RefluxGold+16;++gold) {
        App a;a.resize(height);
        a.game=artPier(form,gold);auto& r=a.game.run;
        assert(a.act(Op::Start));
        const int left=gold-r.price(0);
        const auto before=a.game;
        assert(a.act(Op::Buy,0));
        const bool crosses=form==2 && gold>=RefluxGold && left<RefluxGold;
        assert((a.page==Page::PayConfirm)==crosses);
        if(crosses) {
            assert(!a.dirty && !std::memcmp(&a.game,&before,sizeof before));
            a.key(Key::B);assert(a.page==Page::Sailing && r.gold==gold);
            assert(a.act(Op::Buy,0) && a.act(Op::PayGold));
        }
        assert(r.has(Keg) && r.gold==left && a.dirty);
        ++n;
    }
    std::printf("PASS %d Reflux wallet cases, exact cutoff, unaffected forms, cancel and single debit\n",n);
}
void invalid() {
    auto g=arena(Warden,2,6);
    play(g,paint(g.run,"ppp"));
    auto audit=[](const Game& bad) {
        unsigned char save[SaveSize];
        assert(!check(bad) && !encode(bad,save,SaveSize));
    };
    auto b=g;b.run.magic&=~ArtRules;audit(b);
    b=g;b.run.form=0;audit(b);
    b=g;b.run.mastery=1;audit(b);
    b=g;b.run.round=0;audit(b);
    b=g;b.meta.mastery[1]=1;audit(b);
    b=g;b.run.magic|=PrizeShot;audit(b);
    // Give each mutation the right checksum. A corrupt new tail must not
    // partially overwrite the active save or alias a v11 payload.
    for(int p=0;p<10;++p) {
        unsigned char data[SaveSize];
        assert(encode(g,data,SaveSize));
        if(p==9)data[4]=11;else data[16+2011+p]=255;
        uint32_t hash=2166136261u;
        for(int i=0;i<2024;++i)hash=(hash^data[16+i])*16777619u;
        std::memcpy(data+12,&hash,4);
        b=g;
        assert(!decode(b,data,SaveSize) && !std::memcmp(&b,&g,sizeof g));
    }
    g.run.finish(g.meta,false);
    assert(!g.run.reliefTier() && g.meta.log[0].form==2);
    b=g;b.meta.log[0].form=1;audit(b);
    b=g;b.meta.log[0].detail.edition=ConvoyEdition;audit(b);
    std::puts("PASS v13 rejected bad slot, ownership, edition and shield states with valid checksums and unchanged live save");
}
void controls() {
    int n=0;
    for(int h:{0,592,720,840})for(int hero=0;hero<3;++hero)for(int slot:{1,2}) {
        App a;a.resize(h);
        auto& m=a.game.meta;
        m.light=ArtPrice;
        auto tap=[&](Op act,int opt=0) {
            auto list=a.buttons();int i=list.find(act,opt);
            if(i<0 || !list.items[i].enabled)
                std::fprintf(stderr,"failed input %d/%d, page %d, height %d, captain %d, slot %d, round %d\n",
                             int(act),opt,int(a.page),h,hero,slot,a.current().run.round);
            assert(i>=0 && list.items[i].enabled);
            auto b=list.items[i].rect;
            a.touch(Touch::Down,b.cx(),a.layout.offset()+b.cy());
            a.touch(Touch::Up,b.cx(),a.layout.offset()+b.cy());
        };
        tap(Op::Start);tap(Op::Choose,hero);tap(Op::Academy);
        if(h)tap(Op::Arts);else a.key(Key::X);
        assert(a.page==Page::Arts && a.sheet==hero);
        tap(Op::ArtCard,slot);assert(!a.act(Op::SetArt));
        auto before=a.game;
        auto seed=a.seed;
        if(h)tap(Op::TryArt);else a.key(Key::X);
        assert(a.testingArt() && a.fighting() && a.drill.run.form==slot && a.drill.run.mana==6);
        const auto demo=a.drill.run;
        assert(demo.captain==hero);
        Path p;p.cast=true;
        for(int j:{0,1,2,3,4,5,11,17})assert(a.drill.run.push(p,j)==None);
        auto f=a.drill.run.preview(p);
        assert(f.valid() && f.cost==9 && f.combo);
        auto cast=[&](){
            tap(Op::Cast);
            const auto& layout=a.layout;
            auto at=[&](Touch action,int cell){
                a.touch(action,layout.board.x+cell%N*layout.pitch+layout.pitch/2,
                        layout.offset()+layout.board.y+cell/N*layout.pitch+layout.pitch/2);
            };
            for(int j=0;j<p.len;++j)at(j?Touch::Move:Touch::Down,p.cell[j]);
            at(Touch::Up,p.last());
        };
        cast();a.tick(4000);
        assert(a.strike.shown && a.strike.result.cost==9);
        if(a.fighting())tap(Op::Menu);
        tap(Op::Again);assert(!std::memcmp(&demo,&a.drill.run,sizeof demo));
        a.drill.run.life=1;cast();a.tick(8000);
        assert(a.page==Page::Debrief);
        tap(Op::ChangeArt,1);
        assert(a.drill.run.form==(slot+1)%3 && !std::memcmp(a.drill.run.board,demo.board,sizeof demo.board));
        tap(Op::Menu);tap(Op::Home);
        assert(a.page==Page::Arts && !a.training && a.sheet==hero && a.seed==seed);
        assert(!a.dirty && !std::memcmp(&before,&a.game,sizeof before));
        m.mastery[hero]=2;
        tap(Op::ArtCard,slot);tap(Op::SetArt);
        assert(a.page==Page::ArtConfirm && a.focus==0 && !a.dirty);
        a.key(Key::B);
        assert(a.page==Page::Arts && !m.trained && m.light==ArtPrice && a.artSlot==slot);
        if(h){tap(Op::SetArt);tap(Op::TrainArt);}
        else {
            a.key(Key::A);assert(a.buttons().items[a.focus].op==Op::SetArt);
            a.key(Key::A);assert(a.page==Page::ArtConfirm);
            a.key(Key::Right);a.key(Key::A);
        }
        assert(a.dirty && a.page==Page::Arts && m.forms[hero]==slot && !m.light && !a.act(Op::TrainArt));
        tap(Op::Back);tap(Op::Back);assert(a.page==Page::Select && a.who==hero);
        tap(Op::Depart);
        assert(a.game.run.form==slot && a.game.run.captain==hero);
        restore(a.game);
        tap(Op::Menu);tap(Op::Home);tap(Op::Port);tap(Op::Academy);tap(Op::Arts);
        while(a.sheet<hero)a.key(Key::Right);
        while(a.sheet>hero)a.key(Key::Left);
        tap(Op::ArtCard,0);tap(Op::SetArt);
        assert(!m.forms[hero] && !m.light && a.game.run.form==slot);
        before=a.game;
        tap(Op::TryArt);tap(Op::Menu);tap(Op::Home);
        assert(!std::memcmp(&a.game,&before,sizeof before));
        restore(a.game);++n;
    }
    std::printf("PASS %d skill selections, silent trials, same-board comparisons, confirmation, hot switching between runs and resumption\n",n);
}
}
int main(int argc,char** argv) {
    if(argc==2 && !std::strcmp(argv[1],"--manual")) {
        // Export the actual tier descriptions and numbers used for a cast.
        std::printf("%d\t%d\t%d\n",ArtPrice,RefluxGold,BraceThreshold);
        for(const auto& s:abilities) {
            std::printf("%s\t%s",s.name,s.focus);
            for(const char* line:s.lines)std::printf("\t%s",line);
            for(int i=1;i<=3;++i)std::printf("\t%d\t%d\t%d",s.power[i],s.bonus[i],s.pierce[i]);
            std::puts("");
        }
        return 0;
    }
    assert(argc==1);
    legacy();unlocks();spans();effects();nights();payments();invalid();controls();
}
