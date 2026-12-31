/* Debug-only internal SDL presentation diagnostics. */
#pragma once
#include <stdint.h>

uint32_t Android_FrameGraphControl(void);
uint64_t Android_FrameGraphClock(int thread_cpu);
void Android_FrameGraphPresented(uint32_t control, uint64_t token, int result,
                                uint64_t before, uint64_t end, uint64_t thread_cpu);
