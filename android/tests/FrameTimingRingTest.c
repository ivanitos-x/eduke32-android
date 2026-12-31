/* Host test of the actual native ring, no Android or game data needed. */
#include "../app/jni/frame_timing_ring.h"
#include <assert.h>
#include <stdio.h>

int main(void)
{
    FrameGraphRing ring = {0};
    FrameGraphSample samples[FRAME_GRAPH_CAPACITY];
    uint64_t end = UINT64_C(1000000000), cpu = UINT64_C(500000000);
    unsigned i;
    const uint32_t enabled = 3;
    const uint64_t token = UINT64_C(0x100000001);
    assert(FrameGraphRecord(&ring, enabled, token, 0, end-2000000, end, cpu) == FRAME_GRAPH_SEED);
    assert(ring.count == 0);
    for (i = 0; i < 200; ++i) {
        uint64_t delta = 11000000 + (uint64_t)i * 1000;
        end += delta; cpu += 4000000;
        assert(FrameGraphRecord(&ring, enabled, token, 0, end-3000000, end, cpu) == FRAME_GRAPH_SAMPLE);
    }
    assert(ring.count == FRAME_GRAPH_CAPACITY);
    FrameGraphCopy(&ring, samples);
    for (i = 0; i < FRAME_GRAPH_CAPACITY; ++i) {
        assert(samples[i].frame_us == 11072+(int)i);
        assert(samples[i].cpu_us == 4000 && samples[i].swap_us == 3000);
    }

    /* The first success after a focus token change never includes the pause. */
    end += UINT64_C(9000000000); cpu += 1000000;
    assert(FrameGraphRecord(&ring,enabled,token+1,0,end-2000000,end,cpu)==FRAME_GRAPH_SEED);
    assert(ring.count==0);
    {
        const int stall_ms[] = {134, 464, 148};
        for (i=0;i<3;++i) {
            end += (uint64_t)stall_ms[i]*1000000; cpu += 20000000;
            assert(FrameGraphRecord(&ring,enabled,token+1,0,end-5000000,end,cpu)==FRAME_GRAPH_SAMPLE);
        }
        FrameGraphCopy(&ring,samples);
        assert(ring.count==3);
        assert(samples[0].frame_us==134000 && samples[1].frame_us==464000 && samples[2].frame_us==148000);
        assert(samples[0].cpu_us==20000 && samples[1].swap_us==5000);
    }
    /* Failed submissions, invalid clocks and control epochs do not create fake intervals. */
    end += 1000000;
    assert(FrameGraphRecord(&ring,enabled,token+1,-1,end-500000,end,cpu)==FRAME_GRAPH_INVALID);
    assert(!ring.count && !ring.previous_end);
    end += 10000000;
    assert(FrameGraphRecord(&ring,enabled,token+1,0,end-1000000,end,0)==FRAME_GRAPH_SEED);
    end += 10000000;
    assert(FrameGraphRecord(&ring,enabled,token+1,0,end-1000000,end,0)==FRAME_GRAPH_SAMPLE);
    FrameGraphCopy(&ring,samples);
    assert(samples[0].cpu_us==-1 && samples[0].frame_us==10000);
    assert(FrameGraphRecord(&ring,enabled,token+1,0,end+1000,end,cpu)==FRAME_GRAPH_INVALID);
    assert(FrameGraphRecord(&ring,enabled,token+1,0,0,end,cpu)==FRAME_GRAPH_INVALID);
    assert(FrameGraphRecord(&ring,enabled+1,token+1,0,end-1,end,cpu)==FRAME_GRAPH_INVALID);
    assert(FrameGraphRecord(&ring,enabled+2,token+1,0,end-1,end,cpu)==FRAME_GRAPH_SEED);
    assert(ring.count==0);
    assert(FrameGraphRecord(&ring,enabled+2,0,0,end-1,end,cpu)==FRAME_GRAPH_INVALID);
    assert(FrameGraphMicroseconds(1)==1 && FrameGraphMicroseconds(0)==0);
    assert(FrameGraphMicroseconds(UINT64_MAX)==INT32_MAX);
    puts("PASS frame ring wrap, actual stalls, epoch/failure, missing clocks and saturation");
    return 0;
}
