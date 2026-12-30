// Exercise merchants and rewards independently of the board generator. The
// routing and post-combat choices have their own random stream. No file IO.
#include "harbor.hpp"
#ifdef MH_TRIAL_STARTS
#include "practice.hpp"
#endif
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <random>
#include <string>
#include "station_trace.hpp"
#include "career.hpp"
#ifdef MH_SEARCH_STUDY
#include <unordered_map>
#endif
using namespace mh;
#ifdef MH_SEARCH_STUDY
namespace mh { int studyVisits=120; bool studyCommission=false; }
constexpr int PoolMax=20;
#else
constexpr int PoolMax=10;
#endif

namespace {
enum Policy { Wander, Stock, Safe, HuntElites, AllElites, Equipped, StopAtTwo, StopAtThree, StopAtFour };
// Research-only quota per sea. A route commits to its choices before seeing
// any board, offers or rewards. Ordinary uniform quotas remain unchanged.
int itinerary[Sectors]={5,5,5};
int upgrade[Sectors-1]={Shot,Shot};
int stormChoice=1;
// Optional fixed decisions based on visible information only. Zero means
// take the usual storm improvement. The game never reads these switches.
int lootLife=0,lootScore=0,claimChoice=0;
#ifdef MH_SEARCH_STUDY
// Counterfactuals for one event, never available in the game or main sweep.
int stormAdjust=0;
#endif
int eliteLimit(int policy,int sea) {
    return policy==Equipped?itinerary[sea]:policy>=StopAtTwo?2+policy-StopAtTwo:5;
}
// Each encounter is counted once, including defeats. Keep hull lost after
// recovery separate from gross wounds dealt after shields and before post-fight rest.
struct BattleStats {
    int battles=0,entry=0,turns=0,strikes=0,wounds=0,damage=0;
    int netLoss=0,healed=0,rescued=0,perfect=0,quick=0,lost=0;
    int danger=0,visible=0,countered=0,finish=0,gear=0;
};
struct StatsAtSea {
    BattleStats encounters[FoeCount]{};
    int reached=0, alive=0, cleared=0, gear=0, money=0;
    int offers=0, fixed=0, shortList=0;
    int markets=0, empty=0, shortShop=0, bought=0, repairs=0;
    int ports=0, missing=0, late=0, lateShop=0;
    int turns=0, wounds=0, free=0, kills=0, threats=0, damage=0;
};
int choice(const Run& r,int lane,int policy) {
    const bool enough=policy>=AllElites && r.elitesCleared()>=eliteLimit(policy,r.sector());
    if(policy>=AllElites) {
        if(!enough)for(int i=0;i<r.lanes();++i)if(r.route[r.day][i]==Elite)return i;
        policy=Stock;
    }
    if(policy==Wander || r.lanes()==1 || !r.day)return lane;
    // In the black tide cohort the fourth policy keeps the same rescue
    // strategy as Safe, but clears up to two elites while hull allows.
    if(policy==HuntElites) {
        if(r.bossBoost()>0 && r.hp>=r.maxhp*2/3)
            for(int i=0;i<r.lanes();++i)if(r.route[r.day][i]==Elite)return i;
        policy=Safe;
    }
    auto cost=[&](int side) {
        const int n=r.route[r.day][side];
        if(policy==Stock) {
            switch(n) {
                case Market:return r.gold>=7?0:4;
                case Elite:return enough?20:r.hp>=r.maxhp*3/4?1:6;
                case Wreck:return r.hp>12?2:4;
                case Hunt:return 3;
                case Haven:return 0;
                case Squall:return 2;
                default:return 5;
            }
        }
        switch(n) {
            case Market:return r.gold>=7?1:5;
            case Haven:return r.hp+5<=r.maxhp?0:4;
            case Wreck:return 2;
            case Squall:return 3;
            case Beacon:return 4;
            case Hunt:return r.count()<2?0:6;
            case Escort:return 8;
            default:return 10;
        }
    };
    for(int i=0;i<r.lanes();++i)if(cost(i)<cost(lane))lane=i;
    return lane;
}
int stock(const Run& r) {
    int count=0;
    for(int item:r.offers)if(item>=0 && !r.has(item))++count;
    return count;
}

// Audit the actual board after the normal pilot's optional shuffle. An
// attack is answered only if the turn can be survived. A direct kill also
// works, but a killing counter still takes the incoming attack first.
struct ResponseAudit {
    enum Threat { Early, Last, Theft, Dive, Count, Recover };
    bool follow=false;
    struct Tally {int seen=0, finish=0, chosen=0, shown=0, possible=0;
        int pending=0, linked=0, stopped=0, counterOnly=0;};
    Tally total[Sectors][Count]{};
    static bool answers(const Run& r,Threat kind,const Forecast& f) {
        if(!f.valid() || !f.hull)return false;
        if(kind==Recover)return f.recovered>0;
        if(f.hit>=r.life)return true;
        if(kind==Theft)return !f.hurt;
        if(kind==Dive)return f.deflected>0;
        return f.longChain;
    }
    // Only search if the list did not already provide a witness. Use the
    // same legal gesture rules, without the hint's per-start search budget.
    static bool find(const Run& r,Threat kind,const Path& p,int length) {
        const int a=p.last();
        const int radius=(r.netJump(p,p.len)?2:1)*(N+1);
        for(int i=p.len?hi(0,a-radius):0;i<(p.len?lo(Cells,a+radius+1):Cells);++i) {
            if(p.has(i))continue;
            Path next=p;
            if(r.push(next,i)!=None)continue;
            if(next.len>=3 && answers(r,kind,r.preview(next)))return true;
            if(next.len<length && find(r,kind,next,length))return true;
        }
        return false;
    }
    void inspect(const Run& r,const Path& path,int length) {
        Threat kind;
        if(r.charging())kind=r.round%3?Last:Early;
        else if(r.enemy==2 && r.action()==Plunder)kind=Theft;
        else if(r.diveBonus())kind=Dive;
        else return;
        auto& t=total[r.sector()][kind];
        auto chosen=r.preview(path);
        ++t.seen;
        if(chosen.hit>=r.life)++t.finish;
        bool hit=answers(r,kind,chosen);
        t.chosen+=hit;
        if(!hit) {
            const auto menu=r.plans(length);
            for(int j=0;j<menu.count;++j)
                hit|=answers(r,kind,r.preview(menu.move[j].path));
        }
        t.shown+=hit;
        const bool possible=hit || find(r,kind,{},length);
        t.possible+=possible;
        // Follow the pilot's actual next board only when no safe block or
        // immediate kill existed, money changed hands and both survived.
        if(follow) {
            assert(kind==Dive);
            ++t.linked;
            if(possible)++t.stopped;
            else t.counterOnly+=find(r,Recover,{},length);
        }
        follow=kind==Theft && !possible && chosen.stolen && chosen.hull && chosen.foe;
        t.pending+=follow;
    }
    void report(int length,int tide,int policy,int who) const {
        const char* names[Count]={"early","last","theft","dive"};
        for(int s=0;s<Sectors;++s)for(int k=0;k<Count;++k) {
            const auto& t=total[s][k];
            if(t.seen)std::printf("%d,%d,%d,%d,%d,%s,%d,%d,%d,%d,%d,%d,%d,%d,%d\n",length,tide,policy,who,s+1,
                names[k],t.seen,t.finish,t.chosen,t.shown,t.possible,t.pending,t.linked,t.stopped,t.counterOnly);
        }
    }
};

// Same pilot as the economy study. Only choose among actual offers; never
// inject gear. Even a guaranteed pick consumes the original policy draw.
struct BranchTrial {
    // -1 random, 0/1 visible offers, 2/3 also reroll. Modes 4/5/6 only
    // choose the opening (first branch, second branch, crew) then play randomly.
    int mode;
    int first=-1, secondAt=0, thirdAt=0, redrafts=0, fees=0, lamps=0, changed=0;
    int target() const {return mode<0 || mode==6?-1:mode%2;}
    bool seekMissing() const {return mode==2 || mode==3;}
    int pieces(const Run& r,int branch) const {
        int n=0;
        for(int i=exclusive(r.captain);i<exclusive(r.captain+1);++i)
            n+=branchOf(i)==branch && r.has(i);
        return n;
    }
    int preferred(const Run& r,unsigned draw) const {
        if(mode<0 || (mode>=4 && r.day))return -1;
        if(mode==6) {
            for(int i=0;i<3;++i)if(unsigned(r.offers[i])<CrewCount)return i;
            return -1;
        }
        int matching[3]={},n=0;
        for(int i=0;i<3;++i)if(branchOf(r.offers[i])==target())matching[n++]=i;
        return n?matching[draw%unsigned(n)]:-1;
    }
    // Separate sensitivity study. Aim only at shelves that can offer a
    // personal relic. An item promised for the port cannot be drafted now.
    void seek(Run& r,Meta& m) {
        if(!seekMissing() || preferred(r,0)>=0)return;
        const bool port=r.stage==Camp;
        if(!port && r.node()!=Elite && r.node()!=Gate)return;
        bool eligible=false;
        for(int i=exclusive(r.captain);i<exclusive(r.captain+1);++i)
            eligible|=branchOf(i)==target() && i!=r.promised && !r.has(i);
        if(!eligible)return;
        const int fee=r.draftFee();
        if(port && r.gold<14+fee)return;
        if(r.reroll()) {++redrafts;fees+=fee;}
        if(!port && preferred(r,0)<0 && r.useLight(m))++lamps;
    }
    void record(const Run& r,int stop) {
        if(target()<0)return;
        const int n=pieces(r,target());
        if(!secondAt && n>=2)secondAt=stop;
        if(!thirdAt && n==3)thirdAt=stop;
    }
    void report(const Run& r,int length,int policy,int seed) const {
        assert(r.lightSpent==lamps && (seekMissing() || (!redrafts && !lamps)));
        assert(mode!=6 || first<CrewCount);
        assert(mode<0 || first<0 || branchOf(first)==target());
        assert(target()<0 || (thirdAt>0)==(pieces(r,target())==3));
        assert(!thirdAt || (secondAt && secondAt<=thirdAt && thirdAt<=r.day+1));
        std::printf("%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n",
            length,r.hard,policy,r.captain,seed,mode,first,r.day+1,r.win,pieces(r,0),pieces(r,1),
            secondAt,thirdAt,redrafts,fees,lamps,changed,r.hp,r.gold,r.turns,r.payout,r.count());
    }
};

// Offline study only. No change to Run's deal, save format or playable builds.
// Count only cards actually put on a screen. Chart previews and empty
// supply slots are not counted again as permanent items.
// The stress pilot looks at the same prices, menus and hint as the player.
// It never inspects the seed, unrevealed shop contents or future boards.
// Six independent changes between the two all-elite pilots. Test subsets
// only on --pool variant 6. Keep the policy RNG draws even for fixed picks.
enum Decision { RankPrize=1, RefreshPrize=2, RankTrade=4, RankPort=8,
                PreferCannon=16, RescueCrew=32, AllDecisions=63 };
int studyDecisions=AllDecisions;
int reserveGold=0, reserveStart=0;
bool keepInsurance(const Run& r,int slot) {
    // Sensitivity check only, no change to repairs, actual purchases or the
    // main cohorts. Only cargo bought after receiving Insurance is screened.
    return reserveGold>0 && r.day+1>=reserveStart && r.has(Insurance) &&
           r.gold<reserveGold+r.price(slot);
}
bool reportDecisions=false, traceFights=false, tracePack=false, traceStations=false, allPolicies=false;
#ifdef MH_SEARCH_STUDY
// All subsets start separately. Only memoize the pure hint for a byte-for-byte
// identical Run within ONE seed. Search limits are fixed by the invocation.
std::unordered_map<std::string,Path> hints;
#endif
bool pilotHint(const Run& r,Path& path,int length) {
#ifdef MH_SEARCH_STUDY
    if(allPolicies) {
        std::string key(reinterpret_cast<const char*>(&r),sizeof r);
        auto [it,inserted]=hints.try_emplace(key);
        if(inserted && !r.hint(it->second,length))return false;
        path=it->second;
        return path.len>0;
    }
#endif
    return r.hint(path,length);
}
const bool previous=std::getenv("MH_PRE_LINKS")!=nullptr;
const bool preNav=previous || std::getenv("MH_PRE_NAV");
const bool preTrials=preNav || std::getenv("MH_PRE_TRIALS");
const bool navAudit=std::getenv("MH_NAV_AUDIT")!=nullptr;
const bool preAnchor=preTrials || std::getenv("MH_PRE_ANCHOR");
const bool preHeirlooms=preAnchor || std::getenv("MH_PRE_HEIRLOOMS");
const bool preTasks=preHeirlooms || std::getenv("MH_PRE_TASKS");
const bool preConvoy=preTasks || std::getenv("MH_PRE_CONVOY");
const bool preArts=preConvoy || std::getenv("MH_PRE_ARTS");
const char* taskRoute=std::getenv("MH_TASK_ROUTE");
const bool logAudit=std::getenv("MH_LOG_AUDIT")!=nullptr;
const bool countLinks=!previous && std::getenv("MH_LINK_AUDIT");
int weight(int id) {
    if(!previous)switch(id) {
        case Boarding:case Purser:case Smelter:return 8;
        case GunnerMate:case Pearl:case Diver:case Helmsman:case Lucky:return 7;
        case Compass:return 6;
    }
    switch(id) {
        case Keg:case Net:case Lamp:case Scarab:case Calibrator:case FoldMap:return 10;
        case Treasury:case Copper:case Anchor:case Figurehead:case CrabTip:
        case Cartographer:case Harpooner:case Cook:case Bell:case Insurance:return 9;
        case Medic:case Sharpshooter:case Chainshot:case Firebrand:case Sailmaker:
        case Tank:case Burst:case Helm:case Hourglass:case Engineer:return 8;
        case Keel:case Sextant:case Carpenter:case Grapnel:case Sailcloth:
        case Powder:case Tinkerer:case Sentinel:case Keeper:return 7;
        default:return id<0?0:isPersonal(id)?6:4;
    }
}
#ifdef MH_SEARCH_STUDY
// Visible item prices only. This comparison changes the purchasing pilot,
// never the rewards, repair policy, eligibility to buy or in-game input.
enum Savings { Spend, Reserve10, Reserve14, ProtectInsurance, ProtectBoth, Late10, SavingsCount };
int savings=Spend;
bool spendBelowFloor(const Run& r,int slot) {
    if(!savings || r.stage==Prize || (savings==Late10 && r.day+1<20))return false;
    const int id=r.offers[slot];
    const bool insurance=r.has(Insurance) || id==Insurance;
    const bool fleet=r.has(Ledger) || id==Ledger;
    if(!insurance && (!fleet || savings==ProtectInsurance))return false;
    const int floor=savings==Reserve14 || (savings==ProtectBoth && fleet)?14:10;
    return r.gold-r.price(slot)<floor;
}
#endif
int ratedSlot(const Run& r,const BranchTrial& trial) {
    int best=-1,top=0;
    for(int i=0;i<3;++i) {
        const int id=r.offers[i];
        if(id<0 || (r.stage!=Prize && !r.canPurchase(i)))continue;
#ifdef MH_SEARCH_STUDY
        if(spendBelowFloor(r,i))continue;
#endif
        const int score=weight(id)+(branchOf(id)==trial.target()?12:0);
        if(score>top){best=i;top=score;}
    }
    return best;
}

// Use only visible offers. A seek does not reveal its replacement in advance.
int seekSlot(const Run& r) {
    if(!r.canSeek())return -1;
    int low=8,slot=-1;
    for(int i=0;i<3;++i)if(r.seekChoices(i) && r.canPurchase(i) && weight(r.offers[i])<low) {
        low=weight(r.offers[i]);slot=i;
    }
    return slot;
}
int moveQuality(const Run& r,const Forecast& f) {
    return (f.hull?0:-10000)+(f.foe?0:2000)-110*(f.insured || f.rescued)+
        6*(r.life-f.foe+f.hull-r.hp)+10*f.nextMana+12*f.ammo+9*f.kills+17*f.combo+3*f.relief;
}
const bool measureMana=std::getenv("MH_MANA_AUDIT")!=nullptr;
const bool measureArt=std::getenv("MH_ART_AUDIT")!=nullptr;
struct PoolAudit {
    int variant;
    bool seen[ItemCount]={};
    int sightings=0, hunts=0, swapped=0, bought=0;
    unsigned used=0;
    int elites=0,clean=0,eliteLost=0,eliteTurns=0,eliteWounds=0,eliteEntry=0;
    int longMoves=0,extraLong=0,longest=0,protectedShots=0,outflanked=0;
    int finalElites[5]={};
    int spells[4]={}, battles=0, charged=0, bonus=0, refund=0, markets=0, foughtWithSpell=0;
    int rerolls=0, fees=0, lanterns=0, improved=0, rescues=0, ranked=0, targets=0;
    int boarded=0, mates=0, dives=0, pearls=0, ammo=0, keeps=0, mixes=0, seeks=0, openings=0;
    int starts=0, floats=0, spent=0, practiced=0, flood=0, broken=0;
    // Count only committed casts and actual conditional effects. Do not
    // include previews, rejected candidates or instant repairs.
    int procs=0,cut=0,extraHit=0,artMana=0,nextWard=0,raidSaves=0,wardUsed=0;
    void recordArt(const Run& r,const Forecast& f,int ready,int required,int relief) {
        const int shock=r.art()==ShockArmor && f.blocked>=BraceThreshold?r.spell().bonus[f.spellTier()]:0;
        const bool proc=shock || f.salvoCut || f.artRefund || f.relief || f.pincer;
        if(proc)assert(r.form && f.cost);
        procs+=proc;
        cut+=f.salvoCut;
        extraHit+=f.pincer+shock;
        nextWard+=f.relief;
        wardUsed+=lo(relief,hi(0,f.blocked-(f.shield-relief)));
        if(f.raidCut && ready+f.charge+f.refund-f.cost-f.artRefund<required)++raidSaves;
        artMana+=f.artRefund;
    }
    bool castYet=false;
    void battle(){++battles;castYet=false;}
    void record(const Forecast& f,int cells) {
        // Count only final actions. A rejected line before a shuffle never counts.
        if(!f.instant) {
            floats+=f.buoy>0;spent+=f.buoy;practiced+=f.skill;broken+=f.surgeCut>0;
            ++spells[f.spellTier()];charged+=f.charge;bonus+=f.extra;refund+=f.refund;
            if(f.cost && !castYet){++foughtWithSpell;castYet=true;}
            longMoves+=cells>10;
            extraLong+=cells>14;
            longest=hi(longest,cells);
            protectedShots+=f.bypassed>0 || f.absorbed>0;
            outflanked+=f.bypassed>0;
        }
        if(f.converted>=0)used|=1;
        if(f.precise)used|=2;
        if(f.shell)used|=4;
        if(f.cycled)used|=8;
        if(f.steered)used|=16;
        if(f.melted || f.salvo || f.ammo)used|=32;
        boarded+=f.boarded!=0;mates+=f.mate;dives+=f.dived;pearls+=f.pearl!=0;ammo+=f.salvo;
        if(f.instant)used|=64;
        if(f.folded)used|=128;
    }
    int endSeen[3]={},endOwned[3]={};
    int lateMenus=0, lateOld=0, lateSlots=0, lateFresh=0;
    int portLimit() const {return variant==1?2:variant==2?1:3;}
    void observe(Run& r) {
        if(r.stage==Chart && (r.day==10 || r.day==20 || r.day==29)) {
            const int n=r.day==10?0:r.day==20?1:2;
            endSeen[n]=sightings;endOwned[n]=r.count();
        }
        if(r.stage!=Prize && r.stage!=Trade && r.stage!=Camp && r.stage!=Storm && r.stage!=Salvage)return;
        // Sensitivity study. The normal deal has already consumed its RNG.
        // Use existing supply cards instead of every other ordinary hunt
        // after the first port, keeping the number of battles unchanged.
        if(variant==3 && r.stage==Prize && r.day>=10 && r.node()==Hunt && ++hunts%2==0) {
            for(int& id:r.offers)id=-1;
            ++swapped;
        }
        int old=sightings,slots=0;
        for(int id:r.offers)if(id>=0) {
            assert(id<ItemCount);
            if(!seen[id]){seen[id]=true;++sightings;}
            ++slots;
        }
        if(r.day>=20 && slots) {
            ++lateMenus;lateOld+=old==sightings;
            lateSlots+=slots;lateFresh+=sightings-old;
        }
    }
    void report(const Run& r,const BranchTrial& trial,int policy,int seed) const {
        int held[3]={},viewed[3]={};
        for(int i=0;i<ItemCount;++i) {
            const int k=isCrew(i)?0:isPersonal(i)?2:1;
            held[k]+=r.has(i);viewed[k]+=seen[i];
            assert(!r.has(i) || seen[i]);
        }
        assert(!r.win || (endSeen[2]==sightings && endOwned[2]==r.count()));
        const int stats[]={variant,r.hard,r.captain,trial.mode,policy,seed,r.day+1,r.win,r.count(),
            held[0],held[1],held[2],viewed[0],viewed[1],viewed[2],sightings,
            endSeen[0],endSeen[1],endSeen[2],endOwned[0],endOwned[1],endOwned[2],
            lateMenus,lateOld,lateSlots,lateFresh,swapped,bought,trial.thirdAt,r.gold,r.hp,r.turns};
        for(unsigned i=0;i<sizeof stats/sizeof stats[0];++i)std::printf("%s%d",i?",":"",stats[i]);
        if(variant>=4) {
            unsigned shown=r.history[1]>>(DeepStart-CommonCount),got=r.unique>>(DeepStart-CommonCount);
            unsigned allowed=0;
            for(int i=0;i<3;++i)allowed|=1u<<(r.reserveItem(i)-DeepStart);
            assert(!(used&~got) && !(got&~shown) && !(shown&~allowed));
            std::printf(",%u,%u,%u,%u",allowed,shown,got,used);
            if(variant>=5) {
                if(r.win) {
                    int target=0;
                    for(int i=0;i<Sectors;++i) {
                        int cleared=0;
                        for(int d=i*Leg;d<(i+1)*Leg;++d)cleared+=r.route[d][r.choice[d]]==Elite;
                        assert(cleared==eliteLimit(policy,i));
                        target+=cleared;
                    }
                    assert(elites==target);
                }
                assert(!r.win || (trial.first>=0 && branchOf(trial.first)==trial.target()));
                std::printf(",%d,%d,%d,%d,%d,%d,%d,%d",elites,clean,eliteLost,eliteTurns,
                    eliteWounds,eliteEntry,r.node(),r.elitesCleared());
            }
            std::printf(",%d,%d,%d,%d,%d",longMoves,extraLong,longest,protectedShots,outflanked);
            if(variant>=5)for(int foe:finalElites)std::printf(",%d",foe);
        }
        if(measureMana)std::printf(",%d,%d,%d,%d,%d,%d,%d,%d,%d",spells[1],spells[2],spells[3],
            battles,foughtWithSpell,charged,bonus,refund,markets);
        if(countLinks)std::printf(",%d,%d,%d,%d,%d,%d,%d,%d,%d",boarded,mates,dives,pearls,ammo,mixes,keeps,seeks,openings);
        if(navAudit)std::printf(",%d,%d,%d,%d,%d,%d,%d,%d",r.supply,r.course,starts,floats,spent,practiced,flood,broken);
        if(logAudit) {
            const auto& t=r.log;
            std::printf(",%u,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d",r.trials,r.refit,r.fights,
                t.perfect,t.benefit,t.paid,t.loss[0],t.loss[1],t.loss[2],t.boss[0],t.boss[1],t.boss[2],r.slain);
            if(!preAnchor) {
                const auto& d=r.detail;
                std::printf(",%d,%d,%d,%d,%d,%d,%d,%d,%d",d.edition,d.cells,d.anchors,d.secured,d.surges,
                    d.calmed,d.incoming,d.blocked,d.buoy);
                if(!preHeirlooms) {
                    const auto& b=r.bosses;
                    std::printf(",%d,%d,%d,%d,%d,%d,%d,%d",b.hull[0],b.limit[0],b.hull[1],b.limit[1],b.hull[2],b.limit[2],b.volleys,b.repelled);
                }
            }
        }
        if(taskRoute)std::printf(",%d,%d,%d,%d,%d,%d,%d",r.tasks.sea[0],r.tasks.sea[1],r.tasks.sea[2],r.tasks.spending(),
                                r.tasks.firstPrize(),r.tasks.coverageDrops(),r.tasks.fleetDrops());
        if(reportDecisions)std::printf(",%d,%d,%d,%d,%d,%d,%d,%d",studyDecisions,rerolls,fees,
            lanterns,improved,rescues,ranked,targets);
        if(measureArt)std::printf(",%d,%d,%d,%d,%d,%d,%d,%d",r.form,procs,cut,extraHit,artMana,nextWard,wardUsed,raidSaves);
        std::puts("");
    }
};

// Use precisely the same steering and compass preferences inside a paired replay.
Path studyMove(Run& r,int length,PoolAudit* pool,bool shuffle=true) {
    Path p;
    assert(pilotHint(r,p,length));
    if(!shuffle || !r.shuffle)return p;
    const Forecast initial=r.preview(p);
    const bool steer=r.linkRules() && r.has(Helmsman);
    const bool compare=r.linkRules() && r.has(Compass);
    // The colour is fixed before seeing the new board. Only the compass
    // permits comparing the resulting legal moves.
    if(initial.hurt>=r.hp || ((steer || compare) && initial.foe &&
        (initial.hurt>=8 || (initial.hurt>=4 && initial.hit+initial.counter<8)))) {
        const Run before=r;
        const Path old=p;
        const int target=initial.hurt>=r.hp?Ward:r.responseLength()?r.responsePiece():
                         r.hp*2<r.maxhp?Fix:Shot;
        assert(r.mix(steer?target:-1) && pilotHint(r,p,length));
        if(pool)++pool->mixes;
        if(compare && moveQuality(before,initial)>=moveQuality(r,r.preview(p))) {
            for(int i=0;i<Cells;++i)r.board[i]=before.board[i];
            p=old;
            if(pool)++pool->keeps;
        }
    }
    return p;
}
#ifdef MH_SEARCH_STUDY
// Fork a single encounter after the real opening board has been generated.
// Only the primary voyage proceeds, so a gate adjustment cannot select the
// population at the following gate or change subsequent combat RNG.
const bool gateReplay=std::getenv("MH_GATE_REPLAY")!=nullptr;
struct GateOutcome {
    int hp=0,life=0,mana=0,gold=0,turns=0,stage=0;
    void record(const Run& r) {hp=r.hp;life=r.life;mana=r.mana;gold=r.gold;turns=r.turns;stage=r.stage;}
    bool agrees(const Run& r) const {
        return r.hp==hp && r.life==life && r.mana==mana && r.gold==gold && r.turns==turns && r.stage==stage;
    }
    void replay(const Game& game,int seed,int branch,int length) {
        const auto& live=game.run;
        assert(live.stage==Fight && live.atGate() && !live.round && length==14 &&
               live.heirloomRules() && !allPolicies && !traceStations && !traceFights);
        const int entry=live.hp,limit=live.maxhp;
        std::fprintf(stderr,"%d,%d,%d,%d,%d,%d,%d,%d,%d",seed,live.captain,branch,live.day+1,
                     entry,limit,live.mana,live.elitesCleared(),live.count());
        for(int i=0;i<8;++i) {
            auto copy=game;
            auto& r=copy.run;
            if(i==1)r.hp=lo(limit,entry+5);
            if(i==2 || i==4)r.hp=limit;
            if(i==3 || i==4)r.mana=lo(ManaCap,r.mana+3);
            // Keep the local log consistent. No data is persisted.
            r.bosses.hull[r.sector()]=uint8_t(r.hp);
            const int cap=i==6?10:i==7?20:length;
            int steps=0;
            while(r.stage==Fight) {
                auto stroke=studyMove(r,cap,nullptr,i!=5);
                Forecast f;
                assert(++steps<200 && r.resolve(stroke,copy.meta,f));
            }
            if(!i)record(r);
            if((i==1 || i==2) && entry==limit)assert(agrees(r));
            std::fprintf(stderr,",%d,%d",r.hp,r.turns-live.turns);
        }
        std::fputc('\n',stderr);
    }
};
#endif

// Opt-in comparison. The normal shop and wave baselines always take the
// free payout. With --contracts compare against one specific preference.
struct ContractStats {int preference=0, eligible=0, available=0, crew=0, relic=0, fees=0;};
void play(StatsAtSea (&log)[Sectors],int seed,int who,int level,int difficulty,int policy,int length,
          ContractStats* contracts=nullptr,ResponseAudit* audit=nullptr,BranchTrial* trial=nullptr,PoolAudit* pool=nullptr,Career* career=nullptr) {
    Game single;
    auto& g=career?career->game:single;
    auto& m=g.meta;
    auto& r=g.run;
    std::mt19937 random(seed*317u);
    int supply=0;
    unsigned orders=0;
    if(career) {
        supply=career->pack;
        orders=career->orders;
        const int item=packRelic(supply);
        if(item>=0) {
            assert(pool && trial && branchOf(item)==trial->target());
            pool->seen[item]=true;
            ++pool->sightings;
        }
    } else {
        if(!std::getenv("MH_START_FRESH")){m.voyages=m.wins=1;m.light=300;}
        else assert(difficulty==Calm && !m.voyages && !m.light && !m.wins);
        if(difficulty==BlackTide)m.flags=1<<(3+who);
        if(const char* v=std::getenv("MH_PORT_LEVEL")){level=std::atoi(v);assert(unsigned(level)<=2);}
        for(int i=0;i<Buildings;++i)for(int j=0;j<level;++j)assert(m.buy(i));
        supply=level?1+seed%(level+1):0;
        if(const char* v=std::getenv("MH_SUPPLY")) {
            supply=std::atoi(v);
            assert(!supply || (level && supply>0 && supply<=level+1));
        }
        if(const char* v=std::getenv("MH_COURSE")) {
            int slot=std::atoi(v);
            if(slot==-1)slot=1+seed/3%3;
            assert(unsigned(slot)<=Courses && !preNav);
            if(slot) {
                const int id=classId(who,slot-1);
                m.marks[id]=syllabus[id].marks;
                m.light+=syllabus[id].fee;
                assert(m.study(id));
            }
        }
        if(const char* v=std::getenv("MH_TRIALS")) {
            orders=std::atoi(v);
            assert(!(orders&~TrialMask) && !preTrials);
        }
        if(const char* v=std::getenv("MH_REFITS")) {
            const unsigned plans=std::atoi(v);
            assert(!(plans&~TrialMask) && !preTrials);
            for(int i=0;i<TrialCount;++i)if(plans&trialBit(i)) {
                m.flags|=1;
                m.seals[i]=1;
                m.light+=RefitPrice;
                assert(m.refit(i));
            }
        }
        if(const char* v=std::getenv("MH_HEIRLOOM")) {
            const int id=std::atoi(v);
            assert(pool && trial && !preHeirlooms && relicBit(id) &&
                   (id-CommonCount)/PerCaptain==who && branchOf(id)==trial->target());
            m.relicWins[0]=m.relicWins[1]=relicBit(id);
            m.light+=BindPrice;
            assert(m.bindRelic(id));
            supply=relicPack(id);
            pool->seen[id]=true;
            ++pool->sightings;
        }
    }
    const unsigned rules=previous?unsigned(ManaRules):preNav?ManaRules|LinkRules:
        preTrials?NavProfile:preAnchor?TrialProfile:preHeirlooms?AnchorProfile:preTasks?HeirloomProfile:preConvoy?TaskProfile:preArts?ConvoyProfile:CurrentRules;
    if(taskRoute) {
        assert(!preTasks && !career && m.beacon && std::strlen(taskRoute)==Sectors);
        for(int i=0;i<Sectors;++i)assert(taskRoute[i]>='0' && taskRoute[i]<='6');
        m.light+=BannerPrice*Sectors;
        m.honors=HarborHonors;
    }
    if(const char* slot=std::getenv("MH_ACTIVE_FORM")) {
        assert(!preArts && !career && slot[0]>='0' && slot[0]<='2' && !slot[1]);
        if(*slot!='0') {
            m.light+=ArtPrice;
            assert(m.train(who,*slot-'0'));
        }
    }
    r.begin(10663u*seed,who,m,difficulty,supply,rules,orders);
    assert(r.form==(preArts?0:m.forms[who]));
    const int decisions=policy==Equipped?studyDecisions:policy>Equipped?AllDecisions:0;
    int guard=0,start=0,gross=0,low=0;
    int linksTotal=0,anchors=0,secured=0,swells=0,stops=0,raids=0,repelled=0;
    Forecast lastAction{};
#ifdef MH_SEARCH_STUDY
    GateOutcome gate;
#endif
    StationTrace station;
    Report details;
    while(r.stage!=End && ++guard<500) {
        if(pool)pool->observe(r);
        auto& h=log[r.sector()];
        if(r.stage==Chart) {
            if(traceStations)station.write(seed,who,trial->mode,policy,r);
            if(r.day%Leg==0) {
                ++h.reached;
                if(career)career->commission();
                if(taskRoute) {
                    const int code=taskRoute[r.sector()]-'0';
                    const auto chart=r.rng;
                    if(code)assert(r.enlist(m,1+(code-1)%3,code>3));
                    assert(r.rng==chart && check(g));
                }
            }
            if(tracePack && r.day==Leg) {
                // One snapshot before sea two. Both groups have cleared the
                // first port. Later survivor selection is much stronger.
                std::fprintf(stderr,"%d,%d,%d,%d,%d,%d,%d",seed,who,trial->mode,policy,
                    r.hp,r.gold,r.upgrades[Shot]);
                for(int i=0;i<ItemCount;++i)std::fprintf(stderr,",%d",int(r.has(i)));
                std::fputc('\n',stderr);
            }
            auto lane=choice(r,random()%r.lanes(),policy);
            if(pool && policy>=AllElites && r.route[r.day][lane]==Elite) {
                ++pool->elites;
                pool->eliteEntry+=r.hp;
                if(r.sector()==2) {
                    const int ordinal=r.elitesCleared();
                    assert(ordinal>=0 && ordinal<5);
                    pool->finalElites[ordinal]=r.lineup[r.day][lane];
                }
            }
            r.enter(lane);
            if(traceStations)station.begin(r);
#ifdef MH_SEARCH_STUDY
            if(gateReplay && r.stage==Fight && r.atGate()) {
                assert(trial && pool && policy==Equipped);
                gate.replay(g,seed,trial->mode,length);
            }
            // Reproduce the previous High Tide using the actual compatibility
            // path. Layout depends on the foe and crab tier, not starting HP.
            if(r.stage==Fight && r.risingTide() && std::getenv("MH_HIGH_050")) {
                r.triggers&=~HighRules;
                r.life=r.maxLife=r.encounterLife(lane);
            }else if(r.stage==Fight && r.risingTide() && r.sector()==2 && r.node()==Elite &&
                     std::getenv("MH_HIGH_051")) {
                // Only entry HP changed in 0.5.2. Recreate 0.5.1 on the
                // same board without changing a player's saved battle.
                constexpr int prior[]={0,28,52,62,80};
                const auto cleared=r.elitesCleared();
                assert(cleared>=0 && cleared<5);
                r.maxLife+=prior[cleared]-r.reinforcement().life;
                r.life=r.maxLife;
            }
#endif
#ifdef MH_TRIAL_STARTS
            if(trial && pool && policy>=Equipped)capturePractice(g,seed,trial->mode);
#endif
            if(r.stage==Fight){start=r.hp;gross=low=0;if(pool){pool->battle();pool->openings+=r.mana>0;pool->starts+=r.flask()>0;}}
            if(r.atGate()) {
                ++h.alive;h.gear+=r.count();h.money+=r.gold;
            }
        }else if(r.stage==Fight) {
            Path p=studyMove(r,length,pool);
            Forecast f;
            const int beforeMove=r.hp;
            if(r.preview(p).instant) {
                assert(r.resolve(p,g.meta,f,traceStations?&details:nullptr) && f.instant);
                if(traceStations)station.hit(beforeMove,r,f,details,p.len,m);
                if(pool)pool->record(f,p.len);
                h.encounters[r.enemy].healed+=f.heal;
                continue;
            }
            if(audit)audit->inspect(r,p,length);
            bool atGate=r.atGate();
            const bool elite=pool && r.node()==Elite;
            auto& b=h.encounters[r.enemy];
            if(!r.round) {++b.battles;b.entry+=start;b.gear+=r.count();}
            const auto move=r.action();
            const int life=r.life,crabs=r.crabs();
            const int stop=r.day+1,node=r.node(),rank=r.upgrades[Shot];
            const bool charge=r.charging(),theft=r.enemy==2 && move==Plunder;
            bool special=charge || theft || r.diveBonus() || r.responseLength() || r.pryShell() || (move==Bulwark && r.enemy==3) || move==Pincer || move==InkClaw || move==FogVolley;
            ++h.turns;
            const int purse=r.gold;
            const bool wave=r.flood(),anchor=r.anchorBonus(),ambush=r.raid();
            const int available=r.mana,required=r.raidNeed(),fee=r.raidCost(),relief=r.delayedShield();
            if(pool && wave)++pool->flood;
            assert(r.resolve(p,g.meta,f,traceStations?&details:nullptr));
            if(traceStations)station.hit(beforeMove,r,f,details,p.len,m);
            if(logAudit && r.anchorRules()) {
                linksTotal+=p.len;
                if(anchor && life>f.hit) {
                    ++anchors;
                    secured+=f.kinds[Ward]>=4 || f.kinds[Fix]>=3;
                }
                if(wave && life>f.hit) {
                    ++swells;
                    stops+=f.kinds[Coin]>=3 || f.cost;
                }
                if(ambush && life>f.hit) {
                    ++raids;
                    const bool enough=available+f.charge+f.refund-f.cost>=required;
                    assert(enough==bool(f.raidCut) && f.raidCost==(enough?fee:0));
                    repelled+=enough;
                }
                lastAction=f;
            }
            if(measureMana) {
                assert(r.manaRules() && f.gain==f.recovered && f.coins<=purse+f.recovered);
                assert(r.mana>=0 && r.mana<=ManaCap && (r.stage==Fight || !r.mana));
                assert(f.extra<=ExtraCap && (!p.cast || f.cost));
                assert(check(g));
            }
            if(pool)pool->record(f,p.len);
            if(pool && measureArt)pool->recordArt(r,f,available,required,relief);
            if(elite) {
                ++pool->eliteTurns;
                pool->eliteWounds+=f.hurt;
                pool->clean+=!gross && !f.hurt && r.stage!=Fight;
                pool->eliteLost+=!r.hp;
            }
            ++b.turns;b.wounds+=f.hurt>0;b.damage+=f.hurt;
            b.strikes+=f.incoming>0;
            b.healed+=f.heal;b.rescued+=f.insured>0 || f.rescued;
            b.visible+=special;
            if(special && f.hit>=life)++b.finish;
            else if(special) b.countered+=f.deflected || f.rageBroken || f.unload || f.parried
                || (charge && f.longChain) || (theft && !f.hurt) || f.recovered
                || (move==Siphon && !f.hurt) || ((move==Pincer || move==InkClaw) && crabs && f.kills==crabs);
            gross+=f.hurt;low|=f.hull<=8;
            if(r.stage!=Fight) {
#ifdef MH_SEARCH_STUDY
                if(gateReplay && atGate)assert(gate.agrees(r));
                // Whole-route pilot. Keep the per-encounter trace separate
                // from the regular one-row-per-voyage output on stdout.
                if(elite && policy==Equipped && pool->elites>10 && std::getenv("MH_ELITE_TRACE"))
                    std::fprintf(stderr,"%d,%d,%d,%d,%d,%d,%d,%d\n",seed,pool->elites-10,
                        r.enemy,start,r.hp,gross,low,r.round);
#endif
                if(traceFights)std::fprintf(stderr,"%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n",
                    seed,who,trial->mode,policy,stop,node,r.enemy,start,r.hp,gross,low,r.round,rank,r.maxhp,
                    r.count(),r.maxLife,r.gold);
                b.danger+=low;b.lost+=r.hp==0;b.perfect+=gross==0;
                b.quick+=r.round==1 && r.hp>0;b.netLoss+=hi(0,start-r.hp);
            }
            h.wounds+=f.hurt>0;h.damage+=f.hurt;
            h.free+=!f.incoming;
            h.kills+=!f.foe;
            h.threats+=f.hull<=8;
            if(r.hp && !r.life && atGate)++h.cleared;
        }else if(r.stage==Prize) {
            int n=stock(r);
            if(!r.day || r.node()!=Escort) {
                ++h.offers;
                if(n==0)++h.fixed;
                if(n<3)++h.shortList;
            }
            if(contracts && !n && r.node()!=Escort && r.sector()==2) {
                auto& c=*contracts;
                ++c.eligible;
                c.available+=r.contracts();
                int slot=c.preference-1;
                if(slot>=0 && r.hp>10 && r.gold>=Run::contractFee(slot)+10 && r.acceptContract(slot,m)) {
                    if(slot)++c.relic;else ++c.crew;
                    c.fees+=Run::contractFee(slot);
                    continue;
                }
            }
            const int stop=r.day+1;
            if(trial){trial->seek(r,m);n=stock(r);}
            if((decisions&RefreshPrize) && n && trial->preferred(r,0)<0) {
                int best=ratedSlot(r,*trial);
                if(best>=0 && weight(r.offers[best])<7) {
                    const int fee=r.draftFee();
                    if(r.gold>=fee+7 && r.reroll()) {
                        ++pool->rerolls;pool->fees+=fee;pool->observe(r);
                    }
                    best=ratedSlot(r,*trial);
                    if(best>=0 && weight(r.offers[best])<7 && trial->preferred(r,0)<0 && r.useLight(m)) {
                        ++pool->lanterns;pool->observe(r);
                    }
                    n=stock(r);
                }
            }
            const unsigned draw=n?random():0;
            int card=n?int(draw%unsigned(n)):r.hp+4<=r.maxhp?1:0;
            if(trial) {
                const int match=(decisions&RankPrize)?ratedSlot(r,*trial):trial->preferred(r,draw);
                if(pool && n) {
                    pool->ranked+=match>=0 && match!=card && trial->preferred(r,0)<0;
                    pool->targets+=trial->preferred(r,0)>=0;
                }
                if(match>=0 && match!=card){card=match;++trial->changed;}
                if(r.claimedFirst()) {
                    assert(!n);
                    trial->first=r.heirloom();
                    card=claimChoice;
                }else if(!r.day) {
                    trial->first=r.offers[card];
                    assert(trial->mode<0 || match>=0);
                }
            }
            const int hp=r.hp,cap=r.maxhp;
            const bool first=r.claimedFirst() && r.taskRules();
            assert(r.pick(card,g.meta));
            if(first)assert(r.tasks.firstPrize()==card+1);
            if(traceStations)station.planks+=r.hp-hp-(r.maxhp-cap);
            if(trial)trial->record(r,stop);
        }else if(r.stage==Trade) {
            ++h.markets;
            for(int i=0;i<3;++i) {
                assert(r.offers[i]>=0 || r.service(i));
                if(r.imported(r.offers[i]))assert(r.sector()==2);
            }
            h.empty+=stock(r)==0;
            h.shortShop+=stock(r)<3;
            if(r.day%Leg==7){++h.late;h.lateShop+=!stock(r);}
            const int boughtBefore=h.bought;
            const int hp=r.hp;
            if(r.hp+r.repairAmount()<=r.maxhp)h.repairs+=r.purchase(3);
            if(traceStations)station.repaired+=r.hp-hp;
            if(const int slot=seekSlot(r);slot>=0){
                assert(r.seek(slot));
                if(pool){++pool->seeks;pool->observe(r);}
            }
            if(decisions&RankTrade) {
                const int best=ratedSlot(r,*trial);
                if(best>=0)h.bought+=r.purchase(best);
            }else for(int i:{1,0,2})if(!keepInsurance(r,i))h.bought+=r.purchase(i);
            if(pool)pool->markets+=h.bought-boughtBefore;
            assert(r.pick(0,g.meta));
        }else if(r.stage==Camp) {
            ++h.ports;
            if(trial)trial->seek(r,m);
            if(const int slot=seekSlot(r);slot>=0){
                assert(r.seek(slot));
                if(pool){++pool->seeks;pool->observe(r);}
            }
            h.missing+=stock(r)<3;
            // The one personal slot always has purchase priority in the control too.
            int purchases=0;
            if(decisions&RankPort) {
                for(int i=0;i<3;++i) {
                    const int best=ratedSlot(r,*trial);
                    if(best<0)break;
                    purchases+=r.purchase(best);
                }
            }else for(int i:{2,1,0})
                if(!keepInsurance(r,i) && (!pool || purchases<pool->portLimit()))purchases+=r.purchase(i);
            if(pool)pool->bought+=purchases;
            if(trial)trial->record(r,r.day+1);
            const bool repair=(decisions&PreferCannon)?r.hp<=9:r.hp+11<=r.maxhp;
            if(pool)pool->improved+=!repair;
            const int hp=r.hp;
            assert(r.relax(repair?Repairs:Improve,upgrade[r.sector()]) && r.sail(g.meta));
            if(traceStations){station.rest=repair?Repairs:Improve;station.rested+=r.hp-hp;}
        }else{
            int option=random()%3;
            if(policy!=Wander) {
                if(r.stage==Dock)option=r.hp+9<=r.maxhp?0:1;
                if(r.stage==Storm) {
                    option=stormChoice;
                    if(lootLife && r.hp>=lootLife && r.offers[0]>=0 && weight(r.offers[0])>=lootScore)
                        option=0;
                }
                if(r.stage==Salvage)option=r.hp+7<=r.maxhp?2:r.hp>8 && policy==Stock?0:1;
                if(r.stage==SignalTower)option=1;
                if((decisions&RescueCrew) && r.stage==Salvage && r.hp>12 && weight(r.offers[0])>=8) {
                    option=0;
                    ++pool->rescues;
                }
            }
#ifdef MH_SEARCH_STUDY
            const bool isolate=r.stage==Storm && stormAdjust;
#endif
            const int hp=r.hp,cap=r.maxhp;
            if(!r.pick(option,m)) {
                option=1;
                if(!r.pick(option,m)) {option=2;assert(r.pick(option,m));}
            }
            if(traceStations)station.event(option,hp,cap,r);
#ifdef MH_SEARCH_STUDY
            if(isolate) {
                r.gold+=stormAdjust;
                assert(r.gold>=0 && check(g));
            }
#endif
        }
    }
    if(traceStations)station.write(seed,who,trial->mode,policy,r);
    assert(r.stage==End && check(g));
    assert(!audit || !audit->follow);
    if(career)return;
    if(logAudit && pool){
        assert(r.trialRules() && !g.recording() && g.entries()==1);
        const auto row=g.entry(0);
        assert(row.seed==10663u*seed && row.captain==who && row.tide==difficulty);
        assert(row.turns==r.turns && row.stop==r.day+1 && row.hull==r.hp && row.gold==r.gold);
        assert(row.outcome==(r.win?Cleared:Sunk) && row.wins+!r.win==pool->battles);
        assert(!std::memcmp(&row.tasks,&r.tasks,sizeof(TaskLog)));
        assert(row.form==unsigned(r.form));
        assert(row.pack==supply+3*r.refit && row.orders==orders && row.port==level*Buildings);
        assert(row.totals.lessons==pool->practiced);
        if(!preAnchor) {
            const auto& d=row.detail;
            assert(d.edition==(preHeirlooms?AnchorEdition:preTasks?RouteEdition:preConvoy?TaskEdition:preArts?ConvoyEdition:ArtEdition) && d.cells==linksTotal && d.crabs==r.slain);
            assert(d.incoming==lastAction.incoming && d.blocked==lastAction.blocked && d.buoy==lastAction.buoy);
            assert(d.anchors==anchors && d.secured==secured && d.surges==swells && d.calmed==stops);
            assert(row.bosses.volleys==raids && row.bosses.repelled==repelled);
            if(!preHeirlooms)for(int i=0;i<Sectors;++i) {
                assert(bool(row.bosses.limit[i])==(row.stop>=(i+1)*Leg));
                assert(row.bosses.limit[i]<=row.capacity);
            }
        } else assert(!row.detail.edition);
        for(int i=0;i<3;++i)assert(row.totals.casts[i]==pool->spells[i+1]);
        assert(row.totals.perfect<=row.wins);
        if(pool->variant>=5)assert(row.victories()==pool->elites-int(pool->eliteLost>0));
    }
    if(pool)pool->report(r,*trial,policy,seed);
    else if(trial)trial->report(r,length,policy,seed);
    if(contracts) {
        const auto& c=*contracts;
        std::printf("%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n",length,policy,who,seed,
            c.preference,c.eligible,c.available,c.crew,c.relic,c.fees,r.win,r.gold,r.payout,r.hp,r.count());
    }
}
}

