#include "harbor.hpp"

namespace mh {
namespace {
// Every entry is the term used by resolution itself. The regular preview
// and guide can skip this breakdown by passing a null report.
struct Tally {
    Report* log;
    Report::Metric metric;
    int operator()(int source,int points) const {
        if(log && points)log->amount[metric][source]+=int16_t(points);
        return points;
    }
};
bool gunnerBonus(const Run& r,int shells,bool first) {
    return r.captain==Gunner && (shells>=4 || (first && r.sighted));
}
int power(const Run& r,int shot,int n,bool linked,bool first,Tally hit,bool shell,bool mate) {
    int base=n*shot;
    // A virtual shell changes the volley thresholds, never the board or tile count.
    const int real=n; n+=mate;
    int pts=hit(Report::Shells,base-real*r.has(Keg))+hit(Keg,real*r.has(Keg))
        +hit(Report::Link,base*(linked && r.captain==Gunner))+hit(Keeper,base*shell)
        +hit(Report::Passive,2*gunnerBonus(r,n,first))
        +hit(Burst,2*limit(n-3,0,r.tideRules()?2:3)*r.has(Burst))
        +hit(Report::Tune,r.segmentBonus(Shot))
        +hit(Powder,3*(n>=4 && r.has(Powder)))
        +hit(GunnerMate,r.linkRules()?mate*shot*(1+(r.captain==Gunner)):5*(linked && r.has(GunnerMate)))
        +hit(Sharpshooter,4*(r.round<2 && r.has(Sharpshooter)))
        +hit(Harpooner,5*(first && r.has(Harpooner) && (r.node()==Elite || bossNode(r.node()))));
    if(first)pts+=hit(Report::Tower,6*(r.kit==PowderKit))+hit(Report::Cargo,r.primedPowder())
        +hit(Scope,5*r.sighted)
        +hit(WaveFlag,r.heldShot*r.has(WaveFlag))
        +hit(Fuse,6*(r.heldShot && r.has(Fuse)));
    return pts;
}
int crabHp(const Run& r) {
    return 6+2*r.armoredCrab();
}
// Compare short paths out from a new armored crab, then reverse one to fire.
// Only paint missing shells, never replace an existing crab.
struct Approach {
    const Run& run;
    int length=4, best=5, cells[4]={}, selected[4]={};
    const bool* keep=nullptr;
    Piece wanted=Shot;
    void find(int from,int depth,int changes) {
        if(changes>=best)return;
        if(depth>=4 || depth==length) {
            for(int i=0;i<depth && i<4;++i)selected[i]=cells[i];
            best=changes;
            return;
        }
        const int end=from<0?Cells-1:lo(Cells-1,from+N+1);
        for(int i=hi(0,from-N-1);i<=end && best;++i) {
            if((from>=0 && !near(from,i)) || run.board[i].type==Crab || (keep && keep[i]))continue;
            bool used=false;
            for(int j=0;j<depth;++j)if(cells[j]==i)used=true;
            if(used)continue;
            cells[depth]=i;
            Piece current=run.board[i].type;
            find(i,depth+1,changes+(current==wanted?0:current==Shot?5:1));
        }
    }
};
bool trio(const Run& r,Piece kind,bool* keep=nullptr) {
    for(int i=0;i<Cells;++i) if(r.board[i].type==kind) {
        int first=-1;
        for(int j=hi(0,i-7);j<=lo(Cells-1,i+7);++j) {
            if(!near(i,j) || r.board[j].type!=kind)continue;
            if(first<0){first=j;continue;}
            if(keep)keep[first]=keep[i]=keep[j]=true;
            return true;
        }
    }
    return false;
}
// At most three more pieces are needed. Search paths, not just connected
// components: starting in the middle of a three-cell line is a dead end.
bool completes(const Run& r,int from,int more,bool used[]) {
    if(!more)return true;
    used[from]=true;
    bool found=false;
    for(int i=hi(0,from-N-1);i<=lo(Cells-1,from+N+1) && !found;++i)
        if(!used[i] && near(from,i) && r.board[i].type==r.board[from].type)
            found=completes(r,i,more-1,used);
    used[from]=false;
    return found;
}
}
// Only the edge leaving the first defeated crab may skip one cell.
// The skipped cell is never appended to the gesture or consumed by gravity.
bool Run::netJump(const Path& path,int length) const {
    if(!has(Net) || length<4 || length>path.len || length>Cells)return false;
    int last=path.cell[length-1];
    if(!inBoard(last) || board[last].type!=Crab)return false;
    for(int j=0;j<length-1;++j)if(!inBoard(path.cell[j]) || board[path.cell[j]].type==Crab)return false;
    return true;
}
// The map adds just one edge, not a toroidal neighbourhood. The converted
// tile, unlike a net jump, is stored in the path so gravity and replay agree.
bool Run::across(int from,int to) const {
    if(!has(FoldMap) || !inBoard(from) || !inBoard(to))return false;
    return (from/N==to/N && dist(from,to)==N-1) || dist(from,to)==N*(N-1);
}
int Run::bridge(int from,int to) const {
    if(!readyShot() || !inBoard(from) || !inBoard(to) ||
       board[from].type!=Shot || board[to].type!=Shot)return -1;
    const int dx=dist(from%N,to%N),dy=dist(from/N,to/N);
    if((dx!=2 && dy!=2) || (dx && dx!=2) || (dy && dy!=2))return -1;
    int mid=(from+to)/2;
    return board[mid].type!=Shot && board[mid].type!=Crab?mid:-1;
}
int Run::convertedAt(const Path& p,int length) const {
    if(readyShot())for(int i=1;i+1<length;++i)
        if(p.cell[i]==bridge(p.cell[i-1],p.cell[i+1]))return i;
    return -1;
}
int Run::nextInput(const Path& p,int length) const {
    if(length<0 || length>=p.len)return -1;
    // A single press on the far endpoint selects both cells.
    return p.cell[length+(convertedAt(p,p.len)==length)];
}
void Run::undo(Path& p) const {
    if(p.len>0)p.len-=p.len>=3 && convertedAt(p,p.len)==p.len-2?2:1;
}
bool Run::helmStep(const Path& p,int to) const {
    if(!readyHelm() || p.len<3 || !near(p.last(),to) || board[to].type!=Shot)return false;
    for(int i=0;i<p.len;++i)if(board[p.cell[i]].type!=Ward)return false;
    return true;
}
bool Run::canStep(const Path& path,int length,int to) const {
    if(length<=0 || length>path.len || length>Cells || !inBoard(to))return false;
    const int from=path.cell[length-1];
    if(near(from,to))return true;
    if(across(from,to) && board[from].type!=Crab && board[to].type==board[from].type) {
        for(int j=1;j<length;++j)if(across(path.cell[j-1],path.cell[j]))return false;
        return true;
    }
    return netJump(path,length) && board[to].type!=Crab &&
           dist(from/N,to/N)<=2 && dist(from%N,to%N)<=2;
}
namespace {
// Only used for the new routing perks. Check a short continuation through
// the real input rules so a highlighted bridge never strands a partial trio.
bool completesSpecial(const Run& r,const Path& p,int required) {
    if(required<=0)return true;
    for(int i=0;i<Cells;++i) {
        if(p.has(i) || r.board[i].type!=r.board[p.last()].type)continue;
        auto probe=p;
        if(r.push(probe,i)==None && completesSpecial(r,probe,required-(probe.len-p.len)))return true;
    }
    return false;
}
}
Links Run::links(const Path& path) const {
    Links result;
    if(stage!=Fight || path.len<0 || path.len>=Cells)return result;
    bool used[Cells]={};
    if(!path.len) {
        // Highlight only starts that can finish a response of the required color.
        const int length=responseLength();
        const Piece answer=responsePiece();
        const bool secondaryWard=action()==Bite || anchorBonus();
        if(length)for(int i=0;i<Cells;++i) {
            const bool four=secondaryWard && board[i].type==Ward;
            if(board[i].type!=answer && !four)continue;
            const int more=four?3:length-1;
            if(completes(*this,i,more,used) ||
               (extraMoves() && completesSpecial(*this,Path{1,{i}},more))) {
                result.lit[i]=true;
                ++result.count;
            }
        }
        return result;
    }
    int length=0;
    for(int j=0;j<path.len;++j) {
        int pos=path.cell[j];
        if(!inBoard(pos))return result;
        used[pos]=true;
        length=board[pos].type==Crab?0:length+1;
    }
    const int last=path.last();
    const Piece kind=board[last].type;
    const bool extendForDefense=(responseLength()==4 && (kind==Ward || (kind==Shot && action()==Bite))) ||
                                (kind==Ward && anchorBonus());
    if(extraMoves()) {
        for(int i=0;i<Cells;++i) {
            if(used[i])continue;
            Path probe=path;
            if(push(probe,i)!=None)continue;
            if(board[i].type!=Crab) {
                const auto f=preview(probe);
                if(!f.valid() && (f.error!=NeedThree || !completesSpecial(*this,probe,f.missing)))continue;
                const bool extend=probe.len==f.segment && f.segment==3 &&
                    (extendForDefense ||
                     (shoalRules() && charging()) || pryShell());
                if(extend && !completesSpecial(*this,probe,1))continue;
                const bool fourth=extendForDefense && f.segment==4 && probe.len==4;
                if(f.valid() && !extend && !fourth && f.segment>3 && !across(last,i) && probe.len==path.len+1)continue;
            }
            result.lit[i]=true;++result.count;
        }
        return result;
    }
    const int radius=(netJump(path,path.len)?2:1)*(N+1);
    for(int i=hi(0,last-radius);i<=lo(Cells-1,last+radius);++i) {
        if(used[i] || !canStep(path,path.len,i))continue;
        if(board[i].type==Crab) {
            if(kind!=Shot || length<3)continue;
            Path probe=path;
            if(push(probe,i)!=None)continue;
        }else {
            if(length && board[i].type!=kind)continue;
            // Before a heavy hit, keep suggesting extensions through the
            // fourth shield. A completed continuation already interrupts.
            bool extend=path.len==length && extendForDefense;
            // Four equal tiles pierce the snail. Keep three-tile moves
            // available and light the extra step after reaching three.
            if(pryShell() && path.len==3 && length==3)extend=true;
            if(shoalRules() && charging() && length==3)extend=true;
            int target=extend?4:3;
            if(length>=target || !completes(*this,i,target-1-length,used))continue;
        }
        result.lit[i]=true;
        ++result.count;
    }
    return result;
}
namespace {
// Work backwards from the crab so distant shells are never enumerated.
// Compare equal-length approaches by whether a legal continuation survives.
// The ordinary preview accounts for tuning, first-shot effects and Crab Tip.
struct Trace {
    const Run& r;
    const Path& prefix;
    CrabRoute result{};
    Path probe{};
    bool used[Cells]{};
    int refunded=0;

