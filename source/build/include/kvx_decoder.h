#ifndef EDUKE_KVX_DECODER_H
#define EDUKE_KVX_DECODER_H

#include <stddef.h>
#include <stdint.h>

// All views borrow immutable caller-owned bytes. No allocations, VFS, cache,
// remapping, or GL state. The Classic and original GL column conventions are
// deliberately distinct: Classic honors the X-offset table; GL historically
// walks packed columns in order, using only the XY-offset differences.
enum class KVXColumnMode : uint8_t { ClassicOffsets, PackedGL };
enum class KVXTail : uint8_t { End, Limit, LegacySmallMip, Truncated, InvalidMip };
enum class KVXMipPolicy : uint8_t { LegacySmallTail, AllBounded };

struct KVXMipView
{
    uint8_t const *bytes; // starts at sizeX, excludes the four-byte mip length
    size_t length;
    int32_t size[3], pivot256[3];
    size_t xyTable, slabData;
    KVXColumnMode mode;
};

struct KVXFileView
{
    uint8_t const *palette; // raw original 768-byte palette, never remapped
    size_t count;
    KVXTail tail;
};

using KVXSlabVisitor = void (*)(void *opaque, int32_t x, int32_t y, uint8_t z,
                               uint8_t count, uint8_t flags, uint8_t const *colors);

// Decode and validate every slab of a single mip before returning a view.
extern "C" bool EDukeKVXDecodeMip(uint8_t const *bytes, size_t length, KVXColumnMode mode,
                                  KVXMipView *out);
// Retain only complete, valid mips. A valid first mip is mandatory; later
// truncated/malformed/legacy-small tails are reported separately and ignored.
// Limit 1 is appropriate for the original GL path, which only consumes mip 0.
extern "C" bool EDukeKVXDecodeFile(uint8_t const *bytes, size_t length, KVXColumnMode mode,
                                   KVXMipView *mips, size_t limit, KVXFileView *out);
 // NBlood RFF Classic did not use the Duke/SW legacy-small heuristic.
extern "C" bool EDukeKVXDecodeFileWithPolicy(uint8_t const *bytes, size_t length, KVXColumnMode mode,
                                             KVXMipView *mips, size_t limit, KVXFileView *out,
                                             KVXMipPolicy policy);
// Only use on a successfully decoded view whose underlying bytes remain unchanged.
// Visit in x/y/z order, preserving native indices, flags and run boundaries.
extern "C" bool EDukeKVXVisitSlabs(KVXMipView const *mip, void *opaque, KVXSlabVisitor visit);
#endif
