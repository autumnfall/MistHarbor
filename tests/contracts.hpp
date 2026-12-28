#pragma once
#include "harbor.hpp"
#include <cassert>
namespace mh {
// A synthetic late prize with all the rank-zero choices already on board.
// Use the same state for rule, control, screenshot and platform tests.
inline Game contractPrize(int who=Gunner,int gold=32,int seed=4316) {
    Game g;
    auto& r=g.run;
    r.begin(seed,who,g.meta,Calm);
    r.day=2*Leg;
    int side=0;
    while(side<Lanes && r.route[r.day][side]!=Elite)++side;
    assert(side<Lanes);
    r.enter(side);
    for(int i=0;i<ItemCount;++i)if(!perks[i].tier)r.add(i);
    r.gold=gold;r.hp=r.maxhp-8;r.stars=25;r.fights=12;
    r.life=0;r.stage=Prize;r.triggers&=~DeepTriggers;r.round=4;r.turns=49;
    r.longest=10;r.detail.cells=343;
    r.offer();
    assert(check(g) && !r.alternative() && r.contracts());
    return g;
}
}
