#include "sdl_inc.h"

namespace
{
// The indexed Classic frame is presented by GLES itself. GL4ES can keep
// translating the 3D renderers without rewriting the palette blit shaders.
#define GLES_FUNCTION(name) decltype(glad_gl##name) name = nullptr
struct PaletteGL
{
    GLES_FUNCTION(ActiveTexture);
    GLES_FUNCTION(AttachShader);
    GLES_FUNCTION(BindAttribLocation);
    GLES_FUNCTION(BindBuffer);
    GLES_FUNCTION(BindFramebuffer);
    GLES_FUNCTION(BindTexture);
    GLES_FUNCTION(BufferData);
    GLES_FUNCTION(ColorMask);
    GLES_FUNCTION(CompileShader);
    GLES_FUNCTION(CreateProgram);
    GLES_FUNCTION(CreateShader);
    GLES_FUNCTION(DeleteBuffers);
    GLES_FUNCTION(DeleteProgram);
    GLES_FUNCTION(DeleteShader);
    GLES_FUNCTION(DeleteTextures);
    GLES_FUNCTION(Disable);
    GLES_FUNCTION(DisableVertexAttribArray);
    GLES_FUNCTION(DrawArrays);
    GLES_FUNCTION(EnableVertexAttribArray);
    GLES_FUNCTION(GenBuffers);
    GLES_FUNCTION(GenTextures);
    GLES_FUNCTION(GetIntegerv);
    GLES_FUNCTION(GetProgramiv);
    GLES_FUNCTION(GetProgramInfoLog);
    GLES_FUNCTION(GetShaderiv);
    GLES_FUNCTION(GetShaderInfoLog);
    GLES_FUNCTION(GetUniformLocation);
    GLES_FUNCTION(LinkProgram);
    GLES_FUNCTION(PixelStorei);
    GLES_FUNCTION(ShaderSource);
    GLES_FUNCTION(TexImage2D);
    GLES_FUNCTION(TexParameteri);
    GLES_FUNCTION(TexSubImage2D);
    GLES_FUNCTION(Uniform1i);
    GLES_FUNCTION(Uniform3f);
    GLES_FUNCTION(UseProgram);
    GLES_FUNCTION(VertexAttribPointer);
    GLES_FUNCTION(Viewport);

