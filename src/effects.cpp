#include "view.hpp"

namespace mh {
namespace {
void pieces(Canvas c,int x,int y,int size,int pitch,const Tile& t) {
    c.icon(t.type,x,y,size);
    if(t.type!=Crab)return;
    const int half=pitch/2;
    const bool armored=t.hp>=8;
    const int by=y+half-16;
    if(armored)c.icon(Ward,x-half+8,y-half+8,14);
    c.box({x+half-19,by,18,15},armored?rgb(0x2363a5):rgb(0x931f35),armored?Sky:Coral,2);
    if(by>=0 && by+14<=c.h)c.center(x+half-10,by+1,Text()<<t.hp,Paper);
}
// The stroke disappears once, in pen order. A struck crab has a pair
// of wider, upward-moving sparks to mark the change of color.
void breakTile(Canvas c,int x,int y,Piece kind,int size,int t) {
    const int k=limit(t,0,84);
    const int edge=size-k*k*size/(84*84);
    const bool crab=kind==Crab;
    const Ink ink=crab?Mint:Accent[kind];
    if(edge>2)c.image(icons[kind],x-edge/2,y-edge/2,edge,edge,t>21 && t<52?Paper:0);
    if(t<32 || t>180)return;
    const int radius=(t-32)*size/(crab?150:208);
    const int gravity=(t-32)*(t-32)/850;
    for(int side=-1;side<=1;side+=2) {
        const int u=x+side*radius,v=y-radius+gravity-3;
        c.star(u,v,ink,t<103?4:2);
        if(t<=135)c.fill(x+side*radius/2-1,y+radius/2-1,3,3,ink);
        if(crab)c.star(x+side*radius/2,v-9,Gold,3);
    }
}
}

void View::cascade(int t) const {
    const Layout& l=a.layout;
    const auto& s=a.strike;
    const Collapse drop(s.path);
    const int d=l.pitch,half=d/2,icon=ds?30:43;
    lower.plate({l.board.x-3,l.board.y-3,l.board.w+6,l.board.h+6},Deep,6);
    // Clip falling icons to the board, including on a 3DS with extra
    // stride between rows. Nothing in the button strip ever moves.
    Canvas c{lower.px+l.board.y*lower.stride+l.board.x,l.board.w,l.board.h,lower.stride};
    for(int i=0;i<Cells;++i) {
        int x=d*(i%N),y=d*(i/N);
        bool hot=drop.order[i] && t<96;
        bool crab=r.board[i].type==Crab && (drop.from[i]==i || t>=300);
        Ink rim=hot?Gold:crab?(r.board[i].hp>=8?Sky:Coral):rgb(0x31566a);
        c.plate({x+1,y+1,d-2,d-2},rim,4);
        const int margin=crab && r.board[i].hp>=8?3:2;
        c.plate({x+margin,y+margin,d-2*margin,d-2*margin},
            hot?rgb(0x755132):crab?rgb(0x682e3b):rgb(0x193b50),3);
        c.fill(x+5,y+d-margin-2,d-10,2,rgb(0x102c41));
    }
    if(t<74)for(int j=1;j<s.path.len;++j) {
        const int n=s.path.cell[j-1],m=s.path.cell[j];
        if(r.across(n,m))continue;
        c.line(n%N*d+half,n/N*d+half,m%N*d+half,m/N*d+half,
               s.before[n].type==Crab?Mint:Gold,1+(74-t)/19);
    }
    for(int col=0;col<N;++col) {
        const int holes=(col-drop.from[col])/N;
        const int start=104+col*4,duration=148+14*holes;
        const int u=limit(t-start,0,duration);
        const int left=1024-(1024*u*u)/(duration*duration);
        const int after=t-start-duration;
        const int rebound=after<0 || after>=54?0:(27-dist(27,after))*(ds?3:4)/27;
        for(int i=Cells-N+col;i>=0;i-=N) {
            const int origin=drop.from[i];
            int distance=(i-origin)/N;
            const int x=d*col+half;
            const int y=d*(i/N)+half-distance*d*left/1024+(distance?rebound:0);
            if(y+half<=0)continue;
            const Tile& dest=r.board[i];
            // Summoning or guaranteeing a legal counter can replace an
            // existing tile after gravity. Show its actual arrival separately.
            bool replaced=origin>=0 && s.before[origin].type!=dest.type;
            const bool changed=replaced || (origin<0 && dest.type==Crab);
            const Tile& token=replaced && t<310?s.before[origin]:dest;
            int edge=icon;
            if(changed && t>=276 && t<360)edge=hi(6,icon*dist(t,310)/50);
            pieces(c,x,y,edge,d,token);
            if(changed && t>=310 && t<398) {
                const int extent=(t-310)*half/88;
                c.star(x-extent,y-extent,dest.type==Crab?Coral:Gold,3);
                c.star(x+extent,y-extent,Paper,2);
            }
        }
    }
    if(t<230)for(int j=0;j<s.path.len;++j) {
        const int i=s.path.cell[j];
        breakTile(c,(i%N)*d+half,(i/N)*d+half,s.before[i].type,icon,t-40*j/s.path.len);
    }
}
namespace {
// Small, opaque readouts stay visible on both the sunny coast and the
// eclipse. Each number refers to one resolution step, never the next hit.
void impactTag(Canvas c,int x,int t,const char* label,int n,Ink color,bool minus=false) {
    const int scale=c.h>=56?2:1;
    Text value;
    if(minus)value<<"-";
    value<<n;
    const int tag=textWidth(label),w=tag+textWidth(value)*scale+15,h=12*scale+6;
    // Leave the ship's deck and the enemy's face visible. On the
    // shortest screen all three captions must fit across a single band.
    int gap=hi(0,dist(x,c.w/2)-45-w/2);
    const int inset=lo(gap,c.h<86?42:24);
    x+=(x<c.w/2?1:-1)*inset;
    const int left=x-w/2,y=lo(1+(t<68?(68-t)/13:0),hi(0,c.h-h));
    c.box({left,y,w,h},rgb(0x071726),color,3);
    c.text(left+5,y+(h-12)/2,label,Paper);
    c.text(left+tag+10,y+3,value,color,scale);
}
void spray(Canvas c,int x,int y,Ink color,int t,int span) {
    int extent=span*t/160;
    int drop=t*t*span/30720;
    for(int i=-2;i<=2;++i) {
        int px=x+i*extent/2;
        int py=y-extent+drop+dist(0,i)*extent/5;
        c.fill(px-2,py-1,4,2,color);
        c.dot(px,py-2,Paper);
    }
}
void shell(Canvas c,int ship,int foe,int y,int size,int t,bool bounce,Ink color) {
    int start=ship+size/3;
    int distance=foe-start-size/5;
    int x=start+distance*t/150;
    const int arc=lo(size/2,hi(4,y-9));
    int dy=arc*t*(150-t)/5625;
    int slope=(75-t)*arc*15/(hi(1,distance)*38);
    if(t<94) {
        c.star(start,y,Paper,4+(94-t)/12);
        c.diamond(start+4,y,hi(1,6-t/16),color);
    }
    for(int i=1;i<=4;++i) {
        int d=i*6;
        c.fill(x-d,y-dy+slope*d/15-1,6,3,i>2?Brass:color);
    }
    c.line(x-12,y-dy+slope*12/15,x,y-dy,Paper);
    if(bounce) {
        c.diamond(x,y-dy,7,Sky);
        c.diamond(x,y-dy,4,Paper);
    }else c.icon(Shot,x,y-dy,c.h>=50?17:12);
}
Ink threatColor(Talent move) {
    switch(move) {
    case Fury:case InkClaw:case FogVolley:return Lilac;
    case Plunder:case Pursuit:case Charge:return Gold;
    case Slam:case FollowUp:case Pincer:case Bite:return Coral;
    case Siphon:case Needles:return Mint;
    default:return Sky;
    }
}
void incoming(Canvas c,const Strike& strike,int ship,int foe,int base,int size,int t) {
    const auto move=strike.move;
    const Ink color=threatColor(move);
    const int tx=ship+size/3,ox=foe-size/3,span=ox-tx;
    const int y=base-size/3;
    const int reach=lo(c.h/3,34);
    if(t<222) {
        const int n=t-150;
        c.star(ox,y,color,3+n/8);
        for(int d=-1;d<=1;d+=2)c.diamond(ox+(72-n)/6,y+d*(72-n)/5,3,color);
        return;
    }
    const int u=limit(t-222,0,128),x=ox-span*u/128;
    const int radius=hi(5,reach/3);
    if(t<350) {
        if(move==Needles || move==FogVolley) {
            for(int d=-1;d<=1;++d) {
                int v=y+d*reach*(196-u)/180;
                int pos=x+dist(0,d)*9;
                c.line(pos,v,pos+19,v+d*4,color,3);
                c.line(pos,v,pos+11,v+d*2,Paper);
                c.diamond(pos,v,2,Paper);
            }
        }else if(move==Slam || move==Pincer || move==FollowUp || move==Bite) {
            int jaw=reach*(178-u)/178;
            for(int d=-1;d<=1;d+=2) {
                c.line(x,y+d*jaw/2,x+14,y+d*jaw,color,4);
                c.line(x+14,y+d*jaw,x+32,y+d*jaw-2*d,color,3);
                c.line(x,y+d*jaw/2,x+13,y+d*jaw,Paper,1);
            }
        }else if(move==Fury || move==InkClaw || move==Siphon) {
            for(int k=5;k>=0;--k) {
                const int trail=10*k;
                const int v=y+(dist(((u+trail)%64),32)-16)*reach/34;
                c.diamond(x+trail,v,hi(2,radius-k),k?color:Paper);
                if(!k)c.diamond(x,v,hi(2,radius-2),color);
            }
        }else {
            const int r=radius+u/24;
            c.line(x,y,x+r/2,y-r,color,4);
            c.line(x+r/2,y-r,x+r+3,y-r/2,Paper,2);
            c.line(x,y,x+r*2,y+r/2,color,4);
            c.line(x+6,y,x+r*2+10,y,Paper);
        }
    }
    if(t<335)return;
    const auto& f=strike.result;
    if(f.blocked || f.parried || f.deflected || f.suppressed || f.salvoCut || f.rageBroken) {
        int r=reach*3/4;
        if(t<470) {
            for(int d=-1;d<=1;d+=2) {
                c.line(tx+3,y,tx-1,y+d*r/2,Sky,4);
                c.line(tx-1,y+d*r/2,tx-r/2,y+d*r,Paper,2);
            }
        }
    }
    if(t>350 && t<510)spray(c,tx,y,f.hurt?Coral:Sky,t-350,reach);
}
// A spell is part of the same stroke. Draw from the committed forecast so
// replay, a quick follow-up and the short phone layout all use one clock.
void spellEffects(Canvas c,int who,const Forecast& f,int ship,int foe,int y,int size,int t) {
    const int tier=f.spellTier(),bow=ship+size/3,target=foe-size/5;
    const int span=target-bow;
    if(who==Gunner) {
        // The volley converges with the main shell at the damage frame.
        if(t<150)for(int i=0;i<tier;++i) {
            int delay=i*11, u=t-delay;
            if(u<0)continue;
            int duration=150-delay;
            int height=lo(size/3,hi(3,y-4))*(i+1)/3;
            int x=bow+span*u/duration,yy=y-height*4*u*(duration-u)/(duration*duration);
            int trail=lo(u,19),prev=u-trail;
            int px=bow+span*prev/duration,py=y-height*4*prev*(duration-prev)/(duration*duration);
            c.line(px,py,x,yy,Coral,4);
            c.line((x+px)/2,(yy+py)/2,x,yy,Gold,2);
            c.diamond(x,yy,4,Gold);c.star(x,yy,Paper,3);
        }
        if(t>=150 && t<302) {
            int u=t-150;
            for(int i=0;i<tier;++i) {
                c.star(target+(i-1)*u/8,y-((i&1)?u/6:u/12),Coral,hi(1,7-u/25));
            }
        }
    }else if(who==Warden) {
        // Segmented blue bulwark unfolds from the bow before the impact.
        int reach=lo(hi(5,c.h/3),36);
        for(int i=0;i<tier;++i) {
            int k=limit(lo(t-i*32,510-t),0,112);
            if(!k)continue;
            int r=hi(1,reach*k/112),x=bow+5+i*8;
            int cy=lo(c.h-3-r,hi(r+2,y-4));
            Ink tone=i==tier-1?Paper:Sky;
            for(int dir=-1;dir<=1;dir+=2) {
                int outer=cy+dir*r,middle=cy+dir*r/2;
                c.line(x,cy,x-2,middle,rgb(0x1976ac),5);
                c.line(x-2,middle,x-r/2,outer,rgb(0x1976ac),5);
                c.line(x,cy,x-2,middle,tone,2);
                c.line(x-2,middle,x-r/2,outer,Sky,2);
                c.star(x-r/2,outer,Paper,2);
            }
            c.diamond(x,cy,4,Sky);c.diamond(x,cy,2,Paper);
        }
    }else if(f.stolenAttack && t<274) {
        // Reel in the attack. An already defeated opponent has nothing to steal.
        int start=hi(0,t-152)*span/122,end=lo(t,114)*span/114;
        int height=lo(hi(4,y-4),size/3);
        for(int j=start;j<=end;j+=8) {
            int cy=y-4*j*(span-j)*height/(span*span);
            c.diamond(target-j,cy,3,rgb(0x105958));
            c.diamond(target-j,cy,2,(j/8)%2?Mint:Gold);
        }
        int x=target-end,cy=y-4*end*(span-end)*height/(span*span);
        c.diamond(x,cy,4+tier,Mint);c.star(x,cy,Paper,4);
        for(int i=1;i<tier;++i)if(end-i*11>start)c.star(x+i*11,cy,Gold,3);
    }
}
const char* response(const Strike& s,const Run& run) {
    const auto& f=s.result;
    if(f.rescued)return "返魂钟";
    if(f.insured)return "海险契约";
    if(f.rageBroken)return "打断重压";
    if(f.parried)return "重钳反弹";
    if(f.bypassed)return "绕过增援甲";
    if(f.unload)return s.move==FogVolley?"续连破雾":f.kills?"破蟹卸甲":"四连凿壳";
    if(f.deflected)switch(s.move) {
    case Charge:return "截断蓄电";
    case NoTalent:return "拦截俯冲";
    case FogVolley:return "破蟹驱雾";
    case Pursuit:return "金币诱饵";
    case Needles:return "三炮避刺";
    case FollowUp:return "变招闪拳";
    case Bite:return "化解猛咬";
    case Crash:return "修理减伤";
    default:break;
    }
    if(f.cost)return run.spell().name;
    if(f.fullBlock)return "全数格挡";
    if(f.combo)return "破蟹续连";
    if(f.kills)return "击破甲板蟹";
    return nullptr;
}
}
void exchangeEffects(Canvas c,const Strike& s,const Run& run,int ship,int foe,int base,int size,int t) {
    const int who=run.captain;
    const auto& f=s.result;
    const int y=base-size/3;
    if(f.hit>f.stolenAttack+f.pincer && t<150)shell(c,ship,foe,y,size,t,false,Gold);
    if(f.cost && t<510)spellEffects(c,who,f,ship,foe,y,size,t);
    if(f.hit && t>=150 && t<310)spray(c,foe-size/5,y,Gold,t-150,size/3);
    if(f.hit<s.life && t>=150 && t<510)incoming(c,s,ship,foe,base,size,t);
    if(f.counter && t>=420 && t<570)shell(c,ship,foe,y,size,t-420,true,Sky);
    if(f.counter && t>=570 && t<730)spray(c,foe-size/5,y,Mint,t-570,size/3);
    if(f.drained && t>=580 && t<760) {
        for(int j=0;j<3;++j) {
            const int u=limit(t-580-j*15,0,150);
            c.diamond(ship+(foe-ship)*u/150,y-u*(150-u)/380,4-j,Mint);
        }
    }
    if(t>=760 && f.drained)impactTag(c,foe,t-760,"吸潮",f.drained,Mint);
    else if(t>=570 && f.counter)impactTag(c,foe,t-570,"反击",f.counter,Sky,true);
    else if(t>=150 && f.hit)impactTag(c,foe,t-150,"直伤",f.hit,Gold,true);
    else if(t>=150 && f.plating)impactTag(c,foe,t-150,"护甲",f.plating,Fog);
    if(t>=350 && f.hurt) {
        Text label;
        if(f.blocked)label<<"挡"<<f.blocked;
        else label<<"受伤";
        impactTag(c,ship,t-350,label,f.hurt,Coral,true);
    }else if(t>=350 && f.blocked)impactTag(c,ship,t-350,"格挡",f.blocked,Sky);
    else if(t>=350 && f.heal)impactTag(c,ship,t-350,"修复",f.heal,Mint);
    if(t>=560) {
        const char* tag=response(s,run);
        if(!tag)return;
        int x=c.w/2,cy=c.h/2;
        int w=textWidth(tag)/2+11;
        if(c.h>=56)cy=lo(c.h-12,hi(cy,44));
        c.box({x-w,cy-10,2*w,20},Deep,Mint,4);
        c.center(x,cy-6,tag,Mint);
    }
}
void View::replay() const {
    const auto& s=a.strike;
    const auto& f=s.result;
    const auto& clock=a.replay;
    const int beat=clock.step(),mid=top.w/2;
    const int base=top.h-(top.h>=280?130:111);
    strip(Text("慢放  第 ")<<r.round+int(f.instant)<<" 回合  "<<beat+1<<"/5",false);
    ocean(26,base-26,sky(),true,r.enemy,beat>0);
    const char* steps[]={"连线","直伤","来袭","格挡","结算"};
    const Ink colors[]={Gold,Gold,Coral,Sky,Mint};
    top.fill(0,base,top.w,top.h-base,Panel);
    for(int j=0;j<Playback::Steps;++j) {
        const int l=top.w*j/Playback::Steps,w=top.w*(j+1)/Playback::Steps-l;
        const int progress=limit(clock.elapsed-j*Playback::Slice,0,Playback::Slice);
        if(beat==j)top.fill(l,base,w,25,Deep);
        top.fill(l+1,base,w-2,3,Edge);
        top.fill(l+1,base,(w-2)*progress/Playback::Slice,3,colors[j]);
        top.center(l+w/2,base+8,steps[j],j==beat?colors[j]:Fog);
    }
    Text call,one,two;
    const bool killed=f.hit>=s.life;
    switch(beat) {
    case 0: {
        call<<s.path.len<<" 格";
        if(f.kills)call<<"   破蟹 "<<f.kills;
        if(f.combo)call<<"   续连 "<<f.combo;
        for(int j=0;j<Colors;++j)if(f.kinds[j])one<<names[j]<<" "<<f.kinds[j]<<"  ";
        two<<"船体 "<<s.hp<<"    "<<foes[r.enemy].name<<" "<<s.life;
        break;
    }
    case 1:
        call<<"直伤 "<<f.hit;
        one<<"总攻击 "<<f.raw+f.used;
        if(f.pierced)one<<"   贯穿";
        if(f.used)one<<"   破蟹 -"<<f.used;
        if(s.report.amount[Report::Hit][Report::Breach])one<<"   含凿壳 +"<<ShellBonus;
        if(f.plating)one<<"   护甲 -"<<f.plating;
        else one<<"   护甲未吸收";
        two<<foes[r.enemy].name<<"   "<<s.life<<" → "<<hi(0,s.life-f.hit);
        if(f.bypassed)two<<"   已绕甲";
        else if(f.absorbed)two<<"   增援甲 -"<<f.absorbed;
        else if(f.unload)two<<"   已卸甲";
        break;
    case 2:
        if(killed) {
            call<<"敌人已击沉";
            one<<"直伤已经致命，本轮免受反击";
            two<<"海兽和甲板蟹都无法再攻击";
        }else {
            const int earlier=s.attack+s.crabs*s.claw;
            const int saved=earlier-f.incoming-f.kills*s.claw;
            call<<"来袭 "<<earlier<<" → "<<f.incoming;
            one<<foes[r.enemy].name<<" "<<s.attack<<"   甲板蟹 "<<s.crabs<<" × "<<s.claw;
            two<<"破蟹减 "<<f.kills*s.claw<<"   化招减 "<<saved;
            if(f.pincer)two<<"   夺攻 "<<f.stolenAttack<<" 夹击 +"<<f.pincer;
            else if(f.stolenAttack)two<<"   含夺攻 "<<f.stolenAttack;
            else if(f.rageBroken)two<<"   打断重压";
            else if(f.parried)two<<"   重钳反弹";
            else if(f.unload)two<<"   卸甲";
        }
        break;
    case 3:
        call<<"格挡 "<<f.blocked<<"   受伤 "<<f.hurt;
        one<<"来袭 "<<f.incoming<<"   总盾 "<<f.shield<<"   反击 "<<f.counter;
        if(f.parried)one<<"  含反弹 "<<f.parried;
        two<<"修复 +"<<f.heal<<"   船体 "<<s.hp<<" → "<<f.hull;
        if(f.insured)two<<"  海险救起";
        else if(f.rescued)two<<"  返魂钟救起";
        else if(f.reserve)two<<"  留盾 "<<f.reserve;
        break;
    default:
        if(!f.hull)call<<"船体沉没";
        else if(!f.foe)call<<(killed?"直伤击沉":"反击击沉");
        else if(s.life<f.foe)call<<"敌方净回血 "<<f.foe-s.life;
        else call<<"敌方失血 "<<s.life-f.foe;
        one<<"船体 "<<s.hp<<" → "<<f.hull<<"   敌方 "<<s.life<<" → "<<f.foe;
        if(f.drained)one<<"  含吸潮 +"<<f.drained;
        two<<"金币 "<<s.gold<<" → "<<f.coins;
        if(s.bonusHp || s.bonusGold)two<<"   战后另加  修复 "<<s.bonusHp<<"   金币 "<<s.bonusGold;
        else if(f.cost || f.charge) {
            two<<"   法力 "<<s.mana<<" → "<<f.nextMana;
            if(f.cost)two<<"  "<<r.spell().name<<" "<<spellTiers[f.spellTier()];
        }
        else if(f.spawn)two<<"   新蟹登船";
        else if(f.recovered)two<<"   含追回 "<<f.recovered;
        else if(f.stolen)two<<"   含掠夺 -"<<f.stolen;
        break;
    }
    int pad=(top.h-base-111)/3;
    top.center(mid,base+32+pad,call,colors[beat],2);
    top.center(mid,base+65+2*pad,one,Paper);
    top.center(mid,base+86+3*pad,two,Fog);
    board();
}
} // namespace mh
