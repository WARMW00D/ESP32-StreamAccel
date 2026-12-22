#pragma once
#include <stddef.h>
#include <stdint.h>
namespace streamaccel {
struct ChangedSpan { size_t first, end, count; }; // end exclusive; unchanged: first=end=n
// Exact floor average of each RGB565 channel, updates only changed destination pixels.
// Reports changed pixel count and enclosing span in one pass. Distinct buffers.
ChangedSpan blend565_half_update(uint16_t* dst, const uint16_t* a,
                                 const uint16_t* b, size_t n);
// Default is scalar on all targets until packed acceleration is demonstrated.
ChangedSpan blend565_half_scalar(uint16_t*,const uint16_t*,const uint16_t*,size_t);
// Experimental portable SWAR path; not selected automatically.
ChangedSpan blend565_half_packed(uint16_t*,const uint16_t*,const uint16_t*,size_t);

}
