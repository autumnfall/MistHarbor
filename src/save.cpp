#include "harbor.hpp"

namespace mh {
namespace {
constexpr uint32_t Tag=0x31484d53,Format=3,BlackFormat=4,DeepFormat=5,ManaFormat=6,NavFormat=7,TrialFormat=8,JournalFormat=9,FolioFormat=10,TaskFormat=11,CareerFormat=12,ArtFormat=13;
// Keep v1-v3 imports and all ordinary campaigns byte-compatible. Mark new
// states old builds cannot understand (a third difficulty or its medals).
bool needsBlackFormat(const Game& g) {
    return g.run.dark() || (g.meta.flags & (7<<6));
}
struct Header {uint32_t tag,format,bytes,sum;};
constexpr size_t OldMeta=40,OldRun=548,V2Meta=60,V2Run=676;
constexpr size_t LegacyAudio=V2Meta+offsetof(Run,history),LegacyBytes=LegacyAudio+4;
constexpr size_t DeepAudio=V2Meta+offsetof(Run,magic),DeepBytes=DeepAudio+4;
constexpr size_t ManaBytes=V2Meta+offsetof(Run,course)+4;
constexpr size_t NavRun=offsetof(Run,trials),MoreMeta=offsetof(Meta,seals)-V2Meta;
constexpr size_t NavBytes=V2Meta+NavRun+MoreMeta+4;
// V9 keeps the harbor and voyage prefix at their previous offsets. The
// chart, lane choices and opponent ids only contain small nonnegative enums.
// Use one byte on disk for those values. All other fields retain their widths.
// This leaves space for sixteen reports inside the original 2 KiB slot.
constexpr size_t TrialRun=offsetof(Run,detail)-NavRun;
constexpr size_t TrialPrefix=offsetof(Meta,log)-offsetof(Meta,seals);
constexpr size_t TrialRow=offsetof(VoyageRecord,detail);
constexpr size_t TrialMeta=TrialPrefix+OldLogLimit*TrialRow;
constexpr size_t TrialBytes=NavBytes+TrialRun+TrialMeta;
constexpr size_t ChartSize=Stops*(2*Lanes+1);
constexpr size_t StartChart=V2Meta+offsetof(Run,route);
constexpr size_t RunBody=offsetof(Run,lineup)-offsetof(Run,offers);
constexpr size_t RunTail=offsetof(Run,stamps)-offsetof(Run,promised);
constexpr size_t AfterRun=StartChart+RunBody+RunTail+ChartSize;
constexpr size_t JournalPrefix=offsetof(Meta,log)-V2Meta;
constexpr size_t JournalRow=offsetof(VoyageRecord,bosses);
constexpr size_t JournalTail=JournalPrefix+LogLimit*JournalRow;
constexpr size_t JournalBytes=AfterRun+JournalTail+2+4;
// The v10 chart still uses separate lane and opponent bytes. Only the
// board changes. Its validated tile type and crab HP each fit in a byte.
// Saving 216 bytes here leaves room for all seventeen boss records.
constexpr size_t ToBoard=offsetof(Run,board)-offsetof(Run,offers);
constexpr size_t FromBoard=offsetof(Run,lineup)-offsetof(Run,unique);
constexpr size_t BoardSavings=(sizeof(Tile)-2)*Cells;
constexpr size_t FolioMeta=offsetof(Meta,honors)-offsetof(Meta,relicWins);
constexpr size_t FolioRow=offsetof(VoyageRecord,tasks);
constexpr size_t FolioBytes=JournalBytes-BoardSavings+FolioMeta+4+(LogLimit+1)*sizeof(BossLog);
// The new extension starts immediately before audio. Keep the v10 prefix
// and its fixed 72-byte rows so mixed histories need no reinterpretation.
constexpr size_t TaskBytes=FolioBytes+8+(1+LogLimit)*sizeof(TaskLog);
// v12 puts one location and one foe in a single byte. Those ids are
// bounded enums. Three little-endian bytes hold every lifetime counter.
constexpr size_t ChartSavings=Stops*Lanes;
constexpr size_t CareerStart=TaskBytes-4-ChartSavings;
constexpr size_t CareerBytes=CareerStart+TideCount*3*3*3+4;
// v13 keeps the packed chart, the career totals and every earlier
// offset intact. Store the unlock mask, three preferences, the current
// slot and sixteen 2-bit journal slots immediately before audio.
constexpr size_t ArtStart=CareerBytes-4;
constexpr size_t ArtBytes=CareerBytes+5+LogLimit/4;
static_assert(ArtBytes==2024 && LogLimit%4==0 && SpellForms==3,"v13 skill slots");
static_assert(NodeCount<=16 && FoeCount<=16 && CareerLimit<(1<<24),"v12 packing limits");
static_assert(CareerBytes==2015 && sizeof(CareerStats)==108,"v12 career totals");
static_assert(TaskBytes==2024 && sizeof(TaskLog)==4 && offsetof(VoyageRecord,form)==76,"v11 wire extension");
static_assert(LegacyBytes==1448 && DeepBytes==1456 && ManaBytes==1464,"v3-v6 checkpoint layout");
static_assert(offsetof(Meta,mastery)==OldMeta && offsetof(Meta,learned)==V2Meta,"legacy meta changed");
static_assert(NavBytes==1532 && NavRun==1416 && MoreMeta==52,"v7 checkpoint layout");
static_assert(sizeof(BattleTotals)==20 && TrialRow==52 && OldLogLimit==8,"v8 report layout");
static_assert(TrialBytes==2016 && TrialRun==44 && TrialMeta==440,"v8 checkpoint layout");
static_assert(sizeof(VoyageDetails)==12 && JournalRow==64 && LogLimit==16,"v9 reports");
static_assert(offsetof(Run,offers)==offsetof(Run,route)+4*Stops*(Lanes+1) &&
    offsetof(Run,promised)==offsetof(Run,lineup)+4*Stops*Lanes,"chart layout");
static_assert(JournalBytes==2008 && FolioMeta==16 && FolioBytes==1948,"v9 and v10 checkpoint layouts");
static_assert(ToBoard+Cells*sizeof(Tile)+FromBoard==RunBody && sizeof(BossLog)==8 &&
    FolioRow==72 && offsetof(Run,bosses)+8==offsetof(Run,tasks),"v10 field order");
constexpr size_t OldHarbor=offsetof(Meta,past)-LogLimit*(sizeof(VoyageRecord)-offsetof(VoyageRecord,form));
static_assert(TaskBytes==OldHarbor+offsetof(Run,form)+4-ChartSize*3-BoardSavings+2,"v11 keeps one live task witness");
static_assert(offsetof(Run,route)==68 && offsetof(Run,unique)-offsetof(Run,offers)==372 &&
    offsetof(Run,lineup)-offsetof(Run,unique)==24 && offsetof(Run,classic)-offsetof(Run,promised)==68,
    "legacy run fields changed");
static_assert(sizeof(int)==4 && sizeof(Tile)==8 && sizeof(Header)==16,"Expected 32-bit fields");
static_assert(sizeof(Header)+ArtBytes<=SaveSize && sizeof(Header)+CareerBytes<=SaveSize && sizeof(Header)+TaskBytes<=SaveSize && sizeof(Header)+TrialBytes<=SaveSize,"Save capacity exceeded");

void copy(void* d,const void* s,size_t n) {
    auto to=static_cast<unsigned char*>(d);
    auto from=static_cast<const unsigned char*>(s);
    for(size_t i=0;i<n;i++)to[i]=from[i];
}
void saveJournal(const Game& g,unsigned char* payload,bool compact,bool packed) {
    const auto& r=g.run;
    copy(payload,&g.meta,V2Meta);
    copy(payload+V2Meta,&r,offsetof(Run,route));
    auto p=payload+StartChart;
    for(int d=0;d<Stops;++d)for(int j=0;j<Lanes;++j)
        *p++=uint8_t(r.route[d][j] | (packed?r.lineup[d][j]<<4:0));
    for(int n:r.choice)*p++=uint8_t(n);
    if(compact) {
        copy(p,r.offers,ToBoard);p+=ToBoard;
        for(auto tile:r.board){*p++=uint8_t(tile.type);*p++=uint8_t(tile.hp);}
        copy(p,&r.unique,FromBoard);p+=FromBoard;
    }else{copy(p,r.offers,RunBody);p+=RunBody;}
    if(!packed)for(auto& row:r.lineup)for(int n:row)*p++=uint8_t(n);
    copy(p,&r.promised,RunTail);p+=RunTail;
    copy(p,&g.meta.learned,JournalPrefix);p+=JournalPrefix;
    const size_t stride=compact?FolioRow:JournalRow;
    for(const auto& row:g.meta.log){copy(p,&row,stride);p+=stride;}
    p[0]=p[1]=0;p+=2;
    if(compact) {
        copy(p,&g.meta.relicWins,FolioMeta);p+=FolioMeta;
        copy(p,&r.stamps,4);p+=4;
        copy(p,&r.bosses,sizeof(BossLog));
    }
}
bool loadJournal(Game& g,const unsigned char* payload,bool compact,bool packed) {
    auto& r=g.run;
    copy(&g.meta,payload,V2Meta);
    copy(&r,payload+V2Meta,offsetof(Run,route));
    auto p=payload+StartChart;
    for(int d=0;d<Stops;++d)for(int j=0;j<Lanes;++j) {
        int n=*p++;
        if(packed) {
            if((n>>4)>=FoeCount)return false;
            r.lineup[d][j]=n>>4;
            n&=15;
        }
        if(n>=NodeCount)return false;
        r.route[d][j]=n;
    }
    for(int& n:r.choice) {
        n=*p++;
        if(n>=Lanes)return false;
    }
    if(compact) {
        copy(r.offers,p,ToBoard);p+=ToBoard;
        for(auto& tile:r.board) {
            if(*p>Crab)return false;
            tile.type=Piece(*p++);tile.hp=*p++;
        }
        copy(&r.unique,p,FromBoard);p+=FromBoard;
    }else{copy(r.offers,p,RunBody);p+=RunBody;}
    if(!packed)for(auto& row:r.lineup)for(int& n:row) {
        n=*p++;
        if(n>=FoeCount)return false;
    }
    copy(&r.promised,p,RunTail);p+=RunTail;
    copy(&g.meta.learned,p,JournalPrefix);p+=JournalPrefix;
    const size_t stride=compact?FolioRow:JournalRow;
    for(auto& row:g.meta.log){copy(&row,p,stride);p+=stride;}
    if(p[0] || p[1])return false;
    p+=2;
    if(compact) {
        copy(&g.meta.relicWins,p,FolioMeta);p+=FolioMeta;
        copy(&r.stamps,p,4);p+=4;
        copy(&r.bosses,p,sizeof(BossLog));
    }
    return true;
}
void saveTasks(const Game& g,unsigned char* p) {
    copy(p,&g.meta.honors,4);p+=4;
    copy(p,&g.run.tasks,sizeof(TaskLog));p+=sizeof(TaskLog);
    copy(p,&g.run.taskWitness,4);p+=4;
    for(const auto& r:g.meta.log){copy(p,&r.tasks,sizeof(TaskLog));p+=sizeof(TaskLog);}
}
void loadTasks(Game& g,const unsigned char* p) {
    copy(&g.meta.honors,p,4);p+=4;
    copy(&g.run.tasks,p,sizeof(TaskLog));p+=sizeof(TaskLog);
    copy(&g.run.taskWitness,p,4);p+=4;
    for(auto& r:g.meta.log){copy(&r.tasks,p,sizeof(TaskLog));p+=sizeof(TaskLog);}
}
void saveCareer(const CareerStats& past,unsigned char* p) {
    for(const auto& tide:past.cells)for(const auto& hero:tide) {
        auto put=[&](int n){*p++=uint8_t(n);*p++=uint8_t(n>>8);*p++=uint8_t(n>>16);};
        put(hero.wins);put(hero.sunk);put(hero.retired);
    }
}
void loadCareer(CareerStats& past,const unsigned char* p) {
    auto get=[&](){int n=p[0]|(p[1]<<8)|(p[2]<<16);p+=3;return n;};
    for(auto& tide:past.cells)for(auto& hero:tide) {
        hero.wins=get();hero.sunk=get();hero.retired=get();
    }
}
void saveArts(const Game& g,unsigned char* p) {
    *p++=g.meta.trained;
    for(auto slot:g.meta.forms)*p++=slot;
    *p++=uint8_t(g.run.form);
    for(int i=0;i<LogLimit;i+=4) {
        unsigned slots=0;
        for(int j=0;j<4;++j)slots|=g.meta.log[i+j].form<<(2*j);
        *p++=uint8_t(slots);
    }
}
void loadArts(Game& g,const unsigned char* p) {
    g.meta.trained=*p++;
    for(auto& slot:g.meta.forms)slot=*p++;
    g.run.form=*p++;
    for(int i=0;i<LogLimit;++i)g.meta.log[i].form=(p[i/4]>>(2*(i%4)))&3;
}
bool awardsValid(const Meta& m,const TaskLog& tasks,int hero) {
    for(int i=0;i<Sectors;++i) {
        const int id=tasks.id(i);
        if(!id)continue;
        const int history=m.sealsFor(hero,id);
        if(!m.beacon || (tasks.done(i) && !(history&(1<<i))))return false;
        if(tasks.paid(i) && !(history&~(tasks.fresh(i)?1<<i:0)))return false;
    }
    return true;
}
// The in-memory record now has a larger stride than a v8 record. A v8
// checkpoint is always re-emitted with exactly its original eight prefixes.
void saveTrials(const Game& g,unsigned char* p) {
    copy(p,&g.run.trials,TrialRun);p+=TrialRun;
    copy(p,&g.meta.seals,TrialPrefix);p+=TrialPrefix;
    for(int i=0;i<OldLogLimit;++i,p+=TrialRow)copy(p,&g.meta.log[i],TrialRow);
}
void loadTrials(Game& g,const unsigned char* p) {
    copy(&g.run.trials,p,TrialRun);p+=TrialRun;
    copy(&g.meta.seals,p,TrialPrefix);p+=TrialPrefix;
    for(int i=0;i<OldLogLimit;++i,p+=TrialRow)copy(&g.meta.log[i],p,TrialRow);
}
uint32_t digest(const void* source,size_t bytes) {
    uint32_t h=2166136261u;
    auto data=static_cast<const unsigned char*>(source);
    for(size_t i=0;i<bytes;i++)h=(h^data[i])*16777619u;
    return h;
}
bool ownedBy(int item,int captain) {
    return item>=-1 && item<ItemCount && (!isPersonal(item) || (item-CommonCount)/PerCaptain==captain);
}
// v1 and v2 used two lanes x nine stops and one opponent per stop. Keep
// in-flight saves on that route until settlement. Never alias an old record
// to the larger v3 object, including on machines which require aligned loads.
bool migrate(Game& next,const unsigned char* src,bool v1) {
    const size_t metaSize=v1?OldMeta:V2Meta;
    copy(&next.meta,src,metaSize);
    src+=metaSize;
    auto& r=next.run;
    r.classic=1;
    copy(&r,src,68);
    for(int j=0;j<OldStops;++j) {
        copy(r.route[j],src+68+j*8,8);
        if(!v1)for(int& foe:r.lineup[j])copy(&foe,src+572+j*4,4);
    }
    copy(r.choice,src+140,36);
    copy(r.offers,src+176,372);
    if(!v1) {
        copy(&r.unique,src+548,24);
        copy(&r.promised,src+608,68);
        return unsigned(r.stage)<=Camp;
    }
    if(unsigned(r.stage)>End || !check(next))return false;
    if(r.stage==Idle || r.stage==End)return true;
    // An existing fight, reward, shipyard or merchant remains playable as saved.
    // Only unexplored stops are planned afresh. Never settle a previous run twice.
    r.plan(r.day+(r.stage!=Chart));
    if(r.stage==Fight)r.mixed=r.shuffle<1+r.has(Compass);
    if(r.stage==Trade || r.stage==Prize) {
        for(int item:r.offers) {
            if(item>=CommonCount)return false;
            if(item>=0)r.seen|=uint32_t(1)<<item;
        }
    }
    return true;
}
}

bool check(const Game& g) {
    if(unsigned(g.audio)>3)return false;
    const auto& m=g.meta;
    const auto& r=g.run;
    for(int i=0;i<Buildings;++i)if(unsigned(m.rank(i))>2)return false;
    if(unsigned(m.voyages)>999999 || unsigned(m.wins)>unsigned(m.voyages) ||
       unsigned(m.light)>999999 || unsigned(m.best)>Cells || unsigned(m.flags)>BadgeMask ||
       unsigned(m.lastCaptain)>2 || unsigned(m.tutorials)>3)return false;
    if((m.flags & (7<<6)) && !m.blackTide())return false;
    if(m.trained>>6)return false;
    for(int i=0;i<3;++i) {
        if(!m.knowsArt(i,m.forms[i]))return false;
        if((m.trained&(3u<<(2*i))) && m.mastery[i]!=2)return false;
    }
    if(m.learned>>Studies || (m.honors&~HarborHonors) || (m.honors && !m.beacon))return false;
    if((m.registered()&~RelicMask) || (m.heirlooms&~m.qualified()) || (m.heirlooms && !m.station))return false;
    for(int id=CommonCount;id<DeepStart;++id)
        if(m.bound(id) && !m.canCarry((id-CommonCount)/PerCaptain,id))return false;
    for(int i=0;i<LogLimit;++i) {
        const auto& row=m.log[i];
        if(!row.valid() || (row.seed && (i>=m.voyages || (i && !m.log[i-1].seed))))return false;
        if(!m.knowsArt(row.captain,row.form) || !awardsValid(m,row.tasks,row.captain))return false;
        if(row.pack>=FirstHeirloom && !m.canCarry(row.captain,packRelic(row.pack)))return false;
    }
    if(!m.validCareer() || r.convoyRules()!=(r.detail.edition>=ConvoyEdition))return false;
    if(r.artRules()!=(r.detail.edition==ArtEdition) || !m.knowsArt(r.captain,r.form) ||
        (r.form && (!r.artRules() || r.mastery!=2)))return false;
    if(!r.detail.valid(r.turns,r.longest) || bool(r.detail.edition)!=r.anchorRules() || (r.anchorRules() && !r.trialRules()))return false;
    if(unsigned(r.day)>=Stops || !r.bosses.valid(r.detail.edition,r.hard,r.day+1,r.turns,r.detail.anchors+r.detail.surges))return false;
    if(r.taskRules()!=(r.detail.edition>=TaskEdition) || r.heirloomRules()!=bool(r.detail.edition>=RouteEdition) || (r.heirloomRules() && !r.anchorRules()) ||
       (r.stamps && !r.heirloomRules()) || (r.stamps&~RelicMask) || unsigned(r.captain)>=3)return false;
    if(!r.tasks.valid(r.detail.edition,r.day+1,r.fights,r.heirloom()>=0,r.unique,r.log.paid) || !awardsValid(m,r.tasks,r.captain))return false;
    if(r.taskWitness && (r.taskWitness!=1 || r.stage!=Fight || r.round<=0 || r.atGate() || r.task()<ShellTask || r.tasks.ready(r.sector())))return false;
    if(r.taskRules()) {
        if(!r.beacon && (r.tasks.sea[0] || r.tasks.sea[1] || r.tasks.sea[2]))return false;
        const int sea=r.day/Leg;
        if(r.tasks.progress(sea)>r.day%Leg+int(r.stage==Prize || r.stage==End))return false;
        if(r.tasks.done(sea) && (r.stage!=Prize && r.stage!=Camp && r.stage!=End))return false;
        if(r.tasks.done(sea) && (!r.hp || (sea==Sectors-1 && !r.win)))return false;
        if(r.tasks.completed()*TaskPay>r.stars)return false;
    }
    if(r.heirloom()>=0 && (!r.heirloomRules() || !m.canCarry(r.captain,r.heirloom()) ||
       !r.has(r.heirloom()) || r.log.benefit!=1))return false;
    for(int sea=0;sea<Sectors;++sea) {
        const unsigned earned=(r.stamps>>(PerCaptain*sea))&CaptainMask;
        if((earned<<(r.captain*PerCaptain))&~(m.relicWins[sea]&r.unique))return false;
    }
    if(r.anchorRules() || m.extendedJournal()) {
        // The compact format validates the entire chart, including idle rows.
        for(int i=0;i<Stops;++i) {
            if(unsigned(r.choice[i])>=Lanes)return false;
            for(int j=0;j<Lanes;++j)
                if(unsigned(r.route[i][j])>=NodeCount || unsigned(r.lineup[i][j])>=FoeCount)return false;
        }
    }
    if(unsigned(r.portLevel)>2*Buildings || unsigned(r.wounded)>1 || r.log.perfect>r.fights ||
       (!r.trialRules() && (r.portLevel || r.wounded || r.log.wounds() || r.log.perfect || r.log.paid ||
           r.log.casts[0] || r.log.casts[1] || r.log.casts[2] || r.log.lessons || r.log.benefit)))return false;
    for(int i=0;i<Sectors;++i)if(r.log.boss[i]>r.log.loss[i])return false;
    if((m.plans&~TrialMask) || (m.refits&~m.plans) || (m.hasTrials() && !m.wins))return false;
    for(int i=0;i<TrialCount;++i) {
        if((m.seals[i]&~unsigned(m.flags)) || (m.grand&~m.seals[i]))return false;
        if((m.plans&trialBit(i)) && (!m.seals[i] || !m.station || i>m.station))return false;
    }
    if((r.trials&~TrialMask) || (r.trials && !m.wins) || (r.trialRules() && !r.navRules()) ||
       (!r.trialRules() && (r.trials || r.refit || r.lastColor || r.sparesUsed)) ||
       unsigned(r.refit)>1 || unsigned(r.lastColor)>Colors || unsigned(r.sparesUsed)>1 ||
       (r.refit && (r.supply<AdvancePay || r.supply>RepairKit ||
           !(m.plans&trialBit(r.supply-1)) || r.buoySpent)) ||
       (bool(r.lastColor)!=(r.stage==Fight && r.challenge(Headwind) && r.round>0)) ||
       (r.sparesUsed && (r.stage!=Fight || r.round<=0 || !r.refit || r.supply!=RepairKit)))return false;
    for(int id=0;id<Studies;++id) {
        if(unsigned(m.marks[id])>unsigned(syllabus[id].marks))return false;
        if(m.knows(id) && m.marks[id]!=syllabus[id].marks)return false;
    }
    for(int i=0;i<3;++i)if(unsigned(m.selected[i])>Courses ||
        (m.selected[i] && !m.knows(classId(i,m.selected[i]-1))))return false;
    if(unsigned(r.course)>Courses || unsigned(r.buoySpent)>unsigned(r.buoyCapacity()) ||
       (r.practiced|r.credited)>>Courses || (r.practiced && r.stage!=Fight) ||
       (r.buoySpent && r.supply!=RepairKit) || (r.navRules() && !r.linkRules()) ||
       (!r.navRules() && (r.course || r.buoySpent || r.practiced || r.credited)) ||
       (r.course && (unsigned(r.captain)>2 || !m.knows(r.activeCourse()))))return false;
    if(r.dark() && (r.classic || !m.blackTide()))return false;
    if(unsigned(r.mana)>ManaCap || (r.magic&~MagicMask) ||
       (!r.manaRules() && (r.magic || r.mana)) ||
       (r.manaRules() && (r.classic || r.stage==Idle)) ||
       (r.stage!=Fight && (r.mana || (r.magic&~VoyageFlags))) ||
       (!r.linkRules() && (r.magic&(SeekUsed|BoardUsed|LinkCounters))) ||
       (r.linkRules() && (r.magic&(PurserUsed|PearlUsed|DiverUsed))) ||
       ((r.magic&SeekUsed) && !r.has(Lucky)) || ((r.magic&BoardUsed) && !r.has(Boarding)) ||
       (r.pearls() && (!r.has(Pearl) || r.pearls()>2)) ||
       (r.dives() && (!r.has(Diver) || r.dives()>2)) || (r.ammo() && !r.has(Smelter)) ||
       ((r.magic&FiredOnce) && (!r.gateCargo(2) || !r.round)) ||
       (r.reliefTier() && (r.art()!=Relief || r.round<=0)) ||
       ((r.magic&PrizeShot) && r.art()!=Seize) ||
       ((r.magic&PurserUsed) && !r.has(Purser)) || ((r.magic&PearlUsed) && !r.has(Pearl)) ||
       ((r.magic&DiverUsed) && !r.has(Diver)) || ((r.magic&ScarabUsed) && !r.has(Scarab)) ||
       ((r.magic&ChartUsed) && !r.has(Cartographer)) || ((r.magic&WritUsed) && !r.has(Bounty)) ||
       ((r.magic&TuneUsed) && !r.upgrades[Coin]) || ((r.magic&RefundUsed) && !r.has(Invoice)))return false;
    if(r.stage==Idle)return true;
    const unsigned foeLimit=r.classic?unsigned(Puffer):unsigned(FoeCount);
    if(!r.seed||!r.rng||unsigned(r.classic)>1||unsigned(r.kit)>ShieldKit||unsigned(r.spentAtSea)>1||
       unsigned(r.stage)>SignalTower||unsigned(r.day)>=unsigned(r.stops())||unsigned(r.enemy)>=foeLimit||
       unsigned(r.captain)>2||unsigned(r.hard)>=TideCount||r.maxhp<32||r.maxhp>47||
       unsigned(r.hp)>unsigned(r.maxhp)||unsigned(r.gold)>20000||unsigned(r.stars)>100u+(r.heirloomRules()?PerCaptain*SetReward:0u)+(r.taskRules()?TaskPay*Sectors:0u)||
       unsigned(r.turns)>1000000||unsigned(r.round)>1000000||unsigned(r.slain)>2000000||
       unsigned(r.combos)>2000000||unsigned(r.bestDamage)>10000||unsigned(r.win)>1||
       unsigned(r.longest)>Cells||unsigned(r.payout)>2200||unsigned(r.redrafts)>2*Stops+4||
       unsigned(r.marketRoll)>1||unsigned(r.shuffle)>4||unsigned(r.mixed)>1||
       unsigned(r.fights)>Stops||unsigned(r.aid)>1)return false;
    const uint32_t mask=(uint32_t(63)<<(r.captain*PerCaptain))|deepMask;
    if((r.history[1]&~mask) || (r.classic && r.extended()) ||
       ((r.unique|r.seenUnique|r.history[1])&deepMask && r.day<2*Leg) ||
       r.recent()>=Colors || r.earlier()>=Colors || (r.recent()<0 && r.earlier()>=0) ||
       ((r.triggers&ColorHistory) && !r.has(Engineer)) ||
       ((r.triggers&Reloading) && !r.has(Calibrator)) ||
       ((r.triggers&ShellStored) && !r.has(Keeper)) ||
       ((r.triggers&HelmSpent) && !r.has(Helm)) ||
       ((r.triggers&GlassSpent) && !r.has(Hourglass)) || isDeep(r.promised))return false;
    if(((r.unique|r.seenUnique)&~mask) || unsigned(r.mastery)>2 || unsigned(r.beacon)>2 ||
       (unsigned(r.supply)>RepairKit && r.heirloom()<0) || unsigned(r.rest)>Provisions || r.tuned < -1 || r.tuned>=Colors ||
       unsigned(r.spent)>40 || unsigned(r.lightRoll)>1 || unsigned(r.lightSpent)>Stops ||
       unsigned(r.converted)>2000 || unsigned(r.insured)>1 || unsigned(r.triggers)>(127|LeadMask|NextTurn|DeepTriggers) ||
       r.lastLead()>=Colors || (r.lastLead()>=0 && r.enemy!=Boxer) ||
       unsigned(r.heldShot)>6 || unsigned(r.sighted)>1 || unsigned(r.bank)>6 ||
       unsigned(r.prepared)>1 || unsigned(r.recoverable)>3 || unsigned(r.interrupted)>1 ||
       unsigned(r.raging)>1 || !ownedBy(r.promised,r.captain) || r.rescue < -1 || r.rescue>=CrewCount)
        return false;
    uint32_t deepSeen=r.history[1]&deepMask;
    if(deepSeen) {
        for(int i=0;i<3;++i)deepSeen&=~(1u<<(r.reserveItem(i)-CommonCount));
        if(deepSeen)return false;
    }
    if(r.stage==Camp && (!r.atGate() || r.sector()>=Sectors-1))return false;
    if((r.rest==Improve)!=(r.tuned>=0))return false;
    for(int i:r.tier)if(unsigned(i)>2)return false;
    for(int i:r.upgrades)if(unsigned(i)>Stops)return false;
    for(int j=0;j<3;++j) {
        const int item=r.offers[j];
        if(!ownedBy(item,r.captain) || (isDeep(item) && !r.revealed(item)))return false;
        if(r.stage==Prize && r.classic && item<0)return false;
        if((r.stage==Prize || r.stage==Camp) && item>=0) {
            if(r.has(item))return false;
            for(int i=0;i<j;++i)if(item==r.offers[i])return false;
        }
    }
    for(int j=0;j<r.stops();++j) {
        const int width=r.classic?2:Lanes;
        if(unsigned(r.choice[j])>=unsigned(width))return false;
        for(int i=0;i<width;++i) {
            const int kind=r.route[j][i];
            if(unsigned(kind)>=unsigned(r.classic?int(Gate)+1:int(NodeCount)) ||
               unsigned(r.lineup[j][i])>=foeLimit || (j+1==r.stops())!=(kind==Finale))return false;
            if(!r.classic) {
                const bool gate=(j+1)%Leg==0;
                if(gate!=bossNode(kind))return false;
                if(gate) {
                    constexpr int bosses[Sectors]={3,8,10};
                    if(r.lineup[j][i]!=bosses[j/Leg] || r.choice[j])return false;
                }
                if(!gate)for(int k=0;k<i;++k)if(kind==r.route[j][k])return false;
            }
        }
    }
    if((r.triggers&TideRules) && (r.classic || r.stage!=Fight || !(r.triggers&ReefRules)))return false;
    if((r.triggers&HighRules) && (!r.risingTide() || !(r.triggers&TideRules)))return false;
    if((r.triggers&BlackRules) && (!r.dark() || !r.sector() || r.stage!=Fight ||
       (r.node()!=Elite && !r.atGate())))return false;
    const unsigned lifeCap=r.heirloomRules() && r.hard && r.enemy==10?r.nightRule().life:300;
    if(unsigned(r.maxLife)>lifeCap || unsigned(r.life)>unsigned(r.maxLife))return false;
    if(r.stage==Fight && (!r.hp||!r.life))return false;
    for(auto t:r.board)if(unsigned(t.type)>Crab || (t.type==Crab?(t.hp<1||t.hp>10):t.hp!=0))return false;
    return r.crabs()<=2;
}
bool encode(const Game& g,void* out,int size) {
    if(!out || size<SaveSize || !check(g))return false;
    const bool mana=g.run.manaRules(),deep=g.run.extended();
    const bool modern=g.run.trialRules() || g.meta.hasLogbook();
    const bool nav=modern || g.run.navRules() || g.meta.hasStudies();
    const bool journal=g.run.anchorRules() || g.meta.extendedJournal();
    const bool folio=g.run.heirloomRules() || g.meta.needsFolio();
    const bool tasks=g.run.taskRules() || g.meta.hasOrders();
    const bool packed=g.run.convoyRules() || g.meta.keepsCareer();
    const bool arts=g.run.artRules() || g.meta.hasArts();
    const uint32_t bytes=arts?ArtBytes:packed?CareerBytes:tasks?TaskBytes:folio?FolioBytes:journal?JournalBytes:modern?TrialBytes:nav?NavBytes:mana?ManaBytes:deep?DeepBytes:LegacyBytes;
    auto p=static_cast<unsigned char*>(out);
    auto payload=p+sizeof(Header);
    // The v7 wire layout keeps the original 60-byte harbor and all legacy
    // run offsets, followed by the run tail, new harbor fields and audio.
    if(journal)saveJournal(g,payload,folio,packed);
    else {
        copy(payload,&g.meta,V2Meta);
        copy(payload+V2Meta,&g.run,nav?NavRun:bytes-4-V2Meta);
        if(nav)copy(payload+V2Meta+NavRun,&g.meta.learned,MoreMeta);
        if(modern)saveTrials(g,payload+NavBytes-4);
    }
    if(tasks)saveTasks(g,payload+FolioBytes-4-(packed?ChartSavings:0));
    if(packed)saveCareer(g.meta.past,payload+CareerStart);
    if(arts)saveArts(g,payload+ArtStart);
    copy(payload+bytes-4,&g.audio,4);
    const Header h{Tag,arts?ArtFormat:packed?CareerFormat:tasks?TaskFormat:folio?FolioFormat:journal?JournalFormat:modern?TrialFormat:nav?NavFormat:mana?ManaFormat:deep?DeepFormat:needsBlackFormat(g)?BlackFormat:Format,bytes,digest(payload,bytes)};
    copy(p,&h,sizeof h);
    for(size_t i=sizeof h+bytes;i<SaveSize;++i)p[i]=0;
    return true;
}
bool decode(Game& g,const void* in,int size) {
    if(!in || size!=SaveSize)return false;
    Header h;
    copy(&h,in,sizeof h);
    auto p=static_cast<const unsigned char*>(in)+sizeof h;
    const bool v1=h.format==1 && h.bytes==OldMeta+OldRun;
    const bool v2=h.format==2 && h.bytes==V2Meta+V2Run;
    const bool legacy=(h.format==Format || h.format==BlackFormat) && h.bytes==LegacyBytes;
    const bool deep=h.format==DeepFormat && h.bytes==DeepBytes;
    const bool arts=h.format==ArtFormat && h.bytes==ArtBytes;
    const bool packed=arts || (h.format==CareerFormat && h.bytes==CareerBytes);
    const bool tasks=packed || (h.format==TaskFormat && h.bytes==TaskBytes);
    const bool folio=tasks || (h.format==FolioFormat && h.bytes==FolioBytes);
    const bool journal=folio || (h.format==JournalFormat && h.bytes==JournalBytes);
    const bool modern=journal || (h.format==TrialFormat && h.bytes==TrialBytes);
    const bool nav=modern || (h.format==NavFormat && h.bytes==NavBytes);
    const bool current=h.format==ManaFormat && h.bytes==ManaBytes;
    if(h.tag!=Tag || (!v1 && !v2 && !legacy && !deep && !current && !nav) ||
       h.sum!=digest(p,h.bytes))return false;
    Game next{};
    if(v1 || v2){if(!migrate(next,p,v1))return false;}
    else if(journal) {
        if(!loadJournal(next,p,folio,packed))return false;
        if(tasks)loadTasks(next,p+FolioBytes-4-(packed?ChartSavings:0));
        if(packed)loadCareer(next.meta.past,p+CareerStart);
        if(arts)loadArts(next,p+ArtStart);
        copy(&next.audio,p+h.bytes-4,4);
    }else {
        copy(&next.meta,p,V2Meta);
        copy(&next.run,p+V2Meta,nav?NavRun:h.bytes-4-V2Meta);
        if(nav)copy(&next.meta.learned,p+V2Meta+NavRun,MoreMeta);
        if(modern)loadTrials(next,p+NavBytes-4);
        copy(&next.audio,p+h.bytes-4,4);
    }
    if(!check(next) || arts!=(next.run.artRules() || next.meta.hasArts()) ||
       packed!=(next.run.convoyRules() || next.meta.keepsCareer()) ||
       tasks!=(next.run.taskRules() || next.meta.hasOrders()) ||
       folio!=(next.run.heirloomRules() || next.meta.needsFolio()) || journal!=(next.run.anchorRules() || next.meta.extendedJournal()) ||
       modern!=(next.run.trialRules() || next.meta.hasLogbook()) ||
       nav!=(modern || next.run.navRules() || next.meta.hasStudies()))return false;
    if(!nav && (current!=next.run.manaRules() ||
        (!current && deep!=next.run.extended()) ||
        (!current && !deep && (h.format==BlackFormat)!=needsBlackFormat(next))))return false;
    // A v3 save from before the new slam can resume on its telegraphed beat.
    // Old nine-stop battles and every already playable board stay untouched.
    if(!next.run.priorFinale())next.run.ensureResponse();
    g=next;
    return true;
}
} // namespace mh
