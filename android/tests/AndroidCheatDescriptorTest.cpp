#include "android_cheats.h"
#include <array>
#include <cassert>
#include <cstdio>
#include <cstring>

namespace {
struct Context {
    bool gate, result;
    int checks = 0, executions = 0;
    AndroidCheat observed = AndroidCheat::Count;
};
bool allowed(void *ptr, AndroidCheat id) {
    auto &context = *static_cast<Context *>(ptr);
    ++context.checks;
    context.observed = id;
    return context.gate;
}
bool execute(void *ptr, AndroidCheat id) {
    auto &context = *static_cast<Context *>(ptr);
    assert(context.checks == 1 && context.observed == id);
    ++context.executions;
    return context.result;
}
}
int main() {
    constexpr uint32_t all = (1u << AndroidCheatCount) - 1;
    constexpr const char *labels[] = {"GOD MODE", "NO CLIP", "ALL WEAPONS", "FULL AMMO", "UNLIMITED AMMO", "FULL HEALTH", "FULL ARMOR", "ALL KEYS", "INVENTORY", "FULL MAP", "FREEZE AI", "GIVE EVERYTHING", "ITEMS, WEAPONS, KEYS"};
    static_assert(sizeof(labels)/sizeof(labels[0]) == AndroidCheatCount);
    for (int i=0; i<AndroidCheatCount; ++i) {
        auto id = static_cast<AndroidCheat>(i);
        auto *desc = AndroidCheatGet(id);
        assert(desc && desc->id == id && !std::strcmp(desc->label, labels[i]));
        assert(AndroidCheatBit(id) == (1u << i));
        assert(desc->toggle == (i == 0 || i == 1 || i == 4 || i == 9 || i == 10));
    }
    assert(!AndroidCheatGet(AndroidCheat::Count) && !AndroidCheatGet(static_cast<AndroidCheat>(255)));
    assert(!AndroidCheatBit(AndroidCheat::Count) && !AndroidCheatBit(static_cast<AndroidCheat>(255)));
    assert(!AndroidCheatRows(all, nullptr, AndroidCheatCount));
    size_t cases = 0;
    for (uint32_t mask=0; mask<=all; ++mask) {
        // Unknown capability bits may not add rows or invoke an unknown ID.
        uint32_t supported = mask | 0x80000000u;
        for (int cap=-1; cap<=AndroidCheatCount+1; ++cap) {
            std::array<const AndroidCheatDescriptor *, AndroidCheatCount+1> rows{};
            int expected=0;
            for (int i=0; i<AndroidCheatCount && expected<cap; ++i)
                if (mask & (1u << i)) ++expected;
            int written=AndroidCheatRows(supported, rows.data(), cap);
            assert(written == expected);
            int pos=0;
            for (int i=0; i<AndroidCheatCount && pos<written; ++i)
                if (mask & (1u << i)) assert(rows[pos++] == AndroidCheatGet(static_cast<AndroidCheat>(i)));
            for (int i=written; i<static_cast<int>(rows.size()); ++i) assert(!rows[i]);
            ++cases;
        }
        for (int i=0; i<=AndroidCheatCount+1; ++i) {
            auto id=static_cast<AndroidCheat>(i == AndroidCheatCount+1 ? 255 : i);
            bool const enabled=(AndroidCheatBit(id) & mask) != 0;
            for (bool gate: {false,true}) for (bool result: {false,true}) {
                Context context{gate,result};
                bool ret=AndroidCheatInvoke(supported,id,&context,allowed,execute);
                assert(context.checks == int(enabled));
                assert(context.executions == int(enabled && gate));
                assert(ret == (enabled && gate && result));
                ++cases;
            }
        }
    }
    Context stale{true,true};
    const AndroidCheatDescriptor *row=nullptr;
    assert(AndroidCheatRows(AndroidCheatBit(AndroidCheat::AllWeapons),&row,1)==1);
    stale.gate=false; // native context changed between displaying and tapping
    assert(!AndroidCheatInvoke(all,row->id,&stale,allowed,execute));
    assert(stale.checks==1 && stale.executions==0);
    assert(!AndroidCheatInvoke(all,row->id,&stale,nullptr,execute));
    assert(!AndroidCheatInvoke(all,row->id,&stale,allowed,nullptr));
    assert(stale.checks==1 && stale.executions==0);
    std::printf("Shared Android cheat descriptors: %zu exhaustive mask/dispatch cases PASS\n",cases);
}
