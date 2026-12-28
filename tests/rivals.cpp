#include "harbor.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>
using namespace mh;

static void restore(Game& g) {
    char data[SaveSize];
    Game copy;
    assert(encode(g,data,SaveSize) && decode(copy,data,SaveSize));
    assert(!std::memcmp(&g,&copy,sizeof g));
    g=copy;
}
static Game fight(int foe,int sector=1,int hard=0,int who=Gunner,int seed=17) {
    Game g;
    g.meta.voyages=g.meta.wins=1;
    if(hard==BlackTide)g.meta.flags=1<<(who+3);
    auto& r=g.run;
    r.begin(10663u*seed,who,g.meta,hard);
    r.day=sector*Leg;
    const int kind=foe==Boxer || foe==GhostShip || (foe==7 && !sector)?Elite:Hunt;
    int lane=0;
    while(lane<r.lanes() && r.route[r.day][lane]!=kind)++lane;
    assert(lane<r.lanes());
    r.lineup[r.day][lane]=foe;
    const int life=r.encounterLife(lane),damage=r.openingAttack(lane,0);
    r.enter(lane);
    assert(r.stage==Fight && r.enemy==foe && r.life==life && r.damage()==damage);
    restore(g);
    return g;
}
static Path draw(Run& r,const char* stroke) {
    for(auto& t:r.board)t={Fix,0};
    Path p;
    for(int j=0;stroke[j];++j) {
        int cell=j/N*N+(j/N%2?N-1-j%N:j%N);
        char c=stroke[j];
        r.board[cell]={c=='p'?Shot:c=='s'?Ward:c=='g'?Coin:c=='c'?Crab:Fix,c=='c'?6:0};
        assert(r.push(p,cell)==None);
    }
    return p;
}
static void checkMap() {
    int first[2]={},seen[FoeCount]={},order[2][6]={};
    constexpr int expected[NodeCount]={7,4,1,2,1,5,0,0,5,2};
    for(int seed=1;seed<=384;++seed) {
        Game g;
        auto& r=g.run;
        r.begin(seed*397u,seed%3,g.meta,0);
        auto before=r;
        r.plan(0);
        assert(!std::memcmp(&r,&before,sizeof r));
        r.gold+=25;r.add(Keg);r.add(Anchor);
        r.plan(0);
        assert(r.rng==before.rng && !std::memcmp(r.route,before.route,sizeof r.route));
        assert(!std::memcmp(r.lineup,before.lineup,sizeof r.lineup));
        for(int sea=0;sea<Sectors;++sea) {
            int count[NodeCount]={},elites[FoeCount]={};
            int previous=-1,middle=0,market=-1;
            for(int stop=0;stop<Leg-1;++stop) {
                int d=sea*Leg+stop;
                bool battle[FoeCount]={};
                int id=0;
                for(int i=0;i<Lanes;++i) {
                    int kind=r.route[d][i],foe=r.lineup[d][i];
                    ++count[kind];
                    assert(!bossNode(kind));
                    if(battleNode(kind)) {
                        assert(foe>=0 && foe<FoeCount && !battle[foe]);
                        ++seen[foe];battle[foe]=true;
                    }
                    if(kind==Elite) {
                        assert(foe!=previous);
                        previous=foe;++elites[foe];id+=1;
                    }
                    if(kind==Escort)id+=2;
                    if(kind==Market) {
                        if(market==-1) {market=stop-2;assert(market==0 || market==1);++first[market];}
                        else assert(stop==7);
                    }
                    if(kind==Haven)assert(stop==8);
                }
                if(stop>=4 && stop<=6) {
                    assert(id>=1 && id<=3);
                    middle=middle*10+id;
                }
            }
            for(int i=0;i<NodeCount;++i)assert(count[i]==expected[i]);
            if(sea)for(int e:{9,int(Boxer),int(GhostShip)})assert(elites[e]==1 || elites[e]==2);
            else assert(elites[5]+elites[7]==5);
            const int combinations[]={123,132,213,231,312,321};
            int i=0;while(i<6 && middle!=combinations[i])++i;
            assert(i<6);++order[market][i];
        }
        restore(g);
    }
    for(int i=0;i<2;++i) {
        assert(first[i]);
        for(int n:order[i])assert(n);
    }
    for(int e=Puffer;e<FoeCount;++e)assert(seen[e]);
    std::puts("PASS 1152 sector charts, two market timings and six middle orders, no duplicate combatants or repeated elite");
}
static void needlesAndSiphon() {
    auto g=fight(Puffer);
    auto& r=g.run;
    assert(r.action()==Needles && r.responsePiece()==Shot && r.responseLength()==3);
    Report log;
    auto hit=r.preview(draw(r,"ppp"),&log);
    assert(hit.deflected==NeedleDodge && hit.incoming==r.damage()-NeedleDodge);
    assert(log.amount[Report::Wound][Report::Slip]==-NeedleDodge);
    assert(!r.preview(draw(r,"pppp")).deflected);
    assert(r.preview(draw(r,"pppcsss")).deflected==NeedleDodge);
    assert(!r.preview(draw(r,"pppcppp")).deflected);
    assert(!r.preview(draw(r,"sss")).deflected);
    r.round=1;assert(!r.preview(draw(r,"ppp")).deflected);
    r.round=2;assert(r.preview(draw(r,"ppp")).deflected==NeedleDodge);
    g=fight(Jelly);
    r.round=1;
    r.life=27;
    auto weak=draw(r,"ggg");
    auto steal=r.preview(weak);
    assert(steal.hurt>=DrainCap && steal.drained==DrainCap && steal.foe==r.life+DrainCap);
    auto guarded=r.preview(draw(r,"sssss"));
    assert(guarded.hurt==2 && guarded.drained==2 && guarded.foe==r.life+2);
    assert(!r.preview(draw(r,"ssssss")).drained);
    r.life=r.maxLife-2;
    assert(r.preview(draw(r,"ggg")).drained==2);
    r.life=r.maxLife;
    assert(!r.preview(draw(r,"ggg")).drained);
    r.life=4;
    auto kill=r.preview(draw(r,"ppp"));
    assert(!kill.foe && !kill.drained && !kill.incoming);
    r.life=5;r.captain=Warden;
    auto reflect=r.preview(draw(r,"sssss"));
    assert(reflect.hurt==2 && !reflect.foe && !reflect.drained);
    r.captain=Gunner;r.life=15;r.hp=32;
    auto p=draw(r,"ppp");
    const auto intended=r.preview(p);
    assert(r.resolve(p,g.meta,hit) && hit.drained==DrainCap && r.life==15 && r.hp==20);
    assert(!std::memcmp(&intended,&hit,sizeof hit));
    restore(g);
    std::puts("PASS exact three cannons over one or two segments and wound-based recovery without resurrection or excess HP");
}
static void pursuitAndFog() {
    auto g=fight(Boxer);
    auto& r=g.run;
    r.life=r.maxLife=100;
    r.add(Anchor);
    Forecast actual;
    auto p=draw(r,"pppcsss");
    auto shown=r.preview(p);
    assert(!shown.deflected && shown.lead==Shot && r.lastLead()==-1);
    auto next=r.nextHit(&shown);
    assert(next.action==FollowUp && next.attack==r.openingAttack(r.choice[r.day],1));
    assert(r.resolve(p,g.meta,actual));
    assert(r.lastLead()==Shot && r.action()==FollowUp && r.responsePiece()==Ward && r.links({}).count);
    assert(r.damage()==next.attack && r.clawDamage()*r.crabs()==next.claws);
    restore(g);
    assert(r.mix() && r.lastLead()==Shot && r.links({}).count);
    restore(g);
    auto bad=draw(r,"ppp");
    assert(!r.preview(bad).deflected);
    auto good=draw(r,"sss");
    Report log;
    assert(r.resolve(good,g.meta,actual,&log));
    assert(actual.deflected==FeintBonus && r.lastLead()==Ward && r.responsePiece()==Shot);
    assert(log.amount[Report::Wound][Report::Feint]==-FeintBonus);
    restore(g);
    assert(r.resolve(draw(r,"ppp"),g.meta,actual));
    assert(actual.deflected==FeintBonus && r.lastLead()==-1 && r.action()==NoTalent);
    restore(g);
    r.triggers|=5<<LeadShift;assert(!check(g));
    g=fight(GhostShip);
    r.life=r.maxLife=105;
    assert(r.guard()==FogArmor && r.summons());
    auto partial=draw(r,"ppppc");
    auto alone=r.preview(partial,&log);
    assert(!alone.unload && alone.deflected==ThinFog && alone.plating && alone.spawn);
    assert(alone.incoming==r.damage()-ThinFog && log.amount[Report::Wound][Report::ThinMist]==-ThinFog);
    assert(!log.amount[Report::Wound][Report::ClearMist]);
    auto previous=g;
    previous.run.triggers&=~RivalSkills;
    restore(previous);
    assert(previous.run.damage()+1==r.damage() && !previous.run.preview(partial).deflected);
    auto kill=g;
    kill.run.life=1;
    auto fin=kill.run.preview(draw(kill.run,"pppppppc"));
    assert(!fin.foe && !fin.incoming && !fin.deflected);
    auto drive=g;
    assert(drive.run.resolve(partial,drive.meta,actual) && !std::memcmp(&actual,&alone,sizeof actual));
    restore(drive);
    auto linked=draw(r,"ppppcsss");
    const int attack=r.damage();
    auto clear=r.preview(linked,&log);
    assert(clear.unload && !clear.plating && clear.deflected==ClearFog && clear.incoming==attack-ClearFog);
    assert(!log.amount[Report::Wound][Report::Unload] && log.amount[Report::Wound][Report::ClearMist]==-ClearFog);
    assert(r.resolve(linked,g.meta,actual) && r.crabs()==1 && r.guard()==FogArmor);
    restore(g);
    std::puts("PASS punch sequence follows initial color across shuffle and save, fog ship armor and combo mitigation");
}
static void shoals() {
    for(int sea:{1,2})for(int tide:{Calm,High,BlackTide}) {
        auto g=fight(7,sea,tide);
        auto& r=g.run;
        assert(r.pryShell() && r.guard()==2);
        for(const char* path:{"pppp","ssss","gggg","mmmm"}) {
            auto p=draw(r,path);
            auto first=p;
            --first.len;
            assert(r.links(first).lit[p.last()] && !r.preview(first).unload);
            Report report;
            auto f=r.preview(p,&report);
            assert(f.unload && !f.plating && f.hit==f.raw && report.amount[Report::Hit][Report::Breach]==ShellBonus);
            auto old=g;
            old.run.triggers&=~RivalSkills;
            restore(old);
            auto before=old.run.preview(p);
            assert(!before.unload && before.raw+ShellBonus==f.raw);
            Forecast result;
            auto actual=g;
            assert(actual.run.resolve(p,actual.meta,result) && !std::memcmp(&result,&f,sizeof f));
            assert(actual.run.guard()==2);
            restore(actual);
        }
        for(const char* path:{"ppp","ppppp","pppc","pppcssss","ppppc"})
            assert(!r.preview(draw(r,path)).unload);
        for(int foe:{4,int(GhostShip)}) {
            g=fight(foe,sea,tide);
            auto old=g;
            old.run.triggers&=~RivalSkills;
            restore(old);
            assert(old.run.damage()+sea==r.damage() && old.run.nextHit().attack+sea==r.nextHit().attack);
            if(foe==4) {
                assert(r.action()==InkClaw && r.clawDamage()==(sea==1?5:7));
                assert(old.run.clawDamage()==(sea==1?3:7));
                auto path=draw(r,"ppppc");
                r.board[35]={Crab,6};
                auto f=r.preview(path);
                assert(f.incoming==r.damage()+r.clawDamage() && r.nextHit(&f).claws==2*r.clawDamage());
            }
        }
    }
    std::puts("PASS four matching tiles only, restored armor, ink claws and old saves in all tides");
}
// Exercise each beat explicitly. A correct final hull value alone is not
// enough if the attack preview or the carried status disagrees with it.
static void chargeAndDive() {
    for(int tide:{Calm,High,BlackTide}) {
        auto g=fight(1,1,tide);
        auto& r=g.run;
        const int side=r.choice[r.day];
        assert(r.charging() && r.shoalRules());
        const int second=r.openingAttack(side,1),third=r.openingAttack(side,2);
        auto prior=g;
        prior.run.triggers&=~RivalSkills;
        restore(prior);
        assert(prior.run.nextHit().attack==second-ChargeBonus);
        for(const char* path:{"pppp","ssss","gggg","mmmm","pppcgggg","ppppp"}) {
            auto p=draw(r,path);
            auto first=p;--first.len;
            if(!r.preview(first).longChain)assert(r.links(first).lit[p.last()]);
            auto f=r.preview(p);
            assert(f.longChain && !f.deflected && r.nextHit(&f).attack==second-ChargeBonus);
        }
        assert(!r.preview(draw(r,"pppcggg")).longChain);
        auto early=g;
        Forecast resolved;
        auto p=draw(early.run,"ssss");
        assert(early.run.resolve(p,early.meta,resolved));
        restore(early);
        assert(early.run.interrupted && !early.run.charging() && early.run.damage()==second-ChargeBonus);
        auto f=early.run.preview(draw(early.run,"gggg"));
        assert(!f.deflected && f.incoming==second-ChargeBonus && early.run.nextHit(&f).attack==third-BoltReduction);
        r.round=1;
        assert(r.damage()==second && r.nextHit().attack==third);
        assert(!r.preview(draw(r,"ggg")).deflected);
        Report report;
        p=draw(r,"mmmm");
        f=r.preview(p,&report);
        assert(f.deflected==ChargeBonus && f.incoming==second-ChargeBonus);
        assert(report.amount[Report::Wound][Report::Discharge]==-ChargeBonus);
        assert(r.nextHit(&f).attack==third-BoltReduction && r.resolve(p,g.meta,resolved));
        assert(!std::memcmp(&f,&resolved,sizeof f));
        restore(g);
        assert(r.interrupted && r.damage()==third-BoltReduction);
        p=draw(r,"ssssssss");
        assert(r.resolve(p,g.meta,resolved) && !r.interrupted && r.charging());
        prior.run.round=1;
        f=prior.run.preview(draw(prior.run,"gggg"));
        assert(!f.deflected && f.incoming==second-ChargeBonus && prior.run.nextHit(&f).attack==third-BoltReduction);

        for(int purse:{0,1,2,3,19}) {
            g=fight(2,1,tide,Warden);
            r.gold=purse;r.round=1;
            const int attack=r.openingAttack(r.choice[r.day],2);
            const int amount=lo(purse,GullLoot);
            assert(r.action()==Plunder && r.nextHit().attack==attack+amount*DivePerCoin);
            f=r.preview(draw(r,"ssssssss"));
            assert(!f.hurt && !f.stolen && r.nextHit(&f).attack==attack);
            f=r.preview(draw(r,"ggg"));
            assert(!f.gain && f.charge==3 && f.stolen==amount && r.nextHit(&f).attack==attack+amount*DivePerCoin);
            p=draw(r,"mmm");
            f=r.preview(p);
            assert(f.stolen==amount && r.nextHit(&f).attack==attack+amount*DivePerCoin);
            assert(r.resolve(p,g.meta,resolved) && r.recoverable==amount);
            restore(g);
            assert(r.damage()==attack+amount*DivePerCoin && r.diveBonus()==amount*DivePerCoin);
            prior=g;
            prior.run.triggers&=~RivalSkills;
            restore(prior);
            assert(prior.run.damage()==attack);
            auto old=prior.run.preview(draw(prior.run,"ppp"));
            assert(!old.deflected && old.recovered==amount);
            auto miss=g;
            auto missed=draw(miss.run,"mmm");
            assert(miss.run.resolve(missed,miss.meta,resolved) && !resolved.recovered);
            assert(!miss.run.recoverable && miss.run.gold==purse-amount && !miss.run.diveBonus());
            f=r.preview(draw(r,"sss"));
            assert(!f.hit && f.counter && !f.deflected && f.recovered==amount && f.incoming==r.damage());
            p=draw(r,"ppp");
            f=r.preview(p,&report);
            assert(f.hit && f.deflected==amount*DivePerCoin && f.incoming==attack && f.recovered==amount);
            assert(report.amount[Report::Wound][Report::Intercept]==-f.deflected);
            assert(report.amount[Report::Income][Report::Retrieved]==amount);
            auto final=g;final.run.life=1;
            auto kill=final.run.preview(p);
            assert(!kill.foe && !kill.incoming && !kill.deflected && kill.recovered==amount);
            const int after=r.nextHit(&f).attack;
            assert(r.resolve(p,g.meta,resolved) && !std::memcmp(&f,&resolved,sizeof f));
            assert(r.hp && r.damage()==after && !r.recoverable && r.gold==purse);
            restore(g);
        }
    }
    std::puts("PASS early and late charge, full block, partial theft, direct vs counter recovery, expired dives and old saves");
}
static void liveForecasts() {
    int count=0,windows=0;
    for(int hard=0;hard<=1;++hard)for(int sector:{1,2})for(int who=0;who<3;++who)
    for(int foe:{1,2,int(Puffer),int(Jelly),int(Boxer),int(GhostShip)})for(int seed=1;seed<=24;++seed) {
        auto g=fight(foe,sector,hard,who,seed);
        auto& r=g.run;
        if(seed%2==1)r.add(Keg);
        if(seed%3==1)r.upgrades[Shot]=1;
        if(seed%4==0)r.add(Copper);
        for(int turn=0;turn<12 && r.stage==Fight;++turn) {
            if(r.responseLength()) {
                assert(r.links({}).count>0);
                ++windows;
            }
            auto original=g;
            Path path;
            assert(r.hint(path));
            auto f=r.preview(path);
            auto next=r.nextHit(&f);
            assert(!std::memcmp(&g,&original,sizeof g));
            assert(f.foe==hi(0,r.life-f.hit-f.counter)+f.drained && f.foe<=r.maxLife);
            assert(f.drained>=0 && f.drained<=lo(f.hurt,DrainCap));
            Forecast actual;
            assert(r.resolve(path,g.meta,actual) && !std::memcmp(&f,&actual,sizeof f));
            if(r.stage==Fight) {
                assert(r.life==f.foe && r.hp==f.hull);
                assert(r.damage()==next.attack && r.action()==next.action);
                assert(next.claws==r.clawDamage()*r.crabs());
                if(foe==Boxer)assert(r.lastLead()==(r.round%3?f.lead:-1));
            }else assert(!next.total());
            restore(g);++count;
        }
    }
    assert(windows && count>2000);
    std::printf("PASS %d new rival strokes including %d response windows, attack previews and saves\n",count,windows);
}

