#include "app.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>
using namespace mh;

namespace {
Game start(int who=Gunner,unsigned rules=CurrentRules) {
    Game g{};
    auto& r=g.run;
    r.begin(714u,who,g.meta,Calm,NoSupply,rules);
    r.enter(0);
    assert(r.magic==rules && r.stage==Fight);
    r.enemy=0;r.life=r.maxLife=250;r.gold=12;
    return g;
}
Path draw(Run& r,const char* line,bool cast=false) {
    for(int i=0;i<Cells;++i)r.board[i]={Piece((i+i/N)%4),0};
    Path p;p.cast=cast;
    for(int i=0;line[i];++i) {
        const int cell=i/N*N+(i/N%2?N-1-i%N:i%N);
        char c=line[i];
        r.board[cell]={c=='p'?Shot:c=='g'?Coin:c=='w'?Ward:c=='r'?Fix:Crab,c=='c'?6:c=='C'?8:0};
        p.cell[p.len++]=cell;
    }
    return p;
}
void restore(const Game& g) {
    unsigned char save[SaveSize];Game copy{};
    assert(check(g) && encode(g,save,SaveSize) && save[4]==(g.run.artRules()?13:g.run.convoyRules()?12:g.run.taskRules()?11:g.run.heirloomRules()?10:g.run.anchorRules()?9:g.run.trialRules()?8:g.run.navRules()?7:6));
    assert(decode(copy,save,SaveSize) && !std::memcmp(&g,&copy,sizeof g));
}
Forecast play(Game& g,Path p) {
    auto before=g;
    auto& r=g.run;
    if(r.stage!=Fight)std::fprintf(stderr,"out of battle stage=%d captain=%d day=%d turn=%d hp=%d life=%d\n",r.stage,r.captain,r.day,r.round,r.hp,r.life);
    Report a,b;Forecast committed;
    auto f=r.preview(p,&a);
    assert(f.valid() && !std::memcmp(&g,&before,sizeof g));
    assert(r.resolve(p,g.meta,committed,&b) && !std::memcmp(&a,&b,sizeof a));
    const int sums[]={f.hit,f.counter,f.shield,f.hurt,f.heal,f.coinDelta,f.nextMana-before.run.mana};
    for(int j=0;j<Report::Metrics;++j) {
        int sum=0;
        for(auto v:a.amount[j])sum+=v;
        assert(sum==sums[j]);
    }
    assert(f.ammo==committed.ammo && f.hurt==committed.hurt && f.hit==committed.hit);
    restore(g);
    return f;
}
void boarding() {
    for(int fee:{3,4})for(int n:{3,4,5})for(int mana=0;mana<=9;++mana) {
        auto g=start();
        auto& r=g.run;
        r.add(Boarding);r.add(CrabTip);r.mana=mana;
        char input[]="gggggc";input[n]=fee==3?'c':'C';input[n+1]=0;
        const Path p=draw(r,input,true);
        Path q=p;q.len--;
        const bool ok=n>=fee;
        assert(r.links(q).lit[p.last()]==ok);
        assert((r.push(q,p.last())==None)==ok);
        if(!ok){assert(r.preview(p).error==NeedCoins && !r.preview(p).valid());continue;}
        r.undo(q);
        assert(r.preview(q).charge==n && r.canBoard());
        const auto f=play(g,p);
        assert(f.boarded==fee && !f.pierced && !f.used && (!f.hit || f.cost) && !r.canBoard());
        assert(f.charge==n-fee && f.cost==lo(9,(n-fee+mana)/3*3) && r.gold==12);
        assert(!r.preview(draw(r,"gggc")).valid());
        r.encounter();assert(r.canBoard());
    }
    auto g=start();auto& r=g.run;
    for(int i:{Boarding,GunnerMate,Burst,Penetrator,Sextant})r.add(i);
    const auto f=play(g,draw(r,"gggcppp"));
    assert(f.mate && f.kinds[Shot]==3 && f.suppressed==4 && f.hit==25 && f.combo==1);
    auto d=start();auto& v=d.run;
    v.add(Boarding);v.add(Penetrator);v.add(GunnerMate);v.add(SignalFlag);
    auto two=play(d,draw(v,"gggcpppppcppp"));
    assert(two.mate && two.kills==2 && two.combo==2 && two.suppressed==5 && two.shield==4);
    assert(two.hit==6*4+2+3*4+4-6);
    assert(!v.preview(draw(v,"gggcgggc")).valid());
    std::puts("PASS boarding prices, hard shells, cast order, original wallet, first linked volley, suppression and real length");
}
void escort() {
    // Test the linked volley against an actual third-sea elite. A cheap
    // boarding attempt and an escort flank are independent requirements.
    for(int generation:{0,1,2}) {
        const bool legacy=!generation;
        Game g;
        g.meta.wins=g.meta.voyages=1;g.meta.flags=1<<(3+Warden);
        auto& r=g.run;
        r.begin(12535,Warden,g.meta,BlackTide,NoSupply,legacy?ManaRules:generation==1?ManaRules|LinkRules:CurrentRules);
        for(int j=2*Leg;j<Stops-1;++j)for(int side=0;side<Lanes;++side)
            if(r.route[j][side]==Elite)r.choice[j]=side;
        r.day=Stops-2;r.enter(r.choice[r.day]);
        r.add(Keg);r.add(Boarding);r.add(Diver);
        const int armor=r.alertArmor();
        assert(armor==(legacy?30:generation==1?20:17));
        for(const auto seq:{"ppppCggg","ppppCgggg","ppppCwww","ppppCrrr"}) {
            const auto f=r.preview(draw(r,seq));
            assert(f.valid());
            const bool safe=f.kinds[Ward] || f.kinds[Coin]>=(legacy?3:4);
            assert(f.bypassed==(safe?armor:0));
        }
        r.add(IronBridge);
        if(!legacy) {
            assert(!r.preview(draw(r,"ppppCrr")).bypassed);
            assert(!r.preview(draw(r,"gggcppp")).bypassed);
            assert(r.preview(draw(r,"ggggCppp")).bypassed==armor);
        }
        auto finish=play(g,draw(r,"ppppCrrr"));
        assert(finish.bypassed==(legacy?0:armor));
    }
    std::puts("PASS separate boarding and flanking costs, Iron Bridge three repairs, no two-tile bypass, legacy v6");
}
void diving() {
    auto g=start();auto& r=g.run;
    r.add(Diver);r.add(Net);r.add(Lamp);
    r.hp=12;
    Path p=draw(r,"pppc");
    for(int i=4;i<Cells;++i)r.board[i]={Ward,0};
    r.board[5]=r.board[11]={Fix,0};
    assert(r.links(p).lit[5] && r.push(p,5)==None && r.preview(p).missing==1);
    assert(r.push(p,11)==None);
    auto f=play(g,p);
    assert(f.dived && r.dives()==1 && f.combo==1 && f.heal==7 && f.hit==4);
    assert(!r.preview(draw(r,"pppcpp")).valid() && !r.preview(draw(r,"pppcggc")).valid());
    assert(r.preview(draw(r,"pppcgg")).charge==2);
    auto longer=play(g,draw(r,"pppcggg"));
    assert(!longer.dived && r.dives()==1);
    r.round=1;r.enemy=8;
    assert(r.preview(draw(r,"pppcwww")).parried>0);
    auto shortGuard=play(g,draw(r,"pppcww"));
    assert(shortGuard.dived && !shortGuard.parried && !r.canDive());
    assert(!r.preview(draw(r,"pppcww")).valid());
    r.encounter();assert(r.canDive() && !r.dives());
    std::puts("PASS net landing with two tiles, no two-shot volleys, real shield threshold, two charges and battle reset");
}
void charging() {
    for(int gold:{9,10}) {
        auto g=start();auto& r=g.run;
        for(int i:{Purser,Pearl,Smelter})r.add(i);
        r.day=20;r.lineup[r.day][0]=0;r.gold=gold;r.encounter();r.life=r.maxLife=200;
        assert(r.mana==gold-8 && r.gold==gold);
        r.enemy=Puffer;
        auto a=play(g,draw(r,"wwww",true));
        assert(a.blocked==8 && !a.cost && a.pearl==1 && r.mana==gold-7);
        auto b=play(g,draw(r,"ggg",true));
        assert(b.cost==(gold==9?3:6) && r.ammo()==b.cost/3);
        auto c=play(g,draw(r,"ppp"));
        assert(c.salvo==b.cost/3 && !r.ammo() && c.hit==6+c.salvo*AmmoDamage);
        r.enemy=0;r.round=0;r.mana=8;
        auto full=play(g,draw(r,"wwww"));
        assert(!full.hurt && full.pearl==2 && r.mana==9 && r.pearls()==2);
        r.round=0;
        assert(!play(g,draw(r,"wwww")).pearl);
    }
    auto g=start(Corsair);auto& r=g.run;
    r.day=20;r.add(Invoice);r.add(Smelter);r.mana=2;
    auto a=play(g,draw(r,"gggg"));
    assert(!a.melted && r.mana==6 && !r.ammo());
    auto b=play(g,draw(r,"ppp",true));assert(b.refund==2 && r.ammo()==2 && !b.salvo);
    play(g,draw(r,"ggg",true));assert(r.ammo()==3);
    r.mana=9;play(g,draw(r,"ppp",true));assert(r.ammo()==3);
    r.enemy=7;r.round=0;
    assert(!r.preview(draw(r,"pppC")).valid());
    auto c=play(g,draw(r,"ppp"));
    assert(c.salvo==3 && c.piercedArmor==2 && c.hit==15 && !r.ammo());
    r.mana=9;r.life=1;play(g,draw(r,"ppp",true));assert(!r.mana && !r.ammo());
    auto bad=g;bad.run.magic|=BoardUsed;assert(!check(bad));
    bad=g;bad.run.magic|=SeekUsed;assert(!check(bad));
    bad=start();bad.run.magic|=3u<<DiveShift;bad.run.add(Diver);assert(!check(bad));
    auto old=start(Gunner,ManaRules);old.run.day=20;old.run.add(Boarding);old.run.add(Smelter);
    assert(!old.run.canBoard() && play(old,draw(old.run,"gggg")).melted==4);
    assert(play(old,draw(old.run,"ggg")).hit==5);
    std::puts("PASS opening and deferred mana, linked spell tiers, capped loaded shells, real armor, legacy v6 and invalid states");
}
bool four(const Run& r,int at,int color,int left,uint64_t seen=0) {
    if(!left)return true;
    for(int j=0;j<Cells;++j)if((at<0 || near(at,j)) && !(seen&(1ull<<j)) && r.board[j].type==color)
        if(four(r,j,color,left-1,seen|(1ull<<j)))return true;
    return false;
}
void shop() {
    auto g=start();auto& r=g.run;
    r.add(Lucky);r.add(Net);r.tier[1]=r.tier[2]=2;
    r.life=1;play(g,draw(r,"ppp"));
    assert(r.gold==12+5+SeekBonus);
    r.day=Leg-1;r.arrive();
    r.offers[0]=Powder;r.offers[1]=Anchor;r.offers[2]=Fuse;
    assert(!r.seekChoices(2) && !r.seek(-1) && !r.seek(3));
    r.promised=Lamp;assert(!(r.seekChoices(1)&(1u<<Lamp)));
    r.promised=Fuse;
    const int gold=r.gold;auto old=g;
    assert(r.seekChoices(1)&(1u<<Lamp));
    assert(r.seek(1) && old.run.seek(1) && old.run.offers[1]==r.offers[1]);
    assert(!r.canSeek() && r.gold==gold && r.offers[2]==Fuse && r.revealed(r.offers[1]));
    assert(!r.has(r.offers[1]) && r.rng==old.run.rng);restore(g);
    assert(r.sail(g.meta) && !(r.magic&SeekUsed));
    r.stage=Trade;r.offers[0]=Powder;r.offers[1]=Anchor;r.offers[2]=Cook;
    r.gold=40;
    assert(r.seek(0) && isCrew(r.offers[0]) && r.purchase(0) && !r.purchase(2));
    r.day=2*Leg-1;r.arrive();assert(!r.canSeek() && (r.magic&SeekUsed));
    r.sail(g.meta);r.stage=Trade;r.offers[0]=Calibrator;r.offers[1]=Smelter;r.offers[2]=-1;
    assert(!r.canSeek());
    std::puts("PASS deterministic associated stock, pay at purchase, protected slots, once per sea including port");
}
void controls() {
    for(int height:{0,592,640,720,840}) {
        App a;a.resize(height);a.game=start();a.page=Page::Sailing;
        auto& r=a.game.run;
        auto touch=[&](Touch t,int cell){
            a.touch(t,a.layout.centerX(cell),a.layout.offset()+a.layout.centerY(cell));
        };
        auto tap=[&](int cell){touch(Touch::Down,cell);touch(Touch::Up,cell);};
        auto press=[&](Op op,int option=0) {
            auto list=a.buttons();int i=list.find(op,option);
            assert(i>=0 && list.items[i].enabled);
            auto box=list.items[i].rect;
            a.touch(Touch::Down,box.cx(),a.layout.offset()+box.cy());
            a.touch(Touch::Up,box.cx(),a.layout.offset()+box.cy());
        };
        // Three coins cannot hit the hard shell. Lifting on the crab must
        // not auto-spend the turn. Top up and tap, or explicitly take mana.
        r.add(Boarding);draw(r,"gggC");r.board[9]={Coin,0};
        touch(Touch::Down,0);touch(Touch::Up,3);
        assert(a.path.len==3 && a.buttons().find(Op::Fire)>=0 && !a.dirty && !r.turns && !r.mana && r.canBoard());
        tap(3);assert(a.path.len==3 && a.buttons().find(Op::Fire)>=0 && !r.turns);
        tap(9);assert(a.path.len==4 && r.links(a.path).lit[3] && !r.turns);
        tap(3);assert(a.path.len==5 && !r.turns && r.preview(a.path).boarded==4);
        press(Op::Fire);assert(r.turns==1 && !r.canBoard() && r.mana==0 && a.strike.result.boarded==4);
        a.game=start();a.saved(true);r.add(Boarding);draw(r,"gggC");
        touch(Touch::Down,0);touch(Touch::Up,3);press(Op::Fire);
        assert(r.turns==1 && r.canBoard() && r.mana==3 && !a.strike.result.boarded);
        a.game=start();a.saved(true);
        r.add(Boarding);r.add(Diver);
        draw(r,"gggcppp");
        touch(Touch::Down,0);touch(Touch::Move,3);touch(Touch::Up,3);
        assert(a.path.len==3 && !a.dirty && !r.turns && r.canBoard());
        tap(3);assert(a.path.len==4 && !a.dirty && !r.turns && r.canBoard());
        press(Op::TraceBack);assert(a.path.len==3);
        tap(3);touch(Touch::Down,4);touch(Touch::Move,5);touch(Touch::Up,11);
        assert(r.turns==1 && !r.canBoard() && a.strike.result.boarded==3 && a.strike.result.combo);
        a.game=start();r.add(Boarding);draw(r,"ggggC");
        touch(Touch::Down,0);touch(Touch::Up,3);
        assert(a.path.len==4 && !r.turns);
        press(Op::Fire);assert(r.canBoard() && r.mana==4 && r.turns==1);
        a.game=start();r.add(Helmsman);r.add(Compass);r.shuffle=2;
        a.saved(true);
        auto initial=r;
        press(Op::Mix);assert(a.page==Page::MixColor);
        a.key(Key::B);assert(!std::memcmp(&initial,&r,sizeof r) && !a.dirty);
        a.key(Key::Y);a.key(Key::Right);a.key(Key::A);
        assert(a.page==Page::DeckChoice && r.shuffle==1 && a.dirty && four(r,-1,Ward,4));
        assert(a.preview.shuffle==r.shuffle && a.preview.mixed==r.mixed && a.preview.rng==r.rng);
        assert(!std::memcmp(a.preview.board,initial.board,sizeof r.board) && a.focus==1);
        const auto rng=r.rng;
        press(Op::CompareDeck);press(Op::CompareDeck);a.key(Key::B);
        assert(!std::memcmp(r.board,initial.board,sizeof r.board) && r.rng==rng && r.shuffle==1);
        press(Op::Mix);press(Op::SetColor,Coin);press(Op::KeepDeck);
        assert(!r.shuffle && !r.turns && r.crabs()==1 && four(r,-1,Coin,4));restore(a.game);
        a.game=start();r.add(Lucky);r.add(Net);r.stage=Trade;r.triggers=0;
        r.tier[1]=r.tier[2]=2;r.offers[0]=Powder;r.offers[1]=Anchor;r.offers[2]=Cook;
        press(Op::FindStock);press(Op::ChooseStock,1);press(Op::Back);assert(r.canSeek());
        press(Op::FindStock);press(Op::ChooseStock,1);press(Op::ReplaceStock);
        assert(a.page==Page::Sailing && !r.canSeek() && r.offers[1]!=Anchor && r.gold==12 && !r.spentAtSea);
        restore(a.game);
    }
    std::puts("PASS five touch sizes, no accidental boarding, undo, keep mana, choose colour, compare, keep, return and seek");
}
void shuffle() {
    for(int seed=0;seed<150;++seed)for(int color=0;color<4;++color) {
        auto g=start();auto& r=g.run;
        r.day=20;r.add(Helmsman);r.add(Compass);
        r.hp=11;r.enemy=seed%FoeCount;r.round=seed%3;r.rng=seed+123;
        draw(r,seed%3==2?"cc":seed%3?"C":"");
        const int crabs=r.crabs();
        assert(r.mix(color) && r.round==seed%3 && r.hp==11 && r.crabs()==crabs && four(r,-1,color,4));
        assert(!r.responseLength() || r.links({}).count>0);
        assert(!r.mix(5) && !r.shuffle);
    }
    std::puts("PASS 600 targeted boards, real four-tile paths, response routes, no free healing and unchanged crab counts");
}
}
int main(){boarding();escort();diving();charging();shop();shuffle();controls();}
