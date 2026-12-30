#include "harbor.hpp"
namespace mh {
const AssignmentInfo missions[Assignments]={
    {"未接取","","","","",{"","",""},0},
    {"疾航","3 回合内取胜","先锋旗","首笔连炮，额外 8 伤","第 3 回合起来袭 +2",
        {"破浪先锋","铁甲先锋","逐风快船"},3},
    {"破甲","前两回合单笔连 12 格并破蟹","碎甲旗","每击破一只蟹多 1 伤","每只存活蟹来袭 +2",
        {"碎甲炮长","重钳克星","赤礁猎手"},3},
    {"引潮","前两回合施放中档或高档技能","引潮旗","每场开战多 1 法力","首回合不施法来袭 +3",
        {"潮火炮长","守潮铁卫","潮汐术士"},2}
};

bool TaskLog::valid(int edition,int stop,int wins,bool preloaded,unsigned owned,int goldPaid) const {
    if((purchases && edition<TaskEdition) || (firstPrize() && (!preloaded || stop<=1 || !wins)))return false;
    if((coverageDrops() && !(owned&relicBit(Insurance))) || (fleetDrops() && !(owned&relicBit(Ledger))))return false;
    // The same payment may cross both thresholds. The cheapest paid roll is 4 gold.
    if(goldPaid<4*hi(coverageDrops(),fleetDrops()))return false;
    int needed=0;
    for(int seaId=0;seaId<Sectors;++seaId) {
        if(!sea[seaId])continue;
        const int task=id(seaId),steps=progress(seaId);
        const int places=stop-seaId*Leg;
        if(!task || edition<TaskEdition || (sea[seaId]&128) || places<=0 ||
           steps>missions[task].required || steps>places || (fresh(seaId) && !done(seaId)))return false;
        if(done(seaId) && (!ready(seaId) || places<Leg))return false;
        if(places>Leg && done(seaId)!=ready(seaId))return false;
        needed+=steps+done(seaId);
    }
    return needed<=wins;
}
bool Meta::hasOrders() const {
    if(trained || honors || past.total())return true;
    for(const auto& row:log)if(row.detail.edition>=TaskEdition)return true;
    return false;
}
bool Run::enlist(Meta& m,int id,bool paid) {
    if(!canSign() || !isTask(id) || !m.beacon)return false;
    if(paid) {
        if(!m.sealsFor(captain,id) || m.light<BannerPrice)return false;
        m.light-=BannerPrice;
    }
    tasks.sea[sector()]=uint8_t(id|(paid?int(TaskLog::Flag):0));
    return true;
}
bool Run::taskStroke(const Forecast& f,int length) const {
    if(!taskRules() || !task() || atGate() || tasks.ready(sector()) || f.instant || !f.valid() || !f.hull)return false;
    if(taskWitness)return true;
    if(round>=taskDeadline())return false;
    if(task()==SwiftTask)return !f.foe;
    return task()==ShellTask?(length>=ShellLength && f.kills>0):f.cost>=2*ManaStep;
}
void Run::trackTask(const Forecast& f,int length) {
    if(!taskRules() || !task() || atGate() || tasks.ready(sector()) || f.instant)return;
    // This is called exactly once per committed stroke, before ++round.
    // Reset the witness as soon as this battle ends, including a defeat.
    const bool mark=taskStroke(f,length);
    if(!f.hull || !f.foe) {
        if(mark)tasks.sea[sector()]+=4;
        taskWitness=0;
    }else if(mark)taskWitness=1;
}
void Run::deliver(Meta& m) {
    const int seaId=sector();
    if(stage!=Fight || life || !hp || !taskRules() || !atGate() || !tasks.ready(seaId) || tasks.done(seaId))return;
    const unsigned bit=honorBit(captain,task(),seaId);
    if(!(m.honors&bit))tasks.sea[seaId]|=TaskLog::First;
    m.honors|=bit;
    tasks.sea[seaId]|=TaskLog::Delivered;
    stars+=TaskPay;
}
} // namespace mh
