#include "files.hpp"
#include "contracts.hpp"
#include "gate_fixture.hpp"
#include "links_fixture.hpp"
#include "folio_fixture.hpp"
#include "task_fixture.hpp"
#include "career_fixture.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <unistd.h>
using namespace mh;

// A synthetic late-game board exercised by real gestures on both targets.
static Game deepBoard(int step) {
    Game g;
    auto& r=g.run;
    for(unsigned seed=1;seed<10000;++seed) {
        r.begin(seed,Gunner,g.meta,Calm,NoSupply,ManaRules|LinkRules);
        int matched=0;
        for(int k=0;k<3;++k) {
            int id=r.reserveItem(k);
            matched+=id==FoldMap || id==Calibrator || id==Keeper;
        }
        if(matched==3)break;
    }
    r.day=2*Leg;r.enter(0);assert(r.stage==Fight);
    for(int i=0;i<3;++i) {
        int id=r.reserveItem(i);
        r.rememberCard(id);r.add(id);
    }
    assert(r.has(Calibrator) && r.has(FoldMap) && r.has(Keeper));
    r.enemy=0;r.life=r.maxLife=108;
    r.hp=22;r.triggers=ReefRules|ShellStored;
    for(int i=0;i<Cells;++i)r.board[i]={Piece((i*7+i/N*2)%4),0};
    for(int i:{0,1,3,5})r.board[i]={Shot,0};
    r.board[2]={Coin,0};r.board[4]={Ward,0};
    if(step) {
        Path p;Forecast f;
        for(int i:{3,1,0,5})assert(r.push(p,i)==None);
        assert(r.resolve(p,g.meta,f) && f.hit==22 && f.kinds[Shot]==5 && f.folded && f.converted==2 && f.shell);
        assert(r.turns==1 && !r.readyShot() && !r.loaded());
    }
    return g;
}
// Last optional elite before the Night Tide. A short volley hits the
// escort, while crab -> shields also dispels the ghost ship's fog.
Game alertBoard(bool finish) {
    Game g;
    g.meta.wins=g.meta.voyages=1;g.meta.flags=8;g.meta.level[0]=2;
    auto& r=g.run;
    for(unsigned seed=1;seed<100;++seed) {
        r.begin(seed,Gunner,g.meta,BlackTide,NoSupply,ManaRules|LinkRules);
        for(int j=2*Leg;j<Stops-1;++j)for(int side=0;side<Lanes;++side)
            if(r.route[j][side]==Elite)r.choice[j]=side;
        r.day=Stops-2;
        if(r.lineup[r.day][r.choice[r.day]]==GhostShip)break;
    }
    for(int item:{Keg,Grapnel,Sharpshooter,Harpooner,Chainshot,Sailcloth,Scarab,Tinkerer,Anchor,Figurehead})r.add(item);
    r.enter(r.choice[r.day]);
    assert(r.alertArmor()==20 && r.enemy==GhostShip);
    for(int i=0;i<Cells;++i)r.board[i]={Piece((i*7+i/N*2)%4),0};
    for(int i:{18,12,6,7})r.board[i]={Shot,0};
    r.board[8]={Crab,8};
    for(int i:{14,20,26})r.board[i]={Ward,0};
    Path p;
    for(int i:{18,12,6,7})assert(r.push(p,i)==None);
    auto stopped=r.preview(p);
    assert(stopped.valid() && stopped.absorbed && !stopped.hit);
    if(finish) {
        for(int i:{8,14,20,26})assert(r.push(p,i)==None);
        Forecast f;
        assert(r.resolve(p,g.meta,f) && f.bypassed==20 && f.unload && f.hit>0 && r.stage==Fight && r.hp>0);
    }
    return g;
}
static Game sampleLog() {
    // A synthetic profile for the same X/CSV, purchase and restart gestures
    // across the web and ARM. No player's checkpoints are part of the tests.
    Game g;
    auto& m=g.meta;
    m.wins=m.voyages=1;m.station=2;m.flags=1;m.light=50;
    auto& r=g.run;
    auto hit=[&](Piece type){
        Path p;Forecast f;
        for(int i=0;i<3;++i){r.board[i]={type,0};assert(r.push(p,i)==None);}
        assert(r.resolve(p,m,f));
    };
    r.begin(431,Gunner,m,High,FreshDeck,CurrentRules,Headwind);
    r.day=Stops-1;r.enter(0);r.life=1;
    r.add(Bounty);r.add(Echo);r.add(CrabTip);hit(Shot);
    assert(r.win && m.seals[1]);
    r.begin(432,Warden,m,BlackTide,AdvancePay,CurrentRules,Shortage);
    r.enter(0);r.hp=1;hit(Coin);
    assert(r.stage==End && !r.hp);
    r.begin(433,Gunner,m,Calm,RepairKit);
    r.finish(m,false);
    assert(m.recorded()==3 && m.log[0].outcome==Retreated && check(g));
    return g;
}
int main(int argc,char** argv) {
    if(argc==2 && !std::strcmp(argv[1],"--career")) {
        auto g=careerExample();
        unsigned char bytes[SaveSize];
        assert(encode(g,bytes,sizeof bytes) && bytes[4]==13);
        assert(std::fwrite(bytes,1,sizeof bytes,stdout)==sizeof bytes);
        return 0;
    }
    if(argc==3 && !std::strcmp(argv[1],"--csv")) {
        std::ifstream input(argv[2],std::ios::binary);
        char bytes[SaveSize+1],buf[CsvCapacity];
        Game g;
        input.read(bytes,sizeof bytes);
        if(input.gcount()!=SaveSize || !decode(g,bytes,SaveSize))return 2;
        const int n=g.csv(buf,CsvCapacity);
        if(!n)return 3;
        return std::fwrite(buf,1,n,stdout)==size_t(n)?0:4;
    }
    if(argc==2) {
        auto is=[&](const char* v){return !std::strcmp(argv[1],v);};
        if(is("--mission") || is("--mission-shot") || is("--midcast") || is("--midcast-shot") ||
           is("--lighthouse") || is("--free") || is("--flag") || is("--cash") || is("--debit") || is("--commission") || is("--powder")) {
            Game g;
            if(is("--mission") || is("--mission-shot"))g=missionOpening(ShellTask,is("--mission-shot"));
            else if(is("--midcast") || is("--midcast-shot"))g=missionOpening(SpellTask,is("--midcast-shot"));
            else if(is("--cash") || is("--debit"))g=cashPier(is("--debit"));
            else if(is("--commission")) {
                g=readyTask(ShellTask,Warden,1,High,true);
                taskEncounter(g,true);winTask(g,false);
            }else if(is("--powder")) {
                g=folioExample(2);
                assert(g.run.pick(1,g.meta));
            }else g=flagChart(is("--flag")?2:is("--free")?1:0);
            char bytes[SaveSize];assert(encode(g,bytes,sizeof bytes) && bytes[4]==13);
            assert(std::fwrite(bytes,1,sizeof bytes,stdout)==sizeof bytes);
            return 0;
        }
    }
    if(argc==2 && (!std::strcmp(argv[1],"--ambush") || !std::strcmp(argv[1],"--held") || !std::strcmp(argv[1],"--spent"))) {
        auto g=raidExample(!std::strcmp(argv[1],"--ambush")?2:!std::strcmp(argv[1],"--held")?3:4);
        char bytes[SaveSize];assert(encode(g,bytes,sizeof bytes) && bytes[4]==(g.run.artRules()?13:g.run.convoyRules()?12:g.run.taskRules()?11:10));
        assert(std::fwrite(bytes,1,sizeof bytes,stdout)==sizeof bytes);
        return 0;
    }
    if(argc==2 && (!std::strcmp(argv[1],"--folio") || !std::strcmp(argv[1],"--bound") || !std::strcmp(argv[1],"--claim"))) {
        auto g=folioExample(!std::strcmp(argv[1],"--folio")?0:!std::strcmp(argv[1],"--bound")?1:2);
        char bytes[SaveSize];assert(encode(g,bytes,sizeof bytes) && bytes[4]==(g.run.artRules()?13:g.run.convoyRules()?12:g.run.taskRules()?11:10));
        assert(std::fwrite(bytes,1,sizeof bytes,stdout)==sizeof bytes);
        return 0;
    }
    if(argc==2 && (!std::strcmp(argv[1],"--journal") || !std::strcmp(argv[1],"--refitted") ||
                   !std::strcmp(argv[1],"--logbook") || !std::strcmp(argv[1],"--voyages"))) {
        auto g=sampleLog();
        if(std::strcmp(argv[1],"--journal"))assert(g.meta.refit(1));
        if(!std::strcmp(argv[1],"--logbook") || !std::strcmp(argv[1],"--voyages")) {
            g.run.begin(434,Gunner,g.meta,High,FreshDeck,CurrentRules,TrialMask);
            g.run.enter(0);
            assert(g.run.refit && g.run.crabs()==2 && g.run.mana==1);
        }
        if(!std::strcmp(argv[1],"--voyages")) {
            char buf[CsvCapacity];
            const int length=g.csv(buf,CsvCapacity);
            assert(length && std::fwrite(buf,1,length,stdout)==size_t(length));
        }else{
            char bytes[SaveSize];assert(encode(g,bytes,sizeof bytes) && bytes[4]==(g.run.artRules()?13:g.run.convoyRules()?12:g.run.taskRules()?11:10));
            assert(std::fwrite(bytes,1,sizeof bytes,stdout)==sizeof bytes);
        }
        return 0;
    }
    if(argc==2 && (!std::strcmp(argv[1],"--anchored") || !std::strcmp(argv[1],"--secured"))) {
        const auto g=anchorExample(!std::strcmp(argv[1],"--anchored")?2:3);
        char bytes[SaveSize];
        assert(encode(g,bytes,sizeof bytes) && bytes[4]==(g.run.artRules()?13:g.run.convoyRules()?12:g.run.taskRules()?11:10));
        assert(std::fwrite(bytes,1,sizeof bytes,stdout)==sizeof bytes);
        return 0;
    }
    if(argc==2 && (!std::strcmp(argv[1],"--art-school") || !std::strcmp(argv[1],"--art-open") ||
                   !std::strcmp(argv[1],"--art-original"))) {
        Game g;
        g.meta.mastery[Warden]=2;g.meta.light=ArtPrice;
        if(std::strcmp(argv[1],"--art-school"))assert(g.meta.train(Warden,2));
        if(!std::strcmp(argv[1],"--art-original"))assert(g.meta.equip(Warden,0));
        char bytes[SaveSize];
        assert(encode(g,bytes,sizeof bytes));
        assert((bytes[4]==13)==bool(g.meta.trained));
        assert(std::fwrite(bytes,1,sizeof bytes,stdout)==sizeof bytes);
        return 0;
    }
    if(argc==2 && (!std::strcmp(argv[1],"--academy") || !std::strcmp(argv[1],"--trained"))) {
        Game g;
        g.meta.station=2;g.meta.light=100;
        g.meta.marks[LongGun]=syllabus[LongGun].marks;
        if(!std::strcmp(argv[1],"--trained"))assert(g.meta.study(LongGun));
        char bytes[SaveSize];
        assert(encode(g,bytes,sizeof bytes) && bytes[4]==7);
        assert(std::fwrite(bytes,1,sizeof bytes,stdout)==sizeof bytes);
        return 0;
    }
    if(argc==2 && (!std::strcmp(argv[1],"--rising") || !std::strcmp(argv[1],"--rising-hit") ||
                   !std::strcmp(argv[1],"--high-resume"))) {
        Game g;
        auto& r=g.run;
        unsigned char bytes[SaveSize];
        const bool legacy=!std::strcmp(argv[1],"--high-resume");
        if(legacy) {
            std::ifstream file("tests/fixtures/v6-high-gate.bin",std::ios::binary);
            assert(file.read(reinterpret_cast<char*>(bytes),sizeof bytes));
            assert(decode(g,bytes,sizeof bytes) && !r.risingTide() && r.damage()==30);
        }else {
            g.meta.wins=g.meta.voyages=1;g.meta.flags=1;g.meta.level[0]=2;
            for(int seed=1;seed<1000;++seed) {
                r.begin(10663u*seed,Gunner,g.meta,High,NoSupply,ManaRules|LinkRules);
                r.day=Stops-2;
                if(r.route[r.day][0]==Elite && r.lineup[r.day][0]==GhostShip)break;
            }
            for(int d=2*Leg;d<r.day;++d)for(int lane=0;lane<Lanes;++lane)
                if(r.route[d][lane]==Elite)r.choice[d]=lane;
            for(int id:{Keg,Scarab,Anchor,Net,Cook,Medic,CrabTip,Burst,Figurehead})r.add(id);
            assert(r.node()==Elite && r.elitesCleared()==4 && r.reinforcement().life==96);
            if(!std::strcmp(argv[1],"--rising-hit")) {
                r.enter(0);
                assert(r.risingTide() && r.enemy==GhostShip && !r.alertArmor());
            }
        }
        if(r.stage==Fight) {
            Path p;Forecast f;
            assert(r.hint(p) && r.resolve(p,g.meta,f) && r.hp>0);
            assert(r.stage==Fight && r.risingTide()!=legacy);
        }
        assert(encode(g,bytes,sizeof bytes) && bytes[4]==6);
        assert(std::fwrite(bytes,1,sizeof bytes,stdout)==sizeof bytes);
        return 0;
    }
    if(argc==2 && (!std::strcmp(argv[1],"--mana") || !std::strcmp(argv[1],"--cast") || !std::strcmp(argv[1],"--bank"))) {
        Game g;
        auto& r=g.run;
        r.begin(4321u,Corsair,g.meta,Calm,NoSupply,ManaRules|LinkRules);
        r.enter(0);r.life=r.maxLife=90;r.mana=5;
        r.add(Invoice);
        for(int j=0;j<4;++j)r.board[j]={Coin,0};
        if(std::strcmp(argv[1],"--mana")) {
            Path p;Forecast f;p.cast=!std::strcmp(argv[1],"--cast");
            for(int j=0;j<3;++j)assert(r.push(p,j)==None);
            assert(r.resolve(p,g.meta,f) && r.stage==Fight && r.gold==4);
            assert(f.cost==(p.cast?6:0) && f.refund==(p.cast?2:0));
            assert(r.mana==(p.cast?4:8) && bool(r.magic&PrizeShot)==p.cast);
        }
        char bytes[SaveSize];
        assert(encode(g,bytes,sizeof bytes) && bytes[4]==6);
        assert(std::fwrite(bytes,1,sizeof bytes,stdout)==sizeof bytes);
        return 0;
    }
    constexpr const char* links[]={"--boarding","--landed","--newdeck","--olddeck","--seek","--sought"};
    if(argc==2)for(int phase=0;phase<6;++phase)if(!std::strcmp(argv[1],links[phase])) {
        auto g=linksExample(phase);
        char bytes[SaveSize];
        assert(encode(g,bytes,sizeof bytes) && bytes[4]==6);
        assert(std::fwrite(bytes,1,sizeof bytes,stdout)==sizeof bytes);
        return 0;
    }
    constexpr const char* phases[]={"--pursuit","--gate","--slam","--parry"};
    if(argc==2)for(int phase=0;phase<4;++phase)if(!std::strcmp(argv[1],phases[phase])) {
        auto g=gateExample(phase);
        char bytes[SaveSize];
        assert(encode(g,bytes,sizeof bytes) && std::fwrite(bytes,1,sizeof bytes,stdout)==sizeof bytes);
        return 0;
    }
    if(argc==2 && (!std::strcmp(argv[1],"--alert") || !std::strcmp(argv[1],"--flank"))) {
        auto g=alertBoard(!std::strcmp(argv[1],"--flank"));
        char bytes[SaveSize];
        assert(encode(g,bytes,sizeof bytes) && bytes[4]==6);
        assert(std::fwrite(bytes,1,sizeof bytes,stdout)==sizeof bytes);
        return 0;
    }
    if(argc==2 && (!std::strcmp(argv[1],"--deep") || !std::strcmp(argv[1],"--folded"))) {
        auto g=deepBoard(!std::strcmp(argv[1],"--folded"));
        char bytes[SaveSize];
        assert(encode(g,bytes,sizeof bytes) && bytes[4]==6);
        assert(std::fwrite(bytes,1,sizeof bytes,stdout)==sizeof bytes);
        return 0;
    }
    if(argc==2 && (!std::strcmp(argv[1],"--contract") || !std::strcmp(argv[1],"--signed"))) {
        Game g=contractPrize();
        if(!std::strcmp(argv[1],"--signed"))assert(g.run.acceptContract(1,g.meta));
        char bytes[SaveSize];
        assert(encode(g,bytes,sizeof bytes) && std::fwrite(bytes,1,sizeof bytes,stdout)==sizeof bytes);
        return 0;
    }
    if(argc==2 && (!std::strcmp(argv[1],"--net") || !std::strcmp(argv[1],"--jump") ||
        !std::strcmp(argv[1],"--shelf") || !std::strcmp(argv[1],"--refresh"))) {
        Game g;
        auto& r=g.run;
        r.begin(9790u,Gunner,g.meta,Calm);
        if(!std::strcmp(argv[1],"--shelf") || !std::strcmp(argv[1],"--refresh")) {
            r.day=Leg-1;r.gold=27;r.arrive();
            if(!std::strcmp(argv[1],"--refresh"))assert(r.reroll() && !r.reroll() && r.gold==33);
        }else {
            r.enter(0);
            r.add(Net);r.add(CrabTip);r.add(SignalFlag);
            for(int i:{16,22,28})r.board[i]={Shot,0};
            if(!std::strcmp(argv[1],"--jump")) {
                Path p;Forecast f;
                for(int i:{18,12,13,14,16,22,28})assert(r.push(p,i)==None);
                assert(r.resolve(p,g.meta,f) && f.hit==21 && f.shield==3 && r.stage==Prize);
            }
        }
        char bytes[SaveSize];
        assert(encode(g,bytes,sizeof bytes) && std::fwrite(bytes,1,sizeof bytes,stdout)==sizeof bytes);
        return 0;
    }
    const bool reference=argc==3 && !std::strcmp(argv[1],"--reference");
    if(reference || (argc==2 && !std::strncmp(argv[1],"--",2))) {
        // Reproducible checkpoints for the physical controls test on a virtual SD.
        const bool first=!std::strcmp(argv[1],"--first"),route=!std::strcmp(argv[1],"--route");
        const bool dark=!std::strcmp(argv[1],"--dark"),eclipse=!std::strcmp(argv[1],"--eclipse");
        assert(reference || first || route || dark || eclipse || !std::strcmp(argv[1],"--end"));
        Game g;
        auto& r=g.run;
        if(dark || eclipse) {
            prepareDrill(g,Gunner,5,BlackTide,0);
            g.meta.flags=9;g.meta.wins=g.meta.voyages=2;
        }else r.begin(979u*(reference?std::atoi(argv[2]):50),Gunner,g.meta,0);
        int freeMoves=0;
        // Generate button and stylus inputs from a deterministic desktop run.
        // sim starts on Home, so one A resumes the untouched first chart.
        if(route)std::puts("chart=A...\nfirstlook=Y...\nsideview=D...\nreturnchart=UB...");
        std::string input;
        for(int i=0;!first && !dark && i<400 && r.stage!=End;++i) {
            const int day=r.day;
            if(r.stage==Chart) {
                if(route && (day==3 || day==20)) {
                    std::printf("ahead%d=%sY...\n",day+1,input.c_str());
                    input.clear();
                }
                r.enter(0);input+="A";
                if(route && r.stage==Fight && r.enemy>=Puffer) {
                    std::printf("rival%d-%d=%s..\n",r.enemy,day+1,input.c_str());
                    input.clear();
                }
                if(route && r.atGate()) {
                    std::printf("boss%d=%s..\n",day+1,input.c_str());
                    input.clear();
                }
            }else if(r.stage==Fight) {
                Path path;
                Forecast f;
                const int turns=r.turns;
                assert(r.hint(path) && r.resolve(path,g.meta,f));
                if(r.turns==turns)++freeMoves;
                input+="X";
                if(route && r.day==Stops-1 && r.round==3) {
                    std::printf("interrupt=%s..\n",input.c_str());
                    input.clear();
                }
                if(route && r.day==2*Leg-1 && r.round==2) {
                    std::printf("parry=%s..\n",input.c_str());
                    input.clear();
                }
                input+="A";
                if(route && r.day==Stops-1 && r.round==2 && r.stage==Fight) {
                    std::printf("wave=%s..............\n",input.c_str());
                    input.clear();
                }
                if(route && r.day==2*Leg-1 && r.round==2 && r.stage==Fight) {
                    std::printf("review=%s.SX..\nnextreview=R..\nreviewback=BB..\n",input.c_str());
                    input.clear();
                }
                if(route && r.day==2*Leg-1 && r.round==1) {
                    std::printf("slam=%s..............\n",input.c_str());
                    input.clear();
                }
            }else if(r.stage==Camp) {
                // Let the rest menu finish loading before the first stylus press on Old 3DS.
                const bool purchased=r.purchase(0);assert(reference || purchased);input+="A.Y..";
                int n=r.canRest(Repairs)?Repairs:Provisions;
                assert(r.relax(n) && r.sail(g.meta));
                input+=n==Repairs?"@148,34.-":"@148,163.-";
                input+="..@278,216.-";
            }else if(r.stage==Trade) {
                if(route && day>=2*Leg){std::printf("shop%d=%s..\n",day+1,input.c_str());input.clear();}
                r.purchase(1);r.purchase(3);
                assert(r.pick(0,g.meta));
                input+="@150,96.-@42,216.-B";
            }else if(r.stage==Prize) {
                // Give the simulator time to finish syncing the winning stroke to SD
                // before a second A confirms the prize on the new screen.
                assert(r.pick(0,g.meta));input+=".A";
            }else if(r.pick(1,g.meta))input+="@150,96.-";
            else {assert(r.pick(2,g.meta));input+="@150,163.-";}
            if(route && (day!=r.day || r.stage==End || r.stage==Camp)) {
                const char* label=r.stage==End?"finish":r.stage==Camp?"port":"stop";
                std::printf("%s%d=%s..\n",label,day+1,input.c_str());
                input.clear();
            }
        }
        if(reference){
            assert(r.stage==End && check(g));
            std::printf("[%d,%d,%d,%d,%d,%d,%d,%d] seals=%d\n",std::atoi(argv[2]),r.day+1,r.turns,g.meta.light,
                r.win,r.hp,r.gold,freeMoves,bitCount(g.meta.mastered()));
            return 0;
        }
        if(eclipse)std::fprintf(stderr,"Black Tide %s, %d payout, %d gold, %d HP, %d medals\n",input.c_str(),r.payout,r.gold,r.hp,g.meta.badgeCount());
        if(!first && !dark)assert(r.stage==End && r.win && r.day==Stops-1);
        if(route)return 0;
        char bytes[SaveSize];
        assert(encode(g,bytes,sizeof bytes));
        assert(std::fwrite(bytes,1,sizeof bytes,stdout)==sizeof bytes);
        return 0;
    }
    if(argc>1) {
        // Verify a save produced by another architecture with the desktop codec.
        char data[SaveSize+1];
        std::ifstream input(argv[1],std::ios::binary);
        input.read(data,sizeof data);
        Game g;
        assert(input.gcount()==SaveSize && decode(g,data,SaveSize));
        const auto& r=g.run;
        std::printf("PASS v%d stage=%d day=%d hp=%d gold=%d turns=%d items=%d\n",
            int(data[4]),r.stage,r.day,r.hp,r.gold,r.turns,r.count());
        if(argc>2)assert(r.stage==std::atoi(argv[2]));
        if(argc>3)assert(r.day==std::atoi(argv[3]));
        if(argc>4)assert(r.rest==std::atoi(argv[4]));
        if(argc>5)assert(r.spent==std::atoi(argv[5]));
        if(argc>6)assert(g.meta.light==std::atoi(argv[6]));
        if(argc>7)assert(r.segmentBonus(Ward)==std::atoi(argv[7]));
        if(argc>8) {
            Path shields;
            for(int n:{0,1,8})assert(r.board[n].type==Ward && r.push(shields,n)==None);
            auto f=r.preview(shields);
            assert(f.valid() && f.shield==std::atoi(argv[8]));
            std::printf("PASS physical save, shield %d per tile, +%d per segment, %d for three\n",
                        r.stats().ward,r.segmentBonus(Ward),f.shield);
        }
        return 0;
    }
    char path[]="build/save_test_XXXXXX";
    assert(mkdtemp(path));
    namespace fs=std::filesystem;
    const auto dir=fs::path(path);
    auto main=dir/"voyage.sav",old=dir/"voyage.prev",tmp=dir/"voyage.tmp";
    Files files(main.c_str(),old.c_str(),tmp.c_str());
    App app;
    assert(files.restore(app)==Files::Status::Fresh);
    app.key(Key::A);app.key(Key::Start);app.key(Key::A);
    assert(app.fighting() && app.dirty && files.flush(app));
    auto first=app.game;
    assert(!app.dirty && !app.saveError && fs::file_size(main)==SaveSize);
    app.key(Key::X);app.key(Key::A);
    assert(app.dirty && files.flush(app));
    assert(fs::file_size(old)==SaveSize && fs::file_size(main)==SaveSize);
    App next;
    assert(files.restore(next)==Files::Status::Current && !std::memcmp(&next.game,&app.game,sizeof(Game)));
    fs::resize_file(main,19);
    assert(files.restore(next)==Files::Status::Backup && !std::memcmp(&next.game,&first,sizeof(Game)));
    next.key(Key::A);next.key(Key::Y);
    assert(next.dirty && files.flush(next));
    assert(files.restore(app)==Files::Status::Current && !std::memcmp(&next.game,&app.game,sizeof(Game)));
    // Failure before promotion must leave a readable checkpoint, and retry must succeed.
    fs::create_directory(tmp);
    next.key(Key::X);next.key(Key::A);
    assert(next.dirty && !files.flush(next) && next.dirty && next.saveError);
    assert(files.restore(app)==Files::Status::Current);
    fs::remove(tmp);
    assert(files.flush(next) && !next.dirty && !next.saveError);
    std::ofstream(main,std::ios::app).put('x');
    assert(files.restore(app)==Files::Status::Backup);
    fs::rename(old,tmp);
    assert(files.restore(app)==Files::Status::Backup);
    // Restore from the only good checkpoint, then check the new .prev.
    auto lone=app.game;
    app.game.meta.light+=11;app.dirty=true;
    assert(files.flush(app));
    fs::resize_file(main,0);
    assert(files.restore(app)==Files::Status::Backup && !std::memcmp(&app.game,&lone,sizeof lone));
    fs::rename(old,tmp);
    fs::resize_file(tmp,0);
    assert(files.restore(app)==Files::Status::Damaged);
    fs::remove(main);fs::remove(tmp);
    auto input=dir/"import.sav",saved=dir/"export.sav",savedPrev=dir/"export.prev",savedTmp=dir/"export.tmp";
    auto before=dir/"before.sav",beforePrev=dir/"before.prev",beforeTmp=dir/"before.tmp";
    Files exported(saved.c_str(),savedPrev.c_str(),savedTmp.c_str());
    Files recovery(before.c_str(),beforePrev.c_str(),beforeTmp.c_str());
    const auto table=dir/"voyages.csv",oldTable=dir/"voyages.prev.csv",tempTable=dir/"voyages.tmp";
    Files sheet(table.c_str(),oldTable.c_str(),tempTable.c_str());
    auto writeReport=[&] {
        auto original=app.game;
        app.transfer=Transfer::Csv;
        files.transfer(app,input.c_str(),exported,recovery,&sheet);
        assert(app.transfer==Transfer::None && !std::memcmp(&app.game,&original,sizeof original));
    };
    char expected[CsvCapacity];
    int length=app.game.csv(expected,CsvCapacity);
    assert(length>0);
    writeReport();
    assert(fs::file_size(table)==size_t(length));
    std::string text(size_t(length),' ');
    assert(std::ifstream(table,std::ios::binary).read(text.data(),length));
    assert(!std::memcmp(text.data(),expected,length));
    writeReport();
    assert(fs::file_size(oldTable)==size_t(length));
    fs::create_directory(tempTable);
    writeReport();
    assert(fs::file_size(table)==size_t(length) && fs::file_size(oldTable)==size_t(length));
    fs::remove(tempTable);fs::remove(table);fs::remove(oldTable);
    std::puts("PASS SD CSV byte verification, previous table rotation and full card recovery");
    auto transfer=[&](Transfer t) {
        app.transfer=t;
        files.transfer(app,input.c_str(),exported,recovery);
        assert(app.transfer==Transfer::None);
    };
    app.dirty=true;
    assert(files.flush(app));
    app.sdCard=true;
    app.page=Page::Archive;
    transfer(Transfer::Import);transfer(Transfer::Undo);
    assert(app.page==Page::Archive);
    transfer(Transfer::Export);transfer(Transfer::Export);
    assert(fs::file_size(saved)==SaveSize && fs::file_size(savedPrev)==SaveSize);
    fs::copy_file(saved,input);
    std::ofstream(input,std::ios::app).put('x');
    transfer(Transfer::Import);
    assert(app.page==Page::Archive);
    fs::copy_file("tests/fixtures/v2-camp.bin",input,fs::copy_options::overwrite_existing);
    transfer(Transfer::Import);
    assert(app.page==Page::ConfirmImport && app.incoming.run.stage==Camp);
    for(auto block:{beforeTmp,tmp}) {
        fs::create_directory(block);
        transfer(Transfer::Apply);
        assert(app.page==Page::ConfirmImport && !fs::exists(before));
        assert(files.restore(next)==Files::Status::Current && !std::memcmp(&next.game,&lone,sizeof lone));
        fs::remove(block);
    }
    transfer(Transfer::Apply);
    assert(app.page==Page::Home && !app.dirty && app.game.run.stage==Camp);
    assert(files.restore(next)==Files::Status::Current && next.game.run.stage==Camp);
    app.game.meta.light+=7;app.dirty=true;
    assert(files.flush(app));
    app.page=Page::Archive;
    transfer(Transfer::Undo);
    assert(app.page==Page::ConfirmImport && !std::memcmp(&app.incoming,&lone,sizeof lone));
    fs::create_directory(tmp);
    transfer(Transfer::Apply);
    assert(app.page==Page::ConfirmImport && recovery.restore(next)==Files::Status::Current);
    assert(!std::memcmp(&next.game,&lone,sizeof lone));
    fs::remove(tmp);
    transfer(Transfer::Apply);
    assert(files.restore(next)==Files::Status::Current && !std::memcmp(&next.game,&lone,sizeof lone));
    assert(recovery.restore(next)==Files::Status::Current && next.game.run.stage==Camp);
    for(auto p:{main,old,tmp,input,saved,savedPrev,savedTmp,before,beforePrev,beforeTmp})fs::remove(p);
    fs::remove(dir);
    std::puts("PASS SD export, oversized import, recovery after writes, blocked undo and blocked main");
    std::puts("PASS native file save, interrupted promotion, previous save, truncation, extra byte and retry");
}
