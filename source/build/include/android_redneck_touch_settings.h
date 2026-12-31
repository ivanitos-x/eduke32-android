#pragma once
#include "android_touch_settings.h"

#if defined(__GNUC__)
#define RR_TOUCH_LOCAL __attribute__((visibility("hidden")))
#else
#define RR_TOUCH_LOCAL
#endif
namespace RedneckTouchSettings {
RR_TOUCH_LOCAL void open(float legacyPitch, float legacyYaw);
RR_TOUCH_LOCAL bool setStep(CoreInput::TouchAxis axis,int index);
RR_TOUCH_LOCAL bool step(CoreInput::TouchAxis axis,int direction);
RR_TOUCH_LOCAL bool setInvert(bool enabled);
}
#undef RR_TOUCH_LOCAL
