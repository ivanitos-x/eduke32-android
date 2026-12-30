#pragma once

// Experimental bounded CPU portal visibility helper. The engine adapter must
// provide conservative clip-space corners for ALL traversable geometry. This
// is intentionally not wired into Polymer until the adapter is validated.
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace portal_aperture
{
struct Bounds
{
    double left, bottom, right, top;

    static constexpr Bounds full() { return {-1., -1., 1., 1.}; }
    static constexpr Bounds empty() { return {1., 1., -1., -1.}; }

    bool finite() const
    {
        return std::isfinite(left) && std::isfinite(bottom) &&
               std::isfinite(right) && std::isfinite(top);
    }

    // Preserve edge/tangent contact (zero width/height) conservatively.
    bool isEmpty() const { return left > right || bottom > top; }

    bool contains(double x, double y) const
    {
        return x >= left && x <= right && y >= bottom && y <= top;
    }
};

inline double lower(double a, double b) { return a < b ? a : b; }
inline double upper(double a, double b) { return a > b ? a : b; }

inline Bounds intersection(Bounds a, Bounds b)
{
    if (a.isEmpty() || b.isEmpty())
        return Bounds::empty();
    return {upper(a.left,b.left), upper(a.bottom,b.bottom),
            lower(a.right,b.right), lower(a.top,b.top)};
}

inline bool include(Bounds &a, Bounds b)
{
    if (b.isEmpty()) return false;
    if (a.isEmpty()) { a = b; return true; }
    if (b.left >= a.left && b.right <= a.right &&
        b.bottom >= a.bottom && b.top <= a.top) return false;
    a = {lower(a.left,b.left),lower(a.bottom,b.bottom),
         upper(a.right,b.right),upper(a.top,b.top)};
    return true;
}

struct ClipPoint
{
    double x, y, z, w;
    // Caller-proven max absolute error per coordinate, in clip units.
    // For an unknown error bound the adapter must instead supply full().
    double error;
};

inline Bounds project(const ClipPoint *corners, std::size_t count, double margin)
{
    // No near-plane rejection: crossing the eye/near plane is deliberately
    // fail-open, not guessed by an arbitrary world-distance cutoff.
    if (!corners || count < 3 || !std::isfinite(margin) || margin < 0.)
        return Bounds::full();

    Bounds out = Bounds::empty();
    constexpr double inf = std::numeric_limits<double>::infinity();
    for (std::size_t i = 0; i < count; ++i)
    {
        ClipPoint const p = corners[i];
        if (!std::isfinite(p.x) || !std::isfinite(p.y) ||
            !std::isfinite(p.z) || !std::isfinite(p.w) ||
            !std::isfinite(p.error) || p.error < 0.)
            return Bounds::full();

        // Directed rounding broadens even the interval arithmetic itself.
        double const w0 = std::nextafter(p.w-p.error,-inf);
        double const w1 = std::nextafter(p.w+p.error, inf);
        double const z0 = std::nextafter(p.z-p.error,-inf);
        if (!(w0 > 0.) || !(z0 > -w0) || !std::isfinite(w1))
            return Bounds::full();

        // With positive homogeneous w, any projection of the convex hull
        // is a weighted average of projected vertices. Bounds may overdraw
        // but must never discard a sample within that hull.
        auto range = [&](double centre, double &lo, double &hi) {
            double const v0 = std::nextafter(centre-p.error,-inf);
            double const v1 = std::nextafter(centre+p.error, inf);
            lo = std::nextafter(lower(v0/w0,v0/w1),-inf);
            hi = std::nextafter(upper(v1/w0,v1/w1), inf);
            lo = std::nextafter(lo-margin,-inf);
            hi = std::nextafter(hi+margin, inf);
        };
        Bounds b;
        range(p.x,b.left,b.right);
        range(p.y,b.bottom,b.top);
        if (!b.finite()) return Bounds::full();
        include(out,b);
    }
    return intersection(out,Bounds::full());
}

struct Edge
{
    std::size_t next;
    Bounds aperture;
};

// Directed CSR graph: offsets has N+1 entries, edges has offsets[N] entries.
// Each edge must conservatively bound the actual portal, or use full(). Use an
// empty aperture ONLY for a proven closed or fully offscreen portal. Arrays
// visible, queued and queue hold N entries owned by the caller. Safe with
// multiple disjoint paths (bounding-box union can intentionally overdraw).
// No partially traversed result is ever usable for culling on failure.
inline bool propagate(std::size_t count, std::size_t start,
                      const std::size_t *offsets, const Edge *edges,
                      std::size_t edgeCount, std::size_t checksLeft,
                      Bounds *visible, std::uint8_t *queued, std::size_t *queue)
{
    auto failOpen = [&]() {
        if (visible)
            for (std::size_t s = 0; s < count; ++s)
                visible[s] = Bounds::full();
        return false;
    };
    if (!count || start >= count || !offsets || (edgeCount && !edges) ||
        !visible || !queued || !queue || offsets[0] != 0 ||
        offsets[count] != edgeCount)
        return failOpen();

    for (std::size_t s = 0; s < count; ++s)
    {
        if (offsets[s] > offsets[s+1] || offsets[s+1] > edgeCount)
            return failOpen();
        visible[s] = Bounds::empty();
        queued[s] = 0;
    }
    // Validate topology even for unreachable edges. Never index an invalid
    // target or retain partially successful output from malformed geometry.
    for (std::size_t e = 0; e < edgeCount; ++e)
        if (edges[e].next >= count)
            return failOpen();

    std::size_t head = 0, tail = count > 1 ? 1 : 0, pending = 1;
    queue[0] = start;
    queued[start] = 1;
    visible[start] = Bounds::full();
    while (pending)
    {
        std::size_t const current = queue[head];
        if (++head == count) head = 0;
        --pending;
        queued[current] = 0;
        for (std::size_t i = offsets[current]; i < offsets[current+1]; ++i)
        {
            if (!checksLeft) return failOpen();
            --checksLeft;
            Edge const &edge = edges[i];
            Bounds const aperture = edge.aperture.finite() ?
                edge.aperture : Bounds::full();
            if (include(visible[edge.next],
                        intersection(visible[current],aperture)) &&
                !queued[edge.next])
            {
                if (pending == count) return failOpen();
                queued[edge.next] = 1;
                queue[tail] = edge.next;
                if (++tail == count) tail = 0;
                ++pending;
            }
        }
    }
    return true;
}
} // namespace portal_aperture
