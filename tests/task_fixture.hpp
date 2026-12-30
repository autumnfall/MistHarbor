#pragma once
#include "harbor.hpp"
#include <cassert>

namespace mh {
// Test-only starting chart and battle. No live save, seed or SD data.
inline Game lighthouse(int hero=Gunner,int sea=0,int tide=High,unsigned flags=0) {
    Game g;auto& m=g.meta;auto& r=g.run;
    m.light=72;m.flags=9;m.wins=m.voyages=4;m.beacon=2;m.station=2;
    m.lastCaptain=hero;
    m.honors=flags;
    r.begin(35617u+hero,hero,m,tide);
    r.day=sea*Leg;
    assert(r.canSign() && check(g));
    return g;
}
// Real, unmodified opening boards with two different mission routes.
// The first selection must not change the default ten-cell recommendation.
inline Game missionOpening(int task,bool played=false) {
    const bool shell=task==ShellTask;
    const int hero=shell?Gunner:Warden;
    auto g=lighthouse(hero);
    auto& r=g.run;
    r.begin(shell?66104:66102,hero,g.meta,BlackTide,FreshDeck);
    assert(r.enlist(g.meta,task,false) && r.route[0][2]==Elite);
    r.enter(2);
    auto choices=r.plans(10,true);
    const auto& route=choices.move[1].path;
    assert(choices.hasCommission() && route.cast && route.len==(shell?14:4));
    if(played) {
        Forecast f;
        assert(r.resolve(route,g.meta,f) && f.hull && f.foe && r.taskWitness && !r.tasks.progress(0));
    }
    assert(check(g));
    return g;
}
inline Game flagChart(int step=0) {
    auto g=lighthouse(Warden,1,BlackTide,honorBit(Warden,ShellTask,0));
    if(step)assert(g.run.enlist(g.meta,ShellTask,step==2));
    assert(check(g));
    return g;
}
inline Game cashPier(bool paid=false) {
    auto g=lighthouse(Corsair);
    auto& r=g.run;
    r.day=Leg-1;r.arrive();r.gold=14;
    r.offers[0]=Keg;r.offers[1]=Medic;r.offers[2]=Anchor;
    r.add(Insurance);r.add(Ledger);
    if(paid)assert(r.purchase(0));
    assert(check(g));
    return g;
}
// A single purchase can cross the active threshold and four passive ones.
inline Game artPier(int form,int gold,bool stack=false) {
    Game g;auto& m=g.meta;auto& r=g.run;
    m.mastery[Corsair]=2;m.light=ArtPrice;
    if(form)assert(m.train(Corsair,form));
    r.begin(312,Corsair,m,Calm);r.day=Leg-1;r.arrive();r.gold=gold;
    r.offers[0]=Keg;r.offers[1]=Medic;r.offers[2]=Anchor;
    if(stack){r.add(Insurance);r.add(Ledger);r.add(Treasury);r.add(Purser);}
    assert(check(g));
    return g;
}
inline void taskEncounter(Game& g,bool gate=false) {
    auto& r=g.run;
    assert(r.stage==Chart);
    const int d=gate?(r.sector()+1)*Leg-1:r.day;
    if(!gate) {
        // Put a real hunt in the first slot of our controlled chart.
        for(int j=1;j<Lanes;++j)if(r.route[d][j]==Hunt)r.route[d][j]=r.route[d][0];
        r.route[d][0]=Hunt;r.lineup[d][0]=0;
    }
    r.day=d;r.enter(0);
    assert(r.stage==Fight && r.atGate()==gate);
    if(!gate)r.maxLife=r.life=220;
    assert(check(g));
}
inline Path taskStroke(Run& r,int length=12,bool shell=true,bool cast=true) {
    Path p;
    for(auto& v:r.board)v={Fix,0};
    int walk[]={0,1,2,3,4,5,11,10,9,8,7,6};
    assert(length>=3 && length<=12);
    for(int k=0;k<length;++k) {
        const int cell=walk[k];
        r.board[cell]=k==5 && shell?Tile{Crab,4}:Tile{Shot,0};
        assert(r.push(p,cell)==None);
    }
    p.cast=cast;
    if(cast)r.mana=6;
    return p;
}
inline void winTask(Game& g,bool collect=true) {
    auto& r=g.run;
    assert(r.stage==Fight);
    r.life=1;
    Forecast f;
    auto p=taskStroke(r);
    assert(r.resolve(p,g.meta,f) && !f.foe && f.hull && check(g));
    if(collect && r.stage==Prize)assert(r.pick(0,g.meta) && check(g));
}
inline Game readyTask(int id=ShellTask,int hero=Gunner,int sea=0,int tide=High,bool paid=false) {
    Game g=lighthouse(hero,sea,tide,paid?honorBit(hero,id,(sea+1)%3):0);
    auto& r=g.run;
    assert(r.enlist(g.meta,id,paid));
    for(int j=0;j<missions[id].required;++j) {
        taskEncounter(g);
        winTask(g);
        assert(r.tasks.progress(sea)==j+1);
    }
    assert(r.tasks.ready(sea) && !r.tasks.done(sea));
    r.day=(sea+1)*Leg-1;
    assert(r.stage==Chart && check(g));
    return g;
}
} // namespace mh
