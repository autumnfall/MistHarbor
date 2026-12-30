#pragma once
#include "harbor.hpp"
#include "sound.hpp"

namespace mh {
inline constexpr char Release[]="0.6.0";

// The platform passes logical coordinates. On 3DS all input is local to the touch screen.
struct Rect {
    int x=0,y=0,w=0,h=0;
    bool contains(int px,int py) const { return px>=x && px<x+w && py>=y && py<y+h; }
    int cx() const { return x+w/2; }
    int cy() const { return y+h/2; }
};
struct Layout {
    static constexpr int Width=360, MinHeight=592, MaxHeight=840;
    bool dual=false;
    int top=0, width=0, height=0, pitch=0;
    Rect board;
    // height=0 selects the native 400x240 + 320x240 displays.
    explicit Layout(int phoneHeight=0);
    int centerX(int n) const { return board.x+(n%N)*pitch+pitch/2; }
    int centerY(int n) const { return board.y+(n/N)*pitch+pitch/2; }
    int cell(int x,int y) const;
    int offset() const { return dual?0:top; }
};

enum class Page {
    Home, Select, Port, Help, Sailing, Paused, Inventory, Retire, Debrief,
    Codex, Supplies, LightConfirm, RestArea, Tuning, LeaveConfirm, Review, Opponents, Archive, ConfirmImport, ConfirmExport, RouteDetails, Medals, Replay, Contracts, MixColor, DeckChoice, StockChoice, Academy, Trials, Refits, Logbook, Folio, PayConfirm, Lighthouse, FlagConfirm, Arts, ArtConfirm
};
enum class Op {
    Start, Training, Port, Guide, Choose, Difficulty, Depart, Back, Level, Prev, Next,
    Menu, Resume, Ship, Home, Retire, Confirm, Again, Reselect, Side, Pick, Buy,
    Roll, Hint, Mix, Fire, Cancel, Book, Pack, Light, PayLight,
    VisitRest, RestChoice, Tune, DepartCamp, SailNow, Sound, Review, Opponents, Target, PracticeTide, NewBoard,
    Archive, ExportFile, ImportFile, UndoImport, Replace, WriteFile, Inspect, EnterLane,
    Compare, Plan, UsePlan, ClosePlans, MoreTargets, Follow, TraceNext, TraceBack, SwitchExercise, Medals, SeaRecord, SelectTide, TryGuardian, Replay, PreviousBeat, Play, NextBeat,
    Contracts, SelectContract, SignContract, Loadout, Cast, SetColor, CompareDeck, KeepDeck, FindStock, ChooseStock, ReplaceStock, Academy, Topic, Learn,
    Trials, ToggleTrial, ClearTrials, Refits, Blueprint, Refit, Logbook, ExportCsv, LogDetails,
    Folio, InspectRelic, BindRelic, TakeRelic, PayGold, Tasks, PickTask, SignTask, OfferFlag, RaiseFlag, LogOrders, Career,
    Arts, ArtCard, SetArt, TrainArt, TryArt, ChangeArt
};
// Keep values stable for the two small platform bridges (Wasm and JNI).
enum class Transfer { None=0, Export=1, Import=2, Undo=3, Apply=4, Csv=5 };
enum class TransferResult { Failure=0, Success=1, Cancelled=2, Missing=3, Invalid=4, Conflict=5 };
enum class Key { Up, Down, Left, Right, A, B, X, Y, Start, Commit, Cast };
enum class Touch { Down, Move, Up, Cancel };
struct Button { Rect rect; Op op; int option; bool enabled; };
struct Buttons {
    Button items[16]{};
    int count=0;
    void add(Rect rect,Op op,int option=0,bool enabled=true);
    int hit(int x,int y) const;
    int find(Op op,int option=0) const;
};

enum Exercise { Basic, LongChain, LastChance, Exercises };
extern const char* const exerciseName[Exercises];
struct Lesson { int day,enemy; Node node; const char* name; };
constexpr int Lessons=15, LessonPage=8, DrawSlot=Lessons, PracticeSlots=Lessons+1;
extern const Lesson drillTargets[Lessons];
void prepareDrill(Game& drill,int who,int target,int high,unsigned board);

struct Strike {
    bool shown=false,settled=false;
    Talent move=NoTalent;
    int attack=0,claw=0,crabs=0;
    unsigned marks=0;
    int hp=0,life=0,gold=0,mana=0,bonusHp=0,bonusGold=0;
    Forecast result{};
    Report report{};
    Path path{};
    Tile before[Cells]{};
    uint32_t at=0;
    static constexpr unsigned Duration=1000, Cascade=410;
    bool active(uint32_t time) const { return shown && !settled && time-at<Duration; }
};

// A review runs on its own clock. Stepping selects a representative
// frame so a paused block or parry is visible on the original board.
struct Playback {
    static constexpr int Slice=1200, Steps=5, End=Slice*Steps;
    int elapsed=0, reportPage=0;
    bool running=false;
    int step() const {return lo(Steps-1,elapsed/Slice);}
    int frame() const {
        constexpr int mark[]={0,0,265,455,736,999};
        int i=step();
        return mark[i]+(mark[i+1]-mark[i])*(elapsed-Slice*i)/Slice;
    }
    void advance(uint32_t dt) {
        if(!running)return;
        if(dt>=unsigned(End-elapsed)){elapsed=End;running=false;}
        else elapsed+=int(dt);
    }
    void seek(int d) {
        running=false;
        elapsed=limit(step()+d,0,Steps-1)*Slice+Slice-1;
    }
    void toggle() {
        if(elapsed>=End-1)elapsed=0;
        running=!running;
    }
};
// Only Game is persistent. Practice, unfinished gestures and animations never enter the save.
struct App {
    Game game{}, drill{}, incoming{};
    Run preview{}; // isolated route preview, never persisted
    Transfer transfer=Transfer::None;
    bool fromBackup=false, sdCard=false;
    Layout layout;
    Page page=Page::Home, helpFrom=Page::Home, academyFrom=Page::Home;
    int academySheet=0, topic=0;
    int artSlot=0, trialHero=-1;
    bool testingArt() const {return trialHero>=0 && training;}
    bool maySetArt() const {
        return game.meta.knowsArt(sheet,artSlot)?game.meta.forms[sheet]!=artSlot:game.meta.canTrain(sheet,artSlot);
    }
    int chosenForm(int hero) const {return training && !duel()?0:game.meta.forms[hero];}
    unsigned orders=0;
    bool logDetails=false,logOrders=false,showCareer=false;
    Page refitFrom=Page::Port,logbookFrom=Page::Archive;
    // Nothing in this quote is saved. Only the confirmed transaction may
    // change the voyage, including the roll's random stream.
    struct Quote {
        Op action=Op::Buy;
        int slot=0,fee=0,item=-1,balance=0,origin=0;
        Page back() const {return action==Op::SignContract?Page::Contracts:Page::Sailing;}
    } payment;
    Page tasksFrom=Page::Sailing;
    int mission=1,taskLane=0;
    int taskHero() const {return tasksFrom==Page::Port?sheet:game.run.captain;}
    bool newTask() const {return tasksFrom==Page::Sailing && game.run.canSign();}
    bool unlockFlag() const {return game.meta.sealsFor(taskHero(),mission)!=0;}
    bool buyFlag() const {return newTask() && unlockFlag() && game.meta.light>=BannerPrice;}
    int blueprint=0;
    Page folioFrom=Page::Port;
    int folioSheet=0,folioSlot=0;
    // From the provisioning screen the captain is already locked in.
    int folioCaptain() const {return folioFrom==Page::Port?sheet/2:who;}
    int pageRelic(int slot) const {return branchItem(folioCaptain(),sheet%2,slot);}
    int inspectedRelic() const {return pageRelic(folioSlot);}
    bool takingRelic() const {
        return folioFrom==Page::Supplies && game.meta.canCarry(who,inspectedRelic());
    }
    bool prepareSupplies() const {return game.meta.station || game.meta.wins;}
    unsigned chosenBadge() const {return 1u<<(3*hard+who);}
    int topicId() const {return classId(sheet,topic);}
    int target=0, responses=0, warnings=0;
    unsigned practiceBoard=0;
    int loadout=0;
    bool pausedPath=false;
    bool fitting() const {return page==Page::Inventory && helpFrom==Page::Opponents && duel();}
    const char* loadoutName() const;
    uint32_t drawn=0;
    int lastDraw=0, drawCount=0;
    int exercise=Basic;
    int practiceHigh=Calm, hard=Calm;
    bool training=false, dirty=false, saveError=false;
    int who=0, sheet=0, focus=0, held=-1, cursor=18;
    bool keyboard=false, dragging=false, suggested=false, outside=false;
    int lastX=0,lastY=0,hover=-1;
    Signal rejected=None;
    Plans options{};
    int selectedPlan=0;
    bool comparing=false, peril=false;
    CrabRoute crabGuide{};
    int missedBy=0;
    bool inspectingCrab() const {return !path.len && crabGuide.crab>=0;}
    // Guided input uses the real move as its target. A prefix is never
    // committed just because a stylus or finger left the glass.
    Path path{}, example{};
    bool tracing() const {return example.len>0;}
    bool completeTrace() const {return tracing() && path.len==example.len;}
    int nextTraceCell() const {return current().run.nextInput(example,path.len);}
    Strike strike{};
    Playback replay{};
    uint32_t now=0, seed=1, noticeAt=0;
    Cue cue=Theme,after=Theme;
    uint32_t firedAt=0;
    int audioCommand();
    void audioUnavailable();
    const char* notice=nullptr;

