// Derived from Build engine.cpp clippoly. See BUILDLIC.TXT.
#include "android_map_clip.h"

namespace
{
// Explicitly model the 32-bit intermediate arithmetic.
inline int32_t sub(int32_t a, int32_t b) { return int32_t(uint32_t(a) - uint32_t(b)); }

inline int32_t intersection(int32_t a, int32_t b, int32_t s, int32_t t)
{
    // The signs differ, so the divisor is nonzero. Signed division truncates
    // toward zero, like tabledivide64, without borrowing a client's divider cache.
    int64_t const v = int64_t(a) + int64_t(sub(b, a)) * s / sub(s, t);
    return v <= INT32_MIN + 1 ? INT32_MIN + 1 : v >= INT32_MAX ? INT32_MAX : int32_t(v);
}

inline uint32_t magnitude(int32_t x)
{
    return x < 0 ? 0u - uint32_t(x) : uint32_t(x);
}

int32_t clipEdge(AndroidMapClip const &clip, AndroidMapContour in, AndroidMapContour out,
                 int32_t count, int32_t const *axis, int32_t bound, bool upper)
{
    auto const distance = [&](int i) { return upper ? sub(axis[i], bound) : sub(bound, axis[i]); };
    auto const length = [&](int i, int j) {
        return magnitude(sub(out.x[i], out.x[j])) + magnitude(sub(out.y[i], out.y[j]));
    };
    auto const splits = clip.splits;
    int written = 0, splitCount = 0;
    for (int start = 0; start < count; ++start)
    {
        if (in.next[start] < 0) continue;
        int const first = written;
        int i = start;
        do
        {
            int const j = in.next[i];
            if (unsigned(j) >= unsigned(count)) return 0;
            in.next[i] = -1;
            int const s = distance(i), t = distance(j);
            if (s < 0)
            {
                if (written == clip.capacity) return 0;
                out.x[written] = in.x[i];
                out.y[written] = in.y[i];
                out.next[written] = written + 1;
                ++written;
            }
            if ((s ^ t) < 0)
            {
                if (written == clip.capacity) return 0;
                out.x[written] = intersection(in.x[i], in.x[j], s, t);
                out.y[written] = intersection(in.y[i], in.y[j], s, t);
                if (s < 0) splits[splitCount++] = int16_t(written);
                out.next[written] = written + 1;
                ++written;
            }
            i = j;
        } while (in.next[i] >= 0);
        if (i != start) return 0;
        if (written >= first + 3) out.next[written - 1] = first;
        else written = first;
    }
    if (written <= 2) return 0;

    // Reconnect split contours in the original order. Equal costs keep the links.
    for (int z = 1; z < splitCount; ++z)
        for (int zz = 0; zz < z; ++zz)
        {
            int const a = splits[z], b = out.next[a], c = splits[zz], d = out.next[c];
            if (unsigned(b) >= unsigned(written) || unsigned(d) >= unsigned(written)) return 0;
            if (int32_t(length(a,d) + length(c,b)) < int32_t(length(a,b) + length(c,d)))
            {
                out.next[a] = d;
                out.next[c] = b;
            }
        }
    return written;
}
}

int32_t AndroidMap_clipPolygon(AndroidMapClip const *clip, int32_t count, int32_t flags)
{
    if (!clip || count <= 0 || count > clip->capacity || clip->capacity > INT16_MAX) return 0;
    auto const p = clip->points, q = clip->scratch;
    if (!p.x || !p.y || !p.next || !q.x || !q.y || !q.next || !clip->splits) return 0;
    if (flags & 0xa)
    {
        count = clipEdge(*clip, p, q, count, p.x, int32_t(uint32_t(clip->left) << 12), false);
        if (!count) return 0;
        count = clipEdge(*clip, q, p, count, q.y, int32_t(uint32_t(clip->top) << 12), false);
        if (!count) return 0;
    }
    if (flags & 0x5)
    {
        count = clipEdge(*clip, p, q, count, p.x, int32_t((uint32_t(clip->right)+1) << 12), true);
        if (!count) return 0;
        count = clipEdge(*clip, q, p, count, q.y, int32_t((uint32_t(clip->bottom)+1) << 12), true);
    }
    return count;
}
