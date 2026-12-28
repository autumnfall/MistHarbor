#include "app.hpp"
#include "contracts.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>
using namespace mh;

static void button(App& a,Op op,int arg=0) {
    auto list=a.buttons();
    int i=list.find(op,arg);
    assert(i>=0 && list.items[i].enabled);
    auto rect=list.items[i].rect;
    int y=rect.cy()+a.layout.offset();
    a.touch(Touch::Down,rect.cx(),y);
    assert(a.held==i);
    a.touch(Touch::Up,rect.cx(),y);
    assert(a.held==-1);
}
static void point(App& a,Touch t,int n) {
    a.touch(t,a.layout.centerX(n),a.layout.centerY(n)+a.layout.offset());
}
static void drag(App& a,std::initializer_list<int> route) {
    for(auto i:route)point(a,a.dragging?Touch::Move:Touch::Down,i);
}
static App first(int height=0,int who=0,bool training=false) {
    App a;
    a.seed=20261226;
    a.resize(height);
    button(a,training?Op::Training:Op::Start);
    button(a,Op::Choose,who);
    button(a,Op::Depart);
    if(!training) {
        assert(a.game.run.stage==Chart && a.game.run.lanes()==3);
        button(a,Op::Side);
    }
    assert(a.fighting() && a.current().run.captain==who);
    assert(a.current().run.hp==(training?10:32));
    return a;
}
static void checkButtons(const App& a) {
    auto list=a.buttons();
    assert(list.count>0);
    for(int i=0;i<list.count;++i) {
        auto b=list.items[i].rect;
        assert(b.x>=0 && b.y>=0 && b.x+b.w<=a.layout.width && b.y+b.h<=a.layout.height);
        assert(list.hit(b.cx(),b.cy())==i);
        for(int j=0;j<i;++j) {
            auto c=list.items[j].rect;
            assert(b.x>=c.x+c.w || b.y>=c.y+c.h || c.x>=b.x+b.w || c.y>=b.y+b.h);
        }
    }
}
static void lessons() {
    for(int height:{0,592,640,724,840})for(int who=0;who<3;++who) {
        auto a=first(height,who,true);
        auto& r=a.drill.run;
        checkButtons(a);
        button(a,Op::Hint);
        auto lesson=a.path;
        assert(a.suggested && lesson.len==(who==0?7:8));
        button(a,Op::Cancel);
        drag(a,{18,12,14});
        assert(a.path.len==4 && a.path.cell[2]==13 && r.preview(a.path).last==Crab);
        if(who==Gunner)drag(a,{35}); // one sparse move must cover three diagonal shells
        if(who==Warden)drag(a,{15,22,23,17});
        if(who==Corsair)drag(a,{8,10,16});
        assert(a.path.len==lesson.len);
        for(int i=0;i<a.path.len;++i)assert(lesson.cell[i]==a.path.cell[i]);
        auto f=r.preview(a.path);
        assert(f.valid() && f.used==6 && f.combo==1 && f.kills==1);
        if(who==Gunner)assert(f.hit==12 && f.foe==0 && f.incoming==0 && f.hull==10);
        if(who==Warden)assert(f.blocked==8 && f.counter==10 && f.hull==10 && f.foe==2);
        if(who==Corsair)assert(!f.gain && f.charge==4 && f.hit==2 && f.shield==4 && f.hurt==4 && f.hull==6 && f.coins==4);
        point(a,Touch::Up,a.path.last());
        assert(a.page==Page::Debrief && r.turns==1 && a.strike.shown);
        assert(std::memcmp(&a.strike.result,&f,sizeof f)==0);
        assert(r.hp==f.hull+a.strike.bonusHp && r.gold==f.coins+a.strike.bonusGold);
        assert(a.strike.bonusGold==(who==Gunner?5:0) && a.strike.bonusHp==(who==Gunner?2:0));
        assert(a.game.run.stage==Idle && !a.dirty);
        checkButtons(a);
        button(a,Op::Review);
        assert(a.page==Page::Review && a.pages()>=1);
        checkButtons(a);
        a.key(Key::B);
        assert(a.page==Page::Debrief && !a.dirty);
        button(a,Op::Again);
        assert(!a.strike.shown && r.hp==10 && !r.turns);
        button(a,Op::Hint);button(a,Op::Fire);
        button(a,Op::Reselect);button(a,Op::Back);
        assert(!a.training && a.page==Page::Home);
    }
    std::puts("PASS three captain gestures, sparse diagonal motion, pre/post rewards at five sizes");
}
static void followLesson() {
    int follows=0;
    for(int h:{0,592,640,720,840})for(int who=0;who<3;++who) {
        auto a=first(h,who,true);
        const Game original=a.drill;
        button(a,Op::Follow);
        assert(a.tracing() && a.example.len==(who?8:7) && a.nextTraceCell()==18);
        checkButtons(a);
        assert(!a.act(Op::Fire) && !a.act(Op::TraceBack) && !a.act(Op::Mix));
        assert(!a.act(Op::Hint) && !a.act(Op::Compare));
        // A mistaken tap, a sparse stroke, pen lifts, a detour off the edge,
        // backtracking over a crab and switching to the controller.
        point(a,Touch::Down,14);point(a,Touch::Up,14);
        assert(!a.path.len && a.tracing());
        drag(a,{18,12,14});point(a,Touch::Up,14);
        assert(a.path.len==4 && a.path.last()==14 && !a.dragging);
        a.key(Key::Commit);
        assert(a.tracing() && !a.strike.shown);
        point(a,Touch::Down,14);point(a,Touch::Move,13);point(a,Touch::Up,13);
        assert(a.path.len==3 && a.nextTraceCell()==14);
        point(a,Touch::Down,14);
        a.touch(Touch::Move,-3,-3);a.touch(Touch::Up,-2,-2);
        assert(a.path.len==4 && a.tracing() && !a.outside);
        button(a,Op::TraceBack);a.key(Key::A);
        assert(a.path.len==4 && a.path.last()==14);
        button(a,Op::TraceNext);a.key(Key::B);
        assert(a.path.len==4);
        if(who==Gunner) {
            drag(a,{14,35});point(a,Touch::Up,35);
        }else {
            for(int j=4;j<a.example.len;++j) {
                int n=a.nextTraceCell();point(a,Touch::Down,n);point(a,Touch::Up,n);
            }
        }
        assert(a.completeTrace() && !a.act(Op::TraceNext));
        assert(!a.dirty && !std::memcmp(&a.drill,&original,sizeof original));
        auto result=original.run.preview(a.example);
        button(a,Op::Fire);
        assert(a.page==Page::Debrief && !a.tracing() && !a.dirty &&
              !std::memcmp(&result,&a.strike.result,sizeof result));
        button(a,Op::Again);button(a,Op::Hint);a.key(Key::Down);a.key(Key::A);
        assert(a.tracing() && a.path.len==1);
        a.key(Key::X);assert(!a.path.len && !a.tracing());
        button(a,Op::Follow);button(a,Op::TraceNext);
        a.touch(Touch::Cancel,0,0);
        assert(!a.tracing() && !a.path.len && !a.dirty);
        // An interrupted live trace does not change the saved voyage or consume RNG.
        auto b=first(h,who);b.saved(true);auto before=b.game;
        button(b,Op::Hint);button(b,Op::Follow);button(b,Op::TraceNext);
        b.key(Key::Start);assert(!b.tracing() && b.page==Page::Paused);
        b.key(Key::Start);assert(b.fighting() && !b.dirty);
        assert(!std::memcmp(&b.game,&before,sizeof before));
        b.key(Key::X);b.key(Key::Down);b.key(Key::Y);
        b.resize(h);assert(!b.path.len && !b.tracing());
        button(b,Op::Hint);button(b,Op::Follow);
        auto expect=b.game;
        Forecast f;assert(expect.run.resolve(b.example,expect.meta,f));
        while(!b.completeTrace())b.key(Key::Y);
        assert(!b.dirty && !b.strike.shown);
        b.key(Key::Commit);
        assert(!b.tracing() && b.dirty && !std::memcmp(&b.game,&expect,sizeof expect));
        ++follows;
    }
    std::printf("PASS %d guided starts, tap, lift, sparse drag, undo, keys, cancel, resize and live confirmation\n",follows);
}
struct Outcomes {
    int total=0,alive=0,shortest=Cells+1,best=0;
    // No hint depth limit: prove the danger board cannot be solved with
    // a longer handmade line either. Only exercise the chosen small boards.
    void enumerate(const Run& r,Path& p) {
        if(p.len>=3) {
            auto f=r.preview(p);
            if(f.valid()){
                ++total;
                if(f.hull){++alive;shortest=lo(shortest,p.len);best=hi(best,f.hull);}
            }
        }
        int last=p.last();
        for(int i=last<0?0:hi(0,last-N-1);i<(last<0?Cells:lo(Cells,last+N+2));++i) {
            if(p.has(i) || (last<0?r.board[i].type==Crab:!near(i,last)))continue;
            if(r.push(p,i)==None){enumerate(r,p);--p.len;}
        }
    }
};
static void netControls() {
    for(int height:{0,592,720,840}) {
        App a=first(height);
        auto& r=a.game.run;
        r.add(Net);
        for(int i:{16,22,28})r.board[i]={Shot,0};
        const Game before=a.game;
        // The real board has a shield at 15 and a ready cannon at 16.
        // Entering 15, even slowly, must not lock the shield or count it.
        assert(r.board[15].type==Ward);
        auto direct=a;
        drag(direct,{18,12,13,14,15});
        assert(direct.path.len==4 && direct.path.last()==14 && direct.rejected==None);
        direct.tick(1500);
        point(direct,Touch::Move,15);
        assert(direct.path.len==4 && !std::memcmp(&direct.game,&before,sizeof before));
        drag(direct,{16,22,28});point(direct,Touch::Up,28);
        assert(direct.strike.shown && direct.strike.path.len==7 && !direct.strike.path.has(15));
        auto fast=a;
        drag(fast,{18,12,14,16,28});point(fast,Touch::Up,28);
        assert(!std::memcmp(&direct.game,&fast.game,sizeof before));
        auto lifted=a;
        drag(lifted,{18,12,13,14,16});point(lifted,Touch::Up,16);
        assert(lifted.path.len==5 && lifted.path.last()==16 && !lifted.path.has(15));
        drag(lifted,{22,28});point(lifted,Touch::Up,28);
        assert(!std::memcmp(&direct.game,&lifted.game,sizeof before));
        drag(a,{18,12,13,14});point(a,Touch::Up,14);
        assert(a.buttons().find(Op::Fire)>=0 && !a.dragging && a.path.last()==14 && !r.round);
        auto stop=a;button(stop,Op::Fire);
        assert(stop.game.run.round==1 && stop.strike.result.kills==1 && !stop.strike.result.combo);
        stop=a;button(stop,Op::Cancel);
        assert(!stop.path.len && !std::memcmp(&stop.game,&before,sizeof before));
        point(a,Touch::Down,17);point(a,Touch::Up,17);
        assert(a.path.len==4 && !r.round);
        auto pad=a;
        for(int i:{16,22,28}) {
            point(a,Touch::Down,i);point(a,Touch::Up,i);
            if(i!=28)assert(!r.round && !a.dragging && a.path.last()==i);
        }
        assert(r.stage==Prize && a.strike.path.len==7 && !a.strike.path.has(15));
        assert(!std::memcmp(&direct.game,&a.game,sizeof before));
        for(auto k:{Key::Right,Key::Right,Key::A,Key::Down,Key::A,Key::Down,Key::A,Key::A})pad.key(k);
        assert(!std::memcmp(&pad.game,&a.game,sizeof before));
    }
    std::puts("PASS net lift, stop, cancel, reject, distant taps and matching D-pad attack");
}
static void netLanding() {
    int jumps=0;
    for(int height:{0,592,640,720,840}) {
        App start=first(height);
        auto& r=start.game.run;
        r.add(Net);
        for(auto& t:r.board)t={Ward,0};
        r.board[14]={Crab,6};
        for(int i:{18,12,13})r.board[i]={Shot,0};
        const Game initial=start.game;
        drag(start,{18,12,13,14});
        assert(r.links(start.path).lit[15] && r.links(start.path).lit[16]);
        // Both destinations are playable and the same colour. A lift
        // accepts the near one, while a continuous drag skips it.
        auto close=start;
        drag(close,{15});
        assert(close.path.last()==14 && close.hover==15);
        point(close,Touch::Up,15);
        assert(close.path.len==5 && close.path.last()==15 && !close.dragging);
        assert(!std::memcmp(&close.game,&initial,sizeof initial));
        auto tapped=start;
        point(tapped,Touch::Up,14);
        drag(tapped,{15,16,17});point(tapped,Touch::Up,17);
        drag(close,{16,17});point(close,Touch::Up,17);
        assert(tapped.strike.shown && tapped.strike.path.has(15) && close.strike.path.has(15));
        assert(!std::memcmp(&tapped.game,&close.game,sizeof initial));

        auto reset=start;
        drag(reset,{15,14});point(reset,Touch::Up,14);
        assert(reset.path.len==4 && !reset.game.run.turns);
        point(reset,Touch::Down,13);point(reset,Touch::Up,13);
        assert(reset.path.len==4 && !reset.game.run.turns);
        point(reset,Touch::Down,16);point(reset,Touch::Up,16);
        assert(reset.path.len==5 && reset.path.last()==16);
        auto retarget=reset;
        button(retarget,Op::TraceBack);
        assert(retarget.path.len==4 && retarget.cursor==14 && retarget.path.last()==14);
        assert(!std::memcmp(&retarget.game,&initial,sizeof initial));
        drag(retarget,{15,16,17});point(retarget,Touch::Up,17);
        assert(!std::memcmp(&retarget.game,&close.game,sizeof initial));
        point(reset,Touch::Down,14);point(reset,Touch::Up,14);
        assert(reset.path.len==4 && reset.path.last()==14);
        button(reset,Op::Fire);
        assert(reset.strike.path.len==4 && reset.strike.result.kills==1);

        auto cancel=start;
        drag(cancel,{15});cancel.touch(Touch::Cancel,0,0);
        assert(!cancel.dragging && !cancel.path.len && !std::memcmp(&cancel.game,&initial,sizeof initial));
        cancel=start;
        drag(cancel,{15});cancel.touch(Touch::Up,-1,-1);
        assert(!cancel.dragging && !cancel.path.len && !std::memcmp(&cancel.game,&initial,sizeof initial));
        cancel=start;
        drag(cancel,{15});cancel.resize(height);
        assert(!cancel.dragging && !cancel.path.len && !std::memcmp(&cancel.game,&initial,sizeof initial));

        for(int n=0;n<Cells;++n) {
            if(hi(dist(n%N,2),dist(n/N,2))!=2)continue;
            auto base=start;
            if(base.path.has(n)) {
                base.cancel();
                auto& g=base.game.run;
                for(int i:{18,12,13})g.board[i]={Ward,0};
                for(int i:{3,9,15})g.board[i]={Shot,0};
                drag(base,{3,9,15,14});
            }
            assert(base.game.run.links(base.path).lit[n]);
            for(int samples:{1,4,29}) {
                auto probe=base;
                const auto& l=probe.layout;
                for(int k=1;k<=samples;++k) {
                    const int x=l.centerX(14)+(l.centerX(n)-l.centerX(14))*k/samples;
                    const int y=l.centerY(14)+(l.centerY(n)-l.centerY(14))*k/samples;
                    probe.touch(Touch::Move,x,y+l.offset());
                    assert(probe.path.len==4 || (probe.path.len==5 && probe.path.last()==n));
                }
                point(probe,Touch::Up,n);
                assert(probe.path.len==5 && probe.path.last()==n && !probe.dragging);
                assert(!std::memcmp(&probe.game,&base.game,sizeof initial));
                ++jumps;
            }
        }
        // Move backwards through the preceding shot to reach a far cell.
        auto back=start;
        back.cancel();
        for(int i:{18,12,13})back.game.run.board[i]={Ward,0};
        for(int i:{3,2,7})back.game.run.board[i]={Shot,0};
        drag(back,{3,2,7,14,7,0});
        assert(back.path.len==5 && back.path.cell[3]==14 && back.path.last()==0);
        // With no legal outer start, a three-tile near swipe still works.
        auto local=start;
        for(auto& t:local.game.run.board)t={Crab,6};
        for(int i:{18,12,13})local.game.run.board[i]={Shot,0};
        for(int i:{9,15,21})local.game.run.board[i]={Ward,0};
        assert(!local.game.run.links(local.path).hasJump(14));
        drag(local,{9,15,21});
        assert(local.path.len==7 && local.path.last()==21);
    }
    std::printf("PASS %d net landings, all outer cells, sparse/slow input, same colour, near lift, return and cancel\n",jumps);
}
static void exercises() {
    int count=0;
    for(int h:{0,592,640,720,840})for(int who=0;who<3;++who) {
        App a;
        a.resize(h);a.game.run.begin(77u,who,a.game.meta,0);a.game.run.enter(0);
        const auto original=a.game;
        button(a,Op::Training);button(a,Op::Choose,who);checkButtons(a);
        a.key(Key::Left);assert(a.studying(LastChance));
        a.key(Key::Right);assert(a.studying(Basic));
        button(a,Op::SwitchExercise);assert(a.studying(LongChain));
        button(a,Op::Depart);
        auto& r=a.drill.run;
        assert(r.hp==16 && r.captain==who && r.armoredCrab() && r.board[14].hp==8);
        auto partial=a;
        drag(partial,{18,12,13,14});point(partial,Touch::Up,14);
        assert(partial.inspectingCrab() && partial.missedBy==2 && !partial.drill.run.round);
        drag(partial,{30,12,13,14});point(partial,Touch::Up,14);
        assert(partial.page==Page::Debrief && !partial.achieved());
        button(a,Op::Follow);assert(a.example.len==10);
        for(int i=0;i<10;++i)button(a,Op::TraceNext);
        button(a,Op::Fire);
        assert(a.page==Page::Debrief && a.achieved() && a.strike.result.used==8);
        assert(a.strike.result.combo && a.strike.result.kinds[who]==(who==0?9:4));
        a.key(Key::Y);assert(a.studying(LastChance) && a.fighting());
        assert(r.enemy==GhostShip && r.hp==10 && r.shuffle==1 && !r.mixed && !r.round);
        const auto hazard=a.drill;
        assert(!a.act(Op::Follow));checkButtons(a);
        Outcomes start,after;Path path;
        if(!h) {
            start.enumerate(r,path);
            assert(start.total==747 && !start.alive && !path.len);
        }
        button(a,Op::Hint);
        assert(a.suggested && a.peril && !a.act(Op::Follow));
        auto loss=a;
        button(loss,Op::Fire);
        assert(loss.page==Page::Debrief && !loss.achieved() && !loss.drill.run.hp);
        button(loss,Op::Again);
        assert(!std::memcmp(&loss.drill,&hazard,sizeof hazard));
        a.key(Key::Y);
        assert(!r.shuffle && !r.turns && r.hp==10 && r.mixed && r.crabs()==1);
        if(!h) {
            after.enumerate(r,path);
            assert(after.total==2147);
            if(who==Gunner)assert(after.alive==1794 && after.best==7 && after.shortest==8);
            else assert(after.alive==828 && after.best==3 && after.shortest==9);
        }
        button(a,Op::Follow);
        assert(a.example.len==10);
        for(int i=0;i<10;++i)a.key(Key::Y);
        a.key(Key::A);
        assert(a.achieved() && a.page==Page::Debrief && r.hp==(who==Gunner?7:3) && r.turns==1);
        assert(a.strike.result.unload && a.strike.result.deflected==8);
        checkButtons(a);button(a,Op::SwitchExercise);assert(a.studying(Basic) && r.hp==10);
        a.key(Key::X);a.key(Key::A);
        assert(a.achieved());
        button(a,Op::Opponents);button(a,Op::Target,2);button(a,Op::Depart);
        a.key(Key::Start);button(a,Op::Home);
        assert(!a.dirty && !std::memcmp(&a.game,&original,sizeof original));
        ++count;
    }
    std::printf("PASS %d exercise cycles, 10-cell iron crab, 747 unsafe strokes and 1794 (gunner) or 828 of 2147 surviving after shuffle\n",count);
}
static void gestures() {
    for(int h:{0,640}) {
        auto a=first(h);
        auto& r=a.game.run;
        Game copy=a.game;
        a.saved(true);
        drag(a,{18,12,13,12});
        assert(a.path.len==2);
        point(a,Touch::Up,12);
        drag(a,{18,12,13,14,21,28});
        assert(r.preview(a.path).missing==1);
        point(a,Touch::Up,28);
        drag(a,{18,12,13,18});
        assert(a.rejected==Occupied);
        point(a,Touch::Up,18);
        drag(a,{18,12,13,14,21,35});
        a.touch(Touch::Up,-1,-1);
        drag(a,{18,12,13,14});
        a.touch(Touch::Cancel,0,0);
        drag(a,{18,12,13,19});
        point(a,Touch::Up,19);
        assert(!a.dragging && !a.path.len && !a.dirty && !std::memcmp(&copy,&a.game,sizeof copy));
        r.board[14].hp=8;
        drag(a,{18,12,14});
        assert(a.rejected==TooTough && a.path.len==3);
        point(a,Touch::Up,14);
        assert(!r.round);
        r.board[14].hp=6;
        drag(a,{18,12,13,14,21,14});
        point(a,Touch::Up,14);
        assert(r.round==1 && r.life==12 && r.hp==24 && r.crabs()==0);
        button(a,Op::Mix);
        assert(r.round==1 && r.crabs()==0 && !r.shuffle);
    }
    std::puts("PASS invalid drag, backtracking, outside release, cancelled touch and stop on crab");
}
static void crabStudy() {
    for(int height:{0,592,640,724,840}) {
        auto a=first(height,Warden);
        a.saved(true);
        auto& r=a.game.run;
        r.board[14].hp=8;
        r.board[7]={Shot,0};
        auto copy=a.game;
        point(a,Touch::Down,14);point(a,Touch::Up,14);
        assert(a.inspectingCrab() && a.crabGuide.path.len==5 && !a.path.len && !a.dragging);
        assert(a.buttons().find(Op::Cancel)>=0 && a.buttons().find(Op::Fire)<0);
        a.key(Key::Commit);a.key(Key::Y);
        assert(!r.round && r.shuffle==1 && !a.dirty);
        a.key(Key::B);assert(!a.inspectingCrab() && a.fighting());
        a.key(Key::A);assert(a.inspectingCrab());
        a.key(Key::A);assert(!a.inspectingCrab());
        drag(a,{18,12,13,14});
        assert(a.rejected==TooTough && a.crabGuide.path.cell[3]==7);
        point(a,Touch::Up,14);
        assert(a.inspectingCrab() && a.missedBy==2 && a.crabGuide.path.len==5);
        button(a,Op::Cancel);
        // Simulate a release just across the border, outside the sample circle.
        drag(a,{18,12,13});
        a.touch(Touch::Up,a.layout.centerX(14)-a.layout.pitch/2+1,a.layout.centerY(14)+a.layout.offset());
        assert(!a.inspectingCrab() && !r.round);
        a.cursor=18;
        for(Key k:{Key::A,Key::Up,Key::A,Key::Right,Key::A,Key::Right,Key::A})a.key(k);
        assert(a.rejected==TooTough && a.crabGuide.path.len==5);
        a.key(Key::Commit);
        assert(!r.round && !a.dirty && !std::memcmp(&copy,&a.game,sizeof copy));
        a.key(Key::B);
        assert(a.path.len==2 && a.cursor==12 && a.rejected==None);
        a.cancel();
        drag(a,{18,12,13,14,7,14});
        assert(a.rejected==None && a.path.len==5 && !a.crabGuide.path.len);
        point(a,Touch::Up,14);
        assert(r.round==1 && !r.crabs() && a.strike.result.used==8);
        auto b=first(height);
        b.game.run.life=1;
        drag(b,{18,12,13});
        assert(!b.crabGuide.path.len);
        b.touch(Touch::Cancel,0,0);
        b.game.run.life=12;
        point(b,Touch::Down,14);point(b,Touch::Up,14);
        auto path=b.crabGuide.path;
        for(int i=0;i<path.len;++i) {
            point(b,i?Touch::Move:Touch::Down,path.cell[i]);
            assert(b.path.len==i+1);
            if(i+1<path.len)assert(b.crabGuide.path.len==path.len);
        }
        point(b,Touch::Up,path.last());
        assert(b.strike.result.kills==1 && b.game.run.round==1);
    }
    std::puts("PASS crab study by touch and A, weak shot, correction, edge safety, undo and lethal shot at five sizes");
}
static void crabLesson() {
    int tested=0;
    for(int height:{0,592,720,840})for(int who=0;who<3;++who)for(int armor:{6,8}) {
        auto a=first(height,who);
        a.saved(true);
        auto& r=a.game.run;
        r.maxLife=r.life=145;
        const int crab=armor/2;
        for(auto& t:r.board)t={Fix,0};
        for(int i=0;i<crab;++i)r.board[i]={Shot,0};
        r.board[crab]={Crab,armor};
        for(int i:{crab+1,crab+1+N,crab+1+2*N})r.board[i]={Ward,0};
        auto before=a.game;
        point(a,Touch::Down,crab);point(a,Touch::Up,crab);
        assert(a.inspectingCrab() && a.crabGuide.path.len==crab+1 && !a.dirty);
        const auto path=a.crabGuide.example;
        assert(path.len==crab+4 && path.cell[crab]==crab && !path.cast);
        for(int j=0;j<path.len;++j) {
            if(j)assert(near(path.cell[j-1],path.cell[j]));
            if(j>crab)assert(r.board[path.cell[j]].type==Ward);
        }
        const auto straight=r.preview(a.crabGuide.path),follow=r.preview(path);
        assert(straight.valid() && straight.kills==1 && !straight.combo && follow.valid() && follow.combo==1);
        assert(follow.hull && !follow.rescued && !follow.insured && follow.shield>straight.shield);
        assert(!std::memcmp(&before,&a.game,sizeof before));
        auto alternate=a;
        point(alternate,Touch::Down,30);
        assert(!alternate.crabGuide.example.len && alternate.path.len==1);
        alternate.touch(Touch::Cancel,0,0);
        assert(!alternate.path.len && !std::memcmp(&before,&alternate.game,sizeof before));
        for(int useTouch=0;useTouch<2;++useTouch) {
            auto b=a;
            auto add=[&](int n){
                if(useTouch)point(b,b.dragging?Touch::Move:Touch::Down,n);
                else {b.cursor=n;b.key(Key::A);}
            };
            for(int j=0;j<path.len;++j) {
                add(path.cell[j]);
                assert(b.path.len==j+1 && b.rejected==None);
                if(j+1<path.len)assert(b.crabGuide.example.len==path.len);
                if(j==crab) {
                    auto stop=b;
                    if(useTouch)point(stop,Touch::Up,crab);else stop.key(Key::A);
                    assert(stop.game.run.round==1 && !stop.strike.result.combo && stop.strike.result.kills==1);
                    assert(!stop.crabGuide.example.len);
                    if(!useTouch) {
                        auto change=b;change.key(Key::Cast);
                        assert(change.path.cast && !change.crabGuide.example.len);
                        assert(!std::memcmp(&before,&change.game,sizeof before));
                    }
                }
                if(j==crab+1 && !useTouch) {
                    b.key(Key::B);assert(b.path.last()==crab && b.crabGuide.example.len==path.len);
                    add(path.cell[j]);
                }
            }
            assert(!std::memcmp(&before,&b.game,sizeof before));
            if(useTouch)point(b,Touch::Up,path.last());else b.key(Key::Commit);
            assert(b.game.run.round==1 && !b.path.len && !b.crabGuide.example.len);
            assert(b.strike.result.combo==1 && b.strike.result.shield==follow.shield && b.game.run.hp==follow.hull);
            ++tested;
        }
        for(auto& t:r.board)if(t.type==Ward)t={Fix,0};
        r.hp=1;
        a.cancel();a.cursor=crab;a.key(Key::A);
        if(a.crabGuide.example.len) {
            const auto outcome=r.preview(a.crabGuide.example);
            assert(outcome.hull && !outcome.rescued && !outcome.insured);
        }
    }
    assert(tested==48);
    std::puts("PASS 48 optional three-cell continuations, stop on shell, undo, skill toggle and detour without auto-selection");
}
static void compareTactics() {
    int turns=0,multiple=0,choices=0,max=0;
    for(int h:{0,640})for(int who=0;who<3;++who)for(int target=1;target<Lessons;++target)
        for(int k=0;k<12;++k) {
            App a;
            a.resize(h);a.page=Page::Sailing;a.training=true;
            a.who=who;a.target=target;a.practiceHigh=k%2;
            prepareDrill(a.drill,who,target,k%2,k/2);
            auto& r=a.drill.run;
            r.round=k%3;
            if(k%3==2)r.hp=hi(1,r.maxhp/3);
            if(target==5 && k%3==2)r.raging=1;
            auto original=a.drill;
            Path usual;
            assert(r.hint(usual));
            ++turns;
            button(a,Op::Hint);
            auto equal=[](const Path& p,const Path& q){
                return p.len==q.len && p.cast==q.cast && !std::memcmp(p.cell,q.cell,sizeof(int)*p.len);
            };
            assert(a.suggested && equal(a.path,usual));
            int count=a.options.count;
            assert(count>0 && count<=Plans::Max);
            max=hi(max,count);
            if(count==1) {
                assert(!a.act(Op::Compare) && !a.comparing);continue;
            }
            ++multiple;
            checkButtons(a);
            button(a,Op::Compare);checkButtons(a);
            assert(a.comparing && !a.act(Op::Fire) && !a.act(Op::Mix));
            a.key(Key::Up);assert(a.focus==count-1);
            a.key(Key::B);
            assert(!a.comparing && equal(a.path,usual));
            a.key(Key::Y);assert(a.comparing);
            const auto& base=a.options.move[0];
            assert(base.style==Plans::Balanced);
            for(int i=0;i<count;++i) {
                ++choices;
                button(a,Op::Plan,i);
                const auto& m=a.options.move[i];
                assert(equal(a.path,m.path) && a.cursor==a.path.last() && *m.name());
                auto f=r.preview(a.path);
                assert(f.valid() && f.hull==m.hull && r.life-f.foe==m.damage && f.coinDelta==m.coins);
                if(i) {
                    assert(f.hull && (m.damage>base.damage || m.hull>base.hull || m.coins>base.coins || m.mana>base.mana ||
                           m.reply>base.reply || (base.rescue && !m.rescue)));
                    if(base.damage==r.life && !base.rescue)assert(m.damage==r.life);
                }
                for(int j=0;j<i;++j) {
                    const auto& b=a.options.move[j];
                    assert(!equal(b.path,m.path));
                    assert(m.damage!=b.damage || m.hull!=b.hull || m.coins!=b.coins || m.mana!=b.mana ||
                           m.reply!=b.reply || m.rescue!=b.rescue);
                }
                auto applied=a;
                applied.key(Key::Commit);
                assert(!applied.comparing && applied.suggested && applied.selectedPlan==i);
                assert(!std::memcmp(&applied.drill,&original,sizeof original));
                auto following=applied;
                following.key(Key::Down);
                assert(following.tracing() && equal(following.example,m.path));
                for(int k=0;k<m.path.len;++k) {
                    assert(following.nextTraceCell()==m.path.cell[k]);
                    following.key(Key::Y);
                }
                assert(following.completeTrace() && !following.dirty);
                following.key(Key::A);
                applied.key(Key::A);
                assert(!std::memcmp(&applied.drill,&following.drill,sizeof(Game)));
                assert(!std::memcmp(&following.strike.result,&f,sizeof f));
                assert(applied.strike.shown && !applied.dirty &&
                       !std::memcmp(&applied.strike.result,&f,sizeof f));
            }
            button(a,Op::UsePlan);
            assert(!a.comparing && a.selectedPlan==count-1);
            a.key(Key::Right);assert(a.selectedPlan==0 && equal(a.path,usual));
            a.key(Key::Left);assert(a.selectedPlan==count-1);
            a.key(Key::Y);a.key(Key::X);
            assert(!a.suggested && !a.comparing && !a.path.len && !a.dirty);
            assert(!std::memcmp(&a.drill,&original,sizeof original));
        }
    assert(multiple && max==Plans::Max);
    std::printf("PASS %d original hint routes, %d with alternatives, %d previews matched the committed stroke\n",turns,multiple,choices);
}
static void lastChance() {
    for(int height:{0,592,640,720,840}) {
        auto a=first(height);
        auto& r=a.game.run;
        r.hp=1;r.life=r.maxLife=90;
        a.saved(true);
        auto original=a.game;
        drag(a,{18,12,13});point(a,Touch::Up,13);
        assert(a.suggested && a.peril && !a.dragging && !a.dirty && a.path.len==3);
        assert(!std::memcmp(&original,&a.game,sizeof original));
        checkButtons(a);
        auto c=a;c.key(Key::A);
        assert(c.game.run.stage==End && c.dirty && c.strike.result.hull==0);
        a.key(Key::B);
        assert(!a.peril && !a.suggested && a.fighting() && !a.dirty);
        a.cursor=18;
        for(Key k:{Key::A,Key::Up,Key::A,Key::Right,Key::A,Key::Commit})a.key(k);
        assert(a.peril && a.path.len==3 && !std::memcmp(&original,&a.game,sizeof original));
        c=a;button(c,Op::Mix);
        a.key(Key::Y);
        assert(!a.path.len && !a.peril && !r.round && r.hp==1 && !r.shuffle);
        assert(!std::memcmp(&c.game,&a.game,sizeof c.game));
        // With no shuffle the preview still has an escape. A deliberate
        // second press commits the same stroke as a direct resolution.
        r.layout(true);a.saved(true);
        drag(a,{18,12,13});point(a,Touch::Up,13);
        assert(a.peril && a.buttons().find(Op::Mix)<0);
        a.key(Key::Y);assert(!a.dirty && a.peril);
        button(a,Op::Cancel);
        r.add(Bell);
        drag(a,{18,12,13});point(a,Touch::Up,13);
        assert(r.round==1 && r.hp==10 && !a.peril && a.strike.result.rescued);
        auto b=first(height,Corsair);
        auto& s=b.game.run;
        s.hp=1;s.gold=10;s.add(Insurance);
        drag(b,{18,12,13});point(b,Touch::Up,13);
        assert(!b.peril && s.round==1 && s.hp==6 && b.strike.result.insured==10);
        b=first(height);
        auto& t=b.game.run;
        t.hp=t.damage()-3;
        for(int i=0;i<Cells;++i)t.board[i]={Fix,0};
        drag(b,{0,1,2});point(b,Touch::Up,2);
        assert(!b.peril && t.round==1 && t.hp==3);
        b=first(height);
        b.game.run.hp=1;
        for(auto& cell:b.game.run.board)cell={Shot,0};
        b.game.run.life=90;
        b.key(Key::X);
        assert(b.peril && b.options.count==1 && !b.act(Op::Follow));
        b.key(Key::Y);
        assert(!b.peril && !b.game.run.round && !b.game.run.shuffle);
    }
    std::puts("PASS lethal stroke held until confirmed or cancelled, optional shuffle, repairs and both rescues at five sizes");
}
static void controls() {
    {
        App keys;
        keys.key(Key::A);keys.key(Key::Down);keys.key(Key::Y);
        assert(keys.page==Page::Codex && keys.who==Warden);
        keys.key(Key::Right);keys.key(Key::B);keys.key(Key::A);
        assert(keys.game.run.stage==Chart);keys.key(Key::A);
        assert(keys.fighting() && keys.current().run.captain==Warden);
        auto& r=keys.game.run;
        r.day=Leg-1;r.arrive();
        keys.key(Key::X);
        assert(keys.page==Page::Inventory);
        keys.key(Key::B);keys.key(Key::Y);
        assert(keys.page==Page::RestArea && keys.focus==1 && !keys.act(Op::RestChoice,Repairs));
        keys.key(Key::A);keys.key(Key::A);
        assert(keys.page==Page::Sailing && r.tuned==Shot && r.rest==Improve);
    }
    App a;
    a.key(Key::A);a.key(Key::Start);a.key(Key::A);
    assert(a.fighting() && a.cursor==18);
    for(Key k:{Key::A,Key::Up,Key::A,Key::Right,Key::A,Key::B})a.key(k);
    assert(a.path.len==2 && a.cursor==12);
    a.key(Key::Right);a.key(Key::A);
    a.key(Key::Right);a.key(Key::A);
    for(int i=0;i<3;++i){a.key(Key::Right);a.key(Key::Down);a.key(Key::A);}
    assert(a.game.run.preview(a.path).foe==0);
    a.key(Key::A);
    assert(a.game.run.stage==Prize && a.game.run.gold==9 && a.game.run.hp==32 && !a.strike.bonusHp);
    a.key(Key::A);
    assert(a.game.run.stage==Chart && a.game.run.count()==1);
    a.key(Key::Start);a.key(Key::Down);a.key(Key::A);
    assert(a.page==Page::Inventory);
    a.key(Key::B);a.key(Key::B);
    assert(a.page==Page::Sailing);
    a.key(Key::Start);button(a,Op::Home);
    Game saved=a.game;
    button(a,Op::Training);button(a,Op::Depart);a.key(Key::X);a.key(Key::A);
    assert(a.page==Page::Debrief);
    button(a,Op::Home);
    assert(!std::memcmp(&a.game,&saved,sizeof saved));
    button(a,Op::Start);button(a,Op::Menu);button(a,Op::Retire);
    button(a,Op::Back);button(a,Op::Retire);button(a,Op::Confirm);
    assert(a.game.run.stage==End && a.game.meta.voyages==1 && a.game.meta.light==1);
    std::puts("PASS physical keys, independent drill, pause, resume and confirmed retirement");
}
static void drillDuringPrize() {
    auto a=first(720);
    drag(a,{18,12,14,35});
    point(a,Touch::Up,35);
    assert(a.game.run.stage==Prize && a.strike.shown);
    a.saved(true);
    const Game saved=a.game;
    button(a,Op::Menu);button(a,Op::Home);
    button(a,Op::Training);button(a,Op::Choose,Corsair);button(a,Op::Depart);
    button(a,Op::Hint);button(a,Op::Fire);
    assert(a.strike.shown && a.strike.result.hull==6 && a.strike.result.charge==4);
    button(a,Op::Home);button(a,Op::Start);
    assert(!a.training && !a.dirty && !a.strike.shown && a.page==Page::Sailing);
    assert(!std::memcmp(&saved,&a.game,sizeof saved));
    button(a,Op::Pick);
    assert(a.game.run.stage==Chart && a.game.run.hp==32 && a.game.run.gold==9);
    std::puts("PASS returning from a drill keeps the voyage and clears the drill's combat report");
}
static void facilities() {
    for(int h:{0,592,720,840}) {
        App a;a.resize(h);
        a.game.meta.light=200;
        button(a,Op::Port);
        for(int p=0;p<3;++p) {
            checkButtons(a);
            for(int j=3*p;j<lo(3*p+3,Buildings);++j) {
                button(a,Op::Level,j);button(a,Op::Level,j);
                assert(!a.act(Op::Level,j));
            }
            if(p<2)button(a,Op::Next);
        }
        a.key(Key::Left);assert(a.sheet==1);
        button(a,Op::Back);button(a,Op::Start);button(a,Op::Choose,Warden);
        button(a,Op::Book);checkButtons(a);button(a,Op::Next);
        button(a,Op::Back);assert(a.who==Warden);
        button(a,Op::Depart);checkButtons(a);
        assert(a.page==Page::Supplies);
        button(a,Op::Pack,FreshDeck);button(a,Op::Side);
        auto& r=a.game.run;
        assert(r.shuffle==1 && r.supply==FreshDeck && r.hp==38 && r.redrafts==2);
        drag(a,{18,12,14,35});point(a,Touch::Up,35);
        while(a.fighting()){button(a,Op::Hint);button(a,Op::Fire);}
        assert(r.stage==Prize && !a.act(Op::Light));
        button(a,Op::Roll);
        assert(r.redrafts==1);
        auto save=a.game;a.saved(true);
        button(a,Op::Light);checkButtons(a);button(a,Op::Back);
        assert(!a.dirty && !std::memcmp(&a.game,&save,sizeof save));
        button(a,Op::Light);button(a,Op::PayLight);
        assert(a.page==Page::Sailing && a.dirty && a.game.meta.light==53 && !a.act(Op::Light));
        button(a,Op::Pick,0);
        r.day=Leg-1;r.arrive();
        assert(r.stage==Camp && r.rest==NotRested);
        checkButtons(a);button(a,Op::DepartCamp);
        assert(a.page==Page::LeaveConfirm);checkButtons(a);
        button(a,Op::VisitRest);checkButtons(a);
        button(a,Op::RestChoice,Improve);checkButtons(a);
        button(a,Op::Back);button(a,Op::RestChoice,Improve);
        button(a,Op::Tune,Ward);
        assert(r.rest==Improve && r.upgrades[Ward]==1 && !a.act(Op::VisitRest));
        button(a,Op::DepartCamp);assert(r.stage==Chart && r.day==Leg);
        r.day=2*Leg-1;r.arrive();button(a,Op::DepartCamp);button(a,Op::SailNow);
        assert(r.stage==Chart && r.day==2*Leg);
    }
    std::puts("PASS facilities, codex, supplies, cancel/confirm lamp, port and rest controls");
}
static void confirmPayments() {
    for(int height:{0,592,720,840}) {
        auto buy=[&](int gold,int item,int threshold) {
            App a;
            a.resize(height);
            auto& r=a.game.run;
            r.begin(312,Corsair,a.game.meta,Calm);
            r.day=Leg-1;r.arrive();r.gold=gold;
            r.offers[0]=item;r.offers[1]=Medic;r.offers[2]=Anchor;
            if(threshold>=0)r.add(threshold);
            assert(a.act(Op::Start));
            return a;
        };
        for(int id:{int(Insurance),int(Ledger),int(Treasury),int(Purser)}) {
            for(int gold=12;gold<=48;++gold) {
                App a=buy(gold,Keg,id);
                auto& r=a.game.run;
                const int left=gold-r.price(0);
                const bool risk=id==Insurance?left<10:id==Ledger?lo(4,left/7)<lo(4,gold/7):
                    id==Treasury?lo(6,left/5)<lo(6,gold/5):left<10;
                const auto old=a.game;
                assert(a.act(Op::Buy));
                assert((a.page==Page::PayConfirm)==risk);
                if(risk) {
                    assert(!a.dirty && !std::memcmp(&old,&a.game,sizeof old));
                    assert(!a.act(Op::Roll) && !a.act(Op::Buy,1));
                    a.key(Key::B);
                    assert(a.page==Page::Sailing && !a.dirty && !std::memcmp(&old,&a.game,sizeof old));
                    assert(a.act(Op::Buy));
                    a.key(Key::A);
                }
                assert(a.dirty && a.page==Page::Sailing && r.gold==left && r.has(Keg));
                assert(r.tasks.coverageDrops()==(risk && id==Insurance));
                assert(r.tasks.fleetDrops()==(risk && id==Ledger));
                assert(!a.act(Op::PayGold));
            }
        }
        for(int item:{int(Insurance),int(Ledger),int(Treasury)}) {
            auto a=buy(16,item,-1);
            const auto before=a.game;
            button(a,Op::Buy);
            assert(!a.dirty && a.page==Page::PayConfirm);
            button(a,Op::Back);
            assert(!std::memcmp(&before,&a.game,sizeof before));
            button(a,Op::Buy);
            button(a,Op::PayGold);
            assert(a.game.run.has(item));
            assert(a.game.run.tasks.coverageDrops()==(item==Insurance));
            assert(a.game.run.tasks.fleetDrops()==(item==Ledger));
        }
        {
            App a=buy(12,Keg,Insurance);
            auto& r=a.game.run;
            r.redrafts=0;
            const auto old=a.game;
            assert(r.alternative() && a.act(Op::Roll) && a.page==Page::PayConfirm);
            assert(!a.dirty && !std::memcmp(&old,&a.game,sizeof old));
            assert(a.act(Op::Back) && a.focus==a.buttons().find(Op::Roll));
            auto truth=old;
            assert(truth.run.reroll());
            assert(a.act(Op::Roll) && a.act(Op::PayGold) && a.dirty);
            assert(!std::memcmp(&truth,&a.game,sizeof truth) && r.gold==8);
            assert(r.tasks.coverageDrops()==1 && !r.tasks.fleetDrops());
        }
        {
            App a=buy(12,Keg,Ledger);
            auto& r=a.game.run;
            r.stage=Trade;r.hp--;r.offers[0]=-1;
            auto old=a.game;
            assert(a.act(Op::Buy,3) && a.page==Page::PayConfirm && a.act(Op::Back) && !a.dirty);
            assert(a.act(Op::Buy,0) && a.page==Page::PayConfirm && a.act(Op::Back) && !a.dirty);
            assert(!std::memcmp(&old,&a.game,sizeof old));
            assert(a.act(Op::Buy,3) && a.act(Op::PayGold) && r.gold==6 && r.hp==r.maxhp);
            assert(r.tasks.fleetDrops()==1 && !r.tasks.coverageDrops());
        }
        {
            App a;a.resize(height);
            a.game=contractPrize(Corsair,16);
            assert(a.act(Op::Start) && a.act(Op::Contracts));
            const auto old=a.game;
            a.key(Key::A);
            assert(a.page==Page::PayConfirm && !a.dirty);
            a.key(Key::B);
            assert(a.page==Page::Contracts && !a.focus && !std::memcmp(&old,&a.game,sizeof old));
            a.key(Key::A);a.key(Key::A);
            assert(a.game.run.gold==8 && a.dirty && a.page==Page::Sailing);
        }
        auto a=buy(14,Keg,Insurance);
        assert(a.act(Op::Buy) && a.page==Page::PayConfirm);
        a.game.run.offers[0]=Figurehead;
        assert(!a.act(Op::PayGold) && a.game.run.gold==14 && !a.dirty && !a.game.run.has(Figurehead));
    }
    std::puts("PASS 592 shop thresholds, inactive items, repair, contract, redraft, no debit on cancel or changed offer");
}

