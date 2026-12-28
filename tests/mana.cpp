#include "app.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>
using namespace mh;

namespace {
Game fight(int who=Gunner) {
    Game g;
    auto& r=g.run;
    r.begin(3823,who,g.meta,Calm,NoSupply,ManaRules);
    r.day=20;r.enter(0);
    assert(r.stage==Fight && r.manaRules() && !r.mana);
    r.enemy=0;r.life=r.maxLife=240;r.gold=20;
    r.triggers=ReefRules|TideRules;
    return g;
}
Path stroke(Run& r,const char* tiles,bool cast=true) {
    for(auto& t:r.board)t={Fix,0};
    Path p;p.cast=cast;
    for(int i=0;tiles[i];++i) {
        int j=i/N*N+(i/N%2?N-1-i%N:i%N);
        r.board[j]={tiles[i]=='p'?Shot:tiles[i]=='w'?Ward:tiles[i]=='g'?Coin:tiles[i]=='c'?Crab:Fix,
                    tiles[i]=='c'?8:0};
        p.cell[p.len++]=j;
    }
    return p;
}
void restore(Game& g,int version=6) {
    unsigned char data[SaveSize]{},again[SaveSize]{};
    Game out{};
    assert(encode(g,data,SaveSize) && data[4]==version);
    assert(decode(out,data,SaveSize) && !std::memcmp(&out,&g,sizeof g));
    assert(encode(out,again,SaveSize) && !std::memcmp(again,data,SaveSize));
    data[4]=version==6?5:6;
    assert(!decode(out,data,SaveSize));
    g=out;
}
Forecast commit(Game& g,const Path& p) {
    auto& r=g.run;
    Game before=g;
    Report report{},actual{};
    auto f=r.preview(p,&report);
    assert(f.valid() && !std::memcmp(&g,&before,sizeof g));
    const int expected[]={f.hit,f.counter,f.shield,f.hurt,f.heal,f.coinDelta,f.nextMana-r.mana};
    static_assert(sizeof expected/sizeof *expected==Report::Metrics);
    for(int j=0;j<Report::Metrics;++j) {
        int sum=0;
        for(int i=0;i<Report::Sources;++i)if(auto x=report.amount[j][i]){
            assert(*report.label(i,r.captain));sum+=x;
        }
        assert(sum==expected[j]);
    }
    Forecast resolved;
    assert(r.resolve(p,g.meta,resolved,&actual));
    assert(!std::memcmp(&report,&actual,sizeof report) && !std::memcmp(&f,&resolved,sizeof f));
    if(r.manaRules()) {
        assert(f.gain==f.recovered && f.coinDelta<=f.recovered);
        assert(r.mana==(r.stage==Fight?f.nextMana:0));
    }
    restore(g);
    return f;
}
void thresholds() {
    int count=0;
    for(int who=0;who<3;++who)for(int start=0;start<=9;++start)
    for(int n:{0,3,4,5,6,7,8,9,10,14,28,36})for(bool cast:{false,true}) {
        auto g=fight(who);
        auto& r=g.run;r.mana=start;
        Path p=stroke(r,n?"gggggggggggggggggggggggggggggggggggg":"www",cast);
        if(n)p.len=n;
        auto f=commit(g,p);
        const int paid=cast?lo(9,(start+n)/3*3):0;
        assert(f.charge==n && f.cost==paid && f.nextMana==lo(9,start+n-paid));
        assert(!f.gain && r.gold==20 && r.round==1 && r.turns==1);
        ++count;
    }
    auto g=fight();auto& r=g.run;
    r.mana=5;
    auto p=stroke(r,"gggg");
    assert(r.preview(p).cost==9 && !r.preview(p).nextMana);
    r.undo(p);
    assert(r.preview(p).cost==6 && r.preview(p).nextMana==2);
    r.undo(p);
    auto before=g;Forecast f;
    assert(!r.resolve(p,g.meta,f) && !std::memcmp(&before,&g,sizeof g));
    assert(r.mix() && r.mana==5 && !r.round);
    r.add(Hourglass);r.hp=16;
    r.magic|=ChartUsed;r.add(Cartographer);
    f=commit(g,stroke(r,"rrr"));
    assert(f.instant && !f.cost && !f.charge && r.mana==5 && (r.magic&ChartUsed) && !r.round);
    std::printf("PASS %d mana forecasts, undo, invalid input, shuffle, hourglass, exact report totals and restored v6 saves\n",count);
}
void artillery() {
    auto g=fight();auto& r=g.run;
    r.mana=9;
    auto p=stroke(r,"pppc");
    assert(r.preview(p).error==TooTough); // Three real shells do not break 8 HP.
    auto f=commit(g,stroke(r,"www"));
    assert(f.hit==24 && !f.kinds[Shot] && !f.piercedArmor && !f.kills);
    for(int mp:{3,6,9}) {
        g=fight();r.enemy=3;r.mana=mp;
        assert(r.guard()==8);
        f=commit(g,stroke(r,"ppp"));
        assert(f.raw==6+(mp==9?24:mp==6?14:6) && f.piercedArmor==(mp==9?8:mp==6?4:0));
        assert(f.hit==f.raw-8+f.piercedArmor && f.hit+f.plating==f.raw);
    }
    g=Game{};g.meta.wins=g.meta.voyages=1;g.meta.flags=8;
    r.begin(197,Gunner,g.meta,BlackTide,NoSupply,ManaRules); // pre-0.5.3 plating at 30
    int elites=0;
    for(int d=20;d<=28 && elites<5;++d)for(int i=0;i<3;++i)if(r.route[d][i]==Elite) {
        r.day=d;r.choice[d]=i;
        if(++elites==5){r.lineup[d][i]=GhostShip;r.enter(i);break;}
    }
    assert(r.alertArmor()==30 && r.guard()==6);
    r.add(Figurehead);r.add(Anchor);r.kit=ShieldKit;
    r.mana=6;
    f=commit(g,stroke(r,"ppp"));
    assert(!f.hit && f.piercedArmor==4 && f.plating==f.raw);
    r.mana=9;
    f=commit(g,stroke(r,"ppppcwww"));
    assert(f.bypassed==30 && f.unload && !f.piercedArmor && f.hit==f.raw);
    std::puts("PASS real cannon requirement, shared piercing budget, thick escort, unload and bypass");
}
void defense() {
    auto g=fight(Warden);auto& r=g.run;
    r.mana=9;r.enemy=8;r.round=1;
    auto f=commit(g,stroke(r,"ppp"));
    assert(f.shield==12 && !f.parried && !f.kinds[Ward] && !f.fullBlock && f.blocked==7 && !f.counter);
    g=fight(Warden);r.mana=9;r.add(Tank);r.bank=6;
    f=commit(g,stroke(r,"ppp"));
    assert(f.blocked==8 && f.counter==4 && f.reserve==6 && r.bank==6);
    f=commit(g,stroke(r,"ppp"));
    assert(f.shield==6 && !r.bank);
    g=fight(Warden);r.mana=6;
    f=commit(g,stroke(r,"www"));
    assert(f.blocked==8 && f.shield==15 && f.fullBlock && f.counter==8 && !f.reserve);
    std::puts("PASS skill shield distinct from a ward chain, actual block threshold, shared carry cap and expiry");
}
void privateer() {
    auto g=fight(Corsair);auto& r=g.run;
    r.mana=3;
    auto p=stroke(r,"www");
    r.board[22]={Crab,8};
    auto f=commit(g,p);
    assert(f.stolenAttack==4 && f.hit==4 && f.incoming==7);
    r.mana=6;
    p=stroke(r,"ppp");r.board[25]={Crab,8};
    f=commit(g,p);
    assert(f.stolenAttack==3 && f.incoming==3 && f.hit==9 && (r.magic&PrizeShot));
    r.hp=22;r.add(Hourglass);
    f=commit(g,stroke(r,"rrr"));assert(f.instant && (r.magic&PrizeShot));
    assert(r.mix() && (r.magic&PrizeShot));
    assert(r.preview(stroke(r,"pppc")).error==TooTough);
    f=commit(g,stroke(r,"ppp"));
    assert(f.hit==10 && !(r.magic&PrizeShot));
    g=fight(Corsair);r.mana=6;
    commit(g,stroke(r,"ppp"));commit(g,stroke(r,"www"));
    assert(!(r.magic&PrizeShot) && commit(g,stroke(r,"ppp")).hit==6);
    g=fight(Corsair);r.mana=9;r.life=15;r.hp=1;
    f=commit(g,stroke(r,"www"));
    assert(!f.foe && !f.incoming && !f.hurt && !f.counter && !f.blocked && r.stage==Prize && r.hp==3);
    g=fight(Corsair);r.enemy=6;r.triggers|=RivalSkills;r.mana=6;r.round=2;
    f=commit(g,stroke(r,"ggg"));
    assert(f.deflected==4 && !f.stolenAttack && !f.incoming && f.hit>0);
    std::puts("PASS steal after suppression, live claws, next cannon expiry, immediate kill and no ghost retaliation");
}
void sources() {
    auto g=fight(Corsair);auto& r=g.run;
    for(int id:{Scarab,Cartographer,Diver,Purser,GoldPlate,Invoice,Gunboat,Bounty,Pearl})r.add(id);
    r.upgrades[Coin]=2;r.hp=16;
    auto f=commit(g,stroke(r,"ppppcgggg"));
    assert(f.charge==6 && f.extra==2 && f.cost==6 && f.refund==2 && r.mana==2);
    assert(f.heal==7 && r.gold==20 && f.shield==8 && (r.triggers&BoatUsed));
    constexpr unsigned used=ChartUsed|DiverUsed|ScarabUsed|WritUsed|PurserUsed|TuneUsed|RefundUsed;
    assert((r.magic&used)==used);
    f=commit(g,stroke(r,"ppppcgggg"));
    assert(f.charge==4 && !f.extra && !f.refund && f.cost==6 && !r.mana && !f.gain);
    f=commit(g,stroke(r,"www"));
    assert(f.extra==1 && !f.cost && r.mana==1);
    assert(!commit(g,stroke(r,"www")).extra);
    g=fight(Corsair);r.add(Invoice);r.mana=5;
    f=commit(g,stroke(r,"ggg"));
    assert(f.cost==6 && f.refund==2 && r.mana==4);
    g=fight(Corsair);r.add(Smelter);r.add(Purser);
    f=commit(g,stroke(r,"gggg",false));
    assert(f.melted==4 && f.hit==10 && f.charge==2 && r.mana==2 && r.gold==20);
    f=commit(g,stroke(r,"gggg"));
    assert(!f.melted && f.charge==4 && f.cost==6 && !r.mana && r.gold==20);
    g=fight(Corsair);r.add(Keeper);r.triggers|=ShellStored;
    f=commit(g,stroke(r,"gggg",false));
    assert(f.shell && f.shield==4 && f.charge==4 && !f.gain);
    std::puts("PASS one-time sources, shared +2 cap, post-cast refund, smelter and stored shell");
}
void savings() {
    {
        auto g=fight(Corsair);
        auto& r=g.run;
        r.gold=17;
        assert(!r.losesCoverage(8));
        r.add(Insurance);
        assert(!r.losesCoverage(7) && r.losesCoverage(8));
        r.insured=1;
        assert(r.losesCoverage(8)); // The shield still needs 10 after a rescue.
        r.gold=9;assert(!r.losesCoverage(4));
        r.gold=10;assert(!r.losesCoverage(0) && r.losesCoverage(1));
        r.magic=0;assert(!r.losesCoverage(1));
    }
    for(int purse : {0,6,7,9,10,13,14,20,21,27,28,40,9999}) {
        auto g=fight(Corsair);auto& r=g.run;
        r.add(Ledger);r.add(Insurance);r.gold=purse;
        int fleet=lo(4,purse/7);
        auto p=stroke(r,"ggg",false);auto f=r.preview(p);
        assert(r.fleetBonus()==fleet && f.hit==2+fleet && f.shield==2+fleet+4*(purse>=10));
        assert(f.charge==3 && !f.gain && f.coins==purse);
        r.magic=0;
        f=r.preview(p);fleet=lo(4,purse/10);
        assert(r.fleetBonus()==fleet && f.hit==2+fleet && f.shield==2+fleet+2*(purse>=10));
        assert(!f.charge && f.gain==3);
    }
    auto g=fight(Corsair);auto& r=g.run;
    r.gold=10;r.add(Insurance);r.hp=1;
    auto f=commit(g,stroke(r,"ppp",false));
    assert(f.insured==10 && r.hp==6 && !r.gold && r.insured);
    assert(commit(g,stroke(r,"ggg",false)).shield==2);
    std::puts("PASS wallet thresholds, capped fleet, insurance, old bonuses and real revival payment");
}
void income() {
    for(int who=0;who<3;++who) {
        auto g=fight(who);
        auto& r=g.run;
        for(int id:{Lucky,Scarab,Cartographer,Diver,Pearl,Purser})r.add(id);
        auto before=r.gold;
        for(int j=0;j<20;++j) {
            r.hp=r.maxhp;r.life=r.maxLife;
            auto f=commit(g,stroke(r,j%2?"ppppcgggg":"wwwwww",j%3==0));
            assert(r.gold==before && !f.gain);
        }
        r.life=1;
        commit(g,stroke(r,"ppp",false));
        assert(r.gold==before+10 && r.mana==0 && r.magic==ManaRules);
        r.day=Leg-1;r.arrive();
        assert(r.gold==before+20);r.arrive();assert(r.gold==before+20);
        assert(r.relax(Improve,Coin) && r.sail(g.meta));
        r.enter(0);assert(!r.mana && r.magic==ManaRules);
        assert(commit(g,stroke(r,"ggg",false)).charge==4);
        r.finish(g.meta,false);assert(!r.mana && !r.converted);
        restore(g);
    }
    auto g=fight();auto& r=g.run;
    r.gold=27;r.finish(g.meta,true);
    assert(r.converted==2 && g.meta.light==r.payout);
    std::puts("PASS bounded gold after 60 extra turns, victory, one subsidy per port, tune, reset and lamps");
}
void compatibility() {
    auto g=fight(Corsair);auto& r=g.run;
    g.audio=3;r.magic=0;r.triggers=ReefRules;
    restore(g,3);
    auto p=stroke(r,"ppppcgggg");auto f=r.preview(p);
    assert(!f.cost && !f.charge && f.gain==8 && f.shield==2);
    r.triggers|=TideRules;
    restore(g,5);
    r.finish(g.meta,false);
    r.begin(11,Corsair,g.meta,Calm,NoSupply,ManaRules|LinkRules);restore(g);
    assert(r.manaRules() && !r.mana && g.audio==3);
    Game bad=g;bad.run.mana=1;assert(!check(bad));
    bad=g;bad.run.enter(0);bad.run.mana=10;assert(!check(bad));
    bad.run.mana=0;bad.run.magic|=RefundUsed;assert(!check(bad));
    bad.run.magic=ManaRules|0x80000000u;assert(!check(bad));
    std::puts("PASS v3/v5 wallet rules, v6 next voyage, audio settings, impossible states rejected");
}
void controls() {
    for(int h:{0,592,640,720,840}) {
        App a;a.resize(h);a.game=fight(Gunner);a.page=Page::Sailing;
        auto& r=a.game.run;
        auto path=stroke(r,"gggg");r.mana=5;
        auto button=a.buttons().items[a.buttons().find(Op::Cast)].rect;
        auto point=[&](Touch t,int cell){a.touch(t,a.layout.centerX(cell),a.layout.offset()+a.layout.centerY(cell));};
        a.touch(Touch::Down,button.cx(),a.layout.offset()+button.cy());
        a.touch(Touch::Up,button.cx(),a.layout.offset()+button.cy());
        assert(a.path.cast && !a.dirty);
        point(Touch::Down,0);point(Touch::Move,3);assert(r.preview(a.path).cost==9);
        point(Touch::Move,2);assert(r.preview(a.path).cost==6);
        a.touch(Touch::Cancel,0,0);
        assert(!a.path.cast && r.mana==5 && !a.dirty);
        a.key(Key::Cast);point(Touch::Down,0);point(Touch::Up,3);
        assert(a.strike.result.cost==9 && !r.mana && !a.path.cast && a.dirty);
        a.game=fight(Gunner);r.mana=5;stroke(r,"gggg");
        a.path=path;a.key(Key::Cast);assert(!a.path.cast);
        a.key(Key::Commit);assert(r.mana==9 && !a.strike.result.cost);
        a.game=fight(Gunner);r.mana=9;r.life=18;stroke(r,"ppp");
        assert(a.act(Op::Hint) && a.path.cast);
        assert(a.act(Op::Follow) && a.path.cast && a.example.cast);
        while(!a.completeTrace())assert(a.act(Op::TraceNext));
        a.key(Key::Cast);assert(!a.example.cast && !a.path.cast);
        a.key(Key::Cast);a.key(Key::Commit);
        assert(a.strike.result.cost==9 && !a.path.cast && r.stage==Prize);
    }
    std::puts("PASS skill touch and L toggle, drag, undo, cancellation, preview, guide and confirmation");
}
}
int main() {
    thresholds();artillery();defense();privateer();sources();savings();income();compatibility();controls();
}
