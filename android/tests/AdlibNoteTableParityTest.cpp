#include "android_immutable_tables.h"
#include <cassert>
#include <cstdint>
int main()
{
    uint32_t oldMod[96], oldDiv[96];
    for (int note = 0; note < 96; ++note) {
        oldMod[note] = note % 12;
        oldDiv[note] = note / 12;
    }
    for (int note = 0; note < 96; ++note) {
        assert(oldMod[note] == AndroidAdlibNoteMod12[note]);
        assert(oldDiv[note] == AndroidAdlibNoteDiv12[note]);
    }
}
