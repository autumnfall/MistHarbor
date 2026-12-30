#include "app.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>
using namespace mh;
namespace {
void wire(const Game& g,int edition=13) {
    unsigned char bytes[SaveSize],again[SaveSize];
    assert(check(g) && encode(g,bytes,SaveSize) && bytes[4]==edition);
    if(edition==11)assert(bytes[8]+256*bytes[9]==2024);
    if(edition==13)assert(bytes[8]+256*bytes[9]==2024);
    if(edition==10)assert(bytes[8]+256*bytes[9]==1948);
    Game restored;
    assert(decode(restored,bytes,SaveSize));
    assert(!std::memcmp(&restored,&g,sizeof g));
    assert(encode(restored,again,SaveSize) && !std::memcmp(bytes,again,SaveSize));
}
Game setup() {
    Game g;
    auto& m=g.meta;
    m.wins=m.voyages=2;
    m.flags=9;m.station=m.beacon=2;m.light=1000;
    for(int& n:m.mastery)n=2;
    return g;
}
void finishFoe(Game& g) {
    auto& r=g.run;
    assert(r.stage==Fight);
    r.life=1;
    Path p;
    for(int i:{0,1,2,3,4,5,11,10,9,8,7,6}) {
        r.board[i]={Shot,0};
        assert(r.push(p,i)==None);
    }
    Forecast f;
    assert(r.resolve(p,g.meta,f) && !f.foe && f.hull);
}
void voyage(Game& g,int captain,int sea,int extras=0,unsigned rules=CurrentRules) {
    auto& r=g.run;
    r.begin(8021+sea,captain,g.meta,Calm,NoSupply,rules);
    for(int i=0;i<extras;++i)r.add(exclusive(captain,i));
    r.promised=-1;
    r.day=(sea+1)*Leg-1;
    r.enter(0);
}
void collect() {
    for(int hero=0;hero<3;++hero) {
        Game g=setup();auto& m=g.meta;auto& r=g.run;
        const unsigned mask=CaptainMask<<(hero*PerCaptain);
        const int first=exclusive(hero);
        voyage(g,hero,0,6,AnchorProfile);
        finishFoe(g);
        assert(!m.registered() && !r.stamps);wire(g,9);
        voyage(g,hero,0,6);
        r.finish(m,false);wire(g);
        assert(!m.registered());
        voyage(g,hero,0,6);
        finishFoe(g);wire(g);
        assert(m.relicWins[0]==mask && r.newStamps(0)==6 && m.relicMarks(first)==1);
        assert(!m.canBind(first) && !m.qualified() && !m.mastered());
        r.finish(m,false);wire(g);
        voyage(g,hero,0,6);
        finishFoe(g);wire(g);
        assert(!r.stamps && !m.canBind(first));
        voyage(g,hero,1,6);
        finishFoe(g);wire(g);
        assert(m.qualified()==mask && r.newStamps(1)==6 && !m.mastered());
        m.light=BindPrice-1;
        assert(!m.canBind(first) && !m.bindRelic(first));
        m.light=BindPrice;
        m.station=0;assert(!m.bindRelic(first));m.station=1;
        assert(m.bindRelic(first) && !m.light && !m.bindRelic(first));
        wire(g);
        voyage(g,hero,2,6);
        const int before=m.light;
        finishFoe(g);wire(g);
        assert(m.mastered()==mask && r.newStamps(2)==6 && r.stage==End);
        assert(m.light==before+r.payout && r.stars==r.reward()+6*SetReward);
        voyage(g,hero,2,6);
        finishFoe(g);wire(g);
        assert(!r.stamps && r.stars==r.reward());
        // Winning with no relics and choosing one in the next screen
        // must not grant the seal retroactively.
        g=setup();voyage(g,hero,0);
        finishFoe(g);
        assert(isPersonal(r.offers[0]) && r.pick(0,m));
        assert(!m.registered() && r.count()==1);wire(g);
    }
    std::puts("PASS six relics per captain, distinct bosses only, no retroactive seals, old campaigns, one-off rewards and exact binding price");
}
void carry() {
    for(int id=CommonCount;id<DeepStart;++id) {
        const int hero=(id-CommonCount)/PerCaptain;
        Game g=setup();auto& m=g.meta;auto& r=g.run;
        r.begin(92001,hero,m,Calm,relicPack(id));
        assert(!r.supply && !r.count());
        m.relicWins[1]=m.relicWins[2]=relicBit(id);
        assert(m.bindRelic(id) && !m.canBind(id) && m.canCarry(hero,id));
        r.begin(92001,(hero+1)%3,m,High,relicPack(id));wire(g);
        assert(!r.supply && !r.count());
        for(int lane=0;lane<Lanes;++lane) {
            r.begin(92001+lane,hero,m,High,relicPack(id));wire(g);
            assert(r.count()==1 && r.has(id) && r.heirloom()==id && !r.refit && r.promised!=id);
            assert(r.log.benefit==1 && !std::strcmp(r.supplyName(),perks[id].name));
            assert(!std::strcmp(r.record().provision(),perks[id].name));
            assert(r.rewardKind(r.route[0][lane])==RewardKind::Supplies);
            assert(!r.openingMana() && !r.bindingMana());
            for(int j=1;j<=Sectors;++j) {
                auto test=g;
                auto& trial=test.run;
                trial.day=j*Leg-1;
                assert(trial.openingMana()==3 && trial.bindingMana()==3 && !trial.flask());
                trial.enter(0);
                assert(trial.mana==3 && trial.log.benefit==1 && trial.bosses.hull[j-1]==trial.hp);
                wire(test);
            }
            r.enter(lane);
            finishFoe(g);wire(g);
            assert(r.stage==Prize && !r.stamps && !r.alternative() && !r.contracts());
            assert(!r.reroll() && !r.useLight(m));
            assert(r.supplyCard(0)==SupplyCard::Pay && r.supplyCard(1)==SupplyCard::Powder &&
                   r.supplyCard(2)==SupplyCard::Shields);
            for(int i=0;i<3;++i) {
                Game copy=g;auto& run=copy.run;
                assert(run.offers[i]==-1 && run.pick(i,copy.meta));wire(copy);
                assert(run.count()==1 && run.has(id) && run.day==1 && run.stage==Chart);
                assert(run.gold==r.gold+(i==0?3:0) && !run.kit && run.tasks.firstPrize()==i+1);
                run.finish(copy.meta,false);wire(copy);
                const auto row=copy.entry(0);
                assert(row.pack==relicPack(id) && row.outcome==Retreated && row.totals.benefit==1);
                char csv[CsvCapacity+1];
                const int n=copy.csv(csv,CsvCapacity);assert(n);csv[n]=0;
                assert(std::strstr(csv,perks[id].name) && std::strstr(csv,"0.6.0"));
            }
            r.pick(0,m);
            // Browse independent, non-deep offers after taking the heirloom.
            for(int j=0;j<20;++j) {
                r.stage=j%2?Trade:Prize;
                r.offer();
                for(int item:r.offers)assert(item!=id);
            }
        }
        r.begin(375,hero,m,Calm,AdvancePay);
        assert(r.supply==AdvancePay && !r.has(id) && !r.count() && r.gold==9);
        r.enter(0);finishFoe(g);wire(g);
        assert(isPersonal(r.offers[0]) && isPersonal(r.offers[1]) && isCrew(r.offers[2]));
    }
    std::puts("PASS 18 bound starters in all three lanes, 162 first payouts, no duplicates or stacked provisions, ordinary first-choice rewards preserved");
}
void format() {
    auto g=setup();auto& r=g.run;auto& m=g.meta;
    m.relicWins[0]=m.relicWins[1]=RelicMask;
    for(int id=CommonCount;id<DeepStart;++id)assert(m.bindRelic(id));
    assert(m.heirlooms==RelicMask);
    for(int id=CommonCount;id<DeepStart;++id){
        r.begin(498+id,(id-CommonCount)/PerCaptain,m,High,relicPack(id));wire(g);
        r.finish(m,false);
    }
    r.begin(2781,Gunner,m,High,relicPack(Scope));
    assert(g.entries()==17 && g.entry(16).pack==relicPack(SignalFlag));
    for(int i=0;i<4;++i){g.audio=i;wire(g);}
    for(int i=0;i<12;++i) {
        Game bad=g;auto& b=bad.run;
        switch(i) {
        case 0:b.supply=4;break;
        case 1:b.supply=relicPack(Insurance);break;
        case 2:b.unique=0;break;
        case 3:b.detail.edition=AnchorEdition;break;
        case 4:b.log.benefit=0;break;
        case 5:bad.meta.relicWins[0]|=RelicMask+1;break;
        case 6:bad.meta.relicWins[1]=0;break;
        case 7:bad.meta.heirlooms&=~relicBit(Scope);break;
        case 8:b.stamps=1u<<(2*PerCaptain);break;
        case 9:bad.meta.log[0].pack=36;break;
        case 10:bad.meta.log[0].detail.edition=AnchorEdition;break;
        case 11:b.refit=1;break;
        }
        unsigned char data[SaveSize];assert(!check(bad) && !encode(bad,data,sizeof data));
    }
    // A later vessel can still use a legacy profile in a mixed journal.
    r.begin(1351,Gunner,m,Calm,NoSupply,AnchorProfile);wire(g);
    assert(r.detail.edition==AnchorEdition && !r.heirloomRules());
    std::puts("PASS full v13 collection and mixed journal, four audio settings, malformed masks and incompatible supplies");
}
void controls() {
    for(int height:{0,Layout::MinHeight,720,Layout::MaxHeight}) {
        auto tap=[](App& a,Op op,int option=0) {
            const auto list=a.buttons();
            const int i=list.find(op,option);
            assert(i>=0);
            const auto& rect=list.items[i].rect;
            int x=rect.cx(),y=rect.cy()+a.layout.offset();
            a.touch(Touch::Down,x,y);a.touch(Touch::Up,x,y);
        };
        for(int j=0;j<RelicCount;++j) {
            const int hero=j/PerCaptain,branch=j/3%2,slot=j%3;
            const int id=branchItem(hero,branch,slot);
            App a;a.resize(height);a.game=setup();
            auto& m=a.game.meta;auto& r=a.game.run;
            m.light=BindPrice;
            m.relicWins[0]=m.relicWins[2]=relicBit(id);
            assert(a.act(Op::Port) && a.act(Op::Next));
            a.key(Key::Y);
            assert(a.page==Page::Folio && a.pages()==6 && !a.takingRelic());
            while(a.sheet)a.key(Key::Left);
            for(int k=0;k<j/3;++k)a.key(Key::Right);
            tap(a,Op::InspectRelic,slot);
            assert(a.inspectedRelic()==id);
            const Game untouched=a.game;
            assert(!a.act(Op::TakeRelic) && !std::memcmp(&untouched,&a.game,sizeof untouched));
            if(j%2) {
                tap(a,Op::BindRelic);
                assert(m.bound(id) && !m.light && !a.act(Op::BindRelic));
                wire(a.game,10);
            }
            a.key(Key::B);
            assert(a.page==Page::Port && a.sheet==1);
            a.key(Key::B);
            assert(a.act(Op::Start) && a.act(Op::Choose,hero) && a.act(Op::Depart));
            assert(a.page==Page::Supplies);
            assert(a.act(Op::Trials) && a.act(Op::ToggleTrial,1) && a.act(Op::Back));
            tap(a,Op::Folio);
            assert(a.page==Page::Folio && a.pages()==2 && a.inspectedRelic()==id);
            if(!(j%2)) {
                tap(a,Op::BindRelic);
                assert(!m.light && m.bound(id) && a.page==Page::Folio && !a.act(Op::BindRelic));
                wire(a.game,10);
            }
            assert(!a.act(branch?Op::Next:Op::Prev) && a.inspectedRelic()==id);
            a.key(Key::B);
            assert(a.page==Page::Supplies && a.orders==Headwind);
            a.key(Key::Y);
            assert(a.takingRelic() && a.inspectedRelic()==id);
            if(j%2)tap(a,Op::TakeRelic);
            else {
                a.key(Key::A);
                assert(!a.active() && a.inspectedRelic()==id);
                assert(a.buttons().items[a.focus].op==Op::TakeRelic);
                a.key(Key::A);
            }
            assert(a.page==Page::Sailing && r.stage==Chart && r.has(id) && r.trials==Headwind && !a.orders);
            wire(a.game);
            assert(a.act(Op::Menu) && a.act(Op::Home) && a.act(Op::Port));
            const auto running=a.game;
            a.key(Key::Y);
            assert(!a.act(Op::TakeRelic) && !std::memcmp(&running,&a.game,sizeof running));
        }
    }
    std::puts("PASS 72 keyboard and touch departures, keep trials, no duplicate charge, port cannot overwrite an active journey");
}
void weather() {
    for(unsigned profile:{unsigned(AnchorProfile),unsigned(CurrentRules)}) {
        auto g=setup();auto& r=g.run;
        r.begin(722,Gunner,g.meta,Calm,NoSupply,profile);
        for(int d=0;d<Leg-1 && r.stage==Chart;++d)
            for(int k=0;k<Lanes;++k)if(r.route[d][k]==Squall){r.day=d;r.enter(k);break;}
        assert(r.stage==Storm);
        int cash=r.gold;
        assert(r.pick(2,g.meta) && r.segmentBonus(Ward)==BoostPerRank);
        assert(r.gold==cash+(profile==AnchorProfile?3:0));
        wire(g,profile==AnchorProfile?9:13);
    }
    std::puts("PASS archived storm silver and live segment upgrade remain distinct");
}
}
int main(){collect();carry();format();controls();weather();}
