// SW render-thread observations only. No graphics queries or additional visibility bits.
#pragma once
#include "android_probe.h"

struct SwCameraTrace
{
    char const* route = "none";
    int slot = -1, owner = -1, wall = -1, distance = -1, eye = -1, angle = 0;
    int sourceMode = -1, targetMode = -1, rooms = -1, analyzed = -1;
    unsigned scanned = 0, entered = 0, planes = 0, matched = 0, visible = 0;
    unsigned pending = 0, labels = 0, far = 0, renders = 0, invalidated = 0, uploads = 0;
    unsigned art = 0, diffuse = 0, previousArt = 0, clearedArt = 0, uploadName = 0;
    unsigned before = 0, after = 0, uploadHash = 0, samples = 0, changes = 0;
    unsigned uploadFrame = 0;
    unsigned periodic = 0, reports = 0, lastReport = 0, sampledRender = 0;
    bool sampled = false, reportedChange = false, reportedFrame = false, reportedUpload = false, reportedPlane = false, reportedFar = false;

    // ART is column-major. Undo the upload transpose for matching hashes.
    static unsigned hash(unsigned char const* data, bool transposed = false)
    {
        unsigned value = 2166136261u;
        for (unsigned i = 0; i < 128 * 128; ++i)
            value = (value ^ data[transposed ? ((i & 127) << 7) + (i >> 7) : i]) * 16777619u;
        return value;
    }
};
struct SwCameraBoard
{
    SwCameraTrace tile[8];
    bool registered[8] = {};
    bool started = false;
};
extern __attribute__((visibility("hidden"))) SwCameraBoard swCameraBoard;

static inline SwCameraTrace* swCameraTrace(int pic)
{
    unsigned const index = unsigned(pic) - 3830u;
    return index < 8 && AndroidProbeEnabled() ? &swCameraBoard.tile[index] : nullptr;
}
