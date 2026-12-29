#pragma once
#include "klzw.h"
// Each engine retains its original independent scratch storage.
#define ANDROID_KLZW_SIZE 16384
#define ANDROID_KLZW_SIZE_PAD (ANDROID_KLZW_SIZE+(ANDROID_KLZW_SIZE>>4))
struct AndroidKlzwState {
    char lzwtmpbuf[ANDROID_KLZW_SIZE_PAD], lzwrawbuf[ANDROID_KLZW_SIZE_PAD], lzwcompbuf[ANDROID_KLZW_SIZE_PAD];
    int16_t lzwbuf2[ANDROID_KLZW_SIZE_PAD], lzwbuf3[ANDROID_KLZW_SIZE_PAD];
};
extern "C" int32_t AndroidKlzw_Read(AndroidKlzwState *, void *, int, int, intptr_t, klzw_readfunc);
extern "C" void AndroidKlzw_Write(AndroidKlzwState *, void const *, int, int, intptr_t, klzw_writefunc);
