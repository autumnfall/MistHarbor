#pragma once
#include "render.hpp"

namespace mh {
constexpr Piece StatOrder[]={Shot,Ward,Fix,Coin};
struct View {
    const App& a;
    const Game& g;
    const Run& r;
    Canvas top,lower;
    const bool ds;
    Links links;
    View(const App& app,Canvas first,Canvas second):
        a(app),g(app.current()),r(app.page==Page::DeckChoice && app.sheet?app.preview:g.run),top(first),lower(second),ds(app.layout.dual) {
        if((app.fighting() || app.page==Page::DeckChoice) && !app.suggested && !app.tracing() && !app.outside && !app.inspectingCrab())
            links=r.links(app.path);
    }
    int sky() const { return r.dark() && r.atGate()?4:r.sector()+1; }
    void ocean(int y,int h,int backdrop,bool ship=false,int foe=-1,bool attack=false) const;
    void strip(const char* label,bool showDay=true) const;
    void combat(bool receipt) const;
    void board() const;
    void cascade(int elapsed) const;
    void title() const;
    void medals() const;
    void logbook() const;
    void menu() const;
    void voyage() const;
    void guide() const;
    void details() const;
    void manifest() const;
    void review() const;
    void replay() const;
    void orders() const;
    void facilities() const;
    void camp() const;
    void insuranceNotice() const;
    void outlook(int y,int h,int image) const;
    void buttons() const;
    void card(const Button& b,bool lit) const;
};
void exchangeEffects(Canvas sea,const Strike& strike,const Run& run,int ship,int foe,int base,int size,int elapsed);
void plaque(Canvas c,Rect rect,bool lit,bool down,bool enabled,bool primary=false);
void pageTitle(Canvas c,int y,const char* label,Ink ink=Gold);
int attributes(Canvas c,int y,Stats values,int hp,const Run* boosts=nullptr,bool showMana=true);
void itemArt(Canvas c,int item,int x,int y,int size);
void wheel(Canvas c,int x,int y,int size,Ink color);
} // namespace mh
