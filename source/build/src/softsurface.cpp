/*
 * softsurface.cpp
 *  An 8-bit rendering surface that can quickly upscale and blit 8-bit paletted buffers to an external 32-bit buffer.
 *
 * Copyright © 2018, Alex Dawson. All rights reserved.
 */

#include "softsurface.h"

#include "pragmas.h"
#include "build.h"
#include "../include/softsurface_blit.h"

#ifndef EDUKE_SHARED_SOFTSURFACE_BLIT
#include "../include/softsurface_blit.inc"
#endif

static uint8_t* buffer;
static vec2_t bufferRes;

static vec2_t destBufferRes;

static uint32_t yScale16;

static uint32_t pPal[256];

// lookup table to find the source position within a scanline
static uint16_t* scanPosLookupTable;

static uint32_t countTrailingZeros(uint32_t u)
{
#if (defined __GNUC__  && __GNUC__>=3) || defined __clang__
    return __builtin_ctz(u);
#elif defined _MSC_VER
    DWORD result;
    _BitScanForward(&result, u);
    return result;
#else
    uint32_t last = u;
    for (; u != 0; last = u, u >>= 1);
    return last;
#endif
}

bool softsurface_initialize(vec2_t bufferResolution,
                            vec2_t destBufferResolution)
{
    if (buffer)
        softsurface_destroy();

    if (bufferResolution.x <= 0 || bufferResolution.x > 65536 || bufferResolution.y <= 0 ||
        destBufferResolution.x <= 0 || destBufferResolution.y < bufferResolution.y)
        return false;

    uint64_t const bytes = (uint64_t(bufferResolution.x) * bufferResolution.y + 15) & ~uint64_t(15);
    uint64_t const allocation = bytes + sizeof(uint16_t) * uint64_t(destBufferResolution.x);
    uint64_t const yScale = (uint64_t(destBufferResolution.y) << 16) / bufferResolution.y;
    if (allocation > SIZE_MAX || yScale > UINT32_MAX)
        return false;

    bufferRes = bufferResolution;
    destBufferRes = destBufferResolution;
    yScale16 = uint32_t(yScale);
    buffer = (uint8_t *)Xmalloc(size_t(allocation));
    scanPosLookupTable = (uint16_t *)(buffer + size_t(bytes));

    uint64_t const xStep = (uint64_t(bufferRes.x) << 16) / destBufferRes.x;
    // A 1:1 blit samples the same column. For scaling, retain the existing
    // sampling phase and keep the last sample in the source row.
    uint64_t sample = bufferRes.x == destBufferRes.x ? 0 : xStep;
    for (int32_t x = 0; x < destBufferRes.x; ++x)
    {
        scanPosLookupTable[x] = uint16_t(min(sample >> 16, uint64_t(bufferRes.x - 1)));
        sample += xStep;
    }

    return true;
}

void softsurface_destroy()
{
    if (!buffer)
        return;

    DO_FREE_AND_NULL(buffer);

    scanPosLookupTable = 0;

    yScale16 = 0;

    bufferRes = {};
    destBufferRes = {};
}

void softsurface_setPalette(void* pPalette,
                            uint32_t destRedMask,
                            uint32_t destGreenMask,
                            uint32_t destBlueMask)
{
    if (!buffer)
        return;
    if (!pPalette)
        return;

    uint32_t destRedShift = countTrailingZeros(destRedMask);
    uint32_t destRedLoss = 8 - countTrailingZeros((destRedMask>>destRedShift)+1);
    uint32_t destGreenShift = countTrailingZeros(destGreenMask);
    uint32_t destGreenLoss = 8 - countTrailingZeros((destGreenMask>>destGreenShift)+1);
    uint32_t destBlueShift = countTrailingZeros(destBlueMask);
    uint32_t destBlueLoss = 8 - countTrailingZeros((destBlueMask>>destBlueShift)+1);

    uint8_t* pUI8Palette = (uint8_t*) pPalette;
    for (int i = 0; i < 256; ++i)
    {
        pPal[i] = ((pUI8Palette[sizeof(uint32_t)*i] >> destRedLoss << destRedShift) & destRedMask) |
                  ((pUI8Palette[sizeof(uint32_t)*i+1] >> destGreenLoss << destGreenShift) & destGreenMask) |
                  ((pUI8Palette[sizeof(uint32_t)*i+2] >> destBlueLoss << destBlueShift) & destBlueMask);
    }
}

uint8_t* softsurface_getBuffer()
{
    return buffer;
}

vec2_t softsurface_getBufferResolution()
{
    return bufferRes;
}

vec2_t softsurface_getDestinationBufferResolution()
{
    return destBufferRes;
}

void softsurface_blitBuffer(void* destBuffer, uint32_t destBpp, size_t destPitchBytes)
{
    if (!buffer)
        return;

    SoftsurfaceBlitContext const context{
        buffer, scanPosLookupTable, pPal, size_t(bufferRes.x), uint32_t(bufferRes.y),
        uint32_t(destBufferRes.x), uint32_t(destBufferRes.y), yScale16
    };
#ifdef EDUKE_SHARED_SOFTSURFACE_BLIT
    EDukeSoftsurfaceBlit(&context, destBuffer, destBpp, destPitchBytes);
#else
    softsurfaceBlit(context, destBuffer, destBpp, destPitchBytes);
#endif
}

void softsurface_blitBuffer(uint32_t* destBuffer, uint32_t destBpp)
{
    softsurface_blitBuffer(destBuffer, destBpp, 0);
}
