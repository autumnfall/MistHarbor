#pragma once
#include "harbor.hpp"
#include <cassert>
#include <initializer_list>

namespace mh {
// A common 3DS and web fixture. Only the inputs come from the platform;
// C++ computes the expected checkpoint independently of the touch path.
inline Game linksExample(int phase) {
    Game g;
    auto& r=g.run;
    r.begin(9790u,Gunner,g.meta,Calm,NoSupply,ManaRules|LinkRules);
    if(phase>=4) {
        r.day=Leg-1;
        r.gold=27;
        r.tier[1]=r.tier[2]=2;
        r.add(Lucky);r.add(Net);r.add(Boarding);
        r.arrive();
        assert(r.stage==Camp && r.canSeek());
        int slot=0;
        while(slot<2 && !r.seekChoices(slot))++slot;
        if(phase==5) {
            const int before=r.offers[slot];
            assert(r.seek(slot) && !r.canSeek() && r.offers[slot]!=before && r.gold==37);
        }
        assert(check(g));
        return g;
    }
    for(int id:{Boarding,Diver,Helmsman,Compass})r.add(id);
    r.day=2*Leg;
    r.enter(0);
    assert(r.stage==Fight && r.shuffle>=2);
    r.life=r.maxLife=119;
    for(int i=0;i<Cells;++i)r.board[i]={Piece((i*7+i/N*2)%4),0};
    for(int i:{0,1,2,9})r.board[i]={Coin,0};
    r.board[3]={Crab,8};
    for(int i:{4,5})r.board[i]={Ward,0};
    for(int i:{12,13,14,20,21})r.board[i]={Shot,0};
    if(phase==1) {
        Path p;Forecast f;
        for(int i:{0,1,2,9,3,4,5})assert(r.push(p,i)==None);
        assert(r.resolve(p,g.meta,f) && f.boarded==4 && f.dived && !r.mana &&
               r.dives()==1 && !r.canBoard() && r.turns==1 && r.stage==Fight);
    }else if(phase==2 || phase==3) {
        auto original=r;
        assert(r.mix(Ward) && r.shuffle==original.shuffle-1 && !r.turns);
        if(phase==3)for(int i=0;i<Cells;++i)r.board[i]=original.board[i];
    }
    assert(check(g));
    return g;
}
} // namespace mh
