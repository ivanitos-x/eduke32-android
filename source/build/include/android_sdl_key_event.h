#pragma once

// Shared SDL keyboard event emission. Game adapters retain text, logging,
// repeat and return-value policy; no event ownership or mode changes here.
extern "C" int AndroidPushKeyEvent(int down, int scancode);
