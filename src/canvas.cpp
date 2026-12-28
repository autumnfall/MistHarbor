#include "canvas.hpp"

namespace mh {
namespace {
struct Glyph { uint16_t code,advance,rows[12]; };
const Glyph font[]={
#include "glyphs.inc"
};
const Glyph& next(const char*& str) {
    unsigned code=uint8_t(*str++);
    if(code<127 && code>=32)return font[code-32];
    if(code>=0xc0) {
        int n=code>=0xe0?2:1;
        code&=n==2?15:31;
        while(n-- && *str)code=(code<<6)|(uint8_t(*str++)&63);
    }
    int a=95,b=sizeof font/sizeof *font;
    while(a<b) {
        int m=(a+b)/2;
        if(font[m].code==code)return font[m];
        if(font[m].code<code)a=m+1;else b=m;
    }
    return font['?'-32];
}
}
Text& Text::operator<<(const char* msg) {
    while(*msg && pos<int(sizeof s)-1)s[pos++]=*msg++;
    s[pos]=0;
    return *this;
}
Text& Text::operator<<(int number) {
    char tmp[12];
    int i=sizeof tmp;
    tmp[--i]=0;
    unsigned n=number<0?0u-unsigned(number):unsigned(number);
    do {tmp[--i]=char('0'+n%10);n/=10;}while(n);
    if(number<0)*this<<"-";
    return *this<<(tmp+i);
}
int textWidth(const char* s) {
    int width=0;
    while(*s)width+=next(s).advance;
    return width;
}
void Canvas::text(int x,int y,const char* s,Ink color,int scale) const {
#ifdef MH_CHECK_TEXT
    extern void checkText(Canvas,int,int,const char*,int);
    checkText(*this,x,y,s,scale);
#endif
    while(*s) {
        const Glyph& g=next(s);
        for(int j=0;j<12;++j) {
            uint16_t bits=g.rows[j];
            for(int i=0;bits;++i,bits=uint16_t(bits<<1))if(bits&0x8000) {
                if(scale==1)dot(x+i,y+j,color);
                else fill(x+i*scale,y+j*scale,scale,scale,color);
            }
        }
        x+=g.advance*scale;
    }
}
void Canvas::center(int x,int y,const char* s,Ink color,int scale) const {
    text(x-textWidth(s)*scale/2,y,s,color,scale);
}
void Canvas::right(int x,int y,const char* s,Ink color,int scale) const {
    text(x-textWidth(s)*scale,y,s,color,scale);
}
void Canvas::shadow(int x,int y,const char* s,Ink color,int scale) const {
    center(x-1,y,s,Deep,scale);center(x+1,y,s,Deep,scale);
    center(x,y-1,s,Deep,scale);center(x,y+1,s,Deep,scale);
    center(x,y+2,s,Deep,scale);center(x,y,s,color,scale);
}

void Canvas::fill(int x,int y,int width,int height,Ink c) const {
    int x1=lo(w,x+width),y1=lo(h,y+height);
    x=hi(x,0);y=hi(y,0);
    if(x1<=x || y1<=y)return;
    for(int j=y;j<y1;++j) {
        Ink* row=px+j*stride;
        for(int i=x;i<x1;++i)row[i]=c;
    }
}
void Canvas::line(int x,int y,int endX,int endY,Ink c,int weight) const {
    int dx=dist(x,endX),dy=-dist(y,endY);
    int sx=x<endX?1:-1,sy=y<endY?1:-1,e=dx+dy;
    for(;;) {
        if(weight==1)dot(x,y,c);
        else fill(x-weight/2,y-weight/2,weight,weight,c);
        if(x==endX && y==endY)break;
        int e2=e*2;
        if(e2>=dy){e+=dy;x+=sx;}
        if(e2<=dx){e+=dx;y+=sy;}
    }
}
void Canvas::star(int x,int y,Ink c,int r) const {
    fill(x-r+1,y,2*r-1,1,c);
    fill(x,y-r,1,2*r+1,c);
    if(r>=4)fill(x-1,y-1,3,3,c);
    dot(x,y,Paper);
}
void Canvas::diamond(int x,int y,int radius,Ink c) const {
    for(int j=-radius;j<=radius;++j) {
        int d=radius-dist(0,j);
        fill(x-d,y+j,2*d+1,1,c);
    }
}
void Canvas::plate(Rect b,Ink c,int corner) const {
    const int k=limit(corner,0,lo(b.h,b.w)/2);
    fill(b.x,b.y+k,b.w,b.h-2*k,c);
    for(int i=0;i<k;++i) {
        int n=k-i;
        fill(b.x+n,b.y+i,b.w-2*n,1,c);
        fill(b.x+n,b.y+b.h-i-1,b.w-2*n,1,c);
    }
}
void Canvas::box(Rect b,Ink bg,Ink border,int corner) const {
    plate(b,border,corner);
    plate({b.x+1,b.y+1,b.w-2,b.h-2},bg,hi(0,corner-1));
}
void Canvas::image(const Art& art,int x,int y,int width,int height,Ink flash) const {
    if(width<=0||height<=0)return;
    const int left=hi(0,-x),top=hi(0,-y),endX=lo(w-x,width),endY=lo(h-y,height);
    if(left>=endX || top>=endY)return;
    // Fixed point sampling keeps the inner loop free of division on the original 3DS.
    int stepX=(art.w<<16)/width,stepY=(art.h<<16)/height;
    for(int j=top;j<endY;++j) {
        Ink* row=px+(j+y)*stride+(x+left);
        const Ink* from=art.pixels+(((stepY>>1)+j*stepY)>>16)*art.w;
        int u=(stepX>>1)+left*stepX;
        for(int i=left;i<endX;++i,u+=stepX,++row) {
            Ink c=from[u>>16];
            if(c)*row=flash?flash:c;
        }
    }
}
void Canvas::edge(int y) const {
    fill(0,y-1,w,3,Deep);
    fill(0,y,w,1,Brass);
    for(int i=-1;i<=1;i+=2) {
        int x=w/2+i*10;
        diamond(x,y,2,Gold);
        fill(x+3*i-(i<0?21:0),y,21,1,Gold);
    }
    diamond(w/2,y,5,Deep);
    diamond(w/2,y,3,Gold);
    dot(w/2,y,Paper);
}
void Canvas::surface() const {
    clear(Sea);
    for(int y=0;y<h;y+=24) {
        fill(0,y,w,1,rgb(0x10283c));
        for(int x=(y%48?8:28);x<w;x+=52) {
            fill(x,y+11,8,1,rgb(0x112c40));
            fill(x+4,y+13,12,1,rgb(0x10293b));
        }
    }
}
} // namespace mh
