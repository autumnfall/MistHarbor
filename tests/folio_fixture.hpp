#pragma once
#include "harbor.hpp"
#include <cassert>

namespace mh {
// Synthetic save with a single eligible item and another already bound.
// Touch, controller, browser and native renders use the same state.
inline Game folioExample(int step=0) {
    Game g;
    auto& m=g.meta;
    m.lastCaptain=Warden;m.mastery[Warden]=2;
    m.station=2;m.light=74;m.wins=m.voyages=3;m.flags=9;
    m.relicWins[0]=relicBit(Ram)|relicBit(IronBridge)|relicBit(Tank);
    m.relicWins[1]=relicBit(Ram)|relicBit(Echo)|relicBit(IronBridge);
    m.relicWins[2]=relicBit(IronBridge);
    m.heirlooms=relicBit(IronBridge);
    if(step)assert(m.bindRelic(Ram));
    if(step>=2) {
        auto& r=g.run;
        r.begin(18183,Warden,m,High,AdvancePay,AnchorProfile);
        r.finish(m,false);
        r.begin(18378,Warden,m,High,relicPack(Ram));
        r.enter(0);r.life=1;
        for(auto& cell:r.board)cell={Shot,0};
        Forecast f;
        assert(r.resolve(Path{6,{0,1,2,3,4,5}},m,f));
        assert(r.stage==Prize && r.claimedFirst() && g.entries()==2);
    }
    assert(check(g));
    return g;
}
}
