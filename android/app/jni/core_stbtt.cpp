// Shared CPU-only stb_truetype; no atlas, GL, GImGui, or global allocator state.
#include "imgui.h"
#include "imgui_internal.h"
#include "core_stbtt.h"
#include <cstdlib>

static void *font_allocate(size_t bytes, void *owner)
{
    if (!owner) std::abort();
    return static_cast<const EdukeFontAllocator *>(owner)->allocate(bytes);
}
static void font_release(void *p, void *owner)
{
    if (!owner) std::abort();
    static_cast<const EdukeFontAllocator *>(owner)->release(p);
}

#define STBRP_STATIC
#define STBRP_ASSERT(x) do { IM_ASSERT(x); } while (0)
#define STBRP_SORT ImQsort
#define STB_RECT_PACK_IMPLEMENTATION
#include "imstb_rectpack.h"

#define STBTT_malloc(x,u)   font_allocate((x),(u))
#define STBTT_free(x,u)     font_release((x),(u))
#define STBTT_assert(x)     do { IM_ASSERT(x); } while(0)
#define STBTT_fmod(x,y)     ImFmod(x,y)
#define STBTT_sqrt(x)       ImSqrt(x)
#define STBTT_pow(x,y)      ImPow(x,y)
#define STBTT_fabs(x)       ImFabs(x)
#define STBTT_ifloor(x)     ((int)ImFloor(x))
#define STBTT_iceil(x)      ((int)ImCeil(x))
#define STBTT_strlen(x)     ImStrlen(x)
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include "imstb_truetype.h"

extern "C" int EdukeFont_GetFontOffsetForIndex(const unsigned char *data, int index) { return stbtt_GetFontOffsetForIndex(data,index); }
extern "C" int EdukeFont_InitFont(stbtt_fontinfo *info, const unsigned char *data, int offset) { return stbtt_InitFont(info,data,offset); }
extern "C" int EdukeFont_FindGlyphIndex(const stbtt_fontinfo *info, int unicode_codepoint) { return stbtt_FindGlyphIndex(info,unicode_codepoint); }
extern "C" float EdukeFont_ScaleForPixelHeight(const stbtt_fontinfo *info, float pixels) { return stbtt_ScaleForPixelHeight(info,pixels); }
extern "C" void EdukeFont_GetFontVMetrics(const stbtt_fontinfo *info, int *ascent, int *descent, int *lineGap) { stbtt_GetFontVMetrics(info,ascent,descent,lineGap); }
extern "C" void EdukeFont_GetGlyphHMetrics(const stbtt_fontinfo *info, int glyph_index, int *advanceWidth, int *leftSideBearing) { stbtt_GetGlyphHMetrics(info,glyph_index,advanceWidth,leftSideBearing); }
extern "C" void EdukeFont_GetGlyphBitmapBox(const stbtt_fontinfo *font, int glyph, float scale_x, float scale_y, int *ix0, int *iy0, int *ix1, int *iy1) { stbtt_GetGlyphBitmapBox(font,glyph,scale_x,scale_y,ix0,iy0,ix1,iy1); }
extern "C" void EdukeFont_GetGlyphBitmapBoxSubpixel(const stbtt_fontinfo *font, int glyph, float scale_x, float scale_y,float shift_x, float shift_y, int *ix0, int *iy0, int *ix1, int *iy1) { stbtt_GetGlyphBitmapBoxSubpixel(font,glyph,scale_x,scale_y,shift_x,shift_y,ix0,iy0,ix1,iy1); }
extern "C" void EdukeFont_MakeGlyphBitmapSubpixelPrefilter(const stbtt_fontinfo *info, unsigned char *output, int out_w, int out_h, int out_stride, float scale_x, float scale_y, float shift_x, float shift_y, int oversample_x, int oversample_y, float *sub_x, float *sub_y, int glyph, const EdukeFontAllocator *allocator)
{
    // STBTT's allocation context is per-fontinfo, but ImGui formerly ignored
    // userdata. Never persist a client allocator or modify its font object.
    if (!allocator || !allocator->allocate || !allocator->release) std::abort();
    stbtt_fontinfo local;
    memcpy(&local, info, sizeof(local));
    local.userdata = const_cast<EdukeFontAllocator *>(allocator);
    stbtt_MakeGlyphBitmapSubpixelPrefilter(&local,output,out_w,out_h,out_stride,scale_x,scale_y,shift_x,shift_y,oversample_x,oversample_y,sub_x,sub_y,glyph);
}
