#pragma once

// Use only for optional instrumentation. All functional paths stay live.
#if defined(__ANDROID__) && DIAGNOSTICS
#include "android_runtime_options.h"
static inline bool AndroidProbeEnabled() { return AndroidDiagnosticsEnabled(); }
#elif defined(__ANDROID__)
static constexpr bool AndroidProbeEnabled() { return false; }
#else
static constexpr bool AndroidProbeEnabled() { return true; }
#endif
