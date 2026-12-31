#include "android_map_gestures.h"

static CoreMapGestures::State androidMapGestureState;
// Redneck's independent legacy look accumulators share the same inline primitive.
[[maybe_unused]] static void AndroidAccumulateLook(std::atomic<double> &target, double delta)
{
    CoreMapGestures::accumulate(target, delta);
}

void AndroidMapZoom(float scale) { androidMapGestureState.zoom(scale); }
static int AndroidConsumeMapZoom(int zoom, int low, int high)
{
    return androidMapGestureState.consumeZoom(zoom, low, high);
}

void AndroidMapPan(float dx, float dy) { androidMapGestureState.pan(dx, dy); }
void AndroidMapRotate(float radians) { androidMapGestureState.rotate(radians); }

static bool AndroidConsumeMapNavigation(int32_t *x, int32_t *y, int32_t *angle, int zoom, bool enabled)
{
    return androidMapGestureState.consumeNavigation(x, y, angle, zoom, enabled, xdim, ydim, sintable);
}

static void AndroidResetMapGestures() { androidMapGestureState.reset(); }
