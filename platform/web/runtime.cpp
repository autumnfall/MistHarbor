#include <stdint.h>
#include <stddef.h>

// The game only uses fundamental types. Keep the freestanding WebAssembly build
// independent of a browser-specific runtime and of host-supplied rule functions.
extern "C" {
void* memset(void* dest,int value,size_t length) {
    auto* q=static_cast<uint8_t*>(dest);
    for(size_t i=0;i<length;++i)q[i]=uint8_t(value);
    return dest;
}
void* memcpy(void* dest,const void* source,size_t length) {
    auto* q=static_cast<uint8_t*>(dest);
    auto* p=static_cast<const uint8_t*>(source);
    for(size_t i=0;i<length;++i)q[i]=p[i];
    return dest;
}
}
