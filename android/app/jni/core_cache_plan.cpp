#include "android_cache_plan.h"
#include <climits>

// The original allocator provides an index partition of total bytes and a
// 200-entry reciprocal table: lockrecip[i] = (1<<28)/(200-i).
// Every scanned unlocked item contributes floor((length+65536)*recip/2^32)
// <= (length+65536)/16. The bound below covers all visited partial sums,
// and total<=INT32_MAX/2 also bounds o1+request and length+65536.
// No overflow behavior is invented for out-of-domain historical callers.
extern "C" bool AndroidCachePlan(const cacheindex_t *blocks,int32_t count,
    int32_t total,int32_t request,const int32_t *lockrecip,AndroidCachePlanResult *result)
{
    if (count<0 || total<0 || total>INT32_MAX/2 || request<0 || request>total ||
        uint64_t(total)+uint64_t(count)*65536u>uint64_t(INT32_MAX)*16u)
        return false;

    int32_t bestval=INT32_MAX,besto=0,bestz=0,o1=total;
    for(int32_t z=count-1;z>=0;--z)
    {
        o1-=blocks[z].leng;
        int32_t const o2=o1+request;
        if(o2>total)continue;

        int32_t daval=0;
        for(int32_t i=o1,zz=z;i<o2;i+=blocks[zz++].leng)
        {
            if(*blocks[zz].lock==0)continue;
            else if(*blocks[zz].lock>=CACHE1D_LOCKED)
            {
                daval=INT32_MAX;
                break;
            }
            daval+=int32_t((int64_t(blocks[zz].leng+65536)*lockrecip[*blocks[zz].lock])>>32);
            if(daval>=bestval)break;
        }
        if(daval<bestval)
        {
            bestval=daval;
            besto=o1;
            bestz=z;
            if(bestval==0)break;
        }
    }
    *result={bestval,besto,bestz};
    return true;
}
