#pragma once
#include <cstddef>
#include <cstdint>

// Numerical MIDI helpers only. Song ownership, bounds, EMIDI and driver
// dispatch remain with the calling sequencer.
namespace AndroidMidiCore
{
int32_t ReadNumber(void const *from, std::size_t size);
int32_t ReadDelta(char *&cursor);
struct TickState
{
    uint32_t position, time;
    int32_t tick, beat, measure;
};
void AdvanceTick(TickState &state, int32_t secondsPerTick, int32_t ticksPerBeat, int32_t beatsPerMeasure);
}
