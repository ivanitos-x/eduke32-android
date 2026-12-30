#pragma once
#include <SDL_events.h>
#include <stdint.h>

namespace AndroidSurfaceLifecycle
{
enum Policy : uint32_t {
    OnResizeOnly = 0,
    OnRestore = 1u << 0,
    OnFocusGain = 1u << 1,
};
enum Action : uint32_t {
    NoAction = 0,
    ClearResize = 1u << 0,
    RequestRecovery = 1u << 1,
};

// Deliberately pure: no GL, no event pumping, no game/session state.
// Current clients select only their established recovery policy.
constexpr uint32_t reduceWindowEvent(Uint8 event, uint32_t policy)
{
    switch (event)
    {
        case SDL_WINDOWEVENT_MINIMIZED:
        case SDL_WINDOWEVENT_FOCUS_LOST:
            return ClearResize;
        case SDL_WINDOWEVENT_RESTORED:
        case SDL_WINDOWEVENT_MAXIMIZED:
            return (policy & OnRestore) ? RequestRecovery : NoAction;
        case SDL_WINDOWEVENT_FOCUS_GAINED:
            return (policy & OnFocusGain) ? RequestRecovery : NoAction;
        case SDL_WINDOWEVENT_SIZE_CHANGED:
        case SDL_WINDOWEVENT_RESIZED:
            return RequestRecovery;
        default:
            return NoAction;
    }
}

constexpr int reduceMobileHalt(Uint32 event)
{
    return event == SDL_APP_WILLENTERBACKGROUND ? 1 :
           event == SDL_APP_DIDENTERFOREGROUND ? 0 : -1; // preserve no write
}
}

// Common host call is on the event path only, not the per-frame hot path.
extern "C" uint32_t AndroidSurfaceEventActions(Uint8 event, uint32_t policy);
