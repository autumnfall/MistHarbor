#include "harbor.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>
using namespace mh;

static Game first(int who,uint32_t seed=20261226) {
    Game g{};
    g.run.begin(seed,who,g.meta,0);
    assert(g.run.stage==Chart);
    g.run.enter(0);
    assert(g.run.stage==Fight && g.run.life==12);
    return g;
}
static Path path(const Run& r,std::initializer_list<int> cells) {
    Path p;
    for(int i:cells)assert(r.push(p,i)==None);
    return p;
}
static void roundtrip(Game& g) {
    unsigned char b[SaveSize]{},c[SaveSize]{};
    assert(check(g) && encode(g,b,sizeof b));
    Game restored{};
    assert(decode(restored,b,sizeof b));
    assert(encode(restored,c,sizeof c) && std::memcmp(b,c,sizeof b)==0);
    b[27]^=4;
    assert(!decode(restored,b,sizeof b));
    assert(!decode(restored,c,sizeof c-1));
    g=restored;
}
static void example() {
    for(int who=0;who<3;who++) {
        Game g=first(who);
        auto& r=g.run;
        r.hp=10;
        Path p=who==Gunner ? path(r,{18,12,13,14,21,28,35})
             : who==Warden ? path(r,{18,12,13,14,15,22,23,17})
             : path(r,{18,12,13,14,8,9,10,16});
        auto q=r.preview(p);
        assert(q.valid() && q.used==6 && q.kills==1 && q.combo==1);
        if(who==Gunner)assert(q.hit==12 && !q.foe && q.hull==10 && !q.incoming);
        if(who==Warden)assert(q.incoming==8 && q.blocked==8 && q.counter==10 && q.foe==2 && q.hull==10);
        if(who==Corsair)assert(q.incoming==8 && !q.gain && q.charge==4 && q.hit==2 && q.foe==10 && q.shield==4 && q.hull==6);
        Forecast f;
        assert(r.resolve(p,g.meta,f));
        assert(r.hp==f.hull+(who==Gunner?2:0));
        assert(r.gold==f.coins+(who==Gunner?5:0));
        assert(r.stage==(who==Gunner?Prize:Fight));
        roundtrip(g);
    }
    std::puts("PASS cannon chain, ward counter, coin charge, save restore");
}
static void invalid() {
    Game g=first(Gunner);
    auto& r=g.run;
    Path p=path(r,{18,12});
    assert(r.push(p,19)==Different && p.len==2);
    assert(r.push(p,3)==TooFar);
    assert(r.push(p,13)==None && r.push(p,18)==Occupied);
    assert(r.push(p,12)==None && p.len==2);
    Forecast f;
    assert(!r.resolve(p,g.meta,f) && r.round==0 && r.hp==32);
    assert(r.push(p,13)==None);
    r.board[14].hp=8;
    assert(r.push(p,14)==TooTough && p.len==3);
    r.board[14].hp=6;
    assert(r.push(p,14)==None && r.push(p,21)==None);
    assert(!r.resolve(p,g.meta,f) && f.missing==2 && !r.turns);
    assert(r.mix() && !r.mix() && !r.round);
    roundtrip(g);
    std::puts("PASS illegal adjacency, duplicate, undo, weak hit, short tail, shuffle");
}
static void net() {
    auto game=first(Gunner);
    auto& r=game.run;
    for(auto& t:r.board)t={Fix,0};
    for(int i:{18,12,13,16,22,28})r.board[i]={Shot,0};
    r.board[14]={Crab,6};
    auto p=path(r,{18,12,13,14});
    assert(!r.links(p).lit[16] && r.push(p,16)==TooFar);
    r.add(Net);
    assert(r.netJump(p,4) && r.links(p).lit[16] && !r.links(p).lit[22]);
    assert(!r.links(p).lit[17] && r.push(p,17)==TooFar && r.push(p,12)==Occupied);
    assert(r.push(p,16)==None && r.preview(p).missing==2);
    assert(r.push(p,28)==TooFar && r.push(p,14)==None && p.len==4);
    assert(r.push(p,16)==None && r.push(p,22)==None && r.preview(p).missing==1);
    assert(r.push(p,28)==None && r.preview(p).hit==12 && !p.has(15));
    assert(!Collapse(p).order[15]);
    Path hint;
    assert(r.hint(hint,7) && !r.preview(hint).foe);
    bool jumped=false;
    for(int i=1;i<hint.len;++i)jumped|=!near(hint.cell[i-1],hint.cell[i]);
    assert(jumped);
    auto invalid=p;invalid.cell[4]=17;
    assert(r.preview(invalid).error==TooFar);
    r.board[29]={Crab,8};
    assert(r.traceCrab(p,29).path.len==8 && r.push(p,29)==None);
    assert(r.preview(p).kills==2 && r.preview(p).used==14);
    assert(!r.netJump(p,p.len) && !r.links(p).lit[27] && r.push(p,27)==TooFar);
    r.add(CrabTip);
    assert(r.preview(p).pierced==6 && r.preview(p).used==8);
    roundtrip(game);
    std::puts("PASS net jump, highlight, hint, undo, second crab, trace, gravity and piercing");
}
static void continued() {
    auto g=first(Corsair);
    auto& r=g.run;
    r.board[17]={Coin,0};
    auto p=path(r,{18,12,13,14});
    assert(r.preview(p).valid());
    assert(r.push(p,17)==TooFar && p.last()==14);
    int count=0;
    for(int n:{8,9,10,16,17}) {
        assert(r.push(p,n)==None);
        auto f=r.preview(p);
        ++count;
        assert(f.valid()==(count>=3));
        if(count<3)assert(f.error==NeedThree && f.missing==3-count);
        else assert(f.kinds[Coin]==count && !f.gain && f.charge==count && f.combo==1 && f.shield==(count+1)/2+2);
    }
    Forecast f;
    assert(r.resolve(p,g.meta,f) && r.turns==1 && r.gold==4 && r.mana==5);
    std::puts("PASS stop on crab or continue with three, four or five adjacent coins");
}
// Independent oracle: actually extend this prefix via the input API and
// require a legal gesture, rather than relying on the renderer's search.
static bool finishable(const Run& r,Path p,int cell,int left) {
    if(p.has(cell) || r.push(p,cell)!=None)return false;
    if(r.preview(p).valid())return true;
    if(!left)return false;
    for(int i=0;i<Cells;++i)if(near(cell,i) && finishable(r,p,i,left-1))return true;
    return false;
}
static void guide() {
    auto g=first(Warden);
    auto& r=g.run;
    Path open=path(r,{18,12,13});
    assert(r.links(open).lit[14]);
    r.board[14].hp=8;
    assert(!r.links(open).lit[14]);
    r.board[14].hp=6;
    Path bridge=path(r,{18,12,13,14});
    // Even a group of three is unusable when the only reachable tile is
    // its middle and the two remaining ends do not touch.
    auto isolate=[&](){
        for(int i=0;i<Cells;++i)if(!bridge.has(i))
            r.board[i]={Piece(i%2+2*(i/N%2)),0};
    };
    isolate();
    assert(!r.links(bridge).count && r.preview(bridge).valid());
    for(int n:{3,9,15})r.board[n]={Coin,0};
    for(int n:{2,4,8,10,16,20,21,22})r.board[n]={Fix,0};
    assert(!r.links(bridge).lit[9] && r.links(bridge).lit[15]);
    int examined=0;
    for(int sample=0;sample<100;++sample) {
        for(int n=0;n<Cells;++n)if(!bridge.has(n))r.board[n]={Piece(r.rand(4)),0};
        const auto original=g;
        auto compare=[&](const Path& p){
            auto links=r.links(p);
            int count=0;
            for(int i=0;i<Cells;++i) {
                bool expected=finishable(r,p,i,2);
                assert(links.lit[i]==expected);
                count+=expected;
            }
            assert(count==links.count);
            ++examined;
        };
        compare(bridge);
        for(int i=0;i<Cells;++i) {
            auto p=bridge;
            if(p.has(i) || r.push(p,i)!=None)continue;
            compare(p);
            for(int j=0;j<Cells;++j) {
                auto q=p;
                if(!p.has(j) && r.push(q,j)==None)compare(q);
            }
        }
        assert(!std::memcmp(&original,&g,sizeof g));
    }
    std::printf("PASS %d crab and partial segment highlights match legal moves with no board changes\n",examined);
}
// Independent forward search using actual input semantics, not the reverse
// search used by the guide. Compare shortest paths and possible continuations.
static int forward(const Run& r,int target,Path p,int depth) {
    if(!depth) {
        if(r.push(p,target)!=None)return 0;
        for(int i=0;i<Cells;++i)if(finishable(r,p,i,2))return 2;
        return 1;
    }
    int best=0;
    int first=p.len?hi(0,p.last()-N-1):0;
    int last=p.len?lo(Cells-1,p.last()+N+1):Cells-1;
    for(int i=first;i<=last && best<2;++i) {
        if(r.board[i].type!=Shot || p.has(i))continue;
        auto q=p;
        if(r.push(q,i)==None)best=hi(best,forward(r,target,q,depth-1));
    }
    return best;
}
static void traceRoutes() {
    int probes=0,blocked=0,bridges=0;
    auto verify=[&](const Run& r,const Path& initial,int target) {
        auto saved=r;
        int tail=0;
        for(int j=initial.len-1;j>=0 && r.board[initial.cell[j]].type==Shot;--j)++tail;
        int more=hi(0,3-tail),ok=0;
        for(;more<=hi(3,5-tail);++more)if((ok=forward(r,target,initial,more)))break;
        auto guide=r.traceCrab(initial,target);
        assert(guide.crab==target && !std::memcmp(&saved,&r,sizeof r));
        ++probes;
        if(!ok) {assert(!guide.path.len);++blocked;return;}
        const auto& p=guide.path;
        assert(p.len==initial.len+more+1 && p.last()==target);
        assert(guide.continuation==(ok==2));
        bridges+=guide.continuation;
        Path user{};
        for(int i=0;i<p.len;++i) {
            if(i<initial.len)assert(p.cell[i]==initial.cell[i]);
            assert(r.push(user,p.cell[i])==None && user.len==i+1);
        }
        auto f=r.preview(user);
        assert(f.valid() && f.last==Crab && f.volley==guide.volley);
        assert(guide.volley>=r.board[target].hp);
        assert(f.pierced-r.preview(initial).pierced==guide.pierced);
    };
    for(int captain:{Gunner,Warden,Corsair})for(int k=0;k<150;++k) {
        auto r=first(captain,1107+23*k).run;
        r.day=k%Stops;
        if(k%6==1)r.upgrades[Shot]=1;
        if(k%6==2)r.add(Keg);
        if(k%6==3)r.kit=PowderKit;
        if(k%6==4)r.add(Sharpshooter);
        if(k%6==5 && captain==Gunner)r.add(CrabTip);
        if(k%7==1)r.add(Chainshot);
        if(k%9==1)r.add(Treasury);
        r.layout(false);
        if(k%3==1)r.board[k%Cells]={Crab,8};
        for(int c=0;c<Cells;++c)if(r.board[c].type==Crab) {
            r.board[c].hp=4+2*(k%4);
            verify(r,{},c);
            auto guide=r.traceCrab({},c);
            Path start{};
            for(int j=0;j<guide.path.len-1;++j) {
                assert(r.push(start,guide.path.cell[j])==None);
                verify(r,start,c);
                auto any=r.traceCrab(start);
                assert(any.path.len && any.path.len<=guide.path.len && r.preview(any.path).valid());
            }
        }
    }
    auto r=first(Gunner).run;
    r.board[14].hp=8;
    r.board[7]={Shot,0};
    r.add(Fuse);r.heldShot=4;
    auto three=path(r,{18,12,13});
    assert(r.preview(three).hit==12 && r.preview(three).volley==12);
    assert(r.traceCrab(three,14).path.len==4);
    r.add(CrabTip);
    auto tip=r.traceCrab(three,14);
    assert(tip.path.len==4 && tip.pierced==8);
    r.board[29]={Crab,8};
    auto second=path(r,{18,12,13,14,21,28,35});
    auto next=r.traceCrab(second,29);
    assert(next.path.len==8 && next.volley==12 && !next.pierced);
    verify(r,second,29);
    assert(!r.traceCrab(second,14).path.len && !r.traceCrab({},Cells).path.len);
    r.heldShot=0;
    assert(r.traceCrab(three,14).path.len==5);
    r.sighted=1;
    assert(r.traceCrab(three,14).path.len==4);
    r.layout(true);r.board[14].hp=10;r.sighted=0;
    for(auto& tile:r.board)if(tile.type!=Crab)tile={Coin,0};
    verify(r,{},14);
    assert(blocked && bridges);
    std::printf("PASS %d shortest crab routes, %d with continuation, %d unreachable, clean retries and one-shot effects\n",probes,bridges,blocked);
}
static void crabHealth() {
    for(int tide:{0,1})for(int day=0;day<Stops;++day) {
        auto g=first(Gunner);
        auto& r=g.run;
        r.hard=tide;
        r.day=day;
        r.layout(!tide && day==0);
        const int hp=(day>=20 || (day>=10 && (tide || r.node()==Elite || r.node()==Gate)))?8:6;
        assert(r.crabs()==1);
        for(auto t:r.board)if(t.type==Crab)assert(t.hp==hp);
        r.add(Net);
        r.refill(Path{},true);
        auto verify=[&](){
            int total=0;
            for(auto t:r.board)if(t.type==Crab) {
                assert(t.hp==hp);
                ++total;
            }
            assert(total==2);
        };
        verify();
        assert(r.mix());
        verify();
        roundtrip(g);
    }
    auto g=first(Gunner);
    auto& r=g.run;
    r.board[14].hp=4;
    Path p=path(r,{12,13});
    assert(r.push(p,14)==NeedThree);
    auto f=r.preview(path(r,{18,12,13,14}));
    assert(f.valid() && f.used==4 && f.hit==2 && f.incoming==8);
    std::puts("PASS crab health on thirty stops, both tides, new vs existing crabs, shuffle and overkill");
}
static void attributes() {
    Game g;
    g.meta.level[0]=2;
    g.run.begin(12,Gunner,g.meta,0);
    g.run.enter(0);
    auto& r=g.run;
    auto base=r.stats();
    assert(base.shot==2 && base.ward==2 && base.coin==1 && base.fix==2);
    assert(g.meta.opening().hull==38 && base.hull==38);
    auto p=path(r,{18,12,13});
    r.add(Keg);r.add(Figurehead);
    assert(r.stats().shot==3 && r.stats().hull==47 && r.hp==47);
    r.upgrades[Shot]=1;
    assert(r.stats().shot==3 && r.preview(p).hit==11);
    r.hp=20;
    for(auto type:{Ward,Fix,Coin}) {
        for(int n:{18,12,13})r.board[n]={type,0};
        r.upgrades[type]=1;
        auto f=r.preview(p);
        if(type==Ward)assert(f.shield==3*base.ward+2);
        if(type==Fix)assert(f.heal==3*base.fix+2);
        if(type==Coin)assert(!f.gain && f.charge==3*base.coin+1);
    }
    std::puts("PASS five ship stats, permanent increases and per-segment bonuses");
}
static void voyages() {
    int won=0,lost=0,steps=0;
    for(int i=1;i<=36;i++) {
        Game g{};
        if(i%2==0) { g.meta.voyages=g.meta.wins=1; g.meta.light=50; }
        if(i%4==0) for(int j=0;j<3;j++) {
            assert(g.meta.buy(j));assert(g.meta.buy(j));assert(!g.meta.buy(j));
        }
        Run& r=g.run;
        r.begin(i*979u,i%3,g.meta,i%2==0);
        int safety=0;
        while(r.stage!=End && ++safety<400) {
            roundtrip(g);
            if(r.stage==Chart) r.enter((i+r.day)%r.lanes());
            else if(r.stage==Fight) {
                Path p;Forecast f;
                assert(r.hint(p) && r.resolve(p,g.meta,f));
            } else if(r.stage==Prize) {
                if(i%3==0 && r.reroll())assert(!r.reroll());
                assert(r.pick(i%3,g.meta));
            } else if(r.stage==Camp) {
                for(int j:{2,1,0})r.purchase(j);
                assert(r.relax(r.hp<r.maxhp?Repairs:Provisions));
                roundtrip(g);
                assert(r.sail(g.meta));
            } else if(r.stage==Trade) {
                for(int j:{1,0,2,3}) r.purchase(j);
                assert(r.pick(0,g.meta));
            } else if(!r.pick(i%3,g.meta) && !r.pick(1,g.meta))assert(r.pick(2,g.meta));
            ++steps;
        }
        assert(r.stage==End);
        roundtrip(g);
        if(r.win) ++won; else ++lost;
    }
    auto sink=first(Corsair);
    sink.run.hp=1;
    Forecast f;
    assert(sink.run.resolve(path(sink.run,{8,9,10}),sink.meta,f));
    assert(sink.run.stage==End && !sink.run.win && sink.meta.voyages==1);
    assert(won>0);
    std::printf("PASS 36 deterministic runs, %d saved transitions, %d cleared, %d sunk; forced sinking verified\n",steps,won,lost);
}
static void gravity() {
    // Exhaust all hole patterns for each column, including a cleared
    // column, then check full-board paths with different removal orders.
    int cases=0;
    for(int mask=0;mask<(1<<N);++mask)for(int reverse=0;reverse<2;++reverse) {
        Path p;
        bool erased[Cells]={};
        for(int j=0;j<Cells;++j) {
            int i=reverse?Cells-1-j:j;
            if((mask^(i%N))&(1<<(i/N))) {
                erased[i]=true;
                p.cell[p.len++]=i;
            }
        }
        const Collapse map(p);
        bool used[Cells]={};
        int spawned=0;
        for(int i=0;i<Cells;++i) {
            assert(bool(map.order[i])==erased[i]);
            if(erased[i])assert(p.cell[map.order[i]-1]==i);
            const int from=map.from[i];
            assert(from<=i && from>=-Cells && (i-from)%N==0);
            if(i>=N)assert(map.from[i-N]<from);
            if(from>=0) {
                assert(!erased[from] && !used[from]);used[from]=true;
                int empty=0;
                for(int j=from+N;j<Cells;j+=N)if(erased[j])++empty;
                assert(i==from+empty*N);
            }else {
                assert(i+N<Cells?(map.from[i+N]<0?map.from[i+N]==from+N:from==i%N-N):from==i%N-N);
                ++spawned;
            }
        }
        assert(spawned==p.len);
        ++cases;
    }
    std::printf("PASS %d collapses preserve order, vertical distance and every original survivor\n",cases);
}
int main() {
    gravity();
    example(); invalid(); net(); continued(); guide(); traceRoutes(); crabHealth(); attributes(); voyages();
    std::printf("Game state %zu bytes, save slot %d bytes\n",sizeof(Game),SaveSize);
}
