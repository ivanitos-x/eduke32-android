#ifdef EDUKE_SHARED_VOXEL_BITMAP
extern "C" bool EDukeVoxelRectIsFree(int32_t const *bits, int32_t stride, int32_t const *masks,
                                    int32_t x, int32_t y, int32_t width, int32_t height);
extern "C" void EDukeVoxelMarkRect(int32_t *bits, int32_t stride, int32_t const *masks,
                                  int32_t x, int32_t y, int32_t width, int32_t height);
#else
#include "voxel_bitmap.inc"
#endif

static bool isrectfree(int32_t x, int32_t y, int32_t width, int32_t height)
{
#ifdef EDUKE_SHARED_VOXEL_BITMAP
    return EDukeVoxelRectIsFree(zbit, mytexo5, pow2m1, x, y, width, height);
#else
    return voxelRectIsFree(zbit, mytexo5, pow2m1, x, y, width, height);
#endif
}

static void setrect(int32_t x, int32_t y, int32_t width, int32_t height)
{
#ifdef EDUKE_SHARED_VOXEL_BITMAP
    EDukeVoxelMarkRect(zbit, mytexo5, pow2m1, x, y, width, height);
#else
    voxelMarkRect(zbit, mytexo5, pow2m1, x, y, width, height);
#endif
}