    bool search(int cell,int remaining,bool converted=false,bool wrapped=false) {
        if(!remaining) {
            if(prefix.len && !near(cell,prefix.last()) && !r.across(cell,prefix.last()))return false;
            const auto f=r.preview(probe);
            if(!f.valid())return false;
            bool extend=r.links(probe).count>0;
            if(extend || !result.path.len)
                result={probe,probe.last(),f.volley,f.pierced-refunded,extend};
            return extend;
        }
        // If the prefix ends at one cannon, the only missing cell between
        // it and another cannon may be the converted middle tile.
        if(remaining==1 && prefix.len && !converted) {
            int mid=r.bridge(prefix.last(),cell);
            if(mid>=0 && !used[mid]) {
                probe.cell[prefix.len]=mid;
                if(search(mid,0,true,wrapped))return true;
            }
        }
        const bool map=!wrapped && r.has(FoldMap) && r.board[cell].type==Shot;
        const bool canBridge=!converted && remaining>=2 && r.readyShot() && r.board[cell].type==Shot;
        const int radius=map?Cells:(canBridge?2:1)*(N+1);
        for(int i=hi(0,cell-radius);i<=lo(Cells-1,cell+radius);++i) {
            if(used[i] || r.board[i].type!=Shot)continue;
            bool edge=map && r.across(cell,i);
            int mid=canBridge?r.bridge(cell,i):-1;
            if(!edge && mid<0 && !near(cell,i))continue;
            if(mid>=0 && used[mid])continue;
            if(prefix.len && !r.has(FoldMap) && (dist(i/N,prefix.last()/N)>remaining ||
                              dist(i%N,prefix.last()%N)>remaining))continue;
            used[i]=true;
            if(mid>=0) {
                used[mid]=true;
                probe.cell[prefix.len+remaining-1]=mid;
            }
            const int tail=remaining-1-(mid>=0);
            probe.cell[prefix.len+tail]=i;
            bool done=search(i,tail,converted || mid>=0,wrapped || edge);
            if(mid>=0)used[mid]=false;
            used[i]=false;
            if(done)return true;
        }
        return false;
    }
};
}

CrabRoute Run::traceCrab(const Path& prefix,int target) const {
    if(stage!=Fight || prefix.len<0 || prefix.len>=Cells ||
       (target!=-1 && (!inBoard(target) || board[target].type!=Crab)) ||
       (!prefix.len && target<0))return {};
    Trace t{*this,prefix};
    int segment=0;
    const int adapted=convertedAt(prefix,prefix.len);
    bool wrapped=false;
    for(int j=0;j<prefix.len;++j) {
        int i=prefix.cell[j];
        if(!inBoard(i) || t.used[i] || (j && !canStep(prefix,j,i)))return {};
        t.used[i]=true;
        if(j && across(prefix.cell[j-1],i))wrapped=true;
        segment=(j==adapted || board[i].type==Shot)?segment+1:0;
    }
    if(prefix.len && (!segment || (target>=0 && t.used[target])))return {};
    t.probe=prefix;
    t.refunded=prefix.len?preview(prefix).pierced:0;
    t.result.crab=target;
    // Five basic shells cover even a legacy 10 HP crab. During a gesture
    // guide only local detours. Starting afresh always finds a shortest route.
    const int limit=lo(Cells-1-prefix.len,hi(3,5-segment));
    for(int extra=hi(0,3-segment);extra<=limit;++extra) {
        t.probe.len=prefix.len+extra+1;
        for(int i=0;i<Cells;++i) {
            if((target>=0 && i!=target) || board[i].type!=Crab || t.used[i])continue;
            if(prefix.len && !has(FoldMap) && (dist(i/N,prefix.last()/N)>extra+1 ||
                              dist(i%N,prefix.last()%N)>extra+1))continue;
            t.probe.cell[t.probe.len-1]=i;
            if(t.search(i,extra,adapted>=0,wrapped))return t.result;
        }
        if(t.result.path.len)break;
    }
    return t.result;
}
void Run::secondCrab() {
    // Avoid drawing another random number from the voyage. Always use the
    // far corner, and never replace a crab or reduce an existing shell.
    if(crabs()!=1)return;
    for(int i=0;i<Cells;++i)if(board[i].type==Crab) {
        const int far=(i%N<N/2?N-1:0)+(i/N<N/2?Cells-N:0);
        board[i].hp=crabHp(*this);
        board[far]={Crab,crabHp(*this)};
        reachCrab(i);
        reachCrab(far);
        ensureResponse();
        break;
    }
}
void Run::reachCrab(int i) {
    if(board[i].hp<=6 && !challenge(DoubleCrab))return;
    Approach path{*this};
    path.length=board[i].hp>6?4:3;
    path.find(i,0,0);
    if(path.best && path.best<=path.length)
        for(int j=0;j<path.length;++j)board[path.selected[j]]={Shot,0};
}
void Run::ensureRoute() {
    // Only replace ordinary pieces. An unlucky refill can never erase a threat.
    if(trio(*this,Shot)) return;
    int start=rand(Cells);
    for(int k=0;k<Cells;++k) {
        int i=(start+k)%Cells;
        if(board[i].type==Crab) continue;
        int a=-1,b=-1;
        for(int j=hi(0,i-7);j<=lo(Cells-1,i+7);++j) {
            if(!near(i,j)||board[j].type==Crab) continue;
            if(a<0 || board[j].type<board[a].type) { b=a;a=j; }
            else if(b<0 || board[j].type<board[b].type) b=j;
        }
        if(b<0) continue;
        board[i]=board[a]=board[b]={Shot,0};
        break;
    }
}
void Run::ensureResponse() {
    const int needed=responseLength();
    if(!needed)return;
    // The optional four-shield answer never consumes the guaranteed repair.
    // A normal trio survives a directed reshuffle, even with a folding map.
    if(anchorBonus()?trio(*this,Fix):links(Path{}).count!=0)return;
    // Keep a cannon trio and existing approaches to both crabs. Generate
    // only the missing pieces for the telegraphed response.
    bool keep[Cells]={};
    trio(*this,Shot,keep);
    for(int i=0;i<Cells;++i)if(board[i].type==Crab) {
        keep[i]=true;
        Approach volley{*this};
        volley.length=board[i].hp>6?4:3;
        volley.find(i,0,0);
        if(!volley.best)for(int j=0;j<volley.length;++j)keep[volley.selected[j]]=true;
    }
    Approach answer{*this};
    answer.length=needed;answer.keep=keep;answer.wanted=responsePiece();answer.best=21;
    answer.find(-1,0,0);
    if(answer.best<21)for(int i=0;i<needed;++i)board[answer.selected[i]]={answer.wanted,0};
}
void Run::layout(bool first) {
    if(first) {
        const char map[]="grpspr" "rsgggs" "ppmsgs" "pgspss" "rsgrpg" "sggrrp";
        for(int i=0;i<Cells;++i) {
            char t=map[i];
            board[i]={t=='g'?Coin:t=='r'?Fix:t=='p'?Shot:t=='s'?Ward:Crab,t=='m'?6:0};
        }
        return;
    }
    for(auto& p:board) p={Piece(rand(4)),0};
    int c=rand(4)+1+N*(1+rand(4));
    int d=(c%N<3)?1:-1;
    int t=(c/N<3)?N:-N;
    board[c]={Crab,crabHp(*this)};
    board[c+d]=board[c+d+t]=board[c+2*d+t]={Shot,0};
    Piece tail=Piece(rand(4));
    board[c-d]=board[c-d-t]=board[c-t]={tail,0};
    if(board[c].hp>6)board[c+2*t]={Shot,0};
    ensureRoute();
    if(action()==Bite || flood() || raid())ensureResponse();
}
Collapse::Collapse(const Path& p) {
    for(int j=0;j<p.len;++j)order[p.cell[j]]=j+1;
    for(int col=0;col<N;++col) {
        int to=Cells-N+col;
        for(int i=to;i>=0;i-=N)if(!order[i]){from[to]=i;to-=N;}
        for(int i=col-N;to>=0;to-=N,i-=N)from[to]=i;
    }
}
void Run::refill(const Path& path,bool spawn) {
    const Collapse drop(path);
    // The order of the draws is part of the seeded voyage.
    for(int col=0;col<N;++col)for(int i=Cells-N+col;i>=0;i-=N) {
        const int from=drop.from[i];
        board[i]=from>=0?board[from]:Tile{Piece(rand(4)),0};
    }
    const bool addCrab=spawn && crabs()<2;
    if(addCrab) {
        int i=rand(3*N);
        while(board[i].type==Crab) i=(i+1)%(3*N);
        board[i]={Crab,crabHp(*this)};
        // A second crab can land on the first crab's route. Restore both
        // approaches after the new crab has taken its final position.
    }
    if(addCrab || challenge(DoubleCrab))
        for(int j=0;j<Cells;++j)if(board[j].type==Crab)reachCrab(j);
    ensureRoute();
    ensureResponse();
}
bool Run::mix(int color) {
    const bool steer=linkRules() && has(Helmsman);
    if(stage!=Fight || shuffle<=0 || color < -1 || color>=Colors || (color>=0 && !steer))return false;
    if(steer && color<0)color=Shot;
    if(!steer && has(Helmsman) && !mixed)hp=lo(maxhp,hp+6);
    mixed=1;
    --shuffle;
    int m=0,health[2]={};
    for(auto p:board) if(p.type==Crab && m<2) health[m++]=p.hp;
    layout(false);
    for(auto& p:board) if(p.type==Crab) p=m?Tile{Crab,health[0]}:Tile{Shot,0};
    if(m==2) board[0]={Crab,health[1]};
    for(int i=0;i<Cells;++i)if(board[i].type==Crab)reachCrab(i);
    ensureRoute();
    ensureResponse();
    if(steer) {
        // Reserve an actual response, the cannon trio and safe approaches
        // to hard shells before repainting the fewest tiles for the caller.
        bool keep[Cells]={};
        if(color!=Shot)trio(*this,Shot,keep);
        for(int i=0;i<Cells;++i)if(board[i].type==Crab && color!=Shot) {
            Approach a{*this};
            a.length=board[i].hp>6?4:3;
            a.find(i,0,0);
            if(!a.best)for(int j=0;j<a.length;++j)keep[a.selected[j]]=true;
        }
        if(responseLength() && color!=responsePiece()) {
            Approach a{*this};a.length=responseLength();a.wanted=responsePiece();
            a.find(-1,0,0);
            if(!a.best)for(int j=0;j<a.length;++j)keep[a.selected[j]]=true;
        }
        Approach a{*this};a.best=21;a.keep=keep;a.wanted=Piece(color);
        a.find(-1,0,0);
        if(a.best==21){a.keep=nullptr;a.find(-1,0,0);}
        for(int j:a.selected)board[j]={Piece(color),0};
    }
    return true;
}

// Passive protection is already available before choosing a path. The meter
// and the forecast use the same value, including one-turn carried shields.
int Run::openingShield(Report* report) const {
    const Tally ward{report,Report::Shield};
    return ward(Report::OldShield,bank)+ward(Report::Reinforcements,delayedShield())
        +ward(Tank,(tideRules() && !linkRules()?5:4)*(!round && has(Tank)))+ward(Report::Tower,8*(kit==ShieldKit))
        +ward(Report::Cargo,supplyShield())
        +ward(Ledger,6*prepared)+ward(Anchor,4*(round<2 && has(Anchor)))
        +ward(Keel,4*(hp*2<=maxhp && has(Keel)));
}

// The exact same function prices a tentative gesture, a hint, and the final attack.
// A real crab kill is distinct from a helm turn and a stored shell.
Forecast Run::preview(const Path& path,Report* report) const {
    if(report)*report={};
    const Tally shot{report,Report::Hit},guarded{report,Report::Shield},repair{report,Report::Heal};
    const Tally damageTaken{report,Report::Wound},reflect{report,Report::Counter},pay{report,Report::Income};
    Forecast f;
    f.hull=hp; f.foe=life; f.coins=gold; f.nextMana=mana; f.magic=magic&(ManaRules|LinkRules); f.ammo=ammo();
    const Tally mp{report,Report::Mana};
    if(path.len<1 || path.len>Cells){f.error=NeedThree; f.missing=3;return f;}
    bool seen[Cells]={};
    for(int i=0;i<path.len;++i) {
        int n=path.cell[i];
        if(!inBoard(n)||(i && !canStep(path,i,n))){f.error=TooFar;return f;}
        if(seen[n]){f.error=Occupied;return f;}
        seen[n]=true;
        if(i && across(path.cell[i-1],n))f.folded=true;
    }
    const int adapted=convertedAt(path,path.len);
    if(adapted>=0)f.converted=path.cell[adapted];
    const Stats unit=stats();
    f.lead=board[path.cell[0]].type;
    if(readyGlass() && path.len==3 && f.lead==Fix && board[path.cell[1]].type==Fix && board[path.cell[2]].type==Fix) {
        f.instant=true;f.last=Fix;f.segment=f.kinds[Fix]=3;
        f.heal=repair(Hourglass,lo(maxhp-hp,3*unit.fix));
        f.hull+=f.heal;
        return f;
    }
    static constexpr Piece favored[]={Shot,Ward,Coin};
    f.shell=loaded() && f.lead==favored[captain];
    int i=0,cover=0,suppress=0;
    bool linkedShot=false, fiveShots=false, afterCrab=false;
    // Eligibility and the first-use effect share exactly one condition.
    // Trying an alternative route must never spend the trigger or the mark.
    auto practice=[&](Study id) {
        if(!navRules() || int(id)/Courses!=captain)return false;
        const unsigned bit=1u<<(id%Courses);
        f.practiced|=bit;
        if((practiced&bit) || activeCourse()!=id)return false;
        f.skill=true;
        return true;
    };
    // A capped bonus is still a first trigger, even if another card fills
    // the cap first. Nothing here is committed until the whole path is valid.
    auto chargeOnce=[&](int id,unsigned flag,int value) {
        if(!manaRules() || ((magic|f.magic)&flag) || !value)return;
        f.magic|=flag;
        f.extra+=mp(id,value);
    };
    while(i<path.len) {
        Piece type=board[path.cell[i]].type;
        if(type==Crab){ f.error=NeedShot;return f; }
        int begin=i;
        while(i<path.len && (i==adapted?Shot:board[path.cell[i]].type)==type) ++i;
        int num=i-begin;
        f.last=type; f.segment=num;
        const bool linked=f.kills>0;
        const bool dive=num<3 && linked && type!=Shot && i==path.len && canDive();
        const int minimum=dive?2:3;
        if(num<minimum){f.missing=minimum-num; f.error=NeedThree; return f;}
        if(dive)f.dived=true;
        const bool shell=f.shell && !begin;
        const bool empowered=linked || shell;
        const bool firstShot=!f.kinds[Shot];
        if(num>=4)f.longChain=true;
        f.kinds[type]+=num;
        fiveShots|=type==Shot && num>=5;
        afterCrab|=linked && type!=Shot;
        if(linked) ++f.combo;
        int pts=0;
        if(type==Shot) {
            const bool mate=linked && !linkedShot && linkRules() && has(GunnerMate);
            f.mate|=mate;
            pts=power(*this,unit.shot,num,linked,firstShot,shot,shell,mate);
            // Evaluate the hull once, before repairs. Each segment can
            // boost damage, but only one can brace the ship per stroke.
            if(heirloomRules() && hp*2<=maxhp && !f.gunShield && gunnerBonus(*this,num+mate,firstShot)) {
                f.gunShield=guarded(Report::Passive,4);
                f.shield+=f.gunShield;
            }
            linkedShot|=linked;
            if(empowered && has(SignalFlag)) {
                const int bonus=lo(num,(tideRules()?4:3)-cover);
                cover+=bonus;
                pts+=shot(SignalFlag,bonus);
                f.shield+=guarded(SignalFlag,bonus);
            }
            if(has(Penetrator) && num+mate>=4) {
                const int heavy=linkRules()?5:tideRules()?4:6;
                suppress=hi(suppress,num+mate>=6?heavy:linkRules()?4:3);
            }
            f.volley=pts; // The current segment alone must reach the crab's HP.
        }
        if(type==Ward) {
            f.shield+=guarded(Report::Boards,unit.ward*num)+guarded(Report::Tune,segmentBonus(Ward))
                +guarded(Sailcloth,3*has(Sailcloth));
            if(manaRules()){if(!linkRules())chargeOnce(Pearl,PearlUsed,has(Pearl));}
            else f.gain+=pay(Pearl,2*has(Pearl));
            if(has(Echo))f.triggers|=ConsecutiveWard;
        }
        if(type==Coin) {
            int income=0;
            if(manaRules()) {
                f.charge+=mp(Report::Coins,num*unit.coin);
                chargeOnce(Report::Tune,TuneUsed,coinBoost());
                if(num>=4 && !linkRules())chargeOnce(Purser,PurserUsed,2*has(Purser));
                if(empowered && captain==Corsair)f.shield+=guarded(shell?int(Keeper):int(Report::Link),2);
            }else {
                income=pay(Report::Coins,num*unit.coin)+pay(Report::Link,num*unit.coin*(linked && captain==Corsair))
                    +pay(Keeper,num*unit.coin*shell)+pay(Report::Tune,segmentBonus(Coin))+pay(Purser,3*(has(Purser)&&num>=4));
                f.gain+=income+pay(Invoice,has(Invoice)*(empowered?4:2));
                if(has(Smelter) && num==4 && !f.melted) {
                    f.melted=lo(6,num*unit.coin*(1+(empowered && captain==Corsair)));
                    f.gain+=pay(Smelter,-f.melted);
                    f.raw+=shot(Smelter,2*f.melted);
                }
            }
            const int fleet=has(Ledger)?fleetBonus():0;
            f.raw+=shot(Ledger,fleet);
            f.shield+=guarded(Ledger,fleet)+guarded(Insurance,(manaRules()?InsuranceWard:2)*(has(Insurance) && gold>=InsuranceGold));
            if(!linkRules())f.raw+=shot(Boarding,5*has(Boarding));
            if(captain==Corsair) {
                // Count tiles, never the doubled income or the ship's wallet.
                f.raw+=shot(Report::Passive,(num+1)/2);
                f.shield+=guarded(Report::Passive,lo(3,(num+1)/2));
            }
            if(empowered && has(Gunboat) && !(triggers&BoatUsed)) {
                f.triggers|=BoatUsed;
                f.raw+=shot(Gunboat,trialRules()?lo(8,num*2):lo(9,(manaRules()?num:income/2)*3));
            }
            if(has(GoldPlate))f.shield+=guarded(GoldPlate,lo(num,6));
        }
        if(type==Fix) {
            f.heal+=repair(Report::Tools,unit.fix*num)+repair(Report::Tune,segmentBonus(Fix));
            f.shield+=guarded(Carpenter,4*has(Carpenter))+guarded(IronBridge,(linkRules()?3:4)*has(IronBridge));
        }
        if(i<path.len) {
            Tile crab=board[path.cell[i]];
            if(!begin && type==Ward && crab.type==Shot && readyHelm() && near(path.cell[i-1],path.cell[i])) {
                f.steered=true;
                continue;
            }
            if(crab.type!=Crab || f.steered) {f.error=Different;return f;}
            if(type==Coin && canBoard() && !f.boarded) {
                const int fee=boardingCost(crab.hp);
                if(num<fee){f.error=NeedCoins;f.missing=fee-num;return f;}
                f.boarded=fee;
                f.charge+=mp(Boarding,-fee);
                f.magic|=BoardUsed;
            } else {
                if(type!=Shot){f.error=NeedShot;return f;}
                if(pts<crab.hp){f.error=TooTough;f.missing=crab.hp-pts;return f;}
                pts+=shot(Report::CrabCost,-crab.hp);
                if(!f.kills && has(CrabTip)) {
                    f.pierced=crab.hp;
                    pts+=shot(CrabTip,crab.hp);
                }else f.used+=crab.hp;
            }
            ++f.kills;
            ++i;
            f.last=Crab; f.segment=0;
        }
        f.raw+=pts;
    }
    if(has(Engineer)) {
        const int a=earlier(),b=recent();
        if(a>=0 && b>=0 && a!=b && a!=f.lead && b!=f.lead) {
            f.cycled=true;
            f.raw+=shot(Engineer,10);f.heal+=repair(Engineer,4);
        }else f.triggers|=((b+1)<<EarlierShift)|((f.lead+1)<<RecentShift);
    }
    if(has(Fuse) && f.kills && !linkedShot)f.nextShot=1;
    if(primedPowder() && f.kinds[Shot])f.magic|=FiredOnce;
    if(has(WaveFlag) && !f.kinds[Shot])f.nextShot=heldShot;
    if(has(Rivets) && (triggers&ReturnShield) && f.kinds[Shot])f.shield+=guarded(Rivets,rivetShield());
    if(has(Bounty)) {
        if((f.kinds[Shot] && ((triggers&Marked) || f.kinds[Coin])) || (f.shell && f.lead==Coin)) {
            f.raw+=shot(Bounty,trialRules()?5:6);
            if(manaRules())chargeOnce(Bounty,WritUsed,1);
            else f.gain+=pay(Bounty,3);
        }else if(f.kinds[Coin])f.triggers|=Marked;
    }
    f.raw+=shot(Grapnel,4*f.kills*has(Grapnel))+shot(Chainshot,3*(has(Chainshot)&&path.len>=5))
        +shot(Firebrand,4*f.combo*has(Firebrand))+shot(Sextant,5*(path.len>=7 && has(Sextant)))
        +shot(Lamp,4*f.combo*has(Lamp))+shot(Treasury,has(Treasury)?treasuryAt(gold):0);
    f.heal+=repair(Medic,3*f.kills*has(Medic))+repair(Scarab,4*f.kills*has(Scarab))
        +repair(Cartographer,3*(path.len>=6 && has(Cartographer)))+repair(Lamp,3*f.combo*has(Lamp));
    f.shield+=guarded(Sailmaker,4*(has(Sailmaker)&&f.combo>0));
    int syllabusPierce=0;
    if(navRules()) {
        if(fiveShots && practice(LongGun)) {
            f.raw+=shot(Report::Skill,4);
            syllabusPierce=4;
        }
        if(afterCrab && practice(Grapple))f.shield+=guarded(Report::Skill,4);
        if(f.kinds[Ward] && f.kinds[Shot] && practice(ShieldRam))f.raw+=shot(Report::Skill,7);
        if(hp<maxhp && f.kinds[Fix] && practice(Lifeboat))f.shield+=guarded(Report::Skill,4);
        if(f.kinds[Coin] && f.kinds[Shot] && practice(BlackFlag)) {
            f.raw+=shot(Report::Skill,4);
            syllabusPierce=3;
        }
        if(f.kinds[Coin]>=4 && practice(GoldSail))f.shield+=guarded(Report::Skill,4);
    }
    if(taskRules())f.raw+=shot(Report::Banner,bannerHit(f));
    if(refit && supply==RepairKit && !sparesUsed && f.kinds[Fix] && hp<maxhp) {
        f.spares=ExtraRepairs;
        f.heal+=repair(Report::Refit,f.spares);
    }
    f.overflow=hi(0,hp+f.heal-maxhp);
    if(has(Tinkerer))f.convertedShield=guarded(Tinkerer,f.overflow);
    if(manaRules()) {
        if(f.kills) {
            if(!linkRules())chargeOnce(Diver,DiverUsed,has(Diver));
            chargeOnce(Scarab,ScarabUsed,has(Scarab));
        }
        if(path.len>=6)chargeOnce(Cartographer,ChartUsed,has(Cartographer));
        f.extra+=mp(Report::ChargeCap,lo(0,ExtraCap-f.extra));
        f.charge+=f.extra;
        // Spend before clamping: a full gauge and three new coins leave 3.
        if(path.cast)f.cost=lo(ManaCap,(mana+f.charge)/ManaStep*ManaStep);
        if(linkRules() && has(Smelter)) {
            if(f.cost)f.ammo=lo(3,f.ammo+f.spellTier());
            else if(f.kinds[Shot]) {
                f.salvo=f.ammo;
                f.ammo=0;
                f.raw+=shot(Smelter,AmmoDamage*f.salvo);
            }
        }else if(!f.cost && has(Smelter) && f.kinds[Coin]==4) {
            f.melted=4;
            f.charge+=mp(Smelter,-f.melted);
            f.raw+=shot(Smelter,8);
        }
        if(f.cost>=6 && has(Invoice) && !(magic&RefundUsed)) {
            f.magic|=RefundUsed;
            f.refund=mp(Invoice,2);
        }
        if(f.kinds[Shot] && f.cost && practice(DoubleShot))f.refund+=mp(Report::Skill,3);
        if(f.cost==3)practice(Feint);
        const int tier=f.spellTier();
        if((art()==ChainFire && f.combo) || (art()==Reflux && gold>=RefluxGold)) {
            f.artRefund=spell().bonus[tier];
            f.refund+=mp(Report::ArtRefund,f.artRefund);
        }
        f.nextMana=mana+f.charge+mp(Report::Spell,-f.cost)+f.refund;
        f.nextMana+=mp(Report::Spill,lo(0,ManaCap-f.nextMana));
        if((magic&PrizeShot) && f.kinds[Shot])f.raw+=shot(Report::FollowShot,abilities[Seize].bonus[2]);
        if(captain==Gunner)f.raw+=shot(Report::Spell,spell().power[tier]);
        else if(captain==Warden)f.shield+=guarded(Report::Spell,spell().power[tier]);
        else if(art()==Seize && tier==2)f.magic|=PrizeShot;
        else if(art()==Seize && tier==3)f.raw+=shot(Report::Spell,spell().bonus[tier]);
    }
    f.newShield=f.shield+f.convertedShield;
    f.shield=f.newShield+openingShield(report);
    f.heal+=repair(Report::Overflow,-f.overflow);
    if(!manaRules())f.gain+=pay(Diver,3*f.kills*has(Diver))+pay(Scarab,4*f.kills*has(Scarab))
        +pay(Cartographer,2*(path.len>=6 && has(Cartographer)));
    f.unload=(enemy==3 && guard() && f.kills) || (enemy==GhostShip && f.combo);
    if(pryShell() && path.len==4 && !f.kills) {
        f.unload=true;
        f.raw+=shot(Report::Breach,ShellBonus);
    }
    // Apply a single penetration budget to armour values, not to damage
    // already reduced to zero. A thick escort can still stop the whole hit.
    int pierce=spell().pierce[f.spellTier()];
    pierce+=AmmoPierce*f.salvo+syllabusPierce;
    const int body=f.unload?0:guard();
    // Carapace guards the entire stroke. Kills prevent the matching
    // claw attacks now and remove that armour from the next stroke.
    const int shells=crabArmor(crabs());
    const int protection=body+shells;
    f.piercedArmor=lo(pierce,lo(f.raw,protection));
    pierce-=f.piercedArmor;
    f.plating=lo(f.raw,protection-f.piercedArmor);
    const int carapace=lo(shells,hi(0,f.raw-body));
    f.hit=f.raw+shot(Report::Armor,-f.plating-f.piercedArmor+carapace)+shot(Report::ShellArmor,-carapace);
    f.hit+=shot(Report::Pierce,f.piercedArmor);
    // An escort only intercepts cannon strokes. Three wards or four coins
    // can flank it. Iron Bridge also lets three repairs serve as cover.
    // Keep the old coin threshold for voyages already in progress.
    if(f.kinds[Shot] && dark()) {
        const int armor=alertArmor();
        const bool coverFire=f.kinds[Ward]>=3 || f.kinds[Coin]>=(linkRules()?4:3) ||
                             (linkRules() && has(IronBridge) && f.kinds[Fix]>=3);
        if(coverFire)f.bypassed=armor;
        else if(armor) {
            int through=lo(pierce,lo(f.hit,armor));
            f.piercedArmor+=through;
            f.absorbed=lo(f.hit,armor-through);
            f.hit+=shot(Report::Reinforced,-f.absorbed-through)+shot(Report::Pierce,through);
            f.plating+=f.absorbed;
        }
    }
    int survivors=crabs()-f.kills;
    if(f.hit<life) {
        f.rageBroken=action()==Fury && (f.combo || (!classic && f.kinds[Ward]>=4));
        const int extra=bannerAttack(round);
        const int penalty=flag(SpellTask) && f.cost?0:extra;
        const int flagClaws=flag(ShellTask)?ShellRisk*survivors:0;
        f.incoming=damageTaken(Report::SeaAttack,damage()-extra)+damageTaken(Report::Banner,penalty+flagClaws)
            +damageTaken(Report::Disrupt,-interruptDamage()*f.rageBroken)
            +damageTaken(Report::Unload,-6*(!classic && f.unload && enemy==3))+damageTaken(Report::Claws,clawDamage()*survivors-flagClaws);
        f.changedLead=wind() && f.lead+1!=lastColor;
        if(f.changedLead)f.incoming+=damageTaken(Report::Wind,-wind());
        const int attack=damage()-extra+penalty-(f.changedLead?wind():0);
        if(flood() && (f.kinds[Coin]>=3 || f.cost)) {
            f.surgeCut=flood();
            f.incoming+=damageTaken(Report::Flood,-f.surgeCut);
        }
        // Spells and their refunds resolve before the raid. A pearl is
        // earned by blocking the impact and cannot pay for this defence.
        if(raid() && f.nextMana>=raidNeed()) {
            f.raidCut=raid();
            f.incoming+=damageTaken(Report::RepelRaid,-f.raidCut);
        }
        // Slam can be turned back by deliberately chaining shields, before
        // ordinary blocks. Automatic shields alone never trigger a parry.
        if(shoalRules() && charging() && round%3==1 && f.longChain) {
            f.deflected=ChargeBonus;
            f.incoming+=damageTaken(Report::Discharge,-f.deflected);
        }
        // Only direct hits arrive before the dive. A counter can still
        // reclaim the purse after the attack, but cannot stop that hit.
        if(diveBonus() && f.hit) {
            f.deflected=diveBonus();
            f.incoming+=damageTaken(Report::Intercept,-f.deflected);
        }
        if(action()==Needles && f.kinds[Shot]==3) {
            f.deflected=lo(NeedleDodge,attack);
            f.incoming+=damageTaken(Report::Slip,-f.deflected);
        }
        if(action()==FollowUp && lastLead()>=0 && lastLead()!=f.lead) {
            f.deflected=lo(FeintBonus,attack);
            f.incoming+=damageTaken(Report::Feint,-f.deflected);
        }
        if(action()==FogVolley && (f.combo || (shoalRules() && f.kills))) {
            f.deflected=lo(f.combo?ClearFog:ThinFog,attack);
            f.incoming+=damageTaken(f.combo?Report::ClearMist:Report::ThinMist,-f.deflected);
        }
        if(action()==Bite && (f.kinds[Shot]>=4 || f.kinds[Ward]>=4)) {
            f.deflected=BiteBonus;
            f.incoming+=damageTaken(Report::RepelBite,-f.deflected);
        }
        if(anchorBonus() && (f.kinds[Fix]>=3 || f.kinds[Ward]>=4)) {
            f.deflected=anchorBonus();
            f.incoming+=damageTaken(Report::BraceAnchor,-f.deflected);
        }
        if(action()==Crash && f.kinds[Fix]>=3) {
            f.deflected=lo(attack,lo(BraceCap,BracePerTile*f.kinds[Fix]));
            f.incoming+=damageTaken(Report::Braced,-f.deflected);
        }
        if(action()==Pursuit && f.kinds[Coin]>=3) {
            f.deflected=lo(attack,LureReduction);
            f.incoming+=damageTaken(Report::Lured,-f.deflected);
        }
        if(action()==Slam && f.kinds[Ward]>=3) {
            f.parried=lo(Rebound,f.incoming);
            f.incoming+=damageTaken(Report::Parry,-f.parried);
        }
        f.suppressed=lo(suppress,hi(0,f.incoming-clawDamage()*survivors));
        f.incoming+=damageTaken(Penetrator,-f.suppressed);
        // Both suppression sources affect only the surviving enemy's own attack.
        if(art()==Suppression && f.kinds[Shot]>=4 && f.cost) {
            f.salvoCut=lo(spell().bonus[f.spellTier()],hi(0,f.incoming-clawDamage()*survivors));
            f.incoming+=damageTaken(Report::Spell,-f.salvoCut);
        }
        if(captain==Corsair && f.cost) {
            // Steal only what is left of the body attack, never the live crabs.
            // It is returned point for point after armour, before the foe acts.
            const int available=hi(0,f.incoming-clawDamage()*survivors);
            const int taken=lo(spell().power[f.spellTier()],available);
            const int extra=f.skill && activeCourse()==Feint?lo(3,available-taken):0;
            f.stolenAttack=taken+extra;
            f.incoming+=damageTaken(Report::Spell,-taken)+damageTaken(Report::Skill,-extra);
            if(art()==Crossfire && f.kinds[Coin]>=3)f.pincer=f.stolenAttack;
            f.hit+=shot(Report::Spell,taken+f.pincer)+shot(Report::Skill,extra);
            f.raw+=f.stolenAttack+f.pincer;
            if(f.hit>=life) {
                f.incoming=f.parried=f.deflected=f.suppressed=0;
                f.raidCut=0;
                if(report)for(auto& n:report->amount[Report::Wound])n=0;
            }
        }
    }
    if(f.hit<life) {
        // A killing stolen shot prevents the raid altogether. Debit only
        // after that decision, before a pearl earns mana from the block.
        if(f.raidCut) {
            f.raidCost=raidCost();
            f.nextMana+=mp(Report::RepelRaid,-f.raidCost);
        }
        f.precise=has(Sentinel) && f.kinds[Ward] && f.incoming>0 && dist(f.incoming,f.shield)<=2;
        if(f.precise) {
            f.precision=guarded(Sentinel,hi(0,f.incoming-f.shield));
            f.newShield+=f.precision;f.shield+=f.precision;
        }
        f.blocked=lo(f.incoming,f.shield);
        f.hurt=f.incoming+damageTaken(Report::Blocked,-f.blocked);
        f.fullBlock=f.kinds[Ward] && f.incoming>0 && !f.hurt;
        // Recovery happens after the spell and after the actual block.
        if(linkRules() && has(Pearl) && pearls()<2 && f.kinds[Ward]>=3 && f.blocked>=8) {
            f.pearl=mp(Pearl,1+int(f.fullBlock));
            f.nextMana+=f.pearl;
            f.nextMana+=mp(Report::Spill,lo(0,ManaCap-f.nextMana));
        }
        if(captain==Warden && (f.kinds[Ward] || (has(IronBridge) && f.kinds[Fix]))) {
            f.counter=reflect(Report::Passive,f.combo?f.blocked:f.blocked/2);
            if(f.shell)f.counter+=reflect(Keeper,f.blocked-f.blocked/2);
            if(reefRules() && f.blocked>=BraceThreshold)
                f.counter+=reflect(Report::StrongBlock,BraceCounter);
            if(has(Rivets) && f.counter)f.triggers|=ReturnShield;
        }
        if((art()==Barricade || art()==ShockArmor) && f.blocked>=BraceThreshold)
            f.counter+=reflect(Report::Spell,spell().bonus[f.spellTier()]);
        if(f.kinds[Ward] && f.blocked>=8 && practice(SpikedShield))f.counter+=reflect(Report::Skill,6);
        if(f.precise)f.counter+=reflect(Sentinel,6);
        f.counter+=reflect(Report::Parry,f.parried);
        if(has(Copper))f.counter+=reflect(Copper,f.blocked/2);
        if(has(Ram) && f.fullBlock)f.counter+=reflect(Ram,tideRules()?6:4);
        else if(trialRules() && has(Ram) && f.kinds[Ward] && f.blocked>=10)f.counter+=reflect(Ram,5);
        if(has(Echo) && f.kinds[Ward] && f.blocked && (f.combo || f.shell || (triggers&ConsecutiveWard)))
            f.counter+=reflect(Echo,3+2*(trialRules() && f.blocked>=12));
        if(has(WaveFlag) && f.kinds[Ward])f.nextShot=hi(f.nextShot,lo(waveCap(),f.blocked/2));
        if(has(Tank))f.reserve=lo(6,f.shield-hi(f.blocked,bank+delayedShield()));
        else if(art()==Barricade && f.cost==9)f.reserve=lo(6,lo(f.newShield,f.shield-f.blocked));
        // The float catches hull damage below half strength. This is not a
        // shield: it never feeds block counters, pearls or carried shields.
        f.buoy=absorb(hp+f.heal,f.hurt);
        f.hurt+=damageTaken(Report::Float,-f.buoy);
        if((action()==Plunder || (action()==Pursuit && f.kinds[Coin]<3)) && f.hurt>0)f.stolen=lo(enemy==2?GullLoot:2,gold+f.gain);
        if(summons() && survivors<2)f.spawn=1;
    }
    if(recoverable && f.hit+f.counter) {
        f.recovered=recoverable;
        f.gain+=pay(Report::Retrieved,f.recovered);
    }
    f.hull=hi(0,hp+f.heal-f.hurt);
    f.coins=gold+f.gain+pay(Report::Stolen,-f.stolen);
    f.coins+=pay(Report::FullPurse,lo(0,9999-f.coins));
    if(!f.hull && has(Bell) && !aid){f.hull=10;f.rescued=1;}
    if(!f.hull && has(Insurance) && !insured && f.coins>=InsuranceGold) {
        f.hull=6;f.insured=InsuranceGold;f.coins+=pay(Insurance,-f.insured);
    }
    f.coinDelta=f.coins-gold;
    f.foe=hi(0,life-f.hit-f.counter);
    // Water stolen from actual wounds heals only a living jellyfish. Its
    // recovery is separate from the ship's six damage and reward accounts.
    if(f.foe && f.hull && action()==Siphon) {
        f.drained=lo(DrainCap,lo(hi(0,maxLife-f.foe),f.hurt));
        f.foe+=f.drained;
    }
    if(!f.foe || !f.hull)f.spawn=0;
    else if(art()==Relief && f.cost) {
        f.relief=spell().bonus[f.spellTier()];
        f.magic|=unsigned(f.spellTier())<<ReliefShift;
    }
    return f;
}
Signal Run::push(Path& p,int n) const {
    if(stage!=Fight || !inBoard(n)) return TooFar;
    if(n==p.last()) return None;
    if(p.len>=2 && (n==p.cell[p.len-2] ||
        (p.len>=3 && n==p.cell[p.len-3] && convertedAt(p,p.len)==p.len-2))) {
        undo(p);return None;
    }
    if(p.len>=Cells) return Full;
    if(p.len && !canStep(p,p.len,n)) {
        const int mid=bridge(p.last(),n);
        if(mid<0 || convertedAt(p,p.len)>=0)return TooFar;
        if(p.len+2>Cells)return Full;
        if(p.has(mid) || p.has(n))return Occupied;
        p.cell[p.len++]=mid;
        p.cell[p.len++]=n;
        return None;
    }
    if(p.has(n)) return Occupied;
    if(board[n].type==Crab && (!p.len || (board[p.last()].type!=Shot &&
       !(board[p.last()].type==Coin && canBoard()))))return NeedShot;
    if(p.len && board[p.last()].type!=Crab && board[n].type!=board[p.last()].type
       && board[n].type!=Crab && !helmStep(p,n)) return Different;
    p.cell[p.len++]=n;
    if(board[n].type==Crab) {
        Forecast f=preview(p);
        if(!f.valid()){--p.len;return f.error;}
    }
    return None;
}
bool Run::resolve(const Path& path,Meta& meta,Forecast& f,Report* report) {
    if(stage!=Fight) return false;
    f=preview(path,report);
    if(!f.valid())return false;
    if(f.instant) {
        hp=f.hull;triggers|=GlassSpent;
        refill(path,false);
        return true;
    }
    if(trialRules())tally(f,path.len);
    if(challenge(Headwind))lastColor=f.lead+1;
    if(f.spares)sparesUsed=1;
    practiced|=f.practiced;
    buoySpent+=f.buoy;
    mana=f.nextMana;
    magic=(magic&~(PrizeShot|LinkCounters|ReliefMask))|f.magic|
        (unsigned(pearls()+(f.pearl>0))<<PearlShift)|
        (unsigned(dives()+f.dived)<<DiveShift)|(unsigned(f.ammo)<<AmmoShift);
    if(f.rescued)aid=1;
    if(f.insured)insured=1;
    triggers=(triggers&~(NextTurn|ColorHistory))|f.triggers;
    if(!f.kinds[Shot])triggers&=~Reloading;
    if(f.converted>=0)triggers|=Reloading;
    if(f.steered)triggers|=HelmSpent;
    if(f.shell)triggers&=~ShellStored;
    else if(f.kills && has(Keeper))triggers|=ShellStored;
    heldShot=f.nextShot;
    sighted=has(Scope) && !f.kinds[Shot];
    bank=f.reserve;
    recoverable=enemy==2?f.stolen:0;
    recordLead(f.lead);
    if(enemy==1)interrupted=round%3!=2 && (interrupted || f.longChain);
    // A hit on beat two may cross half HP. Only use a heavy attack if its
    // warning was already visible before that gesture.
    raging=warnsFury();
    prepared=0;
    if(kit==ShieldKit || (kit==PowderKit && f.kinds[Shot]))kit=NoKit;
    hp=f.hull; life=f.foe; gold=f.coins;
    longest=hi(longest,path.len);
    bestDamage=hi(bestDamage,f.hit+f.counter);
    slain+=f.kills;
    combos+=f.combo;
    ++turns; ++round;
    if(!hp || !life){triggers&=~DeepTriggers;resetMana();}
    if(!hp){ finish(meta,false);return true; }
    if(!life) {
        ++fights;
        credit(meta);
        stampRelics(meta);
        deliver(meta);
        stars+=reward();
        kit=NoKit;
        gold=lo(9999,gold+spoils()+bountyGold());
        hp=lo(maxhp,hp+(challenge(Shortage)?0:2)+5*has(Cook));
        if(node()==Finale){ finish(meta,true);return true; }
        stage=Prize;
        offer();
    } else refill(path,f.spawn);
    return true;
}
} // namespace mh
