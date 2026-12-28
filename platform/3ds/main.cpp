#include <3ds.h>
#include <sys/stat.h>
#include <string.h>
#include "render.hpp"
#include "files.hpp"

namespace {
using namespace mh;
App app;
Ink upper[400*240],lower[320*240];
Files files{"sdmc:/3ds/MistHarbor/voyage.sav","sdmc:/3ds/MistHarbor/voyage.prev",
            "sdmc:/3ds/MistHarbor/voyage.tmp"};
Files exported{"sdmc:/3ds/MistHarbor/export.sav","sdmc:/3ds/MistHarbor/export.prev",
               "sdmc:/3ds/MistHarbor/export.tmp"};
Files table{"sdmc:/3ds/MistHarbor/voyages.csv","sdmc:/3ds/MistHarbor/voyages.prev.csv",
            "sdmc:/3ds/MistHarbor/voyages.tmp"};
Files recovery{"sdmc:/3ds/MistHarbor/before.sav","sdmc:/3ds/MistHarbor/before.prev",
               "sdmc:/3ds/MistHarbor/before.tmp"};
bool pen=false;
int lastX=0,lastY=0;
bool redraw=true;

// Keep DSP initialization lazy. An unavailable audio driver must never
// prevent starting, saving or resuming a voyage.
struct Mixer {
    bool active=false,dsp=false,playing[Clips]={};
    int channels[2]={-1,-1};
    int channel(int id) const {return channels[id!=Theme];}
    bool open() {
        if(R_SUCCEEDED(ndspInit())) {
            dsp=active=true;
            ndspSetOutputMode(NDSP_OUTPUT_STEREO);
            return true;
        }
        // Some homebrew environments expose the original sound channels
        // instead of a DSP service. Use only channels allocated to this client.
        if(R_FAILED(csndInit()))return false;
        int available=0;
        for(int i=0;i<32 && available<2;++i)
            if(csndChannels&(1u<<i))channels[available++]=i;
        if(available==2){ active=true;return true; }
        csndExit();
        return false;
    }
    void stop(int id) {
        if(!playing[id])return;
        if(dsp)ndspChnWaveBufClear(id);
        else {
            CSND_SetPlayState(channel(id),0);
            csndExecCmds(true);
        }
        playing[id]=false;
    }
    ndspWaveBuf wave[Clips]={};
    void close() {
        if(!active)return;
        for(int i=0;i<Clips;++i)stop(i);
        if(dsp)ndspExit();else csndExit();
        for(auto& w:wave)if(w.data_vaddr)linearFree(const_cast<void*>(w.data_vaddr));
        *this=Mixer{};
    }
    bool play(int id) {
        auto& w=wave[id];
        if(!w.data_vaddr) {
            const size_t bytes=sounds[id].length*sizeof(int16_t);
            auto* data=linearAlloc(bytes);
            if(!data)return false;
            memcpy(data,sounds[id].samples,bytes);
            if(dsp)DSP_FlushDataCache(data,bytes);
            else GSPGPU_FlushDataCache(data,bytes);
            w.data_vaddr=data;
            w.nsamples=sounds[id].length;
            w.looping=id==Theme;
            if(dsp) {
                ndspChnReset(id);
                ndspChnSetFormat(id,NDSP_FORMAT_MONO_PCM16);
                ndspChnSetRate(id,SampleRate);
                ndspChnSetInterp(id,NDSP_INTERP_LINEAR);
                float mix[12]={1.0f,1.0f};
                ndspChnSetMix(id,mix);
            }
        }
        if(dsp)ndspChnWaveBufAdd(id,&w);
        else {
            auto* data=const_cast<void*>(w.data_vaddr);
            const u32 flags=SOUND_FORMAT_16BIT|(id?SOUND_ONE_SHOT:SOUND_REPEAT);
            if(R_FAILED(csndPlaySound(channel(id),flags,SampleRate,1.f,0.f,data,data,w.nsamples*2)))return false;
        }
        playing[id]=true;
        return true;
    }
    void update(int command) {
        if(!active) {
            if(!command)return;
            if(!open()){app.audioUnavailable();return;}
        }
        const int cue=command>>8;
        for(int i=0;i<Clips;++i)if(playing[i] && (i?!(command&Effects) || cue!=0:!(command&Music))) {
            stop(i);
        }
        if(((command&Music) && !playing[Theme] && !play(Theme)) || (cue && !play(cue))) {
            close();app.audioUnavailable();
        }
    }
} mixer;

void present(gfxScreen_t screen,const Ink* src,int width) {
    auto* out=reinterpret_cast<uint32_t*>(gfxGetFramebuffer(screen,GFX_LEFT,nullptr,nullptr));
    // LCDs are rotated and store ABGR. Work in strips to keep both sides cacheable.
    for(int by=0;by<240;by+=8)for(int x=0;x<width;++x) {
        uint32_t* dst=out+x*240+239-by;
        for(int i=0;i<8;++i)dst[-i]=__builtin_bswap32(src[(by+i)*width+x]);
    }
}
void lifecycle(APT_HookType event,void*) {
    pen=false;
    app.cancel();
    redraw=true;
    if(event==APTHOOK_ONSUSPEND || event==APTHOOK_ONSLEEP || event==APTHOOK_ONEXIT) {
        if(!mixer.dsp)mixer.update(0);
        files.flush(app);
    }
}
void input(u32 down,u32 repeat,u32 held) {
    if(held&KEY_TOUCH) {
        touchPosition t{};
        hidTouchRead(&t);
        lastX=t.px;lastY=t.py;
        app.touch(pen?Touch::Move:Touch::Down,lastX,lastY);
        pen=true;
    } else if(pen) {
        pen=false;
        app.touch(Touch::Up,lastX,lastY);
    } else {
        if(repeat&KEY_UP)app.key(Key::Up);
        if(repeat&KEY_DOWN)app.key(Key::Down);
        if(repeat&KEY_LEFT)app.key(Key::Left);
        if(repeat&KEY_RIGHT)app.key(Key::Right);
        if(down&KEY_START)app.key(Key::Start);
        else if(down&KEY_B)app.key(Key::B);
        else if(down&KEY_A)app.key(Key::A);
        else if(down&KEY_X)app.key(Key::X);
        else if(down&KEY_Y)app.key(Key::Y);
        else if(down&KEY_L)app.key(Key::Cast);
        else if(down&KEY_R)app.key(Key::Commit);
    }
}
}

