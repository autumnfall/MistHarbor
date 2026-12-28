#pragma once
// Optional whole-station accounting for the simulator. Restore and damage are
// taken from actual resolutions. Both the normal game and its save stay untouched.
namespace mh {
struct StationTrace {
    int stop=0,node=0,foe=-1,life=0,opening=0,capacity=0,coins=0,spending=0;
    int turn=0,gear=0,shot=0,ward=0,fix=0,elites=0;
    int incoming=0,block=0,buoy=0,gross=0,lost=0,saved=0,healing=0,over=0,reused=0;
    int tools=0,medic=0,scarab=0,cartographer=0,lamp=0,engineer=0,glass=0,spares=0;
    int bonus=0,last=-1,base=0,cook=0,unused=0,rested=0,repaired=0,planks=0;
    int price=0,shore=0,option=-1,rest=-1,after=-1,links=0,casts=0,crabs=0;
    static void header() {
        std::fputs("seed,hero,branch,policy,stop,node,enemy,life,entry,capacity,gold,gear,shot,ward,fix,elites,"
            "turns,incoming,blocked,buoy,gross,lost,revive,healed,overflow,reused,tools,medic,scarab,cartographer,"
            "lamp,engineer,glass,spares,last,base,cook,unused,after,planks,market,camp,shore,price,growth,"
            "option,rest,hp,maximum,purse,paid,links,casts,crabs,win,lights,bonus\n",stderr);
    }
    void begin(const Run& r) {
        *this={};
        stop=r.day+1;node=r.node();opening=r.hp;capacity=r.maxhp;
        coins=r.gold;spending=r.log.paid;turn=r.turns;
        gear=r.count();shot=r.upgrades[Shot];ward=r.upgrades[Ward];fix=r.upgrades[Fix];elites=r.elitesCleared();
        if(r.stage==Fight){foe=r.enemy;life=r.maxLife;}
    }
    void hit(int hp,const Run& r,const Forecast& f,const Report& report,int length,const Meta& m) {
        const auto& a=report.amount[Report::Heal];
        tools+=a[Report::Tools]+a[Report::Tune];medic+=a[Medic];scarab+=a[Scarab];
        cartographer+=a[Cartographer];lamp+=a[Lamp];engineer+=a[Engineer];
        glass+=a[Hourglass];spares+=a[Report::Refit];
        healing+=f.heal;over+=f.overflow;reused+=f.convertedShield;
        assert(healing+over==tools+medic+scarab+cartographer+lamp+engineer+glass+spares);
        if(f.instant){assert(r.hp==hp+f.heal);return;}
        links+=length;casts+=f.cost!=0;crabs+=f.kills;
        incoming+=f.incoming;block+=f.blocked;buoy+=f.buoy;gross+=f.hurt;
        const int loss=lo(f.hurt,hp+f.heal);
        lost+=loss;
        if(f.insured || f.rescued)saved+=f.hull;
        assert(hp+f.heal-loss+((f.insured || f.rescued)?f.hull:0)==f.hull);
        if(r.stage!=Fight) {
            last=f.hull;after=r.hp;
            if(r.hp)bonus=r.collectionBonus(m);
            const int potential=r.hp && !r.challenge(Shortage)?2:0;
            base=lo(potential,after-last);
            cook=after-last-base;
            unused=potential+5*(r.hp && r.has(Cook))-base-cook;
            assert(base>=0 && cook>=0 && unused>=0);
        }
    }
    void event(int choice,int hp,int cap,const Run& r){
        option=choice;
        const int d=r.hp-hp-(r.maxhp-cap);
        if(d<0)price-=d;
        else shore+=d;
    }
    void write(int seed,int who,int mode,int policy,const Run& r) const {
        if(!stop)return;
        assert((last>=0)==battleNode(node) && (after>=0)==battleNode(node));
        const int growth=r.maxhp-capacity;
        const int balance=opening-lost+saved+healing+base+cook;
        assert(!battleNode(node) || balance==after);
        assert(r.hp==balance+growth+repaired+planks+rested+shore-price);
        assert(incoming==block+buoy+gross && lost<=gross && reused<=over);
        std::fprintf(stderr,"%d",seed);
        for(int v:{who,mode,policy,stop,node,foe,life,opening,capacity,coins,gear,shot,ward,fix,elites,
            r.turns-turn,incoming,block,buoy,gross,lost,saved,healing,over,reused,tools,medic,scarab,
            cartographer,lamp,engineer,glass,spares,last,base,cook,unused,after,planks,repaired,rested,
            shore,price,growth,option,rest,r.hp,r.maxhp,r.gold,r.log.paid-spending,links,casts,crabs,
            r.win,r.stage==End?r.payout:0,bonus})std::fprintf(stderr,",%d",v);
        std::fputc('\n',stderr);
    }
};
} // namespace mh
