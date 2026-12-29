#pragma once
#include <stdint.h>
#include <stddef.h>

// Borrowed state only. No retained map pointers or mutable core globals.
struct AndroidSectorGraph
{
    void const *sectors, *walls;
    // Canonical Build v7 map layout; adapters assert exact field offsets.
    int32_t numsectors;
    int16_t *wallsect, *queue;
    uint8_t *reachable;
    // Game-time YAX's native [wall][ceiling/floor] table, or editor callback.
    int16_t const (*yaxNextwall)[2];
    int16_t (*verticalNeighbor)(int16_t wall, int16_t cf);
};

extern "C" void AndroidSectorGraphBuild(AndroidSectorGraph const *graph);
