#pragma once
// Per-engine raw GLES dispatch. This type owns no context or global state.
// GL types are supplied by the including glad/glad.h.
#define GLES_FUNCTION(name) decltype(glad_gl##name) name = nullptr
struct AndroidPaletteGL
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
    GLES_FUNCTION(Enable);
    GLES_FUNCTION(EnableVertexAttribArray);
    GLES_FUNCTION(GenBuffers);
    GLES_FUNCTION(GenTextures);
    GLES_FUNCTION(GetBooleanv);
    GLES_FUNCTION(GetIntegerv);
    GLES_FUNCTION(GetProgramiv);
    GLES_FUNCTION(GetProgramInfoLog);
    GLES_FUNCTION(GetShaderiv);
    GLES_FUNCTION(GetShaderInfoLog);
    GLES_FUNCTION(GetString);
    GLES_FUNCTION(GetUniformLocation);
    GLES_FUNCTION(GetVertexAttribiv);
    GLES_FUNCTION(GetVertexAttribPointerv);
    GLES_FUNCTION(IsEnabled);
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
    GLES_FUNCTION(BindVertexArray);
    GLES_FUNCTION(DeleteVertexArrays);
    GLES_FUNCTION(GenVertexArrays);

};
#undef GLES_FUNCTION

extern "C" bool EDukeInitializePaletteGL(AndroidPaletteGL *, int width, int height,
                                        GLuint *program, GLuint *quad, GLuint *vertexArray,
                                        GLuint *textures, GLint *correction,
                                        void (*bindVertices)(), void (*setPalette)(void *), void *colors);
