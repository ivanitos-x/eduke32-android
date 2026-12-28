#include <stdint.h>
#include "voxel_bitmap.inc"

extern "C" bool EDukeVoxelRectIsFree(int32_t const *bits, int32_t stride, int32_t const *masks,
                                    int32_t x, int32_t y, int32_t width, int32_t height)
{
    return voxelRectIsFree(bits, stride, masks, x, y, width, height);
}

extern "C" void EDukeVoxelMarkRect(int32_t *bits, int32_t stride, int32_t const *masks,
                                  int32_t x, int32_t y, int32_t width, int32_t height)
{
    voxelMarkRect(bits, stride, masks, x, y, width, height);
}
