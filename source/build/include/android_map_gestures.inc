static std::atomic<double> androidPendingMapZoom { 0.0 };
static std::atomic<double> androidPendingMapX { 0.0 }, androidPendingMapY { 0.0 };
static std::atomic<double> androidPendingMapRotation { 0.0 };
static void AndroidAccumulateLook(std::atomic<double> &target, double delta)
{
    if (!std::isfinite(delta)) return;
    double previous = target.load(std::memory_order_relaxed);
    while (!target.compare_exchange_weak(previous, previous + delta, std::memory_order_relaxed)) { }
}

void AndroidMapZoom(float scale)
{
    if (scale > 0.f && std::isfinite(scale))
        AndroidAccumulateLook(androidPendingMapZoom, log(clamp(scale, .5f, 2.f)));
}

static int AndroidConsumeMapZoom(int zoom, int low, int high)
{
    double const delta = androidPendingMapZoom.exchange(0.0, std::memory_order_relaxed);
    if (delta != 0.0)
        return int(lrint(clamp(zoom * exp(clamp(delta, -4.0, 4.0)), double(low), double(high))));
    return zoom;
}

void AndroidMapPan(float dx, float dy)
{
    AndroidAccumulateLook(androidPendingMapX, dx);
    AndroidAccumulateLook(androidPendingMapY, dy);
}

void AndroidMapRotate(float radians)
{
    AndroidAccumulateLook(androidPendingMapRotation, radians);
}

static bool AndroidConsumeMapNavigation(int32_t *x, int32_t *y, int32_t *angle, int zoom, bool enabled)
{
    double const dx = androidPendingMapX.exchange(0.0, std::memory_order_relaxed);
    double const dy = androidPendingMapY.exchange(0.0, std::memory_order_relaxed);
    double const radians = androidPendingMapRotation.exchange(0.0, std::memory_order_relaxed);
    if (!enabled || zoom <= 0)
        return false;
    constexpr double angleUnitsPerRadian = 2048.0 / (2.0 * 3.141592653589793);
    *angle = ((*angle & 2047) - int(lrint(radians * angleUnitsPerRadian))) & 2047;
    if (dx == 0.0 && dy == 0.0)
        return radians != 0.0;

    // Invert renderDrawMapView's screen transform so the map follows the finger.
    double const unitsPerPixel = 16384.0 / zoom;
    double const screenX = dx * xdim;
    double const screenY = dy * ydim;
    double const cosAngle = sintable[(-*angle) & 2047] / 16384.0;
    double const sinAngle = sintable[(1536 - *angle) & 2047] / 16384.0;
    auto const panX = llround((screenX * cosAngle + screenY * sinAngle) * unitsPerPixel);
    auto const panY = llround((screenY * cosAngle - screenX * sinAngle) * unitsPerPixel);
    *x = clamp<int64_t>(int64_t(*x) - panX, INT32_MIN, INT32_MAX);
    *y = clamp<int64_t>(int64_t(*y) - panY, INT32_MIN, INT32_MAX);
    return true;
}

static void AndroidResetMapGestures()
{
    androidPendingMapZoom.store(0.0, std::memory_order_relaxed);
    androidPendingMapX.store(0.0, std::memory_order_relaxed);
    androidPendingMapY.store(0.0, std::memory_order_relaxed);
    androidPendingMapRotation.store(0.0, std::memory_order_relaxed);
}
