#include "compat.h"
#include "android_png_writer.h"
#include "../../../source/build/src/png_writer_kernel.inc"
extern "C" void AndroidPngWriter_SetPal(pngwrite_t *state, AndroidPngWriterOps const *ops, uint8_t const *data, int count) { pngSetPalKernel(*state, *ops, data, count); }
extern "C" void AndroidPngWriter_SetText(pngwrite_t *state, AndroidPngWriterOps const *ops, char const *key, char const *text) { pngSetTextKernel(*state, *ops, key, text); }
extern "C" void AndroidPngWriter_Write(pngwrite_t *state, AndroidPngWriterOps const *ops, buildvfs_FILE file, int width, int height, uint8_t type, uint8_t const *data) { pngWriteKernel(*state, *ops, file, width, height, type, data); }
