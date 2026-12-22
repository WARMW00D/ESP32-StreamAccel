#include "StreamAccelParallel.h"
namespace streamaccel {
namespace {
struct Part {uint16_t* d;const uint16_t* a;const uint16_t* b;size_t n;ChangedSpan s;};
void job(void* p){auto& j=*static_cast<Part*>(p);j.s=blend565_half_update(j.d,j.a,j.b,j.n);}
}
ChangedSpan blend565_half_parallel(uint16_t* d,const uint16_t* a,const uint16_t* b,size_t n,
                                   PairExecutor exec,void* context) {
    if(!exec || n<2) return blend565_half_update(d,a,b,n);
    size_t mid=(n/2)&~size_t(1);if(!mid) mid=n/2;
    Part x={d,a,b,mid,{}},y={d+mid,a+mid,b+mid,n-mid,{}};
    exec(job,&x,job,&y,context);
    if(!x.s.count && !y.s.count)return {n,n,0};
    return {x.s.count?x.s.first:mid+y.s.first,
            y.s.count?mid+y.s.end:x.s.end,x.s.count+y.s.count};
}
}
