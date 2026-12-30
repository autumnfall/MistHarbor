#include "app.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>
using namespace mh;
namespace {
void checkWire(const Game& g,int version=13) {
    unsigned char wire[SaveSize],copy[SaveSize];
    Game b;
    assert(check(g) && encode(g,wire,sizeof wire) && wire[4]==version);
    assert(decode(b,wire,sizeof wire));
    assert(!std::memcmp(&g,&b,sizeof g));
    assert(encode(b,copy,sizeof copy) && !std::memcmp(wire,copy,SaveSize));
}
Game gate(int tide,int hunts,unsigned rules=CurrentRules,int hero=Gunner,int sea=0,int orders=0,unsigned seed=87510) {
    Game g;
    auto& r=g.run;
    auto& m=g.meta;
    m.flags=9;m.voyages=m.wins=2;m.station=2;m.level[0]=2;
    r.begin(seed,hero,m,tide,NoSupply,rules,orders);
    r.day=(sea+1)*Leg-1;
    int n=0;
    for(int d=sea*Leg;d<r.day;++d) {
        int avoid=0,hunt=-1;
        for(int s=0;s<Lanes;++s) {
            if(r.route[d][s]==Elite)hunt=s;
            else avoid=s;
        }
        r.choice[d]=hunt>=0 && n<hunts?(++n,hunt):avoid;
    }
    assert(n==hunts && r.elitesCleared()==n && check(g));
    return g;
}
Path line(Run& r,Piece color,int n) {
    Path p;
    for(int i=0;i<n;++i) {
        r.board[i]={color,0};assert(r.push(p,i)==None);
    }
    return p;
}
Forecast commit(Game& g,const Path& p) {
    Forecast f;
    assert(g.run.resolve(p,g.meta,f));
    return f;
}
void progression() {
    for(int tide=0;tide<TideCount;++tide)for(int sea=0;sea<Sectors;++sea)for(int n=0;n<=5;++n) {
        auto before=gate(tide,n,TrialProfile,Gunner,sea);
        auto current=gate(tide,n,AnchorProfile,Gunner,sea);
        auto& old=before.run;auto& r=current.run;
        const int rank=sea==0 && tide && n>=3?n-2:0;
        assert(r.anchorLevel()==rank && !old.anchorLevel());
        assert(r.guardianBoost()-old.guardianBoost()==(tide==BlackTide?rank:0));
        const int bonus=rank*(tide==BlackTide?5:3);
        assert(r.encounterLife()-old.encounterLife()==rank*(tide==BlackTide?8:4));
        for(int beat=0;beat<3;++beat)
            assert(r.openingAttack(0,beat)-old.openingAttack(0,beat)==
                   (tide==BlackTide?rank:0)+(beat==1?bonus:0));
        for(int foe:{int(GhostShip),9}) {
            const auto a=old.reinforcement(foe),b=r.reinforcement(foe);
            const int k=!sea && tide?limit(n-1,0,3):0;
            assert(a.armor==b.armor && a.level==b.level);
            assert(b.attack-a.attack==(tide==BlackTide?k:0));
            assert(b.life-a.life==(sea==2 && tide==BlackTide && n==3?-6:(tide==BlackTide?4:2)*k));
        }
        const int second=r.openingAttack(0,1);
        old.enter(0);r.enter(0);
        assert(!r.anchorBonus() && r.nextHit().attack==second);
        checkWire(before,8);checkWire(current,9);
        if(!rank)continue;
        auto f=commit(current,line(r,Ward,4));
        assert(f.hull && f.foe && !f.deflected && !r.detail.anchors);
        assert(r.round==1 && r.damage()==second && r.anchorBonus()==bonus);
        assert(r.links({}).count && r.responsePiece()==Fix && r.responseLength()==3);
        checkWire(current,9);
        auto p=line(r,Fix,3);
        Report breakdown;
        const auto beforePreview=current;
        const auto out=r.preview(p,&breakdown);
        assert(out.deflected==bonus && breakdown.amount[Report::Wound][Report::BraceAnchor]==-bonus);
        assert(!std::memcmp(&beforePreview,&current,sizeof current));
        assert(commit(current,p).deflected==bonus && r.detail.anchors==1 && r.detail.secured==1);
        assert(r.detail.cells==7 && !r.anchorBonus() && !r.detail.surges);
        assert(r.detail.incoming==out.incoming && r.detail.blocked==out.blocked && r.detail.buoy==out.buoy);
        checkWire(current,9);
    }
    std::puts("PASS 54 guardian previews, actual second attacks, first-sea escalation and v8/v9 support deltas");
}
void response() {
    auto g=gate(BlackTide,5);
    auto& r=g.run;
    r.enter(0);
    r.round=1;
    for(auto& tile:r.board)tile={Coin,0};
    line(r,Ward,3);r.board[3]={Coin,0};
    assert(!r.links({}).count);
    auto p=line(r,Ward,3);
    assert(!r.preview(p).deflected);
    r.board[3]={Ward,0};
    assert(r.links({}).count==2 && r.links({}).lit[0] && r.links({}).lit[3]);
    assert(r.links(p).lit[3]);
    r.ensureRoute();r.ensureResponse();
    int green=0;
    auto lit=r.links({});
    for(int j=0;j<Cells;++j)if(lit.lit[j] && r.board[j].type==Fix)++green;
    assert(green>=2);
    for(int hero=0;hero<3;++hero) {
        for(int len:{3,4}) {
            auto c=g;
            auto& run=c.run;
            run.captain=hero;
            auto f=commit(c,line(run,Ward,len));
            assert(f.deflected==(len==4?15:0) && run.detail.secured==(len==4));
            assert(run.detail.anchors==1 && run.detail.cells==len);
        }
    }
    // Deep relics cannot occur in this sea in an ordinary voyage. Check
    // drill-only combinations in memory without admitting them to v9 saves.
    auto fold=g;
    auto& b=fold.run;
    for(auto& t:b.board)t={Coin,0};
    b.add(FoldMap);
    Path cross;
    for(int i:{4,5,0,1}){b.board[i]={Ward,0};assert(b.push(cross,i)==None);}
    assert(b.links({}).lit[4] && !b.links({}).lit[5] && b.preview(cross).folded);
    cross.len=3;
    assert(b.links(cross).lit[1] && !b.preview(cross).deflected);
    ++cross.len;
    assert(commit(fold,cross).deflected==15);
    r.add(Hourglass);r.hp-=5;
    auto f=commit(g,line(r,Fix,3));
    assert(f.instant && !r.turns && !r.detail.anchors && !r.detail.cells && r.anchorBonus()==15);
    assert(commit(g,line(r,Fix,3)).deflected==15 && r.detail.secured==1);
    assert(!check(g));
    std::puts("PASS optional shield starts, free hourglass, preview exclusion and fourth shield after a fold");
}
void remix() {
    int checks=0;
    for(int i=0;i<90;++i)for(int color=0;color<Colors;++color) {
        auto g=gate(i%2?High:BlackTide,3+i%3,CurrentRules,i%3,0,i%5?int(DoubleCrab):0,1001+i);
        auto& r=g.run;
        r.enter(0);
        r.add(Helmsman);
        const auto f=commit(g,line(r,Ward,4));
        assert(f.hull && f.foe && r.stage==Fight && r.anchorBonus());
        const int old=r.crabs();
        assert(r.mix(color) && r.crabs()==old);
        auto lit=r.links({});
        int green=0;
        for(int j=0;j<Cells;++j)if(lit.lit[j] && r.board[j].type==Fix)++green;
        assert(green>=2 && r.detail.cells==4 && !r.detail.anchors);
        checkWire(g);
        ++checks;
    }
    std::printf("PASS %d directed reshuffles with guaranteed repair responses, hard shells and exact cold restore\n",checks);
}
void ledger() {
    auto g=gate(BlackTide,5);
    auto& r=g.run;
    r.enter(0);
    r.life=1;r.round=1;
    auto f=commit(g,line(r,Shot,3));
    assert(!f.incoming && !r.detail.anchors && !r.detail.secured && r.detail.cells==3);
    assert(!f.foe && r.stage==Prize && r.pick(0,g.meta) && r.stage==Camp);
    assert(r.relax(Repairs) || r.relax(Provisions));
    assert(r.sail(g.meta) && !r.anchorLevel() && r.detail.cells==3);
    checkWire(g);
    r.day=2*Leg-1;r.enter(0);
    assert(r.flood());
    f=commit(g,line(r,Coin,3));
    assert(f.surgeCut && r.detail.surges==1 && r.detail.calmed==1);
    r.hp=1;
    f=commit(g,line(r,Coin,3));
    assert(!f.hull && r.stage==End && g.entries()==1);
    auto loss=g.entry(0);
    assert(loss.outcome==Sunk && loss.detail.incoming==f.incoming && loss.detail.cells==9);
    assert(loss.totals.boss[1]==loss.totals.loss[1] && loss.detail.blocked==f.blocked);
    checkWire(g);
    auto finish=gate(BlackTide,2,CurrentRules,Warden,1);
    auto& b=finish.run;b.enter(0);b.life=1;
    f=commit(finish,line(b,Ward,4));
    assert(f.counter && !f.hit && !f.foe && b.detail.surges==1 && !b.detail.calmed);
    auto skip=gate(BlackTide,3,CurrentRules,Gunner,1);
    auto& c=skip.run;c.enter(0);c.life=1;
    f=commit(skip,line(c,Shot,4));
    assert(!f.foe && f.hit && !c.detail.surges && !c.detail.calmed);
    std::puts("PASS defeated before acting versus counter kill, same-run upgrades, lethal losses and final mitigation");
}
void reinforcements() {
    for(int tide=Calm;tide<TideCount;++tide)for(int n=0;n<=5;++n) {
        auto game=gate(tide,n,CurrentRules,Gunner,1);
        auto prior=gate(tide,n,AnchorProfile,Gunner,1);
        auto& r=game.run;auto& old=prior.run;
        const int k=tide?hi(0,n-2):0;
        assert(r.clawSupport()==k && r.risksClaw()==bool(tide && n>=2));
        assert(old.clawSupport()==(tide==BlackTide?k:0));
        const int gain=tide==High?k:0;
        assert(r.encounterLife()-old.encounterLife()==(tide?18:0)+12*gain);
        assert(r.guardianBoost()-old.guardianBoost()==2*gain);
        assert(r.fifthIncrease()==(tide && n==4?6:0));
        assert(old.fifthIncrease()==(tide && n==4?(tide==BlackTide?6:4):0));
        for(int j=0;j<3;++j)
            assert(r.openingAttack(0,j)-old.openingAttack(0,j)==(tide?3:0)+2*gain);
        const int hp=r.encounterLife(),hit=r.openingAttack(0,0);
        r.enter(0);old.enter(0);
        assert(r.maxLife==hp && r.damage()==hit && r.clawSupport()==k);
        checkWire(game);checkWire(prior,9);
    }
    std::puts("PASS 18 Claw support levels, previews and fifth victories on v9 and v13");
}
void raids() {
    for(int tide=0;tide<TideCount;++tide)for(int n=0;n<=5;++n) {
        auto g=gate(tide,n,TaskProfile,Gunner,2);
        auto old=gate(tide,n,AnchorProfile,Gunner,2);
        auto& r=g.run;
        auto& v=old.run;
        const int extra=tide?5+(5-limit(n,2,5))*(tide==High?5:7):0;
        assert(!r.raid(10,0) && !r.raid(10,2) && r.raid(10,1)==extra && !v.raid(10,1));
        assert(!r.raid(8,1) && !r.bosses.limit[2] && r.encounterLife()==(tide==BlackTide?325:tide?314:242));
        const int second=r.openingAttack(0,1);
        r.hp-=3;
        const int entry=r.hp,limitAtGate=r.maxhp;
        r.enter(0);v.enter(0);
        assert(r.bosses.hull[2]==entry && r.bosses.limit[2]==limitAtGate && !v.bosses.hull[2]);
        r.add(Figurehead);
        assert(r.bosses.limit[2]==limitAtGate && r.maxhp==limitAtGate+9);
        assert(r.nextHit().attack==second && !r.raid());
        checkWire(g,11);checkWire(old,9);
        r.round=v.round=1;
        assert(!v.raid() && r.raid()==extra && r.damage()==second);
        if(!tide)continue;
        auto invalid=g;invalid.run.maxLife++;
        assert(!check(invalid));
        for(auto& cell:r.board)cell={Ward,0};
        assert(r.responsePiece()==Coin && r.responseLength()==3 && !r.links({}).count);
        r.ensureRoute();r.ensureResponse();
        assert(r.links({}).count>=2);
        checkWire(g,11);
        Report report;
        Path coins=line(r,Coin,3);
        const auto snap=g;
        auto f=r.preview(coins,&report);
        assert(f.valid() && f.raidCut==extra && f.incoming==second-extra && f.nextMana==3);
        assert(report.amount[Report::Wound][Report::RepelRaid]==-extra && !std::memcmp(&snap,&g,sizeof g));
        coins.cast=true;
        f=r.preview(coins);
        assert(f.cost==3 && !f.raidCut && f.incoming==second);
        r.mana=ManaCap;
        assert(!r.responseLength());
        f=r.preview(coins);
        assert(f.cost==9 && f.nextMana==3 && f.raidCut==extra);
        r.mana=3;
        auto p=line(r,Ward,6);
        f=commit(g,p);
        assert(f.incoming==second-extra && f.raidCut==extra && f.nextMana==3 && r.mana==3);
        assert(r.round==2 && r.action()==Fury && !r.raid());
        assert(r.bosses.volleys==1 && r.bosses.repelled==1);
        assert(g.entry(0).bosses.hull[2]==entry);
        checkWire(g,11);
    }
    std::puts("PASS v11 18 finale routes, attack previews, cold start, raid counters, charge before casting and entry hull");
}
void escorts() {
    int count=0;
    for(int tide=Calm;tide<=BlackTide;++tide)for(int n=0;n<=5;++n)
    for(int who=0;who<3;++who)for(unsigned trials:{0u,unsigned(DoubleCrab)}) {
        auto g=gate(tide,n,CurrentRules,who,2,trials);
        auto& r=g.run;
        const int level=tide?limit(5-n,0,3):0,cost=tide==BlackTide?level:0;
        const int need=level+3,bonus=(tide==BlackTide?2:1)*level;
        assert(r.escorts()==level && r.raidNeed()==need && r.raidCost()==cost);
        r.enter(0);
        assert(r.crabArmor(1)==bonus+(trials?Carapace:0));
        assert(r.crabArmor(2)==2*r.crabArmor(1));
        r.round=1;
        for(auto& t:r.board)t={Ward,0};
        auto coins=line(r,Coin,3);
        const int threat=r.damage(),extra=r.raid();
        for(int bank=0;bank<=9;++bank)for(bool cast:{false,true}) {
            coins.cast=cast;r.mana=bank;
            assert((r.responseLength()==3)==(tide && bank<need));
            const auto before=g;
            Report ledger;
            auto f=r.preview(coins,&ledger);
            const int balance=lo(9,bank+f.charge-f.cost+f.refund);
            const bool defended=tide && balance>=need;
            assert(f.valid() && f.hit<r.life && f.charge==3 && !f.pearl);
            assert(f.raidCost==(defended?cost:0) && f.raidCut==(defended?extra:0));
            assert(f.incoming+f.stolenAttack+f.raidCut==threat && f.nextMana==balance-f.raidCost);
            assert(ledger.amount[Report::Mana][Report::RepelRaid]==-f.raidCost);
            assert(ledger.amount[Report::Wound][Report::RepelRaid]==-f.raidCut);
            int mana=0;
            for(auto change:ledger.amount[Report::Mana])mana+=change;
            assert(mana==f.nextMana-bank && !std::memcmp(&before,&g,sizeof g));
            auto resolved=g;
            auto result=commit(resolved,coins);
            assert(result.nextMana==f.nextMana && result.raidCost==f.raidCost);
            assert(resolved.run.bosses.volleys==!!tide && resolved.run.bosses.repelled==defended);
            if(resolved.run.stage==Fight)assert(resolved.run.mana==result.nextMana);
            checkWire(resolved);
            ++count;
        }
    }
    auto raid=[](int who) {
        auto g=gate(BlackTide,2,CurrentRules,who,2);
        g.run.enter(0);g.run.round=1;
        for(auto& t:g.run.board)t={Ward,0};
        return g;
    };
    {
        auto g=raid(Warden);
        auto& r=g.run;
        r.add(Pearl);r.mana=5;
        auto p=line(r,Ward,6);
        auto f=r.preview(p);
        assert(f.pearl==1 && !f.raidCost && !f.raidCut && f.nextMana==6);
        r.mana=6;r.life=1;
        f=commit(g,p);
        assert(f.raidCut==26 && f.raidCost==3 && f.nextMana==3+f.pearl);
        assert(!f.foe && !f.hit && f.counter && g.entry(0).bosses.repelled==1);
        checkWire(g);
    }
    {
        auto g=raid(Corsair);
        auto& r=g.run;
        r.mana=9;r.add(Invoice);
        auto p=line(r,Coin,4);p.cast=true;
        auto f=r.preview(p);
        assert(f.cost==9 && f.refund==2 && f.raidCut==26 && f.raidCost==3 && f.nextMana==3);
        assert(f.stolenAttack);
        r.life=f.hit-f.stolenAttack+1;
        f=commit(g,p);
        assert(f.stolenAttack && !f.foe && !f.raidCut && !f.raidCost && f.nextMana==6);
        assert(!r.bosses.volleys);
        checkWire(g);
    }
    {
        auto g=raid(Gunner);auto& r=g.run;
        r.mana=6;r.hp-=5;r.add(Hourglass);
        auto f=commit(g,line(r,Fix,3));
        assert(f.instant && !f.raidCut && !f.raidCost && r.mana==6 && !r.turns);
        r.add(Keg);r.add(Burst);r.add(CrabTip);
        auto p=line(r,Shot,5);
        r.board[5]={Crab,8};assert(r.push(p,5)==None);
        for(int i:{11,10,9,8})assert(r.push(p,i)==None);
        Report report;
        f=r.preview(p,&report);
        assert(f.kills==1 && f.raidCost==3 && report.amount[Report::Hit][Report::ShellArmor]==-6);
        const auto next=r.nextHit(&f);
        assert(next.plating==r.nextHit().plating-6);
        r.life=1;f=commit(g,p);
        assert(!f.raidCut && !f.raidCost && !f.incoming && !r.bosses.volleys);
        checkWire(g);
    }
    std::printf("PASS %d final escorts, two tiers of crab armor, retained mana, ledger, refunds, delayed pearl, half turns and lethal hits\n",count);
}
void cover() {
    for(int hero=Gunner;hero<=Corsair;++hero)for(unsigned rules:{AnchorProfile,CurrentRules}) {
        auto g=gate(BlackTide,4,rules,hero,2);
        auto& r=g.run;
        r.enter(0);
        const bool earns=hero==Gunner && rules==CurrentRules;
        for(auto& t:r.board)t={Shot,0};
        r.hp=r.maxhp/2+1;
        Path p=line(r,Shot,4);
        const auto healthy=r.preview(p);
        assert(!healthy.gunShield);
        --r.hp;
        Report report;
        const auto edge=r.preview(p,&report);
        assert(edge.gunShield==4*earns && edge.shield-healthy.shield==edge.gunShield);
        assert(edge.hit==healthy.hit && edge.raw==healthy.raw);
        assert(report.amount[Report::Shield][Report::Passive]==4*earns);
        p.len=3;
        assert(!r.preview(p).gunShield);
        if(hero!=Gunner)continue;
        r.add(Scope);r.sighted=1;
        assert(r.preview(p).gunShield==4*earns);
        r.sighted=0;r.add(GunnerMate);
        r.board[3]={Crab,6};
        for(int i:{3,4,5,11})assert(r.push(p,i)==None);
        auto mate=r.preview(p);
        assert(mate.kills==1 && mate.mate && mate.gunShield==4*earns);
        r.board[3]={Shot,0};r.board[4]={Crab,6};
        p={};
        for(int i:{0,1,2,3,4,5,11,10,9})assert(r.push(p,i)==None);
        const auto both=r.preview(p,&report);
        assert(both.gunShield==4*earns && report.amount[Report::Shield][Report::Passive]==4*earns);
        assert(report.amount[Report::Hit][Report::Passive]==4);
        p.len=5;
        for(int i:{5,11,10}) {r.board[i]={Fix,0};assert(r.push(p,i)==None);}
        auto repaired=r.preview(p);
        assert(repaired.heal && repaired.gunShield==4*earns);
        r.add(Keel);r.hp=r.maxhp/2;
        assert(r.preview(p).shield==repaired.shield+4);
    }
    for(unsigned rules:{AnchorProfile,CurrentRules}) {
        auto g=gate(BlackTide,2,rules,Warden,2);
        auto& r=g.run;
        r.add(WaveFlag);r.add(Rivets);
        r.enter(0);
        const auto first=commit(g,line(r,Ward,6));
        const int cap=rules==CurrentRules?5:6,rivets=cap+1;
        assert(first.blocked>=12 && first.counter>0 && r.heldShot==cap && r.rivetShield()==rivets);
        assert(std::strstr(r.perkInfo(WaveFlag).line2,cap==5?"5":"6"));
        assert(std::strstr(r.perkInfo(Rivets).line2,rivets==6?"6 盾":"7 盾"));
        Report report;
        r.preview(line(r,Shot,3),&report);
        assert(report.amount[Report::Hit][WaveFlag]==cap && report.amount[Report::Shield][Rivets]==rivets);
    }
    std::puts("PASS current and archived warden cannon storage and rivet shields agree with their descriptions");
    std::puts("PASS gunner half-hull defence, v9 carryover, scope, virtual shell, multiple salvos, repairs and keel");
}
void timing() {
    auto fight=[](int hero){
        auto g=gate(BlackTide,2,TaskProfile,hero,2);
        auto& r=g.run;
        r.enter(0);r.round=1;
        for(auto& t:r.board)t={Ward,0};
        return g;
    };
    {
        auto g=fight(Warden);auto& r=g.run;
        r.add(Pearl);r.mana=2;
        const auto f=commit(g,line(r,Ward,6));
        assert(f.pearl==1 && f.nextMana==3 && !f.raidCut && f.incoming==61);
        assert(r.bosses.volleys==1 && !r.bosses.repelled);
        checkWire(g,11);
    }
    {
        auto g=fight(Corsair);auto& r=g.run;
        r.add(Invoice);r.mana=7;
        auto p=line(r,Ward,4);p.cast=true;
        const auto f=commit(g,p);
        assert(f.cost==6 && f.refund==2 && f.raidCut==26 && f.incoming==35-f.stolenAttack);
        assert(r.bosses.repelled==1);
        checkWire(g,11);
    }
    {
        auto g=fight(Warden);auto& r=g.run;
        r.mana=3;r.life=1;
        auto f=commit(g,line(r,Ward,6));
        assert(!f.hit && f.counter && !f.foe && f.raidCut==26 && g.entry(0).bosses.repelled==1);
        checkWire(g,11);
    }
    {
        auto g=fight(Corsair);auto& r=g.run;
        r.mana=7;r.life=1;r.add(Invoice);
        auto p=line(r,Ward,4);p.cast=true;
        auto f=commit(g,p);
        assert(f.stolenAttack && !f.foe && !f.incoming && !f.raidCut && !r.bosses.volleys);
        checkWire(g,11);
    }
    {
        auto g=fight(Gunner);auto& r=g.run;
        r.mana=3;r.hp-=5;r.add(Hourglass);
        auto f=commit(g,line(r,Fix,3));
        assert(f.instant && !f.raidCut && !r.turns && !r.bosses.volleys && r.raid()==26);
        checkWire(g,11);
        r.life=1;r.mana=9;
        auto p=line(r,Shot,6);p.cast=true;
        f=commit(g,p);
        assert(f.hit && !f.incoming && !f.raidCut && !r.bosses.volleys);
        checkWire(g,11);
    }
    std::puts("PASS before-attack refunds, delayed pearls, counter kills, spell kills and free hourglass against raids");
}
Game historical(const char* filename,int version) {
    Game g;
    unsigned char data[SaveSize],copy[SaveSize];
    auto f=std::fopen(filename,"rb");
    assert(f && std::fread(data,1,SaveSize,f)==SaveSize && std::fgetc(f)==EOF);
    std::fclose(f);
    assert(data[4]==version && decode(g,data,SaveSize));
    assert(!g.run.heirloomRules());
    assert(version==9?g.run.anchorRules() && g.run.detail.edition==AnchorEdition:!g.run.anchorRules() && !g.run.detail.edition);
    assert(encode(g,copy,SaveSize) && !std::memcmp(data,copy,SaveSize));
    checkWire(g,version);
    return g;
}
void history() {
    historical("tests/fixtures/v7-trained.bin",7);
    historical("tests/fixtures/v9-logbook.bin",9);
    {
        auto before=historical("tests/fixtures/v9-anchored.bin",9);
        auto after=historical("tests/fixtures/v9-secured.bin",9);
        Path p;
        for(int i:{18,19,20,21})assert(before.run.push(p,i)==None);
        Forecast f;
        assert(before.run.resolve(p,before.meta,f) && f.deflected);
        assert(!std::memcmp(&before,&after,sizeof before));
    }
    historical("tests/fixtures/v8-web-end.bin",8);
    Game g=historical("tests/fixtures/v8-logbook.bin",8);
    assert(g.entries()==4);
    auto& r=g.run;auto& m=g.meta;
    char csv[CsvCapacity+1];
    auto report=[&](){
        int n=g.csv(csv,CsvCapacity);
        assert(n);csv[n]=0;
        return std::strstr(csv,"累计连格")!=nullptr;
    };
    assert(!report());
    r.finish(m,false);checkWire(g,8);
    r.begin(801,Warden,m,High,AdvancePay);
    checkWire(g);
    assert(g.entries()==5 && g.entry(0).detail.edition && !g.entry(1).detail.edition);
    assert(report() && std::strstr(csv,"0.5.5") && std::strstr(csv,"0.6.0"));
    for(int i=0;i<18;++i) {
        r.begin(121001+i,Gunner,m,Calm);
        r.enter(0);commit(g,line(r,Ward,3));
        r.finish(m,false);
        checkWire(g);
    }
    assert(g.entries()==16 && g.entry(15).seed==121003 && g.entry(0).seed==121018);
    r.begin(789,Warden,m,Calm);
    assert(g.entries()==17 && report());
    for(auto& row:m.log) {
        row.gear=~uint32_t(0);row.unique=deepMask|63;
    }
    assert(check(g) && report());
    checkWire(g);
    unsigned char data[SaveSize];
    for(int i=0;i<4;++i){g.audio=i;checkWire(g);}
    assert(encode(g,data,sizeof data));
    assert(data[4]==13 && data[8]+256*data[9]==2024);
    for(int pos:{144,144+90,144+120+84,144+120+85,16+1824,16+1825,16+1846,16+1853}) {
        unsigned char invalid[SaveSize];
        std::memcpy(invalid,data,SaveSize);
        invalid[pos]=255;
        // Recompute the file's non-cryptographic checksum to reach the
        // decoder's field checks for compact IDs and reserved padding.
        uint32_t sum=2166136261u;
        for(int j=16;j<16+2024;++j)sum=(sum^invalid[j])*16777619u;
        std::memcpy(invalid+12,&sum,4);
        auto before=g;
        assert(!decode(g,invalid,SaveSize) && !std::memcmp(&before,&g,sizeof g));
    }
    for(int i=0;i<7;++i) {
        auto bad=g;
        auto& d=bad.meta.log[0].detail;
        switch(i) {
        case 0:d.secured=23;break;
        case 1:d.calmed=42;break;
        case 2:d.blocked=255;break;
        case 3:d.edition=99;break;
        case 4:bad.run.detail.edition=0;break;
        case 5:bad.run.lineup[0][0]=256;break;
        case 6:bad.run.choice[Stops-1]=256;break;
        }
        assert(!check(bad) && !encode(bad,data,SaveSize));
    }
    App app;
    app.game=g;
    assert(app.act(Op::Archive) && app.act(Op::Logbook));
    assert(!app.logDetails);
    app.key(Key::Y);assert(app.logDetails);
    app.key(Key::Right);assert(app.logDetails && app.sheet==1);
    assert(app.act(Op::LogDetails) && !app.logDetails);
    app.key(Key::Cast);assert(app.logOrders && !app.logDetails);
    app.key(Key::Right);assert(app.logOrders && app.sheet==2);
    app.key(Key::Y);assert(!app.logOrders && app.logDetails);
    app.key(Key::Cast);assert(app.logOrders && !app.logDetails);
    assert(app.act(Op::Back) && app.act(Op::Logbook) && !app.logDetails && !app.logOrders && !app.sheet);
    assert(!std::memcmp(&app.game,&g,sizeof g));
    std::puts("PASS native v7/v8 snapshots, 16 archived plus active, packed v13 validation and a byte-exact v9 round, maximal inventory CSV and Y detail");
}
}
int main() {
    progression();
    response();
    remix();
    ledger();
    reinforcements();
    raids();escorts();
    cover();
    timing();
    history();
}
