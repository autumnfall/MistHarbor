// Desktop-only draw audit. Observe the real render calls on each LCD without
// storing a screenshot for every move, and fail on overruns or collisions.
#include "render.hpp"
#include "contracts.hpp"
#include "gate_fixture.hpp"
#include "task_fixture.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <set>
using namespace mh;

namespace {
struct Caption {
    const Ink* screen;
    Rect box;
    std::string text;
};
std::vector<Caption> labels;
std::set<std::string> issues;
int pictures=0,strings=0;
const App* current=nullptr;
void problem(const char* issue,const char* text,const Rect& area,const Canvas& c) {
    const auto& a=*current;
    std::string name=std::string(issue)+"  "+text;
    if(issues.insert(name).second && issues.size()<40)
        std::fprintf(stderr,"%dx%d page %d stage %d day %d (%d,%d %dx%d) %s\n",
            c.w,c.h,int(a.page),int(a.current().run.stage),a.current().run.day+1,
            area.x,area.y,area.w,area.h,name.c_str());
}
bool intersects(Rect a,Rect b) {
    return a.x<b.x+b.w && b.x<a.x+a.w && a.y<b.y+b.h && b.y<a.y+a.h;
}
void draw(App& a) {
    static Ink px[400*840];
    ++pictures;
    current=&a;labels.clear();
    if(a.layout.dual)render(a,{px,400,240},{px+400*240+40,320,240,400});
    else renderPhone(a,px);
}
void show(App& a) {
    a.tick(a.now+2600);
    draw(a);
    if(a.strike.shown && a.fighting() && a.strike.report.entries()>0) {
        if(a.path.len)return;
        assert(a.act(Op::Menu));
        draw(a);
        assert(a.act(Op::Review));
        if(a.strike.shown && a.current().run.round<=3) {
            auto b=a;
            assert(b.act(Op::Replay));
            for(int j=0;j<Playback::Steps;++j) {
                b.tick(b.now+(j?Playback::Slice:1080));draw(b);
            }
        }
        for(int j=0;j<a.pages();++j) {a.sheet=j;draw(a);}
        assert(a.act(Op::Back) && a.act(Op::Resume));
    }
}
void trialViews(int height) {
    App a;a.resize(height);
    for(int who=0;who<3;++who)for(int sea=0;sea<3;++sea)for(int kind=1;kind<Assignments;++kind) {
        App b;b.resize(height);
        b.game=lighthouse(who,sea,BlackTide,HarborHonors);
        auto& m=b.game.meta;m.light=999999;
        assert(b.act(Op::Start));draw(b);
        b.key(Key::Cast);assert(b.page==Page::Lighthouse);draw(b);
        assert(b.act(Op::PickTask,kind-1));draw(b);
        b.key(Key::Y);draw(b);b.key(Key::B);draw(b);
        b.key(Key::Y);b.key(Key::A);
        assert(b.game.run.flag(kind));show(b);
        {
            auto live=b;live.tick(4000);
            taskEncounter(live.game);auto& current=live.game.run;
            current.gold=19999;current.hp=current.maxhp=47;
            for(int beat=0;beat<=3;++beat)for(int cost:{0,3,6,9}) {
                current.round=beat;current.life=180;
                live.path=Path{};draw(live);
                live.path=taskStroke(current,12,true,cost>0);
                current.mana=cost;draw(live);
                current.life=1;draw(live);
            }
            live.path=Path{};
            if(kind!=SwiftTask){current.taskWitness=1;draw(live);}
        }
        b.game=readyTask(kind,who,sea,BlackTide,true);
        m.honors&=~honorBit(who,kind,sea);draw(b);
        b.key(Key::Cast);draw(b);b.key(Key::B);
        taskEncounter(b.game,true);draw(b);
        winTask(b.game,false);draw(b);
        if(!b.game.run.win)b.game.run.finish(m,false);
        b.game.run.lightSpent=30;m.light=999999;
        draw(b);
        auto log=b;assert(log.act(Op::Logbook));log.key(Key::Cast);
        assert(log.logOrders);draw(log);
        log.key(Key::Y);assert(log.logDetails && !log.logOrders);draw(log);
        assert(b.act(Op::Home) && b.act(Op::Port) && b.act(Op::Next) && b.act(Op::Next));
        draw(b);b.key(Key::Cast);draw(b);
        assert(b.page==Page::Lighthouse);
        b.act(Op::PickTask,kind-1);draw(b);
        b.key(Key::B);assert(b.page==Page::Port && b.sheet==2);
    }
    {
        App b;b.resize(height);b.game=flagChart();auto& m=b.game.meta;
        m.mastery[Warden]=2;
        m.relicWins[0]=m.relicWins[1]=CaptainMask<<PerCaptain;
        assert(b.act(Op::Start) && b.act(Op::Tasks) && b.act(Op::PickTask,1) && b.act(Op::OfferFlag));
        for(int light:{18,30,47,48,999999}){m.light=light;draw(b);}
        App cash;cash.resize(height);cash.game=cashPier(true);cash.game.run.tasks.purchases=252;
        assert(cash.act(Op::Archive) && cash.act(Op::Logbook) && cash.act(Op::LogOrders));
        draw(cash);
    }
    for(int item:{int(Insurance),int(Ledger),int(Treasury),int(Figurehead),-1}) {
        for(int slot=0;slot<5;++slot)for(int all=0;all<2;++all) {
            auto b=a;b.page=Page::Sailing;auto& t=b.game.run;
            t.begin(165528,Corsair,b.game.meta,High);
            t.stage=Trade;t.offers[0]=t.offers[1]=t.offers[2]=item;
            if(item!=Insurance)t.add(Insurance);
            if(all)for(int id:{Ledger,Treasury,Purser})if(id!=item)t.add(id);
            t.insured=all && t.has(Insurance);
            t.gold=slot==4?13:slot==3?11:item<0?10:16;
            t.hp=5;t.redrafts=0;draw(b);
            if(b.act(slot==4?Op::Roll:Op::Buy,slot==4?0:slot) && b.page==Page::PayConfirm)draw(b);
        }
    }
    for(int tide=High;tide<=BlackTide;++tide)for(int count=3;count<=5;++count)for(int orders:{0,int(TrialMask)}) {
        auto b=a;b.page=Page::Sailing;
        b.game=anchorExample(0,tide,count,orders);
        b.game.run.kit=PowderKit;
        b.focus=b.game.run.choice[b.game.run.day];
        draw(b);assert(b.act(Op::Inspect));draw(b);assert(b.act(Op::Back));
        b.game=anchorExample(1,tide,count,orders);
        b.focus=0;draw(b);assert(b.act(Op::Inspect));draw(b);assert(b.act(Op::Back));
        b.game=anchorExample(2,tide,count,orders);
        auto& r=b.game.run;
        draw(b);
        for(int i:{18,19,20,21}){assert(r.push(b.path,i)==None);draw(b);}
        b.path={};
        for(int i:{6,7,8}){assert(r.push(b.path,i)==None);draw(b);}
        b.path={};b.game=anchorExample(3,tide,count,orders);
        assert(b.act(Op::Menu) && b.act(Op::Home) && b.act(Op::Archive) && b.act(Op::Logbook));
        draw(b);b.key(Key::Y);draw(b);
    }
    for(int tide=High;tide<=BlackTide;++tide)for(int count=2;count<=5;++count)for(int orders:{0,int(TrialMask)}) {
        auto b=a;b.page=Page::Sailing;
        auto& r=b.game.run;
        for(int phase=0;phase<=1;++phase) {
            b.game=raidExample(phase,tide,count,orders);b.focus=r.choice[r.day];
            r.kit=ShieldKit;
            draw(b);assert(b.act(Op::Inspect));draw(b);assert(b.act(Op::Back));
        }
        b.game=raidExample(2,tide,count,orders);
        b.focus=0;draw(b);
        for(int k=0;k<3;++k) {
            b.path={};
            if(k==1)r.add(Pearl);
            r.mana=k==1?2:k==2?9:0;
            draw(b);
            for(int first:{6,18}) {
                b.path={};
                for(int i=0;i<4;++i) {assert(r.push(b.path,i+first)==None);draw(b);}
                assert(b.act(Op::Cast));draw(b);
                b.path={};
            }
        }
        b.game=raidExample(3,tide,count,orders);
        if(r.stage==Fight) {
            assert(b.act(Op::Menu) && b.act(Op::Home) && b.act(Op::Archive) && b.act(Op::Logbook));
            draw(b);b.key(Key::Y);draw(b);
        }
    }
    assert(a.act(Op::Archive) && a.act(Op::Logbook));draw(a);
    assert(a.act(Op::Back) && a.act(Op::Back) && a.act(Op::Port) &&
           a.act(Op::Next) && a.act(Op::Next));draw(a);
    assert(a.act(Op::Refits));draw(a);
    assert(a.act(Op::Back) && a.act(Op::Back));
    auto& m=a.game.meta;
    m.voyages=m.wins=9;m.flags=BadgeMask;
    assert(a.act(Op::Start) && a.act(Op::Choose,Corsair) && a.act(Op::Depart));draw(a);
    assert(a.act(Op::Trials));draw(a);
    for(int i=0;i<TrialCount;++i) {
        assert(a.act(Op::ToggleTrial,i));draw(a);
        m.seals[i]=BadgeMask;
    }
    m.grand=BadgeMask;m.station=2;m.light=999999;
    draw(a);assert(a.act(Op::Refits));
    for(int i=0;i<TrialCount;++i) {
        assert(a.act(Op::Blueprint,i));draw(a);
        assert(a.act(Op::Refit));draw(a);
    }
    assert(a.act(Op::Back) && a.act(Op::Back));draw(a);
    for(int who=0;who<3;++who)for(int tide=0;tide<TideCount;++tide)for(int pack=1;pack<=RepairKit;++pack) {
        auto b=a;auto& r=b.game.run;
        b.who=who;b.hard=tide;
        int id=classId(who,2);
        b.game.meta.marks[id]=syllabus[id].marks;
        assert(b.game.meta.study(id) && b.act(Op::Pack,pack));
        draw(b);assert(b.act(Op::Ship));b.sheet=b.pages()-1;draw(b);
        assert(b.act(Op::Back));
        for(int sea=0;sea<Sectors;++sea) {
            for(int j=0;j<Leg-1;++j) {
                r.day=sea*Leg+j;
                int choice=0;
                for(int i=0;i<Lanes;++i)if(r.route[r.day][i]==Elite)choice=i;
                if(j==Leg-2) {
                    draw(b);
                    b.focus=choice;
                    assert(b.act(Op::Inspect));draw(b);
                    assert(b.act(Op::Back));
                }
                r.choice[r.day]=choice;
            }
            r.day=sea*Leg+Leg-1;
            assert(r.elitesCleared()==5);
            draw(b);
            auto v=b;assert(v.act(Op::Side));draw(v);
            auto& fight=v.game.run;
            for(int j=0;j<3 && v.fighting();++j) {
                fight.hp=fight.maxhp-1;
                if(fight.life<80)fight.life=fight.maxLife=170;
                assert(v.act(Op::Hint));draw(v);
                assert(v.act(Op::Fire));show(v);
            }
        }
        r.hp=1;r.gold=9999;r.turns=65535;r.longest=36;
        r.detail.cells=65535;r.detail.crabs=65535;
        r.detail.anchors=r.detail.secured=r.detail.surges=r.detail.calmed=255;
        r.detail.incoming=255;r.detail.blocked=240;r.detail.buoy=15;
        r.bosses.volleys=r.bosses.repelled=255;
        for(int s=0;s<3;++s)r.bosses.hull[s]=r.bosses.limit[s]=47;
        r.log.loss[2]=r.log.boss[2]=65535;
        r.log.paid=65535;r.log.casts[0]=r.log.casts[1]=r.log.casts[2]=255;
        assert(b.act(Op::Menu) && b.act(Op::Home) && b.act(Op::Archive) && b.act(Op::Logbook));draw(b);
        b.key(Key::Y);assert(b.logDetails);draw(b);
        m.log[0]=r.record(Retreated);
    }
    assert(a.act(Op::Back) && a.act(Op::Back) && a.act(Op::Archive) && a.act(Op::Logbook));draw(a);
}
void folioViews(int height) {
    for(int phase=0;phase<7;++phase) {
        App a;
        a.resize(height);
        auto& m=a.game.meta;
        m.light=phase==3?0:999999;
        m.voyages=m.wins=10;m.flags=9;
        if(phase!=1)m.station=2;
        if(phase)for(auto& n:m.mastery)n=2;
        if(phase>=1)m.relicWins[1]=RelicMask;
        if(phase>=2)m.relicWins[0]=RelicMask;
        if(phase>=5)m.heirlooms=RelicMask;
        if(phase==6)m.relicWins[2]=RelicMask;
        assert(a.act(Op::Port) && a.act(Op::Folio));
        for(int page=0;page<6;++page) {
            a.sheet=page;
            for(int j=0;j<3;++j){assert(a.act(Op::InspectRelic,j));draw(a);}
        }
        assert(a.act(Op::Back) && a.act(Op::Back) && a.act(Op::Start));
        for(int hero=0;hero<3;++hero) {
            assert(a.act(Op::Choose,hero) && a.act(Op::Depart) && a.act(Op::Folio));
            for(int page=0;page<2;++page) {
                a.sheet=page;
                for(int j=0;j<3;++j) {
                    assert(a.act(Op::InspectRelic,j));draw(a);
                    App b=a;
                    if(phase==2) {
                        assert(b.act(Op::BindRelic));
                        draw(b);
                    }
                    if(!b.takingRelic())continue;
                    assert(b.act(Op::TakeRelic));show(b);
                    assert(b.act(Op::Inspect));draw(b);assert(b.act(Op::Back));
                    assert(b.act(Op::Ship));draw(b);assert(b.act(Op::Back));
                    auto& r=b.game.run;
                    r.enter(0);r.life=1;
                    for(auto& cell:r.board)cell={Shot,0};
                    b.path=Path{6,{0,1,2,3,4,5}};
                    b.key(Key::Commit);show(b);
                    assert(r.stage==Prize && r.offers[0]==-1);
                    if(phase==6 && !page && !j)for(int k=1;k<=2;++k)for(int sea=1;sea<=Sectors;++sea) {
                        auto trial=b;
                        assert(trial.act(Op::Pick,k));
                        auto& ship=trial.game.run;
                        ship.day=sea*Leg-1;ship.hard=BlackTide;
                        ship.kit=k==1?PowderKit:ShieldKit;
                        draw(trial);
                        ship.enter(0);
                        for(int turn=0;turn<=1;++turn) {
                            ship.round=turn;
                            draw(trial);
                            for(auto& c:ship.board)c={Shot,0};
                            trial.path=Path{3,{0,1,2}};draw(trial);
                            auto fire=trial;fire.key(Key::Commit);show(fire);
                            trial.path={};
                        }
                    }
                    assert(b.act(Op::Pick,2));
                    r.finish(b.game.meta,false);show(b);
                    assert(b.act(Op::Logbook));draw(b);
                }
            }
            assert(a.act(Op::Back) && a.act(Op::Back));
        }
    }
}
void artViews(int height) {
    for(int stack=0;stack<2;++stack) {
        App a;a.resize(height);
        a.game=artPier(2,RefluxGold,stack);const auto& r=a.game.run;
        assert(a.act(Op::Start) && a.act(Op::Buy,0) && a.page==Page::PayConfirm);
        assert(!stack || r.losesCoverage(r.price(0)));
        draw(a);
    }
    for(int who=0;who<3;++who)for(int slot=0;slot<SpellForms;++slot) {
        App a;a.resize(height);
        auto& m=a.game.meta;
        m.station=2;m.light=999999;
        assert(a.act(Op::Start) && a.act(Op::Choose,who) && a.act(Op::Academy));
        a.key(Key::X);assert(a.page==Page::Arts && a.act(Op::ArtCard,slot));draw(a);
        m.mastery[who]=2;m.light=1;draw(a);
        m.light=999999;draw(a);
        auto b=a;
        assert(b.act(Op::TryArt));draw(b);
        assert(b.act(Op::Cast));draw(b);
        auto& r=b.drill.run;
        if(r.art()==ShockArmor || r.art()==Reflux) {
            auto near=b;
            auto& t=near.drill.run;
            t.mana=3;t.gold=RefluxGold-1;
            for(int i:{0,1,2,3,4})assert(t.push(near.path,i)==None);
            auto f=t.preview(near.path);
            assert(f.cost==3 && !f.artRefund);
            if(t.art()==ShockArmor)assert(f.blocked==BraceThreshold-1);
            draw(near);
        }
        for(int i:{0,1,2,3,4,5,11,17}) {
            assert(r.push(b.path,i)==None);draw(b);
        }
        b.suggested=true;draw(b);assert(b.act(Op::Fire));show(b);
        if(b.fighting()) {
            assert(b.act(Op::Menu));draw(b);
            assert(b.act(Op::Guide));
            for(int j=5;j<=8;++j){b.sheet=j;draw(b);}
            b.key(Key::B);
            assert(b.act(Op::Ship));draw(b);
        }
        if(slot) {
            assert(a.act(Op::SetArt));draw(a);
            assert(a.act(Op::TrainArt));draw(a);show(a);
        }
        assert(a.act(Op::Back) && a.act(Op::Back));draw(a);
        assert(a.act(Op::Depart));draw(a);
        assert(a.act(Op::Pack,FreshDeck));
        auto& ship=a.game.run;
        ship.enter(0);
        assert(ship.stage==Fight && ship.form==slot);
        ship.mana=9;ship.gold=9999;
        assert(a.act(Op::Cast));draw(a);
        ship.finish(m,false);
        a.page=Page::Logbook;a.sheet=0;draw(a);
    }
}
void academyViews(int height) {
    for(int who=0;who<3;++who)for(int style=0;style<=Courses;++style) {
        App a;
        a.resize(height);a.game.meta.station=2;
        auto& m=a.game.meta;
        assert(a.act(Op::Start) && a.act(Op::Choose,who));draw(a);
        assert(a.act(Op::Academy));draw(a);
        m.light=999999;
        for(int i=0;i<Courses;++i) {
            const int id=classId(who,i);
            assert(a.act(Op::Topic,i));draw(a);
            m.marks[id]=syllabus[id].marks;
            draw(a);
            if(i+1==style){assert(a.act(Op::Learn));draw(a);}
        }
        assert(a.act(Op::Back));draw(a);
        assert(a.act(Op::Depart));draw(a);
        for(int supply=AdvancePay;supply<=RepairKit;++supply) {
            auto b=a;auto& r=b.game.run;
            b.game.meta.wins=b.game.meta.voyages=2;b.game.meta.flags=8;
            b.hard=BlackTide;assert(b.act(Op::Pack,supply));draw(b);
            assert(b.act(Op::Ship));draw(b);assert(b.act(Op::Back));
            for(int sea=1;sea<=2;++sea) {
                auto duel=b;
                auto& t=duel.game.run;
                t.day=Leg*(1+sea)-1;
                for(int j=Leg*sea;j<t.day;++j)for(int k=0;k<Lanes;++k)
                    if(t.route[j][k]==Elite)t.choice[j]=k;
                draw(duel);
                assert(duel.act(Op::Inspect));draw(duel);
                assert(duel.act(Op::EnterLane));
                t.hp=15;draw(duel);
                assert(t.flood() && duel.act(Op::Hint));draw(duel);
                for(int k=0;k<5;++k)t.board[k]={Coin,0};
                duel.path=Path{5,{0,1,2,3,4}};draw(duel);
                assert(duel.act(Op::Cast));draw(duel);
                assert(duel.act(Op::Menu) && duel.act(Op::Ship));draw(duel);
            }
            r.day=27;r.kit=PowderKit;r.add(Keg);draw(b);
            assert(b.act(Op::Ship));draw(b);
            assert(b.act(Op::Next));draw(b);
        }
    }
}
void opponents(int height) {
    App a;
    a.resize(height);
    assert(a.act(Op::Training));
    for(int who=0;who<3;++who) {
        a.act(Op::Choose,who);
        {
            auto b=a;b.target=0;b.exercise=Basic;
            for(int task=0;task<Exercises;++task) {
                assert(b.studying(task));draw(b);
                if(!task)assert(b.act(Op::Depart));
                draw(b);
                if(task==LastChance) {
                    assert(b.act(Op::Hint));draw(b);
                    auto d=b;assert(d.act(Op::Fire));draw(d);
                    assert(b.act(Op::Mix));draw(b);
                }
                assert(b.act(Op::Follow));draw(b);
                for(int step=0;step<b.example.len;++step){assert(b.act(Op::TraceNext));draw(b);}
                assert(b.act(Op::Fire));draw(b);
                assert(b.act(Op::SwitchExercise));
            }
        }
        assert(a.act(Op::Opponents));
        if(a.target>=LessonPage)assert(a.act(Op::MoreTargets));
        for(int j=0;j<PracticeSlots;++j) {
            if(j==LessonPage)assert(a.act(Op::MoreTargets));
            assert(a.act(Op::Target,j));
            draw(a);
            a.act(Op::Ship);draw(a);a.act(Op::Back);
            if(!j)continue;
            a.act(Op::PracticeTide);draw(a);
            a.act(Op::Depart);
            for(int t=0;t<50 && a.fighting();++t) {
                show(a);
                a.act(Op::Hint);draw(a);
                if(a.options.count>1) {
                    assert(a.act(Op::Compare));
                    for(int j=0;j<a.options.count;++j) {
                        assert(a.act(Op::Plan,j));draw(a);
                    }
                    assert(a.act(Op::ClosePlans));
                }
                if(!t && !a.peril) {
                    auto b=a;assert(b.act(Op::Follow));draw(b);
                    for(int k=0;k<b.example.len;++k) {
                        assert(b.act(Op::TraceNext));
                        draw(b);
                    }
                    assert(b.completeTrace());
                }
                a.act(Op::Fire);
                for(int ms:{38,108,208,312,398,504,640,880,1000}) {
                    a.tick(a.strike.at+ms);draw(a);
                }
            }
            assert(a.page==Page::Debrief);
            show(a);
            assert(a.act(Op::Opponents));
        }
        a.act(Op::Back);draw(a);
    }
}
void crabViews(int height) {
    for(int who=0;who<3;++who) {
        App a;
        a.resize(height);a.page=Page::Sailing;
        auto& r=a.game.run;
        r.begin(20261226u,who,a.game.meta,0);r.enter(0);
        r.board[14].hp=8;
        r.board[7]={Shot,0};
        if(!who)r.add(CrabTip);
        for(int n:{14,18,12,13,14,7,14}) {
            const int x=a.layout.centerX(n),y=a.layout.centerY(n)+a.layout.offset();
            a.touch(a.dragging?Touch::Move:Touch::Down,x,y);
            draw(a);
        }
        a.cancel();
        for(auto& tile:r.board)tile={Fix,0};
        r.board[3]={Crab,10};
        a.cursor=3;a.key(Key::A);draw(a);
        a.cancel();r.hp=1;r.life=90;
        for(auto& cell:r.board)cell={Shot,0};
        a.key(Key::X);assert(a.peril);draw(a);
        r.shuffle=0;draw(a);
    }
}
void newGear(int height) {
    App a;
    a.resize(height);a.page=Page::Sailing;
    auto& r=a.game.run;
    r.begin(802,Gunner,a.game.meta,Calm);r.day=20;r.enter(0);
    r.gold=9999;r.tier[1]=r.tier[2]=2;
    for(int id:{Net,Boarding,GunnerMate,Diver,Purser,Helmsman,Compass,Lucky,Pearl,Smelter})r.add(id);
    r.shuffle=2;
    a.keyboard=true;
    assert(a.act(Op::Mix));draw(a);
    assert(a.act(Op::SetColor,Coin));draw(a);
    assert(a.act(Op::CompareDeck));draw(a);
    assert(a.act(Op::KeepDeck));draw(a);
    for(auto& cell:r.board)cell={Ward,0};
    for(int i=0;i<4;++i)r.board[i]={Coin,0};
    r.board[4]={Crab,8};
    for(int i:{0,1,2,3,4,5,11}) {assert(r.push(a.path,i)==None);draw(a);}
    r.mana=8;a.path.cast=true;draw(a);
    a.cancel();
    for(int i:{18,19,20,21}) {assert(r.push(a.path,i)==None);draw(a);}
    a.cancel();
    r.gold=19;r.redrafts=2;r.promised=-1;
    for(int stage:{Trade,Camp}) {
        r.day=stage==Camp?19:20;
        r.stage=Stage(stage);r.magic&=~SeekUsed;
        r.offers[0]=Powder;r.offers[1]=Anchor;r.offers[2]=Cook;
        draw(a);assert(a.act(Op::FindStock));draw(a);
        a.key(Key::Down);draw(a);assert(a.act(Op::ReplaceStock));draw(a);
    }
}
void stacked(int height) {
    newGear(height);
    for(int phase=0;phase<=3;++phase) {
        App a;
        a.resize(height);
        a.game=gateExample(phase);
        auto& b=a.game.run;
        if(!phase){b.promised=Penetrator;b.kit=PowderKit;}
        assert(a.act(Op::Start));draw(a);
        if(phase<2) {
            assert(a.act(Op::Inspect));
            for(int lane=0;lane<b.lanes();++lane) {
                assert(a.act(Op::Side,lane));draw(a);
            }
        }
    }
    for(int seed=1;seed<=14;++seed) {
        App offer;offer.resize(height);
        offer.game=contractPrize(seed%3,seed%2?9999:0,seed);
        assert(offer.act(Op::Start));draw(offer);
        assert(offer.act(Op::Contracts));draw(offer);
        offer.key(Key::Down);draw(offer);
    }
    for(int money:{0,9,10,15,16,18,20,22,27,28,36,9999})for(int spent:{0,1}) {
        App b;
        b.resize(height);
        auto& r=b.game.run;
        r.begin(3217u,Corsair,b.game.meta,Calm);
        r.add(Insurance);r.add(Ledger);
        r.insured=spent;
        r.day=Leg-1;r.arrive();
        r.gold=money;r.hp=20;
        r.offers[0]=Cartographer;r.offers[1]=Figurehead;r.offers[2]=Bounty;
        assert(b.act(Op::Start));draw(b);
        r.day=2*Leg+7;
        for(int i=0;i<r.lanes();++i)if(r.route[r.day][i]==Market)r.choice[r.day]=i;
        r.stage=Trade;r.offers[2]=Engineer;draw(b);
        for(int& id:r.offers)id=-1;
        draw(b);
    }
    crabViews(height);
    academyViews(height);
    folioViews(height);
    trialViews(height);
    opponents(height);
    for(int item:{-1,int(Bell),int(Insurance)}) {
        App a;
        a.resize(height);
        a.game.run.begin(20261226u,Corsair,a.game.meta,Calm);
        assert(a.act(Op::Start));assert(a.act(Op::Side));
        auto& r=a.game.run;r.add(item);r.gold=10;r.hp=1;
        a.path.len=3;a.path.cell[0]=18;a.path.cell[1]=12;a.path.cell[2]=13;
        draw(a);
        auto f=r.preview(a.path);assert(f.valid() && (!f.hull || f.rescued || f.insured));
    }
    {
        App a;
        a.resize(height);
        for(int step=0;step<2;++step) {
            auto& m=a.game.meta;
            m.light=999999;m.voyages=999999;m.wins=step?999998:0;
            m.flags=step?BadgeMask:0;m.best=Cells;
            draw(a);assert(a.act(Op::Medals));
            for(int t=0;t<TideCount;++t) {
                assert(a.act(Op::SeaRecord,t));draw(a);
                auto stats=a;
                assert(stats.act(Op::Career));draw(stats);
                auto& cells=stats.game.meta.past.cells[t];
                cells[0]={123456,123456,123456};
                cells[1]={0,0,333333};
                cells[2]={296298,0,0};
                draw(stats);
                auto b=a;
                if(b.act(Op::SelectTide)) {
                    b.act(Op::Choose,Corsair);draw(b);
                    assert(b.act(Op::Depart));
                    if(b.page==Page::Supplies)assert(b.act(Op::Pack,NoSupply));
                    auto& r=b.game.run;
                    for(int j=0;j<Stops;++j) {
                        r.day=j;draw(b);
                        if(r.dark() || r.risingTide())for(int i=0;i<r.lanes();++i)
                            if(r.route[j][i]==Elite)r.choice[j]=i;
                        for(int s=0;s<r.lanes();++s) {
                            auto c=b;
                            assert(c.act(Op::Inspect));
                            assert(c.act(Op::Side,s));draw(c);
                            assert(c.act(Op::EnterLane));draw(c);
                        }
                    }
                }else draw(b);
                auto d=a;assert(d.act(Op::TryGuardian));draw(d);
                assert(d.act(Op::Depart));
                while(d.fighting()) {
                    show(d);
                    assert(d.act(Op::Hint));draw(d);
                    assert(d.act(Op::Fire));
                }
                draw(d);
            }
            a.key(Key::B);
        }
    }
    {
        App a;a.resize(height);a.sdCard=!height;
        auto& m=a.game.meta;
        m.light=m.voyages=m.wins=999999;m.best=36;
        a.game.run.begin(143u,Corsair,m,1);
        a.game.run.day=20;
        assert(a.act(Op::Archive));draw(a);
        if(!height) {assert(a.act(Op::ExportFile));draw(a);a.key(Key::B);}
        Game prior=a.game;
        prior.run.day=28;
        char bytes[SaveSize];assert(encode(prior,bytes,SaveSize));
        for(auto op:{Op::ImportFile,Op::UndoImport}) {
            assert(a.act(op));draw(a);
            a.transferResult(TransferResult::Success,bytes,sizeof bytes);
            assert(a.page==Page::ConfirmImport);draw(a);a.key(Key::B);
        }
    }
    for(int who:{Gunner,Warden,Corsair}) {
        App a;
        a.resize(height);
        auto& r=a.game.run;auto& m=a.game.meta;
        m.voyages=m.wins=1000;m.light=999999;
        for(int building=0;building<Buildings;++building)assert(m.buy(building) && m.buy(building));
        a.page=Page::Sailing;
        r.begin(17897u,who,m,1,AdvancePay);
        for(int i=0;i<ItemCount;++i)r.add(i);
        for(int& rank:r.upgrades)rank=3;
        r.gold=9998;
        r.stars=61;
        a.act(Op::Ship);
        for(int i=0;i<a.pages();++i){a.sheet=i;show(a);}
        a.act(Op::Back);
        r.day=Stops-1;show(a);a.act(Op::Side);
        r.round=1;r.hp=21;r.life=105;
        if(who==Gunner){r.heldShot=4;r.sighted=1;}
        if(who==Warden){r.heldShot=4;r.bank=6;r.kit=PowderKit;}
        if(who==Corsair)r.magic|=PrizeShot;
        for(int mana:{0,2,3,5,6,9}) {
            r.mana=mana;
            for(auto& tile:r.board)tile={Coin,0};
            for(bool armed:{false,true}) {
                a.path.cast=armed;
                draw(a);
                for(int n:{3,4,6,9,14,36}) {
                    a.path.len=n;
                    for(int j=0;j<n;++j)a.path.cell[j]=(j/N)*N+(j/N%2?N-1-j%N:j%N);
                    draw(a);
                    auto last=a;
                    last.game.run.life=1;
                    draw(last);
                }
                a.path.clear();
            }
        }
        r.mana=0;
        for(int i=0;i<Cells;++i)r.board[i]={Ward,0};
        show(a);
        // One long path, several differently sized multi-segment paths,
        // and an exhausted drop pool at high counters.
        a.suggested=true;
        for(int tile:{int(Ward),int(Coin),int(Fix),int(Shot)}) {
            for(auto& t:r.board)t={Piece(tile),0};
            a.path.len=Cells;
            for(int j=0;j<Cells;++j)a.path.cell[j]=(j/N)*N+(j/N%2?N-1-j%N:j%N);
            draw(a);
            r.board[3]=r.board[9]={Crab,8};
            for(int i=0;i<8;++i)if(i!=3)r.board[a.path.cell[i]]={Shot,0};
            a.path.len=13;assert(r.preview(a.path).valid());draw(a);
        }
        a.cancel();
        r.life=1;
        assert(a.act(Op::Hint) && a.act(Op::Fire));
        show(a);
        a.act(Op::Review);
        for(int i=0;i<a.pages();++i){a.sheet=i;draw(a);}
    }
}
void run(int height,int seed) {
    App a;
    a.resize(height);
    auto& g=a.game;
    g.meta.voyages=g.meta.wins=1;
    g.meta.light=999999;
    for(int building=0;building<Buildings;++building)
        for(int k=0;k<seed%3;++k)assert(g.meta.buy(building));
    draw(a);
    assert(a.act(Op::Start));
    for(int i=0;i<3;++i) {
        a.act(Op::Choose,i);draw(a);
        a.act(Op::Book);draw(a);a.act(Op::Next);draw(a);a.act(Op::Back);
    }
    a.act(Op::Back);
    for(Op page:{Op::Guide,Op::Port}) {
        a.act(page);
        for(int p=0;p<a.pages();++p){a.sheet=p;draw(a);}
        a.act(Op::Back);
    }
    auto& r=g.run;
    // Run paired policies with both tides and different gear. The selected
    // seeds deliberately include long winning voyages and near-empty runs.
    a.page=Page::Sailing;
    r.begin(979u*seed,(seed/3)%3,g.meta,seed/4%2);
    for(int step=0;r.stage!=End && step<500;++step) {
        show(a);
        auto pay=[&](Op action,int slot=0) {
            a.act(action,slot);
            if(a.page==Page::PayConfirm) {show(a);assert(a.act(Op::PayGold));}
        };
        switch(r.stage) {
        case Chart:
            if(seed<=3) {
                assert(a.act(Op::Inspect));
                for(int j=0;j<r.lanes();++j) {assert(a.act(Op::Side,j));draw(a);}
                assert(a.act(Op::Back));
            }
            assert(a.act(Op::Side,seed%2?0:(r.day+seed)%r.lanes()));break;
        case Fight: {
            assert(a.act(Op::Hint));draw(a);
            assert(a.act(Op::Fire));
            a.tick(a.now+645);draw(a);
            break;
        }
        case Trade:
            pay(Op::Buy,1);pay(Op::Buy,3);
            assert(a.act(Op::Pick));break;
        case Prize:
            if(seed%5==0){pay(Op::Roll);show(a);}
            assert(a.act(Op::Pick,seed%3));break;
        case Camp:
            for(int j=2;j>=0;--j)pay(Op::Buy,j);
            assert(a.act(Op::VisitRest));show(a);
            assert(a.act(Op::RestChoice,Improve));show(a);
            assert(a.act(Op::Tune,seed%4));show(a);
            assert(a.act(Op::DepartCamp));break;
        default:
            if(!a.act(Op::Pick,seed%3))assert(a.act(Op::Pick,1));
            break;
        }
    }
    assert(r.stage==End);
    show(a);
    if(a.act(Op::Review))show(a);
}
}
namespace mh {
void checkText(Canvas c,int x,int y,const char* text,int scale) {
    while(*text==' '){++text;x+=6*scale;}
    if(!*text)return;
    ++strings;
    std::string name(text);
    while(!name.empty() && name.back()==' ')name.pop_back();
    Rect area{x,y,textWidth(name.c_str())*scale,12*scale};
    if(x<0 || y<0 || x+area.w>c.w || y+area.h>c.h)problem("clipped",text,area,c);
    for(const auto& l:labels) {
        if(l.screen!=c.px || !intersects(l.box,area))continue;
        // A shadowed label is intentionally drawn at four offsets.
        const bool title=current->page==Page::Home && scale>=3;
        if(l.text==name && dist(area.x,l.box.x)<=(title?4:2) && dist(area.y,l.box.y)<=(title?7:3))continue;
        problem(l.text.c_str(),text,area,c);
    }
    labels.push_back({c.px,area,name});
}
}
int main() {
    for(int h:{0,592,620,640,720,840}){stacked(h);artViews(h);}
    for(int h:{0,592,720,840})for(int seed:{3,5,6,10,11,17,20,51,75})run(h,seed);
    if(!issues.empty()){std::fprintf(stderr,"%zu distinct text layout issues\n",issues.size());return 1;}
    std::printf("PASS %d game screens, %d text labels within bounds and nonoverlapping\n",pictures,strings);
}
