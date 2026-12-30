// Create the optional demonstration CSV with real decisions, anonymous
// fixed starts and the same rule implementation as the offline game.
#include "harbor.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
using namespace mh;

int main(int argc,char** argv) {
    if(argc==2 && !std::strcmp(argv[1],"--arts")) {
        for(int i=0;i<3;++i)for(int slot=0;slot<SpellForms;++slot)
            std::printf("%d\t%d\t%s\n",i,slot,ability(i,slot).name);
        return 0;
    }
    if(argc==2 && !std::strcmp(argv[1],"--night")) {
        // CSV-only reports must also work without WebAssembly. Use the live
        // encounter rules to emit the historical lookup at build time.
        std::printf("%d\t%d\t%d\n",GatePowder,GateShield,Carapace);
        for(int version=57;version<=ArtEdition;++version)for(int tide=High;tide<=BlackTide;++tide) {
            Run r{};
            r.magic=version==57?HeirloomProfile:version==58?TaskProfile:version==59?ConvoyProfile:CurrentRules;
            r.enemy=10;r.day=Stops-1;r.round=1;r.hard=tide;
            for(int n=0;n<=5;++n) {
                if(n)r.route[2*Leg+n-1][0]=Elite;
                assert(r.elitesCleared()==n && r.raid()>0);
                std::printf("%s\t%s\t%d\t%d\t%d\t%d\t%d\n",
                            editionName(version),tides[tide],n,r.raid(),r.raidNeed(),r.raidCost(),r.escortArmor());
            }
        }
        return 0;
    }
    if(argc==2 && !std::strcmp(argv[1],"--missions")) {
        std::printf("%d\t%d\t%s\t%s\n",BannerPrice,TaskPay,perks[Insurance].name,perks[Ledger].name);
        for(const auto& task:missions)
            std::printf("%s\t%d\t%s\t%s\t%s\t%s\n",task.title,task.required,task.flag,task.honor[0],task.honor[1],task.honor[2]);
        return 0;
    }
    if(argc==2 && !std::strcmp(argv[1],"--relics")) {
        std::printf("%d\t%d\n",BindPrice,SetReward);
        for(int i=0;i<RelicCount;++i) {
            const int id=i+CommonCount;
            std::printf("%s\t%d\t%s\t%d\n",perks[id].name,i/PerCaptain,branchName(id),perks[id].tier);
        }
        return 0;
    }
    Game g;
    auto& m=g.meta;
    auto& r=g.run;
    m.light=500+6*ArtPrice;
    m.wins=m.voyages=2;
    m.flags=9;
    for(int j=0;j<Buildings;++j)for(int i=0;i<2;++i)assert(m.buy(j));
    for(int i=0;i<3;++i) {
        int id=classId(i,i);
        m.marks[id]=syllabus[id].marks;
        assert(m.study(id));
        for(int slot=1;slot<SpellForms;++slot)assert(m.train(i,slot));
    }
    for(int j=0;j<=LogLimit;++j){
        int tide=j==6?Calm:j%3;
        int captain=(j/3+j)%3;
        const int slot=j/3%SpellForms;
        if(m.forms[captain]!=slot)assert(m.equip(captain,slot));
        r.begin(31459u*(7+j),captain,m,tide,1+(j*2)%3,CurrentRules,j>2?trialBit(j%3):0);
        int step=0;
        while(r.stage!=End) {
            assert(++step<350 && check(g));
            if(j==LogLimit && r.day>=2 && r.stage==Fight)break;
            if(j==3 && r.day>=3){r.finish(m,false);break;}
            if(r.stage==Chart) {
                if(r.canSign()) {
                    const int task=SwiftTask+(j/3)%3;
                    const bool flag=m.sealsFor(captain,task) && m.light>=BannerPrice && j%2==0;
                    assert(r.enlist(m,task,flag));
                }
                int lane=0;
                for(int k=0;k<r.lanes();++k)if(r.route[r.day][k]==Elite && r.elitesCleared()<3)lane=k;
                r.enter(lane);
            }else if(r.stage==Fight) {
                Path path;Forecast f;
                assert(r.hint(path) && r.resolve(path,m,f));
            }else if(r.stage==Camp) {
                r.purchase(0);
                assert(r.relax(r.canRest(Repairs)?Repairs:Provisions) && r.sail(m));
            }else if(r.stage==Trade) {
                r.purchase(1);assert(r.pick(0,m));
            }else if(!r.pick(0,m) && !r.pick(1,m))assert(r.pick(2,m));
        }
    }
    char csv[CsvCapacity];
    int n=g.csv(csv,CsvCapacity);
    assert(g.entries()==LogLimit+1 && n && std::fwrite(csv,1,n,stdout)==size_t(n));
}
