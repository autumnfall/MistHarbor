#include "harbor.hpp"
#include "contracts.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>
using namespace mh;

static void reload(Game& g) {
    unsigned char bytes[SaveSize];
    const int version=g.run.artRules() || g.meta.hasArts()?13:g.run.convoyRules() || g.meta.keepsCareer()?12:g.run.taskRules() || g.meta.hasOrders()?11:g.run.heirloomRules() || g.meta.needsFolio()?10:g.run.anchorRules() || g.meta.extendedJournal()?9:g.run.trialRules() || g.meta.hasLogbook()?8:g.run.navRules() || g.meta.hasStudies()?7:g.run.manaRules()?6:g.run.extended()?5:g.run.dark() || (g.meta.flags & (7<<6))?4:3;
    assert(encode(g,bytes,sizeof bytes) && bytes[4]==version);
    Game restored;
    assert(decode(restored,bytes,sizeof bytes) && !std::memcmp(&g,&restored,sizeof g));
    g=restored;
}
static Game start(int captain=Gunner,int level=0,int difficulty=0) {
    Game g;
    auto& m=g.meta;
    m.voyages=m.wins=1;m.light=200;
    for(int i=0;i<Buildings;++i)for(int n=0;n<level;++n)assert(m.buy(i));
    g.run.begin(987u,captain,m,difficulty,NoSupply,NavProfile); // Fixed v7 damage and prize examples.
    g.run.enter(0);
    return g;
}
static Path line(Run& r,const char* pattern,int crab=6) {
    for(auto& t:r.board)t={Fix,0};
    Path p;
    // Snake across consecutive rows, so no step is longer than one cell.
    for(int j=0;pattern[j];++j) {
        const int cell=(j/N)*N+(j/N%2?N-1-j%N:j%N);
        const char c=pattern[j];
        r.board[cell]={c=='p'?Shot:c=='s'?Ward:c=='g'?Coin:c=='c'?Crab:Fix,c=='c'?crab:0};
        p.cell[p.len++]=cell;
    }
    return p;
}
static int checkedReports=0;
static void audit(const Run& r,const Forecast& f,const Report& trace) {
    const int expected[Report::Metrics]={f.hit,f.counter,f.shield,f.hurt,f.heal,f.coins-r.gold,f.nextMana-r.mana};
    assert(f.coinDelta==expected[Report::Income] && f.newShield+(f.instant?0:r.openingShield())==f.shield);
    assert(f.convertedShield==(r.has(Tinkerer)?f.overflow:0));
    assert(trace.entries()>0);
    for(int j=0;j<Report::Metrics;++j) {
        int total=0;
        for(int i=0;i<Report::Sources;++i) {
            int amount=trace.amount[j][i];
            total+=amount;
            if(amount) {
                assert(*trace.label(i,r.captain));
                if(i<ItemCount)assert(r.has(i) || (i==Ledger && r.prepared));
            }
        }
        assert(total==expected[j]);
    }
    ++checkedReports;
}
static Forecast play(Game& g,const char* pattern,int crab=6) {
    auto& r=g.run;
    auto p=line(r,pattern,crab);
    const auto original=g;
    auto preview=r.preview(p);
    assert(preview.valid() && !std::memcmp(&original,&g,sizeof g));
    Forecast applied;
    Report trace;
    assert(r.resolve(p,g.meta,applied,&trace));
    audit(original.run,applied,trace);
    assert(!std::memcmp(&preview,&applied,sizeof applied));
    if(r.stage==Fight)assert(r.hp==preview.hull && r.gold==preview.coins && r.life==preview.foe);
    reload(g);
    return preview;
}
static void gunner() {
    auto g=start();
    auto& r=g.run;
    r.life=r.maxLife=150;
    assert(play(g,"pppp").hit==10);
    r.add(Fuse);r.add(CrabTip);r.add(SignalFlag);
    assert(r.preview(line(r,"pppc",8)).error==TooTough);
    auto a=play(g,"pppcppp");
    assert(a.pierced==6 && !a.used && a.hit==21 && a.shield==3 && !r.heldShot && r.shuffle==1);
    a=play(g,"pppcggg");
    assert(a.hit==6 && r.heldShot);
    assert(play(g,"pppc",8).hit==12 && r.heldShot);
    assert(play(g,"ppp").hit==12 && !r.heldShot);
    r.hp=r.maxhp;
    r.add(Burst);
    assert(r.preview(line(r,"ppppppp")).hit==20);
    assert(r.preview(line(r,"pppcpppp")).shield==4);
    r.add(Penetrator);r.add(Scope);
    assert(r.mix() && !r.sighted);
    play(g,"sss");
    assert(r.sighted);
    a=r.preview(line(r,"ppp"));
    assert(a.hit==13 && !a.longChain && !a.suppressed);
    a=r.preview(line(r,"pppppp"));
    assert(a.hit==23 && a.suppressed==5);
    auto p=line(r,"pppp");
    r.board[32]={Crab,6};
    a=r.preview(p);
    assert(a.suppressed==4 && a.incoming==r.damage()-4+r.clawDamage());
    assert(play(g,"pppc",8).hit==13 && !r.sighted);
    r.enemy=7;r.heldShot=0;
    assert(r.preview(line(r,"ppp")).hit==4);
    assert(!r.has(Invoice));r.add(Invoice);assert(!r.has(Invoice));
    std::puts("PASS gunner piercing, real and delayed follow-up, cover, suppression and charge");
}
static void warden() {
    auto g=start(Warden);
    auto& r=g.run;
    r.life=r.maxLife=150;
    r.hp=15;
    assert(r.preview(line(r,"ssss")).counter==6);
    r.add(Anchor);
    assert(r.openingShield()==4 && r.preview(line(r,"ggg")).counter==0);
    r.add(Ram);r.add(WaveFlag);r.add(Echo);r.add(Rivets);r.add(Tank);
    auto a=play(g,"pppcssss");
    assert(a.shield==16 && a.blocked==8 && a.counter==19 && !a.heal && r.heldShot==4 && r.bank==6);
    assert(r.openingShield()==10);
    assert(r.preview(line(r,"sss")).counter==3/2+6+3);
    a=play(g,"ppp");
    assert(a.hit==10 && !r.heldShot && a.shield==17 && a.counter==0 && r.bank==6);
    assert(r.openingShield()==6);
    a=play(g,"ppp");
    assert(a.shield==6 && a.blocked==5 && !r.bank);
    assert(!r.openingShield() && r.pressure()==1);
    a=play(g,"pppcssss");
    assert(a.counter==13 && a.hurt==1 && !a.fullBlock && r.heldShot==4);
    r.add(IronBridge);
    a=play(g,"pppcrrr");
    assert(a.shield==10 && a.counter==4 && r.bank==6);
    a=play(g,"rrr");
    assert(a.shield==9 && a.counter==3 && !a.fullBlock);
    assert(r.count()==7);
    std::puts("PASS warden passive and six relics, shields, carry expiry, counter and repair");
}
static void corsair() {
    auto g=start(Corsair);
    g.run.magic=0; // Legacy wallet and v3 captains. Current rules are checked in mana.cpp.
    auto& r=g.run;
    r.life=r.maxLife=150;
    {
        auto v=r;
        v.gold=300;v.upgrades[Coin]=3;v.add(Purser);
        for(int n=3;n<=12;++n) {
            auto p=line(v,"pppcgggggggggggg");
            p.len=4+n;
            Report trace;
            auto f=v.preview(p,&trace);
            assert(f.gain==2*n+6+3*(n>=4) && f.hit==(n+1)/2 && f.shield==lo(3,(n+1)/2));
            assert(trace.amount[Report::Shield][Report::Passive]==f.shield);
            assert(trace.amount[Report::Hit][Report::Passive]==f.hit);
            audit(v,f,trace);
        }
    }
    auto direct=play(g,"ggggg");
    assert(direct.hit==3 && direct.shield==3 && r.gold==9);
    r.add(Gunboat);r.add(GoldPlate);
    auto a=play(g,"pppcgggg");
    assert(a.shield==6 && a.gain==8 && a.hit==11);
    assert(play(g,"pppcgggg").hit==2);
    r.add(Insurance);r.add(Bell);
    r.hp=1;r.gold=10;
    a=play(g,"ppp");
    assert(a.rescued && !a.insured && r.hp==10 && r.aid && r.gold==10);
    r.hp=1;
    a=play(g,"ppp");
    assert(a.insured==10 && r.hp==6 && r.insured && r.gold==0);
    r.hp=32;r.add(Bounty);
    a=play(g,"gggg");
    assert(a.gain==4 && (r.triggers&Marked));
    a=play(g,"ppp");
    assert(a.hit==12 && a.gain==3 && !(r.triggers&Marked));
    r.triggers&=~BoatUsed;
    a=play(g,"pppcgggg");
    assert(a.hit==17 && a.shield==6 && a.gain==11 && !(r.triggers&Marked));
    r.add(Invoice);r.add(Ledger);r.add(Treasury);
    r.gold=40;r.hp=32;
    auto fleet=r.preview(line(r,"gggg"));
    assert(fleet.hit==12 && fleet.shield==12 && fleet.gain==6);
    r.gold=30;
    a=play(g,"gggg");
    assert(a.hit==11 && a.shield==11 && a.gain==6);
    r.gold=9;
    a=play(g,"pppcgggg");
    assert(a.shield==6 && a.gain==15 && a.hit==9 && !(r.triggers&Marked));
    r.day=Leg-1;r.gold=30;
    r.arrive();
    assert(r.cost(r.offers[1])==12 && r.purchase(1) && r.spent==12);
    assert(r.cost(r.offers[0])==7 && r.purchase(0) && r.spent==19);
    assert(!r.reroll() && r.sail(g.meta) && !r.prepared);
    r.enter(0);
    assert(r.shuffle==1+r.has(Compass));
    std::puts("PASS corsair passive and six relics, boat cap, bell priority, purchases and ledger");
}
static void threats() {
    auto g=start();
    auto& r=g.run;
    r.life=r.maxLife=180;
    r.enemy=3;r.round=0;
    auto a=r.preview(line(r,"pppp"));
    assert(a.hit==2 && a.plating==8);
    a=play(g,"ppppc");
    assert(a.unload && a.hit==4 && !a.plating);
    r.enemy=2;r.round=1;r.gold=7;
    assert(play(g,"ppp").stolen==3 && r.recoverable==3 && r.gold==4);
    assert(play(g,"ppp").recovered==3 && r.gold==7 && !r.recoverable);
    r.enemy=1;r.round=0;r.hp=32;
    play(g,"gggg");play(g,"ppp");
    assert(r.damage()==5);
    play(g,"ppp");
    assert(!r.interrupted);
    r.enemy=8;r.round=0;r.hp=32;
    assert(play(g,"ppp").spawn);
    assert(r.summons());
    r.round=2;
    auto p=line(r,"ssss");
    r.board[15]={Crab,6};
    assert(r.preview(p).incoming==16);
    r.enemy=10;r.round=1;r.hp=32;r.life=91;
    assert(r.warnsFury());
    play(g,"pppp");
    assert(r.life*2<=r.maxLife && r.action()==Fury && r.damage()==34);
    assert(r.preview(line(r,"ssss")).rageBroken);
    r.round=1;r.hp=32;r.life=73;
    assert(r.warnsFury());
    play(g,"ppp");
    assert(r.action()==Fury && r.damage()==34);
    a=play(g,"pppcsss");
    assert(a.rageBroken && a.incoming==18 && !r.raging);
    r.day=Leg-1;r.enemy=3;r.round=1;r.add(Harpooner);
    assert(r.node()==Gate && r.preview(line(r,"ppp")).hit==11);
    std::puts("PASS turtle, raider, charge interruption, summoning, heavy claws and boss frenzy");
}
static bool hitCrab(const Run& r,int from,int steps,int used[]) {
    if(steps==4)return true;
    for(int i=0;i<Cells;++i)if(near(from,i) && r.board[i].type==Shot) {
        bool taken=false;
        for(int k=0;k<steps;++k)taken|=used[k]==i;
        if(!taken) {
            used[steps]=i;
            if(hitCrab(r,i,steps+1,used))return true;
        }
    }
    return false;
}
static void armored() {
    auto g=start();
    auto& r=g.run;
    r.day=2*Leg;
    for(int trial=0;trial<180;++trial) {
        r.layout(false);r.refill(Path{},true);
        assert(r.crabs()==2);
        r.shuffle=1;
        for(int shuffle=0;shuffle<2;++shuffle) {
            if(shuffle)assert(r.mix());
            for(int i=0;i<Cells;++i)if(r.board[i].type==Crab) {
                int used[4]={};
                assert(r.board[i].hp==8 && hitCrab(r,i,0,used));
            }
        }
    }
    std::puts("PASS marked 8 HP crabs with a four-shell approach on spawn and shuffle");
}
static bool chainOfThree(const Run& r,Piece color) {
    for(int a=0;a<Cells;++a)if(r.board[a].type==color) {
        int count=0;
        for(int b=0;b<Cells;++b)count+=near(a,b) && r.board[b].type==color;
        if(count>=2)return true;
    }
    return false;
}
static void slam() {
    auto g=start();
    auto& r=g.run;
    r.stage=Chart;r.day=2*Leg-1;r.enter(0);
    assert(r.enemy==8 && r.life==151 && r.damage()==11);
    auto advance=line(r,"ppp");
    auto f=r.preview(advance);
    auto next=r.nextHit(&f);
    assert(next.attack==28 && next.claws==3 && next.action==Slam);
    assert(r.resolve(advance,g.meta,f) && r.summons() && r.action()==Slam);
    assert(chainOfThree(r,Ward) && chainOfThree(r,Shot));
    r.hp=r.maxhp;r.add(Anchor);
    auto p=line(r,"ppp");
    r.board[21]={Crab,8};
    f=r.preview(p);
    assert(!f.parried && f.incoming==31 && f.blocked==4 && f.hurt==27);
    p=line(r,"sss");
    r.board[21]={Crab,8};
    r.board[35]={Ward,0};
    auto starts=r.links(Path{});
    assert(starts.count==2 && starts.lit[0] && starts.lit[2] && !starts.lit[1] && !starts.lit[35]);
    f=r.preview(p);
    assert(f.parried==16 && f.incoming==15 && f.counter==16 && f.blocked==10 && f.hurt==5);
    next=r.nextHit(&f);
    assert(next.action==Pincer && next.claws==14 && f.spawn && next.total()==26);
    r.captain=Warden;
    f=r.preview(p);
    assert(f.counter==23 && f.hull==27);
    p=line(r,"ppppcsss",8);
    f=r.preview(p);
    assert(f.parried==16 && f.counter==28 && !f.fullBlock && f.hurt==2 && f.foe==r.life-28);
    r.life=5;
    p=line(r,"pppp");
    f=r.preview(p);
    assert(!f.incoming && !f.parried && !f.counter && !f.foe);
    r.life=98;
    r.captain=Gunner;
    for(int test=0;test<400;++test) {
        // Exercise a ship with no shields, including deliberately extreme
        // all-cannon layouts and corner crabs that share a firing route.
        for(auto& tile:r.board)tile={test%3?Piece(r.rand(2)?Shot:Coin):Shot,0};
        int a=r.rand(Cells),b=(a+1+r.rand(Cells-1))%Cells;
        r.board[a]=r.board[b]={Crab,8};
        r.reachCrab(a);r.reachCrab(b);
        const auto before=r.rng;
        if(test==0) {
            unsigned char bytes[SaveSize];
            assert(encode(g,bytes,SaveSize) && decode(g,bytes,SaveSize));
        }else r.ensureResponse();
        assert(r.rng==before && chainOfThree(r,Ward) && chainOfThree(r,Shot));
        for(int i:{a,b}) {
            int used[4]={};
            assert(r.board[i].type==Crab && hitCrab(r,i,0,used));
        }
        reload(g);
        r.shuffle=1;
        assert(r.mix() && chainOfThree(r,Ward) && chainOfThree(r,Shot));
    }
    r.classic=1;
    assert(r.action()==NoTalent && !r.summons());
    std::puts("PASS slam warning, parry, stacking counters, follow-up claws and 400 shield rescue boards");
}
static void latePressure() {
    int checked=0;
    for(int hard:{0,1}) {
        auto game=start(Warden,0,hard);
        auto& r=game.run;
        r.stage=Chart;r.day=Stops-1;r.enter(0);
        assert(!r.priorFinale() && r.maxLife==(hard?282:238));
        assert(r.damage()==(hard?32:15) && r.interruptDamage()==(hard?18:16));
        r.hp=r.maxhp;r.round=1;
        assert(r.guard()==(hard?10:8));
        auto parry=line(r,"ssss");
        auto shown=r.preview(parry);
        auto forecast=r.nextHit(&shown);
        assert(forecast.attack==(hard?38:30) && forecast.action==Fury);
        Forecast actual;
        assert(r.resolve(parry,game.meta,actual) && r.action()==Fury && r.links(Path{}).count>=2);
        assert(r.damage()==forecast.attack && r.clawDamage()*r.crabs()==forecast.claws);
        r.life=r.maxLife/2;
        assert(r.damage()==(hard?44:34));
        auto three=line(r,"sss");
        auto four=three;
        r.board[3]={Ward,0};
        assert(!r.preview(three).rageBroken && r.links(three).lit[3]);
        assert(r.push(four,3)==None);
        auto interrupted=r.preview(four);
        assert(interrupted.rageBroken && interrupted.shield==8);
        assert(interrupted.incoming==r.damage()-r.interruptDamage());
        auto combo=r.preview(line(r,"ppppcggg",8));
        assert(combo.rageBroken && combo.incoming==r.damage()-r.interruptDamage());
        for(int n=0;n<300;++n) {
            r.shuffle=1;
            r.layout(false);
            r.refill(Path{},true);
            assert(r.crabs()==2);
            for(auto& t:r.board)if(t.type==Ward)t={Coin,0};
            assert(!r.links(Path{}).count);
            auto rng=r.rng;
            r.ensureResponse();
            assert(r.rng==rng && r.links(Path{}).count>=2);
            for(int shuffle=0;shuffle<2;++shuffle) {
                if(shuffle)assert(r.mix());
                reload(game);
                const auto start=r.links(Path{});
                assert(start.count>=2);
                for(int i=0;i<Cells;++i) {
                    if(r.board[i].type==Crab) {
                        int used[4]={};
                        assert(hitCrab(r,i,0,used));
                    }
                    if(!start.lit[i])continue;
                    Path path;
                    assert(r.push(path,i)==None);
                    while(path.len<4) {
                        const auto options=r.links(path);
                        int j=0;
                        while(j<Cells && !options.lit[j])++j;
                        assert(j<Cells && r.push(path,j)==None);
                    }
                    const auto f=r.preview(path);
                    assert(f.valid() && f.rageBroken && f.kinds[Ward]==4);
                }
                ++checked;
            }
        }
        r.maxLife=hard?223:204;r.life=r.maxLife/2;
        assert(r.priorFinale() && r.damage()==(hard?28:26) && r.interruptDamage()==10);
        r.round=1;r.raging=0;
        assert(r.guard()==6 && r.damage()==(hard?20:18));
        reload(game);
    }
    std::printf("PASS %d heavy-attack boards, pressure, legal four-ward starts and legacy attack values\n",checked);
}
static void reefTactics() {
    int boards=0;
    for(int high:{0,1})for(int who:{Gunner,Warden,Corsair})for(int foe:{1,4,5,6,7,9}) {
        auto g=start(who,0,high);
        auto& r=g.run;
        r.stage=Chart;r.day=2*Leg;
        int lane=0;
        while(r.route[r.day][lane]!=(foe==9?Elite:Hunt))++lane;
        r.lineup[r.day][lane]=foe;
        const int attack=r.openingAttack(lane,0),hull=r.encounterLife(lane);
        r.enter(lane);
        assert(r.reefRules() && r.deepWater() && r.damage()==attack && r.maxLife==hull);
        assert(r.life==foes[foe].hull+42+20*high+(foe==9?15:foe==4||foe==6||foe==1?22:8));
        auto old=g;
        old.run.triggers&=~(ReefRules|TideRules|HighRules);
        old.run.life=old.run.maxLife=foes[foe].hull+42+15*high+15*(foe==9);
        reload(old);
        assert(!old.run.reefRules() && !old.run.deepWater() && old.run.clawDamage()==3);
        assert(attack-old.run.damage()==2+high+high*(foe==9)+(foe==1 || foe==4)+2*(foe==4)+BiteBonus*(foe==5));
        assert(!old.run.responseLength());
        if(foe==4) {
            assert(r.action()==InkClaw && r.clawDamage()==7 && r.summons());
            assert(old.run.action()==Arrival);
            auto p=line(r,"ppppc",8);r.board[35]={Crab,8};
            Report log;
            auto result=r.preview(p,&log);
            assert(result.kills==1 && result.incoming==attack+7 && result.spawn);
            assert(log.amount[Report::Wound][Report::Claws]==7);
            assert(r.nextHit(&result).claws==14);
            auto safe=line(r,"ppppcppppc",8);
            auto v=r.preview(safe);assert(v.valid() && v.kills==2 && v.incoming==attack);
        }
        if(foe!=5)continue;
        assert(r.action()==Bite && r.responseLength()==4 && old.run.action()==NoTalent);
        assert(r.nextHit().action==NoTalent && r.links(Path{}).count>=2);
        for(const char* test:{"ppp","sss","pppp","ssss","gggg","rrrr","ppppcsss"}) {
            auto p=line(r,test,8);
            auto trial=r.preview(p);
            assert(trial.valid());
            bool match=trial.kinds[Shot]>=4 || trial.kinds[Ward]>=4;
            assert(trial.deflected==(match?BiteBonus:0) && trial.incoming==attack-trial.deflected);
            Report log;
            auto actual=r.preview(p,&log);
            audit(r,actual,log);
            assert(log.amount[Report::Wound][Report::RepelBite]==-actual.deflected);
            if(who==Warden && trial.kinds[Ward]==4)
                assert(trial.counter==6 && log.amount[Report::Counter][Report::StrongBlock]==2);
        }
        auto wards=line(old.run,"ssss");
        auto oldMove=old.run.preview(wards);
        assert(!oldMove.deflected && oldMove.counter==(who==Warden?4:0));
        assert(r.nextHit().action==NoTalent);
        r.round=1;
        assert(!r.responseLength() && r.action()==NoTalent && r.nextHit().action==Bite);
        r.round=2;
        assert(r.action()==Bite);
        for(int i=0;i<160;++i) {
            r.rng=1234567u+i*909u;
            r.layout(false);
            if(i%3==1)for(auto& t:r.board)if(t.type!=Crab)t={Coin,0};
            r.ensureRoute();
            const auto seed=r.rng;
            r.ensureResponse();
            assert(r.rng==seed && chainOfThree(r,Shot));
            const auto choices=r.links(Path{});
            assert(choices.count>=2);
            for(int j=0;j<Cells;++j)if(choices.lit[j]) {
                auto color=r.board[j].type;
                assert(color==Ward || color==Shot);
                Path p;
                assert(r.push(p,j)==None);
                while(p.len<4) {
                    auto next=r.links(p);
                    int k=0;
                    while(k<Cells && (!next.lit[k] || r.board[k].type!=color))++k;
                    assert(k<Cells && r.push(p,k)==None);
                }
                auto f=r.preview(p);
                assert(f.valid() && f.deflected==BiteBonus);
            }
            reload(g);
            ++boards;
        }
    }
    auto w=start(Warden);
    auto& r=w.run;
    r.add(Anchor);
    r.kit=ShieldKit;
    assert(!r.preview(line(r,"gggg")).counter);
    auto combo=r.preview(line(r,"pppcssss"));
    assert(combo.blocked==8 && combo.counter==10);
    r.triggers&=~(ReefRules|TideRules);
    assert(r.preview(line(r,"pppcssss")).counter==8);
    std::printf("PASS %d bite boards, ink claws, exact enemy previews, active block threshold and v3 resume\n",boards);
}
static void rivalTactics() {
    int checks=0;
    for(int hard=0;hard<2;++hard)for(int enemy:{6,9})for(int who:{Gunner,Warden,Corsair}) {
        Game first=start(who,0,hard);
        auto& r=first.run;
        r.stage=Chart;
        r.day=2*Leg;
        int lane=0;
        while(lane<3 && r.route[r.day][lane]!=(enemy==9?Elite:Hunt))++lane;
        assert(lane<3);
        r.lineup[r.day][lane]=enemy;
        const int beat=enemy==9?1:2;
        int announced=r.openingAttack(lane,beat);
        r.enter(lane);
        assert(r.rivalSkills());
        r.round=beat-1;
        Path p=line(r,"ppp");
        auto plan=r.preview(p);
        auto next=r.nextHit(&plan);
        assert(next.attack==announced && next.action==(enemy==9?Crash:Pursuit));
        assert(r.resolve(p,first.meta,plan));
        assert(r.damage()==announced && r.guard()==(enemy==9?2:0));
        assert(r.links(Path{}).count>=2);
        const Piece counter=enemy==9?Fix:Coin;
        assert(r.responseLength()==3 && r.responsePiece()==counter);
        auto prior=first;
        prior.run.triggers&=~RivalSkills;
        reload(prior);
        assert(!prior.run.rivalSkills() && prior.run.responseLength()==0);
        assert(prior.run.damage()==announced-(enemy==9?CrashBonus:PursuitBonus));
        assert(prior.run.action()==(enemy==9?Bulwark:Plunder));
        for(int i=0;i<100;++i) {
            r.layout(false);
            r.refill({},true);
            for(auto& t:r.board)if(t.type==counter)t={Shot,0};
            const auto rng=r.rng;
            r.ensureResponse();
            assert(r.rng==rng && r.crabs()==2);
            r.shuffle=1;
            for(int mix=0;mix<2;++mix) {
                if(mix)assert(r.mix());
                reload(first);
                assert(r.links(Path{}).count>=2);
                for(int j=0;j<Cells;++j) {
                    if(r.board[j].type==Crab) {
                        int used[4]={};assert(hitCrab(r,j,0,used));
                    }
                    if(!r.links(Path{}).lit[j])continue;
                    Path path;
                    assert(r.board[j].type==counter && r.push(path,j)==None);
                    while(path.len<3) {
                        const auto links=r.links(path);
                        int n=0;while(n<Cells && !links.lit[n])++n;
                        assert(n<Cells && r.push(path,n)==None);
                    }
                    auto f=r.preview(path);
                    assert(f.valid() && f.deflected==(enemy==9?9:LureReduction));
                    assert(f.incoming==announced+6-f.deflected && !f.stolen);
                }
                ++checks;
            }
        }
        r.hp=r.maxhp;r.gold=30;
        auto regular=r.preview(line(r,"ppp"));
        assert(!regular.deflected && regular.incoming==announced);
        assert(regular.stolen==(enemy==6?2:0));
        if(enemy==9) {
            auto full=r.preview(line(r,"rrrrrr"));
            assert(full.deflected==BraceCap && !full.heal && full.overflow==12);
            r.hp-=8;
            auto combo=play(first,"ppppcrrrr",8);
            assert(combo.deflected==12 && !combo.overflow && combo.heal==8 && combo.incoming==announced-12);
        }else {
            auto combo=play(first,"ppppcggg",8);
            assert(combo.deflected==12 && !combo.stolen && !combo.gain && combo.charge==3);
            assert(combo.incoming==announced-12);
        }
        assert(!r.responseLength());
        reload(first);
    }
    std::printf("PASS %d whale and ray boards, forecasts, equipment, overrepair, plunder, new and prior saves\n",checks);
}
static void rewards() {
    for(int c=0;c<3;++c)for(int t=0;t<=2;++t) {
        auto g=start(c,t);
        auto& r=g.run;
        int permits=0;
        for(int i=0;i<PerCaptain;++i)permits+=perks[exclusive(c,i)].tier<=r.mastery;
        assert(permits==4+t);
        r.life=1;
        play(g,"ppp");
        const auto& offers=r.offers;
        auto personal=[&](int item){return item>=exclusive(c) && item<exclusive(c+1) && perks[item].tier<=t;};
        assert(personal(offers[0]) && personal(offers[1]) && offers[2]<CrewCount);
        assert(branchOf(offers[0])==0 && branchOf(offers[1])==1);
        const int left=g.meta.light,coins=r.gold;
        assert(!r.useLight(g.meta));
        assert(r.reroll() && !r.reroll() && r.gold==coins-4*(t==0));
        assert(r.useLight(g.meta) && g.meta.light==left-1 && r.lightSpent==1);
        reload(g);
        assert(!r.useLight(g.meta) && !r.reroll());
        int taken=offers[0];
        assert(r.pick(0,g.meta) && r.has(taken));
        assert((t>0)==(r.rescue>=0));
        int saved=r.promised;
        const int abandoned=r.rescue;
        int lane=0;while(lane<Lanes && r.route[1][lane]!=Wreck)++lane;
        r.enter(lane);
        assert(r.stage==Salvage && (t==0 || r.offers[0]==abandoned));
        assert(r.pick(1,g.meta));r.day=Leg-1;r.enter(0);
        assert(r.node()==Gate && r.enemy==3);
        r.life=1;play(g,"pppppc");
        assert(personal(offers[0]) && personal(offers[1]) && offers[0]!=offers[1]);
        assert(offers[2]>=CrewCount && offers[2]<CommonCount);
        assert(r.pick(0,g.meta) && r.stage==Camp && r.day==Leg-1);
        assert(offers[0]<CrewCount && offers[1]>=CrewCount && offers[1]<CommonCount && personal(offers[2]));
        if(t==2)assert(saved==offers[2]);
        reload(g);
        assert(r.relax(Improve,Ward) && !r.relax(Repairs) && r.upgrades[Ward]==1);
        assert(r.purchase(0) && !r.purchase(0));
        reload(g);
        assert(!r.relax(Provisions) && r.sail(g.meta) && r.day==Leg);
        assert(r.stage==Chart && !r.sail(g.meta));
        lane=0;while(lane<Lanes && r.route[Leg][lane]!=Hunt)++lane;
        r.enter(lane);r.life=1;play(g,"ppp");
        r.gold=0;r.redrafts=0;
        g.meta.light=0;
        assert(!r.useLight(g.meta));
        g.meta.light=2;
        assert(r.useLight(g.meta) && g.meta.light==1);
        r.seen=r.seenUnique=0xffffffffu;r.lightRoll=0;
        assert(!r.useLight(g.meta) && g.meta.light==1);
    }
    std::puts("PASS all tiers, two starting branches, stock, previews, rest, lamp rerolls, reload");
}
static void sets() {
    for(int who=0;who<3;++who)for(int kind=0;kind<2;++kind) {
        auto game=start(who,2);
        auto& r=game.run;
        for(int s=0;s<3;++s) {
            int id=branchItem(who,kind,s);
            assert(branchOf(id)==kind && (perks[id].tier>0)==(s==2));
            if(s==2)assert(unlockItem(who,perks[id].tier)==id);
            else r.add(id);
        }
        r.promised=-1;r.day=2*Leg-1;r.stage=Prize;r.triggers&=~DeepTriggers;r.life=0;
        r.offer();
        assert(r.offers[0]==branchItem(who,kind,2));
        assert(r.pick(1,game.meta) && r.stage==Camp && r.offers[2]>=CommonCount);
        int original=r.offers[2],tickets=r.redrafts;
        r.gold=70;
        assert(r.relax(Improve,Ward) && r.reroll() && !r.reroll());
        assert(r.offers[2]>=CommonCount && r.offers[2]!=original && r.redrafts==tickets-1);
        assert(!r.relax(Provisions) && r.upgrades[Ward]==1 && !r.spent && r.gold==70);
        reload(game);
        assert(r.purchase(2) && r.gold==56 && !r.reroll() && !r.canUseLight());
    }
    std::puts("PASS both branches for all captains, second guardian, camp stock, refresh and saved rest");
}
static void scarce() {
    for(int who=Gunner;who<=Corsair;++who) {
        Game g=start(who);
        auto& r=g.run;
        // Exhaust every open personal and common relic. The remaining three
        // unowned base crew are the only legal fallback. A roll has no value.
        for(int i=0;i<ItemCount;++i)if(!perks[i].tier && i>=3)r.add(i);
        assert(r.count()==9+6+4);
        r.day=2*Leg-1;r.stage=Prize;r.triggers&=~DeepTriggers;r.offer();
        reload(g);
        assert(!r.alternative());
        for(int id:r.offers)assert(unsigned(id)<3);
        r.gold=2;
        auto before=g;
        assert(!r.reroll() && !r.useLight(g.meta) && !std::memcmp(&g,&before,sizeof g));
        // A full hull must not consume a rest or a salvage choice.
        r.day=Leg-1;r.arrive();
        assert(r.hp==r.maxhp && !r.canRest(Repairs) && !r.relax(Repairs) && !r.rest);
        assert(r.relax(Improve,Fix) && r.upgrades[Fix]==1);
        r.stage=Salvage;
        assert(!r.canPick(2) && !r.pick(2,g.meta) && r.stage==Salvage);
        assert(!r.canPick(-1) && !r.canPick(3) && !r.canRest(Repairs));
        --r.hp;
        assert(r.pick(2,g.meta) && r.hp==r.maxhp);
    }
    std::puts("PASS depleted pools fall back to unowned crew, no empty paid roll or wasted repairs");
}
static void lateRewards() {
    int checked=0;
    // Exhaust different combinations of crew, relics and captain gear, then
    // compare the chart with the actual first offer for every applicable fork.
    for(int who:{Gunner,Warden,Corsair})for(int level:{0,1,2})for(int mask=0;mask<8;++mask) {
        auto initial=start(who,level);
        auto& r=initial.run;
        r.stage=Chart;
        for(int i=0;i<ItemCount;++i)
            if((mask & (i<CrewCount?1:i<CommonCount?2:4)) && perks[i].tier<=level)r.add(i);
        r.promised=-1;
        for(int d=1;d<Stops-1;++d) {
            r.day=d;r.scout();
            for(int side=0;side<r.lanes();++side) {
                const int n=r.route[d][side];
                if(!battleNode(n) && n!=Wreck && n!=Squall)continue;
                auto checkpoint=initial;
                const auto expected=r.rewardKind(n);
                assert(!std::memcmp(&checkpoint,&initial,sizeof initial));
                auto& v=checkpoint.run;
                v.enter(side);
                if(v.stage==Fight){v.stage=Prize;v.life=0;v.offer();}
                int first=v.offers[0];
                assert(expected==(first<0?RewardKind::Supplies:first<CrewCount?RewardKind::Crew:RewardKind::Treasure));
                ++checked;
            }
        }
    }
    for(int role=0;role<3;++role) {
        auto base=start(role);
        auto& r=base.run;
        for(int i=0;i<ItemCount;++i)if(!perks[i].tier)r.add(i);
        r.stage=Prize;r.triggers&=~DeepTriggers;r.life=0;r.day=2*Leg;
        r.offer();
        assert(!r.alternative() && r.supplyCard(-1)==SupplyCard::Item && r.supplyCard(3)==SupplyCard::Item);
        assert(r.supplyCard(0)==SupplyCard::Pay && r.supplyCard(1)==SupplyCard::Powder);
        assert(r.supplyCard(2)==SupplyCard::Shields);
        reload(base);
        for(int i=0;i<3;++i) {
            auto g=base;
            auto& v=g.run;
            assert(v.pick(i,g.meta));
            assert(v.redrafts==r.redrafts && v.gold==r.gold+6*(i==0));
            assert(v.kit==(i==0?NoKit:i==1?PowderKit:ShieldKit));
            reload(g);
            v.day=Stops-1;v.enter(0);
            auto unprepared=v;
            unprepared.kit=NoKit;
            auto p=line(v,"pppp");line(unprepared,"pppp");
            auto f=v.preview(p),old=unprepared.preview(p);
            assert(f.shield==old.shield+8*(i==2) && f.hit==old.hit+6*(i==1));
            assert(v.resolve(p,g.meta,f) && !v.kit);
        }
        --r.hp;
        assert(r.supplyCard(1)==SupplyCard::Planks);
        auto repair=base;
        assert(repair.run.pick(1,repair.meta) && repair.run.hp==r.maxhp && repair.run.gold==r.gold+2);
        for(int n:{Salvage,Storm}) {
            auto g=base;
            auto& v=g.run;
            v.stage=Stage(n);v.offer();
            const int cost=n==Salvage?4:7;
            v.hp=cost;
            assert(!v.pick(0,g.meta));
            ++v.hp;
            int available=g.meta.light;
            assert(v.pick(0,g.meta) && v.hp==1 && v.stars==(n==Salvage?2:3) && !v.redrafts);
            assert(g.meta.light==available);
            reload(g);v.finish(g.meta,false);
            assert(g.meta.light==available+v.stars);
        }
        auto fresh=start(role);
        auto& late=fresh.run;
        late.day=2*Leg+6;late.stage=Prize;
        for(int i=0;i<3;++i)if(late.route[late.day][i]==Escort)late.choice[late.day]=i;
        assert(late.node()==Escort);
        late.offer();
        assert(late.supplyCard(2)==SupplyCard::Draft);
        late.redrafts=2;
        assert(late.supplyCard(2)==SupplyCard::Shields);
    }
    std::printf("PASS %d chart rewards, full-hull powder, late shields, one-shot kits and rescue lamps\n",checked);
}
static void deepShops() {
    // A deep merchant can sell locked common items at a premium. It must
    // never open another captain's pool or raise the port's permanent ranks.
    for(int who:{Gunner,Warden,Corsair}) {
        auto sample=start(who);
        auto& r=sample.run;
        r.stage=Chart;r.triggers&=~DeepTriggers;r.day=2*Leg+7;
        for(int i=0;i<CommonCount;++i)if(!perks[i].tier)r.add(i);
        int lane=0;while(lane<Lanes && r.route[r.day][lane]!=Market)++lane;
        r.enter(lane);
        assert(r.stage==Trade && !r.classic);
        for(int n=0;n<3;++n) {
            int offer=r.offers[n];
            assert(r.imported(offer) && unsigned(offer)<CommonCount && perks[offer].tier>0);
            assert(r.price(n)==(n==1?24:14));
            auto shop=sample;auto& t=shop.run;
            t.gold=t.price(n)-1;
            const auto prior=shop;
            assert(!t.purchase(n) && !std::memcmp(&prior,&shop,sizeof shop));
            ++t.gold;
            assert(t.purchase(n) && t.has(offer) && t.spentAtSea && !t.gold);
            reload(shop);
            assert(!t.service(n) && !t.purchase(n) && !t.reroll());
            assert(t.pick(0,shop.meta) && !t.imported(offer));
            reload(shop);
            t.begin(771u,who,shop.meta,0);
            assert(!t.has(offer) && !t.tier[1] && !t.tier[2]);
        }
        r.gold=50;
        assert(r.alternative() && r.reroll() && r.gold==46 && !r.reroll());
        reload(sample);
        for(int i=0;i<CommonCount;++i)r.add(i);
        r.offer();r.marketRoll=0;
        assert(!r.alternative() && !r.reroll());
        for(int n:{0,1,2}) {
            auto shop=sample;auto& t=shop.run;
            const auto port=shop.meta;
            const int before=t.stars;
            t.gold=t.price(n);
            assert(t.service(n) && t.canPurchase(n) && t.purchase(n) && !t.gold);
            assert(t.stars==before+(n==2) && t.kit==(n==2?0:n+1));
            assert(!std::memcmp(&port,&shop.meta,sizeof port));
            t.gold=80;
            for(int i=0;i<3;++i)assert(!t.purchase(i));
            reload(shop);
            assert(t.pick(0,shop.meta) && !t.spentAtSea);
            t.finish(shop.meta,false);
            assert(shop.meta.light==port.light+before+(n==2));
        }
        r.kit=ShieldKit;
        assert(!r.canPurchase(1) && !r.purchase(1) && r.gold==46);
        assert(r.purchase(0) && r.kit==PowderKit && r.gold==40);
        r.spentAtSea=0;r.day=Leg+7;r.kit=NoKit;
        assert(!r.imported(Medic) && !r.imported(Lamp));
        r.classic=1;r.day=4;
        assert(!r.service(2) && !r.canPurchase(2));
    }
    std::puts("PASS off-shore prices, locked pools, exhausted merchant services and duplicate purchases");
}
static void routes() {
    int shown=0,battles=0;
    for(int seed=1;seed<=60;++seed) {
        Game g;
        g.meta.voyages=g.meta.wins=1;
        g.meta.beacon=2;
        auto& r=g.run;
        r.begin(seed*983u,seed%3,g.meta,seed%2);
        assert(!r.classic && r.stops()==30 && r.leg()==10 && r.stage==Chart);
        int merchants=0,choices=0;
        for(int day=0;day<Stops;++day) {
            r.day=day;r.scout();
            const bool boss=(day+1)%10==0;
            assert(r.lanes()==(boss?1:3) && r.sector()==day/10);
            auto bad=g;
            bad.run.enter(r.lanes());
            assert(!std::memcmp(&g,&bad,sizeof g));
            if(!boss)++choices;
            for(int j=0;j<r.lanes();++j) {
                Game branch=g;
                auto& v=branch.run;
                for(int k=0;k<j;++k)assert(v.route[day][k]!=v.route[day][j]);
                const int n=v.route[day][j];
                assert(boss==bossNode(n));
                if(n==Market)++merchants;
                int hp=r.encounterLife(j),attack=r.openingAttack(j,0);
                v.enter(j);
                assert(v.node()==n && v.stage!=Chart);
                reload(branch);
                if(battleNode(n)) {
                    assert(v.life==hp && v.enemy==v.lineup[day][j] && v.damage()==attack);
                    assert(v.pressure()==0);
                    v.round=3;
                    assert(v.pressure()==(boss?2:1)+(v.risingTide() && v.day==2*Leg-1));
                    v.round=30;
                    assert(v.pressure()==(v.risingTide() && v.sector() && v.node()!=Finale?7:6));
                    ++battles;
                }else if(n==Market) {
                    v.gold=100;v.hp=10;
                    assert(v.purchase(1) && v.spentAtSea && !v.purchase(0) && !v.reroll());
                    reload(branch);
                    const int afterBuy=v.hp;
                    assert(!v.purchase(2) && v.purchase(3) && v.hp==afterBuy+8 && v.gold==82);
                    assert(v.pick(0,branch.meta) && !v.spentAtSea);
                }else {
                    int count=0;
                    for(int pick=0;pick<3;++pick)if(v.canPick(pick)) {
                        auto outcome=branch;
                        assert(outcome.run.pick(pick,outcome.meta));
                        assert(outcome.run.stage==Chart && outcome.run.day==day+1);
                        if(n==Beacon && pick<2)assert(outcome.run.kit==1+pick);
                        reload(outcome);
                        ++count;
                    }
                    assert(count>=2);
                }
                ++shown;
            }
            if(boss){assert(merchants==2 && choices==9);merchants=choices=0;}
        }
        assert(choices==0 && merchants==0);
    }
    // The tower upgrade survives all noncombat stops and is never spent by
    // preview, shuffle or an invalid path.
    for(int kit:{PowderKit,ShieldKit}) {
        auto g=start();
        auto& r=g.run;
        r.kit=kit;
        r.life=r.maxLife=70;
        auto p=line(r,"ppp");
        assert(r.preview(p).hit==(kit==PowderKit?12:6));
        assert(r.openingShield()==(kit==ShieldKit?8:0));
        assert(r.mix() && r.kit==kit);
        auto f=play(g,"sss");
        assert(f.shield==(kit==ShieldKit?14:6));
        assert(r.kit==(kit==PowderKit?PowderKit:NoKit));
        assert(play(g,"ppp").hit==(kit==PowderKit?12:6));
        assert(!r.kit && play(g,"ppp").hit==6);
    }
    std::printf("PASS %d selectable destinations, %d fight previews, guaranteed stores and supply consumption\n",shown,battles);
}
static void playedSaves() {
    for(const char* name:{"v2-first","v2-camp","v2-end","v3-boss","v3-win"}) {
        char file[120];std::snprintf(file,sizeof file,"tests/fixtures/%s.bin",name);
        FILE* input=std::fopen(file,"rb");
        unsigned char bytes[SaveSize];
        assert(input && std::fread(bytes,1,SaveSize,input)==SaveSize);
        std::fclose(input);
        Game g;
        assert(decode(g,bytes,sizeof bytes));
        auto& r=g.run;
        assert(r.stops()==(name[1]=='2'?9:30) && !g.audio);
        if(r.stage==End) {
            const auto before=g;
            r.finish(g.meta,true);
            assert(!std::memcmp(&before,&g,sizeof g));
            r.begin(582,Gunner,g.meta,0);
            assert(r.stops()==30 && g.meta.light==before.meta.light);
        }else if(r.stage==Camp) {
            assert(r.day==2 && r.gold==13 && r.hp==27 && r.relax(Improve,Ward) && r.sail(g.meta));
            assert(r.day==3 && r.sector()==1 && r.stops()==9);
        }else {
            assert(r.stage==Fight && (r.classic?r.day==0:r.day==29));
            Path best;
            Forecast f;
            assert(r.hint(best) && r.resolve(best,g.meta,f));
            if(!r.classic)assert(r.stage==End && r.win && r.gold==224 && r.payout==54);
        }
        reload(g);
    }
    std::puts("PASS shipped v2 and v3 ARM saves, battle, camp, settlement, v3 restart");
}
static void campaigns() {
    int rolls=0,ports=0,checks=0,wins=0,intents=0;
    for(int k=0;k<234;++k) {
        Game g;
        auto& m=g.meta;
        m.light=400;m.wins=m.voyages=1;
        for(int i=0;i<Buildings;++i)
            for(int tier=0;tier<(k/3+i)%3;++tier)assert(m.buy(i));
        auto& r=g.run;
        int balance=m.light;
        if(k>=180){m.voyages=m.wins=2;m.flags=9;}
        r.begin(731u+11173u*k,k%3,m,k>=180?BlackTide:k/9%2,m.station?1+k%(m.station+1):0);
        int visited=0;
        auto commit=[&](){
            reload(g);++checks;
            assert(m.light==balance-r.lightSpent+(r.stage==End?r.payout:0));
        };
        auto refresh=[&](bool lamp) {
            auto before=g;
            const bool changed=lamp?r.useLight(m):r.reroll();
            if(!changed) {
                assert(!std::memcmp(&g,&before,sizeof g));
                return;
            }
            bool fresh=false;
            for(int id:r.offers) {
                if(id<0)continue;
                assert(unsigned(id)<ItemCount && !r.has(id));
                auto seen=id<CommonCount?before.run.seen:before.run.seenUnique;
                fresh|=!(seen&(uint32_t(1)<<(id%CommonCount)));
            }
            assert(fresh);
            if(lamp) {
                ++rolls;
                assert(m.light==before.meta.light-1 && !r.useLight(m) && !r.reroll());
            }else assert(before.run.gold-r.gold==before.run.draftFee() && !r.reroll());
            commit();
        };
        for(int step=0;step<400 && r.stage!=End;++step) {
            commit();
            if(r.stage==Chart) {
                assert(r.sector()==visited);
                r.enter((r.day+k/3)%r.lanes());
            }else if(r.stage==Fight) {
                if(r.shuffle && r.round==1 && k%2) {
                    assert(r.mix());commit();
                }
                Path path;Forecast result;
                assert(r.hint(path));
                const auto before=g;
                const Forecast move=r.preview(path);
                const Intent next=r.nextHit(&move);
                assert(!std::memcmp(&before,&g,sizeof g));
                Report report;
                assert(r.resolve(path,m,result,&report));
                assert(!std::memcmp(&move,&result,sizeof move));
                audit(before.run,result,report);
                if(r.stage==Fight) {
                    assert(next.attack==r.damage() && next.claws==r.crabs()*r.clawDamage());
                    assert(next.action==r.action() && next.plating==r.guard()+r.crabArmor(r.crabs()) && next.second==r.secondPhase());
                    ++intents;
                }else assert(next.total()==0);
            }else if(r.stage==Prize) {
                refresh(false);refresh(true);
                assert(r.pick((k+r.day)%3,m));
            }else if(r.stage==Camp) {
                ++ports;
                assert(r.day==Leg*(visited+1)-1 && !r.rest && !r.spent);
                ++visited;
                auto rest=[&](){
                    const int kind=1+(k/3+visited)%3;
                    assert(r.relax(r.canRest(kind)?kind:Improve,(k+visited)%4));
                    assert(!r.relax(Provisions));commit();
                };
                if(k%2)rest();
                for(int j:{2,0,1}) {
                    int item=r.offers[j],price=r.cost(item),gold=r.gold;
                    if(!r.purchase(j))continue;
                    assert(!r.purchase(j) && r.has(item) && r.gold==gold-price);
                    commit();
                }
                if(!(k%2))rest();
                assert(r.sail(m));
            }else if(r.stage==Trade) {
                if(k%2){r.purchase(1);r.purchase(3);}
                assert(r.pick(0,m));
            }else if(!r.pick((k/3+r.day)%3,m) && !r.pick(1,m))assert(r.pick(2,m));
        }
        commit();
        assert(r.stage==End && r.converted==r.gold/10 && visited<=2);
        if(r.win){assert(visited==2 && r.day==Stops-1);++wins;}
    }
    assert(ports && rolls && wins>0 && wins<234 && intents>1000);
    std::printf("PASS %d post-gesture forecasts matched the next live turn\n",intents);
    std::printf("PASS 234 mixed voyages (54 Black Tide), %d lamp purchases, %d ports, %d save restores, %d cleared\n",
                rolls,ports,checks,wins);
}
static void twoPorts() {
    for(Piece kind:{Shot,Ward,Fix,Coin}) {
        auto g=start(Warden);
        auto& r=g.run;
        const int unit=kind==Coin?1:2;
        const char* trio=kind==Shot?"ppp":kind==Ward?"sss":kind==Fix?"rrr":"ggg";
        const char* five=kind==Shot?"ppppp":kind==Ward?"sssss":kind==Fix?"rrrrr":"ggggg";
        for(int rank=0;rank<=2;++rank) {
            if(rank) {
                r.day=rank*Leg-1;r.triggers&=~DeepTriggers;r.arrive();
                assert(r.relax(Improve,kind) && !r.relax(Improve,kind));
                reload(g);
                assert(r.sail(g.meta));
                r.enter(0);
                reload(g);
            }
            r.enemy=0;r.hp=5;r.life=r.maxLife=90;
            assert(r.stats().perTile(kind)==unit && r.segmentBonus(kind)==(kind==Coin?0:2*rank));
            for(Piece other:{Shot,Ward,Fix,Coin})if(other!=kind)assert(!r.segmentBonus(other));
            for(int n:{3,5}) {
                auto f=r.preview(line(r,n==3?trio:five));
                int value=kind==Shot?f.raw:kind==Ward?f.shield:kind==Fix?f.heal:f.charge;
                assert(f.valid() && value==n*unit+(kind==Coin?1:2)*rank);
            }
        }
        if(kind==Shot) {
            auto f=r.preview(line(r,"pppcppp"));
            assert(f.hit==14 && f.used==6);
            r.captain=Gunner;
            assert(r.preview(line(r,"pppcppp")).hit==20);
            r.add(Keg);
            assert(r.stats().perTile(Shot)==3 && r.preview(line(r,"ppp")).hit==13);
        }
        if(kind==Ward) {
            r.add(Tank);r.hp=r.maxhp;
            auto f=play(g,"pppcssss");
            assert(f.shield==16 && f.blocked==8 && f.reserve==6 && r.openingShield()==6);
            f=play(g,"ppp");
            assert(f.shield==6 && f.blocked==3 && !r.openingShield());
            r.add(Keel);r.hp=r.maxhp/2;
            assert(r.openingShield()==4);
            r.prepared=1;
            assert(r.openingShield()==10 && r.preview(line(r,"sss")).shield==20);
        }
        r.begin(345,Gunner,g.meta,0);
        assert(!r.segmentBonus(kind) && !r.openingShield());
    }
    std::puts("PASS two port upgrades for every tile, 3/5 chains, separate segments, shield carry and new run");
}
static void nightVoyages() {
    Game g;
    auto& m=g.meta;
    auto& r=g.run;
    unsigned char bytes[SaveSize];
    Game copy;
    r.begin(54,Gunner,m,BlackTide,NoSupply,0);
    assert(!r.hard && !m.badgeCount()); // Exercise original v3/v4 writers too.
    assert(encode(g,bytes,sizeof bytes) && bytes[4]==3);
    bytes[4]=4;
    assert(!decode(copy,bytes,sizeof bytes));
    for(int tide=Calm;tide<=BlackTide;++tide) {
        assert(tide==m.lastTide());
        for(int who=0;who<3;++who) {
            int at=m.badgeCount();
            assert(!m.marked(who,tide));
            r.begin(54,who,m,tide,NoSupply,NavProfile); // Legacy badges without v8 history.
            assert(r.hard==tide);
            r.gold=37;r.stars=9;
            r.finish(m,true);
            assert(r.payout==17+(tide==BlackTide?12:tide==High?4:0));
            assert(m.badgeCount()==at+1 && m.marked(who,tide));
            reload(g);
            if(tide==Calm) {
                r.begin(54,who,m,BlackTide);
                assert(r.hard==High && !r.bossBoost());
            }
        }
    }
    assert(m.flags==BadgeMask && m.badgeCount()==9);
    r.begin(54,Corsair,m,Calm,NoSupply,0);
    assert(encode(g,bytes,sizeof bytes) && bytes[4]==4);
    bytes[4]=3;
    assert(!decode(copy,bytes,sizeof bytes));
    m.flags=9;
    r.begin(54,Gunner,m,BlackTide,NoSupply,0);
    assert(encode(g,bytes,sizeof bytes) && bytes[4]==4);
    bytes[4]=3;
    assert(!decode(copy,bytes,sizeof bytes));
    auto locked=g;locked.meta.flags=1;
    assert(!encode(locked,bytes,sizeof bytes));
    assert(!m.marked(3,Calm) && !m.marked(Gunner,-1));
    constexpr int hp[]={71,185,300};
    constexpr int base[][3]={{14,7,11},{16,33,17},{29,32,45}};
    for(int sea=0;sea<Sectors;++sea) {
        const int first=sea*Leg,end=first+Leg-1;
        r.day=first;
        assert(!r.elitesCleared() && r.bossBoost()==4);
        for(int count=0;count<=5;++count) {
            int victories=0;
            for(int i=first;i<end;++i) {
                r.day=i;
                assert(r.elitesCleared()==victories);
                int selected=0;
                for(int j=0;j<Lanes;++j)if(r.route[i][j]==Elite) {
                    if(victories<count){selected=j;++victories;}
                    else selected=(j+1)%Lanes;
                }
                r.choice[i]=selected;
            }
            assert(victories==count);
            r.day=end;
            const int bonus=count?count==1?2:0:4;
            const int reinforcements=sea==1?hi(0,count-2):0;
            const int life=hp[sea]+12*reinforcements;
            assert(r.clawSupport()==reinforcements);
            assert(r.bossBoost()==bonus && r.encounterLife()==life);
            reload(g);
            auto test=g;
            auto& b=test.run;
            b.enter(0);
            assert(b.life==life && b.bossBoost()==bonus);
            for(int j=0;j<12;++j) {
                b.round=j;
                b.raging=sea==2 && j%3==2;
                int attack=base[sea][j%3]+bonus+2*reinforcements;
                assert(b.openingAttack(0,j%3)==attack);
                assert(b.damage()==attack+lo(9,j/3*3));
                if(sea==2 && j%3==1) {
                    assert(b.guard()==12 && b.nextHit().attack==45+bonus+b.pressure());
                    assert(b.nextHit().action==Fury);
                }
            }
            if(sea==2) {
                b.round=2;b.life=142;
                auto f=b.preview(line(b,"ssss"));
                assert(b.surge()==52+bonus && b.damage()==b.surge());
                assert(f.rageBroken && f.incoming==b.damage()-21);
                Intent next=b.nextHit(&f);
                assert(next.attack==29+bonus+3+7 && next.second);
                assert(b.resolve(line(b,"ssss"),test.meta,f));
                assert(next.attack==b.damage());
                reload(test);
            }
        }
    }
    r.finish(m,false);
    assert(!r.payout && !m.marked(Gunner,BlackTide));
    r.begin(54,Gunner,m,High,NoSupply,0); // Exercise original v3/v4 writers too.
    assert(encode(g,bytes,sizeof bytes) && bytes[4]==3);
    std::puts("PASS nine medals, unlocks, v3/v4 separation, exact boss relief per sea and countering a raging eclipse");
}
static void progression() {
    Game g;
    auto& r=g.run;auto& m=g.meta;
    m.light=200;
    for(int i=0;i<Buildings;++i)assert(m.buy(i) && m.buy(i) && !m.buy(i));
    assert(m.light==54);
    assert(!m.buy(-1) && !m.buy(8));
    for(int option=AdvancePay;option<=RepairKit;++option) {
        r.begin(14,Gunner,m,0,option,ManaRules|LinkRules); // Original v6 supply contract.
        r.enter(0);
        assert(r.hp==38 && r.gold==10+5*(option==AdvancePay) && r.shuffle==1+(option==FreshDeck));
        r.day=Leg-1;r.hp=15;r.triggers&=~DeepTriggers;
        r.arrive();
        assert(r.hp==15+5*(option==RepairKit));
        assert(r.relax(Provisions) && r.redrafts==3);
        assert(r.sail(m));r.day=2*Leg-1;r.hp=15;r.arrive();
        assert(r.hp==15 && r.relax(Repairs) && r.hp==27);
        reload(g);
    }
    for(int n:{0,9,10,19,20,37})for(int outcome=0;outcome<3;++outcome) {
        r.begin(10,0,m,0);
        r.enter(0);r.gold=n;r.stars=2;
        const int before=m.light;
        if(outcome==1)r.hp=0;
        r.finish(m,outcome==2);
        assert(r.converted==(outcome?n/10:0));
        assert(m.light==before+2+r.converted+5*(outcome==2));
        auto saved=g;
        r.finish(m,true);
        assert(!std::memcmp(&g,&saved,sizeof g));
        reload(g);
    }
    std::puts("PASS all upgrades, provisions, 10:1 exchange on victory and loss only, no duplicate payout");
}
static void migration() {
    for(const char* name:{"prize","chart","fight","end"}) {
        char file[128];
        std::snprintf(file,sizeof file,"tests/fixtures/v1-%s.bin",name);
        FILE* f=std::fopen(file,"rb");
        unsigned char data[SaveSize];
        assert(f && std::fread(data,1,sizeof data,f)==sizeof data);
        std::fclose(f);
        Game g;
        assert(decode(g,data,sizeof data) && g.meta.wins==2 && g.meta.level[0]==1 && g.meta.station==0);
        auto& r=g.run;
        assert(r.hp==35 && r.gold==7 && !r.unique && !r.lightSpent);
        if(r.stage==Prize)assert(r.offers[0]==7 && r.offers[1]==9 && r.offers[2]==0 && r.rng==4186548750u);
        else assert(r.has(Boarding));
        if(r.stage==Chart)assert(r.day==1 && (r.route[1][0]==Wreck || r.route[1][1]==Wreck));
        if(r.stage==Fight)assert(r.day==2 && r.node()==Hunt && r.rng==1415373449u);
        if(r.stage!=End)assert(r.route[5][0]==Gate && r.route[8][0]==Finale);
        else assert(g.meta.light==14 && g.meta.voyages==8 && !r.converted);
        reload(g);
        data[44]^=1;
        assert(!decode(g,data,sizeof data));
    }
    std::puts("PASS v1 migration from four real checkpoints: prize, chart, ongoing fight and settled end");
}
static void contracts() {
    int count=0;
    for(int seed=1;seed<81;++seed)for(int who=0;who<3;++who) {
        auto g=contractPrize(who,40,seed*3283);
        auto& r=g.run;
        auto base=g;
        for(int slot:{0,1}) {
            const int fee=Run::contractFee(slot),id=r.contract(slot);
            assert(id>=0 && id<CommonCount && (id>=CrewCount)==bool(slot));
            assert(!r.has(id) && perks[id].tier==r.tier[slot+1]+1);
            assert(!std::memcmp(&base,&g,sizeof g));
            reload(g);assert(r.contract(slot)==id);
            auto test=g;
            test.run.gold=fee-1;
            auto prior=test;
            assert(!test.run.acceptContract(slot,test.meta) && !std::memcmp(&test,&prior,sizeof test));
            test.run.gold=fee;
            auto free=g;
            assert(free.run.pick(0,free.meta));
            assert(test.run.acceptContract(slot,test.meta) && !test.run.gold && test.run.has(id));
            assert(test.run.day==r.day+1 && test.run.stage==Chart && test.run.rng==free.run.rng);
            assert(!test.run.acceptContract(slot,test.meta) && !std::memcmp(&test.meta,&g.meta,sizeof g.meta));
            reload(test);
            test.run.begin(17,who,test.meta,0);assert(!test.run.has(id));
            ++count;
        }
        assert(!r.acceptContract(-1,g.meta) && !r.acceptContract(2,g.meta));
        r.route[r.day][r.choice[r.day]]=Escort;assert(!r.contracts());
        r=base.run;r.day=Leg;assert(!r.contracts());
        r=base.run;r.stage=Trade;assert(!r.contracts());
        r=base.run;r.offers[0]=r.contract(0);assert(!r.contracts());
        r=base.run;r.classic=1;assert(!r.contracts());
        r=base.run;
        for(int id=0;id<CommonCount;++id)if(perks[id].tier==1)r.add(id);
        assert(!r.contracts());
        r.tier[1]=1;r.tier[2]=1;
        assert(perks[r.contract(0)].tier==2 && perks[r.contract(1)].tier==2);
    }
    std::printf("PASS %d deep-sea contracts, seed stability, eligibility, exact payments, and no permanent unlocks\n",count);
}
int main() {
    contracts();
    gunner();warden();corsair();threats();armored();slam();latePressure();reefTactics();rivalTactics();rewards();sets();scarce();lateRewards();deepShops();routes();playedSaves();campaigns();twoPorts();progression();nightVoyages();migration();
    std::printf("PASS %d itemized turn reports reconcile all seven columns with settlement\n",checkedReports);
}
