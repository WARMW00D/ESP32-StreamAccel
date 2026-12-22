#include "StreamAccelCodec.h"
#include <string.h>

namespace streamaccel {
namespace {
size_t min2(size_t a, size_t b) { return a < b ? a : b; }
bool equal_unit(const uint8_t* a,const uint8_t* b,unsigned unit) {
    return a[0]==b[0] && (unit==1 || a[1]==b[1]);
}
// Delta and RLE packet syntax extracted from v0.4.3, not public generic codecs.
size_t prefix(const uint8_t* a,const uint8_t* b,size_t n) {
    size_t i=0;
    for(; n-i>=32 && !memcmp(a+i,b+i,32); i+=32) {}
    for(; n-i>=4; i+=4) {
        uint32_t x,y;
        memcpy(&x,a+i,4); memcpy(&y,b+i,4);
        if(x!=y) break;
    }
    while(i<n && a[i]==b[i]) ++i;
    return i;
}
constexpr size_t bad = size_t(-1);
size_t delta_encode(const uint8_t* row,const uint8_t* seed,size_t n,uint8_t* out,size_t cap) {
    size_t i=0,o=0;
    while(i<n) {
        size_t off=prefix(row+i,seed+i,n-i); i+=off;
        if(i==n) break;
        size_t run=1;
        while(run<8 && run<n-i && row[i+run]!=seed[i+run]) ++run;
        if(o==cap) return bad;
        if(out) out[o]=uint8_t(((run-1)<<5)|min2(off,31)); ++o;
        if(off>=31) {
            size_t rem=off-31;
            while(rem>=255) { if(o==cap) return bad; if(out) out[o]=255; ++o; rem-=255; }
            if(o==cap) return bad;
            if(out) out[o]=uint8_t(rem); ++o;
        }
        if(run>cap-o) return bad;
        if(out) memcpy(out+o,row+i,run); o+=run; i+=run;
    }
    return o;
}
bool delta_decode(const uint8_t* in,size_t len,const uint8_t* seed,uint8_t* row,size_t n) {
    memcpy(row,seed,n); size_t i=0,o=0;
    while(i<len) {
        uint8_t cmd=in[i++]; size_t off=cmd&31,run=(cmd>>5)+1;
        if(off==31) {
            uint8_t b;
            do { if(i==len) return false; b=in[i++];
                if(off>n-o || b>n-o-off) return false;
                off+=b;
            } while(b==255);
        }
        if(off>n-o || run>n-o-off || run>len-i) return false;
        o+=off; memcpy(row+o,in+i,run); i+=run; o+=run;
    }
    return true;
}
template<unsigned unit> size_t rle_encode(const uint8_t* in,size_t n,uint8_t* out,size_t cap) {
    if(n%unit) return bad;
    size_t i=0,o=0,items=n/unit;
    while(i<items) {
        size_t r=1;
        while(r<128 && r<items-i && equal_unit(in+i*unit,in+(i+r)*unit,unit)) ++r;
        if(r>=3) {
            if(cap-o<1+unit) return bad;
            if(out) { out[o]=uint8_t(128|(r-1)); memcpy(out+o+1,in+i*unit,unit); } ++o; o+=unit; i+=r;
        } else {
            size_t start=i; i+=r;
            while(i<items && i-start<128) {
                if(items-i>=3 && equal_unit(in+i*unit,in+(i+1)*unit,unit)
                              && equal_unit(in+i*unit,in+(i+2)*unit,unit)) break;
                ++i;
            }
            size_t l=i-start;
            if(cap-o<1+l*unit) return bad;
            if(out) { out[o]=uint8_t(l-1); memcpy(out+o+1,in+start*unit,l*unit); } ++o; o+=l*unit;
        }
    }
    return o;
}
bool rle_decode(const uint8_t* in,size_t len,uint8_t* out,size_t n,unsigned unit) {
    if(n%unit) return false;
    size_t i=0,o=0;
    while(i<len) {
        uint8_t cmd=in[i++]; size_t count=(cmd&127)+1,bytes=count*unit;
        if(bytes>n-o) return false;
        if(cmd&128) {
            if(unit>len-i) return false;
            if(unit==1) memset(out+o,in[i],count);
            else {
                memcpy(out+o,in+i,2); size_t filled=2;
                while(filled<bytes) {
                    size_t take=min2(filled,bytes-filled);
                    memcpy(out+o+filled,out+o,take); filled+=take;
                }
            }
            i+=unit;
        } else {
            if(bytes>len-i) return false;
            memcpy(out+o,in+i,bytes); i+=bytes;
        }
        o+=bytes;
    }
    return o==n;
}
void header(uint8_t* packet,Method m,size_t len) {
    packet[0]=uint8_t(m); packet[1]=uint8_t(len); packet[2]=uint8_t(len>>8);
}
}

size_t encode_block(const uint8_t* cur,const uint8_t* prev,size_t n,
                    uint8_t* packet,size_t cap,uint8_t* scratch,size_t scratch_cap,
                    Policy policy,const Lz4Backend* lz4) {
    if(!cur || !packet || !n || n>max_block_bytes || cap<n+3 ||
       (policy!=Policy::Raw && policy!=Policy::Fast && policy!=Policy::Smallest)) return 0;
    if(policy!=Policy::Raw && prev && !memcmp(cur,prev,n)) {
        header(packet,Method::SAME,0); return 3;
    }
    const bool external=policy!=Policy::Raw && lz4 && lz4->encode && lz4->decode;
    if(external && (!scratch || scratch_cap<n)) return 0;
    Method chosen=Method::RAW; size_t best=n;
    auto encode=[&](Method m,uint8_t* out,size_t limit)->size_t {
        switch(m) {
            case Method::DELTA: return prev?delta_encode(cur,prev,n,out,limit):bad;
            case Method::RLE8: return rle_encode<1>(cur,n,out,limit);
            case Method::RLE16: return rle_encode<2>(cur,n,out,limit);
            default: return bad;
        }
    };
    if(policy==Policy::Fast) {
        unsigned same=0,repeat=0,flat=0;
        // Incremental sampling avoids the per-sample division.
        if(n>=4) {
            size_t i=0, step=(n-4)/63, rem=(n-4)%63, err=0;
            for(unsigned j=0;j<64;++j) {
                same+=prev && cur[i]==prev[i];
                if(i>=2) repeat+=cur[i]==cur[i-2] && cur[i+1]==cur[i-1];
                if(i>=1) flat+=cur[i]==cur[i-1];
                i+=step; err+=rem; if(err>=63){++i;err-=63;}
            }
        }
        // Prefer delta on near-identical input; prefer byte runs to word runs
        // for mixed data. Each candidate writes directly into the final buffer.
        Method order[3]={Method::RLE8,Method::RLE16,Method::DELTA};
        if(same>=48 && flat<8 && repeat<8) {
            order[0]=Method::DELTA;order[1]=Method::RLE8;order[2]=Method::RLE16;
        }
        for(Method m:order) {
            if((m==Method::DELTA && (!prev || same<12)) ||
               (m==Method::RLE8 && flat<8) ||
               (m==Method::RLE16 && (n%2 || repeat<8))) continue;
            size_t z=encode(m,packet+3,n-1);
            if(z!=bad && z<n) {chosen=m;best=z;break;}
        }
        if(external && (repeat>=7 || flat>=7 || same>=12) && best>n/8) {
            size_t z=lz4->encode(lz4->context,cur,n,scratch,best);
            if(z && z<best){chosen=Method::LZ4;best=z;memcpy(packet+3,scratch,z);}
        }
    } else if(policy==Policy::Smallest) {
        // Count only, then emit the winning built-in. No scratch, no intermediate writes.
        // If a caller supplied scratch, use the same one-pass candidate path as 0.1.0.
        const bool buffered=scratch && scratch_cap>=n;
        const Method order[]={Method::RLE8,Method::RLE16,Method::DELTA};
        for(Method m:order) {
            if((m==Method::DELTA && !prev)||(m==Method::RLE16 && n%2)) continue;
            size_t z=encode(m,buffered?scratch:nullptr,best-1);
            if(z!=bad && z<best) {
                chosen=m;best=z;
                if(buffered) memcpy(packet+3,scratch,z);
            }
            if(!best) break;
        }
        if(external && best) {
            size_t z=lz4->encode(lz4->context,cur,n,scratch,best);
            if(z && z<best){chosen=Method::LZ4;best=z;memcpy(packet+3,scratch,z);}
        }
        if(!buffered && chosen!=Method::RAW && chosen!=Method::LZ4)
            if(encode(chosen,packet+3,best)!=best) return 0;
    }
    if(chosen==Method::RAW) memcpy(packet+3,cur,n);
    header(packet,chosen,best);
    return best+3;
}
bool decode_block(const uint8_t* packet,size_t z,const uint8_t* prev,
                  uint8_t* out,size_t n,const Lz4Backend* lz4) {
    if(!packet || !out || z<3 || !n || n>max_block_bytes) return false;
    size_t len=packet[1]|(size_t(packet[2])<<8);
    if(len!=z-3 || len>n) return false;
    switch(Method(packet[0])) {
        case Method::RAW: if(len!=n) return false; memcpy(out,packet+3,n); return true;
        case Method::SAME: if(len || !prev) return false; memcpy(out,prev,n); return true;
        case Method::DELTA: return prev && delta_decode(packet+3,len,prev,out,n);
        case Method::RLE8: return rle_decode(packet+3,len,out,n,1);
        case Method::RLE16: return rle_decode(packet+3,len,out,n,2);
        case Method::LZ4: return len && lz4 && lz4->decode &&
            lz4->decode(lz4->context,packet+3,len,out,n);
        default: return false;
    }
}
}
