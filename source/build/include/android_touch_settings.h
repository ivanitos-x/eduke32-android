#pragma once
#include "android_core_input.h"
#include <cmath>

namespace CoreInput {
// UI order is semantic, independent of the file's historical pitch/yaw/forward/strafe order.
enum class TouchAxis : uint8_t { Forward, Strafe, Pitch, Yaw };
enum class TouchInvert : int8_t { Unset=-1, Normal=0, Inverted=1 };
struct TouchSettings {
    Settings axes{};
    TouchInvert invert=TouchInvert::Unset;
    bool inverted(bool nativeFallback) const { return invert==TouchInvert::Unset ? nativeFallback : invert==TouchInvert::Inverted; }
};
enum class TouchEdit : uint8_t { Applied, Unchanged, Invalid, Unavailable };
constexpr int TouchSliderSteps=17;
int touchSliderIndex(float value);
// Preserve the calibrated/quantized default axes bit-for-bit. Only explicit
// nondefault gains can change the vector; its magnitude remains bounded.
inline void scaleTouchMovement(float &side,float &forward,Settings const &settings)
{
    if(settings.strafe==5.f&&settings.forward==5.f)return;
    side*=settings.strafe/5.f;
    forward*=settings.forward/5.f;
    float const magnitude=std::sqrt(side*side+forward*forward);
    if(magnitude>1.f){side/=magnitude;forward/=magnitude;}
}

// One owner per active game session; no writes during open or snapshot.
// All upgraded writers must use this contract before exposing inversion editing.
// Old four-value writers remain readable but would discard the optional extension.
class TouchSettingsOwner {
public:
    TouchSettingsOwner();
    ~TouchSettingsOwner();
    TouchSettingsOwner(TouchSettingsOwner const &)=delete;
    TouchSettingsOwner &operator=(TouchSettingsOwner const &)=delete;
    Load open(char const *path, Settings const &legacyFallback);
    TouchSettings snapshot() const;
    TouchEdit setStep(TouchAxis axis,int index);
    TouchEdit step(TouchAxis axis,int direction); // exactly -1 or +1
    TouchEdit setInvert(TouchInvert value);
private:
    struct Impl;
    Impl *impl;
};
}
