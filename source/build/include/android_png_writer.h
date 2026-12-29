#pragma once
#include "pngwrite.h"
struct AndroidPngWriterOps {
    void *(*alloc)(size_t);
    void *(*zeroAlloc)(size_t, size_t);
    void *(*resize)(void *, size_t);
    void (*release)(void *);
    void (*write)(buildvfs_FILE, void const *, size_t);
    mz_ulong (*bound)(mz_ulong);
    int (*encode)(unsigned char *, mz_ulong *, unsigned char const *, mz_ulong);
    uint32_t (*crc)(void const *, int, uint32_t);
    void (*checkKeyword)(unsigned);
};
extern "C" void AndroidPngWriter_SetPal(pngwrite_t *, AndroidPngWriterOps const *, uint8_t const *, int);
extern "C" void AndroidPngWriter_SetText(pngwrite_t *, AndroidPngWriterOps const *, char const *, char const *);
extern "C" void AndroidPngWriter_Write(pngwrite_t *, AndroidPngWriterOps const *, buildvfs_FILE, int, int, uint8_t, uint8_t const *);
