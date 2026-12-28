#pragma once
#include "harbor.hpp"
#include <cassert>
#include <initializer_list>

namespace mh {
// Five optional victories. Retain a pre-choice and a mid-fight checkpoint
// so all platforms can compare the same board before and after an upgrade.
inline Game gateExample(int phase) {
    Game g{};
    g.meta.wins=g.meta.voyages=1;
    g.meta.flags=8;
    g.meta.level[0]=2;
    auto& r=g.run;
    r.begin(31867u,Gunner,g.meta,BlackTide,NoSupply,ManaRules|LinkRules);
    for(int j=Leg;j<2*Leg-1;++j)for(int i=0;i<Lanes;++i)
        if(r.route[j][i]==Elite)r.choice[j]=i;
    for(int item:{Keg,Burst,Penetrator,Anchor,Figurehead})r.add(item);
    r.day=2*Leg-2;
    assert(r.node()==Elite && r.elitesCleared()==4);
    if(!phase)return g;
    ++r.day;
    assert(r.node()==Gate && r.elitesCleared()==5);
    if(phase==1)return g;
    r.enter(0);
    r.hp=32;
    r.round=1;
    for(int i=0;i<Cells;++i)r.board[i]={Piece((i*7+i/N*2)%4),0};
    for(int i:{18,12,6,7})r.board[i]={Shot,0};
    r.board[8]={Crab,8};
    for(int i:{14,20,26})r.board[i]={Ward,0};
    if(phase==3) {
        Path p;
        for(int i:{18,12,6,7,8,14,20,26})assert(r.push(p,i)==None);
        Forecast f;
        assert(r.resolve(p,g.meta,f) && f.parried>0 && f.kills==1);
        assert(r.stage==Fight && r.round==2 && r.hp>0);
    }
    assert(check(g));
    return g;
}
// Shared launcher for the chart warning, the first guardian and its response.
// The second beat has both a horizontal shield run and a repair trio.
inline Game anchorExample(int phase,int tide=BlackTide,int count=5,unsigned orders=0) {
    Game g{};
    g.meta.wins=g.meta.voyages=2;g.meta.flags=9;
    g.meta.level[0]=2;
    auto& r=g.run;
    r.begin(87510u,Warden,g.meta,tide,NoSupply,CurrentRules,orders);
    int selected=0;
    for(int j=0;j<Leg-1;++j) {
        int chosen=-1,avoid=0;
        for(int s=0;s<Lanes;++s) {
            if(r.route[j][s]==Elite)chosen=s;else avoid=s;
        }
        if(chosen>=0 && selected<count){r.choice[j]=chosen;r.day=j;++selected;}
        else r.choice[j]=avoid;
    }
    assert(selected==count && r.node()==Elite);
    if(!phase)return g;
    r.day=Leg-1;
    assert(r.atGate() && r.anchorLevel()==count-2);
    if(phase==1)return g;
    r.enter(0);
    Path p;
    for(int i:{0,1,2,3}){r.board[i]={Ward,0};assert(r.push(p,i)==None);}
    Forecast f;
    assert(r.resolve(p,g.meta,f) && r.stage==Fight && r.anchorBonus());
    for(int i=0;i<Cells;++i)r.board[i]={Piece((i+i/N)%4),0};
    for(int i:{18,19,20,21})r.board[i]={Ward,0};
    for(int i:{6,7,8})r.board[i]={Fix,0};
    for(int i:{3,4,5,11})r.board[i]={Shot,0};
    r.board[17]={Crab,6};
    if(orders&DoubleCrab) {
        // Exercise all three trials without the first opening disabling the next view.
        r.hp=r.maxhp;
        r.board[17]={Crab,8};r.board[2]={Crab,8};
    }
    assert(check(g) && r.links({}).lit[6] && r.links({}).lit[18]);
    if(phase>2) {
        p={};
        for(int i:{18,19,20,21})assert(r.push(p,i)==None);
        assert(r.resolve(p,g.meta,f) && f.deflected && r.detail.secured==1 && r.hp);
    }
    return g;
}
// Pause before the final optional elite, on the gate, then on either
// side of a raid. The very same paths run on desktop, web and 3DS.
inline Game raidExample(int phase,int tide=BlackTide,int count=2,unsigned orders=0,unsigned rules=CurrentRules) {
    Game g;
    auto& m=g.meta;
    m.wins=m.voyages=2;m.flags=9;m.level[0]=2;m.station=2;
    auto& r=g.run;
    r.begin(87510u,Warden,m,tide,FreshDeck,rules,orders);
    r.add(Figurehead);r.add(Anchor);r.add(Bell);
    int selected=0;
    for(int j=2*Leg;j<Stops-1;++j) {
        int chosen=-1,avoid=0;
        for(int s=0;s<Lanes;++s) {
            if(r.route[j][s]==Elite)chosen=s;else avoid=s;
        }
        if(chosen>=0 && selected<count) {
            r.choice[j]=chosen;r.day=j;++selected;
        }else r.choice[j]=avoid;
    }
    assert(count>=1 && selected==count && r.node()==Elite);
    if(!phase)return g;
    r.day=Stops-1;
    assert(r.atGate() && r.raid(10,1));
    if(phase==1)return g;
    r.enter(0);
    for(auto& tile:r.board)tile={Shot,0};
    Path p;
    p.cast=true;
    for(int i:{0,1,2,3,4,5,11,10,9,8,7,6}) {
        r.board[i]={Ward,0};
        assert(r.push(p,i)==None);
    }
    Forecast f;
    assert(r.resolve(p,m,f) && f.surgeCut && r.raid() && !r.mana && r.hp);
    // Seed a reserve in the v12 checkpoint so the same three gold tiles
    // meet the new threshold without casting, and fall short if spent.
    if(r.escorts())r.mana=ManaStep;
    for(int i=0;i<Cells;++i)r.board[i]={Piece((i+i/N)%4),0};
    for(int i:{6,7,8,9})r.board[i]={Coin,0};
    for(int i:{18,19,20,21})r.board[i]={Ward,0};
    for(int i:{3,4,5,11})r.board[i]={Shot,0};
    r.board[17]={Crab,8};
    if(orders&DoubleCrab)r.board[2]={Crab,8};
    assert(check(g) && r.links({}).lit[6] && !r.bosses.volleys);
    if(phase>2) {
        p={};p.cast=phase==4;
        for(int i:{6,7,8})assert(r.push(p,i)==None);
        assert(r.resolve(p,m,f) && f.raidCut==(phase==3?(tide==BlackTide?7:5)*limit(5-count,0,3)+5:0));
        assert(r.bosses.volleys==1 && r.bosses.repelled==(phase==3) && r.hp && check(g));
        if(tide==BlackTide && count==2 && !orders)assert(bool(r.aid)==(phase==4));
    }
    return g;
}
} // namespace mh
