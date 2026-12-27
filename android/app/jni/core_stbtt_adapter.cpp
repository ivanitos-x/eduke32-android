// Hidden original STBTT ABI in each ImGui client; only raster scratch memory
// uses the existing client allocator. The caller keeps the font/atlas data.
#include "imgui.h"
#include "core_stbtt.h"
#include "imstb_truetype.h"
#if defined(__GNUC__)
#define EDUKE_FONT_HIDDEN __attribute__((visibility("hidden")))
#else
#define EDUKE_FONT_HIDDEN
#endif
static void *client_allocate(size_t bytes) { return ImGui::MemAlloc(bytes); }
static void client_release(void *p) { ImGui::MemFree(p); }
static const EdukeFontAllocator allocator{client_allocate,client_release};
extern "C" EDUKE_FONT_HIDDEN int stbtt_GetFontOffsetForIndex(const unsigned char *data, int index) { return EdukeFont_GetFontOffsetForIndex(data,index); }
extern "C" EDUKE_FONT_HIDDEN int stbtt_InitFont(stbtt_fontinfo *info, const unsigned char *data, int offset) { return EdukeFont_InitFont(info,data,offset); }
extern "C" EDUKE_FONT_HIDDEN int stbtt_FindGlyphIndex(const stbtt_fontinfo *info, int unicode_codepoint) { return EdukeFont_FindGlyphIndex(info,unicode_codepoint); }
extern "C" EDUKE_FONT_HIDDEN float stbtt_ScaleForPixelHeight(const stbtt_fontinfo *info, float pixels) { return EdukeFont_ScaleForPixelHeight(info,pixels); }
extern "C" EDUKE_FONT_HIDDEN void stbtt_GetFontVMetrics(const stbtt_fontinfo *info, int *ascent, int *descent, int *lineGap) { EdukeFont_GetFontVMetrics(info,ascent,descent,lineGap); }
extern "C" EDUKE_FONT_HIDDEN void stbtt_GetGlyphHMetrics(const stbtt_fontinfo *info, int glyph_index, int *advanceWidth, int *leftSideBearing) { EdukeFont_GetGlyphHMetrics(info,glyph_index,advanceWidth,leftSideBearing); }
extern "C" EDUKE_FONT_HIDDEN void stbtt_GetGlyphBitmapBox(const stbtt_fontinfo *font, int glyph, float scale_x, float scale_y, int *ix0, int *iy0, int *ix1, int *iy1) { EdukeFont_GetGlyphBitmapBox(font,glyph,scale_x,scale_y,ix0,iy0,ix1,iy1); }
extern "C" EDUKE_FONT_HIDDEN void stbtt_GetGlyphBitmapBoxSubpixel(const stbtt_fontinfo *font, int glyph, float scale_x, float scale_y,float shift_x, float shift_y, int *ix0, int *iy0, int *ix1, int *iy1) { EdukeFont_GetGlyphBitmapBoxSubpixel(font,glyph,scale_x,scale_y,shift_x,shift_y,ix0,iy0,ix1,iy1); }
extern "C" EDUKE_FONT_HIDDEN void stbtt_MakeGlyphBitmapSubpixelPrefilter(const stbtt_fontinfo *info, unsigned char *output, int out_w, int out_h, int out_stride, float scale_x, float scale_y, float shift_x, float shift_y, int oversample_x, int oversample_y, float *sub_x, float *sub_y, int glyph) { EdukeFont_MakeGlyphBitmapSubpixelPrefilter(info,output,out_w,out_h,out_stride,scale_x,scale_y,shift_x,shift_y,oversample_x,oversample_y,sub_x,sub_y,glyph, &allocator); }
