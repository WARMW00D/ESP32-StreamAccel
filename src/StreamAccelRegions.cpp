#include "StreamAccelRegions.h"
#include <string.h>
namespace streamaccel {
namespace { size_t min2(size_t a,size_t b){return a<b?a:b;} }
namespace {
bool layout_sizes(const TileLayout& l,size_t& row,size_t& span,size_t& tx,size_t& ty) {
    if(!l.width || !l.height || !l.pixel_bytes || !l.tile_width || !l.tile_height ||
       l.width>SIZE_MAX/l.pixel_bytes) return false;
    row=l.width*l.pixel_bytes;
    if(l.stride<row || l.height-1>(SIZE_MAX-row)/l.stride) return false;
    span=(l.height-1)*l.stride+row;
    tx=1+(l.width-1)/l.tile_width; ty=1+(l.height-1)/l.tile_height;
    return tx<=SIZE_MAX/ty;
}
}
size_t dirty_map_bytes(const TileLayout& l) {
    size_t row,span,tx,ty;
    if(!layout_sizes(l,row,span,tx,ty)) return 0;
    return 1+(tx*ty-1)/8;
}
bool scan_dirty_tiles(const uint8_t* cur,const uint8_t* prev,size_t cap,
                      const TileLayout& l,uint8_t* map,size_t map_cap,DirtyStats& stats) {
    stats={0,0,0};
    size_t row,span,tx,ty;
    if(!cur || !prev || !map || !layout_sizes(l,row,span,tx,ty) || cap<span ||
       map_cap<1+(tx*ty-1)/8) return false;
    stats.tiles=tx*ty;
    memset(map,0,1+(stats.tiles-1)/8);
    for(size_t y=0;y<ty;++y) for(size_t x=0;x<tx;++x) {
        size_t px=x*l.tile_width,py=y*l.tile_height;
        size_t w=min2(l.tile_width,l.width-px)*l.pixel_bytes;
        size_t h=min2(l.tile_height,l.height-py);
        size_t off=py*l.stride+px*l.pixel_bytes;
        bool changed=false;
        for(size_t r=0;r<h;++r) if(memcmp(cur+off+r*l.stride,prev+off+r*l.stride,w)) {
            changed=true; break;
        }
        if(changed) {
            size_t bit=y*tx+x; map[bit/8]|=uint8_t(1u<<(bit%8));
            ++stats.changed_tiles; stats.changed_bytes+=w*h;
        }
    }
    return true;
}
bool coalesce_dirty_tiles(const TileLayout& l,const uint8_t* map,size_t map_cap,
                          Rect* rects,size_t capacity,size_t& count) {
    count=0;
    size_t row,span,tx,ty;
    if(!map || !layout_sizes(l,row,span,tx,ty)||map_cap<1+(tx*ty-1)/8) return false;
    auto dirty=[&](size_t x,size_t y){size_t i=y*tx+x;return (map[i/8]>>(i%8))&1;};
    size_t used=0;
    for(size_t y=0;y<ty;++y) {
        size_t py=y*l.tile_height, h=min2(l.tile_height,l.height-py);
        for(size_t x=0;x<tx;) {
            if(!dirty(x,y)){++x;continue;}
            size_t first=x++;
            while(x<tx && dirty(x,y)) ++x;
            size_t px=first*l.tile_width;
            size_t right=x==tx?l.width:x*l.tile_width;
            size_t w=right-px;
            bool extended=false;
            for(size_t r=used;r>0;--r) {
                Rect& q=rects[r-1];
                if(q.y+q.height==py && q.x==px && q.width==w) {
                    q.height+=h;extended=true;break;
                }
            }
            if(!extended) {
                if(!rects || used==capacity) return false;
                rects[used++]={px,py,w,h};
            }
        }
    }
    count=used;return true;
}
}
