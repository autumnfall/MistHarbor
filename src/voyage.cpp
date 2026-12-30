#include "harbor.hpp"

namespace mh {
uint32_t const NonZero=0x9e3779b9U;
int Run::rand(int n) {
    uint32_t x=rng;
    x^=x<<13; x^=x>>17; x^=x<<5;
    rng=x?x:NonZero;
    return n>1?int(rng%unsigned(n)):0;
}
// Enemies scale with the distance sailed, never with the player's gear.
bool Run::armored(int n) const {
    if(challenge(DoubleCrab))return true;
    if(classic)return day>=6 && (hard || n==Elite);
    return sector()==2 || (sector()==1 && (hard || n==Elite || n==Gate));
}
int Run::elitesCleared() const {
    // Only completed stops in this sea count. A preview, an active fight
    // and a retreat cannot weaken a boss. No second counter in the save.
    int count=0;
    for(int j=sector()*leg();j<day;++j)count+=route[j][choice[j]]==Elite;
    return count;
}
// Black Tide resets after each port. Only the first two victories weaken
// the guardian. A third, fourth or fifth elite in later seas brings support.
// Preview the candidate regardless of the lane currently selected on the map.
Reinforcement Run::reinforcement(int foe) const {
    if(anchorRules() && hard && !sector()) {
        const int rank=limit(elitesCleared()+1-EliteTarget,0,3);
        return {0,(dark()?4:2)*rank,dark()?rank:0,0};
    }
    if(risingTide() && sector()) {
        // The ghost supplies a crab each round, so long chains break its
        // fog more often. Keep the attack ladder common to all rivals.
        static constexpr Reinforcement waves[2][5]={
            {{0,0,1,0},{0,0,1,0},{0,14,4,0},{0,28,7,0},{0,42,10,0}},
            {{0,0,1,0},{0,28,6,0},{0,56,11,0},{0,64,12,0},{0,66,13,0}}
        };
        static constexpr Reinforcement trialWaves[2][5]={
            {{0,0,1,0},{0,4,2,0},{0,12,4,0},{0,26,7,0},{0,46,11,0}},
            {{0,4,3,0},{0,34,8,0},{0,51,10,0},{0,61,12,0},{0,77,15,0}}
        };
        const int cleared=lo(4,elitesCleared());
        auto boost=(trialRules()?trialWaves:waves)[sector()-1][cleared];
        if(sector()==2 && cleared>=2) {
            if(foe<0)foe=lineup[day][choice[day]];
            constexpr int ghostLife[]={70,80,96};
            if(foe==GhostShip)boost.life=ghostLife[cleared-2];
        }
        return boost;
    }
    if(!blackRules())return {};
    const int cleared=elitesCleared();
    if(sector()==2 && tideRules()) {
        // Actual bonuses, including the baseline +1. Pressure starts on
        // the second encounter. Cannon armor starts only after relief.
        static constexpr Reinforcement wave[]={
            {0, 0, 1, 0}, {0,24, 6, 0}, {1,52,12,18}, {2,54,12,20}, {3,64,13,30}
        };
        auto boost=wave[lo(4,cleared)];
        if(manaRules())boost.life+=4*lo(4,cleared);
        // Move part of the escort's repeating cannon tax into shared HP.
        // An unarmoured flank remains useful without deciding the whole fight.
        if(linkRules() && boost.level) {
            constexpr int armor[]={14,16,20};
            constexpr int extra[]={4,6,10};
            boost.armor=armor[boost.level-1];
            boost.life+=extra[boost.level-1];
        }
        // Spread the pressure across the three deep-water reinforcements.
        // Extra elite victories also strengthen the lord, visible on the chart.
        if(trialRules()) {
            // Calm the jump between elites two and three. These are the
            // final values before the ghost ship's separate adjustment.
            constexpr Reinforcement late[]={
                {0,10,3,0},{0,38,8,0},{1,56,12,11},{2,67,12,13},{3,92,13,17}
            };
            boost=late[lo(4,cleared)];
            if(anchorRules() && cleared==3)boost.life-=6;
        }else if(navRules() && boost.level) {
            constexpr int hull[]={4,6,-2};
            boost.life+=hull[boost.level-1];
            if(boost.level==3)boost.armor-=3;
            else ++boost.attack;
        }
        // The ghost summons a fresh crab every round, so long chains can
        // clear its fog repeatedly. Leave the two opening encounters alone.
        if(foe<0)foe=lineup[day][choice[day]];
        if(foe==GhostShip && boost.level) {
            constexpr int hull[]={12,14,18};
            boost.life+=hull[boost.level-1];
            boost.attack+=boost.level+1;
        }
        return boost;
    }
    const int level=limit(cleared+1-EliteTarget,0,3);
    const bool last=sector()==2;
    return {level,level*(last?24:16),1+level*(last?5:3)+(trialRules() && level==3),(linkRules() && tideRules()?8:10)*level};
}
const NightRule& Run::nightRule() const {
    static constexpr NightRule current[]={
        {238,{15,17,30},8,4,16}, {280,{20,23,34},10,6,18},
        {300,{22,25,38},12,7,21}
    };
    static constexpr NightRule prior[]={
        {204,{14,16,24},6,2,10}, {223,{16,18,26},6,2,10}
    };
    static constexpr NightRule black={300,{29,32,45},12,7,21};
    static constexpr NightRule chargedHigh={295,{26,29,40},10,6,18};
    static constexpr NightRule rising={282,{22,25,36},10,6,18};
    static constexpr NightRule linkedBlack={300,{29,32,45},10,7,21};
    static constexpr NightRule navalHigh={282,{24,27,38},10,6,18};
    static constexpr NightRule trialNight[]={
        {242,{15,18,30},8,4,16}, {292,{26,29,40},10,6,18}, {300,{30,33,45},10,7,21}
    };
    static constexpr NightRule raiders[]={
        {314,{29,32,43},10,6,18}, {325,{32,35,47},10,7,21}
    };
    if(heirloomRules() && hard)return raiders[hard-1];
    if(trialRules())return trialNight[hard];
    if(blackRules())return linkRules()?linkedBlack:black;
    if(risingTide() && !priorFinale())return navRules()?navalHigh:rising;
    if(manaRules() && hard==High && !priorFinale())return chargedHigh;
    return priorFinale()?prior[hard]:current[hard];
}
int Run::encounterLife(int side) const {
    const int foe=lineup[day][side],n=route[day][side];
    if(classic)return foes[foe].hull+(day==7?9:0)+(hard?5+day:0);
    const int bonus=hard?5+day/2:0;
    if(n==Finale)return nightRule().life;
    if(n==Gate) {
        const int extra=sector()==1 && tideRules()?(hard?8:4)+ClawLife*clawSupport():0;
        const int surge=risingTide()?(sector()?14:6):0;
        return (sector()==0?54+anchorHull():147+18*(heirloomRules() && hard))+bonus+surge+(dark()?8*(sector()+1):0)+extra;
    }
    // Keep the introductory board in the first lane. The other lanes pay
    // more but expose the ship to a tougher escort or elite encounter.
    if(foe==0)return foes[0].hull+bonus;
    const int base=foes[foe].hull-10+day+sector()*16-(day<3?3:0);
    // The first-sea snail was lasting longer than its region's guardian.
    // In the deep, fragile foes need a chance to reach the next beat. Keep
    // the whale's HP unchanged: it already survives for most of a full cycle.
    const int adjusted=sector()==0?(foe==7?-6:foe==Jelly?-3:0):deepWater()?
        (foe==1 || foe==4 || foe==6?22:foe==Jelly?14:foe==9?0:8):0;
    // Give the gull time to steal, and the mid-sea eel time to charge.
    // Higher tides already receive extra health, especially in Black Tide.
    int growth=0;
    if(shoalRules()) {
        if(foe==2)growth=sector()?(dark()?1:hard?3:6):(dark()?1:hard?2:4);
        if(foe==1 && sector()==1)growth=dark()?1:hard?4:6;
    }
    if(risingTide()) {
        // One step every five stops. Count the eel and gull's existing
        // growth towards the ceiling for the same Black Tide encounter.
        const int cap=2*(sector()+1)-hi(0,growth-1);
        growth+=lo(cap,1+day/5);
    }
    return base+adjusted+growth+bonus+(dark()?2*(sector()+1):0)+(n==Escort?4:n==Elite?9+sector()*3+reinforcement(foe).life:0);
}
int Run::baseAttack(int side,int beat) const {
    const int foe=lineup[day][side],n=route[day][side];
    if(classic || foe==0)return foes[foe].pattern[beat]+(hard!=0);
    if(n==Finale)return nightRule().attack[beat]+bossBoost()+flood(foe,beat)+raid(foe,beat);
    if(n==Gate) {
        constexpr int waves[2][3]={{12,5,9},{11,26,12}};
        const int extra=sector()==1 && tideRules()?(hard!=0)+2*(beat==1)+ClawAttack*clawSupport():0;
        const int surge=risingTide()?(sector()?3+trialRules():1):0;
        return waves[sector()==1][beat]+anchorPressure()+anchorBonus(foe,beat)+hard+surge+bossBoost()+(blackRules()?2:0)+extra
            +(navRules() && hard?1+sector():0)+(trialRules() && hard!=High && sector())+flood(foe,beat)
            +3*(heirloomRules() && hard && sector());
    }
    const int bonus=!rivalSkills()?0:foe==9 && beat==1?CrashBonus:foe==6 && beat==2?PursuitBonus:0;
    const int current=deepWater()?2+(foe==1 || foe==4)+(foe==5 && beat!=1?BiteBonus:0)
        +3*(foe==GhostShip):-(foe==Jelly && !sector() && beat==1);
    const int weather=hard?(1+(sector()==2))+(dark()?1+(sector()>0):0):0;
    const int extra=shoalRules() && (foe==4 || foe==GhostShip)?sector():0;
    const int charge=foe==1 && beat==1 && shoalRules()?ChargeBonus:0;
    const int highSurf=(manaRules() && hard==High && sector()>0)+(risingTide() && day>=4);
    return foes[foe].pattern[beat]+highSurf+charge+extra+current+bonus+3*sector()+weather+(n==Elite && day>=3)+(day%Leg>=6)
        +(n==Elite?reinforcement(foe).attack:0)+(navRules() && hard && sector());
}
int Run::pressure() const {
    if(classic)return 0;
    if(risingTide() && sector() && node()!=Finale)return lo(7,round/3*(node()==Gate?3:1));
    const int step=(bossNode(node())?2:1)+dark();
    return lo(dark()?9:6,round/3*step);
}
int Run::surge() const {
    return (classic?12+hard:nightRule().attack[2]+bossBoost()+frenzyBonus()*secondPhase())+pressure();
}
bool Run::warnsFury() const {
    return enemy==10 && round%3==1 && (!classic || life*2<=maxLife);
}
int Run::damage() const {
    const int beat=round%3;
    // Use the actual enemy in a restored battle, even if a legacy route was replanned.
    int base=foes[enemy].pattern[beat]+hard;
    if(!classic && enemy==lineup[day][choice[day]])base=baseAttack(choice[day],beat);
    if(enemy==1 && interrupted) {
        if(beat==2)base-=BoltReduction;
        if(beat==1 && shoalRules() && enemy==lineup[day][choice[day]])base-=ChargeBonus;
    }
    base+=diveBonus();
    if(action()==Fury)return surge()+wind()+bannerAttack(round);
    return base+pressure()+(secondPhase()?frenzyBonus():0)+wind()+bannerAttack(round);
}
// The following attack uses the enemy's actual next state. Before a path
// is chosen, show the upper estimate with every crab still alive.
Intent Run::nextHit(const Forecast* path) const {
    if(stage!=Fight || (path && (!path->valid() || !path->foe || !path->hull)))return {};
    if(path && path->instant)return {damage(),crabs()*clawDamage(),guard()+crabArmor(crabs()),action(),secondPhase()};
    Run next=*this;
    if(path)next.recordLead(path->lead);
    if(challenge(Headwind))next.lastColor=path?path->lead+1:1;
    ++next.round;
    if(path)next.life=path->foe;
    next.raging=warnsFury();
    if(enemy==1)next.interrupted=round%3!=2 && (interrupted || (path && path->longChain));
    // Only coins lost to the current stroke fuel the next dive. The empty
    // preview can only lose the actual purse, except in a legacy gold chain.
    if(enemy==2)next.recoverable=action()==Plunder?(path?path->stolen:manaRules()?lo(gold,GullLoot):GullLoot):0;
    const int count=path?crabs()-path->kills+path->spawn:lo(2,crabs()+summons());
    return {next.damage(),count*next.clawDamage(),next.guard()+next.crabArmor(count),next.action(),next.secondPhase()};
}
int Run::clawDamage() const {
    const int base=action()==InkClaw?(sector()==1?ShallowInk:InkDamage):action()==Pincer?(classic?5:7):3;
    return base+(challenge(DoubleCrab)?ExtraClaw:0)+ShellRisk*flag(ShellTask);
}
const char* Run::tactic(int foe) const {
    if(!classic) {
        if(foe==1 && shoalRules())return "前两击同色四连，第二击减 4，第三击减 5";
        if(foe==2 && shoalRules())return "第二击偷 3 金，下击每金 +2，直伤拦截";
        if(foe==3 && anchorLevel())return "首击破蟹卸甲，次击三修或四盾解锚";
        if(foe==3)return "首击甲冲，破蟹卸甲并减少 6 点来袭";
        if(foe==8 && navRules() && (hard || trialRules()))return "首击连三金或施法退潮，次击连盾反弹";
        if(foe==10 && raid(foe,1) && escorts())return "三金或施法退潮，蓄蓝退夜袭，续连或四盾破怒";
        if(foe==10 && raid(foe,1))return "首击三金或施法，次击留三蓝，三击续连或四盾";
        if(foe==10 && navRules() && (hard || trialRules()))return "首击三金或施法，三击续连或四盾";
        if(foe==8)return challenge(DoubleCrab)?"第二击连盾反弹 16，第三击每蟹 +12":"第二击连盾反弹 16，第三击每蟹 +7";
        if(foe==10 && priorFinale())return "第三击重压，续连或四盾减伤 10";
        if(foe==10 && dark())return "第三击重压，续连或四盾减伤 21";
        if(foe==10)return hard?"第三击重压，续连或四盾减伤 18":"第三击重压，续连或四盾减伤 16";
        if(foe==4 && flag(ShellTask) && (deepWater() || (sector()==1 && shoalRules())))return challenge(DoubleCrab)?
            (sector()==1?"墨爪每回合召蟹，每只存活蟹追加 12 点":"墨爪每回合召蟹，每只存活蟹追加 14 点"):
            (sector()==1?"墨爪每回合召蟹，每只存活蟹追加 7 点":"墨爪每回合召蟹，每只存活蟹追加 9 点");
        if(foe==4 && deepWater())return challenge(DoubleCrab)?"墨爪每回合召蟹，每只存活蟹追加 12 点":"墨爪每回合召蟹，每只存活蟹追加 7 点";
        if(foe==4 && sector()==1 && shoalRules())return challenge(DoubleCrab)?"墨爪每回合召蟹，每只存活蟹追加 10 点":"墨爪每回合召蟹，每只存活蟹追加 5 点";
        if(foe==7 && shoalRules())return "恰好四格同色，穿甲并追加 2 伤";
        if(foe==GhostShip && shoalRules())return "破蟹减伤 4，续连改为减 8 并卸甲";
        if(foe==5 && deepWater())return "第一、三击猛咬，连 4 炮或 4 盾减伤 6";
        if(foe==5)return "首尾猛攻，第二击较轻，趁机修理";
        if(foe==9 && rivalSkills())return "第二击冲撞，每枚修理减伤 3，最多减 12";
        if(foe==6 && rivalSkills())return "第三击追金，连金币减伤 12 并防掠夺";
        if(foe==9)return "每轮护甲 2，第二击重创船体";
    }
    return tactics[foe];
}
int Run::crabs() const {
    int n=0;
    for(auto t:board)n+=t.type==Crab;
    return n;
}
Talent Run::action() const {
    const int beat=round%3;
    if(enemy==10) {
        if(beat==2 && raging)return Fury;
        const Talent boss[3]={Arrival,Bulwark,Plunder};
        return boss[beat];
    }
    if(enemy==Puffer)return beat!=1?Needles:NoTalent;
    if(enemy==Jelly)return beat==1?Siphon:NoTalent;
    if(enemy==Boxer)return beat?FollowUp:NoTalent;
    if(enemy==8)return beat==2?Pincer:beat==0?Arrival:classic?NoTalent:Slam;
    if(enemy==3)return beat==(classic?1:0)?Bulwark:NoTalent;
    if(enemy==2)return beat==1?Plunder:NoTalent;
    if(enemy==4 && (deepWater() || (sector()==1 && shoalRules())))return InkClaw;
    if(enemy==5 && deepWater() && beat!=1)return Bite;
    if(enemy==9 && beat==1 && rivalSkills())return Crash;
    if(enemy==6 && beat==2 && rivalSkills())return Pursuit;
    if(enemy==1)return beat!=2?Charge:NoTalent;
    return foes[enemy].skill;
}
int Run::guard() const {
    if(enemy==GhostShip)return FogArmor;
    if(action()!=Bulwark && action()!=Crash)return 0;
    if(enemy==3)return classic?4:8;
    return !classic && enemy==10?nightRule().armor:2;
}
bool Run::summons() const {
    if(!classic && (enemy==10 || enemy==8) && round%3==1)return true;
    return enemy==GhostShip || action()==Arrival || action()==InkClaw || (enemy!=8 && enemy!=10 && round%3==1);
}

namespace {
void resetChoices(Run& r) {
    r.marketRoll=r.lightRoll=r.spentAtSea=0;
    r.seen=r.seenUnique=0;
    for(int& i:r.offers)i=-1;
}
}
void Run::plan(int from) {
    // Navigation and encounter previews do not consume any of the board's RNG.
    const auto play=rng;
    rng=seed^0x6d697374u;
    if(classic) {
        // v1 checkpoints had no encounter preview. Complete that original short voyage.
        auto set=[&](int n,Node a,Node b,int foe) {
            const int first=a==b?0:rand(2);
            for(int& v:lineup[n])v=foe;
            if(n<from)return;
            choice[n]=0;
            route[n][first]=a;
            route[n][1-first]=b;
        };
        set(0,Hunt,Hunt,0);
        const int coast[]={1,2,4};
        set(1,Wreck,Hunt,coast[rand(3)]);
        set(2,Gate,Gate,3);
        set(3,Hunt,Hunt,rand(2)?2:4);
        set(4,Squall,Elite,9);
        set(5,Gate,Gate,8);
        const int deep[]={1,5,6,7};
        set(6,Hunt,Hunt,deep[rand(4)]);
        set(7,Wreck,Elite,8+rand(2));
        set(8,Finale,Finale,10);
    } else {
        // Three combat forks, a quiet supply stop and five mixed stops per sea.
        // Each fork has three distinct destinations. Every lane, including
        // previews and the first choice of a new run, is fixed before entering.
        constexpr Node forks[Leg-1][Lanes]={
            {Hunt,Escort,Elite}, {Wreck,Hunt,Escort}, {Hunt,Escort,Elite},
            {Market,Wreck,Beacon}, {Hunt,Elite,Wreck}, {Squall,Escort,Hunt},
            {Hunt,Escort,Elite}, {Market,Wreck,Hunt}, {Haven,Beacon,Elite}
        };
        constexpr int bosses[Sectors]={3,8,10};
        // Vary the timing of the first shop and the three middle forks.
        // Market eight and the final haven are reliable places to plan around.
        // Each middle sea and deep sea cycles all three elite opponents.
        constexpr int shoals[Sectors][8]={
            {1,2,4,Puffer,Jelly,1,2,4},
            {1,2,4,5,6,7,Puffer,Jelly},
            {1,4,5,6,7,Puffer,Jelly,5}
        };
        for(int sea=0;sea<Sectors;++sea) {
            int order[Leg-1]={0,1,2,3,4,5,6,7,8};
            auto exchange=[](int& a,int& b){int tmp=a;a=b;b=tmp;};
            if(rand(2))exchange(order[2],order[3]);
            for(int k=6;k>4;--k)exchange(order[k],order[4+rand(k-3)]);
            // Split the storm and wreck among different kinds of passage.
            const bool earlyStorm=sea && rand(2);
            const bool crossing=rand(2);
            int elitePool[3]={9,Boxer,GhostShip};
            if(!sea){elitePool[0]=5;elitePool[1]=7;}
            const int rank=sea?3:2;
            const int first=rand(rank),stride=sea && rand(2)?2:1;
            int elite=0;
            for(int stop=0;stop<Leg;++stop) {
                const int d=sea*Leg+stop;
                choice[d]=0;
                if(stop==Leg-1) {
                    for(int j=0;j<Lanes;++j) {
                        route[d][j]=sea==Sectors-1?Finale:Gate;
                        lineup[d][j]=bosses[sea];
                    }
                    continue;
                }
                const int pattern=order[stop];
                int hunt=d?shoals[sea][rand(8)]:0;
                int escort=rand(8);
                while(shoals[sea][escort]==hunt)escort=(escort+1)%8;
                for(int j=0;j<Lanes;++j) {
                    Node n=forks[pattern][j];
                    if(earlyStorm && pattern==1 && n==Wreck)n=Squall;
                    else if(earlyStorm && pattern==5 && n==Squall)n=Wreck;
                    if(crossing && pattern==4 && n==Wreck)n=Beacon;
                    else if(crossing && pattern==8 && n==Beacon)n=Wreck;
                    route[d][j]=n;
                    lineup[d][j]=n==Elite?elitePool[(first+stride*elite++)%rank]:
                                  n==Escort?shoals[sea][escort]:hunt;
                }
                if(d)for(int j=Lanes-1;j>0;--j) {
                    int k=rand(j+1);
                    exchange(route[d][k],route[d][j]);
                    exchange(lineup[d][k],lineup[d][j]);
                }
            }
        }
    }
    rng=play;
}
void Run::begin(uint32_t key,int who,const Meta& meta,int difficulty,int provision,unsigned rules,unsigned orders) {
    *this=Run{};
    magic=rules;
    if(anchorRules())detail.edition=artRules()?ArtEdition:convoyRules()?ConvoyEdition:taskRules()?TaskEdition:heirloomRules()?RouteEdition:AnchorEdition;
    seed=rng=key?key:1;
    captain=limit(who,0,2);
    if(artRules() && meta.knowsArt(captain,meta.forms[captain]))form=meta.forms[captain];
    hard=limit(difficulty,Calm,meta.lastTide());
    for(int i=0;i<3;++i)tier[i]=meta.level[i];
    mastery=meta.mastery[captain];
    if(navRules())course=meta.selected[captain];
    beacon=meta.beacon;
    if(meta.station && provision>=AdvancePay && provision<=meta.station+1)supply=provision;
    if(heirloomRules() && meta.canCarry(captain,packRelic(provision))) {
        supply=provision;
        add(heirloom());
        log.provision(1);
    }
    if(trialRules()) {
        if(meta.wins && !(orders&~TrialMask))trials=orders;
        for(int i=0;i<Buildings;++i)portLevel+=meta.rank(i);
        refit=(meta.refits&trialBit(supply-1))!=0;
    }
    hp=maxhp=meta.opening().hull;
    redrafts=tier[1];
    gold=departureGold(tier[2],supply==AdvancePay && !refit);
    if(trialRules() && supply==AdvancePay && !refit)log.provision(AdvanceGold);
    resetChoices(*this);
    plan(0);
    stage=Chart;
    scout();
}
void Run::enter(int side) {
    if(stage!=Chart || unsigned(side)>=unsigned(lanes()))return;
    choice[day]=side;
    resetChoices(*this);
    switch(node()) {
    case Hunt:case Escort:case Elite:case Gate:case Finale:encounter();break;
    case Market:stage=Trade;offer();break;
    case Wreck:stage=Salvage;offer();break;
    case Squall:stage=Storm;offer();break;
    case Haven:stage=Dock;break;
    case Beacon:stage=SignalTower;break;
    }
}
void Run::encounter() {
    practiced=0;
    resetMana();
    mana=openingMana();
    wounded=0;
    if(trialRules())log.provision(flask());
    stage=Fight;
    if(heirloomRules() && atGate()) {
        bosses.hull[sector()]=uint8_t(hp);
        bosses.limit[sector()]=uint8_t(maxhp);
    }
    enemy=lineup[day][choice[day]];
    round=mixed=triggers=heldShot=sighted=bank=recoverable=interrupted=raging=0;
    if(!classic)triggers|=ReefRules|TideRules;
    if(!classic && manaRules() && hard==High)triggers|=HighRules;
    if(dark() && sector()>0 && (node()==Elite || atGate()))triggers|=BlackRules;
    // Use this marker only on the rivals that gained new counterplay.
    // A pre-update battle keeps its saved intent until the next encounter.
    if(!classic && (enemy==1 || enemy==2 || enemy==6 || enemy==9 || enemy==4 || enemy==7 || enemy==GhostShip))triggers|=RivalSkills;
    shuffle=1+has(Compass)+(!navRules() && !day && supply==FreshDeck)+prepared;
    life=maxLife=encounterLife(choice[day]);
    layout(!day && !hard && enemy==0);
    if(challenge(DoubleCrab))secondCrab();
}
void Run::arrive() {
    if(stage==Camp)return;
    practiced=0;
    resetMana();
    if(manaRules())gold=lo(9999,gold+PortGold);
    stage=Camp;
    resetChoices(*this);
    rest=NotRested;
    spent=0;tuned=-1;
    if(!navRules() && sector()==0 && supply==RepairKit)hp=lo(maxhp,hp+5);
    offer();
}
bool Run::canRest(int kind) const {
    if(stage!=Camp || rest!=NotRested)return false;
    return kind==Repairs?hp<maxhp:kind==Improve || kind==Provisions;
}
bool Run::relax(int kind,int target) {
    if(!canRest(kind) || (manaRules() && kind==Improve && target==Coin && coinBoost()>=ExtraCap))return false;
    if(kind==Repairs)hp=lo(maxhp,hp+12);
    else if(kind==Improve && unsigned(target)<Colors) {
        hp=lo(maxhp,hp+5);
        ++upgrades[target];tuned=target;
    }else if(kind==Provisions) {
        gold+=6;
        ++redrafts;
    }else return false;
    rest=kind;
    return true;
}
bool Run::sail(Meta& meta) {
    if(stage!=Camp)return false;
    prepared=0; // Legacy saves may still carry one already paid opening shield.
    advance(meta);
    return true;
}
void Run::advance(Meta& meta) {
    if(day+1>=stops()){finish(meta,true);return;}
    if(stage!=Camp && atGate()){arrive();return;}
    if(stage==Camp) {
        magic&=~SeekUsed;
        buoySpent=0;
        credited=0;
    }
    ++day;
    stage=Chart;
    resetChoices(*this);
    scout();
}
void Run::finish(Meta& meta,bool success) {
    if(stage==End || stage==Idle)return;
    if(trialRules()) {
        if(meta.past.total()<CareerLimit-LogLimit)meta.past.add(meta.log[LogLimit-1]);
        for(int j=LogLimit-1;j>0;--j)meta.log[j]=meta.log[j-1];
        meta.log[0]=record(success?Cleared:hp?Retreated:Sunk);
    }
    stage=End;
    taskWitness=0;
    practiced=0;
    resetMana();
    triggers&=~(BlackRules|TideRules|HighRules);
    win=success;
    converted=(win || !hp)?gold/10:0;
    payout=stars+(success?5+tideBonus(hard):0)+converted;
    meta.light=lo(meta.light+payout,999999);
    meta.voyages=lo(meta.voyages+1,999999);
    if(win) {
        meta.wins=lo(meta.wins+1,999999);
        const unsigned badge=1u<<(captain+3*hard);
        meta.flags|=badge;
        for(int i=0;i<TrialCount;++i)if(trials&trialBit(i))meta.seals[i]|=badge;
        if(trials==TrialMask)meta.grand|=badge;
    }
    meta.best=hi(meta.best,longest);
    meta.lastCaptain=captain;
}
bool Run::canPick(int n) const {
    if(unsigned(n)>=3)return false;
    switch(stage) {
    case Prize:return offers[n]>=0 || !classic;
    case SignalTower:return n==2 || kit!=n+1;
    case Salvage:return n==0?hp>4 && (offers[0]>=0 || !classic):n==1 || hp<maxhp;
    case Storm:return n!=0 || (hp>7 && (offers[0]>=0 || !classic));
    case Dock:return n!=0 || hp<maxhp;
    case Trade:return n==0;
    default:return false;
    }
}
bool Run::pick(int n,Meta& meta) {
    if(!canPick(n))return false;
    switch(stage) {
    case Prize:
        if(taskRules() && claimedFirst())tasks.notePrize(n);
        switch(supplyCard(n)) {
        case SupplyCard::Item:add(offers[n]);break;
        case SupplyCard::Pay:gold+=claimedFirst()?3:6;break;
        case SupplyCard::Planks:gold+=2;hp=lo(maxhp,hp+5);break;
        case SupplyCard::Draft:++redrafts;gold+=2;break;
        case SupplyCard::Powder:if(!storesCargo())kit=PowderKit;break;
        case SupplyCard::Shields:if(!storesCargo())kit=ShieldKit;break;
        }
        break;
    case SignalTower:
        if(n==2)gold+=5;
        else kit=n+1;
        break;
    case Salvage:
        if(n==0){hp-=4;if(offers[0]<0)stars+=2;else add(offers[0]);}
        else if(n==1)gold+=8;
        else hp=lo(maxhp,hp+7);
        break;
    case Storm:
        if(n==0){hp-=7;if(offers[0]<0)stars+=3;else add(offers[0]);}
        else if(n==1)++upgrades[Shot];
        else {if(!heirloomRules())gold+=3;++upgrades[Ward];}
        break;
    // The dock and the traveling merchant are distinct from inter-sector ports.
    case Dock:
        if(n==0)hp=lo(maxhp,hp+15);
        else if(n==1){hp=lo(maxhp,hp+6);++upgrades[Fix];}
        else {gold+=4;if(!manaRules() || coinBoost()<ExtraCap)++upgrades[Coin];}
        break;
    case Trade:break;
    default:return false;
    }
    advance(meta);
    return true;
}
} // namespace mh
