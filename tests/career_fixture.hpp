#pragma once
#include "harbor.hpp"
#include <cassert>

namespace mh {
// A synthetic legacy total, five results per captain/tide and one live chart.
// The first 29 results have already fallen out of the sixteen-slot journal.
inline Game careerExample() {
    Game g;
    auto& m=g.meta;
    m.voyages=11;m.wins=3;m.flags=9;
    for(int turn=0;turn<5;++turn)for(int tide=Calm;tide<TideCount;++tide)for(int who=0;who<3;++who) {
        auto& r=g.run;
        r.begin(89200+9*turn+3*tide+who,who,m,tide);
        int slot=(turn+who)%5;
        bool win=slot<3-tide+int(who==Warden);
        if(win || slot!=4) {
            r.day=win?Stops-1:Leg-1;r.enter(0);
            if(!win)r.hp=0;
        }
        r.finish(m,win);
        assert(check(g));
    }
    g.run.begin(89462,Corsair,m,BlackTide);
    assert(m.voyages==56 && m.recorded()==16 && m.career().total()==45 && check(g));
    return g;
}
}
