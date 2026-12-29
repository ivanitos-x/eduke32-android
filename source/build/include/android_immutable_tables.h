#pragma once
#include <stdint.h>

// Read-only lookup tables; the clients retain all mutable audio/GL state.
extern "C" {
extern const uint32_t AndroidAdlibNotePitch[32][12];
extern const float AndroidPolymerSkyboxData[120];
}
