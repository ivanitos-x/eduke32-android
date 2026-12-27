#pragma once
#include <GLES2/gl2.h>
struct Dispatch {
    decltype(&::glActiveTexture) p_glActiveTexture;
    decltype(&::glAttachShader) p_glAttachShader;
    decltype(&::glBindBuffer) p_glBindBuffer;
    decltype(&::glBindTexture) p_glBindTexture;
    decltype(&::glBlendEquation) p_glBlendEquation;
    decltype(&::glBlendEquationSeparate) p_glBlendEquationSeparate;
    decltype(&::glBlendFuncSeparate) p_glBlendFuncSeparate;
    decltype(&::glBufferData) p_glBufferData;
    decltype(&::glBufferSubData) p_glBufferSubData;
    decltype(&::glCompileShader) p_glCompileShader;
    decltype(&::glCreateProgram) p_glCreateProgram;
    decltype(&::glCreateShader) p_glCreateShader;
    decltype(&::glDeleteBuffers) p_glDeleteBuffers;
    decltype(&::glDeleteProgram) p_glDeleteProgram;
    decltype(&::glDeleteShader) p_glDeleteShader;
    decltype(&::glDeleteTextures) p_glDeleteTextures;
    decltype(&::glDetachShader) p_glDetachShader;
    decltype(&::glDisable) p_glDisable;
    decltype(&::glDisableVertexAttribArray) p_glDisableVertexAttribArray;
    decltype(&::glDrawElements) p_glDrawElements;
    decltype(&::glEnable) p_glEnable;
    decltype(&::glEnableVertexAttribArray) p_glEnableVertexAttribArray;
    decltype(&::glGenBuffers) p_glGenBuffers;
    decltype(&::glGenTextures) p_glGenTextures;
    decltype(&::glGetAttribLocation) p_glGetAttribLocation;
    decltype(&::glGetIntegerv) p_glGetIntegerv;
    decltype(&::glGetProgramInfoLog) p_glGetProgramInfoLog;
    decltype(&::glGetProgramiv) p_glGetProgramiv;
    decltype(&::glGetShaderInfoLog) p_glGetShaderInfoLog;
    decltype(&::glGetShaderiv) p_glGetShaderiv;
    decltype(&::glGetString) p_glGetString;
    decltype(&::glGetUniformLocation) p_glGetUniformLocation;
    decltype(&::glGetVertexAttribPointerv) p_glGetVertexAttribPointerv;
    decltype(&::glGetVertexAttribiv) p_glGetVertexAttribiv;
    decltype(&::glIsEnabled) p_glIsEnabled;
    decltype(&::glIsProgram) p_glIsProgram;
    decltype(&::glLinkProgram) p_glLinkProgram;
    decltype(&::glPixelStorei) p_glPixelStorei;
    decltype(&::glScissor) p_glScissor;
    decltype(&::glShaderSource) p_glShaderSource;
    decltype(&::glTexImage2D) p_glTexImage2D;
    decltype(&::glTexParameteri) p_glTexParameteri;
    decltype(&::glTexSubImage2D) p_glTexSubImage2D;
    decltype(&::glUniform1i) p_glUniform1i;
    decltype(&::glUniformMatrix4fv) p_glUniformMatrix4fv;
    decltype(&::glUseProgram) p_glUseProgram;
    decltype(&::glVertexAttribPointer) p_glVertexAttribPointer;
    decltype(&::glViewport) p_glViewport;
};
#ifdef ENGINE_IMGUI
static const Dispatch *imguiGL;
extern "C" __attribute__((visibility("hidden"))) void SetPrivateImGuiDispatch(const Dispatch *t){ imguiGL=t; }
#define glActiveTexture (imguiGL->p_glActiveTexture)
#define glAttachShader (imguiGL->p_glAttachShader)
#define glBindBuffer (imguiGL->p_glBindBuffer)
#define glBindTexture (imguiGL->p_glBindTexture)
#define glBlendEquation (imguiGL->p_glBlendEquation)
#define glBlendEquationSeparate (imguiGL->p_glBlendEquationSeparate)
#define glBlendFuncSeparate (imguiGL->p_glBlendFuncSeparate)
#define glBufferData (imguiGL->p_glBufferData)
#define glBufferSubData (imguiGL->p_glBufferSubData)
#define glCompileShader (imguiGL->p_glCompileShader)
#define glCreateProgram (imguiGL->p_glCreateProgram)
#define glCreateShader (imguiGL->p_glCreateShader)
#define glDeleteBuffers (imguiGL->p_glDeleteBuffers)
#define glDeleteProgram (imguiGL->p_glDeleteProgram)
#define glDeleteShader (imguiGL->p_glDeleteShader)
#define glDeleteTextures (imguiGL->p_glDeleteTextures)
#define glDetachShader (imguiGL->p_glDetachShader)
#define glDisable (imguiGL->p_glDisable)
#define glDisableVertexAttribArray (imguiGL->p_glDisableVertexAttribArray)
#define glDrawElements (imguiGL->p_glDrawElements)
#define glEnable (imguiGL->p_glEnable)
#define glEnableVertexAttribArray (imguiGL->p_glEnableVertexAttribArray)
#define glGenBuffers (imguiGL->p_glGenBuffers)
#define glGenTextures (imguiGL->p_glGenTextures)
#define glGetAttribLocation (imguiGL->p_glGetAttribLocation)
#define glGetIntegerv (imguiGL->p_glGetIntegerv)
#define glGetProgramInfoLog (imguiGL->p_glGetProgramInfoLog)
#define glGetProgramiv (imguiGL->p_glGetProgramiv)
#define glGetShaderInfoLog (imguiGL->p_glGetShaderInfoLog)
#define glGetShaderiv (imguiGL->p_glGetShaderiv)
#define glGetString (imguiGL->p_glGetString)
#define glGetUniformLocation (imguiGL->p_glGetUniformLocation)
#define glGetVertexAttribPointerv (imguiGL->p_glGetVertexAttribPointerv)
#define glGetVertexAttribiv (imguiGL->p_glGetVertexAttribiv)
#define glIsEnabled (imguiGL->p_glIsEnabled)
#define glIsProgram (imguiGL->p_glIsProgram)
#define glLinkProgram (imguiGL->p_glLinkProgram)
#define glPixelStorei (imguiGL->p_glPixelStorei)
#define glScissor (imguiGL->p_glScissor)
#define glShaderSource (imguiGL->p_glShaderSource)
#define glTexImage2D (imguiGL->p_glTexImage2D)
#define glTexParameteri (imguiGL->p_glTexParameteri)
#define glTexSubImage2D (imguiGL->p_glTexSubImage2D)
#define glUniform1i (imguiGL->p_glUniform1i)
#define glUniformMatrix4fv (imguiGL->p_glUniformMatrix4fv)
#define glUseProgram (imguiGL->p_glUseProgram)
#define glVertexAttribPointer (imguiGL->p_glVertexAttribPointer)
#define glViewport (imguiGL->p_glViewport)
#else
static const Dispatch localDispatch={
    &::glActiveTexture,
    &::glAttachShader,
    &::glBindBuffer,
    &::glBindTexture,
    &::glBlendEquation,
    &::glBlendEquationSeparate,
    &::glBlendFuncSeparate,
    &::glBufferData,
    &::glBufferSubData,
    &::glCompileShader,
    &::glCreateProgram,
    &::glCreateShader,
    &::glDeleteBuffers,
    &::glDeleteProgram,
    &::glDeleteShader,
    &::glDeleteTextures,
    &::glDetachShader,
    &::glDisable,
    &::glDisableVertexAttribArray,
    &::glDrawElements,
    &::glEnable,
    &::glEnableVertexAttribArray,
    &::glGenBuffers,
    &::glGenTextures,
    &::glGetAttribLocation,
    &::glGetIntegerv,
    &::glGetProgramInfoLog,
    &::glGetProgramiv,
    &::glGetShaderInfoLog,
    &::glGetShaderiv,
    &::glGetString,
    &::glGetUniformLocation,
    &::glGetVertexAttribPointerv,
    &::glGetVertexAttribiv,
    &::glIsEnabled,
    &::glIsProgram,
    &::glLinkProgram,
    &::glPixelStorei,
    &::glScissor,
    &::glShaderSource,
    &::glTexImage2D,
    &::glTexParameteri,
    &::glTexSubImage2D,
    &::glUniform1i,
    &::glUniformMatrix4fv,
    &::glUseProgram,
    &::glVertexAttribPointer,
    &::glViewport,
};
#endif