    Game& current() { return training?drill:game; }
    const Game& current() const { return training?drill:game; }
    bool active() const { return game.run.stage!=Idle && game.run.stage!=End; }
    bool duel() const {return training && target>0;}
    bool studying(int task) const {return training && !duel() && exercise==task;}
    bool achieved() const;
    bool fighting() const { return page==Page::Sailing && current().run.stage==Fight; }
    int pages() const;
    Buttons buttons() const;
    const char* message() const { return notice && now-noticeAt<2100 ? notice : nullptr; }
    bool load(const void* data,int len);
    void recoveryNotice(bool backup);
    void transferResult(TransferResult result,const void* bytes=nullptr,int size=0);
    bool pendingCopy(void* bytes,int size) const;
    void saved(bool success);
    void resize(int phoneHeight);
    void touch(Touch type,int x,int y);
    void key(Key k);
    void cancel();
    void tick(uint32_t time) {
        if(page==Page::Replay)replay.advance(time-now);
        now=time;
    }
    bool animating() const {return page==Page::Replay?replay.running:strike.active(now);}
    bool act(Op op,int option=0);

private:
    friend struct View;
    void setPage(Page p);
    bool spend(Op op,int option,int index);
    void say(const char* line);
    void enter(int supply=NoSupply);
    void previewDrill();
    void selectTarget(int index);
    void offerHint();
    bool shuffleBoard(int color=-1);
    void previewPlan(int index);
    void studyCrab(int n,int shortfall=0);
    void guideShot(int requested=-1);
    void traceStep(int n);
    bool castingNet() const;
    bool canCross() const;
    bool canBoardHere() const;
    bool continueTouch() const;
    int throughTile(int mid) const;
    void step(int n);
    void touchStep(int n,bool passing);
    void move(int x,int y);
    void fire();
    void changed();
};

const char* reason(Signal s);

} // namespace mh