int main() {
    gfxInit(GSP_RGBA8_OES,GSP_RGBA8_OES,false);
    gfxSet3D(false);
    hidSetRepeatParameters(22,6);
    mkdir("sdmc:/3ds",0777);
    mkdir("sdmc:/3ds/MistHarbor",0777);
    app.seed=uint32_t(osGetTime()^svcGetSystemTick());
    app.tick(uint32_t(osGetTime()));
    app.resize(0);
    app.sdCard=true;
    const auto loaded=files.restore(app);
    if(loaded==Files::Status::Backup || loaded==Files::Status::Damaged)
        app.recoveryNotice(loaded==Files::Status::Backup);
    aptHookCookie hook{};
    aptHook(&hook,lifecycle,nullptr);
    uint32_t last=0,lastWrite=0;
    while(aptMainLoop()) {
        hidScanInput();
        u32 down=hidKeysDown(),held=hidKeysHeld(),repeat=hidKeysDownRepeat()|down;
        if((down&KEY_SELECT) && app.page==Page::Home)break;
        app.tick(uint32_t(osGetTime()));
        bool activity=repeat || pen || (held&KEY_TOUCH);
        if(activity)input(down,repeat,held);
        if(app.transfer!=Transfer::None)
            files.transfer(app,"sdmc:/3ds/MistHarbor/import.sav",exported,recovery,&table);
        mixer.update(app.audioCommand());
        if(app.dirty && (!app.saveError || app.now-lastWrite>=3000)) {
            files.flush(app);lastWrite=app.now;
        }
        bool animating=app.animating();
        if(redraw || activity || app.now-last>=(animating?30u:75u)) {
            render(app,{upper,400,240},{lower,320,240});
            present(GFX_TOP,upper,400);
            present(GFX_BOTTOM,lower,320);
            gfxFlushBuffers();
            gfxSwapBuffers();
            last=app.now;redraw=false;
        }
        gspWaitForVBlank();
    }
    files.flush(app);
    aptUnhook(&hook);
    mixer.close();
    gfxExit();
    return 0;
}
