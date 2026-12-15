#pragma once

#include <SDL.h>
#include "gl4esinit.h"

// Each engine owns its GLAD dispatch table. Load it after SDL has made the
// engine's context current, while initializing GL4ES only once per engine.
static bool AndroidLoadGL4ES(int (*load)(void *(*)(const char *)))
{
    static bool initialized = false;
    set_getprocaddress([](const char *name) { return SDL_GL_GetProcAddress(name); });
    set_getmainfbsize([](int *width, int *height) {
        if (auto *window = SDL_GL_GetCurrentWindow())
            SDL_GL_GetDrawableSize(window, width, height);
        else
            *width = *height = 0;
    });
    if (!initialized)
    {
        initialize_gl4es();
        initialized = true;
    }
    return load(gl4es_GetProcAddress) != 0;
}
