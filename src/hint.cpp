#include "harbor.hpp"
namespace mh {
// The primary hint keeps its original limits. On a live Shell assignment
// a separate bounded pass can look for the 12-cell requirement.
#ifdef MH_SEARCH_STUDY
extern int studyVisits;
extern bool studyCommission;
constexpr int GuideCells=20;
#else
constexpr int GuideCells=10,studyVisits=120;
#endif
const char* Plans::Move::name() const {
    static constexpr const char* labels[Styles]={"推荐","化招","保船","强攻","取金"};
    if(commission)return "委托";
    return style==Collect && mana>=0?"攒蓝":labels[style];
}
namespace {
int reaction(const Run& r,const Forecast& f) {
    if(r.charging() && f.longChain)return BoltReduction+(r.shoalRules()?ChargeBonus:0);
    if(r.enemy==2 && r.action()==Plunder && f.incoming && !f.hurt)return lo(GullLoot,r.gold+f.gain);
    if(f.surgeCut)return f.surgeCut;
    if(f.raidCut)return f.raidCut;
    if(f.deflected)return f.deflected;
    if(r.action()==Siphon && f.incoming && !f.hurt)return DrainCap;
    if(f.parried)return f.parried;
    if(f.rageBroken)return r.interruptDamage();
    if(f.unload && r.pryShell())return r.guard()+ShellBonus;
    if(f.unload)return r.classic?4:6;
    if(r.action()==InkClaw || r.action()==Pincer)return r.clawDamage()*f.kills;
    return 0;
}
int priority(const Plans::Move& m,Plans::Style style) {
    if(style==Plans::Guard)return m.hull;
    if(style==Plans::Attack)return m.damage;
    if(style==Plans::Collect)return m.mana>=0?m.mana:m.coins;
    return m.reply;
}
// Preserve the original hint and never suggest a sinking alternative.
struct Alternatives {
    Plans::Move best[Plans::Styles]{};
    int tie[Plans::Styles]={};
    Plans::Move assignment{};
    int merit=0;
    bool checking=false,met=false;
    void see(const Run& r,const Path& path,const Forecast& f,int value,bool primary,bool extended) {
        if(!primary && !f.hull)return;
        Plans::Move move;
        move.damage=r.life-f.foe;
        move.hull=f.hull;
        move.coins=f.coinDelta;
        if(r.manaRules())move.mana=f.foe?f.nextMana:0;
        move.reply=reaction(r,f);
        move.rescue=f.rescued || f.insured;
        const bool qualifies=checking && r.taskStroke(f,path.len);
        if(primary && !extended) {
            best[0]=move;best[0].path=path;met=qualifies;
        }
        // Mission assistance never proposes spending a resurrection. It
        // can trade damage for credit, but the player must opt into it.
        if(qualifies && !move.rescue && (!assignment.path.len || value>merit)) {
            assignment=move;
            assignment.commission=true;
            assignment.path=path;
            merit=value;
        }
        if(extended)return;
        if(!f.hull)return;
        for(int i=1;i<Plans::Styles;++i) {
            auto aim=Plans::Style(i);
            const auto& old=best[i];
            const int diff=priority(move,aim)-priority(old,aim);
            if(old.path.len && (move.rescue!=old.rescue?move.rescue:
                               (diff<0 || (!diff && value<=tie[i]))))continue;
            best[i]=move;
            best[i].path=path;
            best[i].style=aim;
            tie[i]=value;
        }
    }
    Plans collect(int life) const {
        Plans out{};
        const auto& normal=best[0];
        if(!normal.path.len)return out;
        out.move[out.count++]=normal;
        if(assignment.path.len && !met)out.move[out.count++]=assignment;
        for(int i=1;i<Plans::Styles && out.count<Plans::Max;++i) {
            const auto& m=best[i];
            if(!m.path.len || (normal.damage==life && m.damage<life && !normal.rescue))continue;
            if(priority(m,m.style)<=priority(normal,m.style) &&
               !(m.style==Plans::Guard && normal.rescue && !m.rescue))continue;
            bool duplicate=false;
            for(int j=0;j<out.count;++j) {
                const auto& a=out.move[j];
                if(a.damage==m.damage && a.hull==m.hull && a.coins==m.coins && a.mana==m.mana && a.reply==m.reply &&
                   a.rescue==m.rescue)duplicate=true;
            }
            if(!duplicate)out.move[out.count++]=m;
        }
        return out;
    }
};
struct Guide {
    const Run& run;
    int maxCells;
    Alternatives* choices=nullptr;
    bool extended=false;
    Path best{};
    int score=-200000;
    int budget=0;
    // Bound work on the original 3DS. Each starting square has its own budget.
    void visit(Path& p,int tail) {
        if(--budget<0)return;
        const int a=p.last();
        if(a<0 || a>=Cells)return;
        const Piece end=run.board[a].type;
        if(tail>=3 || end==Crab || (tail==2 && end!=Shot && p.len>tail &&
           run.board[p.cell[p.len-tail-1]].type==Crab && run.canDive())) {
            auto f=run.preview(p);
            if(!f.valid())return;
            // Spending and saving compete for the same route. No extra
            // board visits or lookahead at the refill, even in study mode.
            const bool canCast=run.manaRules() && !f.instant && run.mana+f.charge+f.melted>=ManaStep;
            for(int fire=0;fire<=int(canCast);++fire) {
                if(fire){p.cast=true;f=run.preview(p);}
                consider(p,f);
            }
            p.cast=false;
        }
        if(p.len>=maxCells)return;
        explore(p,tail,end,a);
    }
    void consider(const Path& p,const Forecast& f) {
            int value=6*lo(run.life,f.hit+f.counter)+5*f.heal-6*f.hurt
                 +2*(f.gain-f.stolen-f.insured)+9*f.kills+17*f.combo+p.len;
            value-=6*f.drained;
            if(f.insured || f.rescued)value-=110;
            // A free repair preserves the current action and all primed effects.
            if(f.instant)value+=45;
            if(f.reserve)value+=3*f.reserve;
            // Reinforcements are consumed on the next normal turn only.
            if(f.relief)value+=3*f.relief;
            if(f.foe) {
                if(run.manaRules()) {
                    value+=10*f.nextMana+3*(f.nextMana/3);
                    if(f.magic&PrizeShot)value+=15;
                    value+=12*f.ammo;
                }
                // Delayed payoff matters only if another turn can take place.
                if(f.nextShot)value+=run.captain==Gunner?15:2*f.nextShot;
                if(f.kills && run.has(Keeper) && !run.loaded())value+=14;
                // Saving two distinct colours makes the third lead pay off.
                if(run.has(Engineer) && run.recent()>=0 && !f.instant && !f.cycled &&
                   f.lead!=run.recent())value+=18;
                if(f.triggers&Marked)value+=14;
                if(f.triggers&ReturnShield)value+=8;
                if(run.has(Scope) && !f.kinds[Shot])value+=10;
            }
            if(run.charging() && f.longChain)value+=14;
#ifdef MH_SEARCH_STUDY
            // Optional behavior for career studies only. Keep the same DFS
            // and budget. A commission can justify sacrificing a little HP.
            if(studyCommission && run.taskRules() && run.task() && !run.atGate() && !run.taskWitness &&
               !run.tasks.ready(run.sector()) && f.hull && !f.instant && run.round<run.taskDeadline()){
                if(run.taskStroke(f,p.len))value+=90;
                else if(run.task()==SpellTask && !run.round && f.foe)value+=lo(6,f.nextMana)*9;
            }
#endif
            if(f.foe==0)value+=2000;
            if(f.hull==0)value-=10000;
            if(choices)choices->see(run,p,f,value,value>score,extended);
            if(value>score){best=p;score=value;}
    }
    void explore(Path& p,int tail,Piece end,int a) {
        const bool jump=run.netJump(p,p.len);
        const bool convert=end==Shot && run.readyShot() && p.len+2<=maxCells && run.convertedAt(p,p.len)<0;
        const int radius=run.has(FoldMap)?Cells:(jump || convert?2:1)*(N+1);
        for(int k=0;k<2 && budget>0;k++)for(int b=hi(a-radius,0);b<=lo(a+radius,Cells-1)&&budget>0;b++) {
            if(p.has(b))continue;
            if(!run.canStep(p,p.len,b)) {
                if(k && convert) {
                    int mid=run.bridge(a,b);
                    if(mid<0 || p.has(mid))continue;
                    p.cell[p.len++]=mid;p.cell[p.len++]=b;
                    visit(p,tail+2);
                    p.len-=2;
                }
                continue;
            }
            const auto t=run.board[b].type;
            // With a net, one large support group can exhaust the budget
            // before the first distant cannon. Try shell landings first.
            if(jump ? ((t==Shot)!=(k==0)) : ((t==Crab)!=(k==0)))continue;
            if(t==Crab && (tail<3 || (end!=Shot && !(end==Coin && run.canBoard() &&
               tail>=boardingCost(run.board[b].hp)))))continue;
            if(end!=Crab && t!=Crab && t!=end && !run.helmStep(p,b))continue;
            p.cell[p.len++]=b;
            visit(p,t==Crab?0:(end==t?tail+1:1));
            --p.len;
        }
    }
    void search() {
        for(int i=0;i<Cells;++i)if(run.board[i].type!=Crab) {
            if(extended && run.board[i].type!=Shot &&
               !(run.board[i].type==Coin && run.canBoard()) &&
               !(run.board[i].type==Ward && run.readyHelm()))continue;
            Path p;
            p.cell[p.len++]=i;
            budget=studyVisits;
            visit(p,1);
        }
    }
};
}
bool Run::hint(Path& out,int maxCells) const {
    out.clear();
    if(stage!=Fight)return false;
    Guide g{*this,limit(maxCells,3,GuideCells)};
    g.search();
    out=g.best;
    return out.len>0;
}
Plans Run::plans(int maxCells,bool commissions) const {
    if(stage!=Fight)return Plans{};
    Alternatives alternatives;
    alternatives.checking=commissions && taskRules() && task() && !atGate() && !taskWitness &&
        round<taskDeadline() && !tasks.ready(sector());
    Guide g{*this,limit(maxCells,3,GuideCells),&alternatives};
    g.search();
    if(alternatives.checking && task()==ShellTask && g.maxCells<ShellLength && crabs()) {
        // A new colour after a crab can take two more cells to finish.
        // Only this pass sees those cells. It cannot change any other rank.
        Guide challenge{*this,ShellLength+2,&alternatives,true};
        challenge.search();
    }
    return alternatives.collect(life);
}
} // namespace mh
