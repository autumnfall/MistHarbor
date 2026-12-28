#pragma once
#include "app.hpp"
#include "art.hpp"

namespace mh {
using Ink=uint32_t;
// RGBA byte order for both the Android bitmap and the browser's ImageData.
constexpr Ink rgb(uint32_t v) {
    return 0xff000000 | ((v&255)<<16) | (v&0xff00) | ((v>>16)&255);
}
constexpr Ink Deep=rgb(0x071422),Sea=rgb(0x0c2032),Panel=rgb(0x123149),Edge=rgb(0x366279),
    Fog=rgb(0xabcbd4),Paper=rgb(0xfff5d6),Gold=rgb(0xffd16b),Brass=rgb(0xae713c),
    Mint=rgb(0x77f1c6),Coral=rgb(0xff8973),Sky=rgb(0x84d9ff),Lilac=rgb(0xd5b3ff);
constexpr Ink Accent[]={Coral,Sky,Gold,Mint,Coral};
constexpr Ink CaptainInk[]={Coral,Sky,Mint};

class Text {
    char s[192]={};
    int pos=0;
public:
    explicit Text(const char* first="") { *this<<first; }
    Text& operator<<(const char* msg);
    Text& operator<<(int number);
    operator const char*() const { return s; }
};
int textWidth(const char* s);

struct Canvas {
    Ink* px;
    int w,h,stride;
    Canvas(Ink* data,int width,int height,int step=0):
        px(data),w(width),h(height),stride(step?step:width) {}
    void dot(int x,int y,Ink c) const {
        if(unsigned(x)<unsigned(w) && unsigned(y)<unsigned(h))px[y*stride+x]=c;
    }
    void fill(int x,int y,int width,int height,Ink c) const;
    void clear(Ink c) const { fill(0,0,w,h,c); }
    void line(int x,int y,int endX,int endY,Ink c,int weight=1) const;
    void star(int x,int y,Ink c,int radius=3) const;
    void diamond(int x,int y,int radius,Ink c) const;
    void plate(Rect b,Ink color,int corner=3) const;
    void box(Rect b,Ink bg,Ink border,int corner=3) const;
    void center(int x,int y,const char* s,Ink color=Paper,int scale=1) const;
    void right(int x,int y,const char* s,Ink color=Paper,int scale=1) const;
    void text(int x,int y,const char* s,Ink color=Paper,int scale=1) const;
    void shadow(int x,int y,const char* s,Ink color=Paper,int scale=1) const;
    void image(const Art& art,int x,int y,int width,int height,Ink flash=0) const;
    void icon(int i,int cx,int cy,int size) const { image(icons[i],cx-size/2,cy-size/2,size,size); }
    void edge(int y) const;
    void surface() const;
};
} // namespace mh
