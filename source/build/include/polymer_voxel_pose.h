#ifndef EDUKE_POLYMER_VOXEL_POSE_H
#define EDUKE_POLYMER_VOXEL_POSE_H

#include <stdint.h>

// Header-only, game-local computation: never passes a sprite/model pointer
// across DSOs, touches GL, or stores an outstanding draw request.
#if defined(_MSC_VER)
#define EDUKE_VOXEL_POSE_INLINE __forceinline
#elif defined(__GNUC__) || defined(__clang__)
#define EDUKE_VOXEL_POSE_INLINE inline __attribute__((always_inline))
#else
#define EDUKE_VOXEL_POSE_INLINE inline
#endif

static EDUKE_VOXEL_POSE_INLINE float swLegacyVoxelYaw(int angle, int modelOffset)
{
    // Build XY yaw has the opposite sign around Polymer's world Y axis.
    return -((angle + modelOffset) & 2047) * (360.f / 2048.f);
}

static EDUKE_VOXEL_POSE_INLINE int swLegacyVoxelXRepeat(int repeat, bool originalWall)
{
    return originalWall ? repeat * 5 / 4 : repeat;
}

struct PolymerVoxelPoseInput
{
    int32_t x, y, z, offsetX, offsetY, offsetZ;
    int32_t angle, modelAngleOffset, xrepeat, yrepeat, yoffset, modelSizeZ;
    float scale, bscale, pivotX, pivotY, pivotZ;
    bool xflip, yflip, centered, slab, facing, legacyPose, originalWall;
};

struct PolymerVoxelPose
{
    float translateX, translateY, translateZ;
    float yaw;
    float scaleX, scaleY, scaleZ;
    float pivotX, pivotY, pivotZ;
};

// Preserve the original float operation order and GL transform sequence.
// Adapter-specific flags (including original owner wall status) are provided
// explicitly, not inferred from a shared tile ID or a mutated map sprite.
static EDUKE_VOXEL_POSE_INLINE PolymerVoxelPose polymerVoxelPose(PolymerVoxelPoseInput const &p)
{
    float const yFlip = p.yflip ? -1.f : 1.f;
    float const offsetSign = yFlip < 0.f && !p.facing ? -1.f : 1.f;
    float const worldZ = p.z + p.offsetZ - p.yoffset * p.yrepeat * 4.f * p.bscale * offsetSign;
    float yaw = (p.angle + p.modelAngleOffset) * (360.f / 2048.f);
    int xrepeat = p.xrepeat;
    if (p.legacyPose)
    {
        yaw = swLegacyVoxelYaw(p.angle, p.modelAngleOffset);
        xrepeat = swLegacyVoxelXRepeat(xrepeat, p.originalWall);
    }
    float const xy = xrepeat * p.scale * p.bscale / 4.f;
    float const z = p.yrepeat * p.scale * p.bscale / 4.f;
    float anchorZ = p.modelSizeZ * .5f;
    if (!p.centered)
        anchorZ += p.pivotZ;
    else if (!p.slab)
        anchorZ = p.pivotZ;
    if (yFlip < 0.f)
        anchorZ = p.modelSizeZ - anchorZ;

    return {float(p.y + p.offsetY), -worldZ / 16.f, float(-(p.x + p.offsetX)), yaw,
            p.xflip ? xy : -xy, p.yflip ? z : -z, xy,
            -p.pivotX, -p.pivotY, -anchorZ};
}

#undef EDUKE_VOXEL_POSE_INLINE
#endif
