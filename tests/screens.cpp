#include "render.hpp"
#include "contracts.hpp"
#include "gate_fixture.hpp"
#include "links_fixture.hpp"
#include "folio_fixture.hpp"
#include "task_fixture.hpp"
#include "career_fixture.hpp"
#include <cassert>
#include <cstdio>
#include <vector>
#include <string>
#include <initializer_list>
using namespace mh;

static void file(const char* group,const char* name,int w,int h,const std::vector<Ink>& data) {
    std::string path="build/frames/"+std::string(group)+name+"."+std::to_string(w)+"x"+std::to_string(h)+".rgba";
    FILE* f=std::fopen(path.c_str(),"wb");
    assert(f && std::fwrite(data.data(),4,w*h,f)==size_t(w*h));
    std::fclose(f);
}
static void shot(const App& a,const char* name) {
    auto l=a.layout;
    int w=l.dual?400:360,h=l.top+l.height;
    std::vector<Ink> image(w*h,Deep);
    if(l.dual)render(a,{image.data(),400,240},{image.data()+240*w+40,320,240,w});
    else renderPhone(a,image.data());
    file(l.dual?"ds-":h==592?"small-":h==840?"tall-":"phone-",name,w,h,image);
}
static void drag(App& a,std::initializer_list<int> cells) {
    for(int n:cells)a.touch(a.dragging?Touch::Move:Touch::Down,a.layout.centerX(n),a.layout.centerY(n)+a.layout.offset());
}
static void screens(int height) {
    App a;
    a.resize(height);a.seed=314159u;
    a.tick(4200);
    shot(a,"title");
    {
        App b;b.resize(height);b.game.meta.mastery[Warden]=2;b.game.meta.light=78;
        assert(b.act(Op::Start) && b.act(Op::Choose,Warden) && b.act(Op::Academy));
        b.key(Key::X);assert(b.page==Page::Arts && b.act(Op::ArtCard,2));
        shot(b,"arts");
        assert(b.act(Op::SetArt));shot(b,"artConfirm");
        assert(b.act(Op::Back) && b.act(Op::TryArt));shot(b,"artTry");
        assert(b.act(Op::Cast));
        drag(b,{0,1,2,3,4,9,8,7,6});shot(b,"artShield");
    }
    {
        App b;b.resize(height);
        assert(b.act(Op::Start) && b.act(Op::Choose,Warden) && b.act(Op::Academy));
        b.key(Key::X);assert(b.act(Op::ArtCard,1) && b.act(Op::TryArt) && b.act(Op::Cast));
        // With an opening anchor and a low cast this path stops one short.
        b.drill.run.mana=3;
        drag(b,{0,1,2,3,4});
        assert(b.drill.run.preview(b.path).blocked==BraceThreshold-1);
        shot(b,"shockPending");
        drag(b,{9,8,7,6});
        assert(b.drill.run.preview(b.path).blocked>=BraceThreshold);
        shot(b,"shockCounter");
    }
    for(int stack:{0,1}) {
        App b;b.resize(height);b.game=artPier(2,RefluxGold,stack);
        assert(b.act(Op::Start) && b.act(Op::Buy,0) && b.page==Page::PayConfirm);
        shot(b,stack?"refluxStack":"reflux");
    }
    {
        App b;b.resize(height);b.game=lighthouse(Warden,1,BlackTide,honorBit(Warden,ShellTask,0)|honorBit(Warden,SpellTask,1));
        assert(b.act(Op::Start));
        shot(b,"tasks-chart");b.key(Key::Cast);
        assert(b.page==Page::Lighthouse);shot(b,"tasks");
        b.key(Key::Down);shot(b,"tasks-shell");
        b.key(Key::Y);assert(b.page==Page::FlagConfirm);shot(b,"flag");
        b.key(Key::A);assert(b.page==Page::Sailing && b.game.run.flag(ShellTask));b.tick(3100);
        shot(b,"tasks-paid");
        {
            auto live=b;taskEncounter(live.game);
            auto& ship=live.game.run;
            auto p=taskStroke(ship,12,true,false);
            shot(live,"order-before");
            auto trial=live;
            trial.key(Key::X);
            assert(trial.options.hasCommission());shot(trial,"order-suggestion");
            trial.key(Key::Y);trial.key(Key::Down);
            assert(trial.comparing && trial.focus==1);shot(trial,"order-comparison");
            trial.key(Key::A);shot(trial,"order-variant");
            live.path=p;shot(live,"order-witness");
            ship.life=1;shot(live,"order-credit");
            live.path=Path{};ship.round=2;shot(live,"order-expired");
        }
        {
            auto alert=a;alert.game=flagChart();auto& m=alert.game.meta;
            m.mastery[Warden]=2;m.light=35;
            m.relicWins[0]=m.relicWins[1]=relicBit(Ram);
            assert(check(alert.game) && alert.act(Op::Start) && alert.act(Op::Tasks) &&
                   alert.act(Op::PickTask,1) && alert.act(Op::OfferFlag));shot(alert,"flag-price");
        }
        b.game=readyTask(ShellTask,Warden,1,BlackTide,true);
        b.game.meta.honors|=honorBit(Warden,ShellTask,0);
        shot(b,"tasks-ready");b.key(Key::Cast);shot(b,"tasks-status");b.key(Key::B);
        taskEncounter(b.game,true);winTask(b.game,false);shot(b,"tasks-prize");
        b.game.run.finish(b.game.meta,false);shot(b,"tasks-end");
        assert(b.act(Op::Logbook));b.key(Key::Cast);assert(b.logOrders);shot(b,"tasks-journal");
        assert(b.act(Op::Back));
        App wallet;wallet.resize(height);wallet.game=cashPier(true);
        assert(wallet.act(Op::Archive) && wallet.act(Op::Logbook) && wallet.act(Op::LogOrders));shot(wallet,"wallet");
        assert(b.act(Op::Home) && b.act(Op::Port) && b.act(Op::Next) && b.act(Op::Next) && b.act(Op::Tasks));
        b.key(Key::Down);shot(b,"tasks-title");
    }
    {
        auto b=a;b.page=Page::Sailing;
        b.game=anchorExample(0);b.focus=b.game.run.choice[b.game.run.day];
        shot(b,"hunt-5");
        assert(b.act(Op::Inspect));shot(b,"hunt-detail");assert(b.act(Op::Back));
        b.game=anchorExample(1);b.focus=0;shot(b,"anchor-gate");
        assert(b.act(Op::Side));shot(b,"anchor-first");
        b.game=anchorExample(2);shot(b,"anchor");
        drag(b,{18,19,20});shot(b,"anchor-three");drag(b,{21});shot(b,"anchor-four");
        b.cancel();drag(b,{6,7,8});shot(b,"anchor-fix");
    }
    {
        auto b=a;b.page=Page::Sailing;
        b.game=raidExample(0,BlackTide,5);b.focus=b.game.run.choice[b.game.run.day];
        shot(b,"raid-hunt");assert(b.act(Op::Inspect));shot(b,"raid-cost");assert(b.act(Op::Back));
        b.game=raidExample(1);b.focus=0;shot(b,"raid-gate");
        b.game=raidExample(2);shot(b,"raid");
        drag(b,{6,7,8});shot(b,"raid-held");
        b.path.cast=true;shot(b,"raid-spent");
        b.cancel();b.game=raidExample(3);
        if(b.game.run.stage==Fight) {
            assert(b.act(Op::Menu) && b.act(Op::Home) && b.act(Op::Archive) && b.act(Op::Logbook));
            shot(b,"raid-log");b.key(Key::Y);shot(b,"raid-detail");
        }
    }
    {
        auto b=a;b.page=Page::Sailing;b.game=linksExample(0);
        auto lift=[&](int n){b.touch(Touch::Up,b.layout.centerX(n),b.layout.centerY(n)+b.layout.offset());};
        drag(b,{0,1,2,3});lift(3);shot(b,"links-short");
        assert(b.path.len==3 && !b.game.run.turns);
        drag(b,{9});lift(9);shot(b,"links-ready");
        drag(b,{3});lift(3);shot(b,"links-paid");
        drag(b,{4,5});shot(b,"links-dive");lift(5);
        assert(b.game.run.dives()==1 && b.game.run.turns==1);
        b.game=linksExample(0);b.strike={};
        b.key(Key::Y);shot(b,"mix-color");b.key(Key::Right);b.key(Key::A);
        assert(b.page==Page::DeckChoice);shot(b,"mix-new");
        b.key(Key::Y);shot(b,"mix-old");b.key(Key::A);
        b.game=linksExample(4);
        assert(b.act(Op::FindStock));shot(b,"seek");
        assert(b.act(Op::ReplaceStock));shot(b,"sought");
    }
    for(int who=0;who<3;++who) {
        auto b=a;
        b.act(Op::Training);b.act(Op::Choose,who);
        b.act(Op::Opponents);b.act(Op::Target,who==Warden?3:who==Gunner?1:4);b.act(Op::Depart);
        auto& r=b.current().run;
        r.mana=5;
        if(who==Corsair)r.add(Invoice);
        for(int i:{0,7,13,20})r.board[i]={Coin,0};
        assert(b.act(Op::Cast));
        if(who==Gunner)shot(b,"mana-ready");
        drag(b,{0,7,13});
        const char* prefix[]={"mana-gunner","mana-warden","mana-corsair"};
        shot(b,prefix[who]);
        assert(r.preview(b.path).cost==6);
        drag(b,{20});
        assert(r.preview(b.path).cost==9);
        if(who==Gunner)shot(b,"mana-high");
        auto cast=b;
        cast.touch(Touch::Up,cast.layout.centerX(20),cast.layout.centerY(20)+cast.layout.offset());
        assert(cast.strike.result.cost==9);
        cast.tick(cast.strike.at+(who==Warden?183:90));
        const char* effects[]={"cast-gunner","cast-warden","cast-corsair"};
        shot(cast,effects[who]);
        cast.tick(cast.strike.at+715);
        const char* tags[]={"tag-gunner","tag-warden","tag-corsair"};
        shot(cast,tags[who]);
        if(who==Corsair) {
            drag(b,{13});
            assert(r.preview(b.path).cost==6);
            b.touch(Touch::Up,b.layout.centerX(13),b.layout.centerY(13)+b.layout.offset());
            b.tick(b.now+2600);shot(b,"mana-refund");
        }
        b.cancel();
    }
    for(int phase=0;phase<3;++phase) {
        auto b=a;
        b.game=gateExample(phase);
        assert(b.act(Op::Start));
        if(phase==2) {
            for(int i:{18,12,6,7,8,14,20,26})assert(b.game.run.push(b.path,i)==None);
            shot(b,"claw-parry");
        }else {
            shot(b,phase?"claw-gate":"claw-risk");
            assert(b.act(Op::Inspect));
            assert(b.act(Op::Side,b.game.run.choice[b.game.run.day]));
            shot(b,phase?"claw-details":"claw-preview");
        }
    }
    {
        auto b=a;b.game=contractPrize();
        assert(b.act(Op::Start));shot(b,"contract-prize");
        b.key(Key::Y);shot(b,"contract-crew");
        b.key(Key::Down);shot(b,"contract-relic");
        b.game.run.gold=6;shot(b,"contract-short");
    }
    {
        auto b=a;
        b.key(Key::X);b.key(Key::Up);shot(b,"locked");
        auto& m=b.game.meta;
        m.flags=1|2|4|8|16|128;m.wins=8;m.voyages=23;m.light=95;m.best=25;
        shot(b,"medals");
        auto lifetime=b;lifetime.game=careerExample();lifetime.key(Key::Cast);
        assert(lifetime.showCareer);shot(lifetime,"career");
        auto test=b;test.key(Key::Y);shot(test,"black-study");
        test.key(Key::A);shot(test,"black-duel");
        b.key(Key::A);shot(b,"black-select");b.key(Key::A);
        assert(b.page==Page::Supplies && b.act(Op::Pack,NoSupply));
        assert(b.game.run.dark());
        shot(b,"black-chart");
        {
            auto demo=b;
            auto& sea=demo.game.run;
            sea.begin(10663u*12001,Gunner,demo.game.meta,High);
            sea.day=2*Leg-1;
            shot(demo,"high-gate");
            sea.day=Stops-2;
            for(int j=2*Leg;j<=sea.day;++j)for(int i=0;i<Lanes;++i)
                if(sea.route[j][i]==Elite)sea.choice[j]=i;
            assert(sea.elitesCleared()==4 && sea.reinforcement().life==(sea.lineup[sea.day][sea.choice[sea.day]]==GhostShip?96:77) && !sea.alertArmor());
            shot(demo,"high-wave");
            auto details=demo;
            assert(details.act(Op::Inspect) && details.act(Op::Side,sea.choice[sea.day]));
            shot(details,"high-preview");
            sea.day=Stops-1;
            shot(demo,"high-finale");
        }
        auto alert=b;auto& hunt=alert.game.run;
        for(int j=2*Leg;j<Stops-1;++j)for(int i=0;i<Lanes;++i)
            if(hunt.route[j][i]==Elite)hunt.choice[j]=i;
        hunt.day=Stops-2;hunt.rescue=-1;hunt.promised=-1;
        const int lane=hunt.choice[hunt.day];
        assert(hunt.reinforcement().level==3 && hunt.node()==Elite);
        shot(alert,"alert-route");assert(alert.act(Op::Inspect));assert(alert.act(Op::Side,lane));
        shot(alert,"alert-preview");assert(alert.act(Op::EnterLane));shot(alert,"alert-fight");
        assert(alert.act(Op::Hint));shot(alert,"alert-ready");
        for(int j=0;j<Leg-1;++j)b.game.run.choice[j]=0;
        b.game.run.day=Stops-1;
        shot(b,"black-finale");
        assert(b.act(Op::Side));shot(b,"black-boss");
    }
    {
        auto b=a;
        b.sdCard=b.layout.dual;
        b.game.run.begin(7917u,Warden,b.game.meta,0);
        b.game.run.enter(0);
        b.game.meta.light=36;
        assert(b.act(Op::Archive));
        shot(b,"archive");
        assert(b.act(Op::Logbook));shot(b,"voyages");
        b.key(Key::Y);assert(b.logDetails);shot(b,"journal-empty");assert(b.act(Op::Back));
        if(b.sdCard) {
            assert(b.act(Op::ExportFile));
            shot(b,"export");
            assert(b.act(Op::Back));
        }
        auto incoming=b.game;
        incoming.run.begin(1789u,Corsair,incoming.meta,0);
        incoming.run.day=27;incoming.meta.light=72;
        char data[SaveSize];
        assert(encode(incoming,data,SaveSize) && b.act(Op::ImportFile));
        b.transferResult(TransferResult::Success,data,sizeof data);
        assert(b.page==Page::ConfirmImport);
        shot(b,"confirm-import");
    }
    {
        auto b=a;
        auto& m=b.game.meta;
        m.wins=m.voyages=m.station=2;m.light=90;m.flags=1|8;
        m.seals[0]=m.seals[1]=1;
        assert(b.act(Op::Start) && b.act(Op::Depart) && b.act(Op::Trials));
        for(int i=0;i<3;++i)assert(b.act(Op::ToggleTrial,i));
        shot(b,"trials");
        assert(b.act(Op::Refits) && b.act(Op::Blueprint,1));shot(b,"refits");
        assert(b.act(Op::Refit) && b.act(Op::Back) && b.act(Op::Back));shot(b,"packs");
        assert(b.act(Op::Pack,FreshDeck) && b.act(Op::Side));shot(b,"double");
        assert(b.act(Op::Hint) && b.act(Op::Fire));b.tick(2000);
        if(b.fighting())shot(b,"headwind");
    }
    a.act(Op::Guide);
    shot(a,"help");a.act(Op::Next);shot(a,"lesson");a.act(Op::Next);shot(a,"keys");
    a.act(Op::Next);shot(a,"guide-camp");a.act(Op::Next);shot(a,"guide-light");a.act(Op::Back);
    {
        auto b=a;
        b.game=folioExample();
        assert(b.act(Op::Port) && b.act(Op::Folio) && b.inspectedRelic()==Ram);
        shot(b,"folio-port");
        assert(b.act(Op::BindRelic) && b.act(Op::Back) && b.act(Op::Back));
        assert(b.act(Op::Start) && b.act(Op::Depart));shot(b,"folio-supplies");
        assert(b.act(Op::Folio) && b.act(Op::InspectRelic,0));
        shot(b,"folio");
        assert(b.act(Op::TakeRelic));shot(b,"heirloom");
        auto& r=b.game.run;
        r.enter(0);r.life=1;
        for(auto& cell:r.board)cell={Shot,0};
        b.path=Path{6,{0,1,2,3,4,5}};
        b.key(Key::Commit);b.tick(b.now+2600);
        assert(r.stage==Prize);
        shot(b,"preclaimed");
        for(int i=1;i<=2;++i) {
            auto carrier=b;
            auto& voyage=carrier.game.run;
            assert(voyage.pick(i,carrier.game.meta));
            voyage.day=Leg-1;
            shot(carrier,i==1?"cargo-powder":"cargo-shield");
            voyage.enter(0);
            voyage.round=i-1;
            shot(carrier,i==1?"powder-ready":"shield-ready");
        }
    }
    a.act(Op::Port);shot(a,"port");a.act(Op::Next);shot(a,"officers");
    a.act(Op::Next);shot(a,"station");a.act(Op::Back);
    a.act(Op::Start);
    for(int i=0;i<3;++i) {
        a.act(Op::Choose,i);a.act(Op::Book);
        shot(a,("book"+std::to_string(2*i)).c_str());a.act(Op::Next);
        shot(a,("book"+std::to_string(2*i+1)).c_str());a.act(Op::Back);
    }
    a.game.meta.station=2;a.act(Op::Depart);shot(a,"supplies");
    {
        auto b=a;
        b.who=Corsair;b.game.meta.selected[Corsair]=3;
        b.game.meta.level[2]=2;
        shot(b,"supplies-feint");
        b.game.meta.refits=TrialMask;b.orders=Shortage;
        shot(b,"supplies-shortage");
    }
    a.act(Op::Back);a.game.meta.station=0;a.act(Op::Back);
    {
        auto b=a;
        b.act(Op::Training);b.act(Op::Opponents);
        shot(b,"opponents");
        b.act(Op::Target,5);shot(b,"practice-final");
        b.act(Op::PracticeTide);shot(b,"practice-tide");
        b.act(Op::Ship);shot(b,"practice-loadout");b.act(Op::Back);
        assert(b.act(Op::Depart));shot(b,"practice-duel");
        for(int j=0;b.fighting() && j<40;++j) {
            assert(b.act(Op::Hint) && b.act(Op::Fire));
            b.tick(b.now+2100);
        }
        assert(b.page==Page::Debrief);shot(b,"practice-end");
    }
    {
        auto b=a;
        b.act(Op::Training);b.act(Op::Choose,Warden);b.act(Op::Opponents);
        b.act(Op::Target,6);b.act(Op::Depart);
        for(int i=0;i<400;++i) {
            prepareDrill(b.drill,Warden,6,false,i);
            assert(b.act(Op::Hint));
            if(b.options.count>=4)break;
            b.cancel();
        }
        assert(b.options.count>=3);shot(b,"plan-base");
        assert(b.act(Op::Compare));shot(b,"plans");
        b.key(Key::Down);shot(b,"plans-focus");
        assert(b.act(Op::UsePlan));shot(b,"plan-alt");
    }
    for(int target=LessonPage;target<Lessons;++target) {
        auto b=a;
        b.act(Op::Training);b.act(Op::Choose,Warden);b.act(Op::Opponents);
        assert(b.act(Op::MoreTargets) && b.act(Op::Target,target));
        if(target==LessonPage) {
            shot(b,"practice-more");
            auto pick=b;
            assert(pick.act(Op::Target,DrawSlot));
            shot(pick,"practice-draw");
        }
        assert(b.act(Op::Depart));
        auto& fight=b.drill.run;
        const char* names[]={"puffer","jelly","boxer","ship","snail","eel","gull"};
        static_assert(sizeof names/sizeof names[0]==Lessons-LessonPage,"Name each opponent on page two");
        std::string id=names[target-LessonPage];
        if(fight.enemy==Jelly || fight.enemy==Boxer) {
            assert(b.act(Op::Hint) && b.act(Op::Fire));
            b.tick(b.now+2400);
        }
        assert(b.fighting());shot(b,id.c_str());
        assert(b.act(Op::Hint));shot(b,(id+"-answer").c_str());
        if(fight.enemy==1 || fight.enemy==2) {
            assert(b.act(Op::Fire));
            b.tick(b.now+2400);
            assert(b.fighting());shot(b,(id+"-second").c_str());
            if(fight.enemy==1)assert(fight.interrupted);
            else {
                assert(b.act(Op::Hint));shot(b,"gull-risk");
                assert(b.act(Op::Fire));b.tick(b.now+2400);
                assert(fight.diveBonus()==6);shot(b,"gull-dive");
                assert(b.act(Op::Hint) && fight.preview(b.path).deflected==6);shot(b,"gull-return");
                assert(b.act(Op::Fire) && !fight.recoverable);
                b.tick(b.now+2400);
                assert(b.act(Op::Menu) && b.act(Op::Review));shot(b,"gull-log");
            }
        }
        if(fight.enemy==Jelly && b.options.count>1) {
            assert(b.act(Op::Compare));shot(b,"drain-options");
        }
    }
    for(int target:{6,7}) {
        auto b=a;
        b.act(Op::Training);b.act(Op::Choose,Warden);b.act(Op::Opponents);
        b.act(Op::Target,target);b.act(Op::Depart);
        shot(b,target==6?"bite":"ink");
        b.act(Op::Hint);shot(b,target==6?"bite-response":"ink-response");
        b.act(Op::Fire);b.tick(b.now+2400);
        assert(b.act(Op::Menu) && b.act(Op::Review));shot(b,target==6?"bite-log":"ink-log");
    }
    {
        auto b=a;
        b.act(Op::Training);b.act(Op::SwitchExercise);shot(b,"long-select");
        b.act(Op::Depart);shot(b,"long");
        b.act(Op::Hint);shot(b,"long-answer");
        b.act(Op::Fire);shot(b,"long-clear");
        b.act(Op::SwitchExercise);shot(b,"danger");
        b.act(Op::Hint);shot(b,"danger-check");
        b.act(Op::Mix);shot(b,"danger-new");
        assert(b.act(Op::Follow));shot(b,"danger-steps");
        while(!b.completeTrace())b.act(Op::TraceNext);
        shot(b,"danger-answer");
        b.act(Op::Fire);shot(b,"danger-clear");
    }
    a.act(Op::Training);shot(a,"lesson-select");a.act(Op::Choose,Corsair);a.act(Op::Depart);
    {
        auto b=a;shot(b,"trace-menu");assert(b.act(Op::Follow));shot(b,"trace");
        for(int i=1;i<=b.example.len;++i) {
            b.act(Op::TraceNext);b.tick(b.now+350);
            if(i==3)shot(b,"trace-cannon");
            if(i==4)shot(b,"trace-crab");
            if(i==5)shot(b,"trace-link");
        }
        shot(b,"trace-done");
    }
    a.act(Op::Hint);shot(a,"example");a.act(Op::Fire);shot(a,"practice");
    a.act(Op::Review);shot(a,"drill-review");a.act(Op::Back);
    a.act(Op::Home);
    a.act(Op::Start);shot(a,"select");a.act(Op::Depart);
    shot(a,"fork");
    for(int n:{Hunt,Market,Squall,Wreck,Haven,Beacon,Gate,Finale}) {
        auto b=a;
        auto& r=b.game.run;
        r.day=n==Gate?2*Leg-1:n==Finale?Stops-1:2*Leg;
        if(!r.atGate()){r.route[r.day][0]=n;r.lineup[r.day][0]=5;}
        r.hp=19;r.kit=ShieldKit;r.gold=19;r.add(Anchor);
        assert(b.act(Op::Inspect));shot(b,("ahead"+std::to_string(n)).c_str());
    }
    assert(a.act(Op::Side));shot(a,"battle");
    {
        auto b=a;
        auto& r=b.current().run;
        drag(b,{14});shot(b,"crab-study");assert(b.inspectingCrab());
        {
            auto c=b;
            const auto plan=c.crabGuide.example;
            assert(plan.len==c.crabGuide.path.len+3);
            for(int i=0;i<plan.len-3;++i)drag(c,{plan.cell[i]});
            assert(c.path.last()==14 && c.crabGuide.example.len==plan.len);
            shot(c,"crab-next");
        }
        b.cancel();
        r.board[14].hp=8;
        r.board[7]={Shot,0};r.captain=Warden;
        drag(b,{18,12,13});shot(b,"crab-extend");
        drag(b,{14});shot(b,"crab-weak");
        b.touch(Touch::Up,b.layout.centerX(14),b.layout.centerY(14)+b.layout.offset());
        assert(!r.round && b.inspectingCrab());
        shot(b,"crab-retry");
        drag(b,{18,12,13,7});shot(b,"crab-ready");
        drag(b,{14});shot(b,"crab-bridge");
        assert(r.preview(b.path).kills==1);
    }
    {
        auto b=a;
        auto& t=b.game.run;
        t.captain=Warden;
        t.hp=23;
        t.day=Leg-1;t.arrive();
        assert(b.act(Op::VisitRest) && b.act(Op::RestChoice,Improve) && b.act(Op::Tune,Ward));
        assert(b.act(Op::DepartCamp));
        t.day=2*Leg-1;t.arrive();
        assert(b.act(Op::VisitRest) && b.act(Op::RestChoice,Improve));
        shot(b,"tune-twice");
        assert(b.act(Op::Tune,Ward));
        b.tick(8600);shot(b,"tuned-twice");
        assert(b.act(Op::DepartCamp) && b.act(Op::Side,0));
        t.layout(true);
        t.enemy=0;t.life=t.maxLife=42;
        t.add(Tank);
        shot(b,"shield-zero");
        drag(b,{18,12,13,14,15,22,23,17});
        auto f=t.preview(b.path);
        assert(f.shield==16 && f.blocked==8 && f.reserve==6);
        shot(b,"shield-twice");
        b.touch(Touch::Up,b.layout.centerX(17),b.layout.centerY(17)+b.layout.offset());
        assert(t.bank==6 && t.openingShield()==6);
        b.tick(11000);shot(b,"shield-carry");
        t.upgrades[Coin]=1;t.upgrades[Shot]=1;t.upgrades[Fix]=1;
        t.add(Anchor);t.add(Keel);t.hp=9;
        shot(b,"multi-boost");
    }
    {
        auto b=a;
        auto& t=b.game.run;
        t.hp=25;
        t.life=t.maxLife=55;
        t.board[0]=t.board[1]=t.board[2]=t.board[3]=t.board[4]={Fix,0};
        drag(b,{0,1,2,3,4});shot(b,"repairs");
        t.add(Tinkerer);t.add(Carpenter);t.upgrades[Fix]=1;
        shot(b,"tinkerer");
        b.touch(Touch::Up,b.layout.centerX(4),b.layout.centerY(4)+b.layout.offset());
        b.act(Op::Menu);shot(b,"review-menu");b.key(Key::X);
        shot(b,"repair-report");
    }
    drag(a,{18,12,13});shot(a,"ready");
    {
        auto b=a;
        b.game.run.hp=1;shot(b,"lethal");
        {
            auto c=b;c.game.run.add(Bell);
            assert(c.game.run.preview(c.path).rescued);shot(c,"bell");
            c=b;c.game.run.captain=Corsair;c.game.run.gold=10;c.game.run.add(Insurance);
            assert(c.game.run.preview(c.path).insured);shot(c,"insurance");
        }
        b.touch(Touch::Up,b.layout.centerX(13),b.layout.centerY(13)+b.layout.offset());
        assert(b.peril && !b.game.run.round);
        shot(b,"peril");
    }
    drag(a,{14});shot(a,"bridge");
    {
        auto b=a;
        for(int i=0;i<Cells;++i)if(!b.path.has(i))
            b.game.run.board[i]={Piece(i%2+2*(i/N%2)),0};
        shot(b,"no-bridge");
        drag(b,{15});shot(b,"dead-end");
    }
    drag(a,{21});shot(a,"short");
    drag(a,{28,35});shot(a,"attack");
    a.touch(Touch::Up,a.layout.centerX(35),a.layout.centerY(35)+a.layout.offset());
    a.tick(4300);shot(a,"projectile");
    a.tick(5900);shot(a,"prize");
    {
        auto b=a;
        b.game.meta.light=9;
        assert(b.act(Op::Roll));shot(b,"redraft");
        assert(b.act(Op::Light));shot(b,"confirm-light");
        assert(b.act(Op::PayLight));b.tick(9000);shot(b,"refreshed");
    }
    a.act(Op::Pick);
    shot(a,"map");
    a.act(Op::Menu);shot(a,"pause");a.act(Op::Home);shot(a,"resume");a.act(Op::Start);
    auto& r=a.game.run;
    {
        auto b=a;
        auto& t=b.game.run;
        t.hp=18;t.gold=22;t.day=Leg-1;shot(b,"gate");t.arrive();
        shot(b,"camp");
        auto insured=b;
        auto& ship=insured.game.run;
        ship.captain=Corsair;ship.add(Insurance);ship.gold=18;
        ship.offers[0]=Medic;ship.offers[1]=Keg;ship.offers[2]=Ledger;
        shot(insured,"insurance-ready");
        assert(insured.act(Op::Buy,1) && insured.page==Page::PayConfirm && ship.gold==18);
        shot(insured,"insurance-payment");
        auto full=insured;
        full.game.run.add(Ledger);full.game.run.add(Purser);full.game.run.add(Treasury);
        shot(full,"cash");
        assert(insured.act(Op::PayGold) && ship.gold==6);
        insured.tick(9900);shot(insured,"insurance-below");
        ship.gold=10;ship.insured=1;shot(insured,"insurance-used");
        b.act(Op::DepartCamp);shot(b,"leave");
        b.act(Op::VisitRest);shot(b,"rest");b.act(Op::RestChoice,Improve);
        shot(b,"tune");b.act(Op::Tune,Fix);b.act(Op::Buy,2);b.tick(9400);shot(b,"rested");
        b.act(Op::DepartCamp);shot(b,"second");
        t.day=2*Leg-1;t.arrive();shot(b,"beacon");
        t.hp=t.maxhp;b.act(Op::VisitRest);shot(b,"full");
        assert(!b.act(Op::RestChoice,Repairs));
        b.act(Op::RestChoice,Provisions);b.act(Op::DepartCamp);
        t.day=24;t.beacon=2;
        t.route[t.day][0]=Wreck;t.route[t.day][1]=Hunt;t.route[t.day][2]=Elite;
        t.lineup[t.day][2]=9;
        t.scout();shot(b,"pursuit");
        auto wreck=b;
        for(int i=0;i<Lanes;++i)if(t.route[t.day][i]==Wreck)wreck.act(Op::Side,i);
        shot(wreck,"last-wreck");
        for(int i=0;i<Lanes;++i)if(t.route[t.day][i]==Elite)b.act(Op::Side,i);
        shot(b,"armored");
    }
    for(int n=1;n<=4;++n) {
        r.stage=Chart;r.route[1][0]=n;
        a.act(Op::Side);
        shot(a,n==1?"salvage":n==2?"storm":n==3?"trade":"dock");
    }
    {
        auto b=a;auto& u=b.game.run;
        u.day=2*Leg+7;u.stage=Chart;u.gold=38;
        int lane=0;while(lane<Lanes && u.route[u.day][lane]!=Market)++lane;
        assert(b.act(Op::Side,lane) && u.stage==Trade);
        for(int i=0;i<CommonCount;++i)if(!perks[i].tier)u.add(i);
        u.offer();shot(b,"import");
        for(int i=0;i<CommonCount;++i)u.add(i);
        u.kit=PowderKit;u.offer();shot(b,"market-reserve");
    }
    r.stage=Chart;r.day=4;r.route[4][0]=Elite;
    a.act(Op::Side);r.add(Copper);r.add(Figurehead);r.add(Cartographer);
    a.act(Op::Menu);a.act(Op::Ship);shot(a,"roster");
    a.act(Op::Back);a.act(Op::Retire);shot(a,"retire");a.act(Op::Back);a.act(Op::Resume);
    shot(a,"elite");
    for(int i=0;i<FoeCount;++i) {
        r.enemy=i;
        r.life=r.maxLife=foes[i].hull;
        shot(a,("foe"+std::to_string(i)).c_str());
    }
    {
        App b=a;
        auto& t=b.game.run;
        t.day=2*Leg-1;t.stage=Chart;t.captain=Warden;
        b.act(Op::Side,0);
        b.strike={};
        t.tier[1]=2;t.tier[2]=2;t.hp=29;
        shot(b,"giant");
        t.round=1;
        t.layout(true);
        t.board[14].hp=8;
        t.add(Keg);t.add(Anchor);t.add(Scarab);t.add(Chainshot);
        shot(b,"slam");
        drag(b,{18,12,13,14,15,22,23,17});
        auto parry=t.preview(b.path);
        assert(parry.parried==Rebound && parry.counter>Rebound);
        shot(b,"parry");
        b.touch(Touch::Up,b.layout.centerX(17),b.layout.centerY(17)+b.layout.offset());
        for(int ms:{38,112,198,295,366,440,531,664,995,1000}) {
            b.tick(b.strike.at+ms);
            shot(b,("impact"+std::to_string(ms)).c_str());
        }
        b.tick(14500);
        shot(b,"pincer");
        assert(b.act(Op::Menu) && b.act(Op::Review));
        b.key(Key::Y);
        assert(b.page==Page::Replay);
        for(int j=0;j<Playback::Steps;++j) {
            b.tick(b.now+(j?Playback::Slice:1100u));
            assert(b.replay.step()==j);
            shot(b,("replay"+std::to_string(j)).c_str());
        }
        b.key(Key::B);
        for(int j=0;j<b.pages();++j) {
            shot(b,("review"+std::to_string(j)).c_str());
            if(j+1<b.pages())assert(b.act(Op::Next));
        }
        b.key(Key::B);b.key(Key::B);
        assert(b.fighting());
        b.cancel();
        b.strike={};
        auto visit=[&](int day,int n) {
            t.stage=Chart;t.day=day;
            int lane=0;while(lane<t.lanes() && t.route[day][lane]!=n)++lane;
            if(lane>=t.lanes()){lane=0;t.route[day][lane]=n;}
            t.enter(lane);
        };
        visit(6,Escort);t.stage=Prize;t.offer();t.life=0;
        shot(b,"escort");
        for(int i=0;i<ItemCount;++i)t.add(i);
        visit(2*Leg,Hunt);t.stage=Prize;t.hp=t.maxhp;t.life=0;t.offer();
        shot(b,"last-supplies");
        t.stage=Chart;t.day=2*Leg+5;
        shot(b,"empty-chart");
        visit(2*Leg+5,Squall);shot(b,"storm-lamps");
        visit(2*Leg+7,Wreck);shot(b,"rescue-lamps");
    }
    for(int enemy:{6,9}) {
        App b=a;
        auto& t=b.game.run;
        b.strike={};
        t.begin(1913u,Gunner,b.game.meta,false);
        t.day=2*Leg;t.hp=23;t.gold=39;
        int side=0;while(side<3 && t.route[t.day][side]!=(enemy==6?Hunt:Elite))++side;
        assert(side<3);
        t.lineup[t.day][side]=enemy;
        t.enter(side);t.round=enemy==9?1:2;
        t.ensureResponse();
        shot(b,enemy==9?"crash":"pursuit");
        for(int len=0;len<3;++len) {
            auto links=t.links(b.path);
            int j=0;while(j<Cells && !links.lit[j])++j;
            assert(j<Cells && t.push(b.path,j)==None);
        }
        b.suggested=true;
        shot(b,enemy==9?"brace":"lure");
        assert(b.act(Op::Fire) && b.act(Op::Menu) && b.act(Op::Review));
        shot(b,enemy==9?"brace-log":"lure-log");
    }
    r.stage=Chart;r.day=Stops-1;
    shot(a,"finale");a.act(Op::Side);
    shot(a,"boss");
    r.life=r.maxLife/2+6;r.round=1;shot(a,"warning");
    // Take an actual turn into the heavy attack, including the refill.
    r.hp=r.maxhp;
    assert(a.act(Op::Hint) && a.act(Op::Fire));
    a.tick(11900);
    assert(r.action()==Fury && r.links(Path{}).count);
    shot(a,"fury");
    r.life=1;
    a.act(Op::Hint);a.act(Op::Fire);
    a.tick(13900);shot(a,"end");
    assert(r.stage==End);
    a.key(Key::Y);assert(a.page==Page::Logbook);shot(a,"end-journal");
    a.key(Key::Y);assert(a.logDetails);shot(a,"end-defense");
    a.key(Key::B);assert(a.page==Page::Sailing);
    a.key(Key::X);assert(a.page==Page::Review);shot(a,"end-review");
}
int main() {
    for(int h:{0,592,720,840})screens(h);
    for(bool banner:{false,true}) {
        int w=banner?256:192,h=banner?128:192;
        std::vector<Ink> image(w*h);
        badge({image.data(),w,h},banner);
        file("",banner?"banner":"icon",w,h,image);
    }
    puts("PASS screen rendering at 3DS, 360x592, 360x720 and 360x840");
}
