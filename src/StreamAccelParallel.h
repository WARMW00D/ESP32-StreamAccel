#pragma once
#include "StreamAccelGraphics.h"
namespace streamaccel {
// Executor must run both callbacks exactly once and join before returning.
// nullptr uses sequential execution. Caller controls scheduling/resources.
using Job = void(*)(void*);
using PairExecutor = void(*)(Job,void*,Job,void*,void*);
ChangedSpan blend565_half_parallel(uint16_t*,const uint16_t*,const uint16_t*,size_t,
                                   PairExecutor,void* context=nullptr);
}
