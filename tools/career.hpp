#pragma once
#include "harbor.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>

// Longitudinal balance study. Every account starts from a synthetic state.
// The simulator cold-loads its own previous save before the next departure.
namespace mh {
struct Career {
    Game game{};
    CareerStats played{};
    int pack=0;
    unsigned orders=0;
    enum Pathway { CalmOnly, Climb, Tour };
    int startLight=0,rank=0,previous=0,mastered=0,marks=0;
    // Disabled for historical cohorts. No honor is granted in advance.
    enum Jobs { Skip, Free, Spare, Always };
    int policy=Skip,orderRotation=0;
    unsigned initialHonors=0;
    static constexpr int Reserve=90;
    static int titles(unsigned honors) {
        int n=0;
        for(int i=0;i<9;++i)n+=((honors>>(3*i))&7u)==7;
        return n;
    }
    void commission() {
        auto& r=game.run;
        auto& m=game.meta;
        if(policy==Skip || !r.canSign())return;
        // Take a missing seal for this sea first. Rotate priorities for
        // each captain independently of unseen offers, charts and results.
        const int sea=r.sector(),first=(orderRotation+sea)%3;
        int id=1+first;
        for(int j=0;j<3;++j){
            const int candidate=1+(first+j)%3;
            if(!(m.honors&honorBit(r.captain,candidate,sea))){id=candidate;break;}
        }
        const int reserve=policy==Spare?Reserve:0;
        const bool buy=policy!=Free && m.sealsFor(r.captain,id) && m.light>=reserve+BannerPrice;
        const unsigned rng=r.rng;
        assert(r.enlist(m,id,buy) && r.rng==rng && check(game));
        assert(!buy || m.light>=reserve);
    }
    static int levels(const Meta& m) {
        int sum=0;
        for(int i=0;i<Buildings;++i)sum+=m.rank(i);
        return sum;
    }
    static int lights(const Meta& m) {
        int sum=0;
        for(unsigned seals:m.relicWins)sum+=bitCount(seals);
        return sum;
    }
    void veteran() {
        auto& m=game.meta;
        m.light=500;
        for(int p=0;p<Buildings;++p)for(int j=0;j<2;++j)assert(m.buy(p));
        m.light=0;m.voyages=m.wins=2;m.flags=9;
    }
    static void header(bool jobs) {
        std::printf("%s%s\n","id,step,seed,captain,branch,tide,trial,rank,pack,course,stop,win,turns,hp,gold,"
            "start,rerolls,earned,conversion,bonus,spent,balance,level,lessons,plans,seals,ready,bound,sets,"
            "badges,visits,recorded,newSeals,newBindings",jobs?",task1,task2,task3,flagCost,taskPay,honors,titles,newHonors,mask,prize,coverageDrops,fleetDrops":"");
    }
    int prepare(int id,int step,Pathway path,int who,int branch,bool legacy) {
        const auto& m=game.meta;
        startLight=m.light;rank=levels(m);previous=bitCount(m.heirlooms);
        initialHonors=m.honors;orderRotation=id/6+step/3;
        mastered=bitCount(m.mastered());marks=lights(m);
        int tide=path==CalmOnly?Calm:m.lastTide();
        orders=0;
        if(path==Tour && m.wins) {
            tide=lo(m.lastTide(),(step/2+id/6)%3);
            if(step%2)orders=trialBit((step/4+id)%3);
        }
        // Carry a known relic of the chosen branch if possible. Rotate
        // priority once per pass to give all three items a chance.
        pack=0;
        if(!legacy)for(int i=0;i<3;++i){
            const int item=branchItem(who,branch,(step/6+id/6+i)%3);
            if(m.canCarry(who,item)){pack=relicPack(item);break;}
        }
        if(!pack && m.station)pack=1+(step+id)%(m.station+1);
        return tide;
    }
    void invest(int who,bool legacy) {
        auto& m=game.meta;
        // Same shopping priorities regardless of future seeds or offers.
        // Build all stations, study completed courses, buy earned refits,
        // then bind available personal relics starting with this captain.
        const int order[]={0,1,2,6,7,3+who,3+(who+1)%3,3+(who+2)%3};
        for(int n=0;n<2;++n)
            for(int i:order)if(m.rank(i)==n)m.buy(i);
        for(int i=0;i<Studies;++i)if(!m.knows(i) && m.eligible(i))assert(m.study(i));
        for(int i=0;i<TrialCount;++i)
            if(!(m.plans&trialBit(i)) && m.canRefit(i))assert(m.refit(i));
        if(!legacy)for(int i=0;i<RelicCount;++i) {
            const int id=CommonCount+(who*PerCaptain+i)%RelicCount;
            if(m.canBind(id))assert(m.bindRelic(id));
        }
    }
    void settle(int id,int step,int seed,int branch,bool legacy) {
        const auto& r=game.run;
        const auto& m=game.meta;
        assert(r.stage==End && check(game) && m.light==startLight-r.lightSpent-r.tasks.spending()+r.payout);
        const int bonus=SetReward*(bitCount(m.mastered())-mastered);
        assert(bonus>=0 && bonus<=r.payout);
        const int before=m.light;
        invest(r.captain,legacy);
        const int expense=before-m.light;
        assert(expense>=0 && check(game));
        const int values[]={id,step+1,seed,r.captain,branch,r.hard,int(orders),rank,r.supply,r.course,
            r.day+1,r.win,r.turns,r.hp,r.gold,startLight,r.lightSpent,r.payout,r.converted,bonus,expense,m.light,
            levels(m),m.completed(),bitCount(m.plans),lights(m),bitCount(m.qualified()),bitCount(m.heirlooms),
            bitCount(m.mastered()),m.badgeCount(),m.voyages,m.recorded(),lights(m)-marks,bitCount(m.heirlooms)-previous};
        for(unsigned i=0;i<sizeof values/sizeof values[0];++i)std::printf("%s%d",i?",":"",values[i]);
        if(r.taskRules()){
            const auto& t=r.tasks;
            assert((m.honors&initialHonors)==initialHonors);
            assert(t.fresh(0)+t.fresh(1)+t.fresh(2)==bitCount(m.honors^initialHonors));
            assert(policy!=Skip || (!t.sea[0] && !t.sea[1] && !t.sea[2]));
            assert(!std::memcmp(&m.log[0].tasks,&t,sizeof t));
            std::printf(",%d,%d,%d,%d,%d,%d,%d,%d,%u,%d,%d,%d",t.sea[0],t.sea[1],t.sea[2],
                t.spending(),t.completed()*TaskPay,bitCount(m.honors),titles(m.honors),
                bitCount(m.honors^initialHonors),m.honors,t.firstPrize(),t.coverageDrops(),t.fleetDrops());
        }
        std::putchar('\n');
        unsigned char data[SaveSize],again[SaveSize];
        auto& result=played.cells[r.hard][r.captain];
        if(r.win)++result.wins;
        else if(r.hp)++result.retired;
        else ++result.sunk;
        assert(encode(game,data,SaveSize) && data[4]==(r.convoyRules() || m.keepsCareer()?12:legacy?9:r.taskRules()?11:10));
        Game copy;
        assert(decode(copy,data,SaveSize) && !std::memcmp(&copy,&game,sizeof game));
        assert(encode(copy,again,SaveSize) && !std::memcmp(data,again,SaveSize));
        const auto career=copy.meta.career();
        assert(!std::memcmp(&played,&career,sizeof played));
        game=copy;
    }
};
}
