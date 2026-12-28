#include <jni.h>
#include <android/bitmap.h>
#include "render.hpp"

namespace {
using namespace mh;
App app;
}
#define JNI_FN(type,name) extern "C" JNIEXPORT type JNICALL Java_studio_mistharbor_game_HarborActivity_##name

JNI_FN(void,boot)(JNIEnv*,jclass,jint seed) {
    app=App();
    app.seed=uint32_t(seed);
}
JNI_FN(jint,sound)(JNIEnv*,jclass) {return app.audioCommand();}
JNI_FN(void,noSound)(JNIEnv*,jclass) {app.audioUnavailable();}
JNI_FN(jint,sampleRate)(JNIEnv*,jclass) {return SampleRate;}
JNI_FN(jshortArray,sample)(JNIEnv* env,jclass,jint id) {
    if(unsigned(id)>=Clips)return nullptr;
    const Clip& clip=sounds[id];
    auto array=env->NewShortArray(clip.length);
    if(array)env->SetShortArrayRegion(array,0,clip.length,clip.samples);
    return array;
}
JNI_FN(jint,resize)(JNIEnv*,jclass,jint height) {
    app.resize(limit(height,Layout::MinHeight,Layout::MaxHeight));
    return app.layout.top+app.layout.height;
}
JNI_FN(jboolean,frame)(JNIEnv* env,jclass,jobject bitmap,jint time) {
    AndroidBitmapInfo info{};
    if(AndroidBitmap_getInfo(env,bitmap,&info)!=ANDROID_BITMAP_RESULT_SUCCESS ||
       info.format!=ANDROID_BITMAP_FORMAT_RGBA_8888 || info.width!=Layout::Width ||
       info.height!=unsigned(app.layout.height+app.layout.top) ||
       info.stride<4*info.width || info.stride%4)return JNI_FALSE;
    void* pixels=nullptr;
    if(AndroidBitmap_lockPixels(env,bitmap,&pixels)!=ANDROID_BITMAP_RESULT_SUCCESS)return JNI_FALSE;
    app.tick(uint32_t(time));
    renderPhone(app,static_cast<Ink*>(pixels),int(info.stride/4));
    return AndroidBitmap_unlockPixels(env,bitmap)==ANDROID_BITMAP_RESULT_SUCCESS;
}
JNI_FN(void,touch)(JNIEnv*,jclass,jint type,jint x,jint y) {
    if(unsigned(type)<=unsigned(Touch::Cancel))app.touch(Touch(type),x,y);
}
JNI_FN(jboolean,key)(JNIEnv*,jclass,jint code) {
    if(code==int(Key::B) && app.page==Page::Home)return JNI_FALSE;
    if(unsigned(code)>unsigned(Key::Cast))return JNI_FALSE;
    app.key(Key(code));
    return JNI_TRUE;
}
JNI_FN(jboolean,restore)(JNIEnv* env,jclass,jbyteArray bytes) {
    if(!bytes || env->GetArrayLength(bytes)!=SaveSize)return JNI_FALSE;
    jbyte tmp[SaveSize];
    env->GetByteArrayRegion(bytes,0,SaveSize,tmp);
    return app.load(tmp,SaveSize);
}
JNI_FN(jint,transfer)(JNIEnv*,jclass) {return int(app.transfer);}
JNI_FN(void,complete)(JNIEnv* env,jclass,jint result,jbyteArray bytes) {
    if(!bytes || env->GetArrayLength(bytes)!=SaveSize) {
        app.transferResult(TransferResult(result));
        return;
    }
    jbyte tmp[SaveSize];
    env->GetByteArrayRegion(bytes,0,SaveSize,tmp);
    app.transferResult(TransferResult(result),tmp,SaveSize);
}
JNI_FN(jbyteArray,table)(JNIEnv* env,jclass) {
    static char data[CsvCapacity];
    const int length=app.game.csv(data,CsvCapacity);
    if(!length)return nullptr;
    auto result=env->NewByteArray(length);
    if(result)env->SetByteArrayRegion(result,0,length,reinterpret_cast<jbyte*>(data));
    return result;
}
JNI_FN(jbyteArray,copySlot)(JNIEnv* env,jclass,jboolean pending) {
    jbyte tmp[SaveSize];
    const bool ok=pending?app.pendingCopy(tmp,SaveSize):encode(app.game,tmp,SaveSize);
    if(!ok)return nullptr;
    auto result=env->NewByteArray(SaveSize);
    if(result)env->SetByteArrayRegion(result,0,SaveSize,tmp);
    return result;
}
JNI_FN(jbyteArray,snapshot)(JNIEnv* env,jclass cls) {
    if(!app.dirty)return nullptr;
    auto bytes=Java_studio_mistharbor_game_HarborActivity_copySlot(env,cls,JNI_FALSE);
    if(!bytes)app.saved(false);
    return bytes;
}
JNI_FN(void,saved)(JNIEnv*,jclass,jboolean success) { app.saved(success); }
