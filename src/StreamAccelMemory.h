#pragma once
#include "StreamAccelGraphics.h"
#include "StreamAccelRegions.h"
namespace streamaccel {
// Scratch is disjoint internal memory, capacity in uint16_t elements (3 per pixel).
// Returns false on invalid scratch. Only changed chunks/spans are written back.
bool blend565_half_staged(uint16_t*,const uint16_t*,const uint16_t*,size_t,
                          uint16_t* scratch,size_t scratch_elements,ChangedSpan&);
// Scratch must hold two tight copies of at least one tile-height band.
// Inputs may have padded rows; returns the same map/stats as direct scan.
bool scan_dirty_tiles_staged(const uint8_t*,const uint8_t*,size_t,const TileLayout&,
                            uint8_t*,size_t,DirtyStats&,uint8_t*,size_t);
}
