#include "harbor.hpp"

namespace mh {
const char* VoyageRecord::result() const {
    constexpr const char* results[]={"进行中","通关","沉没","放弃"};
    return results[outcome];
}
bool VoyageDetails::valid(int turns,int longest) const {
    if(!edition)return !cells && !crabs && !anchors && !secured && !surges && !calmed &&
                       !incoming && !blocked && !buoy;
    if(unsigned(turns)>1000000 || unsigned(longest)>Cells)return false;
    return (edition==ArtEdition || edition==ConvoyEdition || edition==TaskEdition || edition==RouteEdition || edition==AnchorEdition) && secured<=anchors && calmed<=surges && anchors+surges<=turns &&
        blocked+buoy<=incoming && (turns || !incoming) && crabs<=turns*2 &&
        cells>=lo(65535,turns*3) && cells>=longest && cells<=turns*longest;
}
bool BossLog::valid(int edition,int tide,int stop,int turns,int otherAttacks) const {
    if(repelled>volleys || volleys+otherAttacks>turns ||
        (volleys && (!tide || stop!=Stops || !limit[Sectors-1])))return false;
    for(int i=0;i<Sectors;++i) {
        if(!limit[i] && !hull[i])continue;
        if(edition<RouteEdition || stop<(i+1)*Leg || limit[i]<32 || limit[i]>47 ||
           !hull[i] || hull[i]>limit[i])return false;
    }
    return true;
}
void CareerStats::add(const VoyageRecord& row) {
    if(!row.seed || row.tide>=TideCount || row.captain>=3)return;
    auto& entry=cells[row.tide][row.captain];
    if(row.outcome==Cleared)++entry.wins;
    if(row.outcome==Sunk)++entry.sunk;
    if(row.outcome==Retreated)++entry.retired;
}
int CareerStats::total() const {
    int n=0;
    for(const auto& tide:cells)for(const auto& hero:tide)n+=hero.total();
    return n;
}
CareerStats Meta::career() const {
    CareerStats result=past;
    for(const auto& row:log)result.add(row);
    return result;
}
bool Meta::hasArts() const {
    if(trained)return true;
    for(const auto& row:log)if(row.detail.edition>=ArtEdition)return true;
    return false;
}
bool Meta::keepsCareer() const {
    if(trained || past.total())return true;
    for(const auto& row:log)if(row.detail.edition>=ConvoyEdition)return true;
    return false;
}
bool Meta::validCareer() const {
    for(const auto& tide:past.cells)for(const auto& hero:tide)
        if(unsigned(hero.wins)>CareerLimit || unsigned(hero.sunk)>CareerLimit || unsigned(hero.retired)>CareerLimit)return false;
    if(!past.total())return true;
    if(recorded()!=LogLimit || past.total()>voyages-LogLimit)return false;
    // The legacy account counters saturate independently.
    if(voyages==CareerLimit)return true;
    const auto results=career();
    int victories=0;
    for(const auto& tide:results.cells)for(const auto& hero:tide)victories+=hero.wins;
    return victories<=wins && results.total()-victories<=voyages-wins;
}
bool Meta::needsFolio() const {
    if(trained || registered() || honors || past.total())return true;
    for(const auto& row:log)if(row.detail.edition>=RouteEdition)return true;
    return false;
}
bool Meta::extendedJournal() const {
    if(trained || registered() || honors || past.total())return true;
    for(int i=0;i<LogLimit;++i)
        if(log[i].detail.edition || (i>=OldLogLimit && log[i].seed))return true;
    return false;
}
bool VoyageRecord::valid() const {
    if(!seed) {
        const auto* bytes=reinterpret_cast<const unsigned char*>(this);
        for(size_t i=0;i<sizeof *this;++i)if(bytes[i])return false;
        return true;
    }
    if(!detail.valid(turns,longest) || !bosses.valid(detail.edition,tide,stop,turns,detail.anchors+detail.surges) || !outcome || outcome>Retreated || captain>2 || tide>=TideCount ||
       form>=SpellForms || (form && detail.edition<ArtEdition) || course>Courses || orders>TrialMask || !stop || stop>Stops ||
       hull>capacity || capacity<32 || capacity>47 || longest>Cells ||
       ((outcome==Sunk)!=(!hull)) || port>2*Buildings || wins>Stops ||
       totals.perfect>wins || (foe!=255 && foe>=FoeCount))return false;
    if(!tasks.valid(detail.edition,stop,wins,pack>=FirstHeirloom,unique,totals.paid))return false;
    if(unique&~(deepMask | (CaptainMask<<(captain*PerCaptain))))return false;
    if(pack>=FirstHeirloom && (detail.edition<RouteEdition || !(unique&relicBit(packRelic(pack))) ||
       totals.benefit!=1))return false;
    for(int j=0;j<Sectors;++j)
        if(elites[j]>Leg || totals.boss[j]>totals.loss[j])return false;
    return true;
}
void Run::tally(const Forecast& f,int length) {
    trackTask(f,length);
    if(anchorRules()) {
        // A direct kill precedes the enemy action. A counter follows it.
        // Exclude free repairs, previews and cancelled gestures from all totals.
        auto inc=[](uint8_t& field){if(field<255)++field;};
        detail.cells=uint16_t(lo(65535,detail.cells+length));
        detail.crabs=uint16_t(lo(65535,detail.crabs+f.kills));
        detail.incoming=uint8_t(f.incoming);
        detail.blocked=uint8_t(f.blocked);
        detail.buoy=uint8_t(f.buoy);
        if(f.hit<life && anchorBonus()) {
            inc(detail.anchors);
            if(f.deflected)inc(detail.secured);
        }
        if(f.hit<life && flood()) {
            inc(detail.surges);
            if(f.surgeCut)inc(detail.calmed);
        }
        if(f.hit<life && raid()) {
            inc(bosses.volleys);
            if(f.raidCut)inc(bosses.repelled);
        }
    }
    // Only committed turns enter the log. Wounds are applied hull loss,
    // after shields and the float, before any last-chance rescue. A lethal
    // blow cannot remove more hull than the ship had after its repairs.
    const int sea=sector();
    const int loss=lo(f.hurt,hp+f.heal);
    if(loss)wounded=1;
    auto add=[loss](uint16_t& field){field=uint16_t(lo(65535,field+loss));};
    add(log.loss[sea]);
    if(atGate())add(log.boss[sea]);
    if(f.cost) {
        auto& uses=log.casts[f.spellTier()-1];
        if(uses<255)++uses;
    }
    if(f.skill && log.lessons<255)++log.lessons;
    // Count only the marginal repair retained, including useful
    // overheal when the Tinkerer turns it into a real shield.
    const int kept=has(Tinkerer)?f.spares:hi(0,f.spares-f.overflow);
    log.provision(f.buoy+kept);
    if(!f.foe && f.hull) {
        if(!wounded)++log.perfect;
        log.provision(commission(node()));
    }
}
VoyageRecord Run::record(Outcome result) const {
    VoyageRecord row{};
    row.seed=seed;
    row.gear=gear;
    row.unique=unique;
    row.totals=log;
    row.detail=detail;
    row.bosses=bosses;
    row.tasks=tasks;
    row.form=form;
    row.gold=uint16_t(gold);
    row.turns=uint16_t(lo(65535,turns));
    // Count cleared elites only. The route selected before a retreat on the
    // map is still a default choice, not a battle or a victory.
    for(int j=0;j<day+(stage==Prize);++j)
        if(route[j][choice[j]]==Elite)++row.elites[j/leg()];
    row.pack=uint8_t(supply+refit*3);
    row.captain=uint8_t(captain);
    row.tide=uint8_t(hard);
    row.course=uint8_t(course);
    row.orders=uint8_t(trials);
    row.hull=uint8_t(hp);
    row.capacity=uint8_t(maxhp);
    row.stop=uint8_t(day+1);
    row.foe=uint8_t(stage==Fight || stage==Prize || stage==Camp || result==Sunk || result==Cleared?enemy:255);
    row.longest=uint8_t(longest);
    row.outcome=uint8_t(result);
    row.port=uint8_t(portLevel);
    row.wins=uint8_t(fights);
    return row;
}
int Meta::recorded() const {
    int n=0;
    while(n<LogLimit && log[n].seed)++n;
    return n;
}
VoyageRecord Game::entry(int index) const {
    if(unsigned(index)>=unsigned(entries()))return {};
    if(recording()) {
        if(!index)return run.record(run.stage!=End?InProgress:run.win?Cleared:run.hp?Retreated:Sunk);
        --index;
    }
    return meta.log[index];
}
namespace {
// The web and handheld targets also build without libc. All string values
// come from game tables. Quote CSV text so titles may contain commas.
struct Csv {
    char* out;
    int size;
    int used=0;
    bool valid=true,first=true;
    void put(char c) {
        if(used<size)out[used++]=c;
        else valid=false;
    }
    void raw(const char* str){while(*str)put(*str++);}
    void begin(){if(!first)put(',');first=false;}
    void quote(const char* str) {
        while(*str){if(*str=='"')put('"');put(*str++);}
    }
    void string(const char* s){begin();put('"');quote(s);put('"');}
    void number(uint32_t v) {
        begin();
        char digits[10];int n=0;
        do {digits[n++]=char('0'+v%10);v/=10;} while(v);
        while(n)put(digits[--n]);
    }
    void field(uint32_t value,bool present){if(present)number(value);else begin();}
    void end(){raw("\r\n");first=true;}
    void items(const VoyageRecord& r) {
        begin();put('"');
        bool any=false;
        for(int i=0;i<ItemCount;++i) {
            const bool owned=((i<32?r.gear:r.unique)>>(i%32))&1u;
            if(!owned)continue;
            if(any)put('|');
            any=true;quote(perks[i].name);
        }
        put('"');
    }
};
}
int Game::csv(char* data,int capacity) const {
    if(!data || capacity<1 || !entries() || !check(*this))return 0;
    const bool journal=run.anchorRules() || meta.extendedJournal();
    const bool approach=run.heirloomRules() || meta.needsFolio();
    const bool orders=run.taskRules() || meta.hasOrders();
    const bool arts=run.artRules() || meta.hasArts();
    Csv csv{data,capacity};
    csv.raw("\xef\xbb\xbf");
    csv.raw("记录类型,种子,状态,海况,船长,站点,当前或末战对手,开局港口总等级,补给,补给累计数值,战术,战术触发战数,"
        "双蟹,逆风,缺粮,船体,船体上限,余金,商店契约与重选支出,回合,最长连线,战斗胜利,无伤胜利,"
        "一海强敌胜,二海强敌胜,三海强敌胜,一海战损,二海战损,三海战损,一关首领战损,二关首领战损,终王战损,"
        "低档施法,中档施法,高档施法,船员与遗物,累计已结算,累计通关");
    if(journal)csv.raw(",累计连格,破蟹数,落锚次数,化解落锚,涌潮次数,打断涌潮,末笔来袭,末笔格挡,末笔浮舱减伤,航程规则");
    if(approach)csv.raw(",一关入场船体,一关入场上限,二关入场船体,二关入场上限,终王入场船体,终王入场上限,夜袭次数,击退夜袭");
    if(orders)csv.raw(",预领首胜选择,海险失效笔数,舰队降档笔数,升旗灯火,"
        "一海委托,一海达标胜场,一海升旗,一海交付,一海新印,"
        "二海委托,二海达标胜场,二海升旗,二海交付,二海新印,"
        "三海委托,三海达标胜场,三海升旗,三海交付,三海新印");
    if(arts)csv.raw(",主动技能");
    csv.end();
    for(int j=0;j<entries();++j) {
        const auto r=entry(j);
        const auto& t=r.totals;
        const bool full=j || !recording() || run.trialRules();
        csv.string(full?"随航记录":"旧档快照");
        csv.number(r.seed);csv.string(r.result());csv.string(tides[r.tide]);
        csv.string(captains[r.captain].name);csv.number(r.stop);
        csv.string(r.foe==255?"":foes[r.foe].name);
        csv.field(r.port,full);
        const char* pack=r.provision();
        if(!full && !run.navRules() && r.pack>=FreshDeck)pack=r.pack==FreshDeck?"备用甲板":"修理套件";
        csv.string(pack);csv.field(t.benefit,full);
        csv.string(r.training());csv.field(t.lessons,full);
        for(int i=0;i<TrialCount;++i)csv.number(bool(r.orders&trialBit(i)));
        csv.number(r.hull);csv.number(r.capacity);csv.number(r.gold);
        csv.field(t.paid,full);csv.number(r.turns);csv.number(r.longest);
        csv.number(r.wins);csv.field(t.perfect,full);
        for(int n:r.elites)csv.number(n);
        for(int i=0;i<Sectors;++i)csv.field(t.loss[i],full && r.stop>i*Leg);
        for(int i=0;i<Sectors;++i)csv.field(t.boss[i],full && (r.stop>(i+1)*Leg ||
            (r.stop==(i+1)*Leg && (r.outcome==Cleared || r.outcome==Sunk || r.foe!=255 ||
                (j==0 && recording() && run.stage==Camp)))));
        for(int n:t.casts)csv.field(n,full);
        csv.items(r);
        csv.number(meta.voyages);csv.number(meta.wins);
        if(journal) {
            const auto& d=r.detail;
            const bool measured=d.edition!=0;
            csv.field(d.cells,measured);csv.field(d.crabs,measured);
            csv.field(d.anchors,measured);csv.field(d.secured,measured);
            csv.field(d.surges,measured);csv.field(d.calmed,measured);
            const bool acted=measured && r.turns;
            csv.field(d.incoming,acted);csv.field(d.blocked,acted);csv.field(d.buoy,acted);
            csv.string(full?editionName(d.edition):"旧档");
            if(approach) {
                const bool saved=full && d.edition>=RouteEdition;
                const auto& b=r.bosses;
                for(int i=0;i<Sectors;++i) {
                    csv.field(b.hull[i],saved && b.limit[i]);
                    csv.field(b.limit[i],saved && b.limit[i]);
                }
                csv.field(b.volleys,saved);csv.field(b.repelled,saved);
            }
        }
        if(orders) {
            const bool saved=full && r.detail.edition>=TaskEdition;
            const auto& tasks=r.tasks;
            if(saved && tasks.firstPrize())csv.string(tasks.firstPrizeName());else csv.begin();
            csv.field(tasks.coverageDrops(),saved);
            csv.field(tasks.fleetDrops(),saved);
            csv.field(tasks.spending(),saved);
            for(int i=0;i<Sectors;++i) {
                const bool reached=saved && r.stop>i*Leg;
                if(reached)csv.string(missions[tasks.id(i)].title);else csv.begin();
                csv.field(tasks.progress(i),reached);
                csv.field(tasks.paid(i),reached);
                csv.field(tasks.done(i),reached);
                csv.field(tasks.fresh(i),reached);
            }
        }
        if(arts) {
            if(full && r.detail.edition>=ArtEdition)csv.string(ability(r.captain,r.form).name);
            else csv.begin();
        }
        csv.end();
    }
    return csv.valid?csv.used:0;
}
} // namespace mh
