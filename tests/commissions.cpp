#include "app.hpp"
#include "task_fixture.hpp"
#include "career_fixture.hpp"
#include "folio_fixture.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>
using namespace mh;
namespace {
Game load(const char* path,int version) {
    auto file=std::fopen(path,"rb");
    unsigned char data[SaveSize],seen[SaveSize];
    assert(file && std::fread(data,1,sizeof data,file)==SaveSize && std::fgetc(file)==EOF);
    std::fclose(file);
    Game game;
    assert(data[4]==version && decode(game,data,SaveSize));
    assert(encode(game,seen,SaveSize) && !std::memcmp(data,seen,SaveSize));
    return game;
}
Game reload(const Game& g,int version=13) {
    unsigned char data[SaveSize],checkData[SaveSize];
    Game b;
    assert(check(g) && encode(g,data,sizeof data) && data[4]==version);
    if(version==11 || version==13)assert(data[8]+256*data[9]==2024);
    if(version==12)assert(data[8]+256*data[9]==2015);
    assert(decode(b,data,sizeof data) && !std::memcmp(&b,&g,sizeof g));
    assert(encode(b,checkData,sizeof checkData) && !std::memcmp(data,checkData,sizeof data));
    return b;
}
void compatibility() {
    auto attack=load("tests/fixtures/v10-ambush.bin",10);
    auto& r=attack.run;
    assert(!r.taskRules() && !r.canSign() && r.heirloomRules() && !r.enlist(attack.meta,1,false));
    assert(attack.entry(0).detail.edition==RouteEdition);
    for(int cast:{0,1}) {
        auto copy=attack;
        auto& ship=copy.run;
        Path line;
        for(int i=6;i<9;++i)assert(ship.push(line,i)==None);
        line.cast=cast;
        Forecast f;
        assert(ship.resolve(line,copy.meta,f));
        auto after=load(cast?"tests/fixtures/v10-spent.bin":"tests/fixtures/v10-held.bin",10);
        assert(!std::memcmp(&copy,&after,sizeof copy));
        reload(copy,10);
    }
    auto claim=load("tests/fixtures/v10-claim.bin",10);
    assert(claim.run.claimedFirst() && !claim.run.taskRules());
    for(int i=0;i<3;++i) {
        auto copy=claim;
        assert(copy.run.pick(i,copy.meta) && copy.run.gold==claim.run.gold+3*(i==0) && copy.run.kit==i);
        reload(copy,10);
    }
    Game history=load("tests/fixtures/v10-logbook.bin",10);
    history.run.finish(history.meta,false);
    history.meta.beacon=1;
    history.run.begin(224,Gunner,history.meta,Calm);
    assert(history.run.enlist(history.meta,SwiftTask,false));
    reload(history);
    assert(history.entry(0).detail.edition==ArtEdition && history.entry(1).detail.edition==RouteEdition);
    std::puts("PASS v10 exact files, claim options, both night responses and v13 mixed journal");
}
void career() {
    for(auto name:{"ambush","held","spent","flag","powder","debit","commission","logbook"}) {
        char filename[96];
        std::snprintf(filename,sizeof filename,"tests/fixtures/v11-%s.bin",name);
        auto g=load(filename,11);
        assert(!g.run.convoyRules() && g.run.taskRules() && !g.meta.past.total());
        assert(g.meta.career().total()==g.meta.recorded());
        char csv[CsvCapacity];
        assert(g.csv(csv,CsvCapacity)>0 && std::strstr(csv,"0.5.8"));
        assert(!std::strstr(csv,"0.5.9"));
        if(std::strcmp(name,"ambush"))continue;
        for(int cast=0;cast<2;++cast) {
            auto sim=g;
            Path p;Forecast f;
            for(int i:{6,7,8})assert(sim.run.push(p,i)==None);
            p.cast=cast;
            assert(sim.run.resolve(p,sim.meta,f));
            auto expected=load(cast?"tests/fixtures/v11-spent.bin":"tests/fixtures/v11-held.bin",11);
            assert(!std::memcmp(&expected,&sim,sizeof sim));
            reload(sim,11);
        }
    }
    auto g=reload(careerExample());
    auto& m=g.meta;
    assert(m.past.total()==29 && g.entries()==17);
    auto stats=m.career();
    for(int t=0;t<TideCount;++t)for(int h=0;h<3;++h) {
        auto& cell=stats.cells[t][h];
        assert(cell.wins==3-t+(h==Warden) && cell.decided()==4 && cell.retired==1);
        assert(cell.rate()==cell.wins*25);
    }
    assert(Results().rate()==-1 && (Results{2,1,1}).rate()==67);
    auto previous=m.log[15];
    g.run.finish(m,false);g=reload(g);
    assert(m.past.total()==30 && m.voyages==57 && m.career().total()==46);
    assert(m.career().cells[BlackTide][Corsair].retired==2);
    assert(g.entry(15).seed!=previous.seed && g.entries()==16);
    auto frozen=g;
    g.run.finish(m,true);
    assert(!std::memcmp(&g,&frozen,sizeof g));
    // The career survives a return to an old voyage and cannot make
    // unmeasured results appear in an otherwise legacy profile.
    g.run.begin(89120,Gunner,m,Calm,NoSupply,ManaRules);
    g=reload(g);
    g.run.finish(m,false);
    assert(m.career().total()==46 && m.voyages==58);
    g=reload(g);
    g.run.begin(89121,Gunner,m,High);
    g=reload(g);
    assert(m.career().total()==46);
    for(int bad=0;bad<8;++bad) {
        auto copy=g;
        switch(bad) {
        case 0:copy.meta.past.cells[2][2].wins=CareerLimit+1;break;
        case 1:copy.meta.past.cells[0][2].sunk=-1;break;
        case 2:copy.meta.past.cells[0][2].retired=CareerLimit;break;
        case 3:copy.meta.wins=5;break;
        case 4:copy.meta.wins=copy.meta.voyages;break;
        case 5:copy.meta.log[LogLimit-1]={};break;
        case 6:copy.run.magic&=~ConvoyRules;break;
        case 7:copy.run.detail.edition=TaskEdition;break;
        }
        unsigned char data[SaveSize];
        assert(!check(copy) && !encode(copy,data,sizeof data));
    }
    // Both nibbles at the last chart position, and both ends of the
    // archived counts. Keep the checksum valid when rejecting bad fields.
    for(int pos:{233,16+1930,16+2010}) {
        unsigned char b[SaveSize];
        assert(encode(g,b,SaveSize));
        b[pos]=pos==233?240:255;
        uint32_t hash=2166136261u;
        for(int i=0;i<2024;++i)hash=(hash^b[16+i])*16777619u;
        std::memcpy(b+12,&hash,4);
        auto copy=g;
        assert(!decode(copy,b,SaveSize) && !std::memcmp(&copy,&g,sizeof g));
    }
    m.past={};m.voyages=CareerLimit;
    m.past.cells[2][2].retired=CareerLimit-LogLimit;
    g=reload(g);g.run.finish(m,false);g=reload(g);
    assert(m.career().total()==CareerLimit);
    std::puts("PASS v11 exact recovery, v13 nine career cells, archived outcomes, single settlement, packed chart and counter bounds");
}
void sign() {
    int number=0;
    for(int who=0;who<3;++who)for(int sea=0;sea<3;++sea)for(int kind=1;kind<Assignments;++kind) {
        auto base=lighthouse(who,sea);
        auto& r=base.run;auto& m=base.meta;
        assert(!r.enlist(m,-1,false) && !r.enlist(m,0,false) && !r.enlist(m,4,false));
        assert(!r.enlist(m,kind,true));
        m.honors=honorBit((who+1)%3,kind,sea)|honorBit(who,1+kind%3,sea);
        assert(!r.enlist(m,kind,true));
        m.honors|=honorBit(who,kind,sea);
        m.light=BannerPrice-1;
        assert(!r.enlist(m,kind,true));
        auto delayed=base;
        delayed.run.day++;
        assert(!delayed.run.canSign() && !delayed.run.enlist(delayed.meta,kind,false));
        auto locked=base;locked.run.beacon=0;
        assert(!locked.run.canSign() && !locked.run.enlist(locked.meta,kind,false));
        for(bool pay:{false,true}) {
            Game g=base;auto& run=g.run;
            g.meta.light=pay?BannerPrice:0;
            assert(run.enlist(g.meta,kind,pay) && !run.canSign());
            assert(!g.meta.light && run.flag(kind)==pay && run.task()==kind);
            assert(!run.enlist(g.meta,kind,false));
            assert(run.rng==base.run.rng && !std::memcmp(run.route,base.run.route,sizeof run.route));
            auto again=reload(g);
            assert(!again.run.enlist(again.meta,kind,false));
            run.finish(g.meta,false);reload(g);
            assert(g.entry(0).tasks.spending()==BannerPrice*pay && !g.meta.light && !g.run.payout);
            ++number;
        }
    }
    std::printf("PASS %d one-time signs, free, exact debit, locked flags and no RNG drift\n",number);
}
void commissionHints() {
    auto eq=[](const Path& x,const Path& y){
        return x.len==y.len && x.cast==y.cast && !std::memcmp(x.cell,y.cell,x.len*sizeof(int));
    };
    int n=0;
    for(int hero:{Gunner,Warden,Corsair})for(int paid:{0,1})for(int height:{0,592,720,840}) {
        App a;a.resize(height);
        a.game=lighthouse(hero,1,BlackTide,honorBit(hero,ShellTask,0));
        auto& r=a.game.run;
        assert(r.enlist(a.game.meta,ShellTask,paid));
        taskEncounter(a.game);
        taskStroke(r,12,true,false);
        assert(check(a.game));
        a.page=Page::Sailing;
        auto before=a.game;
        Path base;
        assert(r.hint(base) && base.len<=10 && !r.plans().hasCommission());
        a.key(Key::X);
        assert(a.suggested && eq(base,a.path) && a.options.hasCommission());
        assert(a.options.count<=Plans::Max);
        const auto planned=a.options.move[1];
        auto goal=r.preview(planned.path);
        assert(planned.path.len>=ShellLength && planned.path.len<=ShellLength+2 &&
               !planned.rescue && goal.hull && goal.kills && goal.foe && r.taskStroke(goal,planned.path.len));
        a.key(Key::Y);a.key(Key::Down);
        assert(a.comparing && a.focus==1 && eq(planned.path,a.path));
        a.key(Key::B);assert(!a.comparing && eq(base,a.path));
        a.key(Key::Y);a.key(Key::Down);a.key(Key::A);
        assert(a.selectedPlan==1 && a.suggested && !a.peril);
        a.key(Key::Down);
        assert(a.tracing() && !a.path.len);
        for(int step=0;step<Cells && !a.completeTrace();++step)a.key(Key::Y);
        assert(a.completeTrace() && eq(planned.path,a.path));
        assert(!std::memcmp(&before,&a.game,sizeof before));
        a.key(Key::Commit);
        assert(r.round==1 && r.taskWitness && !r.tasks.progress(1));
        assert(!r.plans(10,true).hasCommission());
        reload(a.game);
        auto timeout=before;
        timeout.run.round=2;
        assert(!timeout.run.plans(10,true).hasCommission());
        auto ready=before;
        ready.run.tasks.sea[1]|=missions[ShellTask].required<<2;
        assert(!ready.run.plans(10,true).hasCommission());
        auto none=before;
        for(auto& p:none.run.board)p={Shot,0};
        assert(!none.run.plans(10,true).hasCommission());
        ++n;
    }
    std::printf("PASS %d commission comparisons, 12-cell break, original first hint, cancel, trace, expiry and reload\n",n);
}
void guidedTouch() {
    for(int h:{0,592,720,840})for(int id:{ShellTask,SpellTask}) {
        App a;a.resize(h);
        a.game=missionOpening(id);
        auto tap=[&](Op action,int arg=0) {
            auto buttons=a.buttons();int i=buttons.find(action,arg);
            assert(i>=0 && buttons.items[i].enabled);
            auto target=buttons.items[i].rect;
            int x=target.cx(),y=target.cy()+a.layout.offset();
            a.touch(Touch::Down,x,y);a.touch(Touch::Up,x,y);
        };
        auto& r=a.game.run;
        const auto start=a.game;
        tap(Op::Start);tap(Op::Hint);
        assert(!a.comparing && a.path.len<=10 && a.suggested);
        auto base=a.path;
        tap(Op::Compare);tap(Op::Plan,1);
        const int length=id==ShellTask?14:4;
        assert(a.focus==1 && a.path.len==length);
        tap(Op::ClosePlans);
        assert(!a.comparing && !a.selectedPlan && a.path.len==base.len && a.path.cast==base.cast);
        tap(Op::Compare);tap(Op::Plan,1);tap(Op::UsePlan);
        assert(a.selectedPlan==1 && a.suggested && a.path.len==length);
        tap(Op::Cast);
        assert(!a.options.count && !a.path.cast);
        tap(Op::Cancel);tap(Op::Hint);tap(Op::Compare);tap(Op::Plan,1);tap(Op::UsePlan);tap(Op::Follow);
        assert(a.tracing() && !a.completeTrace() && !a.act(Op::Fire));
        for(int i=0;i<2;++i)tap(Op::TraceNext);
        tap(Op::TraceBack);assert(a.path.len==1);
        for(int i=0;i<length && !a.completeTrace();++i)tap(Op::TraceNext);
        assert(a.completeTrace() && a.path.cast && a.path.len==length);
        assert(!std::memcmp(&start,&a.game,sizeof start));
        auto wanted=missionOpening(id,true);
        tap(Op::Fire);assert(!std::memcmp(&wanted,&a.game,sizeof wanted));
        a.game=reload(a.game);
        assert(r.taskWitness && !r.plans(10,true).hasCommission());
        while(r.stage==Fight && r.round<9) {
            Path p;Forecast f;
            assert(r.hint(p) && r.resolve(p,a.game.meta,f));
        }
        assert(r.stage==Prize && r.tasks.progress(0)==1 && !r.taskWitness);
        reload(a.game);
    }
    std::puts("PASS touch comparison, cancellation, skill toggle, backtrack, advice and one mission after victory on two seeded natural charts");
}
void progress() {
    for(int kind=1;kind<Assignments;++kind)for(int round=0;round<=3;++round)
    for(int n:{11,12})for(int mp:{0,3,6,9}) {
        Game g=lighthouse();auto& r=g.run;
        assert(r.enlist(g.meta,kind,false));taskEncounter(g);
        r.round=round;
        auto p=taskStroke(r,n,true,mp>0);r.mana=mp;r.life=1;
        Forecast f;
        assert(r.preview(p).valid() && !r.taskWitness && !r.tasks.progress(0));
        const bool forecast=r.taskStroke(r.preview(p),n);
        assert(r.resolve(p,g.meta,f));
        assert(f.kills && f.cost==mp && r.stage==Prize);
        bool earned=kind==SwiftTask?round<3:round<2 && (kind==ShellTask?n>=ShellLength:mp>=6);
        assert(forecast==earned && !r.taskWitness && r.tasks.progress(0)==earned);
        reload(g);
    }
    for(int kind:{ShellTask,SpellTask}) {
        auto g=lighthouse();
        auto& r=g.run;
        assert(r.enlist(g.meta,kind,false));taskEncounter(g);
        for(int j=0;j<2;++j) {
            auto p=taskStroke(r);
            Forecast f;assert(r.resolve(p,g.meta,f) && f.foe && f.hull);
            assert(r.taskWitness && !r.tasks.progress(0));
            g=reload(g);
        }
        auto retired=g;
        retired.run.finish(retired.meta,false);
        assert(!retired.run.taskWitness && !retired.entry(0).tasks.progress(0));
        reload(retired);
        auto p=taskStroke(r,3,false,false);r.life=1;
        Forecast f;assert(r.resolve(p,g.meta,f) && !f.foe);
        assert(r.tasks.progress(0)==1 && !r.taskWitness);
        assert(r.pick(0,g.meta));
        taskEncounter(g);r.life=1;
        p=taskStroke(r,3,false,false);assert(r.resolve(p,g.meta,f) && !f.foe);
        assert(r.tasks.progress(0)==1);reload(g);
    }
    auto g=lighthouse();
    assert(g.run.enlist(g.meta,SwiftTask,false));
    taskEncounter(g,true);winTask(g,false);
    assert(!g.run.tasks.progress(0) && !g.meta.honors);
    std::puts("PASS 96 deadline/length/mana boundaries, one count per victory, cold resume, abandonment and boss excluded");
}
void deliveries() {
    int cases=0;
    for(int captain=0;captain<3;++captain)for(int id=1;id<Assignments;++id)
    for(int sea=0;sea<Sectors;++sea)for(int tide=0;tide<TideCount;++tide)for(bool paid:{false,true}) {
        Game g=readyTask(id,captain,sea,tide,paid);
        auto& m=g.meta;auto& r=g.run;
        reload(g);
        auto drop=g;
        drop.run.deliver(drop.meta);
        assert(!std::memcmp(&drop,&g,sizeof g));
        drop.run.finish(drop.meta,false);
        assert(!drop.entry(0).tasks.done(sea) && !drop.entry(0).tasks.fresh(sea));
        assert(drop.meta.honors==m.honors && drop.entry(0).tasks.ready(sea));
        reload(drop);
        auto again=g;again.meta.honors|=honorBit(captain,id,sea);
        const int reward=r.reward();
        for(auto* run:{&g,&again}){
            auto& v=run->run;
            int before=v.stars;
            const int quoted=v.battleLights(run->meta);
            taskEncounter(*run,true);winTask(*run,false);
            assert(quoted==v.stars-before && quoted==v.battleLights(run->meta));
            assert(v.tasks.done(sea) && v.tasks.fresh(sea)==(run==&g));
            assert(run->meta.sealsFor(captain,id)&(1<<sea));
            assert(v.stars==before+reward+TaskPay);
            v.deliver(run->meta);
            assert(v.stars==before+reward+TaskPay);
            assert(v.tasks.spending()==paid*BannerPrice);
            reload(*run);
            if(sea==Sectors-1) {
                assert(v.win && run->entry(0).tasks.done(sea));
                assert(run->meta.light==72-BannerPrice*paid+v.payout);
            }else{
                assert(v.stage==Prize && v.pick(0,run->meta) && v.stage==Camp);
                reload(*run);
                assert(v.sail(run->meta) && v.canSign() && !v.flag(id) && !v.task());
                assert(v.enlist(run->meta,id,true) && v.flag(id));
                assert(run->meta.light==72-BannerPrice*(paid+1));reload(*run);
            }
        }
        ++cases;
    }
    std::printf("PASS %d captain, task, sea, tide and payment combinations, first/repeat honors, withdrawal, next-sea unlock\n",cases);
}
void flags() {
    for(int kind=SwiftTask;kind<Assignments;++kind)for(int hero=0;hero<3;++hero)
    for(int sea=0;sea<Sectors;++sea)for(bool gate:{true,false}) {
        auto a=lighthouse(hero,sea,BlackTide,honorBit(hero,kind,sea));auto b=a;
        auto& r=a.run;auto& w=b.run;
        assert(r.enlist(a.meta,kind,true) && w.enlist(b.meta,kind,false));
        taskEncounter(a,gate);taskEncounter(b,gate);
        assert(r.mana-w.mana==(kind==SpellTask?SpellMana:0));
        assert(r.clawDamage()-w.clawDamage()==(kind==ShellTask?ShellRisk:0));
        assert(!std::memcmp(r.board,w.board,sizeof r.board) && r.rng==w.rng);
        for(int j=0;j<6;++j) {
            r.round=w.round=j;
            const int extra=kind==SwiftTask && j>=2?SwiftRisk:kind==SpellTask && !j?SpellRisk:0;
            assert(r.damage()-w.damage()==extra);
            if(j<3)assert(r.openingAttack(0,j)-w.openingAttack(0,j)==extra);
            const int next=kind==SwiftTask && j>=1?SwiftRisk:0;
            assert(r.nextHit().attack-w.nextHit().attack==next);
        }
        r.round=w.round=0;
        r.life=r.maxLife=w.life=w.maxLife=200;
        r.hp=r.maxhp=w.hp=w.maxhp=47;
        r.add(Anchor);w.add(Anchor);
        auto p=taskStroke(r,12,true,false);taskStroke(w,12,true,false);
        Report report;
        auto f=r.preview(p,&report);
        if(!f.valid() || f.kills!=1 || !f.hull)std::fprintf(stderr,"flag=%d captain=%d sea=%d gate=%d valid=%d killed=%d hull=%d incoming=%d\n",
            kind,hero,sea,gate,f.valid(),f.kills,f.hull,f.incoming);
        assert(f.valid() && f.kills==1 && f.hull);
        const int benefit=kind==SwiftTask?SwiftDamage:kind==ShellTask?ShellDamage:0;
        assert(report.amount[Report::Hit][Report::Banner]==benefit);
        assert(f.raw==w.preview(p).raw+benefit);
        assert(report.amount[Report::Wound][Report::Banner]==(kind==SpellTask?SpellRisk:0));
        if(kind==ShellTask) {
            auto shortPath=p;shortPath.len=3;
            const auto hit=r.preview(shortPath,&report);
            assert(hit.valid() && !hit.kills && hit.foe);
            assert(report.amount[Report::Wound][Report::Banner]==ShellRisk);
            assert(report.amount[Report::Wound][Report::Claws]==w.clawDamage());
            assert(hit.incoming==w.preview(shortPath).incoming+ShellRisk);
        }
        if(kind==SpellTask) {
            p.cast=true;r.mana=w.mana=6;
            f=r.preview(p,&report);
            assert(f.cost==6 && f.incoming==w.preview(p).incoming && !report.amount[Report::Wound][Report::Banner]);
        }
        assert(r.resolve(p,a.meta,f) && f.foe && f.hull);
        reload(a);
    }
    std::puts("PASS 54 paid flags vs same charts, opening and subsequent intent, spending, damage and per-turn reports");
}
void damaged() {
    auto g=readyTask();
    auto invalid=[&](Game bad) {
        unsigned char data[SaveSize];
        assert(!check(bad) && !encode(bad,data,SaveSize));
    };
    for(int n=0;n<9;++n) {
        auto bad=g;
        auto& r=bad.run;
        switch(n) {
        case 0:r.tasks.sea[0]|=128;break;
        case 1:r.tasks.sea[0]|=TaskLog::First;break;
        case 2:r.tasks.sea[0]|=TaskLog::Delivered;break;
        case 3:r.tasks.sea[0]|=TaskLog::Flag;break;
        case 4:r.tasks.sea[2]=ShellTask;break;
        case 5:r.taskWitness=1;break;
        case 6:bad.meta.honors=1u<<28;break;
        case 7:r.magic&=~TaskRules;break;
        case 8:r.fights=1;break;
        }
        invalid(bad);
    }
    unsigned char bytes[SaveSize];
    assert(encode(g,bytes,sizeof bytes));
    // Retain a matching file checksum to exercise individual field guards.
    for(int offset:{1947,1948,1949,1951,1952,1955,1956,1959,2019}) {
        auto copy=g;
        unsigned char wire[SaveSize];
        std::memcpy(wire,bytes,sizeof wire);wire[16+offset-90]=255;
        uint32_t tag=2166136261u;
        for(int j=0;j<2024;++j)tag=(tag^wire[16+j])*16777619u;
        std::memcpy(wire+12,&tag,4);
        assert(!decode(copy,wire,sizeof wire) && !std::memcmp(&copy,&g,sizeof copy));
    }
    for(int j=0;j<20;++j) {
        g.run.begin(200+j,j%3,g.meta,High);
        assert(g.run.enlist(g.meta,1+j%3,false));
        g.run.finish(g.meta,false);
        reload(g);
    }
    assert(g.meta.recorded()==16 && g.entry(15).tasks.id(0)==2);
    std::puts("PASS v13 invalid tasks, rings, fees, stamps and compact checkpoint extension");
}
void cargo() {
    for(int pick=0;pick<3;++pick) {
        auto base=folioExample(2);
        assert(base.run.storesCargo() && base.run.pick(pick,base.meta));
        base=reload(base);
        assert(!base.run.kit && base.run.tasks.firstPrize()==pick+1);
        assert(!base.run.primedPowder() && !base.run.supplyShield());
        auto bad=base;
        bad.run.magic|=FiredOnce;
        assert(!check(bad));
        for(int sea=0;sea<Sectors;++sea)for(int tower:{NoKit,PowderKit,ShieldKit}) {
            auto g=base;
            auto& r=g.run;
            r.day=Leg*(sea+1)-1;r.kit=tower;r.hp=r.maxhp=47;
            r.enter(0);assert(r.stage==Fight);
            const int powder=GatePowder*(pick==1),shield=GateShield*(pick==2);
            assert(r.mana==3 && !r.supplyShield() && r.primedPowder()==powder);
            assert(r.openingShield()==8*(tower==ShieldKit));
            bad=g;bad.run.magic|=FiredOnce;assert(!check(bad));
            // The second round is independent of the turn on which the first cannon fires.
            if(sea<2)r.life=r.maxLife=160;
            // Three coins cancel the surge and leave six mana for the final raid.
            for(auto& c:r.board)c={Coin,0};
            const Path path{3,{0,1,2}};
            Forecast f;
            assert(r.resolve(path,g.meta,f) && f.hull && f.foe);
            g=reload(g);
            assert(r.round==1 && r.primedPowder()==powder && r.supplyShield()==shield);
            assert(r.kit==(tower==PowderKit?PowderKit:NoKit));
            if(!powder){bad=g;bad.run.magic|=FiredOnce;assert(!check(bad));}
            r.hp=r.maxhp; // Isolate the cargo from the second boss's heavy attack.
            for(auto& c:r.board)c={Shot,0};
            Report report;
            const auto first=r.preview(path,&report);
            if(!first.valid() || !first.foe || !first.hull || first.raidCut!=r.raid() || report.amount[Report::Hit][Report::Cargo]!=powder)
                std::fprintf(stderr,"claim=%d sea=%d tower=%d valid=%d hp=%d->%d foe=%d->%d mp=%d raid=%d cut=%d cargo=%d pow=%d\n",
                    pick,sea,tower,first.valid(),r.hp,first.hull,r.life,first.foe,r.mana,r.raid(),first.raidCut,report.amount[Report::Hit][Report::Cargo],powder);
            assert(first.valid() && first.foe && first.hull && first.raidCut==r.raid() && report.amount[Report::Hit][Report::Cargo]==powder);
            assert(report.amount[Report::Shield][Report::Cargo]==shield);
            assert(report.amount[Report::Hit][Report::Tower]==6*(tower==PowderKit));
            assert(!report.amount[Report::Shield][Report::Tower]);
            assert(r.primedPowder()==powder && r.supplyShield()==shield && !(r.magic&FiredOnce));
            assert(r.resolve(path,g.meta,f) && f.hull && f.foe && first.raw==f.raw);
            g=reload(g);
            assert(r.round==2 && bool(r.magic&FiredOnce)==bool(powder) && !r.kit);
            assert(!r.primedPowder() && !r.supplyShield());
            for(auto& c:r.board)c={Shot,0};
            r.life=1;
            assert(r.preview(path,&report).valid() && !report.amount[Report::Hit][Report::Cargo]);
            assert(!report.amount[Report::Shield][Report::Cargo]);
            assert(r.resolve(path,g.meta,f) && !f.foe && !(r.magic&FiredOnce));
            if(sea<2)reload(g);
        }
    }
    std::puts("PASS 27 preloaded prize, gate and tower combinations, delayed fire, shield, preview, reload and reset");
}
void receipts() {
    char csv[CsvCapacity+1];
    auto table=[&](const Game& g,int fields){
        const int n=g.csv(csv,CsvCapacity);
        assert(n && n<CsvCapacity && !g.csv(csv,n-1));
        csv[n]=0;
        int seen=1,lines=0;
        for(int i=0;i<n;++i) {
            if(csv[i]==',')++seen;
            if(csv[i]=='\n'){assert(seen==fields);++lines;seen=1;}
        }
        assert(lines==g.entries()+1);
    };
    for(int slot=0;slot<3;++slot) {
        auto g=folioExample(2);
        assert(!g.run.tasks.firstPrize() && !g.run.pick(3,g.meta));
        assert(g.run.pick(slot,g.meta));
        g=reload(g);
        assert(g.entry(0).tasks.firstPrize()==slot+1);
        g.run.finish(g.meta,false);
        reload(g);table(g,76);
        assert(std::strstr(csv,slot==0?"\"3 金币\"":slot==1?"\"火药\"":"\"盾板\""));
        assert(g.entry(0).tasks.firstPrize()==slot+1 && !g.entry(1).tasks.firstPrize());
    }
    auto g=cashPier(true);
    auto& r=g.run;
    assert(r.tasks.coverageDrops()==1 && r.tasks.fleetDrops()==1);
    g=reload(g);
    r.stage=Trade;
    for(int i=1;i<11;++i) {
        r.gold=11;--r.hp;assert(r.purchase(3));
        assert(r.tasks.coverageDrops()==lo(7,i+1) && r.tasks.fleetDrops()==lo(7,i+1));
    }
    r.stage=Camp;
    r.finish(g.meta,false);reload(g);table(g,76);
    assert(std::strstr(csv,"\"0.6.0\"") && std::strstr(csv,",7,7,0,\"未接取\",0,0,0,0"));
    auto bad=g;bad.meta.log[0].totals.paid=20;assert(!check(bad));
    bad=g;bad.meta.log[0].unique^=relicBit(Ledger);assert(!check(bad));
    bad=g;bad.meta.log[0].tasks.notePrize(0);assert(!check(bad));
    auto paid=readyTask(ShellTask,Warden,1,High,true);
    taskEncounter(paid,true);winTask(paid,false);
    table(paid,76);
    assert(std::strstr(csv,"18,\"未接取\",0,0,0,0,\"破甲\",3,1,1,1,,,,,,\"紧急布防\"\r\n"));
    table(load("tests/fixtures/v8-logbook.bin",8),38);
    table(load("tests/fixtures/v9-logbook.bin",9),48);
    table(load("tests/fixtures/v10-logbook.bin",10),56);
    table(load("tests/fixtures/v12-career.bin",12),75);
    std::puts("PASS first prizes, dual payment thresholds, bounded counts and exact 38/48/56/75/76-column journals");
}
void controls() {
    int n=0;
    for(int height:{0,592,720,840})for(int kind=1;kind<Assignments;++kind)
    for(int who=0;who<3;++who)for(bool paid:{false,true}) {
        App a;a.resize(height);
        a.game=lighthouse(who,0,High,paid?honorBit(who,kind,1):0);
        a.game.meta.light=paid?BannerPrice:0;
        const auto before=a.game;
        auto tap=[&](Op action,int arg=0){
            auto list=a.buttons();const int i=list.find(action,arg);
            assert(i>=0);const auto b=list.items[i].rect;
            a.touch(Touch::Down,b.cx(),a.layout.offset()+b.cy());
            a.touch(Touch::Up,b.cx(),a.layout.offset()+b.cy());
        };
        assert(a.act(Op::Port) && a.act(Op::Next) && a.act(Op::Next));
        a.key(Key::Cast);
        assert(a.page==Page::Lighthouse && a.taskHero()==who && !a.newTask());
        assert(!a.act(Op::SignTask) && !a.act(Op::OfferFlag));
        for(int i=0;i<3;++i) {
            a.key(Key::Down);assert(a.mission==(i+1)%3+1);
            tap(Op::PickTask,(i+1)%3);
        }
        while(a.sheet)a.key(Key::Left);
        while(a.sheet<2)a.key(Key::Right);
        assert(a.taskHero()==2);
        a.key(Key::B);assert(a.page==Page::Port && a.sheet==2);
        a.key(Key::B);assert(a.act(Op::Start) && !a.dirty);
        if(height)tap(Op::Tasks);else a.key(Key::Cast);
        assert(a.page==Page::Lighthouse && a.newTask() && a.taskHero()==who);
        a.key(Key::B);
        assert(a.page==Page::Sailing && !std::memcmp(&before,&a.game,sizeof before) && !a.dirty);
        if(height){tap(Op::Tasks);tap(Op::PickTask,kind-1);}
        else{a.key(Key::Cast);for(int j=1;j<kind;++j)a.key(Key::Down);}
        assert(a.mission==kind && !a.dirty);
        if(paid) {
            if(height)tap(Op::OfferFlag);else a.key(Key::Y);
            assert(a.page==Page::FlagConfirm && !a.dirty && !a.act(Op::SignTask));
            auto reopened=reload(a.game);
            assert(!std::memcmp(&reopened,&before,sizeof before));
            a.key(Key::B);
            assert(a.page==Page::Lighthouse && a.mission==kind && !a.dirty);
            assert(a.act(Op::OfferFlag));
            if(height)tap(Op::RaiseFlag);else a.key(Key::A);
        }else {
            assert(!a.act(Op::OfferFlag) && !a.act(Op::RaiseFlag) && !a.dirty);
            if(height)tap(Op::SignTask);else a.key(Key::A);
        }
        assert(a.page==Page::Sailing && a.game.run.task()==kind && a.dirty);
        assert(a.game.run.flag(kind)==paid && !a.game.meta.light);
        assert(!a.act(Op::RaiseFlag) && !a.act(Op::SignTask));reload(a.game);
        assert(a.act(Op::Tasks) && !a.newTask() && a.mission==kind);
        assert(!a.act(Op::OfferFlag) && !a.act(Op::SignTask));
        a.key(Key::B);
        assert(a.page==Page::Sailing && a.act(Op::Inspect) && a.act(Op::Back));
        ++n;
    }
    std::printf("PASS %d chart and port controls, flag preview, cancellation, reload and single charge\n",n);
}
}
int main(){
    compatibility();career();sign();progress();commissionHints();guidedTouch();deliveries();flags();damaged();cargo();receipts();controls();
}
