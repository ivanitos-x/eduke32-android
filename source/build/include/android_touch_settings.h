#pragma once
#include "android_core_input.h"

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