static void voyages() {
    confirmPayments();
    int won=0,sunk=0,loads=0,stages=0;
    for(int i=1;i<=36;++i) {
        App a;
        a.resize(i%2?0:760);
        a.seed=979u*i;
        if(i%2==0) {a.game.meta.voyages=a.game.meta.wins=1;a.game.meta.light=50;}
        if(i%4==0) {
            button(a,Op::Port);
            for(int j=0;j<3;++j){button(a,Op::Level,j);button(a,Op::Level,j);}
            button(a,Op::Back);
        }
        button(a,Op::Start);button(a,Op::Choose,i%3);
        if(i%2==0)button(a,Op::Difficulty);
        button(a,Op::Depart);
        if(i%2==0)button(a,Op::Pack,NoSupply);
        auto& r=a.game.run;
        for(int guard=0;guard<400 && r.stage!=End;++guard) {
            assert(a.dirty);
            unsigned char data[SaveSize];
            assert(encode(a.game,data,sizeof data));
            App copy;
            copy.resize(i%2?0:760);
            assert(copy.load(data,sizeof data));
            assert(!std::memcmp(&copy.game,&a.game,sizeof(Game)));
            a=copy;
            button(a,Op::Start);
            ++loads;
            checkButtons(a);
            stages|=1<<r.stage;
            auto pay=[&](Op action,int slot=0) {
                a.act(action,slot);
                if(a.page==Page::PayConfirm)button(a,Op::PayGold);
            };
            switch(r.stage) {
            case Chart:button(a,Op::Side,(i+r.day)%r.lanes());break;
            case Fight:button(a,Op::Hint);button(a,Op::Fire);break;
            case Prize:
                if(i%3==0)pay(Op::Roll);
                button(a,Op::Pick,i%3);break;
            case Trade:
                for(int j:{1,0,2,3})pay(Op::Buy,j);
                button(a,Op::Pick);break;
            case Camp:
                for(int j:{2,1,0})pay(Op::Buy,j);
                if(!r.rest){
                    button(a,Op::VisitRest);
                    button(a,Op::RestChoice,r.hp<r.maxhp-5?Repairs:Provisions);
                }else button(a,Op::DepartCamp);
                break;
            default:if(!a.act(Op::Pick,i%3) && !a.act(Op::Pick,1))button(a,Op::Pick,2);break;
            }
        }
        assert(r.stage==End && check(a.game));
        checkButtons(a);
        if(r.win)++won;else ++sunk;
    }
    const int required=(1<<Chart)|(1<<Fight)|(1<<Prize)|(1<<Salvage)|(1<<Storm)|(1<<Camp)|(1<<Dock)|(1<<Trade)|(1<<SignalTower);
    assert(won && sunk && stages==required);
    std::printf("PASS 36 playable voyages, %d in-memory restores, %d cleared, %d sunk\n",loads,won,sunk);
}
static void audio() {
    App a;
    assert(!a.audioCommand() && !a.game.audio);
    button(a,Op::Sound,Music);
    assert(a.dirty && a.audioCommand()==Music);
    button(a,Op::Sound,Effects);
    assert((a.audioCommand()>>8)==Click && a.audioCommand()==3);
    unsigned char data[SaveSize];
    assert(encode(a.game,data,sizeof data));
    App b;
    assert(b.load(data,sizeof data) && b.audioCommand()==3);
    button(b,Op::Start);button(b,Op::Depart);button(b,Op::Side);
    b.tick(4000);b.key(Key::X);b.key(Key::A);
    assert((b.audioCommand()>>8)==Cannon);
    b.tick(4333);assert(b.audioCommand()==3);
    b.tick(4370);assert((b.audioCommand()>>8)==Fanfare && b.audioCommand()==3);
    b.key(Key::Start);
    button(b,Op::Sound,Effects);assert(b.audioCommand()==Music);
    button(b,Op::Sound,Music);assert(!b.audioCommand());
    b.audioUnavailable();assert(!b.audioCommand() && b.message());
    std::puts("PASS opt-in sound controls, persistence, cue timing and silent fallback");
}
static void reportNavigation() {
    for(int height:{0,592,720,840}) {
        App a=first(height);
        auto& r=a.game.run;
        assert(a.act(Op::Menu) && !a.act(Op::Review) && a.act(Op::Resume));
        r.life=r.maxLife=80;
        r.hp=20;
        for(int i:{Powder,Grapnel,Sextant,Chainshot,Medic,Scarab,Anchor,Cartographer,Fuse,Burst})r.add(i);
        button(a,Op::Hint);button(a,Op::Fire);
        assert(a.fighting());
        const auto game=a.game;
        assert(a.strike.report.entries()>Report::PerPage);
        a.saved(true);
        a.key(Key::Start);checkButtons(a);a.key(Key::X);
        assert(a.page==Page::Review && !a.sheet);
        for(int p=0;p<a.pages();++p) {
            checkButtons(a);
            assert(a.sheet==p);
            a.key(Key::Right);
        }
        assert(a.sheet==a.pages()-1);
        const auto saved=a.strike;
        const auto page=a.sheet;
        a.tick(0xfffffd80u);
        if(height)button(a,Op::Replay);else a.key(Key::Y);
        assert(a.page==Page::Replay && a.animating());
        checkButtons(a);
        a.tick(a.now+Playback::Slice+1);assert(a.replay.step()==1);
        a.key(Key::A);assert(!a.animating());a.tick(a.now+4100);
        assert(a.replay.step()==1);
        button(a,Op::PreviousBeat);
        assert(a.replay.step()==0 && !a.act(Op::PreviousBeat));
        a.key(Key::Right);a.key(Key::Right);
        assert(a.replay.step()==2 && !a.animating());
        button(a,Op::NextBeat);assert(a.replay.step()==3);
        button(a,Op::Play);a.tick(a.now+5200);
        assert(a.replay.step()==4 && !a.animating() && !a.act(Op::NextBeat));
        button(a,Op::Play);assert(a.replay.step()==0 && a.animating());
        a.key(Key::X);a.tick(a.now+1250);assert(a.replay.step()==1);
        a.key(Key::B);
        assert(a.page==Page::Review && a.sheet==page && !a.dirty && !a.animating());
        assert(!std::memcmp(&saved,&a.strike,sizeof saved) && !std::memcmp(&game,&a.game,sizeof game));
        while(a.sheet)button(a,Op::Prev);
        assert(!a.act(Op::Prev));
        a.key(Key::B);
        assert(a.page==Page::Paused);
        a.key(Key::B);
        assert(a.fighting() && !a.dirty && !std::memcmp(&game,&a.game,sizeof game));
        char data[SaveSize];assert(encode(a.game,data,SaveSize));
        assert(a.load(data,SaveSize) && !a.strike.shown);
        button(a,Op::Start);button(a,Op::Menu);
        assert(!a.act(Op::Review));
        button(a,Op::Resume);
        r.hp=1;r.round=5;
        for(int cell:{0,1,2})r.board[cell]={Coin,0};
        drag(a,{0,1,2});point(a,Touch::Up,2);
        assert(a.peril && r.stage==Fight && r.hp==1);
        button(a,Op::Fire);
        assert(r.stage==End && !r.hp);
        const int lamps=a.game.meta.light;
        button(a,Op::Review);checkButtons(a);button(a,Op::Back);
        assert(a.page==Page::Sailing && r.stage==End && a.game.meta.light==lamps);
    }
    std::puts("PASS battle statements, paging, resume, cold start, defeat and no extra settlement");
}
static void quickInput() {
    for(int height:{0,592,720,840}) {
        App a;
        a.resize(height);a.key(Key::X);a.key(Key::Up);a.key(Key::Y);a.key(Key::A);
        assert(a.duel() && a.fighting());
        const auto move=a.drill.run.action();
        a.tick(0xffffff80u);a.key(Key::X);a.key(Key::A);
        assert(a.fighting() && a.strike.active(a.now) && a.strike.move==move);
        const auto snapshot=a.drill;
        for(unsigned dt:{0u,50u,151u,310u,500u,930u,999u,1000u}) {
            a.tick(a.strike.at+dt);
            assert(a.strike.active(a.now)==(dt<Strike::Duration));
            auto b=a;
            b.key(Key::X);
            assert(!b.strike.active(b.now) && b.suggested && b.path.len);
            auto c=a;
            point(c,Touch::Down,b.path.cell[0]);
            assert(!c.strike.active(c.now) && c.path.len==1 && c.path.cell[0]==b.path.cell[0]);
            c.touch(Touch::Cancel,0,0);
            assert(c.strike.shown && !c.strike.active(c.now) && !c.path.len);
            assert(!std::memcmp(&snapshot,&b.drill,sizeof snapshot) && !std::memcmp(&snapshot,&c.drill,sizeof snapshot));
            assert(c.act(Op::Menu) && c.act(Op::Review));
        }
    }
    std::puts("PASS taps and keys during a cascade settle immediately without spending a turn or losing the report");
}
static void medals() {
    for(int h:{0,592,720,840}) {
        App a;
        a.resize(h);
        a.key(Key::X);checkButtons(a);
        assert(a.page==Page::Medals && a.sheet==Calm && !a.showCareer);
        a.key(Key::Cast);assert(a.showCareer && a.sheet==Calm);checkButtons(a);
        button(a,Op::Career);assert(!a.showCareer && a.focus==Calm);
        button(a,Op::Career);assert(a.showCareer);
        a.key(Key::Up);
        assert(a.sheet==BlackTide && !a.act(Op::SelectTide));
        assert(a.buttons().find(Op::SeaRecord,a.sheet)==a.focus);
        a.key(Key::A);
        assert(a.message() && a.page==Page::Medals);
        a.key(Key::X);
        auto& m=a.game.meta;
        m.wins=m.voyages=4;m.flags=1|8|64|128;
        button(a,Op::Medals);
        assert(a.sheet==BlackTide && a.focus==BlackTide && !a.showCareer);
        button(a,Op::SeaRecord,High);a.key(Key::A);
        assert(a.page==Page::Select && a.who==Warden && a.hard==High);
        a.key(Key::X);assert(a.hard==BlackTide);a.key(Key::X);assert(a.hard==Calm);
        a.key(Key::B);a.key(Key::X);button(a,Op::SelectTide);
        assert(a.who==Corsair && a.focus==a.who);
        a.key(Key::A);
        assert(a.page==Page::Supplies);
        button(a,Op::Pack,NoSupply);
        assert(a.game.run.dark() && a.game.run.stage==Chart);
        button(a,Op::Menu);button(a,Op::Home);a.saved(true);
        const Game official=a.game;
        auto seed=a.seed;
        button(a,Op::Medals);a.key(Key::Down);
        assert(a.sheet==Calm && !a.act(Op::SelectTide));
        button(a,Op::SeaRecord,BlackTide);button(a,Op::TryGuardian);
        assert(a.page==Page::Opponents && a.duel() && a.target==5);
        assert(a.drill.run.bossBoost()==4 && a.practiceHigh==BlackTide);
        a.key(Key::A);
        while(a.fighting()){a.key(Key::X);a.key(Key::A);}
        assert(a.page==Page::Debrief && !a.drill.run.life);
        button(a,Op::Home);
        assert(!a.training && seed==a.seed && !a.dirty && !std::memcmp(&official,&a.game,sizeof official));
        button(a,Op::Start);
        assert(a.game.run.dark() && a.game.run.stage==Chart);
    }
    std::puts("PASS medal navigation, lock, missing captain, persistence and isolated Black Tide drills");
}
static void randomPractice() {
    int trials=0;
    for(int h:{0,592,720,840})for(int who=0;who<3;++who) {
        auto a=first(h);
        a.saved(true);
        const Game live=a.game;
        const auto seed=a.seed;
        button(a,Op::Menu);button(a,Op::Home);button(a,Op::Training);button(a,Op::Choose,who);
        button(a,Op::Opponents);button(a,Op::MoreTargets);
        int last=0;
        for(int cycle=0;cycle<5;++cycle) {
            bool seen[Lessons]={};
            for(int turn=1;turn<Lessons;++turn) {
                a.tick(3157*trials);
                if(!h && !cycle && turn==1) {
                    for(int i=0;i<LessonPage;++i)a.key(Key::Left);
                    assert(!a.target);
                    a.key(Key::Left);
                }else if(h)button(a,Op::Target,DrawSlot);
                else a.key(Key::Commit);
                checkButtons(a);
                assert(a.target==DrawSlot && a.duel() && a.drawCount==turn && a.focus==LessonPage-1);
                int id=a.lastDraw;
                assert(id && id<Lessons && !seen[id] && last!=id && a.drill.run.enemy==drillTargets[id].enemy);
                seen[id]=true;last=id;
                a.key(Key::X);
                assert(a.lastDraw==id && a.drawCount==turn && a.drill.run.hard==a.practiceHigh);
                ++trials;
            }
        }
        const auto before=a.drill;
        a.key(Key::A);assert(a.fighting() && !std::memcmp(&before,&a.drill,sizeof before));
        a.key(Key::X);a.key(Key::A);
        a.key(Key::Start);button(a,Op::Home);
        assert(!a.training && !a.dirty && a.seed==seed && !std::memcmp(&live,&a.game,sizeof live));
        button(a,Op::Training);assert(!a.drawn && !a.drawCount);
    }
    std::printf("PASS %d practice draws, complete bags, stable difficulty switches and untouched voyage RNG\n",trials);
}
static void duels() {
    static_assert(Lessons==FoeCount,"Every enemy should be available in practice");
    bool seen[FoeCount]={};
    for(const auto& lesson:drillTargets) {
        assert(unsigned(lesson.enemy)<FoeCount && !seen[lesson.enemy]);
        seen[lesson.enemy]=true;
    }
    int trials=0;
    for(int h:{0,592,720,840})for(int target=1;target<Lessons;++target)
    for(int who=0;who<3;++who)for(int high=0;high<TideCount;++high) {
        App a=first(h);
        a.saved(true);
        const Game live=a.game;
        const auto seed=a.seed;
        button(a,Op::Menu);button(a,Op::Home);button(a,Op::Training);
        button(a,Op::Choose,who);
        if(h)a.act(Op::Opponents);
        else a.key(Key::X);
        assert(a.page==Page::Opponents && !a.duel() && !a.act(Op::PracticeTide));
        checkButtons(a);
        if(h) {
            if(target>=LessonPage) {
                button(a,Op::MoreTargets);checkButtons(a);
                assert(a.target==LessonPage && a.focus==0);
                button(a,Op::MoreTargets);assert(!a.target && !a.focus);
                button(a,Op::MoreTargets);
            }
            button(a,Op::Target,target);
        }
        else {
            for(int j=0;j<target/2;++j)a.key(Key::Down);
            if(target%2)a.key(Key::Right);
        }
        for(int t=0;t<high;++t)a.key(Key::X);
        assert(a.duel() && a.target==target && a.practiceHigh==high);
        a.key(Key::Y);
        assert(a.page==Page::Inventory);
        a.key(Key::B);
        assert(a.page==Page::Opponents);
        auto firstBoard=a.drill;
        if(h)button(a,Op::Depart);
        else a.key(Key::A);
        auto& v=a.drill.run;
        assert(v.hard==high && v.enemy==drillTargets[target].enemy && v.captain==who);
        assert(!std::memcmp(&firstBoard,&a.drill,sizeof firstBoard) && v.hp==v.maxhp);
        for(int j=0;a.fighting() && j<50;++j) {
            if(j==1) {
                a.key(Key::Start);button(a,Op::Ship);a.key(Key::B);
                button(a,Op::Review);a.key(Key::B);a.key(Key::Start);
            }
            checkButtons(a);
            if(h){button(a,Op::Hint);button(a,Op::Fire);}
            else {a.key(Key::X);a.key(Key::A);}
        }
        checkButtons(a);
        assert(a.page==Page::Debrief && v.round>1 && !v.life && v.hp>0);
        assert(a.responses && a.warnings>=a.responses && !v.mixed);
        assert(!a.dirty && a.seed==seed && !std::memcmp(&live,&a.game,sizeof live));
        a.key(Key::X);
        assert(a.page==Page::Review);a.key(Key::B);
        button(a,Op::NewBoard);
        assert(v.seed!=firstBoard.run.seed && std::memcmp(v.board,firstBoard.run.board,sizeof v.board));
        auto next=a.drill;
        button(a,Op::Hint);button(a,Op::Fire);
        if(a.fighting())button(a,Op::Menu);
        button(a,Op::Again);
        assert(!a.warnings && !a.responses && !std::memcmp(&next,&a.drill,sizeof next));
        a.key(Key::Start);button(a,Op::Home);
        assert(!a.training && !a.dirty && !a.strike.shown);
        button(a,Op::Start);
        assert(a.fighting() && !a.duel() && a.seed==seed && !std::memcmp(&a.game,&live,sizeof live));
        ++trials;
    }
    std::printf("PASS %d full practice duels, each opening counterable and winnable, rematch, redraw and untouched live game\n",trials);
}
static void contractMenu() {
    int tested=0;
    for(int height:{0,592,720,840})for(int slot:{0,1})for(int who=0;who<3;++who) {
        App a;a.resize(height);
        a.game=contractPrize(who,Run::contractFee(slot));
        auto& r=a.game.run;
        const int id=r.contract(slot);
        auto old=a.game;
        button(a,Op::Start);
        assert(!a.act(Op::SignContract));
        button(a,Op::Contracts);checkButtons(a);
        button(a,Op::SelectContract,1);
        if(!slot)assert(!a.act(Op::SignContract));
        a.key(Key::B);
        assert(!a.dirty && !std::memcmp(&old,&a.game,sizeof old));
        a.key(Key::Y);
        assert(a.page==Page::Contracts && !a.act(Op::Pick,0));
        if(height)button(a,Op::SelectContract,slot);
        else if(slot)a.key(Key::Down);
        assert(a.focus==slot && !a.dirty && !std::memcmp(&old,&a.game,sizeof old));
        const bool confirm=r.warnsPayment(Run::contractFee(slot),id);
        if(height)button(a,Op::SignContract);else a.key(Key::A);
        if(confirm) {
            assert(a.page==Page::PayConfirm && !a.dirty && !std::memcmp(&old,&a.game,sizeof old));
            if(height)button(a,Op::PayGold);else a.key(Key::A);
        }
        assert(a.dirty && a.page==Page::Sailing && r.stage==Chart && r.day==2*Leg+1 && !r.gold && r.has(id));
        assert(!a.act(Op::SignContract) && !a.act(Op::Contracts));
        ++tested;
    }
    std::printf("PASS %d contract previews, back, price gates and one-time purchase by keys and touch\n",tested);
}
static void fixedSupplies() {
    for(int height:{0,592,720,840}) {
        App a;
        a.resize(height);
        button(a,Op::Start);button(a,Op::Depart);
        auto& r=a.game.run;
        r.day=Leg;
        for(int n=0;n<r.lanes();++n)if(r.route[r.day][n]==Escort){button(a,Op::Side,n);break;}
        assert(a.fighting());
        r.life=1;
        button(a,Op::Hint);button(a,Op::Fire);
        assert(r.stage==Prize && !r.alternative());
        auto options=a.buttons();
        assert(options.find(Op::Roll)<0 && options.find(Op::Light)<0);
        int coins=r.gold;
        a.key(Key::X);
        assert(a.page==Page::Inventory);
        a.key(Key::B);
        assert(a.page==Page::Sailing && r.stage==Prize && r.gold==coins);
        button(a,Op::Pick,2);
        assert(r.redrafts==1 && r.gold==coins+2 && r.day==Leg+1);
    }
    std::puts("PASS escort supply page, button log, no idle reroll and return");
}
static void scouting() {
    int count=0;
    for(int height:{0,592,720,840})for(int i=0;i<12;++i) {
        App a;
        a.resize(height);
        a.game.meta.wins=a.game.meta.voyages=1;
        a.game.meta.beacon=i%3;
        a.game.run.begin(12345u*(i+1),i%3,a.game.meta,i%2);
        button(a,Op::Start);
        for(int day=0;day<Stops;++day) {
            auto& r=a.game.run;
            r.stage=Chart;r.day=day;r.scout();
            r.kit=day%3;
            r.bank=6; // Must not carry a previous battle's shield.
            if(i%2)r.add(Anchor);
            if(i%3==1)r.add(Net);
            const Game saved=a.game;
            a.saved(true);
            a.key(Key::Y);checkButtons(a);
            assert(a.page==Page::RouteDetails && !a.focus && a.transfer==Transfer::None);
            a.key(Key::Left);
            assert(a.focus==r.lanes()-1);
            a.key(Key::Y);
            assert(a.page==Page::Sailing && a.focus==r.lanes()-1 && !a.dirty);
            button(a,Op::Inspect);
            for(int lane=0;lane<r.lanes();++lane) {
                button(a,Op::Side,lane);
                assert(a.page==Page::RouteDetails && a.focus==lane && !a.dirty);
                assert(!std::memcmp(&a.game,&saved,sizeof saved));
                Run expected=r;expected.enter(lane);
                if(expected.stage==Fight) {
                    assert(a.preview.stage==Fight && !a.preview.bank);
                    assert(!std::memcmp(&expected,&a.preview,sizeof expected));
                } else assert(a.preview.stage==Chart);
                App picked=a;
                if(lane%2)button(picked,Op::EnterLane);
                else picked.key(Key::A);
                assert(picked.dirty && picked.page==Page::Sailing);
                assert(!std::memcmp(&expected,&picked.game.run,sizeof expected));
                ++count;
            }
            a.key(Key::B);
            assert(a.page==Page::Sailing && !a.dirty && !std::memcmp(&a.game,&saved,sizeof saved));
            a.focus=0;
        }
    }
    std::printf("PASS %d route previews, exact boards and shop rolls, unchanged save and back controls\n",count);
}
static void transfers() {
    for(int height:{0,592,720,840}) {
        App a;
        a.resize(height);
        a.sdCard=!height;
        unsigned char original[SaveSize],other[SaveSize],copy[SaveSize];
        a.game.meta.light=81;
        Game imported=first(height,1).game;
        imported.audio=3;
        assert(encode(a.game,original,SaveSize) && encode(imported,other,SaveSize));
        button(a,Op::Archive);
        button(a,Op::ExportFile);
        if(a.sdCard) {
            assert(a.page==Page::ConfirmExport && a.transfer==Transfer::None);
            a.key(Key::A);
            assert(a.page==Page::Archive);
            button(a,Op::ExportFile);button(a,Op::WriteFile);
        }
        assert(a.transfer==Transfer::Export);
        a.transferResult(TransferResult::Success);
        assert(a.page==Page::Archive && !a.dirty);
        for(auto error:{TransferResult::Missing,TransferResult::Cancelled,TransferResult::Failure,
                        TransferResult::Invalid,TransferResult::Conflict}) {
            button(a,Op::ImportFile);
            a.transferResult(error);
            assert(a.page==Page::Archive && !a.dirty && a.transfer==Transfer::None);
        }
        button(a,Op::ImportFile);a.transferResult(TransferResult::Success,original,SaveSize);
        assert(a.page==Page::Archive);
        button(a,Op::ImportFile);a.transferResult(TransferResult::Success,other,SaveSize-1);
        assert(a.page==Page::Archive);
        for(int i=0;i<2;++i) {
            button(a,Op::ImportFile);
            assert(a.transfer==Transfer::Import);
            a.key(Key::B);a.touch(Touch::Down,123,153);
            assert(a.page==Page::Archive && a.held<0 && !a.pendingCopy(copy,SaveSize));
            a.transferResult(TransferResult::Success,other,SaveSize);
            assert(a.page==Page::ConfirmImport && !a.fromBackup && a.focus==0);
            assert(a.incoming.run.stage==Fight && !a.incoming.audio && a.game.meta.light==81);
            assert(!a.pendingCopy(copy,SaveSize));
            if(!i)a.key(Key::A);
        }
        button(a,Op::Replace);
        Game preview{};
        assert(a.pendingCopy(copy,SaveSize) && decode(preview,copy,SaveSize));
        assert(!preview.audio && preview.run.stage==Fight && preview.run.captain==1);
        a.transferResult(TransferResult::Failure);
        assert(a.page==Page::ConfirmImport && !a.dirty && a.game.meta.light==81);
        button(a,Op::Replace);a.transferResult(TransferResult::Success);
        assert(a.page==Page::Home && a.game.run.stage==Fight && !a.game.audio && !a.dirty);
        button(a,Op::Archive);button(a,Op::UndoImport);
        a.transferResult(TransferResult::Success,original,SaveSize);
        assert(a.page==Page::ConfirmImport && a.fromBackup);
        a.key(Key::Right);a.key(Key::A);
        assert(a.transfer==Transfer::Apply);
        a.transferResult(TransferResult::Success);
        assert(a.page==Page::Home && !a.fromBackup && a.game.meta.light==81 && !a.dirty);
    }
    std::puts("PASS save preview, audio isolation, confirmation, cancel, retry and undo across four layouts");
}
int main() {
    scouting();netControls();netLanding();transfers();followLesson();exercises();
    quickInput();medals();randomPractice();duels();reportNavigation();contractMenu();fixedSupplies();audio();lessons();gestures();crabStudy();crabLesson();compareTactics();lastChance();controls();drillDuringPrize();facilities();voyages();
}
