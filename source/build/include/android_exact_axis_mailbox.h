#pragma once

#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>

namespace CoreInput {
struct ExactAxes { float side, forward; };

// For adapters with native float scaling (not the normalized movement policy).
// One coherent pair replaces independently published axes. No clamping,
// quantization, or game-state ownership is introduced here.
class ExactAxisMailbox
{
public:
    void store(float side, float forward)
    {
        if (!std::isfinite(side) || !std::isfinite(forward)) return;
        value.store(uint64_t(bits(side)) | (uint64_t(bits(forward)) << 32));
    }
    ExactAxes load() const
    {
        auto const pair = value.load();
        return { fromBits(uint32_t(pair)), fromBits(uint32_t(pair >> 32)) };
    }

private:
    static_assert(sizeof(float) == sizeof(uint32_t) &&
                  std::numeric_limits<float>::is_iec559,
                  "Android movement mailbox requires binary32");
    static uint32_t bits(float f)
    {
        uint32_t result;
        std::memcpy(&result, &f, sizeof(result));
        return result;
    }
    static float fromBits(uint32_t b)
    {
        float result;
        std::memcpy(&result, &b, sizeof(result));
        return result;
    }
    std::atomic<uint64_t> value{0};
};
}
