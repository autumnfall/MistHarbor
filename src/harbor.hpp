#pragma once
#include <stdint.h>
#include <stddef.h>

// Autorun and rendering both use this completely deterministic, allocation-free core.
namespace mh {
constexpr int Sectors=3, Leg=10, Stops=Sectors*Leg, Lanes=3, OldStops=9;
constexpr int N = 6, Cells = N*N, CrewCount = 20, CommonCount=32, PerCaptain=6;
// Original item numbers are also persisted bit positions. Deep sea stock
// occupies the next eight free bits in the second word, after captain gear.
constexpr int DeepStart=CommonCount+PerCaptain*3, ItemCount=DeepStart+8, Buildings=8;
static_assert(ItemCount<=64,"Two item words per inventory");
constexpr int limit(int x,int lo,int hi) { return x<lo ? lo : (x>hi ? hi : x); }
constexpr int lo(int a,int b) { return a<b?a:b; }
constexpr int hi(int a,int b) { return a>b?a:b; }
constexpr int dist(int a,int b) { return a>b?a-b:b-a; }
constexpr bool inBoard(int n) { return unsigned(n)<Cells; }
constexpr bool near(int a,int b) {
    return inBoard(a) && inBoard(b) && a!=b && dist(a/N,b/N)<=1 && dist(a%N,b%N)<=1;
}
enum Piece : int { Shot, Ward, Coin, Fix, Crab, Colors=4 };
enum Captain : int { Gunner, Warden, Corsair };
enum Tide : int { Calm, High, BlackTide, TideCount };
extern const char* const tides[TideCount];
constexpr int EliteTarget=2, EliteRelief=2;
constexpr int ClawLife=12, ClawAttack=2;
constexpr unsigned BadgeMask=(1u<<(TideCount*3))-1;
constexpr int tideBonus(int tide){return tide==BlackTide?12:tide==High?4:0;}
enum Node : int { Hunt, Wreck, Squall, Market, Haven, Elite, Finale, Gate, Escort, Beacon };
constexpr int NodeCount=Beacon+1;
constexpr bool battleNode(int n) {return n==Hunt || n==Escort || n==Elite || n==Gate || n==Finale;}
constexpr bool bossNode(int n) {return n==Gate || n==Finale;}
enum Stage : int { Idle, Chart, Fight, Prize, Trade, Salvage, Storm, Dock, End, Camp, SignalTower };
enum Kit : int { NoKit, PowderKit, ShieldKit };
enum class SupplyCard { Item, Pay, Planks, Draft, Powder, Shields };
enum class RewardKind { Crew, Treasure, Supplies };
enum Supply : int { NoSupply, AdvancePay, FreshDeck, RepairKit };
// The three old supply IDs remain the same for v1-v6 imports. New
// departures replace the two one-off provisions with sea-long effects.
constexpr int FlaskMana=3, FloatCapacity=9, AdvanceGold=5;
constexpr int departureGold(int tier,bool paid){return 4+3*tier+AdvanceGold*paid;}
constexpr int GatePowder=6, GateShield=4;
enum Study : int {
    LongGun, Grapple, DoubleShot, SpikedShield, ShieldRam, Lifeboat, BlackFlag, GoldSail, Feint, Studies
};
constexpr int Courses=3;
constexpr int classId(int who,int slot){return who*Courses+slot;}
struct Subject { const char *title,*task,*effect; int marks,fee; };
extern const Subject syllabus[Studies];
extern const char* const provisions[4];
// Optional voyage trials. Each seal unlocks a blueprint for one provision,
// with a choice between the original item and its refit on future voyages.
enum Trial : unsigned { DoubleCrab=1u, Headwind=2u, Shortage=4u, TrialMask=7u };
constexpr int TrialCount=3, RefitPrice=36, WindHit=6, ExtraClaw=5, Carapace=4, Commission=2, FifthAttack=4;
constexpr int ImprovedFloat=15, ExtraRepairs=4;
struct Challenge { const char *title, *risk, *refit, *effect; };
extern const Challenge challenges[TrialCount];
constexpr unsigned trialBit(int i){return unsigned(i)<TrialCount?1u<<i:0u;}
int bitCount(unsigned mask);
enum Rest : int { NotRested, Repairs, Improve, Provisions };
enum Item : int {
    Powder, Grapnel, Purser, Carpenter, Sailcloth, Chainshot, GunnerMate, Medic,
    Sharpshooter, Boarding, Lucky, Pearl, Tinkerer, Sailmaker, Cook, Helmsman,
    Diver, Firebrand, Cartographer, Harpooner,
    Compass, Keg, Anchor, Figurehead, Sextant, Scarab, Keel, Treasury,
    Bell, Net, Copper, Lamp,
    Fuse, CrabTip, SignalFlag, Burst, Penetrator, Scope,
    Ram, WaveFlag, Echo, Tank, Rivets, IronBridge,
    Gunboat, GoldPlate, Bounty, Invoice, Insurance, Ledger,
    Calibrator, Sentinel, Keeper, Engineer, Helm, Smelter, Hourglass, FoldMap
};
static_assert(Fuse==CommonCount && Calibrator==DeepStart && FoldMap+1==ItemCount,"Check relic indexes");
constexpr bool isDeep(int id){return id>=DeepStart && id<ItemCount;}
constexpr bool isPersonal(int id){return id>=CommonCount && id<DeepStart;}
constexpr bool isCrew(int id){return unsigned(id)<CrewCount || (isDeep(id) && id<Helm);}
constexpr uint32_t deepMask=255u<<(DeepStart-CommonCount);
constexpr int exclusive(int captain,int n=0){return CommonCount+captain*PerCaptain+n;}
// Keep persisted IDs even when two branches interleave in the old catalog.
constexpr int branchOf(int id) {
    return !isPersonal(id)?-1:
        id< Ram?int(id<=SignalFlag):id<Gunboat?int(id==WaveFlag || id==Tank || id==Rivets):int(id>=Invoice);
}
const char* branchName(int id);
int branchItem(int who,int branch,int slot);
int unlockItem(int who,int tier);
// Existing opponent numbers are permanent save data.
enum Rival : int { Puffer=11, Jelly=12, Boxer=13, GhostShip=14, FoeCount=15 };
enum Talent : int { Plunder, Bulwark, Arrival, NoTalent, Charge, Pincer, Fury, Slam, Crash, Pursuit, Bite, InkClaw, Needles, Siphon, FollowUp, FogVolley };
// Bits 0..3 are retired one-use procs from saves through 0.4.5. Bits 7..9 store lastLead().
enum Trigger : int { BoatUsed=16,RivalSkills=32,ReefRules=64,
    ConsecutiveWard=1<<10,ReturnShield=1<<11,Marked=1<<12,
    Reloading=1<<13, ShellStored=1<<14, HelmSpent=1<<15, GlassSpent=1<<16, BlackRules=1<<23,
    TideRules=1<<24, HighRules=1<<25 };
constexpr int RecentShift=17, EarlierShift=20, ColorHistory=(7<<RecentShift)|(7<<EarlierShift);
constexpr int DeepTriggers=Reloading|ShellStored|HelmSpent|GlassSpent|ColorHistory|BlackRules|TideRules|HighRules;
constexpr int NextTurn=ConsecutiveWard|ReturnShield|Marked;
// v6 keeps battle-local charge sources outside the packed rival history.
constexpr int ManaCap=9, ManaStep=3, ExtraCap=2, PortGold=10;
constexpr int InsuranceGold=10, InsuranceWard=4;
enum Magic : unsigned {
    ManaRules=1u, PurserUsed=2u, PearlUsed=4u, DiverUsed=8u, ScarabUsed=16u,
    ChartUsed=32u, WritUsed=64u, TuneUsed=128u, RefundUsed=256u, PrizeShot=512u
};
// 0.5.3 uses spare v6 bits. The voyage opts in once, so an existing
// route, its shop cards and all battles along it keep their old contract.
constexpr unsigned LinkRules=1u<<10, SeekUsed=1u<<11, BoardUsed=1u<<12;
constexpr unsigned NavRules=1u<<19, NavProfile=ManaRules|LinkRules|NavRules;
constexpr unsigned TrialRules=1u<<20, TrialProfile=NavProfile|TrialRules;
constexpr unsigned AnchorRules=1u<<21, AnchorProfile=TrialProfile|AnchorRules;
constexpr unsigned HeirloomRules=1u<<22, HeirloomProfile=AnchorProfile|HeirloomRules;
constexpr unsigned TaskRules=1u<<23, TaskProfile=HeirloomProfile|TaskRules;
constexpr unsigned ConvoyRules=1u<<24, ConvoyProfile=TaskProfile|ConvoyRules;
constexpr unsigned ArtRules=1u<<26, CurrentRules=ConvoyProfile|ArtRules;
constexpr unsigned ReliefShift=27, ReliefMask=3u<<ReliefShift;
constexpr unsigned VoyageFlags=CurrentRules|SeekUsed;
constexpr unsigned PearlShift=13, DiveShift=15, AmmoShift=17;
constexpr unsigned LinkCounters=(3u<<PearlShift)|(3u<<DiveShift)|(3u<<AmmoShift);
// Battle-local only. A boss's first cannon can fire after several turns.
constexpr unsigned FiredOnce=1u<<25;
constexpr unsigned MagicMask=ArtRules|ReliefMask|FiredOnce|(LinkRules-1)|LinkRules|SeekUsed|BoardUsed|LinkCounters|NavRules|TrialRules|AnchorRules|HeirloomRules|TaskRules|ConvoyRules;
constexpr int SeekBonus=3, AmmoDamage=3, AmmoPierce=2;
constexpr int boardingCost(int hp){return hp>6?4:3;}
// The selected slot is local to one captain. A run snapshots it at departure.
constexpr int SpellForms=3, ArtPrice=60, RefluxGold=18;
enum ActiveArt { Broadside, Suppression, ChainFire, Barricade, ShockArmor, Relief, Seize, Crossfire, Reflux };
constexpr ActiveArt artId(int who,int slot){return ActiveArt(who*SpellForms+slot);}
constexpr unsigned artBit(int who,int slot) {
    return unsigned(who)<3 && slot>0 && slot<SpellForms?1u<<(who*(SpellForms-1)+slot-1):0;
}
struct ActiveSpell {
    const char* name;
    const char* focus;
    const char* lines[3];
    // Index zero is a stroke without a cast. Power is damage, shield or steal.
    int power[4], bonus[4], pierce[4];
};
extern const ActiveSpell abilities[3*SpellForms];
inline const ActiveSpell& ability(int who,int slot) {return abilities[artId(who,slot)];}
extern const char* const spellTiers[4];
enum Signal : int { None, NeedThree, Different, TooFar, Occupied, NeedShot, TooTough, AfterCrab, Full, NeedCoins };
struct Bio { const char *name, *trait, *desc, *bridge; };
struct Perk { const char *name,*line1,*line2; Piece color; int tier; };
struct Foe { const char *name; int hull, pattern[3]; Talent skill; };
struct Reinforcement {int level=0,life=0,attack=0,armor=0;};
struct NightRule { int life,attack[3],armor,frenzy,interrupt; };
// Unit values are distinct from bonuses paid once per segment. Never persisted.
constexpr int BoostPerRank=2, Rebound=16;
constexpr int CrashBonus=8, PursuitBonus=10, BracePerTile=3, BraceCap=12, LureReduction=12;
constexpr int BiteBonus=6, ShallowInk=5, InkDamage=7, BraceThreshold=8, BraceCounter=2;
constexpr int NeedleDodge=7, DrainCap=6, FeintBonus=8, ThinFog=4, ClearFog=8, FogArmor=6, ShellBonus=2;
constexpr int ChargeBonus=4, BoltReduction=5, DivePerCoin=2, GullLoot=3;
constexpr int LeadShift=7, LeadMask=7<<LeadShift;
struct Stats {
    int shot=2,ward=2,fix=2,coin=1,hull=32;
    int perTile(int kind) const {
        return kind==Shot?shot:kind==Ward?ward:kind==Fix?fix:kind==Coin?coin:0;
    }
};
extern const char* const names[5];
extern const char* const locations[NodeCount];
extern const char* const waters[Stops];
extern const char* const oldWaters[OldStops];
extern const char* const regions[3];
extern const char* const ports[2];
extern const char* const tactics[FoeCount];
extern const Bio captains[3];
extern const Perk perks[ItemCount];
Perk currentPerk(int id);
extern const Foe foes[FoeCount];

struct Tile { Piece type; int hp; };
struct Path {
    int len=0, cell[Cells]={};
    bool cast=false; // A request on this stroke, never persisted.
    int last() const { return len ? cell[len-1] : -1; }
    bool has(int n) const { for(int i=0;i<len;++i) if(cell[i]==n) return true; return false; }
    void clear() { len=0;cast=false; }
};
// Shared by the refill and its animation. Negative origins occupy the
// corresponding column in virtual rows above the board. Slot 0 means kept.
struct Collapse {
    int from[Cells], order[Cells]={};
    explicit Collapse(const Path& p);
};
// Candidate neighbours for a short, completable segment or a lethal crab hit.
// Kept outside Game so that hovering cannot change a checkpoint.
struct Links {
    bool lit[Cells]={};
    int count=0;
    bool hasJump(int from) const {
        for(int i=0;i<Cells;++i)if(lit[i] && !near(from,i))return true;
        return false;
    }
};
// The ordinary hint stays first. When asked, the comparison can also
// offer a qualifying commission stroke. All numbers are pre-reward.
struct Plans {
    enum Style { Balanced, Reply, Guard, Attack, Collect, Styles };
    static constexpr int Max=4;
    struct Move {
        Path path{};
        Style style=Balanced;
        int damage=0, hull=0, coins=0, reply=0, mana=-1;
        bool rescue=false, commission=false;
        const char* name() const;
    };
    Move move[Max]{};
    int count=0;
    bool hasCommission() const {return count>1 && move[1].commission;}
};
// An uncommitted example, computed only when input changes. A target with
// an empty route means no short approach from here, not a free action.
struct CrabRoute {
    Path path{};
    int crab=-1, volley=0, pierced=0;
    bool continuation=false;
    // Only populated by an explicit crab inspection. The ordinary hint
    // while dragging keeps showing the shortest approach to the shell.
    Path example{};
    const Path& display() const {return example.len?example:path;}
};
// Optional per-turn account. Only the confirmed move needs this information.
// It is never included in a checkpoint or a hint search.
struct Report {
    enum Metric { Hit, Counter, Shield, Wound, Heal, Income, Mana, Metrics };
    enum Source {
        Shells=ItemCount, Boards, Tools, Coins, Passive, Link, Tune, Tower, CrabCost, Armor,
        SeaAttack, Claws, Unload, Disrupt, Parry, Blocked, Overflow, OldShield,
        Stolen, Retrieved, FullPurse, Braced, Lured, RepelBite, StrongBlock, Slip, Feint, ClearMist, ThinMist, Breach, Discharge, Intercept, Reinforced, Spell, Pierce, FollowShot, ChargeCap, Spill, Float, Skill, Flood, Wind, Refit, ShellArmor, BraceAnchor, RepelRaid, Banner, Cargo, Reinforcements, ArtRefund, Sources
    };
    static constexpr int PerPage=6;
    int16_t amount[Metrics][Sources]={};
    int entries() const {
        int n=0;
        for(const auto& row:amount)for(int v:row)n+=v!=0;
        return n;
    }
    const char* label(int source,int captain,int form=0) const;
};
struct Forecast {
    Signal error=None;
    int missing=0, last=0, segment=0, volley=0;
    int hit=0, shield=0, gain=0, heal=0, kills=0, used=0, combo=0;
    int raw=0, incoming=0, blocked=0, counter=0, hurt=0, stolen=0, plating=0, spawn=0;
    int absorbed=0, bypassed=0;
    int hull=0, foe=0, coins=0, kinds[4]={};
    int overflow=0, convertedShield=0, newShield=0, coinDelta=0;
    int parried=0, deflected=0, triggers=0, reserve=0, recovered=0, insured=0, rescued=0, pierced=0;
    int suppressed=0, nextShot=0, salvoCut=0, relief=0, artRefund=0, pincer=0;
    int lead=-1, drained=0;
    unsigned magic=0;
    int charge=0, extra=0, cost=0, refund=0, nextMana=0, stolenAttack=0, piercedArmor=0;
    int boarded=0, pearl=0, ammo=0, salvo=0;
    int buoy=0, surgeCut=0, raidCut=0, raidCost=0, gunShield=0;
    unsigned practiced=0;
    bool skill=false, changedLead=false;
    int spares=0;
    bool dived=false, mate=false;
    int spellTier() const {return cost/ManaStep;}
    int converted=-1, melted=0, precision=0;
    bool folded=false, steered=false, shell=false, cycled=false, instant=false, precise=false;
    bool longChain=false, fullBlock=false, unload=false, rageBroken=false;
    bool valid() const { return error==None; }
};
struct Intent {
    int attack=0, claws=0, plating=0;
    Talent action=NoTalent;
    bool second=false;
    int total() const {return attack+claws;}
};
// A short on-device log follows the player in exported checkpoints. All
// fields have explicit widths and are independent of the random stream.
constexpr int OldLogLimit=8, LogLimit=16, CsvCapacity=24576;
enum Outcome : int { InProgress, Cleared, Sunk, Retreated };
struct BattleTotals {
    uint16_t loss[Sectors]={}, boss[Sectors]={}, paid=0;
    uint8_t casts[3]={}, lessons=0, benefit=0, perfect=0;
    int wounds() const {return loss[0]+loss[1]+loss[2];}
    void pay(int amount){paid=uint16_t(lo(65535,paid+amount));}
    void provision(int amount){benefit=uint8_t(lo(255,benefit+amount));}
};
// Extended v9 records. A zero tag means this voyage never collected
// these counters. Keep a zero distinct from a measured zero in exports.
constexpr uint8_t AnchorEdition=56, RouteEdition=57, TaskEdition=58, ConvoyEdition=59, ArtEdition=60;
constexpr int RelicCount=PerCaptain*3, FirstHeirloom=7, BindPrice=30, SetReward=6;
constexpr unsigned RelicMask=(1u<<RelicCount)-1, CaptainMask=(1u<<PerCaptain)-1;
constexpr unsigned relicBit(int id){return isPersonal(id)?1u<<(id-CommonCount):0u;}
constexpr int relicPack(int id){return isPersonal(id)?FirstHeirloom+id-CommonCount:NoSupply;}
constexpr int packRelic(int pack) {
    return pack>=FirstHeirloom && pack<FirstHeirloom+RelicCount?CommonCount+pack-FirstHeirloom:-1;
}
constexpr const char* editionName(int edition){return edition==ArtEdition?"0.6.0":edition==ConvoyEdition?"0.5.9":edition==TaskEdition?"0.5.8":edition==RouteEdition?"0.5.7":edition==AnchorEdition?"0.5.6":"0.5.5";}
struct VoyageDetails {
    uint16_t cells=0,crabs=0;
    uint8_t edition=0,anchors=0,secured=0,surges=0,calmed=0;
    uint8_t incoming=0,blocked=0,buoy=0;
    bool valid(int turns,int longest) const;
};
// A zero capacity is an unobserved gate, including any older ruleset.
// The hull and capacity are frozen before the first gesture of the fight.
struct BossLog {
    uint8_t hull[Sectors]={},limit[Sectors]={};
    uint8_t volleys=0,repelled=0;
    bool valid(int edition,int tide,int stop,int turns,int otherAttacks) const;
};
// Each sea has one optional lighthouse assignment. Its progress belongs to
// different victories. A battle can never contribute a second mark.
enum Assignment : int { NoTask, SwiftTask, ShellTask, SpellTask, Assignments };
constexpr int BannerPrice=18, TaskPay=3, SwiftDamage=8, SwiftRisk=2, ShellDamage=1, ShellRisk=2, SpellMana=1, SpellRisk=3;
constexpr int ShellLength=12;
struct AssignmentInfo {
    const char *title,*goal,*flag,*benefit,*cost;
    const char *honor[3];
    int required;
};
extern const AssignmentInfo missions[Assignments];
constexpr bool isTask(int id) {return id>=SwiftTask && id<Assignments;}
constexpr int honorIndex(int who,int id) {return (who*3+id-1)*Sectors;}
constexpr unsigned honorBit(int who,int id,int sea) {
    return unsigned(who)<3 && isTask(id) && unsigned(sea)<Sectors?1u<<(honorIndex(who,id)+sea):0;
}
constexpr unsigned HarborHonors=(1u<<27)-1;
struct TaskLog {
    // Low two bits are a task id, next two the victories. Three flags
    // describe a paid flag, a successful delivery and a new permanent seal.
    enum : unsigned { Flag=16, Delivered=32, First=64 };
    uint8_t sea[Sectors]={};
    // First prize for a preloaded relic (0 unset, 1 gold, 2 powder, 3 shield).
    // The remaining two 3-bit fields count confirmed payments only. 7 means 7+.
    uint8_t purchases=0;
    int firstPrize() const {return purchases&3;}
    const char* firstPrizeName() const {
        return firstPrize()==1?"3 金币":firstPrize()==2?"火药":firstPrize()==3?"盾板":"";
    }
    int coverageDrops() const {return (purchases>>2)&7;}
    int fleetDrops() const {return purchases>>5;}
    void notePrize(int slot){purchases=uint8_t((purchases&~3)|(slot+1));}
    void notePayment(bool insurance,bool ledger){
        if(insurance && coverageDrops()<7)purchases+=4;
        if(ledger && fleetDrops()<7)purchases+=32;
    }
    int id(int i) const {return unsigned(i)<Sectors?sea[i]&3:NoTask;}
    int progress(int i) const {return unsigned(i)<Sectors?(sea[i]>>2)&3:0;}
    bool marked(int i,unsigned mask) const {return unsigned(i)<Sectors && (sea[i]&mask);}
    bool ready(int i) const {return id(i) && progress(i)==missions[id(i)].required;}
    bool paid(int i) const {return marked(i,Flag);}
    bool done(int i) const {return marked(i,Delivered);}
    bool fresh(int i) const {return marked(i,First);}
    int spending() const {return BannerPrice*(paid(0)+paid(1)+paid(2));}
    int completed() const {return done(0)+done(1)+done(2);}
    bool valid(int edition,int stop,int wins,bool preloaded,unsigned owned,int goldPaid) const;
};
struct VoyageRecord {
    uint32_t seed=0, gear=0, unique=0;
    BattleTotals totals{};
    uint16_t turns=0,gold=0;
    uint8_t elites[Sectors]={},pack=0;
    uint8_t captain=0, tide=0, course=0, orders=0;
    uint8_t hull=0, capacity=0, stop=0, foe=0;
    uint8_t longest=0,outcome=0,port=0,wins=0;
    VoyageDetails detail{};
    BossLog bosses{};
    TaskLog tasks{};
    uint32_t form=0;
    int victories() const {return elites[0]+elites[1]+elites[2];}
    const char* provision() const {
        return pack<=RepairKit?provisions[pack]:pack<FirstHeirloom?challenges[pack-4].refit:
            packRelic(pack)>=0?perks[packRelic(pack)].name:"";
    }
    const char* training() const {return course?syllabus[classId(captain,course-1)].title:"无";}
    const char* result() const;
    bool valid() const;
};
// The rolling journal is the sole source for the most recent 16 results.
// Retain a count only when a finished voyage falls out of that journal.
constexpr int CareerLimit=999999;
struct Results {
    int wins=0,sunk=0,retired=0;
    int decided() const {return wins+sunk;}
    int total() const {return decided()+retired;}
    int rate() const {return decided()?(wins*100+decided()/2)/decided():-1;}
};
struct CareerStats {
    Results cells[TideCount][3]={};
    void add(const VoyageRecord& row);
    int total() const;
};
struct Meta {
    int light=0, level[3]={}, voyages=0, wins=0, best=0;
    int flags=0, lastCaptain=0, tutorials=0;
    // Upgrade slots after the original ten fields are new in save v2.
    int mastery[3]={}, station=0, beacon=0;
    // v7. One mark per course per sea, earned on victory. Active choices
    // are zero (none) or 1..3 per captain. A voyage snapshots one choice.
    unsigned learned=0;
    int marks[Studies]={}, selected[3]={};
    // v8. One 9-bit captain-by-tide ledger for each optional rule.
    unsigned seals[TrialCount]={}, grand=0, plans=0, refits=0;
    VoyageRecord log[LogLimit]={};
    // v10. Each captain has six personal items. Only a victory with the
    // relic already aboard can light that sea's lamp for it.
    unsigned relicWins[Sectors]={}, heirlooms=0;
    // Three seas for each assignment, for each captain.
    unsigned honors=0;
    CareerStats past{};
    uint8_t trained=0, forms[3]={};
    bool hasArts() const;
    bool knowsArt(int who,int slot) const {
        return unsigned(who)<3 && (!slot || (trained&artBit(who,slot)));
    }
    bool canTrain(int who,int slot) const {
        return artBit(who,slot) && mastery[who]==2 && !knowsArt(who,slot) && light>=ArtPrice;
    }
    bool train(int who,int slot);
    bool equip(int who,int slot);
    CareerStats career() const;
    bool keepsCareer() const;
    bool validCareer() const;
    int sealsFor(int who,int id) const {
        return unsigned(who)<3 && isTask(id)?int((honors>>honorIndex(who,id))&7u):0;
    }
    bool hasOrders() const;
    unsigned registered() const {return relicWins[0]|relicWins[1]|relicWins[2];}
    unsigned mastered() const {return relicWins[0]&relicWins[1]&relicWins[2];}
    unsigned qualified() const {
        return (relicWins[0]&relicWins[1])|(relicWins[0]&relicWins[2])|(relicWins[1]&relicWins[2]);
    }
    int relicMarks(int id) const;
    bool bound(int id) const {return heirlooms&relicBit(id);}
    bool canBind(int id) const;
    bool bindRelic(int id);
    bool canCarry(int captain,int id) const;
    bool needsFolio() const;
    int recorded() const;
    bool extendedJournal() const;
    bool hasLogbook() const {return log[0].seed || hasTrials() || registered() || honors || trained;}
    bool hasTrials() const {return seals[0] || seals[1] || seals[2] || grand || plans || refits;}
    bool canRefit(int index) const;
    bool refit(int index);
    int completed() const;
    bool hasStudies() const;
    bool knows(int id) const {return unsigned(id)<Studies && (learned&(1u<<id));}
    bool eligible(int id) const;
    bool study(int id);
    int rank(int place) const;
    int cost(int place) const;
    bool buy(int place);
    Stats opening() const;
    int highTide() const { return wins>0; }
    // The original six bits already identify captain and sea condition.
    bool marked(int who,int tide) const {
        return unsigned(who)<3 && unsigned(tide)<TideCount && (flags & (1<<(tide*3+who)));
    }
    bool blackTide() const {return highTide() && (flags & (7<<3));}
    int lastTide() const {return blackTide()?BlackTide:highTide()?High:Calm;}
    int badgeCount() const {
        int n=0;for(unsigned b=unsigned(flags)&BadgeMask;b;b&=b-1)++n;
        return n;
    }
};
struct Run {
    uint32_t seed=0, rng=0, gear=0;
    Stage stage=Idle;
    int captain=0, hard=0, day=0, hp=0, maxhp=0, gold=0, stars=0;
    int slain=0, fights=0, turns=0, longest=0, combos=0, bestDamage=0;
    int route[Stops][Lanes]={}, choice[Stops]={};
    int offers[3]={}, redrafts=0, marketRoll=0;
    int tier[3]={};
    int enemy=0, life=0, maxLife=0, round=0, shuffle=0, mixed=0;
    int upgrades[4]={}, win=0, payout=0, aid=0;
    Tile board[Cells]={};
    // Gear indexes remain stable across checkpoint formats.
    uint32_t unique=0, seen=0, seenUnique=0;
    int mastery=0, beacon=0, supply=0, lineup[Stops][Lanes]={};
    int promised=-1, rescue=-1, rest=NotRested, tuned=-1, spent=0;
    int lightRoll=0, lightSpent=0, converted=0, insured=0;
    int triggers=0, heldShot=0, sighted=0, bank=0, prepared=0;
    int recoverable=0, interrupted=0, raging=0;
    int classic=0, kit=NoKit, spentAtSea=0;
    // Unlike seen/seenUnique (rerolls at one stop), history spans the voyage.
    uint32_t history[2]={};
    // Append only. All formats through v5 omit these two words.
    uint32_t magic=0;
    int mana=0;
    // v7 fields. Nothing is drawn from the board RNG to award marks.
    int course=0, buoySpent=0;
    unsigned practiced=0, credited=0;
    // v8. Options are immutable between departure and debrief.
    unsigned trials=0;
    int refit=0, lastColor=0, sparesUsed=0;
    BattleTotals log{};
    int portLevel=0, wounded=0;
    VoyageDetails detail{};
    // New stamps this run, six bits per sea. Used for the reward screens.
    unsigned stamps=0;
    BossLog bosses{};
    TaskLog tasks{};
    uint32_t taskWitness=0; // Qualifying stroke in the current fight only.
    int form=0;
    bool artRules() const {return magic&ArtRules;}
    ActiveArt art() const {return artId(captain,form);}
    const ActiveSpell& spell() const {return abilities[art()];}
    int reliefTier() const {return (magic&ReliefMask)>>ReliefShift;}
    int delayedShield() const {return abilities[Relief].bonus[reliefTier()];}
    bool convoyRules() const {return magic&ConvoyRules;}
    bool taskRules() const {return magic&TaskRules;}
    int task() const {return tasks.id(sector());}
    bool flag(int id) const {return taskRules() && tasks.paid(sector()) && task()==id;}
    bool canSign() const {return taskRules() && beacon && stage==Chart && day%Leg==0 && !task();}
    bool enlist(Meta& meta,int id,bool paid);
    int taskDeadline() const {return task()==SwiftTask?3:2;}
    bool taskStroke(const Forecast& f,int length) const;
    void trackTask(const Forecast& f,int length);
    void deliver(Meta& meta);
    int bannerAttack(int turn) const {
        return turn>=2 && flag(SwiftTask)?SwiftRisk:turn==0 && flag(SpellTask)?SpellRisk:0;
    }
    int bannerHit(const Forecast& f) const {
        if(flag(ShellTask))return f.kills*ShellDamage;
        return flag(SwiftTask) && !round && f.kinds[Shot]?SwiftDamage:0;
    }
    int newStamps(int sea) const {
        return unsigned(sea)<Sectors?bitCount((stamps>>(sea*PerCaptain))&CaptainMask):0;
    }
    void stampRelics(Meta& meta);
    int collectionBonus(const Meta& meta) const {
        const unsigned held=unique & (CaptainMask<<(captain*PerCaptain));
        if(!heirloomRules() || !atGate())return 0;
        const int sea=sector();
        const unsigned fresh=((stamps>>(PerCaptain*sea))&CaptainMask)<<(captain*PerCaptain);
        const unsigned eligible=meta.relicWins[(sea+1)%3]&meta.relicWins[(sea+2)%3];
        return SetReward*bitCount(held&eligible&(~meta.relicWins[sea]|fresh));
    }
    int battleLights(const Meta& meta) const {
        return reward()+collectionBonus(meta)+(taskRules() && atGate() && tasks.ready(sector())?TaskPay:0);
    }
    VoyageRecord record(Outcome outcome=InProgress) const;
    void tally(const Forecast& f,int length);
    bool heirloomRules() const {return magic&HeirloomRules;}
    int heirloom() const {return packRelic(supply);}
    bool claimedFirst() const {return day==0 && heirloom()>=0;}
    bool storesCargo() const {return convoyRules() && claimedFirst();}
    bool gateCargo(int choice) const {return convoyRules() && tasks.firstPrize()==choice && atGate();}
    int primedPowder() const {return gateCargo(2) && !(magic&FiredOnce)?GatePowder:0;}
    int supplyShield() const {return gateCargo(3) && round==1?GateShield:0;}
    bool anchorRules() const {return magic&AnchorRules;}
    bool trialRules() const {return magic&TrialRules;}
    bool challenge(Trial t) const {return (trials&t)!=0;}
    int orderBonus() const {return 2*bitCount(trials);}
    int wind() const {return challenge(Headwind) && lastColor?WindHit:0;}
    int commission(int n) const {
        return refit && supply==AdvancePay && n==Elite && !elitesCleared()?Commission+(sector()==2):0;
    }
    const char* supplyName() const {
        if(heirloom()>=0)return perks[heirloom()].name;
        return refit?challenges[supply-1].refit:provisions[supply];
    }
    bool navRules() const {return magic&NavRules;}
    int activeCourse() const {return course?classId(captain,course-1):-1;}
    int buoyCapacity() const {return trialRules()?ImprovedFloat:FloatCapacity;}
    int buoyLeft() const {return navRules() && !refit && supply==RepairKit?buoyCapacity()-buoySpent:0;}
    int absorb(int hull,int hurt) const {return lo(buoyLeft(),hi(0,hurt-hi(0,hull-maxhp/2)));}
    int flask() const {
        if(refit && supply==FreshDeck)return 1;
        return navRules() && supply==FreshDeck && (atGate() || (node()==Elite && !elitesCleared()))?FlaskMana:0;
    }
    void credit(Meta& meta);
    bool manaRules() const {return magic&ManaRules;}
    bool linkRules() const {return magic&LinkRules;}
    void resetMana(){mana=0;magic&=VoyageFlags;lastColor=sparesUsed=0;}
    int pearls() const {return (magic>>PearlShift)&3u;}
    int dives() const {return (magic>>DiveShift)&3u;}
    int ammo() const {return (magic>>AmmoShift)&3u;}
    bool canBoard() const {return linkRules() && has(Boarding) && !(magic&BoardUsed);}
    bool canDive() const {return linkRules() && has(Diver) && dives()<2;}
    int bountyGold() const {return has(Lucky)?(linkRules()?SeekBonus:5):0;}
    int bindingMana() const {return heirloom()>=0 && atGate()?ManaStep:0;}
    int purserMana(int balance) const {return linkRules()?1+(balance>=InsuranceGold):0;}
    int openingMana() const {return lo(ManaCap,flask()+bindingMana()+(has(Purser)?purserMana(gold):0)+SpellMana*flag(SpellTask));}
    uint32_t seekChoices(int slot) const;
    const char* seekTheme(int slot) const;
    bool canSeek() const {return seekChoices(0) || seekChoices(1) || seekChoices(2);}
    bool seek(int slot);
    int coinBoost() const {return lo(ExtraCap,upgrades[Coin]);}
    bool losesCoverage(int cost) const {
        return manaRules() && has(Insurance) && gold>=InsuranceGold && gold-cost<InsuranceGold;
    }
    int fleetAt(int balance) const {return lo(tideRules()?4:3,balance/(manaRules()?7:10));}
    int fleetBonus() const {return fleetAt(gold);}
    static constexpr int treasuryAt(int balance) {return lo(balance/5,6);}
    bool insuranceDrop(int cost,int item) const {
        return losesCoverage(cost) || (item==Insurance && gold-cost<InsuranceGold);
    }
    bool fleetDrop(int cost,int item) const {
        return (has(Ledger) && fleetBonus()>fleetAt(gold-cost)) || (item==Ledger && !fleetAt(gold-cost));
    }
    bool losesReflux(int cost) const {
        return art()==Reflux && gold>=RefluxGold && gold-cost<RefluxGold;
    }
    bool warnsPayment(int cost,int item=-1) const {
        if(!manaRules() || cost<=0 || gold<cost)return false;
        const int left=gold-cost;
        return losesReflux(cost) || insuranceDrop(cost,item) || fleetDrop(cost,item)
            || (has(Treasury) && treasuryAt(gold)>treasuryAt(left)) || (item==Treasury && !treasuryAt(left))
            || (has(Purser) && purserMana(gold)>purserMana(left));
    }
    bool revealed(int id) const {
        return unsigned(id)<ItemCount && (history[id/32]&(1u<<(id%32)));
    }
    void rememberCard(int id);
    int reserveItem(int index) const;
    bool extended() const {
        return history[0] || history[1] || ((unique|seenUnique)&deepMask) || (triggers&DeepTriggers);
    }
    int recent() const {return ((triggers>>RecentShift)&7)-1;}
    int earlier() const {return ((triggers>>EarlierShift)&7)-1;}
    bool readyShot() const {return has(Calibrator) && !(triggers&Reloading);}
    bool readyHelm() const {return has(Helm) && !(triggers&HelmSpent);}
    bool readyGlass() const {return has(Hourglass) && !(triggers&GlassSpent) && hp<maxhp;}
    bool loaded() const {return has(Keeper) && (triggers&ShellStored);}
    bool has(int item) const {
        if(unsigned(item)>=ItemCount)return false;
        return item<CommonCount?(gear&(uint32_t(1)<<item)):(unique&(uint32_t(1)<<(item-CommonCount)));
    }
    Stats stats() const;
    int segmentBonus(int kind) const {
        return kind==Coin && manaRules()?0:unsigned(kind)<Colors?BoostPerRank*upgrades[kind]:0;
    }
    int openingShield(Report* report=nullptr) const;
    int count() const;
    int rand(int n);
    Node node() const { return Node(route[day][choice[day]]); }
    int leg() const {return classic?3:Leg;}
    int stops() const {return leg()*Sectors;}
    int sector() const {return day/leg();}
    bool atGate() const {return (day+1)%leg()==0;}
    int lanes() const {return route[day][0]==route[day][1]?1:classic?2:Lanes;}
    const char* water() const {return classic?oldWaters[day]:waters[day];}
    int reward() const {return (node()==Elite || node()==Gate?3:1)+(atGate()?orderBonus():0);}
    int spoilsAt(int n) const {return (n==Escort?6:3)+2*manaRules()+commission(n);}
    int spoils() const {return spoilsAt(node());}
    bool armored(int n) const;
    bool armoredCrab() const {return armored(node());}
    int encounterLife(int side=0) const;
    int baseAttack(int side,int beat) const;
    int openingAttack(int side,int beat) const {return baseAttack(side,beat)+bannerAttack(beat);}
    bool dark() const {return hard==BlackTide;}
    int elitesCleared() const;
    // The first guardian only reacts to extra hunts in its own sea.
    // Check the lane's foe explicitly in openingAttack, before enter().
    int anchorLevel() const {
        return anchorRules() && hard && !sector()?limit(elitesCleared()-EliteTarget,0,3):0;
    }
    int anchorLife() const {return dark() || heirloomRules()?8:4;}
    int anchorDamage() const {return dark()?5:heirloomRules()?4:3;}
    int anchorBonus(int foe,int beat) const {
        return foe==3 && beat==1 && atGate()?anchorLevel()*anchorDamage():0;
    }
    int anchorBonus() const {return anchorBonus(enemy,round%3);}
    int anchorHull() const {return anchorLevel()*anchorLife();}
    int anchorPressure() const {return dark() || heirloomRules()?anchorLevel():0;}
    bool warnsAnchor() const {return anchorRules() && hard && !sector() && elitesCleared()>=EliteTarget;}
    bool blackRules() const {return dark() && sector()>0 && (stage!=Fight || (triggers&BlackRules));}
    // Retain the previous attacks, armor and relic effects until a saved fight ends.
    bool tideRules() const {return !classic && (stage!=Fight || (triggers&TideRules));}
    // A 0.5.0 checkpoint keeps its displayed attacks until the fight ends.
    bool risingTide() const {
        return hard==High && manaRules() && !classic && (stage!=Fight || (triggers&HighRules));
    }
    int rivetShield() const {return tideRules() && !heirloomRules()?7:6;}
    int waveCap() const {return heirloomRules()?5:6;}
    Perk perkInfo(int id) const;
    bool supportsClaw() const {
        return sector()==1 && tideRules() && (blackRules() || (heirloomRules() && hard==High));
    }
    bool risksClaw() const {return supportsClaw() && elitesCleared()>=EliteTarget;}
    int clawSupport() const {
        return supportsClaw()?limit(elitesCleared()-EliteTarget,0,3):0;
    }
    Reinforcement reinforcement(int foe=-1) const;
    int alertArmor() const {return node()==Elite?reinforcement().armor:0;}
    bool lastHunt() const {return trialRules() && hard && elitesCleared()==4;}
    int fifthIncrease() const {
        if(!lastHunt())return 0;
        if(supportsClaw())return FifthAttack+ClawAttack;
        const int extra=dark()?int(sector()==2 || anchorRules()):int(!sector() && heirloomRules());
        return FifthAttack+extra;
    }
    int nextAnchorAttack() const {return lastHunt()?fifthIncrease():int(dark() || heirloomRules());}
    int bossBoost() const {
        const int fifth=trialRules() && hard && elitesCleared()>=5?FifthAttack:0;
        return fifth+(dark()?hi(0,EliteTarget-elitesCleared())*EliteRelief+pursuit():0);
    }
    int guardianBoost() const {return bossBoost()+anchorPressure()+ClawAttack*clawSupport();}
    // The second guardian and the night lord open each cycle with a swell.
    // Their action, animation and crab summon still follow the normal rhythm.
    int pursuit() const {
        return navRules() && dark() && sector()==2?hi(0,elitesCleared()-EliteTarget):0;
    }
    int flood(int foe,int beat) const {
        if(!navRules() || (!hard && !trialRules()) || beat || !atGate() || (foe!=8 && foe!=10))return 0;
        return dark()?10:hard?8:3;
    }
    int flood() const {return flood(enemy,round%3);}
    // Each extra hunt in the last sea weakens the raid but makes the
    // crossing harder. Only the second attack of the finale can raid.
    int raidStep() const {return dark()?7:5;}
    int raidTier() const {return limit(5-elitesCleared(),0,3);}
    int escorts() const {return convoyRules() && hard && sector()==2?raidTier():0;}
    int raidNeed() const {return ManaStep+escorts();}
    int raidCost() const {return dark()?escorts():0;}
    int escortArmor() const {return (dark()?2:1)*escorts();}
    int raid(int foe,int beat) const {
        if(!heirloomRules() || !hard || foe!=10 || beat!=1 || !atGate() || sector()!=2)return 0;
        return 5+raidTier()*raidStep();
    }
    int raid() const {return raid(enemy,round%3);}
    bool warnsRaid() const {
        return heirloomRules() && hard && sector()==2 && elitesCleared()>=EliteTarget && elitesCleared()<5;
    }
    int pressure() const;
    Intent nextHit(const Forecast* path=nullptr) const;
    int damage() const;
    int surge() const;
    bool secondPhase() const {return !classic && enemy==10 && life>0 && life*2<=maxLife;}
    bool warnsFury() const;
    const char* tactic(int foe) const;
    // The first v3 releases saved the initial boss HP. Preserve a fight
    // already underway on those builds, without another save-format change.
    bool priorFinale() const {
        return !classic && !dark() && stage==Fight && enemy==10 && day==Stops-1 && maxLife==(hard?223:204);
    }
    const NightRule& nightRule() const;
    int interruptDamage() const {return classic?6:nightRule().interrupt;}
    int frenzyBonus() const {return nightRule().frenzy;}
    bool rivalSkills() const {return !classic && (stage!=Fight || (triggers&RivalSkills));}
    // Already engaged opponents keep the wave and passives that were shown
    // before upgrading. Future encounters and map previews use the new rules.
    bool reefRules() const {return !classic && (stage!=Fight || (triggers&ReefRules));}
    // Before gaining a second counter, these species never set RivalSkills.
    // This also covers the eel and gull in battles saved through 0.4.4.
    bool shoalRules() const {return reefRules() && rivalSkills();}
    bool charging() const {return enemy==1 && round%3<2 && !interrupted;}
    int diveBonus() const {return enemy==2 && shoalRules()?recoverable*DivePerCoin:0;}
    bool pryShell() const {return enemy==7 && shoalRules();}
    bool deepWater() const {return reefRules() && sector()==2 && !atGate();}
    const char* passiveLine() const {
        if(captain==Gunner && !heirloomRules())return "单段连满 4 枚炮弹，额外增加 2 点炮伤";
        return captain==Warden && !reefRules()?"连盾时，每实际格挡 2 点反击 1 点":captains[captain].desc;
    }
    const char* bridgeLine() const {
        if(captain==Corsair && !manaRules())return "破蟹续金，基础收入翻倍，不消耗金币";
        return captain==Warden && !reefRules()?"破蟹续盾，每挡 1 点反击 1 点":captains[captain].bridge;
    }
    int lastLead() const { return ((triggers&LeadMask)>>LeadShift)-1; }
    void recordLead(int first) {
        // The second and third punches track only the preceding opening tile.
        if(enemy==Boxer)triggers=(triggers&~LeadMask) |
            ((round%3!=2 && unsigned(first)<Colors)?(first+1)<<LeadShift:0);
    }
    Piece responsePiece() const {
        if(anchorBonus())return Fix;
        if(flood() || raid())return Coin;
        const auto beat=action();
        if(beat==FollowUp)return lastLead()==Shot?Ward:Shot;
        if(beat==Needles)return Shot;
        return beat==Crash?Fix:beat==Pursuit?Coin:beat==Bite?Shot:Ward;
    }
    int responseLength() const {
        if(classic || stage!=Fight)return 0;
        if(anchorBonus() || flood() || (raid() && mana<raidNeed()))return 3;
        const auto beat=action();
        return (beat==Fury || beat==Bite)?4:(beat==Slam || beat==Crash || beat==Pursuit ||
               beat==Needles || beat==FollowUp || beat==Siphon)?3:0;
    }
    int repairCost() const {return classic?5:6;}
    int repairAmount() const {return classic?9:8;}
    int crabArmor(int count) const {
        const int extra=enemy==10 && atGate()?escortArmor():0;
        return count*(extra+(challenge(DoubleCrab)?Carapace:0));
    }
    int clawDamage() const;
    bool summons() const;
    int crabs() const;
    int guard() const;
    Talent action() const;
    bool imported(int item) const;
    bool service(int slot) const;
    int price(int slot) const;
    bool canPurchase(int slot) const;
    int cost(int item) const;
    int draftFee() const;
    void offer();
    void add(int n);
    void begin(uint32_t key,int who,const Meta& meta,int difficulty,int provision=NoSupply,unsigned rules=CurrentRules,unsigned orders=0);
    void plan(int from);
    void scout();
    void arrive();
    bool canRest(int kind) const;
    bool relax(int kind,int target=-1);
    bool sail(Meta& meta);
    void enter(int side);
    void encounter();
    void advance(Meta& meta);
    void finish(Meta& meta,bool success);
    RewardKind rewardKind(int destination) const;
    SupplyCard supplyCard(int slot) const;
    bool canPick(int n) const;
    bool pick(int n,Meta& meta);
    bool reroll();
    bool alternative() const;
    bool canUseLight() const;
    bool useLight(Meta& meta);
    bool purchase(int n);
    // Optional alternative to taking supplies on an exhausted deep-sea prize.
    int contract(int slot) const;
    bool contracts() const {return contract(0)>=0 || contract(1)>=0;}
    bool acceptContract(int slot,Meta& meta);
    static constexpr int contractFee(int slot) {return slot==0?8:18;}
    void layout(bool first);
    void secondCrab();
    void refill(const Path &path,bool spawn);
    void ensureRoute();
    void ensureResponse();
    void reachCrab(int cell);
    bool mix(int color=-1);
    Forecast preview(const Path& path,Report* report=nullptr) const;
    bool netJump(const Path& path,int length) const;
    bool across(int from,int to) const;
    int bridge(int from,int to) const;
    int convertedAt(const Path& path,int length) const;
    int nextInput(const Path& path,int length) const;
    void undo(Path& p) const;
    bool helmStep(const Path& p,int to) const;
    bool extraMoves() const {return readyShot() || readyHelm() || has(FoldMap) || canBoard() || canDive();}
    bool canStep(const Path& path,int length,int to) const;
    Links links(const Path& path) const;
    CrabRoute traceCrab(const Path& prefix,int target=-1) const;
    Signal push(Path& path,int n) const;
    bool resolve(const Path& path,Meta& meta,Forecast& out,Report* report=nullptr);
    bool hint(Path& out,int maxCells=10) const;
    Plans plans(int maxCells=10,bool commissions=false) const;
};
struct Game {
    Meta meta; Run run; int audio=0;
    bool recording() const {return run.stage!=Idle && (run.stage!=End || !run.trialRules());}
    int entries() const {return meta.recorded()+recording();}
    VoyageRecord entry(int index) const;
    int csv(char* data,int capacity) const;
};
constexpr int SaveSize=2048;
bool encode(const Game& g,void* dest,int size);
bool decode(Game& g,const void* src,int size);
bool check(const Game& g);
} // namespace mh
