// Headless Libretro integration test. Pass a dedicated, disposable simulation directory.
// No video window, microphone or audio output is opened by this frontend.
#include <libretro.h>
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <map>
#include <string>
#include <vector>
#include <cstdarg>
namespace fs=std::filesystem;
namespace {
std::string root;
bool shutdown=false;
int audioPeak=0;
unsigned soundFrames=0;
int key=-1,penX=-1,penY=-1,width=0,height=0;
std::vector<uint32_t> output;
std::map<std::string,std::string> defaults;
template<class Option>
bool options(const Option* defs) {
    if(!defs)return false;
    for(;defs->key;++defs) {
        const char* value=defs->default_value?defs->default_value:defs->values[0].value;
        if(value)defaults.emplace(defs->key,value);
    }
    return true;
}
void logCore(retro_log_level severity,const char* format,...) {
    if(severity<RETRO_LOG_WARN)return;
    va_list args;
    va_start(args,format);
    std::vfprintf(stderr,format,args);
    va_end(args);
}
bool setting(unsigned id,void* out) {
    switch(id) {
    case RETRO_ENVIRONMENT_GET_LOG_INTERFACE:
        static_cast<retro_log_callback*>(out)->log=logCore;
        return true;
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:
        return *static_cast<retro_pixel_format*>(out)==RETRO_PIXEL_FORMAT_XRGB8888;
    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
    case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
    case RETRO_ENVIRONMENT_GET_CORE_ASSETS_DIRECTORY:
        *static_cast<const char**>(out)=root.c_str();
        return true;
    case RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION:
        *static_cast<unsigned*>(out)=2;return true;
    case RETRO_ENVIRONMENT_GET_LANGUAGE:
        *static_cast<unsigned*>(out)=RETRO_LANGUAGE_ENGLISH;return true;
    case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE:
        *static_cast<bool*>(out)=false;return true;
    case RETRO_ENVIRONMENT_GET_VARIABLE:{
        auto* opt=static_cast<retro_variable*>(out);
        std::string k=opt->key;
        if(k=="citra_graphics_api")opt->value="Software";
        else if(k=="citra_is_new_3ds")opt->value=std::getenv("OLD_3DS")?"Old 3DS":"New 3DS";
        else if(k=="citra_enable_touch_touchscreen")opt->value="enabled";
        else if(k=="citra_enable_mouse_touchscreen"||k=="citra_use_disk_shader_cache")opt->value="disabled";
        else {
            auto it=defaults.find(k);
            if(it==defaults.end())return false;
            opt->value=it->second.c_str();
        }
        return true;
    }
    case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2:
        return options(static_cast<retro_core_options_v2*>(out)->definitions);
    case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2_INTL:
        return options(static_cast<retro_core_options_v2_intl*>(out)->us->definitions);
    case RETRO_ENVIRONMENT_SET_CORE_OPTIONS:
        return options(static_cast<retro_core_option_definition*>(out));
    case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_INTL:
        return options(static_cast<retro_core_options_intl*>(out)->us);
    case RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME:
    case RETRO_ENVIRONMENT_SET_GEOMETRY:
    case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS:
    case RETRO_ENVIRONMENT_SET_VARIABLES:
    case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO:
    case RETRO_ENVIRONMENT_SET_MEMORY_MAPS:
    case RETRO_ENVIRONMENT_SET_SERIALIZATION_QUIRKS:return true;
    case RETRO_ENVIRONMENT_SHUTDOWN:shutdown=true;return true;
    default:return false;
    }
}
int16_t poll(unsigned port,unsigned dev,unsigned index,unsigned id) {
    if(port || index)return 0;
    if(dev==RETRO_DEVICE_JOYPAD && key>=0) {
        if(id==RETRO_DEVICE_ID_JOYPAD_MASK)return 1<<key;
        return int(id)==key;
    }
    if(dev!=RETRO_DEVICE_POINTER || penX<0)return 0;
    if(id==RETRO_DEVICE_ID_POINTER_COUNT || id==RETRO_DEVICE_ID_POINTER_PRESSED)return 1;
    if(id==RETRO_DEVICE_ID_POINTER_X)return (penX+40)*65534/400-32767;
    if(id==RETRO_DEVICE_ID_POINTER_Y)return (penY+240)*65534/480-32767;
    return 0;
}
void frame(const void* data,unsigned w,unsigned h,size_t pitch) {
    if(!data || data==RETRO_HW_FRAME_BUFFER_VALID)return;
    width=int(w);height=int(h);
    output.resize(w*h);
    for(unsigned y=0;y<h;++y) {
        auto row=reinterpret_cast<const uint32_t*>(static_cast<const uint8_t*>(data)+pitch*y);
        for(unsigned x=0;x<w;++x) {
            const auto c=row[x];
            output[w*y+x]=0xff000000 | (c&0xff00) | ((c&255)<<16) | ((c>>16)&255);
        }
    }
}
void step(int count) {
    for(int i=0;i<count && !shutdown;++i)retro_run();
}
void snapshot(const std::string& name) {
    assert(width==400 && height==480);
    auto file="build/frames/az-"+name+".400x480.rgba";
    FILE* f=std::fopen(file.c_str(),"wb");
    assert(f && std::fwrite(output.data(),4,output.size(),f)==output.size());
    std::fclose(f);
    std::printf("captured %s\n",name.c_str());
}
void controls(std::string seq) {
    for(size_t i=0;i<seq.size();) {
        char cmd=seq[i++];
        if(cmd=='@') {
            int n=0;
            assert(std::sscanf(seq.c_str()+i,"%d,%d%n",&penX,&penY,&n)==2);
            i+=n;step(6);continue;
        }
        if(cmd=='.'){step(18);continue;}
        if(cmd=='-'){penX=penY=-1;step(10);continue;}
        auto button=std::string("BYsSUDLRAXlr").find(cmd);
        assert(button!=std::string::npos);
        key=int(button);step(5);key=-1;step(8);
    }
}
}
int main(int argc,char** argv) {
    if(argc<3)return 1;
    setbuf(stdout,nullptr);
    root=fs::absolute(argv[2]).string();
    fs::create_directories(root);
    fs::create_directories("build/frames");
    retro_set_environment(setting);
    retro_set_input_poll([](){});
    retro_set_input_state(poll);
    retro_set_video_refresh(frame);
    retro_set_audio_sample([](int16_t left,int16_t right){
        audioPeak=std::max({audioPeak,std::abs(int(left)),std::abs(int(right))});
        ++soundFrames;
    });
    retro_set_audio_sample_batch([](const int16_t* data,size_t n){
        for(size_t i=0;i<2*n;++i)audioPeak=std::max(audioPeak,std::abs(int(data[i])));
        soundFrames+=n;
        return n;
    });
    retro_init();
    auto rom=fs::absolute(argv[1]).string();
    retro_game_info file{rom.c_str(),nullptr,0,nullptr};
    if(!retro_load_game(&file))return 2;
    retro_set_controller_port_device(0,RETRO_DEVICE_JOYPAD);
    step(95);
    snapshot("boot");
    for(int i=3;i<argc && !shutdown;++i) {
        std::string k=argv[i];
        auto n=k.find('=');
        assert(n!=std::string::npos);
        controls(k.substr(n+1));snapshot(k.substr(0,n));
    }
    std::printf("Audio frames %u peak %d (discarded)\n",soundFrames,audioPeak);
    if(std::getenv("CHECK_AUDIO"))assert(soundFrames && audioPeak>100 && audioPeak<32767);
    else assert(!audioPeak);
    retro_unload_game();
    retro_deinit();
    return shutdown?3:0;
}
