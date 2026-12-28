// Silent, real-time sample of a genuine drill in the shared 3DS renderer.
// Only the inputs and the clock are scripted. No altered tiles or numbers.
#include "render.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
using namespace mh;

int main(int argc,char** argv) {
    assert(argc==2);
    static Ink image[400*480];
    App a;
    a.resize(0);
    a.tick(1000);
    a.key(Key::Down);a.key(Key::A);
    assert(a.page==Page::Select && a.training);
    a.key(Key::Down);a.key(Key::X);
    a.key(Key::Down);a.key(Key::Right);
    assert(a.target==3 && a.who==Warden);
    a.key(Key::A);a.key(Key::X);a.key(Key::A);
    auto& r=a.drill.run;
    assert(a.fighting() && r.action()==Slam && r.round==1);
    a.tick(3200);
    FILE* output=std::fopen(argv[1],"wb");
    assert(output);
    int frames=0;
    auto record=[&](int count) {
        for(int i=0;i<count;++i) {
            Canvas top{image,400,240},bot{image+400*240+40,320,240,400};
            Canvas{image+400*240,400,240}.clear(Deep);
            render(a,top,bot);
            assert(std::fwrite(image,1,sizeof image,output)==sizeof image);
            a.tick(a.now+50);
            ++frames;
        }
    };
    record(21);
    a.key(Key::X);
    auto f=r.preview(a.path);
    assert(f.valid() && f.parried==Rebound && f.hull);
    record(20);
    a.key(Key::Down);assert(a.tracing());
    while(!a.completeTrace()){a.key(Key::Y);record(4);}
    record(12);
    a.key(Key::A);assert(r.round==2 && a.fighting());
    record(31);
    const auto suspended=a.drill;
    a.key(Key::Start);record(7);a.key(Key::X);
    assert(a.page==Page::Review);
    record(24);
    a.key(Key::Y);record(140);
    assert(a.page==Page::Replay && !a.replay.running);
    assert(!a.game.audio && !a.dirty && !std::memcmp(&suspended,&a.drill,sizeof suspended));
    assert(std::fclose(output)==0);
    std::printf("%d frames at 20 fps, %d incoming, %d parried, %d blocked, %d counter, %d hull\n",
        frames,f.incoming,f.parried,f.blocked,f.counter,f.hull);
}
