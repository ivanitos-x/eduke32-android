#pragma once

#include <atomic>
#include <cmath>

inline float AndroidCalibrateLookAxis(float value)
{
    constexpr float deadZone = .15f;
    float const magnitude = std::fabs(value);
    if (magnitude <= deadZone) return 0.f;
    return std::copysign((magnitude - deadZone) / (1.f - deadZone), value);
}

class AndroidLookAxis
{
public:
    void SetStick(float value)
    {
        if (std::isfinite(value)) stick.store(AndroidCalibrateLookAxis(std::fmax(-1.f, std::fmin(1.f, value))));
    }
    void AddRelative(double delta)
    {
        if (!std::isfinite(delta)) return;
        double previous = relative.load();
        while (!relative.compare_exchange_weak(previous, previous + delta)) {}
    }
    int Read(float sensitivity, float stickScale, float relativeGain = 1.f)
    {
        float const target = stick.load();
        if (target == 0.f || resetFilter.exchange(false))
            filtered = 0.0;
        filtered += (target * sensitivity / 5.f - filtered) * 0.45;
        double relativeMotion=relative.exchange(0.) * 1600.f;
        if(relativeGain!=1.f)relativeMotion*=relativeGain;
        return static_cast<int>(std::nearbyintf(relativeMotion + filtered * stickScale));
    }

    static constexpr float YawScale = 4000.f * 2.5f;
    static constexpr float PitchScale = 2000.f * 4.f;
    void Reset()
    {
        relative.store(0.f);
        stick.store(0.f);
        resetFilter.store(true);
    }

private:
    std::atomic<float> stick{0.f};
    std::atomic<double> relative{0.};
    std::atomic<bool> resetFilter{false};
    double filtered = 0.0;
};

template <typename Point>
inline void AndroidTrackMenuPointer(Point &current, Point &press, Point position, bool pressed)
{
    current = position;
    if (pressed) press = position;
}