// Example data for the offline captain's handbook. Each of the eight
// gestures starts on the very same board, before any refill or enemy hit.
static void examples(bool output) {
    struct Pair {int foe,sea;};
    const int lines[][9]={
        {0,1,2,-1},{0,1,2,3,-1},{0,1,2,3,4,-1},{6,7,8,9,-1},
        {0,1,2,3,10,-1},{0,1,2,3,10,9,8,7,-1},
        {0,1,2,3,10,15,14,13,-1},{0,1,2,3,10,11,16,17,-1}
    };
    int count=0;
    if(output)std::printf("[");
    for(auto enemy:{Pair{7,0},Pair{4,1},Pair{4,2},Pair{GhostShip,2}})
    for(int tide=0;tide<TideCount;++tide)for(int who=0;who<3;++who) {
        auto g=fight(enemy.foe,enemy.sea,tide,who);
        auto& r=g.run;
        assert(!r.count() && !r.round && r.hp==32);
        for(auto& t:r.board)t={Fix,0};
        for(int p:{0,1,2,3,4,13,14,15})r.board[p]={Shot,0};
        for(int p:{6,7,8,9})r.board[p]={Ward,0};
        for(int p:{11,16,17})r.board[p]={Coin,0};
        r.board[10]={Crab,r.armoredCrab()?8:6};
        if(output)std::printf("%s[%d,%d,%d,%d,%d",count?",":"",r.damage(),r.clawDamage(),r.board[10].hp,r.life,r.guard());
        for(const auto& line:lines) {
            Path p;
            for(int i:line) {
                if(i<0)break;
                assert(r.push(p,i)==None);
            }
            const auto f=r.preview(p);
            assert(f.valid() && f.foe && f.hull==hi(0,32-f.hurt) && f.blocked+f.hurt==f.incoming);
            auto copy=g;
            Forecast live;
            assert(copy.run.resolve(p,copy.meta,live) && !std::memcmp(&live,&f,sizeof live));
            if(output)std::printf(",[%d,%d,%d,%d,%d,%d,%d,%d,%d]",f.hit,f.counter,f.deflected,
                                 f.blocked,f.hurt,f.incoming,f.charge,f.plating,int(f.unload));
            ++count;
        }
        if(output)std::printf("]");
    }
    if(output)std::puts("]");
    else std::printf("PASS %d handbook strokes across all captains and tides\n",count);
}