int main(int argc,char** argv) {
    int count=argc>1?std::atoi(argv[1]):100, length=argc>2?std::atoi(argv[2]):10;
    if(argc==2 && std::string(argv[1])=="--weights") {
        std::puts("id,name,weight,branch");
        for(int i=0;i<ItemCount;++i)std::printf("%d,%s,%d,%d\n",i,perks[i].name,weight(i),branchOf(i));
        return 0;
    }
#ifdef MH_SEARCH_STUDY
    // --career FIRST VOYAGES fresh|veteran calm|climb|tour ELITES
    if(argc>=4 && std::string(argv[3])=="--career") {
        if(argc!=9 || count<1 || count>256 || length<3 || length>PoolMax || preAnchor)return 1;
        const int first=std::atoi(argv[4]),steps=std::atoi(argv[5]);
        const std::string profile=argv[6],path=argv[7],quota=argv[8];
        if(first<0 || first+count>1000 || steps<1 || steps>60 || quota.size()!=Sectors ||
           (profile!="fresh" && profile!="veteran") || (path!="calm" && path!="climb" && path!="tour"))return 1;
        for(int i=0;i<Sectors;++i) {
            if(quota[i]<'1' || quota[i]>'5')return 1;
            itinerary[i]=quota[i]-'0';
        }
        const auto course=path=="calm"?Career::CalmOnly:path=="climb"?Career::Climb:Career::Tour;
        lootLife=16;lootScore=0;claimChoice=2;
        int jobPolicy=Career::Skip;
        if(const char* policy=std::getenv("MH_CAREER_TASKS")) {
            if(preTasks || std::strlen(policy)!=1 || policy[0]<'0' || policy[0]>'3')return 1;
            jobPolicy=policy[0]-'0';
        }
        if(const char* aim=std::getenv("MH_CAREER_AIM")){
            if(preTasks || jobPolicy==Career::Skip || std::strcmp(aim,"1"))return 1;
            studyCommission=true;
        }
        Career::header(!preTasks);
        for(int id=first;id<first+count;++id) {
            Career ledger;ledger.policy=jobPolicy;
            if(profile=="veteran")ledger.veteran();
            for(int j=0;j<steps;++j) {
                const int seed=3101+70*id+j;
                const int captain=(id+j)%3,branch=(id+j)%2;
                const int tide=ledger.prepare(id,j,course,captain,branch,preHeirlooms);
                upgrade[0]=upgrade[1]=captain==Gunner?Shot:Ward;
                stormChoice=captain==Gunner?1:2;
                StatsAtSea log[Sectors]{};
                BranchTrial trial{branch};
                PoolAudit pool{6};
                play(log,seed,captain,0,tide,Equipped,length,nullptr,nullptr,&trial,&pool,&ledger);
                ledger.settle(id,j,seed,branch,preHeirlooms);
            }
        }
        return 0;
    }
#endif
    if(argc>=4 && std::string(argv[3])=="--pool") {
#ifdef MH_SEARCH_STUDY
        if(argc!=10 && argc!=12)return 1;
        if(argc==12 && std::string(argv[10])=="--storm-control") {
            if(std::atoi(argv[8])!=6 || preAnchor || !preHeirlooms)return 1;
            const std::string variant=argv[11];
            if(variant=="ward-only"){stormChoice=2;stormAdjust=-3;}
            else if(variant=="cannon-with-coins"){stormChoice=1;stormAdjust=3;}
            else return 1;
        }else if(argc==12 && std::string(argv[10])=="--tuning") {
            // Each character fixes a visible choice, independently of
            // subsequent loot. Port one, port two, then weather events.
            const std::string plan=argv[11];
            if(plan.size()!=3 || std::atoi(argv[8])!=6)return 1;
            for(int i=0;i<3;++i) {
                if(plan[i]!='C' && plan[i]!='W')return 1;
                if(i==2)stormChoice=plan[i]=='W'?2:1;
                else upgrade[i]=plan[i]=='W'?Ward:Shot;
            }
        }else if(argc==12) {
            if(std::string(argv[10])!="--itinerary" || std::atoi(argv[8])!=6)return 1;
            const std::string quotas=argv[11];
            if(quotas.size()!=Sectors)return 1;
            for(int i=0;i<Sectors;++i) {
                if(quotas[i]<'1' || quotas[i]>'5')return 1;
                itinerary[i]=quotas[i]-'0';
            }
        }
        studyVisits=std::atoi(argv[9]);
        if(studyVisits<1 || studyVisits>1200)return 1;
#else
        if(argc!=9)return 1;
#endif
        const int tide=std::atoi(argv[4]),who=std::atoi(argv[5]),first=std::atoi(argv[6]);
        const int mode=std::atoi(argv[7]),variant=std::atoi(argv[8]);
        if(count<1 || count>5000 || length<3 || length>PoolMax || unsigned(tide)>=TideCount ||
           unsigned(who)>2 || first<1 || first>100000 || unsigned(mode)>1 || unsigned(variant)>9)return 1;
#ifdef MH_SEARCH_STUDY
        if(const char* raw=std::getenv("MH_SEAS")) {
            if(variant!=6 || std::string(raw).size()!=Sectors || argc!=12 || std::string(argv[10])!="--tuning")return 1;
            for(int i=0;i<Sectors;++i) {
                if(raw[i]<'1' || raw[i]>'5')return 1;
                itinerary[i]=raw[i]-'0';
            }
        }
        if(const char* raw=std::getenv("MH_LOOT")) {
            char rest=0;
            if(variant!=6 || stormAdjust || std::sscanf(raw,"%d,%d%c",&lootLife,&lootScore,&rest)!=2 ||
               lootLife<8 || lootLife>47 || lootScore<0 || lootScore>10)return 1;
        }
        if(const char* raw=std::getenv("MH_CLAIM")) {
            if(!std::getenv("MH_HEIRLOOM") || raw[0]<'0' || raw[0]>'2' || raw[1])return 1;
            claimChoice=raw[0]-'0';
        }
        if(const char* raw=std::getenv("MH_SHOP_FLOOR")) {
            if(variant!=6 || who!=Corsair || preHeirlooms || raw[0]<'0' || raw[0]>='0'+SavingsCount || raw[1])return 1;
            savings=raw[0]-'0';
        }
        if(const char* raw=std::getenv("MH_POLICY_MASK")) {
            if(variant!=6)return 1;
            allPolicies=std::string(raw)=="all";
            if(!allPolicies) {
                char* end=nullptr;
                const long mask=std::strtol(raw,&end,10);
                if(!*raw || *end || mask<0 || mask>AllDecisions)return 1;
                studyDecisions=int(mask);
            }
            reportDecisions=true;
        }
        if(const char* raw=std::getenv("MH_INSURANCE_STUDY")) {
            char end=0;
            if(variant!=4 || tide!=High || who!=Corsair ||
               std::sscanf(raw,"%d,%d%c",&reserveGold,&reserveStart,&end)!=2 ||
               !(reserveGold==10 || reserveGold==14) || !(reserveStart==1 || reserveStart==20))return 1;
        }
        traceFights=std::getenv("MH_FIGHT_TRACE")!=nullptr;
        tracePack=std::getenv("MH_PACK_TRACE")!=nullptr;
        traceStations=std::getenv("MH_STATION_TRACE")!=nullptr;
        if(tracePack+traceFights+traceStations>1)return 1;
        if(traceStations){
            if(variant!=6 || preTrials || allPolicies || std::getenv("MH_ELITE_TRACE"))return 1;
            StationTrace::header();
        }
#endif
        std::printf("variant,tide,captain,mode,policy,seed,last,win,gear,crew,common,personal,seenCrew,seenCommon,seenPersonal,seenTotal,seen10,seen20,seen29,owned10,owned20,owned29,lateMenus,lateOld,lateSlots,lateFresh,swapped,bought,third,gold,hp,turns%s%s%s%s%s%s%s%s%s%s%s%s\n",variant>=4?",allowed,shown,got,used":"",variant>=5?",elites,clean,eliteDeath,eliteTurns,eliteWounds,eliteEntry,node,previous":"",variant>=4?",over10,over14,longest,protectedShots,outflanked":"",variant>=5?",third1,third2,third3,third4,third5":"",measureMana?",low,mid,high,battles,castBattles,charge,extra,refund,markets":"",countLinks?",boarded,mates,dives,pearls,ammo,mixes,keeps,seeks,openings":"",navAudit?",supply,course,flasks,floats,absorbed,practiced,surges,broken":"",logAudit?",orders,refit,wonBattles,perfect,benefit,paid,loss1,loss2,loss3,boss1,boss2,boss3,slain":"",logAudit && !preAnchor?(preHeirlooms?",edition,cells,anchors,secured,swells,calmed,lastHit,blocked,buoy":",edition,cells,anchors,secured,swells,calmed,lastHit,blocked,buoy,hull1,limit1,hull2,limit2,hull3,limit3,raids,repelled"):"",taskRoute?",task1,task2,task3,flagsPaid,firstPrize,coverageDrops,fleetDrops":"",reportDecisions?",mask,rerolls,fees,lanterns,improved,rescues,ranked,targets":"",measureArt?",form,procs,artCut,artDamage,artMana,relief,wardUsed,raidSaves":"");
        const int single=variant>=5?AllElites+(variant-5):-1;
        for(int p=single>=0?single:Wander;p<=(single>=0?single:tide==BlackTide?HuntElites:Safe);++p)
        for(int seed=first;seed<first+count;++seed) {
#ifdef MH_SEARCH_STUDY
            if(allPolicies)hints.clear();
#endif
            const int from=allPolicies?0:studyDecisions,to=allPolicies?AllDecisions:studyDecisions;
            for(int m=from;m<=to;++m) {
                studyDecisions=m;
                StatsAtSea log[Sectors]{};
                BranchTrial trial{mode};
                PoolAudit pool{variant};
                play(log,seed,who,2,tide,p,length,nullptr,nullptr,&trial,&pool);
            }
        }
        return 0;
    }
    if(argc>=4 && std::string(argv[3])=="--branches") {
        if(argc!=8)return 1;
        const int tide=std::atoi(argv[4]),who=std::atoi(argv[5]);
        const int first=std::atoi(argv[6]),mode=std::atoi(argv[7]);
        if(count<1 || count>5000 || length<3 || length>10 || unsigned(tide)>=TideCount ||
           unsigned(who)>2 || first<1 || first>100000 || mode< -1 || mode>6)return 1;
        std::puts("length,tide,policy,captain,seed,mode,opening,last,win,branch0,branch1,second,third,rolls,fee,lamps,changed,hp,gold,turns,payout,gear");
        for(int p=Wander;p<=(tide==BlackTide?HuntElites:Safe);++p)for(int seed=first;seed<first+count;++seed) {
            StatsAtSea log[Sectors]{};
            BranchTrial trial{mode};
            play(log,seed,who,2,tide,p,length,nullptr,nullptr,&trial);
        }
        return 0;
    }
    if(argc==4 && std::string(argv[3])=="--responses") {
        if(count<1 || count>5000 || length<3 || length>10)return 1;
        std::puts("length,tide,policy,captain,sector,threat,seen,finish,chosen,shown,possible,pending,linked,stopped,counter_only");
        for(int tide=Calm;tide<=BlackTide;++tide)for(int p=Wander;p<=Safe;++p)for(int who=0;who<3;++who) {
            StatsAtSea stats[Sectors]{};
            ResponseAudit audit;
            for(int seed=1;seed<=count;++seed)
                play(stats,seed,who,tide==Calm?0:2,tide,p,length,nullptr,&audit);
            audit.report(length,tide,p,who);
        }
        return 0;
    }
    if(argc==4 && std::string(argv[3])=="--contracts") {
        if(count<1 || count>5000 || length<3 || length>10)return 1;
        std::puts("length,policy,captain,seed,option,eligible,available,crew,relic,paid,won,gold,light,hp,gear");
        for(int p=Wander;p<=Safe;++p)for(int who=0;who<3;++who)
        for(int seed=1;seed<=count;++seed)for(int choice=0;choice<3;++choice) {
            StatsAtSea stats[3]{};
            ContractStats trial;trial.preference=choice;
            play(stats,seed,who,0,0,p,length,&trial);
        }
        return 0;
    }
    int mode=argc>3?std::atoi(argv[3]):-1;
    if(count<1 || count>5000 || length<3 || length>10 || mode< -1 || mode>4)return 1;
    const bool battles=argc>4 && std::atoi(argv[4]);
    if(battles)std::puts("level,hard,length,policy,captain,sector,foe,battles,entry,turns,strikes,wounds,damage,net_loss,healed,rescued,perfect,quick,lost,danger,visible,countered,finish,gear");
    else std::puts("level,hard,length,policy,captain,sector,runs,reached,boss,clear,gear,gold,prizes,none,shortlist,shops,empty,shortshop,bought,repairs,ports,missing,late,late_empty,turns,wounds,free,kills,danger,injury");
    // Keep the original four-profile baselines intact. Mode 4 is a
    // separate opt-in comparison against all four routing policies.
    for(int k=0;k<=(mode==4?4:3);++k)if(mode<0 || k==mode)
    for(int p=Wander;p<=(k==4?HuntElites:Safe);++p)for(int c=0;c<3;++c) {
        const int tide=hi(0,k-2);
        StatsAtSea stats[3]{};
        for(int i=1;i<=count;++i)play(stats,i,c,lo(k,2),tide,p,length);
        for(int j=0;j<3;++j) {
            const auto& h=stats[j];
            if(battles) {
                for(int f=0;f<FoeCount;++f) {
                    const auto& b=h.encounters[f];
                    if(!b.battles)continue;
                    const int values[]={lo(k,2),tide,length,p,c,j+1,f,b.battles,b.entry,b.turns,b.strikes,
                        b.wounds,b.damage,b.netLoss,b.healed,b.rescued,b.perfect,b.quick,b.lost,b.danger,
                        b.visible,b.countered,b.finish,b.gear};
                    constexpr int size=sizeof values/sizeof values[0];
                    for(int i=0;i<size;++i)std::printf("%d%c",values[i],i+1==size?'\n':',');
                }
                continue;
            }
            const int row[]={lo(k,2),tide,length,p,c,j+1,count,h.reached,h.alive,h.cleared,h.gear,h.money,h.offers,
                h.fixed,h.shortList,h.markets,h.empty,h.shortShop,h.bought,h.repairs,h.ports,h.missing,h.late,h.lateShop,
                h.turns,h.wounds,h.free,h.kills,h.threats,h.damage};
            constexpr int columns=sizeof row/sizeof row[0];
            for(int i=0;i<columns;++i)std::printf("%d%c",row[i],i+1==columns?'\n':',');
        }
        std::fflush(stdout);
    }
}
