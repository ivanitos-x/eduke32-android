#include "compat.h"
#include "glad/glad.h"
#include "sdl_inc.h"
#include "android_palette_gl.h"

namespace
{
#include "android_palette_init.inc"
}

extern "C" bool EDukeInitializePaletteGL(AndroidPaletteGL *gles, int width, int height,
                                        GLuint *program, GLuint *quad, GLuint *vertexArray,
                                        GLuint *textures, GLint *correction,
                                        void (*bindVertices)(), void (*setPalette)(void *), void *colors)
{
    return InitializePaletteGL(*gles, width, height, *program, *quad, *vertexArray,
                               textures, *correction, bindVertices, setPalette, colors);
}
