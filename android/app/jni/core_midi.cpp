#include "android_midi_core.h"
#include <cstring>

namespace AndroidMidiCore
{
namespace
{
int32_t signedBits(uint32_t bits)
{
    // Preserve the two's-complement bit pattern without signed-shift overflow.
    int32_t value;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}
}

int32_t ReadNumber(void const *from, std::size_t size)
{
    if (size > 4)
        size = 4;

    auto ptr = static_cast<unsigned char const *>(from);
    uint32_t value = 0;
    while (size--)
        value = (value << 8) + *ptr++;
    return signedBits(value);
}

int32_t ReadDelta(char *&cursor)
{
    // As before, the caller owns the readable track and advances its cursor.
    // The legacy sequencer has no end pointer here; this is not a bounds parser.
    uint32_t value = 0;
    unsigned char byte;
    do
    {
        byte = static_cast<unsigned char>(*cursor++);
        value = (value << 7) + (byte & 0x7f);
    }
    while (byte & 0x80);
    return signedBits(value);
}

void AdvanceTick(TickState &state, int32_t secondsPerTick, int32_t ticksPerBeat, int32_t beatsPerMeasure)
{
    // Preserve the legacy clock's one-based beat/measure and strict > wrap.
    // The sequencer supplies positive tick/beat divisions, as before.
    state.position++;
    state.time += secondsPerTick;

    state.tick++;
    while (state.tick > ticksPerBeat)
    {
        state.tick -= ticksPerBeat;
        state.beat++;
    }
    while (state.beat > beatsPerMeasure)
    {
        state.beat -= beatsPerMeasure;
        state.measure++;
    }
}
}
