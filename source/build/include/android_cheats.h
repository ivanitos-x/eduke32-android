#pragma once
#include <cstdint>

// Shared semantic cheat IDs, not the native game's command numbers. Each
// adapter declares supported rows and owns all state, eligibility, execution
// and action vs. toggle presentation. In particular FullMap can be one-shot.
enum class AndroidCheat : uint8_t
{
    GodMode, NoClip, AllWeapons, FullAmmo, UnlimitedAmmo, FullHealth,
    FullArmor, AllKeys, Inventory, FullMap, FreezeAI, Everything,
    ItemsWeaponsKeys, Count,
};
using AndroidCheatMask = uint32_t;
inline constexpr int AndroidCheatCount = static_cast<int>(AndroidCheat::Count);
static_assert(AndroidCheatCount < 32, "Cheat capability bit mask");
constexpr AndroidCheatMask AndroidCheatBit(AndroidCheat id)
{
    return static_cast<unsigned>(id) < AndroidCheatCount
        ? AndroidCheatMask{1} << static_cast<unsigned>(id) : 0;
}
struct AndroidCheatDescriptor
{
    AndroidCheat id;
    const char *label;
    bool toggle; // usual presentation; adapter may instead use its native action
};
const AndroidCheatDescriptor *AndroidCheatGet(AndroidCheat id);
// Fill up to capacity ordered pointers into immutable shared descriptors.
// Ignore unknown capability bits. Return the number actually written.
int AndroidCheatRows(AndroidCheatMask supported, const AndroidCheatDescriptor **rows, int capacity);
// No native gameplay or state here. Recheck allowed at invocation time, then
// call the selected game's existing handler exactly once if it is supported.
using AndroidCheatAllowed = bool (*)(void *, AndroidCheat);
using AndroidCheatExecute = bool (*)(void *, AndroidCheat);
bool AndroidCheatInvoke(AndroidCheatMask supported, AndroidCheat id, void *context,
                        AndroidCheatAllowed allowed, AndroidCheatExecute execute);
