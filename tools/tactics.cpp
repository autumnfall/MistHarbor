// Start two independent copies of every reached boss fight. In one, the
// move picker sees base attacks and the visible crabs but no boss traits.
// Both copies actually fight the real boss, on the same opening board.
#include "harbor.hpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
using namespace mh;

namespace {
struct Duel {
    int turns=0, wounded=0, hurt=0, counterplay=0;
    bool win=false;
};
struct Pair {
    int reached=0, won=0, blindWins=0, saved=0, reversals=0;
    int turns=0, woundTurns=0, damage=0, blindDamage=0, counterplay=0;
};
Duel fight(Game g,bool traits,int length) {
    Run& r=g.run;
    Duel out{};
    assert(r.atGate() && !r.round && r.stage==Fight);
    while(r.stage==Fight && out.turns<80) {
        Run view=r;
        if(!traits) {
            // A plain attacker on a boss node keeps the same base wave
            // and round scaling. Drop armor, pincer and fury reactions.
            view.enemy=view.lineup[view.day][view.choice[view.day]]=5;
            assert(view.openingAttack(0,r.round%3)==r.openingAttack(0,r.round%3));
        }
        Path p;
        assert(view.hint(p,length));
        auto action=r.action();
        int crabs=r.crabs();
        Forecast f;
        assert(r.resolve(p,g.meta,f));
        if(f.instant)continue;
        ++out.turns;
        out.hurt+=f.hurt;
        out.wounded+=f.hurt>0;
        out.counterplay+=f.parried || f.unload || f.rageBroken || (action==Pincer && crabs>0 && crabs==f.kills);
    }
    assert(r.stage!=Fight && check(g));
    out.win=r.life==0 && r.hp>0;
    return out;
}
int choose(const Run& r,int seed,bool cautious) {
    int lane=(seed+r.day)%r.lanes();
    if(!cautious || r.lanes()==1)return lane;
    // Uses only the visible map and resources. Low health favors a dock or
    // salvage, a stocked ship can shop, and early hunts build the crew.
    auto cost=[&](int n) {
        switch(n) {
        case Hunt:return r.count()<2?0:6;
        case Escort:return 8;
        case Elite:return 10;
        case Wreck:return 2;
        case Haven:return r.hp+5<=r.maxhp?0:6;
        case Market:return r.gold>=7?1:6;
        case Squall:return 3;
        case Beacon:return 4;
        default:return 0;
        }
    };
    for(int j=0;j<r.lanes();++j)
        if(cost(r.route[r.day][j])<cost(r.route[r.day][lane]))lane=j;
    return lane;
}
bool sample(Pair (&pairs)[Sectors],int seed,int captain,int length,bool high,bool cautious) {
    Game g;
    if(high) {
        g.meta.voyages=g.meta.wins=1;
        g.meta.light=146;
        for(int i=0;i<Buildings;++i)assert(g.meta.buy(i) && g.meta.buy(i));
    }
    auto& r=g.run;
    r.begin(979u*seed,captain,g.meta,high,high?1+seed%3:NoSupply);
    int guard=0;
    while(r.stage!=End && ++guard<450) {
        if(r.stage==Chart) {
            r.enter(choose(r,seed,cautious));
            if(r.atGate()) {
                Pair& p=pairs[r.sector()];
                Duel live=fight(g,true,length),blind=fight(g,false,length);
                ++p.reached;
                p.won+=live.win;p.blindWins+=blind.win;
                p.saved+=live.win && !blind.win;
                p.reversals+=!live.win && blind.win;
                p.turns+=live.turns;p.woundTurns+=live.wounded;
                p.damage+=live.hurt;p.blindDamage+=blind.hurt;
                p.counterplay+=live.counterplay;
            }
        }else if(r.stage==Fight) {
            Path p;
            Forecast f;
            assert(r.hint(p,length) && r.resolve(p,g.meta,f));
        }else if(r.stage==Trade) {
            if(r.hp+r.repairAmount()<=r.maxhp)r.purchase(3);
            for(int i:{1,0,2})r.purchase(i);
            assert(r.pick(0,g.meta));
        }else if(r.stage==Camp) {
            for(int i:{2,1,0})r.purchase(i);
            assert(r.relax(r.hp+8<=r.maxhp?Repairs:Improve,Shot) && r.sail(g.meta));
        }else {
            int option=seed%3;
            if(cautious) {
                if(r.stage==Salvage)option=r.hp+7<=r.maxhp?2:1;
                if(r.stage==Storm)option=1;
                if(r.stage==Dock)option=r.hp+8<=r.maxhp?0:1;
                if(r.stage==SignalTower)option=1;
            }
            if(!r.pick(option,g.meta) && !r.pick(1,g.meta))assert(r.pick(2,g.meta));
        }
    }
    assert(r.stage==End && check(g));
    return r.win;
}
}

int main(int argc,char** argv) {
    int count=argc>1?std::atoi(argv[1]):100;
    if(count<1 || count>10000)return 1;
    std::puts("high,careful,max_chain,captain,boss,runs,reached,won,blind_won,only_with_traits,only_blind,turns,hurt_turns,damage,blind_damage,interrupts");
    for(int high:{0,1})for(int careful:{0,1})for(int len:{7,10})for(int who=0;who<3;++who) {
        Pair stats[Sectors]{};
        int clears=0;
        for(int i=1;i<=count;++i)clears+=sample(stats,i,who,len,high,careful);
        assert(clears==stats[2].won);
        for(int j=0;j<Sectors;++j) {
            const Pair& p=stats[j];
            assert(p.reached<=(j?stats[j-1].won:count) && p.saved-p.reversals==p.won-p.blindWins);
            std::printf("%d,%d,%d,%s,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n",
                high,careful,len,captains[who].name,(j+1)*Leg,count,p.reached,p.won,p.blindWins,p.saved,p.reversals,
                p.turns,p.woundTurns,p.damage,p.blindDamage,p.counterplay);
        }
        std::fflush(stdout);
    }
}
