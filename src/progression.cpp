#include "harbor.hpp"
namespace mh {

int bitCount(unsigned mask) {
    int n=0;
    for(;mask;mask&=mask-1)++n;
    return n;
}
bool Meta::train(int who,int slot) {
    if(!canTrain(who,slot))return false;
    light-=ArtPrice;
    trained|=artBit(who,slot);
    forms[who]=uint8_t(slot);
    return true;
}
bool Meta::equip(int who,int slot) {
    if(!knowsArt(who,slot) || forms[who]==slot)return false;
    forms[who]=uint8_t(slot);
    return true;
}
int Meta::relicMarks(int id) const {
    int n=0;
    for(unsigned row:relicWins)n+=bool(row&relicBit(id));
    return n;
}
bool Meta::canBind(int id) const {
    return station && light>=BindPrice && (qualified()&relicBit(id)) && !bound(id) &&
        mastery[(id-CommonCount)/PerCaptain]>=perks[id].tier;
}
bool Meta::bindRelic(int id) {
    if(!canBind(id))return false;
    light-=BindPrice;
    heirlooms|=relicBit(id);
    return true;
}
bool Meta::canCarry(int captain,int id) const {
    return station && bound(id) && (id-CommonCount)/PerCaptain==captain &&
        mastery[captain]>=perks[id].tier;
}
void Run::stampRelics(Meta& meta) {
    if(!heirloomRules() || !atGate())return;
    // Only the items already on board count. Log the win before offering
    // the boss reward, and never award the same sea twice for a relic.
    auto& row=meta.relicWins[sector()];
    const unsigned shift=captain*PerCaptain;
    const unsigned fresh=unique&(CaptainMask<<shift)&~row;
    row|=fresh;
    stamps|=(fresh>>shift)<<(PerCaptain*sector());
    stars+=SetReward*bitCount(fresh&meta.mastered());
}
bool Meta::canRefit(int index) const {
    const unsigned bit=trialBit(index);
    if(!bit || !station || index>station)return false;
    return (plans&bit) || (seals[index] && light>=RefitPrice);
}
bool Meta::refit(int index) {
    if(!canRefit(index))return false;
    const unsigned bit=trialBit(index);
    if(!(plans&bit)) {
        light-=RefitPrice;
        plans|=bit;
    }
    refits^=bit;
    return true;
}
int Meta::completed() const {
    int n=0;
    for(unsigned b=learned;b;b&=b-1)++n;
    return n;
}
bool Meta::hasStudies() const {
    if(learned)return true;
    for(int n:marks)if(n)return true;
    return false;
}
bool Meta::eligible(int id) const {
    return unsigned(id)<Studies && (knows(id) || (marks[id]>=syllabus[id].marks && light>=syllabus[id].fee));
}
bool Meta::study(int id) {
    if(!eligible(id))return false;
    if(!knows(id)) {
        light-=syllabus[id].fee;
        learned|=1u<<id;
    }
    int& equipped=selected[id/Courses];
    const int slot=id%Courses+1;
    equipped=equipped==slot?0:slot;
    return true;
}
void Run::credit(Meta& meta) {
    if(!navRules())return;
    for(int j=0;j<Courses;++j)if((practiced&~credited)&(1u<<j)) {
        const int id=classId(captain,j);
        if(meta.marks[id]<syllabus[id].marks)++meta.marks[id];
    }
    credited|=practiced;
    practiced=0;
}
int Meta::rank(int p) const {
    if(unsigned(p)>=Buildings)return 0;
    if(p<3)return level[p];
    if(p<6)return mastery[p-3];
    return p==6?station:beacon;
}
int Meta::cost(int p) const {
    static constexpr int fee[Buildings][2]={{5,11},{4,10},{4,10},{6,12},{6,12},{6,12},{8,14},{10,16}};
    return unsigned(p)<Buildings && unsigned(rank(p))<2?fee[p][rank(p)]:-1;
}
bool Meta::buy(int p) {
    const int need=cost(p);
    if(need<0 || light<need)return false;
    light-=need;
    if(p<3)++level[p];
    else if(p<6)++mastery[p-3];
    else if(p==6)++station;
    else ++beacon;
    return true;
}
Stats Meta::opening() const {
    Stats v;
    v.hull+=3*level[0];
    return v;
}
Stats Run::stats() const {
    Stats v;
    v.shot+=has(Keg);
    v.hull=maxhp;
    if(challenge(Shortage))v.fix=1;
    return v;
}
int Run::count() const {
    int n=0;
    for(uint32_t b=gear;b;b&=b-1)++n;
    for(uint32_t b=unique;b;b&=b-1)++n;
    return n;
}
void Run::add(int i) {
    if(unsigned(i)>=ItemCount || has(i))return;
    if(i>=CommonCount) {
        if(isPersonal(i) && (i-CommonCount)/PerCaptain!=captain)return;
        unique|=uint32_t(1)<<(i-CommonCount);
    }else gear|=uint32_t(1)<<i;
    if(i==Figurehead){maxhp+=9;hp+=9;}
}
bool Run::imported(int i) const {
    // Deep-sea merchants sell locked items at a premium. Contracts use a separate fee.
    // Owning one this voyage does not raise any permanent harbor level.
    return !classic && stage==Trade && sector()==Sectors-1 && unsigned(i)<CommonCount
        && perks[i].tier>tier[i<CrewCount?1:2];
}
// Offer a higher-tier crew member and relic only when a regular hunt or
// elite victory would give nothing but supplies. The same seed and day
// reproduce the choices on reload without drawing from the voyage stream.
int Run::contract(int slot) const {
    if(unsigned(slot)>=2 || stage!=Prize || classic || sector()!=Sectors-1 ||
       (node()!=Hunt && node()!=Elite) || offers[0]>=0 || offers[1]>=0 || offers[2]>=0)return -1;
    const int level=tier[slot+1];
    if(level>=2)return -1;
    int ids[CommonCount],n=0;
    for(int i=slot?CrewCount:0;i<(slot?CommonCount:CrewCount);++i) {
        if(has(i) || perks[i].tier!=level+1)continue;
        ids[n++]=i;
    }
    uint32_t x=seed^((day*2u+slot+1u)*0x9e3779b9u);
    x^=x<<13;x^=x>>17;x^=x<<5;
    return n?ids[x%unsigned(n)]:-1;
}
static void spendGold(Run& r,int price,int item=-1) {
    if(r.taskRules() && price>0)r.tasks.notePayment(r.insuranceDrop(price,item),r.fleetDrop(price,item));
    if(r.trialRules())r.log.pay(price);
    r.gold-=price;
}
bool Run::acceptContract(int slot,Meta& meta) {
    const int id=contract(slot);
    if(id<0 || gold<contractFee(slot))return false;
    spendGold(*this,contractFee(slot),id);
    add(id);
    advance(meta);
    return true;
}
bool Run::service(int slot) const {
    return stage==Trade && !classic && !spentAtSea && unsigned(slot)<3 && offers[slot]<0;
}
int Run::price(int slot) const {
    if(unsigned(slot)>3)return 0;
    if(slot==3)return repairCost();
    if(service(slot))return slot==2?8:6;
    return cost(offers[slot]);
}
bool Run::canPurchase(int slot) const {
    if((stage!=Camp && stage!=Trade) || unsigned(slot)>3 || gold<price(slot))return false;
    if(slot==3)return stage==Trade && hp<maxhp;
    if(stage==Trade && !classic && spentAtSea)return false;
    if(service(slot))return slot==2 || kit!=slot+1;
    return offers[slot]>=0 && !has(offers[slot]);
}
int Run::cost(int i) const {
    if(i<0)return 0;
    const int price=isCrew(i)?7:isPersonal(i)?14:12;
    return price*(1+imported(i));
}
int Run::draftFee() const {return redrafts?0:4;}

// Reserves depend only on the voyage seed. No draws from the combat stream,
// no save/reload fishing and no accidental preference for the first category.
int Run::reserveItem(int index) const {
    if(unsigned(index)>=3 || classic)return -1;
    uint32_t x=seed^0x48af73abu;
    auto draw=[&](int n) {
        x+=0x9e3779b9u;
        uint32_t z=x;
        z=(z^(z>>16))*0x7feb352du;
        z=(z^(z>>15))*0x846ca68bu;
        return int((z^(z>>16))%unsigned(n));
    };
    int ids[3]={Calibrator+draw(4),Helm+draw(4),DeepStart+draw(6)};
    if(ids[2]>=ids[0])++ids[2];
    if(ids[2]>=ids[1])++ids[2];
    for(int n=2;n>0;--n) {
        int i=draw(n+1),tmp=ids[i];ids[i]=ids[n];ids[n]=tmp;
    }
    return ids[index];
}
void Run::rememberCard(int id) {
    if(unsigned(id)>=ItemCount)return;
    const uint32_t bit=1u<<(id%32);
    (id<CommonCount?seen:seenUnique)|=bit;
    if(!classic)history[id/32]|=bit;
}
namespace {
enum Pool { Crew, Relic, Personal };
Pool pool(int i) {return isCrew(i)?Crew:isPersonal(i)?Personal:Relic;}
bool available(const Run& r,int i) {
    if(isDeep(i) || r.has(i))return false;
    if(i>=CommonCount)return (i-CommonCount)/PerCaptain==r.captain && perks[i].tier<=r.mastery;
    return perks[i].tier<=r.tier[i<CrewCount?1:2] || r.imported(i);
}
bool seenBefore(const Run& r,int i) {
    return (i<CommonCount?r.seen:r.seenUnique)&(uint32_t(1)<<(i%CommonCount));
}
// Replace one ordinary card only. Never replace a previewed wreck rescue,
// reserved personal reward, provision, paid contract or merchant service.
bool deepOffer(const Run& r,int* cards,int slots) {
    if(r.classic || r.day<2*Leg || r.stage==Camp || (r.stage==Salvage && r.rescue>=0))return false;
    for(int j=0;j<slots;++j)if(cards[j]>=0 && !r.revealed(cards[j]))return false;
    for(int k=0;k<3;++k) {
        const int id=r.reserveItem(k);
        if(r.revealed(id) || r.has(id))continue;
        int slot=-1;
        for(int j=slots-1;j>=0;--j) {
            const int prior=cards[j];
            if(prior<0 || isPersonal(prior) || prior==r.promised)continue;
            if(pool(prior)==pool(id)){slot=j;break;}
            // Keep the advertised reward kind on a single-card stop and at
            // the front of an ordinary prize. Shops advertise both kinds.
            if(slot<0 && (j || r.stage==Trade))slot=j;
        }
        if(slot>=0){cards[slot]=id;return true;}
    }
    return false;
}
Pool requested(const Run& r,int slot) {
    if(r.stage==Camp)return slot==0?Crew:slot==1?Relic:Personal;
    if(r.stage==Trade)return slot==1?Relic:Crew;
    if(r.stage==Salvage)return Crew;
    if(r.stage==Storm)return Relic;
    if(!r.day)return slot<2?Personal:Crew;
    if(r.node()==Gate)return slot<2?Personal:Relic;
    if(r.node()==Elite)return slot==0?Personal:Relic;
    return Crew;
}
// Fill each slot with an unseen item first, then a previously passed item.
// Reuse a current card only if its pool is too small. No copy of an owned item
// or a reserved lighthouse preview can leak into a different reward.
int draw(Run& r,Pool kind,const int* prior,int slots,bool reserve,int branch=-1) {
    constexpr int taken=6;
    int items[ItemCount],best=taken,n=0;
    for(int i=0;i<DeepStart;++i) {
        if(pool(i)!=kind || !available(r,i) || (reserve && i==r.promised))continue;
        if(branch>=0 && branchOf(i)!=branch)continue;
        int rank=seenBefore(r,i);
        if(prior)for(int j=0;j<3;++j)if(prior[j]==i)rank=2;
        // In each freshness band, prefer standard stock over imports.
        rank=2*rank+r.imported(i);
        for(int j=0;j<slots;++j)if(r.offers[j]==i)rank=taken;
        if(rank>=taken || rank>best)continue;
        if(rank<best){best=rank;n=0;}
        items[n++]=i;
    }
    return n?items[r.rand(n)]:-1;
}
}

// Associations describe an action the two items share. They do not grant
// a set bonus, and an item matching several actions is still a single draw.
namespace {
enum Affinity { Opening=1, Salvo=2, Guard=4, Charge=8, Reshuffle=16, Repair=32, Wealth=64 };
int affinity(int item) {
    switch(item) {
    case Net:case Lamp:case CrabTip:case Keeper:case Firebrand:return Opening;
    case Medic:return Opening|Repair;
    case Scarab:case Boarding:return Opening|Charge;
    case GunnerMate:case Fuse:case SignalFlag:case Grapnel:return Opening|Salvo;
    case Diver:case Sailmaker:case Echo:return Opening|Guard;
    case Powder:case Keg:case Sharpshooter:case Calibrator:case Burst:
    case Scope:case Harpooner:case Penetrator:return Salvo;
    case Sailcloth:case Anchor:case Copper:case Keel:case Ram:case Tank:case Sentinel:return Guard;
    case WaveFlag:case Rivets:case Helm:return Guard|Salvo;
    case Purser:return Charge|Wealth;
    case Pearl:case GoldPlate:return Charge|Guard;
    case Bounty:case Smelter:return Charge|Salvo;
    case Invoice:case Gunboat:return Charge;
    case Helmsman:case Compass:return Reshuffle;
    case FoldMap:return Reshuffle|Opening;
    case Carpenter:case Tinkerer:case IronBridge:return Repair|Guard;
    case Figurehead:case Cook:case Hourglass:return Repair;
    case Treasury:case Ledger:case Insurance:return Wealth;
    case Cartographer:return Charge|Repair;
    case Sextant:case Chainshot:case Engineer:return Opening;
    default:return 0;
    }
}
int affinities(const Run& r) {
    int mask=0;
    for(int id=0;id<ItemCount;++id)if(r.has(id))mask|=affinity(id);
    return mask;
}
}
uint32_t Run::seekChoices(int slot) const {
    if(!linkRules() || !has(Lucky) || (magic&SeekUsed) || unsigned(slot)>=3 ||
       (stage!=Camp && (stage!=Trade || spentAtSea)))return 0;
    const int old=offers[slot];
    if(unsigned(old)>=CommonCount || old==promised || has(old))return 0;
    const int links=affinities(*this);
    uint32_t options=0;
    for(int i=0;i<CommonCount;++i) {
        if(pool(i)!=pool(old) || !(links&affinity(i)) || !available(*this,i) || imported(i) ||
           i==promised || i==offers[0] || i==offers[1] || i==offers[2])continue;
        options|=1u<<i;
    }
    return options;
}
const char* Run::seekTheme(int slot) const {
    const uint32_t options=seekChoices(slot);
    if(!options)return "不可替换";
    int tags=0;
    for(int i=0;i<CommonCount;++i)if(options&(1u<<i))tags|=affinity(i);
    tags&=affinities(*this);
    const char* labels[]={"破蟹续连","炮击","格挡","法力","洗牌","修理","持金"};
    if(tags&(tags-1))return "多种联动";
    for(int i=0;i<7;++i)if(tags&(1<<i))return labels[i];
    return "无联动";
}
bool Run::seek(int slot) {
    uint32_t options=seekChoices(slot);
    if(!options)return false;
    // A fixed draw for this stop. Even after a reload the future board RNG
    // and the cards in the other two slots remain untouched.
    uint32_t x=seed^(0xd1b54a35u*unsigned(day+1))^(0x632be5abu*unsigned(slot+1));
    x^=x<<13; x^=x>>17; x^=x<<5;
    unsigned count=0;
    for(uint32_t b=options;b;b&=b-1)++count;
    unsigned index=x%count;
    for(int i=0;i<CommonCount;++i)if(options&(1u<<i)) {
        if(index){--index;continue;}
        offers[slot]=i;
        rememberCard(i);
        magic|=SeekUsed;
        return true;
    }
    return false;
}

// Advertise only a category on the chart. Exact items are still drawn on
// arrival, without consuming a random number or a lighthouse reservation here.
RewardKind Run::rewardKind(int destination) const {
    if((day && destination==Escort) || (claimedFirst() && battleNode(destination)))return RewardKind::Supplies;
    bool found[3]={};
    for(int id=0;id<ItemCount;++id)
        if(id!=promised && available(*this,id))found[pool(id)]=true;
    if(destination==Squall)return found[Relic]?RewardKind::Treasure:RewardKind::Supplies;
    if(destination==Wreck || (day && destination==Hunt)) {
        if(found[Crew])return RewardKind::Crew;
        if(destination==Wreck)return found[Relic]?RewardKind::Treasure:RewardKind::Supplies;
    }
    if(found[Personal] || found[Relic])return RewardKind::Treasure;
    return found[Crew]?RewardKind::Crew:RewardKind::Supplies;
}

// Keep the preview and the payout on the same rule. A voucher needs both
// fresh stock and a later stop where a reroll can actually be spent.
SupplyCard Run::supplyCard(int slot) const {
    if(stage!=Prize || classic || unsigned(slot)>=3 || offers[slot]>=0)return SupplyCard::Item;
    if(slot==0)return SupplyCard::Pay;
    if(slot==1)return claimedFirst() || hp==maxhp?SupplyCard::Powder:SupplyCard::Planks;
    if(claimedFirst() || node()!=Escort)return SupplyCard::Shields;
    int stock=0;
    for(int id=0;id<ItemCount && stock<4;++id)stock+=id!=promised && available(*this,id);
    if(stock<4)return SupplyCard::Shields;
    int remaining=0;
    for(int d=day+1;d<stops()-1;++d) {
        for(int n:route[d]) {
            if(n==Hunt || n==Elite || n==Gate || n==Market) {
                if(++remaining>redrafts)return SupplyCard::Draft;
                break;
            }
        }
    }
    return SupplyCard::Shields;
}

void Run::scout() {
    rescue=-1;
    for(int i=0;beacon>=1 && i<lanes();++i)
        if(route[day][i]==Wreck)rescue=draw(*this,Crew,nullptr,0,false);
    if(beacon==2 && sector()<Sectors-1 && promised<0) {
        promised=draw(*this,Personal,nullptr,0,false);
        if(promised<0)promised=draw(*this,Relic,nullptr,0,false);
    }
}
void Run::offer() {
    const int old[3]={offers[0],offers[1],offers[2]};
    const int slots=(stage==Salvage || stage==Storm)?1:3;
    for(int& i:offers)i=-1;
    if(stage==Prize && (claimedFirst() || (day && node()==Escort)))return;
    for(int s=0;s<slots;++s) {
        if(stage==Camp && s==2 && promised>=0 && !has(promised))offers[s]=promised;
        else if(stage==Salvage && rescue>=0 && !has(rescue))offers[s]=rescue;
        else {
            const Pool kind=requested(*this,s);
            int preferred=-1;
            if(stage==Prize && kind==Personal && !day)preferred=s;
            if(stage==Prize && kind==Personal && node()==Gate && sector()==1 && !s) {
                int owned[2]={};
                for(int i=exclusive(captain);i<exclusive(captain+1);++i)owned[branchOf(i)==1]+=has(i);
                // Complete an existing pair first. On a tie offer normal fresh stock.
                if(owned[0]!=owned[1])preferred=owned[1]>owned[0];
            }
            int item=draw(*this,kind,old,s,true,preferred);
            if(item<0 && preferred>=0)item=draw(*this,kind,old,s,true);
            if(item<0 && kind!=Relic)item=draw(*this,Relic,old,s,true);
            if(item<0 && kind!=Crew && (stage==Prize || stage==Camp || (stage==Trade && !classic)))
                item=draw(*this,Crew,old,s,true);
            if(item<0 && stage==Prize && !classic && kind!=Personal)item=draw(*this,Personal,old,s,true);
            offers[s]=item;
        }
    }
    deepOffer(*this,offers,slots);
    for(int id:offers)rememberCard(id);
    if(stage==Camp)promised=-1;
}
bool Run::alternative() const {
    if(stage==Camp) {
        if(spent)return false;
        // The lighthouse guarantee applies to the original shelf only. A
        // captain may deliberately trade it for another item, even a seen one.
        for(int i=0;i<DeepStart;++i)if(available(*this,i) && i!=offers[0] && i!=offers[1] && i!=offers[2])return true;
        return false;
    }
    if(stage!=Prize && stage!=Trade)return false;
    if((stage==Prize && offers[0]<0) || (stage==Trade && !classic && spentAtSea))return false;
    // A reserved card may make an otherwise exhausted reroll useful.
    // Inspect the exact next shelf in a copy, without spending RNG or fees.
    if(!classic && day>=2*Leg) {
        Run next=*this;
        next.offer();
        for(int id:next.offers)if(id>=0 && !seenBefore(*this,id))return true;
        return false;
    }
    bool wanted[3]={};
    for(int s=0;s<3;++s)wanted[offers[s]>=0?pool(offers[s]):requested(*this,s)]=true;
    for(int i=0;i<DeepStart;++i)
        if(wanted[pool(i)] && available(*this,i) && i!=promised && !seenBefore(*this,i))return true;
    return false;
}
bool Run::reroll() {
    if(marketRoll || lightRoll || gold<draftFee() || !alternative())return false;
    spendGold(*this,draftFee());
    if(redrafts)--redrafts;
    marketRoll=1;
    offer();
    return true;
}
bool Run::canUseLight() const {
    return stage==Prize && !lightRoll && (marketRoll || gold<draftFee()) && alternative();
}
bool Run::useLight(Meta& meta) {
    if(meta.light<1 || !canUseLight())return false;
    // Debit and all three offers are fields of the same Game checkpoint.
    --meta.light;
    ++lightSpent;
    lightRoll=1;
    offer();
    return true;
}
bool Run::purchase(int i) {
    if(!canPurchase(i))return false;
    const int payment=price(i);
    spendGold(*this,payment,i<3?offers[i]:-1);
    if(i==3) {
        hp=lo(maxhp,hp+repairAmount());
        return true;
    }
    if(service(i)) {
        if(i==2)++stars;
        else kit=i+1;
    }else {
        add(offers[i]);
        offers[i]=-1;
    }
    if(stage==Camp)spent+=payment;
    else if(!classic)spentAtSea=1;
    return true;
}
} // namespace mh
