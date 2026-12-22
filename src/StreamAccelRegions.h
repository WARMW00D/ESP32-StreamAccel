#pragma once
#include <stddef.h>
#include <stdint.h>
namespace streamaccel {
struct TileLayout {
    size_t width, height, stride, pixel_bytes, tile_width, tile_height;
};
struct DirtyStats { size_t tiles, changed_tiles, changed_bytes; };
// Returns required bytes, or 0 on invalid layout. LSB-first row-major tile bitmap.
size_t dirty_map_bytes(const TileLayout& layout);
// Compare visible bytes only; row padding is ignored. No internal allocation.
// All buffers disjoint, same layout for both images.
bool scan_dirty_tiles(const uint8_t* current, const uint8_t* prev,
                      size_t image_capacity, const TileLayout& layout,
                      uint8_t* map, size_t map_capacity, DirtyStats& stats);

struct Rect { size_t x,y,width,height; };
// Exact union of dirty tiles, horizontal runs + vertical identical-run merging.
// Capacity must fit resulting rectangles. On failure count=0; output invalid.
bool coalesce_dirty_tiles(const TileLayout&, const uint8_t* map, size_t map_capacity,
                          Rect* rects, size_t rect_capacity, size_t& count);

}
