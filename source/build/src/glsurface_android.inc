#include "sdl_inc.h"
#include "android_palette_gl.h"

namespace
{
// The indexed Classic frame is presented by GLES itself. GL4ES can keep
// translating the 3D renderers without rewriting the palette blit shaders.
AndroidPaletteGL gles;
uint8_t *pixels;
vec2_t resolution;
uint8_t framePalette[256 * 4];
GLuint textures[2], quad, program, vertexArray;
GLint correction;
bool paletteDirty;

constexpr GLenum presentationTests[] = {
    GL_DEPTH_TEST, GL_STENCIL_TEST, GL_SCISSOR_TEST, GL_CULL_FACE, GL_BLEND,
};

struct VertexAttribute
{
    GLint size, type, normalized, stride, enabled, buffer;
    void *pointer;

    void capture(GLuint index)
    {
        gles.GetVertexAttribiv(index, GL_VERTEX_ATTRIB_ARRAY_SIZE, &size);
        gles.GetVertexAttribiv(index, GL_VERTEX_ATTRIB_ARRAY_TYPE, &type);
        gles.GetVertexAttribiv(index, GL_VERTEX_ATTRIB_ARRAY_NORMALIZED, &normalized);
        gles.GetVertexAttribiv(index, GL_VERTEX_ATTRIB_ARRAY_STRIDE, &stride);
        gles.GetVertexAttribiv(index, GL_VERTEX_ATTRIB_ARRAY_ENABLED, &enabled);
        gles.GetVertexAttribiv(index, GL_VERTEX_ATTRIB_ARRAY_BUFFER_BINDING, &buffer);
        gles.GetVertexAttribPointerv(index, GL_VERTEX_ATTRIB_ARRAY_POINTER, &pointer);
    }

    void restore(GLuint index) const
    {
        gles.BindBuffer(GL_ARRAY_BUFFER, buffer);
        gles.VertexAttribPointer(index, size, type, normalized, stride, pointer);
        (enabled ? gles.EnableVertexAttribArray : gles.DisableVertexAttribArray)(index);
    }
};

void BindPaletteVertices()
{
    gles.BindBuffer(GL_ARRAY_BUFFER, quad);
    gles.VertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat), nullptr);
    gles.VertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat),
                            reinterpret_cast<void const *>(2 * sizeof(GLfloat)));
    gles.EnableVertexAttribArray(0);
    gles.EnableVertexAttribArray(1);
}

#ifndef EDUKE_SHARED_PALETTE_SURFACE_INIT
#include "android_palette_init.inc"
#endif
} // namespace

bool glsurface_initialize(vec2_t size)
{
    glsurface_destroy();
    resolution = size;
    pixels = static_cast<uint8_t *>(Xcalloc(size.x, size.y));
#ifdef EDUKE_SHARED_PALETTE_SURFACE_INIT
    return EDukeInitializePaletteGL(&gles, size.x, size.y, &program, &quad, &vertexArray,
                                    textures, &correction, BindPaletteVertices, glsurface_setPalette, curpalettefaded);
#else
    return InitializePaletteGL(gles, size.x, size.y, program, quad, vertexArray,
                               textures, correction, BindPaletteVertices, glsurface_setPalette, curpalettefaded);
#endif
}

#ifdef EDUKE_ANDROID_VOIDSW
void SW_ForgetLostPaletteGL()
{
    // Retain the CPU frame until videoAllocateBuffers rebuilds it.
    program = vertexArray = quad = textures[0] = textures[1] = 0;
}
#endif

void glsurface_destroy()
{
    DO_FREE_AND_NULL(pixels);
    if (!program)
        return;

    if (vertexArray)
    {
        gles.DeleteVertexArrays(1, &vertexArray);
        vertexArray = 0;
    }
    gles.DeleteTextures(2, textures);
    gles.DeleteBuffers(1, &quad);
    gles.DeleteProgram(program);
    program = 0;
}

void glsurface_setPalette(void *colors)
{
    if (!colors)
        return;
    Bmemcpy(framePalette, colors, sizeof(framePalette));
    paletteDirty = true;
}

void *glsurface_getBuffer() { return pixels; }
vec2_t glsurface_getBufferResolution() { return resolution; }
bool glsurface_androidReady() { return program != 0; }
void glsurface_refresh() {}

