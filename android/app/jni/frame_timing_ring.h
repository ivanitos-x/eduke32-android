#pragma once
#include <stdint.h>
#include <limits.h>

enum { FRAME_GRAPH_CAPACITY = 128, FRAME_GRAPH_INVALID = -1,
       FRAME_GRAPH_SEED = 0, FRAME_GRAPH_SAMPLE = 1 };
typedef struct FrameGraphSample {
    int32_t frame_us, cpu_us, swap_us; /* CPU -1 means unavailable. */
} FrameGraphSample;

typedef struct FrameGraphRing {
    uint32_t control;
    uint64_t token, previous_end, previous_cpu;
    unsigned next, count;
    FrameGraphSample samples[FRAME_GRAPH_CAPACITY];
} FrameGraphRing;

/* Single render-thread owner; no allocation or synchronization in this ring. */
static inline void FrameGraphReset(FrameGraphRing *ring, uint32_t control, uint64_t token)
{
    ring->control = control;
    ring->token = token;
    ring->previous_end = ring->previous_cpu = 0;
    ring->next = ring->count = 0;
}

static inline int32_t FrameGraphMicroseconds(uint64_t delta)
{
    uint64_t us = delta / 1000;
    if (delta && !us) us = 1; /* Nonzero sub-microsecond measurements round up. */
    return us > INT32_MAX ? INT32_MAX : (int32_t)us;
}

/* Only successful real submissions can enter history. The first success in
   each epoch establishes the clock baseline; it is not a measured frame. */
static inline int FrameGraphRecord(FrameGraphRing *ring, uint32_t control, uint64_t token,
                                   int result, uint64_t before, uint64_t end, uint64_t cpu)
{
    FrameGraphSample sample;
    if (ring->control != control || ring->token != token)
        FrameGraphReset(ring, control, token);

    if (!(control & 1u) || !token || result || !before || !end || before > end) {
        FrameGraphReset(ring, control, token);
        return FRAME_GRAPH_INVALID;
    }
    if (!ring->previous_end || end <= ring->previous_end || before < ring->previous_end) {
        FrameGraphReset(ring, control, token);
        ring->previous_end = end;
        ring->previous_cpu = cpu;
        return FRAME_GRAPH_SEED;
    }

    sample.frame_us = FrameGraphMicroseconds(end - ring->previous_end);
    sample.cpu_us = (cpu && ring->previous_cpu && cpu >= ring->previous_cpu)
        ? FrameGraphMicroseconds(cpu - ring->previous_cpu) : -1;
    sample.swap_us = FrameGraphMicroseconds(end - before);
    ring->samples[ring->next] = sample;
    ring->next = (ring->next + 1) % FRAME_GRAPH_CAPACITY;
    if (ring->count < FRAME_GRAPH_CAPACITY) ++ring->count;
    ring->previous_end = end;
    ring->previous_cpu = cpu;
    return FRAME_GRAPH_SAMPLE;
}

static inline void FrameGraphCopy(const FrameGraphRing *ring, FrameGraphSample *out)
{
    unsigned i;
    unsigned first = (ring->next + FRAME_GRAPH_CAPACITY - ring->count) % FRAME_GRAPH_CAPACITY;
    for (i = 0; i < ring->count; ++i)
        out[i] = ring->samples[(first + i) % FRAME_GRAPH_CAPACITY];
}
