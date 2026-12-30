#include "app.hpp"

namespace mh {

const char* const exerciseName[Exercises]={"破蟹续连","十格长连","洗牌脱险"};

const Lesson drillTargets[Lessons]={
    {0,0,Hunt,"一笔入门"}, {Leg-1,3,Gate,"破蟹卸甲"},
    {Leg+6,9,Elite,"修理减伤"}, {2*Leg-1,8,Gate,"连盾反弹"},
    {2*Leg,6,Hunt,"金币诱饵"}, {Stops-1,10,Finale,"打断重压"},
    {2*Leg,5,Hunt,"化解猛咬"}, {2*Leg,4,Hunt,"击破墨爪"},
    {Leg+6,Puffer,Hunt,"三炮避刺"}, {Leg+6,Jelly,Hunt,"防止吸潮"},
    {Leg+6,Boxer,Elite,"换色闪拳"}, {2*Leg+6,GhostShip,Elite,"续连破雾"},
    {6,7,Elite,"四连凿壳"}, {Leg+6,1,Hunt,"打断放电"}, {Leg+6,2,Hunt,"守住金币"}
};

// Use a separate game and a repeatable board for each lesson. This runs the
// same encounter, forecast, shuffle and resolution code as a real voyage.
void prepareDrill(Game& g,int who,int target,int high,unsigned board) {
    g=Game{};
    target=limit(target,0,Lessons-1);
    const auto& lesson=drillTargets[target];
    auto& r=g.run;
    if(!target) {
        r.begin(20261226u,who,g.meta,0);
        r.hp=10;r.enter(0);
        return;
    }
    g.meta.voyages=g.meta.wins=1;
    if(high==BlackTide)g.meta.flags=1<<(who+3);
    // Each opening was checked with all three captains in all tides. Even
    // a strong captain sees the signature attack and has a winning line.
    static constexpr unsigned firstBoard[TideCount][Lessons]={
        {0,144,139,145,152,2921,0,2,21,112,4,14,39,15,34},
        {0,144,144,821,152,3065,1,2,21,113,5,44,26,15,35},
        {0,1868,105,10832,193,14136,1,4,21,10,5,88,26,15,5}
    };
    const unsigned opening=firstBoard[limit(high,Calm,BlackTide)][target];
    // Practise the choice between casting to stop the first swell and
    // saving mana to repel the second hit. No early elite victories here.
    const bool flask=(target==3 || target==5) && high;
    if(flask)g.meta.station=1;
    r.begin(20261226u+target*97u+(opening+board)*10663u,who,g.meta,high,flask?FreshDeck:NoSupply);
    r.day=lesson.day;r.gold=25;
    // No fictitious prior victories in a drill. Show the first elite or
    // the unreduced Black Tide guardian independently of the map seed.
    if(r.dark() || r.risingTide())for(int j=r.day/Leg*Leg;j<r.day;++j)
        r.choice[j]=r.route[j][0]==Elite?1:0;
    r.add(Compass);r.add(Anchor);r.add(Grapnel);r.add(Powder);
    r.add(who==Gunner?Fuse:who==Warden?Ram:GoldPlate);
    if(target>=2 && target<12) {
        r.add(Keg);
        if(target==4){r.add(Figurehead);r.add(Carpenter);}
        r.add(Medic);r.add(Chainshot);
        r.upgrades[Shot]=1;
    }
    if(target==3 || target==5) {
        r.add(Scarab);r.add(Sharpshooter);r.add(Boarding);r.add(Sailcloth);
        r.upgrades[Ward]=1;
    }
    if(target==4 || (target>=6 && target<12)) {
        r.add(Sailcloth);r.add(Scarab);
        if(target!=4)r.add(Figurehead);
    }
    // At full black-tide pressure the drill has no prior victories or
    // shipyard levels. Give it extra hull and one rescue to teach repeated parries.
    if(target==3 && high){r.add(Figurehead);r.add(Bell);}
    if(lesson.enemy==GhostShip && r.hard)r.add(Lamp);
    if(target==5) {
        r.add(Figurehead);r.add(Harpooner);r.add(Cartographer);
        r.add(Firebrand);r.add(Sextant);r.add(Carpenter);r.add(Net);
        if(high) {
            r.add(Purser);r.add(Pearl);r.add(Bell);r.add(Sailmaker);
            r.upgrades[Ward]=2;
        }
        if(r.hard==High) {
            r.add(Keel);r.add(Treasury);r.add(Lamp);r.add(Copper);
        }
        if(r.dark()) {
            r.add(Keel);r.add(GunnerMate);r.add(Treasury);r.add(Lamp);
            r.add(Tinkerer);r.add(Copper);
        }
        r.upgrades[Shot]=2;
    }
    int lane=0;
    while(lane<r.lanes() && r.route[r.day][lane]!=lesson.node)++lane;
    // A lesson has a fixed day for scaling even if this particular chart
    // puts the matching fork a station earlier or later.
    if(lane==r.lanes()){lane=0;r.route[r.day][lane]=lesson.node;}
    r.lineup[r.day][lane]=lesson.enemy;
    r.enter(lane);
}

const char* reason(Signal s) {
    switch(s) {
    case NeedThree:return "每段至少连 3 枚同色图块";
    case Different:return "击破甲板蟹后才能换色";
    case Occupied:return "不能重复选格，沿原路退回可撤销";
    case NeedShot:return "连满 3 枚炮弹，再击破甲板蟹";
    case TooTough:return "炮伤不足，再多连些炮弹";
    case TooFar:return "只能连相邻的格子，可以斜连";
    case AfterCrab:return "甲板蟹已破，可以换色续连";
    case Full:return "已连满整个棋盘";
    case NeedCoins:return "铁甲蟹需要连满 4 金";
    default:return "";
    }
}

// Flags in the low byte, a one-shot cue in the high byte. Time the
// response to the impact animation without saving transient sound events.
int App::audioCommand() {
    if(!(game.audio&Effects))cue=after=Theme;
    if(after!=Theme && now-firedAt>=350) {
        if(now-firedAt<950)cue=after;
        after=Theme;
    }
    const int command=game.audio|(int(cue)<<8);
    cue=Theme;
    return command;
}
void App::audioUnavailable() {
    game.audio=0;
    cue=after=Theme;
    dirty=true;
    say("音频暂不可用，已切回静音");
}

bool App::load(const void* data,int len) {
    if(!decode(game,data,len))return false;
    training=false;trialHero=-1;practiceHigh=Calm;target=0;
    transfer=Transfer::None;fromBackup=false;incoming={};
    cue=after=Theme;
    strike={};
    dirty=saveError=false;
    setPage(Page::Home);
    return true;
}
namespace {
bool sameProgress(const Game& a,const Game& b) {
    auto l=reinterpret_cast<const unsigned char*>(&a);
    auto r=reinterpret_cast<const unsigned char*>(&b);
    for(size_t i=0;i<sizeof(Game);++i)if(l[i]!=r[i])return false;
    return true;
}
}
bool App::pendingCopy(void* bytes,int size) const {
    return transfer==Transfer::Apply && page==Page::ConfirmImport && encode(incoming,bytes,size);
}
void App::transferResult(TransferResult result,const void* bytes,int size) {
    const auto request=transfer;
    if(request==Transfer::None)return;
    transfer=Transfer::None;
    if(result!=TransferResult::Success) {
        if(result==TransferResult::Cancelled)say("已取消，当前进度不变");
        else if(result==TransferResult::Conflict)say("另一窗口已存档，请先导出再重新打开");
        else if(result==TransferResult::Invalid)say("存档格式不符或已损坏，进度未变");
        else if(result==TransferResult::Missing)say(request==Transfer::Undo?"还没有导入前的存档":
            sdCard?"未找到 import.sav":"没有找到存档");
        else say(request==Transfer::Csv?"战报导出失败，进度未变":request==Transfer::Export?"导出失败，请检查可用空间":
                 request==Transfer::Apply?"写入失败，保留当前进度":"无法读入存档，进度未变");
        return;
    }
    if(request==Transfer::Csv) {
        say(sdCard?"已导出到 voyages.csv":"已生成战报表格");
        return;
    }
    if(request==Transfer::Export) {
        if(page==Page::ConfirmExport)setPage(Page::Archive);
        say(sdCard?"已导出到 export.sav":"已生成存档副本");
        return;
    }
    if(request==Transfer::Import || request==Transfer::Undo) {
        // Parse into an isolated preview. In particular, declining to load an
        // old v1/v2 save must never migrate or replace the current slot.
        Game proposal{};
        if(!decode(proposal,bytes,size)) {
            say("存档格式不符或已损坏，进度未变");
            return;
        }
        // A file from another device cannot unmute this one.
        proposal.audio=game.audio;
        if(sameProgress(proposal,game)) {
            say("这份存档和当前进度相同");
            return;
        }
        fromBackup=request==Transfer::Undo;
        incoming=proposal;
        setPage(Page::ConfirmImport);
        return;
    }
    if(request==Transfer::Apply && page==Page::ConfirmImport) {
        // The platform has durably saved the old slot, then the new one.
        game=incoming;incoming={};
        strike={};after=cue=Theme;
        saved(true);
        setPage(Page::Home);
        say(fromBackup?"已恢复原进度，当前声音设置不变":"导入成功，已备份原进度");
        fromBackup=false;
    }
}
void App::saved(bool success) { saveError=dirty=!success; }
void App::recoveryNotice(bool backup) {
    say(backup?"已恢复备用存档":"存档损坏，未能恢复航程");
}
void App::changed() { if(!training)dirty=true; }
void App::say(const char* text) { notice=text;noticeAt=now; }
void App::cancel() {
    dragging=suggested=outside=false;
    held=hover=-1;
    path.clear();example.clear();pausedPath=false;
    rejected=None;
    crabGuide={};missedBy=0;
    if(comparing)focus=0;
    options.count=selectedPlan=0;
    comparing=peril=false;
}
void App::resize(int phoneHeight) {
    cancel();
    layout=Layout(phoneHeight);
}
void App::setPage(Page p) {
    if(p!=Page::Debrief)after=Theme;
    cancel();
    page=p;
    focus=sheet=0;
    notice=nullptr;
    if(p==Page::Home)orders=0;
    if(p==Page::Home && training) {
        // A drill shares the animation buffer, never the voyage's combat report.
        strike={};
        training=false;trialHero=-1;loadout=0;
    }
    if(p==Page::Logbook){focus=3;logDetails=logOrders=false;}
    if(p==Page::Select) {
        if(duel())previewDrill();
        focus=who;
    }
    if(p==Page::Opponents)focus=target%LessonPage;
    if(p==Page::Medals){showCareer=false;sheet=focus=active()?game.run.hard:game.meta.lastTide();}
    if(p==Page::RestArea && !current().run.canRest(Repairs))focus=1;
    if(p==Page::Help)focus=1;
    if(p==Page::Inventory || p==Page::Codex || p==Page::Review)focus=fitting()?3:2;
}
void App::selectTarget(int index) {
    if(index==DrawSlot) {
        // Keep the practice bag outside both the save and the board RNG.
        static_assert(Lessons<32,"One bit per lesson");
        if(drawCount==Lessons-1) {drawn=0;drawCount=0;}
        const int avoid=drawCount?0:lastDraw;
        const int remaining=Lessons-1-drawCount-(avoid!=0);
        uint32_t x=seed^now^((drawn+1)*0x9e3779b9u);
        x^=x<<13;x^=x>>17;x^=x<<5;
        int pick=int(x%unsigned(remaining));
        for(int i=1;i<Lessons;++i) {
            if(i==avoid || (drawn&(1u<<i)))continue;
            if(pick) {--pick;continue;}
            lastDraw=i;
            drawn|=1u<<i;
            ++drawCount;
            break;
        }
    }
    if(index!=target || index==DrawSlot)practiceBoard=0;
    target=index;
    focus=index%LessonPage;
    previewDrill();
}
const char* App::loadoutName() const {
    static const char* const sets[]={"原装","炮线","守备","轮换","跳帮","蓄能","领航"};
    return sets[loadout];
}
void App::previewDrill() {
    if(duel() || exercise==Basic) {
        const int hero=testingArt()?trialHero:who;
        prepareDrill(drill,hero,target==DrawSlot?lastDraw:target,practiceHigh,practiceBoard);
        auto& r=drill.run;
        const int slot=testingArt()?artSlot:chosenForm(hero);
        if(slot) {
            // Only the sandbox owns this skill. Leave the real harbor,
            // including its selected captain and account balance, alone.
            drill.meta.mastery[hero]=r.mastery=2;
            drill.meta.light=ArtPrice;
            drill.meta.train(hero,slot);
            r.form=slot;
        }
        if(testingArt()) {
            // Give each captain the same opening paths for all slots. Four
            // cannonballs reach a crab, then gold or shields are in range.
            r.mana=6;
            if(!practiceBoard) {
                for(auto& tile:r.board)if(tile.type==Crab)tile={Fix,0};
                for(int i=0;i<4;++i){r.board[i]={Shot,0};r.board[6+i]={Ward,0};}
                r.board[4]={Crab,4};
                r.board[5]=r.board[11]=r.board[17]={Coin,0};
            }
        }
        // Optional presets only exist in the isolated practice game. They
        // never affect the voyage, a practice draw, or a fresh board's RNG.
        if(duel() && loadout) {
            constexpr int sets[][3]={
                {Calibrator,Keeper,FoldMap},{Sentinel,Helm,Hourglass},{Engineer,Keeper,Smelter},
                {Boarding,GunnerMate,Diver},{Purser,Pearl,Smelter},{Helmsman,Compass,Net}
            };
            for(int id:sets[loadout-1])drill.run.add(id);
            drill.run.mana=drill.run.openingMana();
        }
        return;
    }
    drill={};
    auto& r=drill.run;
    const bool danger=exercise==LastChance;
    r.begin(danger?19u:20261227u,who,drill.meta,0);
    r.day=2*Leg;
    r.route[r.day][0]=danger?Elite:Hunt;
    r.lineup[r.day][0]=danger?GhostShip:1;
    r.enter(0);
    if(danger) {
        // An actual ghost ship opening: every legal line sinks at ten HP.
        // The regular shuffle, using the unmodified RNG, provides a way out.
        r.hp=10;
    }else {
        // Familiar geometry, but the iron crab needs one more cannon.
        r.hp=16;
        r.layout(true);r.board[14].hp=8;
        r.board[24]=r.board[30]=r.board[34]={Shot,0};
    }
}
bool App::achieved() const {
    const auto& f=strike.result;
    if(!training || duel() || !strike.shown || !f.hull)return false;
    if(exercise==LastChance)return drill.run.mixed!=0;
    if(exercise==LongChain)return f.combo && strike.path.len>=10;
    return f.combo!=0;
}
void App::enter(int supply) {
    if(training) {
        previewDrill();
        responses=warnings=0;
    } else {
        game.run.begin(seed,who,game.meta,hard,supply,CurrentRules,orders);
        orders=0;
        seed=seed*1664525u+1013904223u;
    }
    cursor=studying(LongChain)?30:18;
    strike={};
    setPage(Page::Sailing);
    changed();
}

bool App::spend(Op op,int option,int index) {
    auto& g=current();
    auto& r=g.run;
    const bool approve=op==Op::PayGold;
    if(approve) {
        op=payment.action;option=payment.slot;
        setPage(payment.back());
        focus=payment.origin;
        if(op==Op::SignContract)focus=option;
        // Never spend on a replacement offer or debit an old quote.
        const auto list=buttons();
        index=list.find(op,op==Op::SignContract?0:option);
        if(index<0 || !list.items[index].enabled)return false;
    }else if(op==Op::SignContract)option=focus;
    const int fee=op==Op::Roll?r.draftFee():op==Op::Buy?r.price(option):Run::contractFee(option);
    const int id=op==Op::SignContract?r.contract(option):op==Op::Buy && option<3?r.offers[option]:-1;
    if(approve) {
        if(id!=payment.item || fee!=payment.fee || r.gold!=payment.balance)return false;
    }else if(r.warnsPayment(fee,id)) {
        payment={op,option,fee,id,r.gold,op==Op::SignContract?focus:index};
        setPage(Page::PayConfirm);
        focus=1;
        return true;
    }
    if(op==Op::Roll) {
        if(!r.reroll())return false;
        focus=0;
    }else if(op==Op::SignContract) {
        if(!r.acceptContract(option,g.meta))return false;
        strike={};
        setPage(Page::Sailing);
        cue=Cash;
        say("签约完成，本次航程生效");
    }else {
        const bool service=r.service(option);
        if(!r.purchase(option))return false;
        cue=Cash;
        say(option==3?"修理完成":!service?"已加入船队":option==2?"灯油已入舱，本局灯火 +1":"下战补给已备好");
    }
    changed();
    return true;
}

bool App::act(Op op,int option) {
    if(transfer!=Transfer::None)return false;
    const Buttons list=buttons();
    int index=list.find(op,option);
    if(index<0)return false;
    if(!list.items[index].enabled) {
        if(op==Op::Tune)say("首段回蓝已满，换一项整备");
        else if(op==Op::Fire && tracing())say("跟连尚未完成，按青色编号继续");
        else if(op==Op::TraceBack)say("还没有选格，可退出跟连");
        else if(op==Op::TraceNext)say("已连完，确认预览后点出手");
        else if(op==Op::PracticeTide)say("一笔入门使用平潮，选择海兽可切换难度");
        else if(op==Op::SelectTide)say(active()?"本次航程尚未结束，仍可试打首领":
            sheet==BlackTide?"通关涨潮后解锁黑潮":"任意船长通关后解锁涨潮");
        else if(op==Op::Difficulty)say("首次通关后解锁涨潮难度");
        else if(op==Op::SignContract)say("金币不足，可返回领取免费补给");
        else if(op==Op::SelectContract)say("这一栏已没有可签约对象");
        else if(op==Op::OfferFlag || op==Op::RaiseFlag)say(!unlockFlag()?"先免费接取，完成本船长的同名委托":"港口灯火不足，可免费接取");
        else if(op==Op::SetArt || op==Op::TrainArt)say(game.meta.knowsArt(sheet,artSlot)?"已装备这个主动技能":
            game.meta.mastery[sheet]<2?"先将对应船长室升到 2 级，可免费试用":"灯火不足，可先免费试用");
        else if(op==Op::Learn)say(game.meta.marks[topicId()]<syllabus[topicId()].marks?
            "按条件赢下战斗，每海域每项记一次":"灯火不足，可先出港积攒灯火");
        else if(op==Op::BindRelic) {
            const auto& m=game.meta;
            const int id=inspectedRelic();
            say(m.bound(id)?"已解锁，在出港补给页选择预领":
                m.relicMarks(id)<2?"携带它击败两位不同首领来集印":
                !m.station?"请先建造补给站":"灯火不足，可先出港积攒灯火");
        }
        else if(op==Op::Level)say(game.meta.cost(option)<0?"已升至最高等级":"灯火不足，出港狩猎可赚取灯火");
        else if(op==Op::ChooseStock || op==Op::ReplaceStock)say("本栏没有可换的联动商品");
        else if(op==Op::Mix)say(path.len && !peril?"请先撤回当前连线":"本场洗牌次数已用完");
        else if(op==Op::Pick && current().run.stage==SignalTower)say("已备好该补给，可选择其他选项");
        else if(op==Op::RestChoice || (op==Op::Pick && (option==2 || current().run.stage==Dock)))
            say("船体已满，可以选择其他补给");
        else if(op==Op::Pick)say(current().run.stage==Storm && current().run.classic && current().run.offers[0]<0?"没有可打捞的遗物":"船体不足，不能冒险");
        else if(op==Op::Buy && option<3 && current().run.spentAtSea)say("商船限购 1 件，可继续修理");
        else if(op==Op::Buy && current().run.service(option))
            say(option==current().run.kit-1?"已备好该补给":"金币不足");
        else if(op==Op::Buy)say(option==3 && current().run.hp==current().run.maxhp?
            "船体已满":option<3 && current().run.offers[option]<0?"已售空":"金币不足");
        else if(op==Op::Roll) {
            const auto& r=current().run;
            say(r.stage==Camp && r.spent?"须在购物前重选":r.marketRoll || r.lightRoll?"本组已重选":!r.alternative()?"没有新的可选奖励":"金币不足");
        }else if(op==Op::Light) {
            const auto& r=current().run;
            say(r.lightRoll?"本组已用过灯火":!r.alternative()?"没有新选项，不消耗灯火":
                !r.canUseLight()?"请先用免费次数或金币重选":"港口没有可用的灯火");
        }else if(op==Op::VisitRest)say("本港已完成免费休整");
        return false;
    }
    notice=nullptr;
    if(strike.shown)strike.settled=true;
    cue=Click;
    auto& g=current();
    auto& r=g.run;
    switch(op) {
    case Op::Start:
        if(active()) {
            cursor=18;
            setPage(Page::Sailing);
        } else {
            who=g.meta.lastCaptain;
            hard=Calm;
            setPage(Page::Select);
        }
        break;
    case Op::Training:
        drawn=0;lastDraw=drawCount=0;
        training=true;target=0;practiceHigh=Calm;practiceBoard=0;exercise=Basic;loadout=0;
        who=Gunner;
        setPage(Page::Select);
        break;
    case Op::Opponents:exercise=Basic;previewDrill();setPage(Page::Opponents);break;
    case Op::SwitchExercise:
        exercise=(exercise+1)%Exercises;
        if(page==Page::Debrief)enter();
        break;
    case Op::Target:selectTarget(option);break;
    case Op::MoreTargets:selectTarget(target<LessonPage?LessonPage:0);break;
    case Op::PracticeTide:practiceHigh=(practiceHigh+1)%TideCount;previewDrill();break;
    case Op::NewBoard:++practiceBoard;enter();break;
    case Op::Loadout:
        loadout=(loadout+1)%7;
        previewDrill();
        sheet=0;focus=2;
        break;
    case Op::Sound:
        game.audio^=option;
        if(option==Effects)cue=Click;
        dirty=true;
        break;
    case Op::Archive:setPage(Page::Archive);break;
    case Op::Logbook:logbookFrom=page;setPage(Page::Logbook);break;
    case Op::LogDetails:logDetails=!logDetails;logOrders=false;break;
    case Op::LogOrders:logOrders=!logOrders;logDetails=false;break;
    case Op::ExportCsv:transfer=Transfer::Csv;break;
    case Op::ExportFile:
        if(sdCard)setPage(Page::ConfirmExport);
        else transfer=Transfer::Export;
        break;
    case Op::WriteFile:transfer=Transfer::Export;break;
    case Op::ImportFile:transfer=Transfer::Import;break;
    case Op::UndoImport:transfer=Transfer::Undo;break;
    case Op::Replace:transfer=Transfer::Apply;break;
    case Op::Port:setPage(Page::Port);break;
    case Op::Tasks:{
        tasksFrom=page;
        taskLane=focus<r.lanes()?focus:0;
        mission=page==Page::Sailing && r.task()?r.task():SwiftTask;
        setPage(Page::Lighthouse);
        focus=mission-1;
        if(tasksFrom==Page::Port)sheet=active()?r.captain:g.meta.lastCaptain;
        break;
    }
    case Op::PickTask:mission=option+1;focus=option;break;
    case Op::OfferFlag:
        if(!buyFlag())return false;
        setPage(Page::FlagConfirm);focus=1;
        break;
    case Op::SignTask:case Op::RaiseFlag:
        if(!newTask() || !r.enlist(g.meta,mission,op==Op::RaiseFlag))return false;
        setPage(Page::Sailing);focus=taskLane;
        changed();
        say(op==Op::RaiseFlag?"战旗已升起，本海战斗生效":"本海委托已接取，首领战前完成目标");
        break;
    case Op::Folio:{
        folioFrom=page;
        folioSheet=sheet;
        const int hero=folioFrom==Page::Port?(active()?r.captain:g.meta.lastCaptain):who;
        setPage(Page::Folio);
        // Go directly to a relic that can be used, or to one nearest
        // the next seal. Resolve ties in display order.
        int best=-1;
        for(int k=0;k<PerCaptain;++k) {
            const int id=branchItem(hero,k/3,k%3);
            const bool unlocked=g.meta.bound(id);
            const bool ready=g.meta.canBind(id);
            const int rank=(folioFrom==Page::Port?
                (ready?8:unlocked?0:4):(unlocked?8:ready?4:0))+g.meta.relicMarks(id);
            if(rank>best) {
                sheet=(folioFrom==Page::Port?hero*2:0)+k/3;
                folioSlot=focus=k%3;
                best=rank;
            }
        }
        break;
    }
    case Op::InspectRelic:folioSlot=focus=option;break;
    case Op::BindRelic:{
        const int id=inspectedRelic();
        if(!g.meta.bindRelic(id))return false;
        focus=folioSlot;
        changed();
        say(folioFrom==Page::Port?"已解锁，可在出港时预领":"已解锁，选预领启航即可携带");
        break;
    }
    case Op::TakeRelic:
        if(!takingRelic() || active() || training)return false;
        enter(relicPack(inspectedRelic()));
        break;
    case Op::Academy:
        academyFrom=page;academySheet=sheet;
        setPage(Page::Academy);
        sheet=academyFrom==Page::Port?(active()?r.captain:g.meta.lastCaptain):who;
        topic=focus=hi(0,g.meta.selected[sheet]-1);
        break;
    case Op::Arts:{
        const int hero=sheet;
        setPage(Page::Arts);
        sheet=hero;
        focus=artSlot=g.meta.forms[sheet];
        break;
    }
    case Op::ArtCard:artSlot=focus=option;break;
    case Op::SetArt:
        if(g.meta.knowsArt(sheet,artSlot)) {
            if(!g.meta.equip(sheet,artSlot))return false;
            changed();
            focus=artSlot;
            say("已换技能，下次出港生效");
        }else {
            const int hero=sheet;
            setPage(Page::ArtConfirm);
            sheet=hero;
        }
        break;
    case Op::TrainArt:{
        const int hero=sheet;
        if(!g.meta.train(hero,artSlot))return false;
        changed();
        setPage(Page::Arts);
        sheet=hero;
        focus=artSlot;
        say("已学会并装备，下次出港生效");
        break;
    }
    case Op::TryArt:
        trialHero=sheet;training=true;target=3;practiceHigh=Calm;practiceBoard=0;exercise=Basic;loadout=0;
        enter();
        break;
    case Op::ChangeArt:
        artSlot=(artSlot+option+SpellForms)%SpellForms;
        enter();
        break;
    case Op::Trials:setPage(Page::Trials);break;
    case Op::ToggleTrial:orders^=trialBit(option);focus=option;break;
    case Op::ClearTrials:orders=0;focus=0;break;
    case Op::Refits:
        refitFrom=page;
        blueprint=page==Page::Trials && focus<TrialCount?focus:0;
        setPage(Page::Refits);
        focus=blueprint;
        break;
    case Op::Blueprint:blueprint=focus=option;break;
    case Op::Refit:{
        const bool bought=g.meta.plans&trialBit(blueprint);
        if(!g.meta.refit(blueprint))return false;
        changed();
        focus=blueprint;
        say(!bought?"已改装，下次出港生效":g.meta.refits&trialBit(blueprint)?
            "已换为改装补给，下次出港生效":"已换回原装，下次出港生效");
        break;
    }
    case Op::Topic:topic=focus=option;break;
    case Op::Learn:{
        const int id=topicId();
        const bool studied=g.meta.knows(id);
        if(!g.meta.study(id))return false;
        changed();
        focus=topic;
        say(!g.meta.selected[sheet]?"已卸下，下次出港生效":studied?
            "已换装，下次出港生效":"已学会并装备，下次出港生效");
        break;
    }
    case Op::Medals:setPage(Page::Medals);break;
    case Op::SeaRecord:sheet=focus=option;break;
    case Op::Career:showCareer=!showCareer;break;
    case Op::SelectTide:
        hard=sheet;who=game.meta.lastCaptain;
        for(int i=0;i<3 && game.meta.marked(who,hard);++i)who=(who+1)%3;
        setPage(Page::Select);break;
    case Op::TryGuardian:
        drawn=0;lastDraw=drawCount=0;
        training=true;practiceHigh=sheet;target=5;exercise=Basic;practiceBoard=0;loadout=0;
        who=game.meta.lastCaptain;
        previewDrill();setPage(Page::Opponents);
        break;
    case Op::Review:helpFrom=page;setPage(Page::Review);break;
    case Op::Replay:
        replay={0,sheet,true};setPage(Page::Replay);
        break;
    case Op::PreviousBeat:case Op::NextBeat:replay.seek(op==Op::NextBeat?1:-1);break;
    case Op::Play:replay.toggle();break;
    case Op::Guide:helpFrom=page;setPage(Page::Help);break;
    case Op::Choose:who=focus=option;break;
    case Op::Difficulty:hard=(hard+1)%(g.meta.lastTide()+1);break;
    case Op::Book:setPage(Page::Codex);break;
    case Op::Depart:
        if(!training && prepareSupplies())setPage(Page::Supplies);
        else enter();
        break;
    case Op::Again:enter();break;
    case Op::Pack:enter(option);break;
    case Op::Reselect:who=r.captain;hard=r.hard;setPage(Page::Select);break;
    case Op::Back:
        if(page==Page::Replay) {
            replay.running=false;
            setPage(Page::Review);
            sheet=replay.reportPage;
        }else if(page==Page::Logbook) {
            setPage(logbookFrom);
            if(page==Page::Archive)focus=4;
        }else if(page==Page::Lighthouse) {
            setPage(tasksFrom);
            if(page==Page::Port){sheet=2;focus=buttons().find(Op::Tasks);}
            else focus=taskLane;
        }else if(page==Page::FlagConfirm) {
            setPage(Page::Lighthouse);
            focus=mission-1;
        }else if(page==Page::Folio) {
            setPage(folioFrom);
            sheet=folioSheet;
            focus=hi(0,buttons().find(Op::Folio));
        }else if(page==Page::Trials) {
            setPage(Page::Supplies);
        }else if(page==Page::Refits) {
            setPage(refitFrom);
            if(page==Page::Port)sheet=focus=2;
            if(page==Page::Trials)focus=blueprint;
        }else if(page==Page::ArtConfirm || page==Page::Arts) {
            const int hero=sheet;
            setPage(page==Page::ArtConfirm?Page::Arts:Page::Academy);
            sheet=hero;
            if(page==Page::Arts)focus=artSlot;
            else {topic=hi(0,g.meta.selected[sheet]-1);focus=buttons().find(Op::Arts);}
        }else if(page==Page::Academy) {
            setPage(academyFrom);
            sheet=academySheet;
        }else if(page==Page::PayConfirm) {
            setPage(payment.back());
            focus=payment.origin;
        }else if(page==Page::RouteDetails) {
            const int lane=focus;
            setPage(Page::Sailing);
            focus=lane;
        }else if(page==Page::ConfirmImport || page==Page::ConfirmExport) {
            incoming={};fromBackup=false;
            setPage(Page::Archive);
        }else if(page==Page::Help || page==Page::Inventory || page==Page::Review)setPage(helpFrom);
        else if(page==Page::Codex || page==Page::Supplies || page==Page::Opponents)setPage(Page::Select);
        else if(page==Page::MixColor || page==Page::StockChoice || page==Page::Contracts || page==Page::LightConfirm || page==Page::RestArea || page==Page::LeaveConfirm)setPage(Page::Sailing);
        else if(page==Page::Tuning)setPage(Page::RestArea);
        else if(page==Page::Retire)setPage(Page::Paused);
        else setPage(Page::Home);
        break;
    case Op::Level:
        if(!game.meta.buy(option))return false;
        changed();
        say("建设完成，下次出港生效");
        break;
    case Op::Prev:case Op::Next:
        sheet+=op==Op::Prev?-1:1;
        if(page==Page::Port)focus=0;
        if(page==Page::Folio)focus=folioSlot=0;
        if(page==Page::Academy)topic=focus=hi(0,g.meta.selected[sheet]-1);
        if(page==Page::Arts)artSlot=focus=g.meta.forms[sheet];
        break;
    case Op::Menu:setPage(Page::Paused);break;
    case Op::Resume:setPage(Page::Sailing);break;
    case Op::Ship:helpFrom=page;setPage(Page::Inventory);break;
    case Op::Home:
        if(testingArt()) {
            const int hero=trialHero;
            training=false;trialHero=-1;strike={};
            setPage(Page::Arts);
            sheet=hero;focus=artSlot;
        }else setPage(Page::Home);
        break;
    case Op::Retire:setPage(Page::Retire);break;
    case Op::Confirm:
        r.finish(g.meta,false);
        strike={};
        setPage(Page::Sailing);
        changed();
        break;
    case Op::Inspect: {
        const int lane=focus<r.lanes()?focus:0;
        setPage(Page::RouteDetails);
        return act(Op::Side,lane);
    }
    case Op::Side:
        if(page==Page::RouteDetails) {
            // Never spend the live random stream while comparing lanes.
            focus=option;
            preview=r;
            if(battleNode(r.route[r.day][option]))preview.enter(option);
            break;
        }
        [[fallthrough]];
    case Op::EnterLane:
        r.enter(op==Op::EnterLane?focus:option);
        strike={};
        cursor=18;
        setPage(Page::Sailing);
        changed();
        break;
    case Op::Contracts:
        setPage(Page::Contracts);
        focus=r.contract(0)>=0?0:1;
        break;
    case Op::SelectContract:focus=option;break;
    case Op::SignContract:case Op::Buy:case Op::Roll:case Op::PayGold:
        return spend(op,option,index);
    case Op::Pick:
        if(!r.pick(option,g.meta))return false;
        strike={};
        setPage(Page::Sailing);
        changed();
        break;
    case Op::Light:setPage(Page::LightConfirm);break;
    case Op::PayLight:
        if(!r.useLight(g.meta))return false;
        setPage(Page::Sailing);
        say("已花费 1 灯火，奖励已刷新");
        changed();
        break;
    case Op::VisitRest:setPage(Page::RestArea);break;
    case Op::RestChoice:case Op::Tune:
        if(op==Op::RestChoice && option==Improve){setPage(Page::Tuning);break;}
        if(!r.relax(op==Op::Tune?int(Improve):option,op==Op::Tune?option:-1))return false;
        setPage(Page::Sailing);
        say(r.rest==Provisions?"获得 6 金币和 1 次免费重选":r.rest==Improve?
            "船体已修复，整备强化生效":"已修复船体");
        changed();
        break;
    case Op::DepartCamp:case Op::SailNow:
        if(op==Op::DepartCamp && !r.rest){setPage(Page::LeaveConfirm);break;}
        if(!r.sail(g.meta))return false;
        setPage(Page::Sailing);
        changed();
        break;
    case Op::Compare:comparing=true;focus=selectedPlan;break;
    case Op::Plan:focus=option;previewPlan(focus);break;
    case Op::UsePlan:
    case Op::ClosePlans:
        if(op==Op::UsePlan)selectedPlan=focus;
        previewPlan(selectedPlan);
        comparing=false;focus=0;
        break;
    case Op::Follow:{
        if(!suggested)offerHint();
        if(!suggested || peril)return false;
        Path targetPath=path;
        cancel();
        example=targetPath;
        path.cast=example.cast;
        cursor=nextTraceCell();
        break;
    }
    case Op::TraceNext:traceStep(nextTraceCell());break;
    case Op::TraceBack:
        r.undo(path);
        cursor=tracing()?nextTraceCell():path.last();
        rejected=None;hover=-1;
        if(!tracing())guideShot();
        break;
    case Op::Cast: {
        path.cast=!path.cast;
        if(tracing())example.cast=path.cast;
        if(crabGuide.example.len)crabGuide.example.clear();
        if(suggested) {
            // A manual change is no longer the search result. Never keep
            // a stale safety badge or a comparison with stale amounts.
            options.count=selectedPlan=0;
            peril=!r.preview(path).hull;
        }
        break;
    }
    case Op::Hint:offerHint();break;
    case Op::Mix:
        if(inspectingCrab() || (path.len && !peril) || !r.shuffle)return false;
        if(r.linkRules() && r.has(Helmsman))setPage(Page::MixColor);
        else return shuffleBoard();
        break;
    case Op::SetColor:return shuffleBoard(option);
    case Op::CompareDeck:sheet=1-sheet;break;
    case Op::KeepDeck:
        if(sheet)for(int i=0;i<Cells;++i)r.board[i]=preview.board[i];
        setPage(Page::Sailing);
        changed();
        say("棋盘已选定，回合不变");
        break;
    case Op::FindStock:
        setPage(Page::StockChoice);
        while(focus<2 && !r.seekChoices(focus))++focus;
        break;
    case Op::ChooseStock:focus=option;break;
    case Op::ReplaceStock:
        if(!r.seek(focus))return false;
        setPage(Page::Sailing);changed();
        say("已换联动商品，仍须购买");
        break;
    case Op::Fire:fire();break;
    case Op::Cancel:cancel();break;
    }
    return true;
}

bool App::shuffleBoard(int color) {
    auto& r=current().run;
    const bool compare=r.linkRules() && r.has(Compass);
    Tile original[Cells];
    if(compare)for(int i=0;i<Cells;++i)original[i]=r.board[i];
    if(!r.mix(color))return false;
    if(compare) {
        // Only the tiles differ between choices. Both show the paid count.
        preview=r;
        for(int i=0;i<Cells;++i)preview.board[i]=original[i];
    }
    // The shuffle is paid before either board can be inspected. Reopening
    // a checkpoint keeps the new deck. Only the tile selection is reversible.
    strike={};
    setPage(compare?Page::DeckChoice:Page::Sailing);
    if(compare)focus=1;
    changed();
    if(!compare)say("已洗牌，回合不变");
    return true;
}

void App::offerHint() {
    cancel();
    const auto& r=current().run;
    // Practice demonstrates the captain's specialty. Verify the route against the actual board.
    if(training && !duel() && exercise!=LastChance && r.round==0 && r.shuffle==1) {
        static const int lesson[3][8]={
            {18,12,13,14,21,28,35,-1},{18,12,13,14,15,22,23,17},{18,12,13,14,8,9,10,16}
        };
        static constexpr int extended[3][10]={
            {30,24,18,12,13,14,21,28,34,35},
            {30,24,18,12,13,14,15,22,23,17},
            {30,24,18,12,13,14,8,9,10,16}
        };
        const int* route=exercise==Basic?lesson[r.captain]:extended[r.captain];
        for(int i=0;i<(exercise==Basic?8:10);++i)
            if(route[i]>=0 && r.push(path,route[i])!=None){path.clear();break;}
    }
    if(!r.preview(path).valid()) {
        options=r.plans(10,true);
        if(!options.count){say("未找到路线，可尝试洗牌");return;}
        previewPlan(0);
    }
    cursor=path.last();
    suggested=true;
    peril=!r.preview(path).hull;
}
void App::previewPlan(int index) {
    if(unsigned(index)>=unsigned(options.count))return;
    path=options.move[index].path;
    peril=!options.move[index].hull;
    cursor=path.last();
}
// After an explicit inspection, demonstrate one ordinary three-tile
// follow-up. Use real push and forecast checks, without spending a turn,
// taking a rescue or suggesting a jump through an intervening tile.
static Path crabLesson(const Run& r,const CrabRoute& guide) {
    const auto& base=guide.path;
    if(!base.len || !guide.continuation || base.len+3>Cells)return {};
    const auto stop=r.preview(base);
    if(!stop.valid() || !stop.foe)return {};
    Path best;
    int merit=-100000;
    const Piece favorite=r.captain==Gunner?Shot:r.captain==Warden?Ward:Coin;
    const auto options=r.links(base);
    for(int next=0;next<Cells;++next) {
        if(!options.lit[next] || !near(base.last(),next))continue;
        const auto kind=r.board[next].type;
        if(kind==Crab)continue;
        Path p=base;
        if(r.push(p,next)!=None || p.len!=base.len+1)continue;
        for(int middle=0;middle<Cells;++middle) {
            if(r.board[middle].type!=kind || !near(next,middle) || p.has(middle))continue;
            Path q=p;
            if(r.push(q,middle)!=None || q.len!=base.len+2)continue;
            for(int last=0;last<Cells;++last) {
                if(r.board[last].type!=kind || !near(middle,last) || q.has(last))continue;
                Path test=q;
                if(r.push(test,last)!=None || test.len!=base.len+3)continue;
                const auto f=r.preview(test);
                if(!f.valid() || !f.combo || !f.hull || f.rescued || f.insured || f.instant)continue;
                const int score=500*(!f.foe)+9*f.hull+5*(r.life-f.foe)+3*f.nextMana+24*(kind==favorite);
                if(score>merit){best=test;merit=score;}
            }
        }
    }
    return best;
}
// Inspecting a crab never selects a cell. The cyan example cannot be fired.
void App::studyCrab(int n,int shortfall) {
    bool close=inspectingCrab() && n==crabGuide.crab;
    cancel();
    if(close)return;
    cursor=n;
    crabGuide=current().run.traceCrab(path,n);
    crabGuide.example=crabLesson(current().run,crabGuide);
    missedBy=shortfall;
    if(strike.shown)strike.settled=true;
    cue=Click;
}
void App::guideShot(int requested) {
    const auto& r=current().run;
    missedBy=0;
    // Stop suggesting a detour that could spend a lethal shot on a crab.
    if(requested<0 && path.len && r.board[path.last()].type==Shot) {
        const auto f=r.preview(path);
        if(f.valid() && !f.foe && f.hull){crabGuide={};return;}
    }
    // Keep the original example if the player follows its numbers. Search
    // again on a different turn, a detour, or reaching another crab.
    const auto& guide=crabGuide.display();
    if(path.len && path.len<guide.len && (!crabGuide.example.len || path.cast==guide.cast) && (requested<0 || crabGuide.crab==requested)) {
        int i=0;
        while(i<path.len && path.cell[i]==guide.cell[i])++i;
        if(i==path.len)return;
    }
    crabGuide=path.len && r.board[path.last()].type==Shot?r.traceCrab(path,requested):CrabRoute{};
}
void App::traceStep(int n) {
    rejected=None;
    if(n==path.last())return;
    const auto& r=current().run;
    if(path.len>1 && (n==path.cell[path.len-2] ||
       (path.len>2 && n==path.cell[path.len-3] && r.convertedAt(path,path.len)==path.len-2))) {
        r.undo(path);
        n=path.last();
    }else if(n==nextTraceCell() && inBoard(n)) {
        rejected=current().run.push(path,n);
        if(rejected!=None)return;
    }else {
        hover=n;
        rejected=TooFar;
        return;
    }
    cursor=n;cue=Click;notice=nullptr;
}
void App::step(int n) {
    if(tracing()){traceStep(n);return;}
    if(!path.len && current().run.board[n].type==Crab)rejected=NeedShot;
    else rejected=current().run.push(path,n);
    if(rejected==None){cursor=path.last();cue=Click;guideShot();}
    else if(rejected==TooTough){hover=n;guideShot(n);}
}
bool App::castingNet() const {
    const auto& r=current().run;
    if(!r.has(Net) || suggested || tracing())return false;
    for(int i=3;i<path.len;++i)if(r.board[path.cell[i]].type==Crab)return true;
    return false;
}
// In particular, lifting at the edge must not fire the first three pieces
// before the player has a chance to tap the opposite side.
bool App::canCross() const {
    if(!path.len || suggested || tracing())return false;
    const auto& r=current().run;
    if(!r.has(FoldMap))return false;
    const int last=path.last(),x=last%N,y=last/N;
    if(x && x!=N-1 && y && y!=N-1)return false;
    const auto land=r.links(path);
    for(int i=0;i<Cells;++i)if(land.lit[i] && r.across(last,i))return true;
    return false;
}
int App::throughTile(int mid) const {
    const auto& r=current().run;
    if(!r.readyShot() || !near(path.last(),mid) || path.has(mid))return -1;
    int to=mid*2-path.last();
    return r.bridge(path.last(),to)==mid && !path.has(to) && r.convertedAt(path,path.len)<0?to:-1;
}
bool App::canBoardHere() const {
    const auto& r=current().run;
    if(!r.canBoard() || path.len<3 || r.board[path.last()].type!=Coin)return false;
    const auto f=r.preview(path);
    if(!f.valid() || f.boarded)return false;
    for(int i=0;i<Cells;++i)if(r.board[i].type==Crab && near(path.last(),i) &&
        !path.has(i) && f.segment>=boardingCost(r.board[i].hp))return true;
    return false;
}
bool App::continueTouch() const {
    if(!path.len || suggested || tracing())return false;
    if(castingNet())return true;
    const auto& r=current().run;
    if(!r.extraMoves())return false;
    const auto f=r.preview(path);
    if(f.folded || (f.steered && !f.valid()) || pausedPath ||
       (f.boarded && (!f.valid() || f.last==Crab)) || canBoardHere())return true;
    if(canCross())return true;
    if(f.valid() || !r.readyShot())return false;
    const auto land=r.links(path);
    for(int i=0;i<Cells;++i)if(land.lit[i] && r.bridge(path.last(),i)>=0)return true;
    return false;
}
// The segment immediately after the net's first crab has two rings of
// starting cells. Interpolating through the inner ring must not pick a
// colour (or backtrack over an earlier shot) on the way to the outer ring.
void App::touchStep(int n,bool passing) {
    const auto& r=current().run;
    // A drag that merely crosses a crab must never buy a boarding action.
    if(passing && !tracing() && r.canBoard() && path.len && r.board[path.last()].type==Coin &&
       r.board[n].type==Crab && !path.has(n)) {
        const auto f=r.preview(path);
        if(!near(path.last(),n))rejected=TooFar;
        else if(f.boarded)rejected=NeedShot;
        else if(!f.valid())rejected=NeedThree;
        else rejected=f.segment<boardingCost(r.board[n].hp)?NeedCoins:None;
        return;
    }
    if(passing && r.across(path.last(),n)) {
        rejected=TooFar;return; // crossing the map needs a new, explicit tap
    }
    if(passing && throughTile(n)>=0) {
        rejected=None;return; // no intermediate commitment or error flash
    }
    if(!tracing() && r.netJump(path,path.len) && n!=path.last()) {
        const auto land=r.links(path);
        if(passing && near(path.last(),n) && land.hasJump(path.last())) {
            rejected=None;
            return; // hover is a preview until lift, even on a slow drag
        }
        // An isolated tap on a spent shot must not undo the crab and
        // immediately launch the preceding three shots on release.
        if(!land.lit[n] && (!passing || n!=path.cell[path.len-2])) {
            rejected=r.canStep(path,path.len,n)?NeedThree:TooFar;
            return;
        }
    }
    step(n);
}
void App::move(int x,int y) {
    const auto& l=layout;
    outside=l.cell(x,y)<0;
    if(outside) { hover=-1;return; }
    // Sample at most a quarter cell apart. A small dead zone near corners keeps
    // diagonal strokes from visiting two accidental neighbors. Do not bridge off-board gaps.
    int count=1;
    if(l.cell(lastX,lastY)>=0 && hover>=0)
        count=1+hi(dist(x,lastX),dist(y,lastY))*4/l.pitch;
    for(int i=1;i<=count;++i) {
        int px=lastX+(x-lastX)*i/count,py=lastY+(y-lastY)*i/count;
        int n=l.cell(px,py);
        if(n==hover || n<0)continue;
        int dx=dist(px,l.centerX(n)),dy=dist(py,l.centerY(n));
        if(dx*dx+dy*dy>l.pitch*l.pitch*18/100)continue;
        hover=n;
        touchStep(n,true);
    }
    lastX=x;lastY=y;
}

void App::fire() {
    if(tracing() && !completeTrace()){say("跟连尚未完成，按青色编号继续");return;}
    if(inspectingCrab()){say(crabGuide.path.len?"青色为示例，请从 1 开始连炮":"没有炮路，按 B 返回");return;}
    if(rejected!=None){say(reason(rejected));return;}
    auto& g=current();
    auto& r=g.run;
    // A dragged stroke normally fires on release. If it actually sinks the
    // ship, first freeze that very stroke in the same preview used by hints.
    // Repairs, insurance and the bell are already included in the forecast.
    if(!suggested) {
        const auto plan=r.preview(path);
        if(plan.valid() && !plan.hull) {
            suggested=peril=true;
            cursor=path.last();
            dragging=outside=false;
            held=hover=-1;
            crabGuide={};
            return;
        }
    }
    const int ink=duel() && r.action()==InkClaw?r.crabs():0;
    const bool charge=r.charging();
    const bool theft=r.enemy==2 && r.action()==Plunder;
    const bool recover=r.enemy==2 && r.recoverable;
    const bool response=duel() && (r.responseLength() || r.raid() || (r.enemy==3 && r.guard()) || ink ||
                                  r.enemy==GhostShip || r.pryShell() || charge || theft || recover);
    const bool absorb=r.action()==Siphon;
    Strike s;
    s.hp=r.hp;s.life=r.life;s.gold=r.gold;s.mana=r.mana;s.path=path;s.move=r.action();
    s.attack=r.damage();s.claw=r.clawDamage();s.crabs=r.crabs();
    for(int i=0;i<Cells;++i)s.before[i]=r.board[i];
    int marks[Courses]={};
    for(int j=0;j<Courses;++j)marks[j]=g.meta.marks[classId(r.captain,j)];
    if(!r.resolve(path,g.meta,s.result,&s.report)) {
        say(reason(s.result.error));
        return;
    }
    for(int j=0;j<Courses;++j)
        if(g.meta.marks[classId(r.captain,j)]>marks[j])s.marks|=1u<<j;
    if(s.result.converted>=0)s.before[s.result.converted]={Shot,0};
    if(game.audio&Effects) {
        const auto& f=s.result;
        cue=f.kinds[Shot]?Cannon:f.kinds[Coin]?Cash:Click;
        after=!f.hull?Impact:!f.foe?Fanfare:f.hurt?Impact:f.blocked?Deflect:Theme;
        firedAt=now;
    }
    s.shown=true;
    s.bonusHp=r.hp-s.result.hull;
    s.bonusGold=r.gold-s.result.coins;
    s.at=now;
    strike=s;
    cancel();
    notice=nullptr;
    focus=0;
    if(response && (s.result.incoming || (recover && s.result.recovered))) {
        ++warnings;
        responses+=s.result.raidCut || s.result.surgeCut || s.result.unload || s.result.rageBroken || s.result.parried || s.result.deflected ||
                   (ink && ink==s.result.kills) || (absorb && !s.result.hurt) ||
                   (charge && s.result.longChain) || (theft && !s.result.hurt) || (recover && s.result.recovered);
    }
    if(training && (!duel() || r.stage!=Fight))setPage(Page::Debrief);
    changed();
}

void App::touch(Touch type,int x,int y) {
    y-=layout.offset();
    if(type==Touch::Cancel) {cancel();return;}
    if(transfer!=Transfer::None)return;
    keyboard=false;
    if(type==Touch::Down) {
        if(dragging || held>=0)return;
        if(strike.shown)strike.settled=true;
        notice=nullptr;
        int n=layout.cell(x,y);
        if(fighting() && !comparing && n>=0) {
            if(tracing()) {
                dragging=true;hover=n;lastX=x;lastY=y;
                traceStep(n);
                return;
            }
            if(continueTouch()) {
                pausedPath=false;
                dragging=true;hover=n;lastX=x;lastY=y;
                touchStep(n,false);
                return;
            }
            if(current().run.board[n].type==Crab) {studyCrab(n);return;}
            CrabRoute example=inspectingCrab()?crabGuide:CrabRoute{};
            const bool armed=path.cast && !suggested;
            cancel();
            path.cast=armed;
            crabGuide=example;
            dragging=true;
            hover=n;lastX=x;lastY=y;
            step(n);
            return;
        }
        held=buttons().hit(x,y);
        return;
    }
    if(dragging) {
        move(x,y);
        if(type!=Touch::Up)return;
        if(tracing()) {
            // Preserve all completed steps. An errant tap or lifting the pen
            // cannot settle a shorter, still-legal move at a shell or crab.
            if(rejected!=None)say(completeTrace()?"跟连完成，确认后再出手":"请按青色编号继续，进度已保留");
            outside=dragging=false;rejected=None;hover=-1;
            return;
        }
        // A release just inside a neighbouring square may never enter its
        // sample radius. Never fire a shorter stroke by mistake on that edge.
        const int released=layout.cell(x,y);
        // A lift over the hard shell with three coins is an incomplete
        // boarding attempt. Keep the coins for a fourth tile or manual fire.
        if(!outside && hover==released && rejected==NeedCoins) {
            dragging=false;hover=-1;rejected=None;
            pausedPath=true;
            say("铁甲蟹需 4 金，再连 1 金或点出手");
            return;
        }
        if(!outside && hover==released && throughTile(released)>=0) {
            dragging=false;hover=-1;rejected=None;
            pausedPath=true;
            say("已保留炮线，点远端炮弹改装");
            return;
        }
        if(!outside && continueTouch()) {
            const auto& r=current().run;
            // A centred lift accepts an adjacent preview. Crossing an old
            // shot or a dead end must never fire the shorter attack.
            if(released==hover && r.netJump(path,path.len) && near(path.last(),released)) {
                if(r.links(path).lit[released])step(released);
                else rejected=NeedThree;
            }
            // Lift on the first crab, then tap a new start without touching
            // any intervening cells. Permit separate taps to finish this trio.
            const auto f=r.preview(path);
            if(rejected!=None || hover!=released || !f.valid() ||
               canCross() || canBoardHere() || (f.boarded && f.last==Crab) ||
               (r.netJump(path,path.len) && r.links(path).count)) {
                if(rejected!=None || hover!=released)say("连线已保留，请从亮格继续或清除");
                dragging=false;rejected=None;hover=-1;
                return;
            }
        }
        if(outside)say("已取消连线");
        else if(hover!=released)say("未落在格内，连线已取消");
        else if(rejected==TooTough && inBoard(hover)) {
            const auto& r=current().run;
            studyCrab(hover,r.board[hover].hp-r.preview(path).volley);
            return;
        } else if(rejected!=None)say(reason(rejected));
        else fire();
        if(!peril)cancel();
    } else if(type==Touch::Up && held>=0) {
        const auto list=buttons();
        int i=held;held=-1;
        if(list.hit(x,y)==i)act(list.items[i].op,list.items[i].option);
    }
}

void App::key(Key k) {
    if(dragging || held>=0 || transfer!=Transfer::None)return;
    keyboard=true;
    if(strike.shown)strike.settled=true;
    notice=nullptr;
    if(k==Key::Cast) {
        if(fighting() && !comparing)act(Op::Cast);
        else if(page==Page::Lighthouse || page==Page::FlagConfirm)act(Op::Back);
        else if(page==Page::Medals)act(Op::Career);
        else if(page==Page::Logbook && buttons().find(Op::LogOrders)>=0)act(Op::LogOrders);
        else if(buttons().find(Op::Tasks)>=0)act(Op::Tasks);
        return;
    }
    if(page==Page::Review && k==Key::Y){act(Op::Replay);return;}
    if(page==Page::Replay) {
        if(k==Key::B || k==Key::Y)act(Op::Back);
        else if(k==Key::Left || k==Key::Up)act(Op::PreviousBeat);
        else if(k==Key::Right || k==Key::Down)act(Op::NextBeat);
        else if(k==Key::X)replay={0,replay.reportPage,true};
        else act(Op::Play);
        return;
    }
    if(page==Page::Home && k==Key::X){act(Op::Medals);return;}
    if(page==Page::Medals) {
        if(k==Key::B || k==Key::X)act(Op::Back);
        else if(k==Key::Y)act(Op::TryGuardian);
        else if(k==Key::A || k==Key::Commit)act(Op::SelectTide);
        else if(k!=Key::Start)act(Op::SeaRecord,(sheet+TideCount+
            ((k==Key::Up || k==Key::Left)?-1:1))%TideCount);
        return;
    }
    if(page==Page::DeckChoice) {
        if(k==Key::A || k==Key::Commit)act(Op::KeepDeck);
        else if(k==Key::B){sheet=1;act(Op::KeepDeck);}
        else if(k!=Key::Start)act(Op::CompareDeck);
        return;
    }
    if(page==Page::StockChoice) {
        if(k==Key::B)act(Op::Back);
        else if(k==Key::A || k==Key::Commit)act(Op::ReplaceStock);
        else if(k==Key::Up || k==Key::Left || k==Key::Down || k==Key::Right) {
            const int delta=k==Key::Up || k==Key::Left?2:1;
            for(int i=0;i<3;++i) {
                focus=(focus+delta)%3;
                if(current().run.seekChoices(focus))break;
            }
        }
        return;
    }
    if(page==Page::MixColor && focus<4 && (k==Key::Down || k==Key::Up || k==Key::Left || k==Key::Right)) {
        focus^=k==Key::Down || k==Key::Up?2:1;
        return;
    }
    if(page==Page::Lighthouse) {
        if(k==Key::B)act(Op::Back);
        else if(k==Key::Y && newTask())act(Op::OfferFlag);
        else if(tasksFrom==Page::Port && (k==Key::Left || k==Key::Right))
            act(k==Key::Left?Op::Prev:Op::Next);
        else if(k==Key::Up || k==Key::Down || k==Key::Left || k==Key::Right)
            act(Op::PickTask,(mission+(k==Key::Up || k==Key::Left?1:0))%3);
        else if(k==Key::A || k==Key::Commit) {
            if(newTask())act(Op::SignTask);
            else if(tasksFrom==Page::Port)act(sheet<2?Op::Next:Op::Back);
            else act(Op::Back);
        }
        return;
    }
    if(page==Page::Contracts) {
        if(k==Key::B)act(Op::Back);
        else if(k==Key::A || k==Key::Commit)act(Op::SignContract);
        else if(k==Key::Up || k==Key::Down || k==Key::Left || k==Key::Right) {
            if(current().run.contract(1-focus)>=0)act(Op::SelectContract,1-focus);
        }
        return;
    }
    if(page==Page::RouteDetails) {
        const int lanes=current().run.lanes();
        if(k==Key::B || k==Key::Y)act(Op::Back);
        else if(k==Key::A || k==Key::Commit)act(Op::EnterLane);
        else if(k==Key::Up || k==Key::Left)act(Op::Side,(focus+lanes-1)%lanes);
        else if(k==Key::Down || k==Key::Right)act(Op::Side,(focus+1)%lanes);
        return;
    }
    if(comparing) {
        if(k==Key::B || k==Key::Y)act(Op::ClosePlans);
        else if(k==Key::A || k==Key::Commit)act(Op::UsePlan);
        else if(k==Key::Start){act(Op::ClosePlans);act(Op::Menu);}
        else if(k==Key::X)cancel();
        else {
            const int n=options.count;
            const bool back=k==Key::Up || k==Key::Left;
            act(Op::Plan,(focus+n+(back?-1:1))%n);
        }
        return;
    }
    if(k==Key::Start) {
        if(page==Page::Paused)act(Op::Resume);
        else if(page==Page::Select || page==Page::Opponents)act(Op::Depart);
        else if(page==Page::Home)act(Op::Start);
        else act(Op::Menu);
        return;
    }
    if(fighting()) {
        if(tracing()) {
            if(k==Key::X || (k==Key::B && !path.len))cancel();
            else if(k==Key::B)act(Op::TraceBack);
            else if(k==Key::Y)act(Op::TraceNext);
            else if(k==Key::Commit || (k==Key::A && completeTrace()))act(Op::Fire);
            else if(k==Key::A) {
                traceStep(cursor);
                if(rejected!=None) {say("移到青色编号处按 A，或按 Y 跟一步");rejected=None;hover=-1;}
            }else {
                int dx=(k==Key::Right)-(k==Key::Left),dy=(k==Key::Down)-(k==Key::Up);
                const int next=limit(cursor%N+dx,0,N-1)+N*limit(cursor/N+dy,0,N-1);
        if(next==cursor && cursor==path.last() && (dx || dy) && current().run.has(FoldMap)) {
            const int far=cursor-(dx+dy*N)*(N-1);
            if(inBoard(far) && current().run.links(path).lit[far])cursor=far;
        }else cursor=next;
            }
            return;
        }
        if(k==Key::Down && suggested && !peril){act(Op::Follow);return;}
        if(k==Key::X) { if(suggested)cancel();else offerHint();return; }
        if(suggested && options.count>1) {
            if(k==Key::Y){act(Op::Compare);return;}
            if(k==Key::Left || k==Key::Right) {
                selectedPlan=(selectedPlan+options.count+(k==Key::Left?-1:1))%options.count;
                previewPlan(selectedPlan);
                if(strike.shown)strike.settled=true;
    cue=Click;
                return;
            }
        }
        if(k==Key::Y) {
            if(peril){if(!act(Op::Mix))say("本场洗牌次数已用完");}
            else if(inspectingCrab())say("按 B 清除示例后可洗牌");
            else if(!path.len)act(Op::Mix);
            else say("请先撤回当前连线");
            return;
        }
        if(k==Key::B) {
            if(suggested || inspectingCrab() || (!path.len && path.cast))cancel();
            else if(path.len) {
                cursor=path.last();
                current().run.undo(path);
                if(path.len)cursor=path.last();
                rejected=None;guideShot();
            } else act(Op::Menu);
            return;
        }
        if(k==Key::Commit || (k==Key::A && (suggested || cursor==path.last()))) {
            fire();return;
        }
        if(suggested)cancel();
        if(k==Key::A) {
            if(!path.len && current().run.board[cursor].type==Crab){studyCrab(cursor);return;}
            step(cursor);
            if(rejected!=None && rejected!=TooTough){say(reason(rejected));rejected=None;}
            return;
        }
        if(rejected!=None){rejected=None;hover=-1;guideShot();}
        int dx=(k==Key::Right)-(k==Key::Left),dy=(k==Key::Down)-(k==Key::Up);
        const int next=limit(cursor%N+dx,0,N-1)+N*limit(cursor/N+dy,0,N-1);
        if(next==cursor && cursor==path.last() && (dx || dy) && current().run.has(FoldMap)) {
            const int far=cursor-(dx+dy*N)*(N-1);
            if(inBoard(far) && current().run.links(path).lit[far])cursor=far;
        }else cursor=next;
        return;
    }
    if(k==Key::B) {
        if(page==Page::Paused)act(Op::Resume);
        else if(page==Page::Debrief || (page==Page::Sailing && current().run.stage==End))act(Op::Home);
        else if(page==Page::Sailing && current().run.stage==Trade)act(Op::Pick);
        else if(page==Page::Sailing)act(Op::Menu);
        else act(Op::Back);
        return;
    }
    const auto list=buttons();
    if(!list.count)return;
    if(k==Key::A || k==Key::Commit) {
        if(unsigned(focus)>=unsigned(list.count))return;
        const auto& button=list.items[focus];
        // On a controller the D-pad has already selected the captain.
        // A touch still selects a card first and leaves departure to its button.
        if(page==Page::Opponents && target==DrawSlot && k==Key::Commit)act(Op::Target,DrawSlot);
        else if(button.op==Op::Choose || button.op==Op::Target)act(Op::Depart);
        else if(button.op==Op::InspectRelic || button.op==Op::Topic || button.op==Op::ArtCard || button.op==Op::Blueprint) {
            // Walking down to the footer can change the selected card. One A
            // moves to its exact action, and only another A can spend lamps.
            act(button.op,button.option);
            const Op action=button.op==Op::ArtCard?Op::SetArt:button.op==Op::Topic?Op::Learn:button.op==Op::Blueprint?Op::Refit:
                takingRelic()?Op::TakeRelic:Op::BindRelic;
            const int at=list.find(action);
            if(at>=0 && list.items[at].enabled)focus=at;
            else if(at>=0)act(action);
        }
        else act(button.op,button.option);
        return;
    }
    if(page==Page::Debrief && training && !duel() && k==Key::Y){act(Op::SwitchExercise);return;}
    if(k==Key::X && page==Page::Academy){act(Op::Arts);return;}
    if(k==Key::X && page==Page::Arts){act(Op::TryArt);return;}
    if(k==Key::Y && list.find(Op::Folio)>=0){act(Op::Folio);return;}
    if(k==Key::Y && page==Page::Sailing && list.find(Op::Logbook)>=0){act(Op::Logbook);return;}
    if(k==Key::Y && page==Page::Logbook && list.find(Op::LogDetails)>=0){act(Op::LogDetails);return;}
    if(k==Key::X && page==Page::Logbook){act(Op::ExportCsv);return;}
    if(k==Key::X && fitting()){act(Op::Loadout);return;}
    if(k==Key::X && list.find(Op::Review)>=0){act(Op::Review);return;}
    if(page==Page::Select) {
        if(training && !duel() && (k==Key::Right || k==Key::Left)) {
            exercise=(exercise+(k==Key::Right?1:Exercises-1))%Exercises;
            focus=who;cue=Click;
            return;
        }
        if(k==Key::X){act(training?Op::Opponents:Op::Difficulty);return;}
        if(k==Key::Y){act(Op::Book);return;}
    }
    if(page==Page::Opponents) {
        if(k==Key::X){act(Op::PracticeTide);return;}
        if(k==Key::Y){act(Op::Ship);return;}
        if(k==Key::Up || k==Key::Down || k==Key::Left || k==Key::Right) {
            const int delta=k==Key::Up?-2:k==Key::Down?2:k==Key::Left?-1:1;
            selectTarget((target+PracticeSlots+delta)%PracticeSlots);
            if(strike.shown)strike.settled=true;
            cue=Click;
            return;
        }
    }
    if(page==Page::Sailing) {
        if(k==Key::X && list.find(Op::Ship)>=0){act(Op::Ship);return;}
        if(k==Key::Y && list.find(Op::Contracts)>=0){act(Op::Contracts);return;}
        if(k==Key::Y && list.find(Op::Inspect)>=0){act(Op::Inspect);return;}
        if(k==Key::Y && list.find(Op::VisitRest)>=0){act(Op::VisitRest);return;}
    }
    int dir=(k==Key::Right || k==Key::Down)-(k==Key::Left || k==Key::Up);
    if(!dir)return;
    if((page==Page::Help || page==Page::Inventory || page==Page::Codex || page==Page::Port || page==Page::Academy || page==Page::Arts || page==Page::Folio || page==Page::Review || page==Page::Logbook)
        && (k==Key::Left || k==Key::Right)) {
        act(dir>0?Op::Next:Op::Prev);
        return;
    }
    for(int j=0;j<list.count;++j) {
        focus=(focus+dir+list.count)%list.count;
        if(list.items[focus].enabled)break;
    }
    if(page==Page::Arts && list.items[focus].op==Op::ArtCard)artSlot=focus;
    if(page==Page::Academy && list.items[focus].op==Op::Topic)topic=focus;
    if(page==Page::Refits && list.items[focus].op==Op::Blueprint)blueprint=focus;
    if(page==Page::Folio && list.items[focus].op==Op::InspectRelic)folioSlot=focus;
    if(page==Page::Select && list.items[focus].op==Op::Choose)who=list.items[focus].option;
}

} // namespace mh