void glsurface_blitBuffer()
{
    if (!program)
        return;

    GLint previousProgram, previousUnit, previousBuffer, previousAlignment, previousFramebuffer;
    GLint previousTextures[2];
    GLint previousViewport[4];
    GLboolean previousColorMask[4];
    GLboolean enabledTests[ARRAY_SIZE(presentationTests)];
    GLint previousArray = 0;
    VertexAttribute previousAttributes[2];
    // The GLES blit bypasses GL4ES. Leave its native state intact so the next
    // GL4ES draw can still rely on its cached state, even after a live switch.
    gles.GetIntegerv(GL_CURRENT_PROGRAM, &previousProgram);
    gles.GetIntegerv(GL_ACTIVE_TEXTURE, &previousUnit);
    gles.GetIntegerv(GL_ARRAY_BUFFER_BINDING, &previousBuffer);
    gles.GetIntegerv(GL_UNPACK_ALIGNMENT, &previousAlignment);
    gles.GetIntegerv(GL_FRAMEBUFFER_BINDING, &previousFramebuffer);
    gles.GetIntegerv(GL_VIEWPORT, previousViewport);
    gles.GetBooleanv(GL_COLOR_WRITEMASK, previousColorMask);

    int width = 0, height = 0;
    if (SDL_Window *window = SDL_GL_GetCurrentWindow())
        SDL_GL_GetDrawableSize(window, &width, &height);
    if (height <= 0 || width < height)
        return;
    gles.BindFramebuffer(GL_FRAMEBUFFER, 0);
    gles.Viewport(0, 0, width, height);
    gles.ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    for (unsigned i = 0; i < ARRAY_SIZE(presentationTests); ++i)
    {
        GLenum const test = presentationTests[i];
        enabledTests[i] = gles.IsEnabled(test);
        if (enabledTests[i])
            gles.Disable(test);
    }
    gles.UseProgram(program);
    gles.Uniform3f(correction, g_glColorCorrection.x, g_glColorCorrection.y, g_glColorCorrection.z);
    gles.PixelStorei(GL_UNPACK_ALIGNMENT, 1);

    gles.ActiveTexture(GL_TEXTURE0);
    gles.GetIntegerv(GL_TEXTURE_BINDING_2D, &previousTextures[0]);
    gles.BindTexture(GL_TEXTURE_2D, textures[0]);
    gles.TexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, resolution.x, resolution.y, GL_LUMINANCE, GL_UNSIGNED_BYTE, pixels);
    gles.ActiveTexture(GL_TEXTURE1);
    gles.GetIntegerv(GL_TEXTURE_BINDING_2D, &previousTextures[1]);
    gles.BindTexture(GL_TEXTURE_2D, textures[1]);
    if (paletteDirty)
    {
        gles.TexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 256, 1, GL_RGBA, GL_UNSIGNED_BYTE, framePalette);
        paletteDirty = false;
    }

    if (vertexArray)
    {
        gles.GetIntegerv(GL_VERTEX_ARRAY_BINDING, &previousArray);
        gles.BindVertexArray(vertexArray);
    }
    else
    {
        previousAttributes[0].capture(0);
        previousAttributes[1].capture(1);
        BindPaletteVertices();
    }
    gles.DrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    if (vertexArray)
        gles.BindVertexArray(previousArray);
    else
    {
        previousAttributes[0].restore(0);
        previousAttributes[1].restore(1);
    }

    for (unsigned i = 0; i < ARRAY_SIZE(presentationTests); ++i)
        if (enabledTests[i])
            gles.Enable(presentationTests[i]);
    gles.ColorMask(previousColorMask[0], previousColorMask[1], previousColorMask[2], previousColorMask[3]);
    gles.Viewport(previousViewport[0], previousViewport[1], previousViewport[2], previousViewport[3]);
    gles.BindFramebuffer(GL_FRAMEBUFFER, previousFramebuffer);
    gles.BindTexture(GL_TEXTURE_2D, previousTextures[1]);
    gles.ActiveTexture(GL_TEXTURE0);
    gles.BindTexture(GL_TEXTURE_2D, previousTextures[0]);
    gles.ActiveTexture(previousUnit);
    gles.BindBuffer(GL_ARRAY_BUFFER, previousBuffer);
    gles.PixelStorei(GL_UNPACK_ALIGNMENT, previousAlignment);
    gles.UseProgram(previousProgram);
}
