#include "view.hpp"

namespace mh {
namespace {
int bob(uint32_t time) {
    static constexpr int shifts[12]={0,1,2,2,2,1,0,-1,-2,-2,-2,-1};
    return shifts[(time/140)%12];
}
// Keep the eclipse round, even in the short gap above the combat meters.
// Stretch only the outer clouds so both shores and the water stay in frame.
void eclipseSea(Canvas c) {
    const auto& art=seas[8];
    const int size=hi(1,lo(c.w,c.h*16/10));
    const int crop=limit((size*38-c.h*34)/100,0,hi(0,size-c.h));
    const int center=c.h*3<c.w?c.w/3:c.w/2;
    const int radius=size/5;
    int source[400];
    if(c.w>400 || c.h>size) {
        const int edge=hi(size,hi(c.w,c.h));
        c.image(art,(c.w-edge)/2,-(edge-c.h)/2,edge,edge);
        return;
    }
    for(int x=0;x<c.w;++x) {
        const int d=dist(x,center),span=x<center?center:c.w-center;
        const int u=d<=radius?d*art.w/size:
            art.w/5+(d-radius)*(art.w/2-art.w/5)/(span-radius);
        source[x]=limit(art.w/2+(x<center?-u:u),0,art.w-1);
    }
    for(int y=0;y<c.h;++y) {
        auto row=art.pixels+(y+crop)*art.h/size*art.w;
        for(int x=0;x<c.w;++x)c.px[y*c.stride+x]=row[source[x]];
    }
}
void ripples(Canvas c,int y,int h,int sky,uint32_t now) {
    // Crop the scene, keeping the waterline in view on short and tall displays.
    Canvas clip{c.px+y*c.stride,c.w,h,c.stride};
    if(sky==4)eclipseSea(clip);
    else if(h*2>=c.w) {
        int size=hi(c.w,h);
        int crop=(size-h)*63/100;
        if(!sky && h*5>=c.w*3)crop=lo(crop,size*14/100);
        clip.image(seas[sky+4],(c.w-size)*(sky?5:9)/10,-crop,size,size);
    } else {
        int width=hi(c.w,h*3);
        int height=hi(h,c.w/3);
        clip.image(seas[sky],(c.w-width)/2,-(height-h)*3/5,width,height);
    }
    for(int i=0;i<19;++i) {
        uint32_t t=now/60+i*13;
        int x=(i*83+int(t/2))%c.w;
        int yy=y+h-2-(i*31%hi(1,h/5));
        int len=1+dist(int(t%12),6);
        c.fill(x,yy,len,1,sky==0 || sky==2?rgb(0xf9c997):rgb(0xacf6ee));
        if(t%28<7 && yy<y+h-4)c.star(x,yy,Paper,2);
    }
}
void splash(Canvas c,int x,int y,int size,Ink color) {
    for(int d=-1;d<=1;d+=2) {
        c.line(x+d*size,y-2,x+d*size/2,y-size/2,color,2);
        c.line(x+d*(size-4),y-5,x+d*(size-2),y-10,Paper);
        c.star(x+d*size*3/4,y-3,Paper);
    }
}
}

void View::ocean(int y,int h,int backdrop,bool ship,int foe,bool attack) const {
    const int w=top.w;
    const bool playback=a.page==Page::Replay;
    const uint32_t clock=playback?uint32_t(a.replay.elapsed):a.now;
    ripples(top,y,h,backdrop,clock);
    const int size=limit(h-5,20,foe>=0?lo(134,w/3):150);
    const int base=y+h-lo(10,h/14), x1=foe>=0?w/5:w/2, x2=w-w/5;
    const bool recent=attack && (playback || a.strike.active(a.now));
    const int t=playback?a.replay.frame():recent?int(a.now-a.strike.at):int(Strike::Duration);
    const auto& f=a.strike.result;
    int recoil=recent && f.hit && t<160?4-t/40:0;
    bool incoming=recent && f.incoming && t>=340 && t<590;
    if(ship) {
        int x=x1-recoil-(incoming&&f.hurt?bob(t*16):0);
        int height=size*9/10;
        int by=base-height+bob(clock);
        top.image(actors[0],x-size/2,by,size,height,
            incoming && f.hurt && t<438?Coral:0);
        if(incoming&&f.blocked)top.icon(1,x+size/3,base-height/2,size/2);
        if(incoming)splash(top,x,base-8,size/2,Sky);
    }
    if(foe<0)return;
    bool impact=recent && ((f.hit && t>=150 && t<284) || (f.counter && t>=570 && t<707));
    bool gone=attack && !r.life && (!recent || t>(f.counter?680:280));
    int sink=gone?limit((t-(f.counter?680:280))/4,0,size):0;
    if(gone && !recent)sink=size;
    const bool lunge=recent && f.incoming && t>=155 && t<355;
    int x=x2+(impact?3:0)-(lunge?(100-dist(255,t))*size/650:0);
    if(sink<size) {
        Canvas oceanOnly{top.px+y*top.stride,w,h,top.stride};
        oceanOnly.image(actors[foe+1],x-size/2,base-y-size+bob(clock+650)+sink,
                        size,size,impact && t%100<57?Paper:0);
    }
    if(impact || (gone && sink<size))splash(top,x,base-4,size/2,Paper);
    if(recent)exchangeEffects({top.px+y*top.stride,w,h,top.stride},a.strike,r.captain,x1,x2,base-y,size,t);
}

void View::strip(const char* label,bool showDay) const {
    Canvas c=top;
    c.fill(0,0,c.w,26,Deep);
    c.image(faces[r.captain],5,3,20,20);
    c.text(31,7,captains[r.captain].name,CaptainInk[r.captain]);
    Text name;
    if(showDay)name<<r.day+1<<"/"<<r.stops()<<"  ";
    name<<label;
    if(!a.message() && !a.saveError && a.transfer==Transfer::None)c.center(c.w/2,7,name,Paper);
    c.right(c.w-8,7,Text(a.page==Page::Replay?"起手 ":"持有 ")<<(a.page==Page::Replay?a.strike.gold:r.gold)<<" 金",Gold);
    c.fill(0,25,c.w,1,Edge);
}
int attributes(Canvas c,int y,Stats values,int hp,const Run* boosts,bool showMana) {
    const int d=(c.w-80)/4;
    const bool mana=boosts?boosts->manaRules():showMana;
    const char* labels[]={"炮击","护盾","修理",mana?"法力":"金币"};
    bool enhanced=boosts && mana && boosts->coinBoost();
    if(boosts)for(auto kind:StatOrder)enhanced|=boosts->segmentBonus(kind)>0;
    const int h=enhanced?36:22,mid=y+h/2-1;
    c.fill(0,y,c.w,h,Panel);
    for(int i=0;i<4;i++) {
        const Piece kind=StatOrder[i];
        const bool first=kind==Coin && mana;
        const int x=i*d+d/2,bonus=boosts?(first?boosts->coinBoost():boosts->segmentBonus(kind)):0;
        if(bonus) {
            c.fill(i*d,y,d-1,h-1,rgb(0x163d46));
            c.center(x,y+19,Text(first?"首段 +":"每段 +")<<bonus,Mint);
            c.fill(i*d+4,y+h-2,d-9,1,Mint);
        }
        const int cy=bonus?y+9:mid;
        c.icon(kind,x-26,cy,d>=80?17:15);
        c.text(x-16,cy-6,Text(labels[i])<<values.perTile(kind)<<"/枚",Accent[kind]);
        c.fill((i+1)*d-1,y+5,1,h-11,Edge);
    }
    c.center(c.w-40,mid-6,Text("船体 ")<<hp<<"/"<<values.hull,Paper);
    c.fill(0,y+h-1,c.w,1,Deep);
    return y+h;
}
void wheel(Canvas c,int x,int y,int size,Ink color) {
    // An eight-spoke compass rose.
    for(int d=-1;d<=1;d+=2) {
        c.line(x-size*2/3,y+size*2/3*d,x+size*2/3,y-size*2/3*d,color,2);
        c.diamond(x+size*d,y,2,color);
        c.diamond(x,y+size*d,2,color);
    }
    c.diamond(x,y,size*2/3,Deep);
    c.diamond(x,y,size/2,color);
    c.diamond(x,y,size/2-2,Deep);
    c.star(x,y,color,size);
    c.diamond(x,y,2,Paper);
}
void pageTitle(Canvas c,int y,const char* label,Ink ink) {
    int mid=c.w/2;
    int d=textWidth(label)+14;
    c.center(mid,y,label,ink,2);
    for(int i=-1;i<=1;i+=2) {
        c.diamond(mid+i*d,y+11,3,ink);
        c.fill(mid+i*d+(i<0?-32:7),y+11,25,1,Brass);
    }
}

void plaque(Canvas c,Rect b,bool lit,bool down,bool enabled,bool primary) {
    Ink border=!enabled?rgb(0x335064):lit?Paper:primary?Gold:rgb(0x467790);
    Ink fill=!enabled?rgb(0x112637):primary?rgb(0xf3b754):lit?rgb(0x215362):rgb(0x173d56);
    Ink cap=!enabled?rgb(0x213549):primary?rgb(0xffe495):lit?Mint:rgb(0x35617a);
    c.plate({b.x,b.y+2,b.w,b.h},Deep,5);
    c.plate(b,border,5);
    int k=lit?2:1;
    c.plate({b.x+k,b.y+k,b.w-k*2,b.h-k*2},enabled?
        (primary?rgb(0xb26033):rgb(0x0a2237)):Deep,4);
    c.plate({b.x+k,b.y+k+(down?2:0),b.w-2*k,b.h-2*k-3},fill,4);
    c.fill(b.x+5,b.y+k+(down?2:0),b.w-10,1,cap);
    if(lit && enabled) {
        c.fill(b.x+4,b.y+4,5,1,Paper);
        c.fill(b.x+b.w-9,b.y+b.h-5,5,1,Paper);
    }
}

void render(const App& app,Canvas top,Canvas lower) {
    View v{app,top,lower};
    top.clear(Sea);lower.surface();
    if(app.page==Page::Sailing)v.voyage();
    else if(app.page==Page::Debrief)v.combat(true);
    else v.menu();
    v.buttons();
    if(!app.layout.dual)lower.fill(0,0,lower.w,1,Brass);
    const char* note=app.message();
    if(!note && app.transfer!=Transfer::None)note="正在处理存档";
    if(!note && app.saveError)note="未能保存进度，请检查可用空间";
    if(note) {
        int width=lo(top.w-4,textWidth(note)+24);
        top.box({(top.w-width)/2,2,width,22},Deep,Gold);
        top.center(top.w/2,7,note,Gold);
    }
}
void renderPhone(const App& app,Ink* pixels,int stride) {
    const auto& l=app.layout;
    render(app,{pixels,l.width,l.top,stride},{pixels+l.top*stride,l.width,l.height,stride});
}
void badge(Canvas c,bool banner) {
    ripples(c,0,c.h,banner?0:1,0);
    int size=banner?c.h*2/3:c.w;
    c.image(actors[0],(c.w-size)/2,c.h-size,size,size);
    if(banner)c.shadow(c.w/2,8,"雾港猎团",Gold,3);
}
} // namespace mh
