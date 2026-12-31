#pragma once
// The gesture mailbox belongs to its client. Only the processing functions
// live in the common DSO; no game or session can consume another's gestures.
#ifdef __cplusplus
extern "C++" {
#endif
#include <atomic>
#include <cmath>
#include <cstdint>

namespace CoreMapGestures {
inline void accumulate(std::atomic<double> &target, double delta)
{
    if (!std::isfinite(delta)) return;
    double previous = target.load(std::memory_order_relaxed);
    while (!target.compare_exchange_weak(previous, previous + delta, std::memory_order_relaxed)) { }
}

struct State
{
    std::atomic<double> pendingZoom{0.0}, pendingX{0.0}, pendingY{0.0}, pendingRotation{0.0};
    void zoom(float scale);
    int consumeZoom(int zoom, int low, int high);
    void pan(float dx, float dy);
    void rotate(float radians);
    bool consumeNavigation(int32_t *x, int32_t *y, int32_t *angle, int zoom, bool enabled,
                           int32_t const &width, int32_t const &height, int16_t const *sines);
    void reset();
};
}
#ifdef __cplusplus
}
#endif
