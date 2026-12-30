#include "app.hpp"
#include "gate_fixture.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>

using namespace mh;
namespace {
Game arena(int captain=Gunner) {
    Game g;
    auto& r=g.run;
    r.begin(3769u,captain,g.meta,Calm,NoSupply,NavProfile); // Reference v7 gear interactions.
    r.day=2*Leg;
    r.enter(0);
    assert(r.stage==Fight);
    r.enemy=0;r.life=r.maxLife=220;r.hp=24;r.gold=23;
    r.triggers=ReefRules;
    return g;
}
void roundtrip(Game& g) {
    unsigned char bytes[SaveSize];
    Game copy;
    assert(check(g) && encode(g,bytes,sizeof bytes));
    assert(bytes[4]==(g.run.artRules() || g.meta.hasArts()?13:g.run.convoyRules() || g.meta.keepsCareer()?12:g.run.taskRules() || g.meta.hasOrders()?11:g.run.heirloomRules() || g.meta.needsFolio()?10:g.run.anchorRules() || g.meta.extendedJournal()?9:g.run.trialRules() || g.meta.hasLogbook()?8:g.run.navRules() || g.meta.hasStudies()?7:g.run.manaRules()?6:g.run.extended()?5:g.run.dark()?4:3));
    assert(decode(copy,bytes,sizeof bytes) && !std::memcmp(&g,&copy,sizeof g));
    g=copy;
    bytes[4]=bytes[4]==5?3:5;
    assert(!decode(copy,bytes,sizeof bytes));
}
Path chain(const Run& r,std::initializer_list<int> steps) {
    Path p;
    for(int i:steps)assert(r.push(p,i)==None);
    return p;
}
Path line(Run& r,const char* text) {
    Path p;
    for(auto& tile:r.board)tile={Fix,0};
    for(int i=0;text[i];++i) {
        const int j=(i/N)*N+(i/N%2?N-1-i%N:i%N);
        auto tile=text[i]=='p'?Shot:text[i]=='s'?Ward:text[i]=='g'?Coin:text[i]=='c'?Crab:Fix;
        r.board[j]={tile,tile==Crab?8:0};
        p.cell[p.len++]=j;
    }
    return p;
}
Forecast commit(Game& g,Path p) {
    auto& r=g.run;
    const auto before=g;
    Report a{},b{};
    Forecast f;
    auto expected=r.preview(p,&a);
    assert(expected.valid() && !std::memcmp(&g,&before,sizeof g));
    assert(r.resolve(p,g.meta,f,&b) && !std::memcmp(&a,&b,sizeof a) && !std::memcmp(&expected,&f,sizeof f));
    const int sums[]={f.hit,f.counter,f.shield,f.hurt,f.heal,f.coinDelta,f.nextMana-before.run.mana};
    for(int k=0;k<Report::Metrics;++k) {
        int sum=0;
        for(int n=0;n<Report::Sources;++n)if(a.amount[k][n]) {
            assert(*a.label(n,r.captain) && (n>=ItemCount || r.has(n)));
            sum+=a.amount[k][n];
        }
        assert(sum==sums[k]);
    }
    roundtrip(g);
    return f;
}
void drillOpenings() {
    for(int target=1;target<Lessons;++target)for(int who=0;who<3;++who) {
        Game g;prepareDrill(g,who,target,BlackTide,0);
        auto& r=g.run;
        assert(r.hard==BlackTide && r.stage==Fight);
        int breaks=0,parries=0,firstRaid=0;
        while(r.stage==Fight && r.round<30) {
            Path p;Forecast f;
            assert(r.hint(p) && r.resolve(p,g.meta,f));
            breaks+=f.rageBroken;
            parries+=f.parried>0;
            if(target==5 && r.round==2)firstRaid=f.raidCut;
        }
        assert(!r.life && r.hp);
        if(target==3)assert(parries>=2 && r.maxLife==203 && r.bossBoost()==4);
        if(target==5){
            constexpr int turns[]={7,6,8};
            assert(breaks && r.round==turns[who] && firstRaid==26 && r.detail.calmed);
            assert(r.bosses.repelled==(who==Warden?1:2));
        }
    }
    std::puts("PASS all 42 Black Tide drills, all captains interrupt the new boss");
}
void blackTide() {
    int inspected=0;
    for(int tide:{int(Calm),int(High),int(BlackTide)})for(int seed=1;seed<=60;++seed) {
        Game g;
        g.meta.wins=g.meta.voyages=1;g.meta.flags=8;
        auto& r=g.run;
        r.begin(13043u*seed,Gunner,g.meta,tide,NoSupply,ManaRules|LinkRules); // v6 and v5 comparison.
        for(int sea=0;sea<Sectors;++sea) {
            int clears=0;
            for(int day=sea*Leg;day<(sea+1)*Leg;++day) {
                r.day=day;assert(r.elitesCleared()==clears);
                for(int i=0;i<r.lanes();++i) {
                    if(!battleNode(r.route[day][i]))continue;
                    const auto before=g;
                    const bool elite=r.route[day][i]==Elite;
                    const int hp=r.encounterLife(i);
                    const int incoming[]={r.openingAttack(i,0),r.openingAttack(i,1),r.openingAttack(i,2)};
                    auto fight=g;auto& b=fight.run;
                    b.enter(i);assert(b.life==hp && b.maxLife==hp && b.stage==Fight);
                    for(int j=0;j<3;++j)assert(b.openingAttack(i,j)==incoming[j]);
                    assert(b.damage()==incoming[0]);
                    const bool revised=tide==BlackTide && sea && (elite || r.atGate());
                    assert(bool(b.triggers&BlackRules)==revised);
                    assert(!std::memcmp(&g,&before,sizeof g));
                    auto& a=b;
                    const int level=elite && revised?hi(0,clears-1):0;
                    constexpr int armor3[]={0,0,14,16,20},hp3[]={0,28,64,72,90},atk3[]={1,6,12,12,13};
                    constexpr int fogHp[]={0,28,76,86,108},fogAtk[]={1,6,14,15,17};
                    const auto lifeBonus=a.enemy==GhostShip?fogHp:hp3;
                    const auto damageBonus=a.enemy==GhostShip?fogAtk:atk3;
                    const int plate=level && sea==2?armor3[clears]:8*level;
                    assert(a.alertArmor()==plate && a.tideRules());
                    if(!elite && sea==1 && r.atGate()) {
                        constexpr int goals[]={151,183,221};
                        constexpr int blows[][3]={{11,28,12},{16,33,17},{22,39,23}};
                        assert(hp==goals[tide]);
                        for(int j=0;j<3;++j)assert(incoming[j]==blows[tide][j]);
                    }
                    if(revised) {
                        ++inspected;
                        auto old=fight;auto& e=old.run;
                        e.triggers&=~TideRules;
                        // v5 had reinforced escorts but no claw support.
                        assert(e.alertArmor()==10*level && !e.tideRules() && !e.clawSupport());
                        if(elite && sea==2) {
                            assert(hp-e.encounterLife(i)==lifeBonus[clears]-level*24);
                            for(int j=0;j<3;++j)assert(incoming[j]-e.openingAttack(i,j)==damageBonus[clears]-1-5*level);
                        }
                        e.triggers&=~BlackRules;
                        assert(!e.alertArmor());
                        e.maxLife=e.life=e.encounterLife(i);
                        assert(hp-e.life==(elite?(sea==2?lifeBonus[clears]:level*16):sea==2?0:44));
                        for(int j=0;j<3;++j) {
                            const int bonus=elite?(sea==2?damageBonus[clears]:1+level*3):sea==2?7:9+2*(j==1);
                            assert(e.openingAttack(i,j)+bonus==incoming[j]);
                        }
                        roundtrip(old);roundtrip(fight);
                        auto withdrawal=fight;withdrawal.run.finish(withdrawal.meta,false);
                        roundtrip(withdrawal);
                        if(!elite && sea==2) {
                            assert(e.surge()==38+e.bossBoost());
                            assert(a.surge()==45+a.bossBoost());
                        }
                    }
                    if(level) {
                        b.add(Keg);b.add(Burst);
                        auto shell=line(b,"pppppp");Report roll;
                        auto f=b.preview(shell,&roll);
                        assert(f.valid() && f.absorbed==lo(f.raw-b.guard(),plate) && !f.bypassed);
                        assert(f.hit+f.plating==f.raw && roll.amount[Report::Hit][Report::Reinforced]==-f.absorbed);
                        for(auto seq:{"ppppcsss","ppppcggg","ppppcgggg","ppppcrrr","ppppcppp","sss","ggg"}) {
                            auto tmp=fight;auto& t=tmp.run;
                            auto p=line(t,seq);
                            t.hp=t.maxhp=47;
                            auto result=commit(tmp,p);
                            if(result.kinds[Shot]) {
                                bool safe=result.kinds[Ward]>=3 || result.kinds[Coin]>=4;
                                assert(result.bypassed==plate*safe && result.kills==1);
                                assert(safe?!result.absorbed:result.absorbed>0);
                            }else assert(!result.absorbed && !result.bypassed);
                        }
                        if(sea==2) {
                            b.add(Helm);
                            auto p=line(b,"sssppp");auto steer=commit(fight,p);
                            assert(steer.steered && steer.bypassed==plate && !steer.absorbed);
                        }
                    }
                    if(elite)r.choice[day]=i;
                }
                clears+=r.node()==Elite;
            }
            assert(clears==5);
        }
    }
    std::printf("PASS %d Black Tide encounters, lane parity, escalating armour, replies, port reset and legacy saves\n",inspected);
}
void highUpgrade() {
    {
        // A fifth ghost already in battle at 0.5.1 keeps its 224 HP cap.
        // Both checkpoints came from the previous build, before retuning.
        unsigned char data[SaveSize],expected[SaveSize];
        auto read=[&](const char* path) {
            auto* file=std::fopen(path,"rb");
            assert(file && std::fread(data,1,SaveSize,file)==SaveSize);
            assert(std::fgetc(file)==EOF && !std::fclose(file));
        };
        read("tests/fixtures/v6-high-051.bin");
        Game g;
        assert(decode(g,data,sizeof data) && g.run.risingTide());
        auto& r=g.run;
        assert(r.day==28 && r.elitesCleared()==4 && r.enemy==GhostShip);
        assert(r.life==197 && r.maxLife==224 && r.mana==2 && r.damage()==45);
        Path p;
        assert(r.hint(p));commit(g,p);
        assert(r.life==188 && r.maxLife==224 && r.hp==2 && r.damage()==44);
        assert(encode(g,expected,sizeof expected));
        read("tests/fixtures/v6-high-051-next.bin");
        assert(!std::memcmp(data,expected,sizeof data));
    }
    // Real second turns saved by 0.5.0, seed 12001, gunner, Stock, 14 cells.
    struct Case {const char* file;int stop,maxLife,life,hit;};
    constexpr Case cases[]={
        {"tests/fixtures/v6-high-elite.bin",16,91,48,20},
        {"tests/fixtures/v6-high-gate.bin",20,169,114,30},
        {"tests/fixtures/v6-high-night.bin",30,295,195,29}
    };
    for(const auto& spec:cases) {
        Game g;
        unsigned char data[SaveSize],again[SaveSize];
        auto* file=std::fopen(spec.file,"rb");
        assert(file && std::fread(data,1,SaveSize,file)==SaveSize);
        assert(std::fgetc(file)==EOF && !std::fclose(file));
        assert(data[4]==6 && decode(g,data,SaveSize) && encode(g,again,SaveSize));
        assert(!std::memcmp(data,again,sizeof data));
        auto& r=g.run;
        assert(!r.risingTide() && r.tideRules() && r.manaRules() && r.mana==2);
        assert(r.day+1==spec.stop && r.round==1 && r.maxLife==spec.maxLife);
        assert(r.encounterLife(r.choice[r.day])==spec.maxLife && r.life==spec.life && r.damage()==spec.hit);
        for(int i=0;i<30 && r.stage==Fight;++i) {
            assert(!r.risingTide());
            Path p;assert(r.hint(p));
            const auto f=r.preview(p);
            const auto next=r.nextHit(&f);
            commit(g,p);
            if(r.stage==Fight)assert(r.damage()==next.attack);
        }
        assert(r.stage==End || r.stage==Prize);
        if(r.stage==Prize) {
            assert(r.pick(0,g.meta));
            if(r.stage==Camp)assert(r.sail(g.meta));
            int lane=0;
            while(lane<r.lanes() && !battleNode(r.route[r.day][lane]))++lane;
            assert(lane<r.lanes() && r.risingTide());
            const int expected=r.encounterLife(lane);
            r.enter(lane);
            assert(r.risingTide() && (r.triggers&HighRules) && r.maxLife==expected);
            roundtrip(g);
        }
    }
    int checked=0;
    for(int seed=1;seed<=48;++seed)for(int route=0;route<2;++route) {
        Game g;
        g.meta.wins=g.meta.voyages=1;g.meta.flags=8;
        auto& r=g.run;
        r.begin(10663u*seed,Gunner,g.meta,High,NoSupply,NavProfile); // 0.5.4 escalation table.
        for(int day=0;day<Stops;++day) {
            r.day=day;
            int chosen=0;
            for(int i=0;i<r.lanes();++i) {
                if((r.route[day][i]==Elite)==bool(route))chosen=i;
                if(!battleNode(r.route[day][i]))continue;
                auto calm=r,black=r;
                calm.hard=Calm;black.hard=BlackTide;
                const auto life=r.encounterLife(i);
                assert(calm.encounterLife(i)<=life && life<=black.encounterLife(i));
                for(int beat=0;beat<3;++beat) {
                    const int a=r.openingAttack(i,beat);
                    assert(calm.openingAttack(i,beat)<=a && a<=black.openingAttack(i,beat));
                }
                auto duel=g;
                auto& b=duel.run;
                b.enter(i);
                assert(b.risingTide() && !b.alertArmor() && !b.bossBoost() && !b.clawSupport());
                assert(b.maxLife==life && b.damage()==r.openingAttack(i,0));
                const auto wave=b.reinforcement();
                if(b.node()==Elite && b.sector()==2) {
                    const int n=b.elitesCleared();
                    assert(n>=0 && n<5);
                    constexpr int hull[]={0,28,56,64,66},ghost[]={0,28,70,80,96},hit[]={1,6,11,12,13};
                    assert(wave.life==(b.enemy==GhostShip?ghost:hull)[n] && wave.attack==hit[n]);
                    assert(wave.life==r.reinforcement(r.lineup[day][i]).life);
                    for(int foe:{9,int(Boxer),int(GhostShip)}) {
                        auto other=r;
                        other.lineup[day][i]=foe;
                        const auto preview=other.reinforcement(foe);
                        const int cap=other.encounterLife(i);
                        assert(preview.life==(foe==GhostShip?ghost:hull)[n]);
                        other.enter(i);
                        assert(other.maxLife==cap && other.reinforcement().life==preview.life);
                        auto upper=black;
                        upper.lineup[day][i]=foe;
                        assert(cap<=upper.encounterLife(i));
                    }
                }
                if(b.node()==Elite && b.sector() && !b.elitesCleared())
                    assert(wave.life==0 && wave.attack==1);
                if(b.node()==Gate) {
                    assert(b.maxLife==(b.sector()?183:69));
                    b.round=3;assert(b.pressure()==(b.sector()?3:2));
                    b.round=30;assert(b.pressure()==(b.sector()?7:6));
                }
                auto invalid=duel;
                invalid.run.hard=Calm;
                assert(!check(invalid));
                invalid=duel;invalid.run.triggers&=~TideRules;
                assert(!check(invalid));
                b.finish(duel.meta,false);
                assert(!(b.triggers&HighRules) && check(duel));
                ++checked;
            }
            r.choice[day]=chosen;
        }
    }
    std::printf("PASS %d High Tide encounters bounded by Calm and Black, per-rival HP, port resets, 0.5.0 and 0.5.1 battles resume\n",checked);
}
void tideUpgrade() {
    for(int i=0;i<2;++i) {
        auto read=[](const char* path,unsigned char* data) {
            auto* file=std::fopen(path,"rb");
            assert(file && std::fread(data,1,SaveSize,file)==SaveSize);
            assert(std::fgetc(file)==EOF && std::fclose(file)==0);
        };
        Game g;
        unsigned char old[SaveSize],want[SaveSize],after[SaveSize];
        read(i?"tests/fixtures/v5-slam.bin":"tests/fixtures/v5-alert.bin",old);
        read(i?"tests/fixtures/v5-parry.bin":"tests/fixtures/v5-flank.bin",want);
        assert(decode(g,old,SaveSize));
        auto& r=g.run;
        assert(!r.tideRules() && r.blackRules() && !r.clawSupport());
        if(i)assert(r.maxLife==177 && r.damage()==30 && r.action()==Slam);
        else assert(r.alertArmor()==30 && r.reinforcement().attack==16);
        const auto path=chain(r,{18,12,6,7,8,14,20,26});
        const auto result=commit(g,path);
        assert(i?result.parried==16:result.bypassed==30);
        assert(encode(g,after,SaveSize) && !std::memcmp(after,want,SaveSize));
        assert(!r.tideRules() && (i?r.damage()==16:r.reinforcement().life==72));
        // Finish on the old rules, take an actual reward and start fresh.
        r.life=1;
        commit(g,line(r,"ppppcsss"));
        assert(r.stage==Prize && r.tideRules() && !(r.triggers&DeepTriggers));
        assert(r.pick(0,g.meta));
        if(i) {
            assert(r.stage==Camp && r.sail(g.meta));
            assert(r.sector()==2 && !r.clawSupport());
        }
        assert(r.stage==Chart);
        int lane=0;
        while(lane<r.lanes() && !battleNode(r.route[r.day][lane]))++lane;
        assert(lane<r.lanes());
        r.enter(lane);
        assert(r.tideRules() && r.triggers&TideRules);
        roundtrip(g);
    }
    auto chart=gateExample(0);
    assert(chart.run.clawSupport()==2 && chart.run.risksClaw());
    chart.run.triggers|=TideRules;
    assert(!check(chart));
    const auto gate=gateExample(1);
    assert(gate.run.encounterLife()==221 && gate.run.openingAttack(0,1)==39);
    auto slam=gateExample(2);
    auto& b=slam.run;
    assert(b.damage()==39 && b.maxLife==221 && b.action()==Slam);
    assert(b.nextHit().attack==23);
    auto vulnerable=b;
    auto alone=vulnerable.preview(line(vulnerable,"pppp"));
    const auto result=commit(slam,chain(b,{18,12,6,7,8,14,20,26}));
    const auto expected=gateExample(3);
    assert(!std::memcmp(&slam,&expected,sizeof slam));
    assert(result.parried==16 && !alone.parried && result.hurt<alone.hurt && b.damage()==23);
    std::puts("PASS two byte-exact v5 carryovers, new rules on next encounter and claw parry");
}
void reserve() {
    int freq[8]={},replacements=0;
    for(unsigned seed=1;seed<=1200;++seed) {
        Game g;
        auto& r=g.run;
        r.begin(seed,seed%3,g.meta,Calm);
        const auto rng=r.rng;
        int crew=0;
        unsigned mask=0;
        for(int k=0;k<3;++k) {
            int id=r.reserveItem(k);
            assert(isDeep(id) && !isPersonal(id) && branchOf(id)==-1 && (r.cost(id)==(isCrew(id)?7:12)));
            unsigned bit=1u<<(id-DeepStart);
            assert(!(mask&bit));
            mask|=bit;crew+=isCrew(id);++freq[id-DeepStart];
        }
        assert(r.rng==rng && crew>=1 && crew<=2 && r.reserveItem(3)<0 && r.reserveItem(-1)<0);
        for(int j=0;j<2;++j) {
            r.day=j*Leg;r.stage=Prize;r.offer();
            for(int id:r.offers)assert(!isDeep(id));
        }
        // Give every regular card its own history bit, then reset per-stop
        // flags. Each old shelf can spend at most one of the three reserves.
        r.day=2*Leg;r.stage=Trade;
        r.history[0]=~0u;r.history[1]=63u<<(r.captain*6);
        g.audio=seed%4;
        const auto initial=g;
        for(int j=0;j<5;++j) {
            r.seen=r.seenUnique=0;
            auto old=r;
            auto replay=g;
            roundtrip(replay);
            r.offer();replay.run.offer();
            assert(!std::memcmp(&replay,&g,sizeof g));
            int found=0;
            for(int k=0;k<3;++k) {
                auto id=r.offers[k];
                if(!isDeep(id))continue;
                assert(!old.revealed(id) && r.revealed(id) && (mask&(1u<<(id-DeepStart))));
                auto shop=g;auto& u=shop.run;
                u.gold=u.price(k);
                assert(u.purchase(k) && u.has(id) && !u.gold && !u.purchase(k));
                roundtrip(shop);
                ++found;
            }
            assert(found==(j<3));
            replacements+=found;
            roundtrip(g);
        }
        assert((r.history[1]>>(DeepStart-CommonCount))==mask);
        // Revisiting an exhausted shop cannot create a fourth candidate.
        auto exhausted=g;
        exhausted.run.seen=~0u;
        exhausted.run.seenUnique|=63u<<(r.captain*6);
        assert(!exhausted.run.reroll() && !exhausted.run.alternative());
        auto lamp=initial;
        auto& h=lamp.run;
        h.stage=Prize;h.gold=20;lamp.meta.light=1;
        for(int s=0;s<Lanes;++s)if(h.route[h.day][s]==Hunt)h.choice[h.day]=s;
        h.offer();roundtrip(lamp);
        assert(h.reroll() && h.gold==16);
        roundtrip(lamp);
        assert(h.useLight(lamp.meta) && !lamp.meta.light && h.lightSpent==1);
        assert((h.history[1]>>(DeepStart-CommonCount))==mask && !h.useLight(lamp.meta));
        roundtrip(lamp);
        auto bad=lamp;
        bad.run.history[1]|=deepMask;assert(!check(bad));
        // The same seeded page with an unseen regular card must be left
        // alone. Drawing or replacing cards must consume exactly the same RNG.
        auto plain=initial,old=initial;
        plain.run.history[0]=plain.run.history[1]=0;
        plain.run.offer();old.run.offer();
        for(int id:plain.run.offers)assert(!isDeep(id));
        assert(plain.run.rng==old.run.rng);
        auto trial=initial;auto& v=trial.run;
        v.stage=Prize;
        for(int j=0;j<Lanes;++j)if(v.route[v.day][j]==Elite)v.choice[v.day]=j;
        v.offer();
        assert(isPersonal(v.offers[0]));
        v.stage=Salvage;v.rescue=Powder;v.offer();
        assert(v.offers[0]==Powder);
        v.stage=Prize;
        for(int j=0;j<Lanes;++j)if(v.route[v.day][j]==Escort)v.choice[v.day]=j;
        v.offer();for(int i:v.offers)assert(i<0);
        r.begin(seed,seed%3,g.meta,Calm);
        assert(!r.extended() && !r.count());
    }
    for(auto n:freq)assert(n>370 && n<530);
    std::printf("PASS 1200 voyage reserves, %d non-repeating replacements, stock, pricing, RNG, legacy IDs and save checks\n",replacements);
}
void crew() {
    auto g=arena();
    auto& r=g.run;
    r.add(Calibrator);
    line(r,"ppgpc");
    auto p=chain(r,{0,1});
    auto guided=r.traceCrab(p,4);
    assert(guided.path.len==5 && guided.path.cell[2]==2 && guided.path.cell[3]==3 && r.preview(guided.path).valid());
    assert(r.traceCrab({},4).path.len==5);
    assert(r.links(p).lit[3] && r.push(p,2)==Different && p.len==2);
    assert(r.push(p,3)==None && p.len==4 && p.cell[2]==2 && r.nextInput(p,2)==3);
    r.undo(p);assert(p.len==2);
    assert(r.push(p,3)==None && r.push(p,4)==None);
    auto f=commit(g,p);
    assert(f.hit==2 && f.kinds[Shot]==4 && f.converted==2 && !f.gain && f.kills==1 && !r.readyShot());
    line(r,"pgp");p=chain(r,{0});assert(r.push(p,2)==TooFar);
    commit(g,line(r,"ppp"));assert(!r.readyShot());
    commit(g,line(r,"sss"));assert(r.readyShot());
    line(r,"pgpgp");p=chain(r,{0,2});assert(r.push(p,4)==TooFar);
    line(r,"pcp");p=chain(r,{0});assert(r.push(p,2)==TooFar);
    line(r,"p");r.board[14]={Shot,0};p=chain(r,{0,14});
    assert(p.len==3 && p.cell[1]==7 && r.preview(p).valid());
    assert(r.push(p,0)==None && p.len==1);

    g=arena(Warden);r.add(Sentinel);r.add(Ram);r.add(Copper);
    for(int n=3;n<=6;++n) {
        p=line(r,"ssssss");p.len=n;
        auto trial=g;f=commit(trial,p);
        assert(f.incoming==8 && f.precise==(n<=5) && f.precision==(n==3?2:0) && f.fullBlock);
        assert(f.counter==14+6*(n<=5));
    }
    r.add(Anchor);
    f=r.preview(line(r,"ssss"));
    assert(!f.precise && f.shield==12);
    r.add(Carpenter);
    f=r.preview(line(r,"rrr"));
    assert(!f.precise && f.shield==8 && f.counter==4);
    f=r.preview(line(r,"sssc"));assert(!f.valid());
    p=line(r,"sssc");p.len=3;
    f=commit(g,p);
    assert(f.incoming==11 && f.precise && f.precision==1 && f.shield==11);

    for(int who:{Gunner,Warden,Corsair}) {
        g=arena(who);r.add(Keeper);r.add(Lamp);r.add(Sailmaker);
        f=commit(g,line(r,"ppppcsss"));assert(f.kills==1 && f.combo==1 && r.loaded());
        r.shuffle=1;assert(r.mix() && r.loaded());
        f=commit(g,line(r,"rrr"));assert(r.loaded() && !f.shell);
        auto trial=g;
        auto& v=trial.run;
        f=commit(trial,line(v,who==Gunner?"pppp":who==Warden?"ssss":"gggg"));
        assert(f.shell && !f.kills && !f.combo && !v.loaded() && !f.heal);
        if(who==Gunner) {
            assert(f.hit==18 && !f.shield);
            r.add(SignalFlag);r.add(GunnerMate);
            f=commit(g,line(r,"ppppc"));
            assert(f.shell && f.kills && f.hit==13 && f.shield==3 && !r.loaded());
        }else if(who==Warden) {
            assert(f.counter==f.blocked && f.shield==8);
            r.add(Echo);
            f=commit(g,line(r,"ssss"));assert(f.counter==f.blocked+3);
        }else {
            assert(!f.gain && f.charge==4 && f.hit==2 && f.shield==4);
            r.add(Gunboat);r.add(Invoice);r.add(Bounty);r.add(Smelter);
            auto prior=g;prior.run.magic=ManaRules;
            f=commit(prior,line(prior.run,"gggg"));assert(!f.gain && f.charge==1 && f.hit==25 && (prior.run.triggers&BoatUsed));
            f=commit(g,line(r,"gggg"));assert(!f.gain && f.charge==5 && f.hit==17 && !f.melted && (r.triggers&BoatUsed));
        }
    }
    g=arena();r.add(Engineer);
    commit(g,line(r,"ppp"));commit(g,line(r,"sss"));
    assert(r.earlier()==Shot && r.recent()==Ward);
    assert(!commit(g,line(r,"ppp")).cycled);
    assert(r.earlier()==Ward && r.recent()==Shot);
    f=commit(g,line(r,"ggg"));
    assert(f.cycled && f.hit==10 && f.heal==4 && r.earlier()<0 && r.recent()<0);
    std::puts("PASS deep crew calibration, active close guards, reserved passives for three captains and rolling three-colour history");
}
void relics() {
    Game g=arena(Warden);
    auto& r=g.run;
    r.add(Helm);r.add(Lamp);r.add(Sailmaker);r.add(WaveFlag);
    auto p=line(r,"ssspppc");
    assert(!r.preview(p).valid());p.len=3;
    assert(r.links(p).lit[3] && r.readyHelm());
    assert(r.push(p,3)==None && !r.preview(p).valid());
    assert(r.push(p,4)==None && r.push(p,5)==None && r.push(p,11)==Different);
    auto f=commit(g,p);
    assert(f.steered && !f.heal && !f.combo && f.shield==6 && f.hit==6 && f.counter==3);
    assert(r.heldShot==3 && !r.readyHelm());
    assert(!r.preview(line(r,"sssppp")).valid());
    assert(commit(g,line(r,"ppp")).hit==9);
    g=arena(Corsair);
    r.magic=0; // Preserve coverage of Smelter and deep-gear v5 saves.
    r.add(Smelter);r.add(Purser);r.add(Gunboat);r.add(Invoice);r.upgrades[Coin]=2;
    f=commit(g,line(r,"ppppcgggg"));
    assert(f.melted==6 && f.gain==13 && f.hit==23 && r.gold==36 && (r.triggers&BoatUsed));
    f=commit(g,line(r,"gggg"));
    assert(f.melted==4 && f.gain==9 && f.hit==10);
    f=commit(g,line(r,"ggggg"));
    assert(!f.melted && f.gain==14 && f.hit==3);
    g=arena(Gunner);
    r.add(Hourglass);r.add(Carpenter);r.add(Tinkerer);r.add(Engineer);r.add(Keeper);
    r.add(Calibrator);r.add(Scope);r.add(Anchor);r.add(Treasury);
    r.kit=ShieldKit;r.bank=6;r.heldShot=1;r.sighted=1;r.upgrades[Fix]=2;
    r.triggers|=ShellStored|Reloading|((Coin+1)<<RecentShift);
    r.hp=r.maxhp-2;
    p=line(r,"rrr");
    auto before=r;
    f=commit(g,p);
    assert(f.instant && f.heal==2 && !f.shield && !f.hit && !f.hurt && !f.spawn && !f.overflow);
    assert(r.turns==before.turns && r.round==before.round && r.loaded() && !r.readyShot() && r.heldShot==1);
    assert(r.rng!=before.rng && r.sighted && r.bank==6 && r.kit==ShieldKit && r.hp==r.maxhp);
    assert(r.triggers==(before.triggers|GlassSpent) && r.recent()==Coin);
    assert(before.nextHit(&f).total()==r.damage()+r.clawDamage()*r.crabs());
    r.hp-=8;f=commit(g,line(r,"rrr"));
    assert(!f.instant && f.heal==8 && f.overflow==2 && f.shield==24 && r.round==1);
    g=arena();r.add(Hourglass);r.hp=r.maxhp;
    assert(!r.preview(line(r,"rrr")).instant);
    r.hp-=8;assert(!commit(g,line(r,"rrrr")).instant && !(r.triggers&GlassSpent));

    g=arena();
    r.add(FoldMap);r.add(Net);
    line(r,"ppcgpp");r.board[3]={Crab,8};r.board[2]={Fix,0};
    p=chain(r,{1,0});assert(r.links(p).lit[5]);
    auto crossing=r.traceCrab(p,3);
    assert(crossing.path.len==5 && crossing.path.cell[2]==5 && r.preview(crossing.path).folded);
    assert(r.push(p,5)==None && r.preview(p).folded);
    r.undo(p);assert(r.push(p,5)==None && r.push(p,4)==None && r.push(p,3)==None);
    assert(r.push(p,15)==None && r.push(p,16)==None && r.push(p,17)==None);
    f=commit(g,p);assert(f.folded && f.kills==1 && f.combo==1 && f.kinds[Shot]==4 && f.kinds[Fix]==3);
    line(r,"rrr");p=chain(r,{0,5,11});
    assert(r.push(p,6)==TooFar && r.push(p,30)==TooFar);
    p=chain(r,{0,30,31});assert(r.preview(p).valid() && r.preview(p).folded);
    r.board[5]={Crab,6};p=chain(r,{0});
    assert(r.push(p,5)==TooFar && r.push(p,11)==TooFar && r.push(p,31)==TooFar);
    std::puts("PASS helm, first gold conversion, extra income, frozen turn, map edges and net combinations");
}
void touch(App& a,Touch event,int n) {
    a.touch(event,a.layout.centerX(n),a.layout.centerY(n)+a.layout.offset());
}
void tap(App& a,int n) {touch(a,Touch::Down,n);touch(a,Touch::Up,n);}
void controls() {
    for(int h:{0,592,620,720,840}) {
        App a;a.resize(h);a.page=Page::Sailing;a.game=arena();
        auto& r=a.game.run;
        r.add(Calibrator);r.add(FoldMap);
        line(r,"ppgppg");
        touch(a,Touch::Down,0);touch(a,Touch::Move,1);touch(a,Touch::Move,2);
        assert(a.path.len==2 && !r.turns);
        touch(a,Touch::Move,3);assert(a.path.len==4);
        touch(a,Touch::Move,2);assert(a.path.len==2);
        touch(a,Touch::Cancel,3);
        auto mid=a;
        touch(mid,Touch::Down,0);touch(mid,Touch::Move,2);touch(mid,Touch::Up,2);
        assert(mid.pausedPath && !mid.game.run.turns && mid.path.len==2);
        tap(mid,3);assert(mid.game.run.turns==1);
        touch(a,Touch::Down,0);touch(a,Touch::Move,3);touch(a,Touch::Up,3);
        assert(r.turns==1 && !r.readyShot() && a.strike.result.converted==2 && a.strike.before[2].type==Shot);
        a.game=arena();r.add(FoldMap);line(r,"ppggpp");
        auto original=a;
        touch(a,Touch::Down,1);touch(a,Touch::Move,0);touch(a,Touch::Up,0);
        assert(a.path.len==2 && !r.turns);
        tap(a,5);assert(r.turns==1 && a.strike.result.folded && a.strike.path.len==3);
        auto b=original;
        b.cursor=1;b.key(Key::A);b.key(Key::Left);b.key(Key::A);b.key(Key::Left);
        assert(b.cursor==5);b.key(Key::A);b.key(Key::A);
        assert(!std::memcmp(&a.game,&b.game,sizeof(Game)));
        a=original;line(r,"pppgpp");
        touch(a,Touch::Down,2);touch(a,Touch::Move,0);touch(a,Touch::Up,0);
        assert(a.path.len==3 && !r.turns);
        touch(a,Touch::Down,5);touch(a,Touch::Move,4);touch(a,Touch::Up,4);
        assert(a.strike.result.folded && a.strike.path.len==5 && r.turns==1);
        a=original;r.add(Calibrator);
        line(r,"pgp");a.example=chain(r,{0,2});
        tap(a,0);assert(a.nextTraceCell()==2);
        tap(a,2);assert(a.completeTrace());
        assert(a.act(Op::TraceBack) && a.path.len==1 && a.nextTraceCell()==2);
        assert(a.act(Op::TraceNext) && a.act(Op::Fire) && r.turns==1);
        a=original;r.add(Helm);line(r,"sssppp");
        touch(a,Touch::Down,0);touch(a,Touch::Move,5);touch(a,Touch::Up,5);
        assert(r.turns==1 && a.strike.result.steered && !r.readyHelm());
    }
    std::puts("PASS touch, drag, lift, D-pad, converted undo and guided steps on five screen sizes");
}
void practice() {
    for(int h:{0,592,720,840})for(int who=0;who<3;++who) {
        App a;a.resize(h);a.game=arena(who);
        const Game campaign=a.game;
        assert(a.act(Op::Training) && a.act(Op::Choose,who) && a.act(Op::Opponents));
        assert(a.act(Op::Target,5));
        const Game base=a.drill;
        int covered=0;
        for(int set=1;set<=7;++set) {
            assert(a.act(Op::Ship) && a.fitting());
            if(set%2)a.key(Key::X);
            else assert(a.act(Op::Loadout));
            assert(a.loadout==set%7 && !a.sheet);
            int count=0;
            for(int id=DeepStart;id<ItemCount;++id)if(a.drill.run.has(id)) {
                ++count;covered|=1<<(id-DeepStart);
            }
            assert(count==(set<4?3:set==5?1:0));
            if(set==4)assert(a.drill.run.canBoard() && a.drill.run.canDive());
            if(set==5)assert(a.drill.run.mana==2 && a.drill.run.has(Smelter));
            if(set==6)assert(a.drill.run.has(Helmsman) && a.drill.run.has(Compass));
            assert(a.drill.run.rng==base.run.rng && !std::memcmp(a.drill.run.board,base.run.board,sizeof base.run.board));
            a.key(Key::B);
            auto game=a;
            assert(game.act(Op::Depart) && game.act(Op::Hint) && game.act(Op::Fire));
            assert(!std::memcmp(&game.game,&campaign,sizeof(Game)));
        }
        assert(covered==255 && !std::memcmp(&a.drill,&base,sizeof base));
        assert(!std::memcmp(&a.game,&campaign,sizeof campaign));
    }
    std::puts("PASS eight trial items on identical boards, active save and practice RNG isolated");
}
void plans() {
    int checked=0;
    for(unsigned seed=1;seed<=40;++seed)for(int who=0;who<3;++who) {
        auto g=arena(who);auto& r=g.run;
        r.rng=seed*8791;r.layout(false);r.add(Net);
        r.add(Helm);r.add(FoldMap);r.add(Calibrator);
        for(int turn=0;turn<4 && r.stage==Fight;++turn) {
            const auto options=r.plans(10);
            assert(options.count);
            for(int n=0;n<options.count;++n) {
                const auto& target=options.move[n].path;
                Path p;
                while(p.len<target.len) {
                    const int next=r.nextInput(target,p.len),prior=p.len;
                    assert(r.push(p,next)==None && p.len>prior);
                }
                assert(p.len<=10 && !std::memcmp(p.cell,target.cell,sizeof(int)*p.len));
                assert(r.preview(p).valid());++checked;
            }
            commit(g,options.move[0].path);
        }
    }
    std::printf("PASS %d hints rebuilt with actual inputs and exact previews\n",checked);
}
}
int main() {
    reserve();crew();relics();controls();practice();plans();blackTide();highUpgrade();tideUpgrade();drillOpenings();
}
