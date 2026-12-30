#include "kvx_decoder.h"

namespace
{
uint32_t le32(uint8_t const *p)
{
    return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}

uint16_t le16(uint8_t const *p)
{
    return uint16_t(p[0] | (uint16_t(p[1]) << 8));
}

int32_t sle32(uint8_t const *p)
{
    auto const v = le32(p);
    return v <= INT32_MAX ? int32_t(v) : int32_t(int64_t(v) - INT64_C(4294967296));
}

// Same traversal for validation and visiting; no allocations or implicit
// mutation. Packed GL intentionally ignores the X-offset values (legacy GL
// parsers do that too), but both modes require bounded complete slab streams.
bool walk(KVXMipView const &m, void *opaque, KVXSlabVisitor visit)
{
    size_t packed = m.slabData;
    for (int32_t x = 0; x < m.size[0]; ++x)
    {
        size_t x0 = 0, x1 = 0;
        if (m.mode == KVXColumnMode::ClassicOffsets)
        {
            const size_t a = le32(m.bytes + 24 + size_t(x) * 4);
            const size_t b = le32(m.bytes + 28 + size_t(x) * 4);
            if (a > m.length - 24 || b > m.length - 24 || b < a || a < m.slabData - 24)
                return false;
            x0 = a + 24;
            x1 = b + 24;
        }
        auto const xy = m.bytes + m.xyTable + size_t(x) * (size_t(m.size[1]) + 1) * 2;
        for (int32_t y = 0; y < m.size[1]; ++y)
        {
            uint32_t const a = le16(xy + size_t(y) * 2);
            uint32_t const b = le16(xy + size_t(y + 1) * 2);
            if (b < a)
                return false;
            size_t pos, end;
            if (m.mode == KVXColumnMode::ClassicOffsets)
            {
                // Classic drawvox uses signed short column offsets.
                if (b > INT16_MAX || b > x1 - x0)
                    return false;
                pos = x0 + a;
                end = x0 + b;
            }
            else
            {
                if (b - a > m.length - packed)
                    return false;
                pos = packed;
                end = packed += b - a;
            }
            int32_t lastz = 0;
            while (pos < end)
            {
                if (end - pos < 3)
                    return false;
                auto const p = m.bytes + pos;
                auto const z = p[0], run = p[1], flags = p[2];
                if (!run || run > end - pos - 3 || z < lastz || int32_t(z) + run > m.size[2])
                    return false;
                if (visit)
                    visit(opaque, x, y, z, run, flags, p + 3);
                lastz = int32_t(z) + run;
                pos += 3 + run;
            }
        }
    }
    return true;
}
} // namespace

extern "C" bool EDukeKVXDecodeMip(uint8_t const *bytes, size_t length, KVXColumnMode mode, KVXMipView *out)
{
    if (!out)
        return false;
    *out = {};
    if (!bytes || length < 24 || length > INT32_MAX ||
        (mode != KVXColumnMode::ClassicOffsets && mode != KVXColumnMode::PackedGL))
        return false;
    KVXMipView result{};
    result.bytes = bytes;
    result.length = length;
    result.mode = mode;
    for (int i = 0; i < 3; ++i)
    {
        result.size[i] = sle32(bytes + i * 4);
        result.pivot256[i] = sle32(bytes + 12 + i * 4);
        if (result.size[i] <= 0)
            return false;
    }
    uint64_t const xy = uint64_t(result.size[0]) * uint64_t(result.size[1]);
    // Existing GL occupancy operations use signed 32-bit indices and +31.
    if (xy > uint64_t(INT32_MAX - 31) / uint32_t(result.size[2]))
        return false;
    uint64_t const table = 24 + (uint64_t(result.size[0]) + 1) * 4;
    uint64_t const slab = table + uint64_t(result.size[0]) * (uint64_t(result.size[1]) + 1) * 2;
    if (slab > length || (mode == KVXColumnMode::ClassicOffsets &&
        (length > INT32_MAX - 15 || result.size[0] > (INT32_MAX >> 8) || result.size[1] > (INT32_MAX >> 8))))
        return false;
    result.xyTable = size_t(table);
    result.slabData = size_t(slab);
    if (!walk(result, nullptr, nullptr))
        return false;
    *out = result;
    return true;
}

extern "C" bool EDukeKVXDecodeFileWithPolicy(uint8_t const *bytes, size_t length, KVXColumnMode mode,
                                            KVXMipView *mips, size_t limit, KVXFileView *out,
                                            KVXMipPolicy policy)
{
    if (!out)
        return false;
    *out = {};
    if (!bytes || !mips || !limit || length < 768 + 4 || length > INT32_MAX ||
        (policy != KVXMipPolicy::LegacySmallTail && policy != KVXMipPolicy::AllBounded))
        return false;
    size_t const payload = length - 768;
    size_t pos = 0, prev = 0;
    out->palette = bytes + payload;
    while (out->count < limit)
    {
        if (pos == payload)
        {
            out->tail = KVXTail::End;
            break;
        }
        if (payload - pos < 4)
        {
            out->tail = KVXTail::Truncated;
            break;
        }
        uint32_t const mipLength = le32(bytes + pos);
        // Preserve the existing qloadkvx Ion Fury heuristic; a bad later
        // mip must not invalidate a valid primary mip and palette.
        if (policy == KVXMipPolicy::LegacySmallTail && out->count && mipLength < (prev / 9) * 2)
        {
            out->tail = KVXTail::LegacySmallMip;
            break;
        }
        if (mipLength > payload - pos - 4)
        {
            out->tail = KVXTail::Truncated;
            break;
        }
        KVXMipView mip{};
        if (!EDukeKVXDecodeMip(bytes + pos + 4, mipLength, mode, &mip))
        {
            out->tail = KVXTail::InvalidMip;
            break;
        }
        mips[out->count++] = mip;
        pos += 4 + mipLength;
        prev = mipLength;
    }
    if (out->count == limit)
        out->tail = pos == payload ? KVXTail::End : KVXTail::Limit;
    if (!out->count)
    {
        out->palette = nullptr;
        return false;
    }
    return true;
}

extern "C" bool EDukeKVXDecodeFile(uint8_t const *bytes, size_t length, KVXColumnMode mode,
                                   KVXMipView *mips, size_t limit, KVXFileView *out)
{
    return EDukeKVXDecodeFileWithPolicy(bytes, length, mode, mips, limit, out, KVXMipPolicy::LegacySmallTail);
}

extern "C" bool EDukeKVXVisitSlabs(KVXMipView const *mip, void *opaque, KVXSlabVisitor visit)
{
    if (!mip || !visit)
        return false;
    KVXMipView validated{};
    if (!EDukeKVXDecodeMip(mip->bytes, mip->length, mip->mode, &validated))
        return false;
    return walk(validated, opaque, visit);
}
