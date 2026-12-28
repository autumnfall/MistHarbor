#include "render.hpp"

namespace {
using namespace mh;
App app;
uint8_t save[SaveSize];
char report[CsvCapacity];
Ink screen[Layout::Width*Layout::MaxHeight];
}
#define WEB(name) extern "C" __attribute__((export_name(#name)))
WEB(boot) void boot(uint32_t seed) {
    app.seed=seed?seed:1;
}
WEB(resize) int resize(int h) {
    app.resize(h);
    return h?app.layout.top+app.layout.height:480;
}
WEB(touch) void touch(int type,int x,int y) {
    if(unsigned(type)<=unsigned(Touch::Cancel))app.touch(Touch(type),x,y);
}
WEB(key) void key(int k) {
    if(unsigned(k)<=unsigned(Key::Cast))app.key(Key(k));
}
WEB(frame) const Ink* frame(uint32_t now) {
    app.tick(now);
    if(app.layout.dual) {
        Canvas c{screen,400,480};
        c.clear(Deep);
        render(app,{screen,400,240},{screen+240*400+40,320,240,400});
    } else renderPhone(app,screen);
    return screen;
}
WEB(csv) const char* csv() {return report;}
WEB(csvLength) int csvLength() {return app.game.csv(report,CsvCapacity);}
WEB(slot) uint8_t* slot() { return save; }
WEB(load) bool load() { return app.load(save,sizeof save); }
WEB(transfer) int transfer() { return int(app.transfer); }
WEB(pendingCopy) bool pendingCopy() { return app.pendingCopy(save,sizeof save); }
WEB(complete) void complete(int result,int length) {
    app.transferResult(TransferResult(result),save,length);
}
WEB(dirty) bool dirty() { return app.dirty; }
WEB(store) bool store() { return encode(app.game,save,sizeof save); }
WEB(saved) void saved(int ok) { app.saved(ok!=0); }
WEB(hit) int hit(int x,int y) {
    y-=app.layout.offset();
    if(app.fighting() && app.layout.cell(x,y)>=0)return 2;
    int i=app.buttons().hit(x,y);
    return i<0?0:1;
}
WEB(sound) int sound() {return app.audioCommand();}
WEB(noSound) void noSound() {app.audioUnavailable();}
WEB(sample) const int16_t* sample(int index) {return unsigned(index)<Clips?sounds[index].samples:nullptr;}
WEB(samples) int samples(int index) {return unsigned(index)<Clips?sounds[index].length:0;}
WEB(rate) int rate() {return SampleRate;}
WEB(page) int page() { return int(app.page); }
WEB(stage) int stage() { return int(app.current().run.stage); }
