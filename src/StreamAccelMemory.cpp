#include "StreamAccelMemory.h"
#include <string.h>
namespace streamaccel {
bool blend565_half_staged(uint16_t* dst,const uint16_t* a,const uint16_t* b,size_t n,
                          uint16_t* scratch,size_t elements,ChangedSpan& s) {
    s={n,n,0};
    if(!n)return true;
    if(!dst||!a||!b||!scratch||elements<3||n>SIZE_MAX/2)return false;
    size_t chunk=elements/3;if(chunk>n)chunk=n;
    uint16_t* x=scratch,*y=x+chunk,*d=y+chunk;
    for(size_t i=0;i<n;) {
        size_t k=n-i<chunk?n-i:chunk;
        memcpy(x,a+i,k*2);memcpy(y,b+i,k*2);memcpy(d,dst+i,k*2);
        ChangedSpan q=blend565_half_update(d,x,y,k);
        if(q.count) {
            memcpy(dst+i+q.first,d+q.first,(q.end-q.first)*2);
            if(!s.count)s.first=i+q.first;
            s.end=i+q.end;s.count+=q.count;
        }
        i+=k;
    }
    return true;
}
bool scan_dirty_tiles_staged(const uint8_t* a,const uint8_t* b,size_t cap,const TileLayout& l,
                            uint8_t* map,size_t map_cap,DirtyStats& s,uint8_t* scratch,size_t bytes) {
    s={0,0,0};
    size_t mb=dirty_map_bytes(l);
    if(!mb||!a||!b||!map||!scratch||map_cap<mb)return false;
    size_t row=l.width*l.pixel_bytes, band=l.tile_height<l.height?l.tile_height:l.height;
    size_t span=(l.height-1)*l.stride+row;
    if(cap<span||band>SIZE_MAX/row)return false;
    size_t one=band*row;
    size_t tx=1+(l.width-1)/l.tile_width,ty=1+(l.height-1)/l.tile_height;
    size_t local=1+(tx-1)/8;
    if(one>bytes/2||local>bytes-2*one)return false;
    uint8_t* x=scratch,*y=x+one,*tmp=y+one;
    memset(map,0,mb);
    s.tiles=tx*ty;
    for(size_t t=0;t<ty;++t) {
        size_t py=t*l.tile_height,h=l.height-py<band?l.height-py:band;
        for(size_t r=0;r<h;++r){memcpy(x+r*row,a+(py+r)*l.stride,row);memcpy(y+r*row,b+(py+r)*l.stride,row);}
        TileLayout q={l.width,h,row,l.pixel_bytes,l.tile_width,l.tile_height}; DirtyStats z;
        if(!scan_dirty_tiles(x,y,one,q,tmp,local,z))return false;
        for(size_t j=0;j<tx;++j)if(tmp[j/8]&(1u<<(j%8))){size_t k=t*tx+j;map[k/8]|=uint8_t(1u<<(k%8));}
        s.changed_tiles+=z.changed_tiles;s.changed_bytes+=z.changed_bytes;
    }
    return true;
}
}
