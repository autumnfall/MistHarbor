#include "app.hpp"

namespace mh {
Layout::Layout(int phoneHeight) {
    dual=phoneHeight==0;
    width=dual?320:Width;
    pitch=dual?38:limit((phoneHeight-264)/N,54,58);
    height=dual?240:N*pitch+66;
    top=dual?240:limit(phoneHeight,MinHeight,MaxHeight)-height;
    board={dual?6:(width-N*pitch)/2,dual?6:4,pitch*N,pitch*N};
}
int Layout::cell(int x,int y) const {
    return board.contains(x,y)?(x-board.x)/pitch+(y-board.y)/pitch*N:-1;
}
void Buttons::add(Rect rect,Op op,int option,bool enabled) {
    if(count<int(sizeof items/sizeof *items)) items[count++]={rect,op,option,enabled};
}
int Buttons::hit(int x,int y) const {
    for(int i=0;i<count;++i) if(items[i].rect.contains(x,y))return i;
    return -1;
}
int Buttons::find(Op op,int option) const {
    for(int i=0;i<count;++i) if(items[i].op==op && items[i].option==option)return i;
    return -1;
}
int App::pages() const {
    if(page==Page::Logbook)return hi(1,game.entries());
    if(page==Page::Folio)return folioFrom==Page::Port?6:2;
    if(page==Page::Review)return hi(1,(strike.report.entries()+Report::PerPage-1)/Report::PerPage);
    if(page==Page::Inventory)return hi(1,(current().run.count()+3)/4+int(!training && current().run.navRules()));
    if(page==Page::Help)return helpFrom==Page::Paused && !current().run.manaRules()?5:9;
    if(page==Page::Codex)return 2;
    return 3;
}

Buttons App::buttons() const {
    Buttons b;
    const auto& r=current().run;
    const bool ds=layout.dual;
    const int w=layout.width, h=layout.height;
    const int edge=ds?8:14, gap=ds?5:8, inner=w-2*edge;
    const int bar=ds?32:46, bottom=h-bar-edge;
    // A row can be divided into equally spaced buttons. Text and input share these bounds.
    auto row=[&](int y,int height,Op op,int i=0,int n=1,int arg=0,bool enabled=true) {
        int left=(inner+gap)*i/n;
        int right=(inner+gap)*(i+1)/n-gap;
        b.add({edge+left,y,right-left,height},op,arg,enabled);
    };
    auto foot=[&](Op op,int i=0,int n=1,bool enabled=true) {row(bottom,bar,op,i,n,0,enabled);};
    auto stack=[&](int start,int end,int i,int n,Op op,int arg=0,bool enabled=true) {
        int pitch=(end-start+gap)/n;
        row(start+i*pitch,pitch-gap,op,0,1,arg,enabled);
    };
    switch(page) {
    case Page::Home: {
        int start=ds?8:28, tile=ds?48:76;
        row(start,tile,Op::Start);
        row(start+tile+gap,ds?39:58,Op::Training);
        int y=start+tile+gap*2+(ds?39:58);
        row(y,ds?39:58,Op::Port,0,2);
        row(y,ds?39:58,Op::Guide,1,2);
        for(int j=0;j<2;++j)row(y+(ds?39:58)+gap,ds?30:44,Op::Sound,j,3,1<<j);
        row(y+(ds?39:58)+gap,ds?30:44,Op::Archive,2,3);
        row(ds?184:297,ds?48:79,Op::Medals);
        break;
    }
    case Page::Medals:
        for(int i=0;i<TideCount;++i)stack(ds?35:60,bottom-gap,i,TideCount,Op::SeaRecord,i);
        foot(Op::Back,0,3);
        foot(Op::TryGuardian,1,3);
        foot(Op::SelectTide,2,3,!active() && sheet<=game.meta.lastTide());
        b.add({edge,ds?3:8,w/4-2*edge,ds?28:44},Op::Career,0,true);
        break;
    case Page::Archive:
        stack(edge,bottom-gap,0,3,Op::ExportFile);
        stack(edge,bottom-gap,1,3,Op::ImportFile);
        stack(edge,bottom-gap,2,3,Op::UndoImport);
        foot(Op::Back,0,2);
        foot(Op::Logbook,1,2);
        break;
    case Page::Logbook:
        foot(Op::Prev,0,4,sheet>0);
        foot(Op::Next,1,4,sheet+1<pages());
        foot(Op::ExportCsv,2,4,game.entries()>0);
        foot(Op::Back,3,4);
        if(game.entries()) {
            const int y=bottom-(ds?40:63),size=ds?33:50;
            const bool jobs=game.run.taskRules() || game.meta.hasOrders();
            row(y,size,Op::LogDetails,0,jobs?2:1);
            if(jobs)row(y,size,Op::LogOrders,1,2);
        }
        break;
    case Page::ConfirmImport:case Page::ConfirmExport:
        foot(Op::Back,0,2);
        foot(page==Page::ConfirmImport?Op::Replace:Op::WriteFile,1,2);
        break;
    case Page::Select:
        for(int i=0;i<3;++i)stack(edge,bottom-gap,i,3,Op::Choose,i);
        if(training && !duel()) {
            foot(Op::Back,0,5);
            foot(Op::Opponents,1,5);
            foot(Op::SwitchExercise,2,5);
            foot(Op::Book,3,5);
            foot(Op::Depart,4,5);
        }else if(!training) {
            foot(Op::Back,0,5);
            foot(Op::Difficulty,1,5,game.meta.highTide());
            foot(Op::Book,2,5);
            foot(Op::Academy,3,5);
            foot(Op::Depart,4,5);
        }else {
            foot(Op::Back,0,4);
            foot(Op::Opponents,1,4);
            foot(Op::Book,2,4);
            foot(Op::Depart,3,4);
        }
        break;
    case Page::Opponents:{
        const int first=target/LessonPage*LessonPage;
        const int n=lo(LessonPage,PracticeSlots-first);
        int pitch=(bottom-edge)/((n+1)/2);
        for(int i=0;i<n;++i)row(edge+pitch*(i/2),pitch-gap,Op::Target,i%2,2,first+i);
        foot(Op::Back,0,5);
        foot(Op::MoreTargets,1,5);
        foot(Op::PracticeTide,2,5,duel());
        foot(Op::Ship,3,5);
        foot(Op::Depart,4,5);
        break;
    }
    case Page::Supplies:{
        const int n=game.meta.wins?4:3;
        if(!game.meta.station)stack(edge,bottom-gap,0,1,Op::Pack,NoSupply);
        else for(int i=0;i<=game.meta.station;++i)stack(edge,bottom-gap,i,game.meta.station+1,Op::Pack,i+1);
        foot(Op::Back,0,n);
        foot(Op::Academy,1,n);
        foot(Op::Folio,2,n);
        if(n==4)foot(Op::Trials,3,n);
        break;
    }
    case Page::Folio:
        for(int i=0;i<3;++i)stack(edge,bottom-gap,i,3,Op::InspectRelic,i);
        foot(Op::Prev,0,4,sheet>0);
        foot(Op::Next,1,4,sheet+1<pages());
        if(takingRelic())foot(Op::TakeRelic,2,4);
        else foot(Op::BindRelic,2,4,game.meta.canBind(inspectedRelic()));
        foot(Op::Back,3,4);
        break;
    case Page::Trials:
        for(int i=0;i<TrialCount;++i)stack(edge,bottom-gap,i,TrialCount,Op::ToggleTrial,i);
        foot(Op::Back,0,3);
        foot(Op::ClearTrials,1,3,orders!=0);
        foot(Op::Refits,2,3);
        break;
    case Page::Refits:
        for(int i=0;i<TrialCount;++i)stack(edge,bottom-gap,i,TrialCount,Op::Blueprint,i);
        foot(Op::Back,0,2);
        foot(Op::Refit,1,2,game.meta.canRefit(blueprint));
        break;
    case Page::Academy:
        for(int i=0;i<Courses;++i)stack(edge,bottom-gap,i,Courses,Op::Topic,i);
        foot(Op::Prev,0,5,sheet>0);
        foot(Op::Next,1,5,sheet<2);
        foot(Op::Arts,2,5);
        foot(Op::Learn,3,5,game.meta.eligible(topicId()));
        foot(Op::Back,4,5);
        break;
    case Page::Arts:
        for(int i=0;i<SpellForms;++i)stack(edge,bottom-gap,i,SpellForms,Op::ArtCard,i);
        foot(Op::Prev,0,5,sheet>0);
        foot(Op::Next,1,5,sheet<2);
        foot(Op::TryArt,2,5);
        foot(Op::SetArt,3,5,maySetArt());
        foot(Op::Back,4,5);
        break;
    case Page::ArtConfirm:
        foot(Op::Back,0,2);
        foot(Op::TrainArt,1,2,game.meta.canTrain(sheet,artSlot));
        break;
    case Page::Port:{
        const int n=3;
        for(int i=0;i<n;++i) {
            int id=sheet*3+i;
            if(id==Buildings)stack(edge,bottom-gap,i,n,Op::Refits);
            else stack(edge,bottom-gap,i,n,Op::Level,id,game.meta.cost(id)>=0 && game.meta.light>=game.meta.cost(id));
        }
        foot(Op::Prev,0,5,sheet>0);
        if(sheet==2)foot(Op::Tasks,1,5);
        else foot(Op::Next,1,5,sheet+1<pages());
        foot(Op::Academy,2,5);
        foot(Op::Folio,3,5);
        foot(Op::Back,4,5);
        break;
    }
    case Page::Help: case Page::Inventory: case Page::Codex:
        if(fitting()) {
            foot(Op::Prev,0,4,sheet>0);
            foot(Op::Next,1,4,sheet+1<pages());
            foot(Op::Loadout,2,4);
            foot(Op::Back,3,4);
            break;
        }
        foot(Op::Prev,0,3,sheet>0);
        foot(Op::Next,1,3,sheet+1<pages());
        foot(Op::Back,2,3);
        break;
    case Page::Review:
        foot(Op::Prev,0,4,sheet>0);
        foot(Op::Next,1,4,sheet+1<pages());
        foot(Op::Back,3,4);
        foot(Op::Replay,2,4,strike.shown);
        break;
    case Page::Replay: {
        const Op controls[]={Op::PreviousBeat,Op::Play,Op::NextBeat,Op::Back};
        for(int j=0;j<4;++j) {
            const bool enabled=j==0?replay.step()>0:j!=2 || replay.step()+1<Playback::Steps;
            if(ds)b.add({240,8+j*57,74,51},controls[j],0,enabled);
            else row(bottom,bar,controls[j],j,4,0,enabled);
        }
        break;
    }
    case Page::MixColor:{
        const int step=(bottom-edge)/2;
        for(int i=0;i<4;++i)row(edge+step*(i/2),step-gap,Op::SetColor,i%2,2,i);
        foot(Op::Back);
        break;
    }
    case Page::DeckChoice:
        if(ds) {
            b.add({240,48,74,60},Op::CompareDeck);
            b.add({240,126,74,60},Op::KeepDeck);
        }else {
            foot(Op::CompareDeck,0,2);
            foot(Op::KeepDeck,1,2);
        }
        break;
    case Page::StockChoice:
        for(int i=0;i<3;++i)stack(edge,bottom-gap,i,3,Op::ChooseStock,i,r.seekChoices(i)!=0);
        foot(Op::Back,0,2);
        foot(Op::ReplaceStock,1,2,r.seekChoices(focus)!=0);
        break;
    case Page::Contracts:
        for(int slot=0;slot<2;++slot)
            stack(edge,bottom-gap,slot,2,Op::SelectContract,slot,r.contract(slot)>=0);
        foot(Op::Back,0,2);
        foot(Op::SignContract,1,2,r.contract(focus)>=0 && r.gold>=Run::contractFee(focus));
        break;
    case Page::Lighthouse:
        for(int i=0;i<3;++i)stack(edge,bottom-gap,i,3,Op::PickTask,i);
        if(tasksFrom==Page::Port) {
            foot(Op::Prev,0,3,sheet>0);
            foot(Op::Next,1,3,sheet<2);
            foot(Op::Back,2,3);
        }else if(newTask()) {
            foot(Op::Back,0,3);
            foot(Op::SignTask,1,3);
            foot(Op::OfferFlag,2,3,buyFlag());
        }else foot(Op::Back);
        break;
    case Page::FlagConfirm:
        foot(Op::Back,0,2);
        foot(Op::RaiseFlag,1,2,buyFlag());
        break;
    case Page::PayConfirm:
        foot(Op::Back,0,2);
        foot(Op::PayGold,1,2);
        break;
    case Page::LightConfirm:
        row(h/2,bar,Op::Back,0,2);
        row(h/2,bar,Op::PayLight,1,2);
        break;
    case Page::RestArea:
        for(int i=0;i<3;++i)stack(edge,bottom-gap,i,3,Op::RestChoice,i+1,r.canRest(i+1));
        foot(Op::Back);
        break;
    case Page::Tuning:{
        const int step=(bottom-edge)/2;
        const int order[]={Shot,Ward,Fix,Coin};
        for(int i=0;i<4;++i)row(edge+step*(i/2),step-gap,Op::Tune,i%2,2,order[i],
            !r.manaRules() || order[i]!=Coin || r.coinBoost()<ExtraCap);
        foot(Op::Back);
        break;
    }
    case Page::LeaveConfirm:
        row(h/2,bar,Op::VisitRest,0,2);
        row(h/2,bar,Op::SailNow,1,2);
        foot(Op::Back);
        break;
    case Page::Paused:
        stack(edge,bottom-gap,0,5,Op::Resume);
        stack(edge,bottom-gap,1,5,training && !duel()?Op::Reselect:Op::Ship);
        stack(edge,bottom-gap,2,5,Op::Guide);
        stack(edge,bottom-gap,3,5,Op::Home);
        stack(edge,bottom-gap,4,5,training?Op::Again:Op::Retire);
        for(int j=0;j<2;++j)row(bottom,bar,Op::Sound,j,strike.shown?3:2,1<<j);
        if(strike.shown)foot(Op::Review,2,3);
        break;
    case Page::Retire:
        row(h/2,bar,Op::Back,0,2);
        row(h/2,bar,Op::Confirm,1,2);
        break;
    case Page::Debrief:
        if(duel()) {
            int pitch=(bottom-h/3)/2;
            row(h/3,pitch-gap,Op::Again,0,2);
            row(h/3,pitch-gap,Op::NewBoard,1,2);
            if(testingArt()) {
                row(h/3+pitch,pitch-gap,Op::ChangeArt,0,2,-1);
                row(h/3+pitch,pitch-gap,Op::ChangeArt,1,2,1);
            }else {
                row(h/3+pitch,pitch-gap,Op::Opponents,0,2);
                row(h/3+pitch,pitch-gap,Op::Reselect,1,2);
            }
        }else {
            int pitch=(bottom-h/3)/2;
            row(h/3,pitch-gap,Op::Again,0,2);
            row(h/3,pitch-gap,Op::SwitchExercise,1,2);
            row(h/3+pitch,pitch-gap,Op::Reselect,0,2);
            row(h/3+pitch,pitch-gap,Op::Opponents,1,2);
        }
        row(bottom,bar,Op::Home,0,2);
        row(bottom,bar,Op::Review,1,2);
        break;
    case Page::RouteDetails:
    case Page::Sailing:
        switch(r.stage) {
        case Fight: {
            if(comparing) {
                const int y=ds?45:66;
                for(int i=0;i<options.count;++i)stack(y,bottom-gap,i,options.count,Op::Plan,i);
                foot(Op::ClosePlans,0,2);foot(Op::UsePlan,1,2);
                break;
            }
            const bool choose=suggested && options.count>1;
            const bool escape=peril && r.shuffle>0;
            const bool intro=training && !duel() && !path.len && !inspectingCrab() &&
                (studying(LastChance)?!r.shuffle:r.shuffle==1);
            Op actions[6];
            int slots=0;
            if(tracing()) {
                actions[slots++]=Op::Fire;
                actions[slots++]=Op::TraceNext;
                actions[slots++]=Op::TraceBack;
                actions[slots++]=Op::Cancel;
            }else if(continueTouch()) {
                actions[slots++]=Op::Fire;
                // The first crab is a safe stopping point. A player who
                // changes aim can return to it without erasing the opening.
                actions[slots++]=r.netJump(path,path.len)?Op::Cancel:Op::TraceBack;
                if(!castingNet())actions[slots++]=Op::Cancel;
            }else {
                actions[slots++]=suggested?Op::Fire:Op::Hint;
                if(choose)actions[slots++]=Op::Compare;
                else if(escape)actions[slots++]=Op::Mix;
                if(intro || (suggested && !peril))actions[slots++]=Op::Follow;
                actions[slots++]=(suggested || inspectingCrab())?Op::Cancel:Op::Mix;
            }
            if(r.manaRules() && !inspectingCrab())actions[slots++]=Op::Cast;
            actions[slots++]=Op::Menu;
            for(int i=0;i<slots;++i) {
                const Op op=actions[i];
                bool enabled=op==Op::Mix?r.shuffle>0 && (!path.len || peril):
                             op==Op::Fire?(tracing()?completeTrace():!continueTouch() || r.preview(path).valid()):
                             op==Op::TraceNext?!completeTrace():op!=Op::TraceBack || path.len;
                if(ds) {
                    int step=slots==6?38:slots==5?46:slots==4?57:76;
                    b.add({240,8+i*step,74,step-6},op,0,enabled);
                }else row(bottom,bar,op,i,slots,0,enabled);
            }
            break;
        }
        case Chart: {
            const int count=r.lanes();
            const int start=ds?32:56;
            for(int i=0;i<count;++i)stack(start,bottom-gap,i,count,Op::Side,i);
            if(page==Page::RouteDetails) {
                foot(Op::Back,0,2);
                foot(Op::EnterLane,1,2);
            }else {
                const int n=r.canSign() || r.task()?4:3;
                foot(Op::Ship,0,n);
                foot(Op::Inspect,1,n);
                if(n==4)foot(Op::Tasks,2,n);
                foot(Op::Menu,n-1,n);
            }
            break;
        }
        case Prize: case Trade: case Camp:
            for(int i=0;i<3;++i) {
                bool available=r.stage==Prize?r.canPick(i):r.canPurchase(i);
                stack(r.stage==Prize?(ds?27:47):edge,bottom-gap,i,3,
                    r.stage==Prize?Op::Pick:Op::Buy,i,available);
            }
            if(r.stage==Camp) {
                foot(Op::VisitRest,0,5,r.rest==NotRested);
                foot(Op::Roll,1,5,!r.marketRoll && r.gold>=r.draftFee() && r.alternative());
                foot(r.canSeek()?Op::FindStock:Op::Ship,2,5);
                foot(Op::Menu,3,5);
                foot(Op::DepartCamp,4,5);
            }else if(r.stage==Trade) {
                const int n=r.canSeek()?5:4;
                row(bottom,bar,Op::Buy,0,n,3,r.canPurchase(3));
                foot(Op::Roll,1,n,!r.marketRoll && r.gold>=r.draftFee() && r.alternative());
                if(n==5)foot(Op::FindStock,2,n);
                foot(Op::Menu,n-2,n);
                foot(Op::Pick,n-1,n);
            }else if(!r.alternative() && !r.marketRoll && !r.lightRoll) {
                const bool contract=r.contracts();
                foot(Op::Ship,0,contract?3:2);
                if(contract)foot(Op::Contracts,1,3);
                foot(Op::Menu,contract?2:1,contract?3:2);
            } else {
                foot(Op::Roll,0,3,!r.marketRoll && !r.lightRoll && r.gold>=r.draftFee() && r.alternative());
                foot(Op::Light,1,3,game.meta.light>0 && r.canUseLight());
                foot(Op::Menu,2,3);
            }
            break;
        case Dock: case Salvage: case Storm: case SignalTower:
            for(int i=0;i<3;++i)stack(edge,bottom-gap,i,3,Op::Pick,i,r.canPick(i));
            foot(Op::Ship,0,2);foot(Op::Menu,1,2);
            break;
        case End:{
            const bool journal=!training && game.entries();
            const int n=2+strike.shown+journal;
            foot(Op::Home,0,n);
            foot(Op::Reselect,1,n);
            if(strike.shown)foot(Op::Review,2,n);
            if(journal)foot(Op::Logbook,n-1,n);
            break;
        }
        default:break;
        }
        break;
    }
    return b;
}
} // namespace mh
