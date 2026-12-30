#include "app.hpp"
#include "gate_fixture.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>
using namespace mh;
namespace {
Game start(unsigned orders=TrialMask,int supply=NoSupply,int tide=Calm,bool fit=false) {
    Game g;
    auto& m=g.meta;
    m.voyages=m.wins=2;m.flags=9;m.station=2;m.light=500;
    if(fit) {
        for(int i=0;i<TrialCount;++i) {
            m.seals[i]=1;
            assert(m.refit(i));
        }
    }
    g.run.begin(12468u,Warden,m,tide,supply,CurrentRules,orders);
    assert(check(g));
    return g;
}
void save(const Game& g,int version=13) {
    unsigned char data[SaveSize],copy[SaveSize];
    Game b;
    assert(check(g) && encode(g,data,sizeof data) && data[4]==version);
    assert(decode(b,data,sizeof data) && !std::memcmp(&g,&b,sizeof g));
    assert(encode(b,copy,sizeof copy) && !std::memcmp(data,copy,sizeof copy));
    data[4]=version==8?7:8;
    assert(!decode(b,data,sizeof data) && !std::memcmp(&g,&b,sizeof g));
    data[4]=version;
    data[16+1528]^=1;
    assert(!decode(b,data,sizeof data));
}
Path paint(Run& r,Piece type) {
    Path p;
    for(int i=0;i<3;++i) {
        r.board[i]={type,0};
        assert(r.push(p,i)==None);
    }
    return p;
}
Forecast fire(Game& g,const Path& path) {
    const auto before=g;auto& r=g.run;
    Report shown,paid;
    auto peek=r.preview(path,&shown);
    const auto then=r.nextHit(&peek);
    assert(peek.valid() && !std::memcmp(&before,&g,sizeof g));
    Forecast f;
    assert(r.resolve(path,g.meta,f,&paid));
    assert(!std::memcmp(&shown,&paid,sizeof paid));
    if(r.stage==Fight)assert(then.total()==r.damage()+r.crabs()*r.clawDamage());
    int expected[]={f.hit,f.counter,f.shield,f.hurt,f.heal,f.coinDelta,f.nextMana-before.run.mana};
    for(int j=0;j<Report::Metrics;++j) {
        int sum=0;
        for(int k=0;k<Report::Sources;++k)sum+=paid.amount[j][k];
        assert(expected[j]==sum);
    }
    assert(check(g));
    return f;
}
void refitEffects() {
    auto bare=start(0,AdvancePay);
    auto alt=start(0,AdvancePay,Calm,true);
    auto& r=alt.run;
    assert(r.gold==4 && bare.run.gold==9);
    for(int sea=0;sea<3;++sea){
        bool first=true;
        for(int i=0;i<Leg-1;++i) {
            r.day=sea*Leg+i;
            for(int j=0;j<Lanes;++j)if(r.route[r.day][j]==Elite) {
                assert(r.spoilsAt(Elite)==(first?7+(sea==2):5));
                assert(r.spoilsAt(Hunt)==5 && r.spoilsAt(Escort)==8);
                r.choice[r.day]=j;
                first=false;
            }
        }
        assert(!first);
    }
    auto cell=start(0,FreshDeck,High,true);
    auto& c=cell.run;
    for(int d=0;d<Stops;++d)for(int lane=0;lane<(d%Leg==Leg-1?1:3);++lane) {
        c.stage=Chart;c.day=d;
        if(battleNode(c.route[d][lane])) {
            c.enter(lane);
            assert(c.mana==1 && c.flask()==1);
            save(cell);
        }
    }
    auto strong=start(0,RepairKit);
    auto& b=strong.run;
    assert(b.buoyLeft()==15);
    b.enter(0);b.hp=3;
    for(auto& t:b.board)t={Coin,0};
    assert(fire(strong,paint(b,Coin)).buoy==8 && b.hp==3);
    b.round=0;
    assert(fire(strong,paint(b,Coin)).buoy==7 && b.hp==2 && b.log.benefit==15);
    save(strong);
    ++b.buoySpent;assert(!check(strong));
    auto plain=start(0,RepairKit,Calm,true);
    auto& q=plain.run;
    q.enter(0);q.hp=q.maxhp-7;
    fire(plain,paint(q,Fix));assert(q.log.benefit==1 && q.sparesUsed);
    auto box=start(Shortage,RepairKit,Calm,true);
    auto& u=box.run;
    u.enter(0);
    assert(!u.buoyLeft() && u.stats().fix==1);
    auto p=paint(u,Fix);
    assert(!u.preview(p).spares);
    u.hp-=1;u.add(Tinkerer);u.life=u.maxLife=180;
    assert(u.preview(p).spares==4 && !u.sparesUsed);
    auto tips=box;tips.run.day=2*Leg;tips.run.add(Hourglass);
    assert(fire(tips,p).instant && !tips.run.sparesUsed);
    Forecast repaired=fire(box,p);
    assert(repaired.spares==4 && repaired.convertedShield==6 && u.sparesUsed && u.log.benefit==4);
    u.hp-=6;p=paint(u,Fix);
    assert(!u.preview(p).spares);
    save(box);
    std::puts("PASS three refits, per-sea commissions, battery, shortage, spares and free repairs");
}
void voyage() {
    Game blank;
    blank.run.begin(3,0,blank.meta,BlackTide,RepairKit,CurrentRules,TrialMask);
    assert(!blank.run.trials && !blank.run.supply);
    save(blank);
    for(unsigned orders=0;orders<=TrialMask;++orders) {
        auto g=start(orders);
        auto& r=g.run;
        assert(r.trials==orders && r.stats().fix==(orders&Shortage?1:2));
        save(g);
        r.enter(0);
        assert(r.crabs()==(orders&DoubleCrab?2:1) && !r.wind());
        r.life=r.maxLife=200;
        if(orders&DoubleCrab) {
            for(int i=0;i<Cells;++i)if(r.board[i].type==Crab)
                assert(r.traceCrab({},i).path.len);
            assert(r.clawDamage()==3+ExtraClaw);
        }
        auto f=fire(g,paint(r,Ward));
        assert(!f.changedLead && bool(r.wind())==bool(orders&Headwind));save(g);
        const int color=r.lastColor;
        auto same=paint(r,Ward);
        auto forecast=r.preview(same);
        assert(!forecast.changedLead && forecast.incoming==r.damage()+r.crabs()*r.clawDamage());
        assert(r.mix() && r.lastColor==color);save(g);
        auto other=paint(r,Shot);
        r.hp=r.maxhp;
        const int pressure=r.damage()+r.crabs()*r.clawDamage();
        auto diff=fire(g,other);
        assert(diff.changedLead==bool(orders&Headwind) && diff.incoming==pressure-r.wind());
        assert(r.stage==Fight);
        save(g);
        auto loss=g;
        loss.run.finish(loss.meta,false);
        assert(!loss.meta.hasTrials() && !loss.run.lastColor);
        save(loss);
        r.day=Leg-1;
        assert(r.reward()==3+2*bitCount(orders));
        r.day=Stops-1;
        assert(r.reward()==1+2*bitCount(orders));
        r.finish(g.meta,true);
        const unsigned flag=1u<<Warden;
        assert(g.meta.grand==(orders==TrialMask?flag:0u));
        assert(g.meta.wins==3);
        for(int i=0;i<TrialCount;++i)assert(g.meta.seals[i]==(orders&trialBit(i)?flag:0u));
        save(g);
        r.begin(123,Corsair,g.meta,Calm,RepairKit,NavProfile,TrialMask);
        assert(!r.trials && !r.trialRules() && !r.refit);
        save(g,13); // v13 history travels with this older campaign.
    }
    auto hungry=start(Shortage),fresh=start(0);
    for(auto* g:{&hungry,&fresh}) {
        auto& r=g->run;
        r.enter(0);r.life=1;r.hp=15;
        auto result=fire(*g,paint(r,Shot));
        assert(!result.foe && r.hp==15+(r.challenge(Shortage)?0:2));
        save(*g);
    }
    std::puts("PASS eight trial combinations, attacks, shuffle, sailing, food, rewards and legacy voyages");
}
void hunts() {
    for(int tide=Calm;tide<TideCount;++tide)for(int sea=0;sea<Sectors;++sea) {
        auto g=start(0,NoSupply,tide);
        Run& r=g.run;
        const int gate=(sea+1)*Leg-1;
        int final=-1,hunts=0;
        for(int d=sea*Leg;d<gate;++d)for(int lane=0;lane<Lanes;++lane)
            if(r.route[d][lane]==Elite) {
                r.choice[d]=lane;final=d;++hunts;
            }
        assert(hunts==5);
        r.day=final;
        assert(r.lastHunt()==bool(tide) && r.elitesCleared()==4);
        int rise=r.fifthIncrease();
        r.day=gate;
        Run four=r;
        for(int i=0;i<Lanes;++i)if(r.route[final][i]!=Elite)four.choice[final]=i;
        assert(four.elitesCleared()==4 && r.elitesCleared()==5);
        for(int wave=0;wave<3;++wave)
            assert(r.openingAttack(0,wave)==four.openingAttack(0,wave)+rise+
                   (sea==0 && tide && wave==1?(tide==High?4:5):0)-
                   (sea==2 && tide && wave==1?(tide==High?5:7):0));
        const int life=tide && sea==1?ClawLife:sea==0 && tide?8:0;
        assert(r.encounterLife()==four.encounterLife()+life);
        r.enter(0);
        const int penalty=sea==0?0:tide==Calm?3:tide==High?8:10;
        assert(r.flood()==penalty);
        r.hp=r.maxhp;
        auto p=paint(r,Coin);
        auto peek=r.preview(p);
        assert(peek.valid() && peek.surgeCut==penalty);
        r.mana=3;
        auto q=paint(r,Ward);q.cast=true;
        assert(r.preview(q).surgeCut==penalty);
        auto settled=fire(g,q);
        assert(settled.surgeCut==penalty && r.log.casts[0]==1);
        save(g);
    }
    std::puts("PASS fifth hunt warnings equal all three attack increments, claw HP, swell and entries on all seas");
}
void carapace() {
    auto g=start(DoubleCrab);Run& r=g.run;
    r.enter(0);r.maxLife=r.life=180;
    for(auto& t:r.board)t={Coin,0};
    Path p;
    for(int i:{0,1,2,3,4,5,11,10,9,8}){
        r.board[i]=i==4?Tile{Crab,8}:Tile{Shot,0};
        assert(r.push(p,i)==None);
    }
    r.board[35]={Crab,8};
    Report report;
    const auto view=r.preview(p,&report);
    assert(view.kills==1 && view.plating==8 && report.amount[Report::Hit][Report::ShellArmor]==-8);
    assert(view.incoming==r.damage()+r.clawDamage() && view.combo);
    const auto next=r.nextHit(&view);
    assert(next.plating==4);
    fire(g,p);assert(r.crabs()==1);
    assert(r.preview(paint(r,Shot)).plating==4);
    save(g);
    std::puts("PASS iron crabs guard the current stroke, a kill immediately cancels one claw, next armour matches");
}
void builds() {
    for(unsigned rules:{unsigned(NavProfile),unsigned(TrialProfile),unsigned(AnchorProfile),unsigned(HeirloomProfile),unsigned(TaskProfile),unsigned(ConvoyProfile),unsigned(CurrentRules)}) {
        bool v8=rules&TrialRules;
        for(int n=3;n<=6;++n) {
            auto g=start(0);
            Run& r=g.run;
            r.begin(83,Warden,g.meta,BlackTide,NoSupply,rules);
            r.day=Stops-1;r.enter(0);r.add(Ram);r.add(Echo);
            r.triggers|=ConsecutiveWard;
            Path p;
            for(int i=0;i<n;++i){r.board[i]={Ward,0};assert(r.push(p,i)==None);}
            Report view;
            auto f=r.preview(p,&view);
            assert(f.blocked==2*n && !f.fullBlock);
            assert(view.amount[Report::Counter][Ram]==(v8 && n>=5?5:0));
            assert(view.amount[Report::Counter][Echo]==(v8 && n>=6?5:3));
            r.triggers&=~ConsecutiveWard;
            f=r.preview(p,&view);
            assert(!view.amount[Report::Counter][Echo]);
            r.begin(83,Warden,g.meta,Calm,NoSupply,rules);
            r.enter(0);r.add(Ram);r.round=1;
            for(auto& t:r.board)t={Ward,0};
            f=r.preview(p,&view);
            assert(f.fullBlock && view.amount[Report::Counter][Ram]==6);
        }
        for(int n=3;n<=5;++n) {
            auto g=start(0);Run& r=g.run;
            r.begin(127,Corsair,g.meta,Calm,NoSupply,rules);
            r.enter(0);r.add(Gunboat);r.add(Bounty);
            r.life=r.maxLife=180;
            Path p;
            int line[]={0,1,2,3,4,5,11,10,9,8};
            for(int i=0;i<5+n;++i) {
                r.board[line[i]]=i<4?Tile{Shot,0}:i==4?Tile{Crab,8}:Tile{Coin,0};
                assert(r.push(p,line[i])==None);
            }
            Report view;
            const auto peek=r.preview(p,&view);
            assert(peek.valid() && peek.combo && peek.kills==1);
            assert(view.amount[Report::Hit][Gunboat]==(v8?lo(8,n*2):9));
            assert(view.amount[Report::Hit][Bounty]==(v8?5:6));
            fire(g,p);assert(r.triggers&BoatUsed);
            save(g,rules==CurrentRules?13:rules==ConvoyProfile?12:rules==TaskProfile?11:rules==HeirloomProfile?10:rules==AnchorProfile?9:v8?8:7);
        }
    }
    std::puts("PASS v7 to v13 thresholds for partial block, full block, consecutive shields, cannon and bounty");
}
void raidDemo(bool convoy) {
    std::printf("[");
    for(int tide=High;tide<=BlackTide;++tide)for(int n=2;n<=5;++n) {
        const auto initial=raidExample(2,tide,n,0,convoy?CurrentRules:TaskProfile);
        for(int bank=0;bank<=9;bank+=convoy?1:3) {
            auto& b=initial.run;
            std::printf("%s[%d,%d,%d,%d,%d,%d,%d",tide==High && n==2 && !bank?"":",",
                tide,n,bank,b.hp,b.damage(),b.clawDamage()*b.crabs(),b.raid());
            for(bool cast:{false,true}) {
                auto g=initial;
                auto& r=g.run;
                r.mana=bank;
                Path p;
                p.cast=cast;
                for(int j:{6,7,8})assert(r.push(p,j)==None);
                const auto peek=r.preview(p);
                assert(peek.valid() && peek.charge==3 && !peek.pearl);
                const auto f=fire(g,p);
                assert(f.raidCut==peek.raidCut && f.hull==peek.hull && r.hp==peek.hull);
                const int cash=lo(9,bank+3-f.cost);
                const bool met=cash>=b.raidNeed();
                assert(f.raidCut==(met?b.raid():0) && f.raidCost==(met?b.raidCost():0));
                assert(f.nextMana==cash-f.raidCost && r.mana==f.nextMana);
                assert(f.incoming+f.raidCut==b.damage()+b.clawDamage()*b.crabs());
                assert(f.rescued==r.aid && r.bosses.repelled==int(f.raidCut>0));
                std::printf(",[%d,%d,%d,%d,%d,%d,%d,%d,%d]",f.cost,f.nextMana,f.raidCut,
                    f.incoming,f.blocked,f.hurt,f.rescued,f.hull,f.counter);
            }
            if(convoy)std::printf(",[%d,%d,%d]",b.raidNeed(),b.raidCost(),b.escortArmor());
            std::printf("]");
        }
    }
    std::puts("]");
}
void handbook(bool current) {
    std::printf("[");
    for(int tide=Calm;tide<TideCount;++tide) {
        std::printf("%s[",tide?",":"");
        for(int sea=0;sea<Sectors;++sea) {
            std::printf("%s[",sea?",":"");
            for(int won=0;won<=5;++won) {
                auto g=start(0,NoSupply,tide);
                auto& r=g.run;
                if(!current)r.begin(12468u,Warden,g.meta,tide,NoSupply,AnchorProfile,0);
                r.day=(sea+1)*Leg-1;
                int taken=0;
                for(int d=sea*Leg;d<r.day;++d){
                    int avoid=0,hunt=-1;
                    for(int j=0;j<Lanes;++j){
                        if(r.route[d][j]==Elite)hunt=j;else avoid=j;
                    }
                    const bool take=hunt>=0 && taken<won;
                    r.choice[d]=take?hunt:avoid;
                    taken+=int(take);
                }
                assert(taken==won && r.elitesCleared()==won);
                const auto wave=r.reinforcement(9),ghost=r.reinforcement(GhostShip);
                r.enter(0);
                const int hp=r.maxLife, surge=r.flood(),boost=r.guardianBoost();
                int attacks[3],growth[4];
                for(int i=0;i<3;++i) {
                    r.round=i;r.raging=i==2 && r.enemy==10;
                    attacks[i]=r.damage();
                    assert(r.damage()==r.openingAttack(0,i));
                }
                for(int i=0;i<4;++i){r.round=i*3;growth[i]=r.pressure();}
                std::printf("%s[%d,[%d,%d,%d],%d,%d,[%d,%d,%d,%d],%d,%d,[%d,%d,%d],[%d,%d,%d],%d",won?",":"",
                    hp,attacks[0],attacks[1],attacks[2],surge,boost,growth[0],growth[1],growth[2],growth[3],
                    r.frenzyBonus(),r.interruptDamage(),wave.life,wave.attack,wave.armor,ghost.life,ghost.attack,ghost.armor,r.anchorBonus(r.enemy,1));
                if(current)std::printf(",%d",r.raid(r.enemy,1));
                std::printf("]");
            }
            std::printf("]");
        }
        std::printf("]");
    }
    std::puts("]");
}
void invalid() {
    auto invalid=[](Game g){unsigned char b[SaveSize];assert(!check(g) && !encode(g,b,sizeof b));};
    auto first=start(TrialMask,RepairKit,BlackTide,true);
    save(first);
    auto g=first;
    g.meta.plans|=8;invalid(g);
    g=first;g.meta.refits|=16;invalid(g);
    g=first;g.meta.seals[1]=0;invalid(g);
    g=first;g.meta.seals[1]=2;invalid(g);
    g=first;g.meta.grand=8;invalid(g);
    g=first;g.meta.station=1;invalid(g);
    g=first;g.run.magic&=~TrialRules;invalid(g);
    g=first;g.run.magic&=~NavRules;invalid(g);
    g=first;g.run.trials=8;invalid(g);
    g=first;g.run.lastColor=1;invalid(g);
    g=first;g.run.refit=2;invalid(g);
    g=first;g.run.supply=-1;invalid(g);
    g=first;g.run.sparesUsed=1;invalid(g);
    g=first;g.run.buoySpent=1;invalid(g);
    g=first;g.run.enter(0);g.run.lastColor=4;invalid(g);
    g.run.round=1;save(g);
    g.run.lastColor=0;invalid(g);
    g.run.lastColor=5;invalid(g);
    g.run.lastColor=1;g.run.trials=Shortage;invalid(g);
    std::puts("PASS v13 header, profile, badges, plans, refit and combat-only field validation");
}
void logbook() {
    Game g;
    char csv[CsvCapacity];
    assert(!g.entries() && !g.csv(csv,CsvCapacity));
    auto& r=g.run;auto& m=g.meta;
    r.begin(123,Warden,m,Calm);
    r.enter(0);r.hp=1;
    auto fatal=fire(g,paint(r,Coin));
    assert(fatal.hurt>1 && !fatal.hull && m.wins==0 && m.voyages==1);
    assert(!g.recording() && m.recorded()==1 && g.entry(0).outcome==Sunk);
    assert(g.entry(0).totals.wounds()==1 && !g.entry(0).totals.perfect);
    save(g);
    r.finish(m,false);
    assert(m.recorded()==1);
    r.begin(124,Warden,m,Calm);
    assert(g.entries()==2 && g.entry(0).outcome==InProgress && g.entry(1).outcome==Sunk);
    r.finish(m,false);
    assert(g.entry(0).outcome==Retreated && g.entry(0).foe==255);
    save(g);
    for(unsigned i=0;i<LogLimit+3;++i) {
        r.begin(4000000100u+i,Corsair,m,Calm);
        r.day=Stops-1;r.enter(0);r.life=1;
        auto p=paint(r,Shot);
        r.mana=9;p.cast=true;
        fire(g,p);
        assert(g.entry(0).totals.casts[2]==1 && g.entry(0).totals.perfect==1);
        assert(g.entry(0).outcome==Cleared && g.entry(0).foe==10);
        assert(m.recorded()==lo(LogLimit,int(i)+3));save(g);
    }
    assert(g.entry(LogLimit-1).seed==4000000103u);
    assert(!g.entry(LogLimit).seed && !g.entry(-1).seed);
    r.begin(543,Warden,m,Calm);
    assert(g.entries()==LogLimit+1);
    auto current=g;
    const int length=g.csv(csv,CsvCapacity);
    assert(length>0 && length<CsvCapacity && !std::memcmp(&g,&current,sizeof g));
    csv[length]=0;
    assert(!std::memcmp(csv,"\xef\xbb\xbf",3) && std::strstr(csv,"进行中") && std::strstr(csv,"4000000103"));
    int lines=0;
    for(int j=0;j<length;++j)if(csv[j]=='\n')++lines;
    assert(lines==LogLimit+2 && !g.csv(csv,length-1));
    auto corrupt=g;
    corrupt.meta.log[0].capacity=0;
    assert(!check(corrupt));
    corrupt=g;corrupt.meta.log[1].pack=7;assert(!check(corrupt));
    corrupt=g;corrupt.meta.log[1]={};assert(!check(corrupt));
    corrupt=g;corrupt.meta.log[2].totals.boss[1]=999;assert(!check(corrupt));
    r.begin(876,0,m,0,0,ManaRules);
    const int old=g.csv(csv,CsvCapacity);
    assert(old>0 && old<CsvCapacity);
    csv[old]=0;
    assert(std::strstr(csv,"旧档快照"));
    App app;app.game=g;
    assert(app.act(Op::Archive) && app.act(Op::Logbook));
    app.key(Key::Right);assert(app.sheet==1);
    app.key(Key::X);assert(app.transfer==Transfer::Csv);
    app.transferResult(TransferResult::Success);
    assert(app.transfer==Transfer::None && !app.dirty && !std::memcmp(&app.game,&g,sizeof g));
    app.key(Key::B);assert(app.page==Page::Archive);
    std::puts("PASS first loss, retreat, sixteen archived voyages, current and legacy rows, CSV limits and controls");
}
void menus() {
    for(int height:{0,592,840}) {
        App a;a.resize(height);
        auto& m=a.game.meta;
        m.light=999;
        assert(a.act(Op::Port) && a.act(Op::Next) && a.act(Op::Next) && a.act(Op::Refits));
        assert(!a.act(Op::Refit) && m.light==999);
        a.key(Key::B);assert(a.page==Page::Port && a.sheet==2);
        a.key(Key::B);assert(a.page==Page::Home);
        m.station=2;m.flags=m.wins=m.voyages=1;
        assert(a.act(Op::Start) && a.act(Op::Depart) && a.act(Op::Trials));
        assert(!a.orders);
        assert(a.act(Op::ToggleTrial,1) && a.act(Op::ClearTrials) && !a.orders);
        for(int i=0;i<3;++i){assert(a.act(Op::ToggleTrial,i));m.seals[i]=1;}
        assert(a.orders==TrialMask && a.act(Op::Refits));
        for(int i=0;i<3;++i) {
            assert(a.act(Op::Blueprint,i));
            m.light=RefitPrice-1;
            assert(!a.act(Op::Refit) && !m.canRefit(i));
            ++m.light;
            assert(a.act(Op::Refit) && !m.light && (m.refits&trialBit(i)));
            assert(a.act(Op::Refit) && !(m.refits&trialBit(i)) && !m.light);
            assert(a.act(Op::Refit) && !m.light);
        }
        a.key(Key::B);assert(a.page==Page::Trials);
        a.key(Key::B);assert(a.page==Page::Supplies);
        assert(a.act(Op::Pack,AdvancePay));
        auto& r=a.game.run;
        assert(r.refit && r.trials==TrialMask && !a.orders);
        assert(a.act(Op::Menu) && a.act(Op::Home) && a.act(Op::Port));
        assert(a.act(Op::Next) && a.act(Op::Next) && a.act(Op::Refits));
        assert(a.act(Op::Blueprint,0) && a.act(Op::Refit));
        assert(r.refit && !(m.refits&1));save(a.game);
        r.finish(m,false);assert(a.act(Op::Back) && a.act(Op::Back));
        assert(a.act(Op::Start) && a.act(Op::Depart) && a.act(Op::Pack,AdvancePay));
        assert(!r.trials && !r.refit);
    }
    std::puts("PASS challenge controls, confirm before spending, free refit changes and voyage snapshots");
}
}
int main(int argc,char** argv) {
    if(argc==2 && !std::strcmp(argv[1],"--raid")){raidDemo(false);return 0;}
    if(argc==2 && !std::strcmp(argv[1],"--convoy")){raidDemo(true);return 0;}
    if(argc==2 && !std::strcmp(argv[1],"--manual")){handbook(true);return 0;}
    if(argc==2 && !std::strcmp(argv[1],"--anchor")){handbook(false);return 0;}
    refitEffects();voyage();hunts();carapace();builds();invalid();logbook();menus();}
