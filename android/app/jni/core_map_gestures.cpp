#include "android_map_gestures.h"
#include <algorithm>

namespace CoreMapGestures {
void State::zoom(float scale)
{
    if (scale > 0.f && std::isfinite(scale))
        accumulate(pendingZoom, std::log(std::clamp(scale, .5f, 2.f)));
}

int State::consumeZoom(int zoom, int low, int high)
{
    double const delta = pendingZoom.exchange(0.0, std::memory_order_relaxed);
    if (delta != 0.0)
        return int(std::lrint(std::clamp(zoom * std::exp(std::clamp(delta, -4.0, 4.0)), double(low), double(high))));
    return zoom;
}

void State::pan(float dx, float dy)
{
    accumulate(pendingX, dx);
    accumulate(pendingY, dy);
}

void State::rotate(float radians)
{
    accumulate(pendingRotation, radians);
}

bool State::consumeNavigation(int32_t *x, int32_t *y, int32_t *angle, int zoom, bool enabled,
                              int32_t const &width, int32_t const &height, int16_t const *sines)
{
    double const dx = pendingX.exchange(0.0, std::memory_order_relaxed);
    double const dy = pendingY.exchange(0.0, std::memory_order_relaxed);
    double const radians = pendingRotation.exchange(0.0, std::memory_order_relaxed);
    if (!enabled || zoom <= 0)
        return false;
    constexpr double angleUnitsPerRadian = 2048.0 / (2.0 * 3.141592653589793);
    *angle = ((*angle & 2047) - int(std::lrint(radians * angleUnitsPerRadian))) & 2047;
    if (dx == 0.0 && dy == 0.0)
        return radians != 0.0;

    // Invert renderDrawMapView's screen transform so the map follows the finger.
    double const unitsPerPixel = 16384.0 / zoom;
    double const screenX = dx * width;
    double const screenY = dy * height;
    double const cosAngle = sines[(-*angle) & 2047] / 16384.0;
    double const sinAngle = sines[(1536 - *angle) & 2047] / 16384.0;
    auto const panX = std::llround((screenX * cosAngle + screenY * sinAngle) * unitsPerPixel);
    auto const panY = std::llround((screenY * cosAngle - screenX * sinAngle) * unitsPerPixel);
    *x = std::clamp<int64_t>(int64_t(*x) - panX, INT32_MIN, INT32_MAX);
    *y = std::clamp<int64_t>(int64_t(*y) - panY, INT32_MIN, INT32_MAX);
    return true;
}

void State::reset()
{
    pendingZoom.store(0.0, std::memory_order_relaxed);
    pendingX.store(0.0, std::memory_order_relaxed);
    pendingY.store(0.0, std::memory_order_relaxed);
    pendingRotation.store(0.0, std::memory_order_relaxed);
}
}
