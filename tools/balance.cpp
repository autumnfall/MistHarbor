// Offline scripted voyages. Never use a player slot or change the live game.
#include "harbor.hpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
using namespace mh;

namespace {
struct Results {
    int won=0, turns=0, gold=0, paid=0, exchange=0, base=0;
    int ports[2]={}, boss=0, broken=0, wonLight=0, lostLight=0, personal=0;
    int choices=0, swaps=0, mix=0, critical=0, extraGold=0;
};
void sample(Results& out,int seed,int captain,bool tide,bool maxed,bool spend,int length,int style=-1) {
    Game g;
    if(tide)g.meta.voyages=g.meta.wins=1;
    if(maxed) {
        g.meta.light=146;
        for(int n=0;n<Buildings;++n)assert(g.meta.buy(n) && g.meta.buy(n));
    }
    auto& r=g.run;
    r.begin(979u*seed,captain,g.meta,tide,maxed?1+seed%3:NoSupply);
    int guard=0;
    while(r.stage!=End && ++guard<450) {
        switch(r.stage) {
        case Chart:
            r.enter((seed+r.day)%r.lanes());
            out.boss+=r.day+1==r.stops();
            break;
        case Fight: {
            Path p;
            if(style<0)assert(r.hint(p,length));
            else {
                const auto list=r.plans(length);
                assert(list.count>0);
                out.choices+=list.count>1;
                int which=0;
                for(int i=1;i<list.count;++i)if(list.move[i].style==style)which=i;
                out.swaps+=which!=0;
                p=list.move[which].path;
                const bool emergency=style==Plans::Styles && r.preview(p).hurt>=r.hp;
                const bool sinking=style==Plans::Styles+1 && !list.move[which].hull;
                if(r.shuffle && (emergency || sinking)) {
                    assert(r.mix() && r.hint(p,length));
                    ++out.mix;
                }
            }
            Forecast f;
            assert(r.resolve(p,g.meta,f));
            out.critical+=!f.instant && f.hull<=8;out.extraGold+=f.coinDelta;
            break;
        }
        case Trade:
            if(spend) {
                int cash=r.gold;
                if(r.hp+r.repairAmount()<=r.maxhp)r.purchase(3);
                for(int slot:{1,0,2})r.purchase(slot);
                out.paid+=cash-r.gold;
            }
            assert(r.pick(0,g.meta));
            break;
        case Camp:
            ++out.ports[r.sector()];
            if(spend)for(int slot:{2,1,0})r.purchase(slot);
            out.paid+=r.spent;
            assert(r.relax(r.hp+8<=r.maxhp?Repairs:Improve,Shot));
            assert(r.sail(g.meta));
            break;
        default:
            if(!r.pick(seed%3,g.meta) && !r.pick(1,g.meta))assert(r.pick(2,g.meta));
            break;
        }
    }
    assert(r.stage==End && check(g) && r.converted==r.gold/10 && r.payout==g.meta.light);
    out.won+=r.win;out.turns+=r.turns;out.broken+=r.slain;
    out.gold+=r.gold;out.base+=r.payout-r.converted;out.exchange+=r.converted;
    for(int i=0;i<PerCaptain;++i)out.personal+=r.has(exclusive(captain,i));
    if(r.win)out.wonLight+=r.converted;
    else out.lostLight+=r.converted;
}
double avg(int n,int d) {return d?double(n)/d:0;}
}
int main(int argc,char** argv) {
    int count=argc>1?std::atoi(argv[1]):300;
    int length=argc>2?std::atoi(argv[2]):10;
    if(count<1 || count>10000 || length<3 || length>10)return 1;
    if(argc>3 && std::atoi(argv[3])) {
        std::puts("hard,captain,style,length,runs,wins,port1,port2,final,turns,options,switches,shuffles,low,turn_gold,unspent");
        // 0 original. 1..4 choose that type if offered. 5 original plus
        // one shuffle at hurt >= current HP. 6 checks actual sinking instead,
        // accounting for repair, insurance and rescue before shuffling.
        for(int hard=0;hard<=1;++hard)for(int c=0;c<3;++c)for(int style=0;style<=Plans::Styles+1;++style) {
            Results t{};
            for(int i=1;i<=count;++i)sample(t,i,c,hard,hard,true,length,style);
            std::printf("%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n",
                hard,c,style,length,count,t.won,t.ports[0],t.ports[1],t.boss,t.turns,
                t.choices,t.swaps,t.mix,t.critical,t.extraGold,t.gold);
            std::fflush(stdout);
        }
        return 0;
    }
    std::puts("mode,captain,shop,runs,wins,port1,port2,boss,turns_per_run,crabs_per_run,gold_per_run,shop_cost_per_run,personal_per_run,light_per_run,extra_light_per_run,extra_if_won,extra_if_lost,total_light_per_run");
    for(int tide=0;tide<=1;++tide)for(int c=0;c<3;++c)for(bool spend:{true,false}) {
        Results t{};
        for(int i=1;i<=count;++i)sample(t,i,c,tide,tide,spend,length);
        std::printf("%s,%s,%s,%d,%d,%d,%d,%d,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f\n",
            tide?"涨潮满建设":"平潮零建设",captains[c].name,spend?"买":"存",count,t.won,t.ports[0],t.ports[1],t.boss,
            avg(t.turns,count),avg(t.broken,count),avg(t.gold,count),avg(t.paid,count),avg(t.personal,count),
            avg(t.base,count),avg(t.exchange,count),avg(t.wonLight,t.won),avg(t.lostLight,count-t.won),
            avg(t.base+t.exchange,count));
        std::fflush(stdout);
    }
}
