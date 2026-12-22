#include "StreamAccelGraphics.h"
#include <string.h>
namespace streamaccel {
ChangedSpan blend565_half_update(uint16_t* dst,const uint16_t* a,const uint16_t* b,size_t n) {
    ChangedSpan s={n,n,0};
    for(size_t i=0;i<n;++i) {
        uint16_t v=uint16_t((a[i]&b[i])+(((a[i]^b[i])&0xf7deu)>>1));
        if(dst[i]!=v) {
            dst[i]=v;
            if(!s.count) s.first=i;
            s.end=i+1; ++s.count;
        }
    }
    return s;
}
ChangedSpan blend565_half_scalar(uint16_t* dst,const uint16_t* a,const uint16_t* b,size_t n) {
    return blend565_half_update(dst,a,b,n);
}
ChangedSpan blend565_half_packed(uint16_t* dst,const uint16_t* a,const uint16_t* b,size_t n) {
    ChangedSpan s={n,n,0};
    auto changed=[&](size_t i){if(!s.count)s.first=i; s.end=i+1;++s.count;};
    size_t i=0;
    for(;n-i>=2;i+=2) {
        uint32_t x,y,d;
        memcpy(&x,a+i,4);memcpy(&y,b+i,4);memcpy(&d,dst+i,4);
        uint32_t v=(x&y)+(((x^y)&0xf7def7deu)>>1);
        if(d==v) continue;
        // Native byte order, no aliasing or alignment assumptions.
        uint16_t pair[2];memcpy(pair,&v,4);
        if(dst[i]!=pair[0]) {dst[i]=pair[0];changed(i);}
        if(dst[i+1]!=pair[1]) {dst[i+1]=pair[1];changed(i+1);}
    }
    if(i<n) {
        uint16_t v=uint16_t((a[i]&b[i])+(((a[i]^b[i])&0xf7deu)>>1));
        if(dst[i]!=v){dst[i]=v;changed(i);}
    }
    return s;
}
}
