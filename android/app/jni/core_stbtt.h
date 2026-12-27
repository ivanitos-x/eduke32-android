#pragma once
#include <stddef.h>
struct stbtt_fontinfo;
struct EdukeFontAllocator {
    void *(*allocate)(size_t);
    void (*release)(void *);
};
extern "C" {
int EdukeFont_GetFontOffsetForIndex(const unsigned char *data, int index);
int EdukeFont_InitFont(stbtt_fontinfo *info, const unsigned char *data, int offset);
int EdukeFont_FindGlyphIndex(const stbtt_fontinfo *info, int unicode_codepoint);
float EdukeFont_ScaleForPixelHeight(const stbtt_fontinfo *info, float pixels);
void EdukeFont_GetFontVMetrics(const stbtt_fontinfo *info, int *ascent, int *descent, int *lineGap);
void EdukeFont_GetGlyphHMetrics(const stbtt_fontinfo *info, int glyph_index, int *advanceWidth, int *leftSideBearing);
void EdukeFont_GetGlyphBitmapBox(const stbtt_fontinfo *font, int glyph, float scale_x, float scale_y, int *ix0, int *iy0, int *ix1, int *iy1);
void EdukeFont_GetGlyphBitmapBoxSubpixel(const stbtt_fontinfo *font, int glyph, float scale_x, float scale_y,float shift_x, float shift_y, int *ix0, int *iy0, int *ix1, int *iy1);
void EdukeFont_MakeGlyphBitmapSubpixelPrefilter(const stbtt_fontinfo *info, unsigned char *output, int out_w, int out_h, int out_stride, float scale_x, float scale_y, float shift_x, float shift_y, int oversample_x, int oversample_y, float *sub_x, float *sub_y, int glyph, const EdukeFontAllocator *allocator);
}