    bool load()
    {
#define LOAD_GLES(name) \
        name = reinterpret_cast<decltype(name)>(SDL_GL_GetProcAddress("gl" #name)); \
        if (!name) { SDL_LogError(SDL_LOG_CATEGORY_RENDER, "Classic surface: missing gl" #name); return false; }
        LOAD_GLES(ActiveTexture)
        LOAD_GLES(AttachShader)
        LOAD_GLES(BindAttribLocation)
        LOAD_GLES(BindBuffer)
        LOAD_GLES(BindFramebuffer)
        LOAD_GLES(BindTexture)
        LOAD_GLES(BufferData)
        LOAD_GLES(ColorMask)
        LOAD_GLES(CompileShader)
        LOAD_GLES(CreateProgram)
        LOAD_GLES(CreateShader)
        LOAD_GLES(DeleteBuffers)
        LOAD_GLES(DeleteProgram)
        LOAD_GLES(DeleteShader)
        LOAD_GLES(DeleteTextures)
        LOAD_GLES(Disable)
        LOAD_GLES(DisableVertexAttribArray)
        LOAD_GLES(DrawArrays)
        LOAD_GLES(EnableVertexAttribArray)
        LOAD_GLES(GenBuffers)
        LOAD_GLES(GenTextures)
        LOAD_GLES(GetIntegerv)
        LOAD_GLES(GetProgramiv)
        LOAD_GLES(GetProgramInfoLog)
        LOAD_GLES(GetShaderiv)
        LOAD_GLES(GetShaderInfoLog)
        LOAD_GLES(GetUniformLocation)
        LOAD_GLES(LinkProgram)
        LOAD_GLES(PixelStorei)
        LOAD_GLES(ShaderSource)
        LOAD_GLES(TexImage2D)
        LOAD_GLES(TexParameteri)
        LOAD_GLES(TexSubImage2D)
        LOAD_GLES(Uniform1i)
        LOAD_GLES(Uniform3f)
        LOAD_GLES(UseProgram)
        LOAD_GLES(VertexAttribPointer)
        LOAD_GLES(Viewport)
#undef LOAD_GLES
        return true;
    }
};
#undef GLES_FUNCTION

PaletteGL gles;
uint8_t *pixels;
vec2_t resolution;
uint8_t framePalette[256 * 4];
GLuint textures[2], quad, program;
GLint correction;
bool paletteDirty;

GLuint CompileShader(GLenum type, char const *source)
{
    GLuint const shader = gles.CreateShader(type);
    gles.ShaderSource(shader, 1, &source, nullptr);
    gles.CompileShader(shader);
    GLint compiled = 0;
    gles.GetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (compiled)
        return shader;

    char message[512] = {};
    gles.GetShaderInfoLog(shader, sizeof(message), nullptr, message);
    SDL_LogError(SDL_LOG_CATEGORY_RENDER, "Classic GLES shader: %s", message);
    gles.DeleteShader(shader);
    return 0;
}

GLuint CreatePaletteProgram()
{
    static constexpr char vertex[] = R"(
        attribute vec2 position;
        attribute vec2 coordinate;
        varying vec2 uv;
        void main() {
            gl_Position = vec4(position, 0.0, 1.0);
            uv = coordinate;
        }
    )";
    static constexpr char fragment[] = R"(
        precision mediump float;
        varying vec2 uv;
        uniform sampler2D indices;
        uniform sampler2D colors;
        uniform vec3 correction;
        void main() {
            float index = texture2D(indices, uv).r;
            vec3 rgb = texture2D(colors, vec2((index * 255.0 + 0.5) / 256.0, 0.5)).rgb;
            float luma = dot(rgb, vec3(0.2126, 0.7152, 0.0722));
            rgb = mix(vec3(luma), rgb, correction.z);
            gl_FragColor = vec4((rgb - 0.5) * correction.y + correction.x - 0.5, 1.0);
        }
    )";
    GLuint const vs = CompileShader(GL_VERTEX_SHADER, vertex);
    GLuint const fs = vs ? CompileShader(GL_FRAGMENT_SHADER, fragment) : 0;
    if (!fs)
    {
        gles.DeleteShader(vs);
        return 0;
    }

    GLuint const result = gles.CreateProgram();
    gles.AttachShader(result, vs);
    gles.AttachShader(result, fs);
    gles.BindAttribLocation(result, 0, "position");
    gles.BindAttribLocation(result, 1, "coordinate");
    gles.LinkProgram(result);
    gles.DeleteShader(vs);
    gles.DeleteShader(fs);

    GLint linked = 0;
    gles.GetProgramiv(result, GL_LINK_STATUS, &linked);
    if (linked)
        return result;

    char message[512] = {};
    gles.GetProgramInfoLog(result, sizeof(message), nullptr, message);
    SDL_LogError(SDL_LOG_CATEGORY_RENDER, "Classic GLES program: %s", message);
    gles.DeleteProgram(result);
    return 0;
}

void AllocateTexture(GLuint texture, GLenum format, int width, int height)
{
    gles.BindTexture(GL_TEXTURE_2D, texture);
    gles.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    gles.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    gles.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    gles.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    gles.TexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, nullptr);
}
} // namespace

bool glsurface_initialize(vec2_t size)
{
    glsurface_destroy();
    resolution = size;
    pixels = static_cast<uint8_t *>(Xcalloc(size.x, size.y));
    if (!gles.load() || !(program = CreatePaletteProgram()))
        return false;

    GLint previousProgram, previousBuffer, previousTexture;
    gles.GetIntegerv(GL_CURRENT_PROGRAM, &previousProgram);
    gles.GetIntegerv(GL_ARRAY_BUFFER_BINDING, &previousBuffer);
    gles.GetIntegerv(GL_TEXTURE_BINDING_2D, &previousTexture);

    gles.UseProgram(program);
    gles.Uniform1i(gles.GetUniformLocation(program, "indices"), 0);
    gles.Uniform1i(gles.GetUniformLocation(program, "colors"), 1);
    correction = gles.GetUniformLocation(program, "correction");

    static constexpr GLfloat vertices[] = {
        -1,  1, 0, 0, -1, -1, 0, 1,
         1,  1, 1, 0,  1, -1, 1, 1,
    };
    gles.GenBuffers(1, &quad);
    gles.BindBuffer(GL_ARRAY_BUFFER, quad);
    gles.BufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
    gles.GenTextures(2, textures);
    AllocateTexture(textures[0], GL_LUMINANCE, size.x, size.y);
    AllocateTexture(textures[1], GL_RGBA, 256, 1);
    glsurface_setPalette(curpalettefaded);

    gles.BindTexture(GL_TEXTURE_2D, previousTexture);
    gles.BindBuffer(GL_ARRAY_BUFFER, previousBuffer);
    gles.UseProgram(previousProgram);
    return true;
}

void glsurface_destroy()
{
    DO_FREE_AND_NULL(pixels);
    if (!program)
        return;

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

    GLint previousProgram, previousUnit, previousBuffer, previousAlignment;
    GLint previousTextures[2];
    gles.GetIntegerv(GL_CURRENT_PROGRAM, &previousProgram);
    gles.GetIntegerv(GL_ACTIVE_TEXTURE, &previousUnit);
    gles.GetIntegerv(GL_ARRAY_BUFFER_BINDING, &previousBuffer);
    gles.GetIntegerv(GL_UNPACK_ALIGNMENT, &previousAlignment);

    gles.BindFramebuffer(GL_FRAMEBUFFER, 0);
    gles.Viewport(0, 0, xres, yres);
    gles.ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    gles.Disable(GL_DEPTH_TEST);
    gles.Disable(GL_STENCIL_TEST);
    gles.Disable(GL_SCISSOR_TEST);
    gles.Disable(GL_CULL_FACE);
    gles.Disable(GL_BLEND);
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

    gles.BindBuffer(GL_ARRAY_BUFFER, quad);
    gles.VertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat), nullptr);
    gles.VertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat), reinterpret_cast<void const *>(2 * sizeof(GLfloat)));
    gles.EnableVertexAttribArray(0);
    gles.EnableVertexAttribArray(1);
    gles.DrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    gles.DisableVertexAttribArray(0);
    gles.DisableVertexAttribArray(1);

    gles.BindTexture(GL_TEXTURE_2D, previousTextures[1]);
    gles.ActiveTexture(GL_TEXTURE0);
    gles.BindTexture(GL_TEXTURE_2D, previousTextures[0]);
    gles.ActiveTexture(previousUnit);
    gles.BindBuffer(GL_ARRAY_BUFFER, previousBuffer);
    gles.PixelStorei(GL_UNPACK_ALIGNMENT, previousAlignment);
    gles.UseProgram(previousProgram);
}