// Two successive gestures on one board. All first moves stay in the top
// three rows. A real refill and the new crab leave the lower runs available.
static void twoTurns(bool emit) {
    int examples=0;
    if(emit)std::printf("[");
    for(int scenario=0;scenario<5;++scenario)for(int tide:{Calm,High,BlackTide})
    for(int who:{Gunner,Warden,Corsair}) {
        auto start=fight(scenario?2:1,1,tide,who);
        auto& r=start.run;
        r.round=1;
        r.gold=scenario?scenario-1:3;
        const Piece row[]={Shot,Ward,Coin,Coin,Ward,Shot};
        for(int i=0;i<Cells;++i)r.board[i]={row[i/N],0};
        for(int i=Cells-3;i<Cells;++i)r.board[i]={Fix,0};
        const int attack=r.damage();
        if(emit)std::printf("%s[%d,%d",examples?",":"",r.gold,attack);
        auto move=[](const Run& run,int cell,int n,Piece piece) {
            Path p;
            for(int i=0;i<n;++i) {
                assert(run.board[cell+i].type==piece);
                assert(run.push(p,cell+i)==None);
            }
            return p;
        };
        for(int a=0;a<4;++a) {
            auto after=start;
            const int x=hi(0,a-1);
            auto p=move(r,x*N,a?4:3,row[x]);
            auto f=r.preview(p);
            assert(f.valid() && f.hull && f.foe && f.spawn==1);
            auto next=r.nextHit(&f);
            Forecast actual;
            assert(after.run.resolve(p,after.meta,actual) && !std::memcmp(&actual,&f,sizeof f));
            restore(after);
            auto& second=after.run;
            assert(second.damage()==next.attack && second.crabs()==1 && next.claws==second.clawDamage());
            if(emit)std::printf(",[%d,%d,%d,%d,%d,%d,%d,%d,%d",f.incoming,f.blocked,f.hull,
                f.stolen,f.coins,f.hit+f.counter,next.attack,next.claws,second.diveBonus());
            for(int b=0;b<4;++b) {
                auto turn=after;
                auto reply=move(second,b==3?Cells-3:(5-b)*N,b==0 || b==3?3:4,b==3?Fix:row[5-b]);
                auto h=second.preview(reply);
                assert(h.valid() && h.incoming==next.total()-h.deflected);
                assert(turn.run.resolve(reply,turn.meta,actual) && !std::memcmp(&actual,&h,sizeof h));
                assert(turn.run.hp==h.hull && turn.run.gold==h.coins);
                if(emit)std::printf(",[%d,%d,%d,%d,%d,%d,%d,%d,%d]",h.incoming,h.blocked,h.heal,
                    h.hull,h.recovered,h.coins,h.deflected,h.hit,h.counter);
                ++examples;
            }
            if(emit)std::printf("]");
        }
        if(emit)std::printf("]");
    }
    assert(examples==720);
    if(emit)std::puts("]");
    else std::puts("PASS 720 paired handbook decisions including real refill and crab spawn");
}
int main(int argc,char** argv) {
    if(argc==2 && !std::strcmp(argv[1],"--pair")){twoTurns(true);return 0;}
    bool emit=argc==2 && !std::strcmp(argv[1],"--manual");
    examples(emit);
    if(emit)return 0;
    checkMap();
    needlesAndSiphon();
    pursuitAndFog();
    shoals();
    chargeAndDive();
    twoTurns(false);
    liveForecasts();
}
