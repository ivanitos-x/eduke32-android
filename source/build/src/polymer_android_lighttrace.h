#pragma once

// Only Duke (including BloodCM) defines this game-side cvar. Do not pull a
// Duke object into other engines or report a missing switch as disabled.
extern "C" int32_t r_pr_defaultlights __attribute__((weak));

namespace {
struct PolymerLightTrace
{
    struct State
    {
        int lighting, defaults, configured, passes, active, shadows, requested, allocated;
        int visible, peak, drawn;
        unsigned rejected;
        bool operator==(State const &b) const
        {
            return lighting == b.lighting && defaults == b.defaults && configured == b.configured &&
                passes == b.passes && active == b.active && shadows == b.shadows &&
                requested == b.requested && allocated == b.allocated && visible == b.visible &&
                peak == b.peak && drawn == b.drawn && rejected == b.rejected;
        }
    } previous{}, sample{};

    enum Reason { Off, Priority, Capacity, Sector, NoSlot, ReasonCount };
    unsigned rejects[ReasonCount]{}, first = 0, extra = 0, scene = 0;
    uint32_t lastSample = 0;
    bool collecting = false, havePrevious = false;
    uint8_t seen[(PR_MAXLIGHTS+7)/8]{};

    void newBoard()
    {
        ++scene;
        collecting = havePrevious = false;
        for (auto &count : rejects) count = 0;
    }

    void reject(Reason reason)
    {
        if (rejects[reason] < 65535) ++rejects[reason];
    }

    void begin(uint32_t now)
    {
        // Sample one submission per second, plus the first after a board load.
        if (collecting || (havePrevious && uint32_t(now-lastSample) < 1000u)) return;
        lastSample = now;
        collecting = true;
        sample = {pr_lighting, &r_pr_defaultlights ? r_pr_defaultlights : -1,
                  r_pr_maxlightpasses, pr_maxlightpasses, lightcount, pr_shadows,
                  pr_shadowcount, androidShadowTargets, 0, 0, 0, 0};
        first = extra = 0;
        for (auto &byte : seen) byte = 0;
    }

    // Called only after material overrides. isinview is sticky across frames
    // and is consumed during shadow preparation, so it is not a frame count.
    void bind(unsigned id, int pass)
    {
        if (id >= PR_MAXLIGHTS) return;
        auto &byte = seen[id >> 3];
        unsigned const mask = 1u << (id & 7);
        if (!(byte & mask)) { byte |= mask; ++sample.visible; }
        if (pass == 0) ++first; else ++extra;
        if (pass+1 > sample.peak) sample.peak = pass+1;
    }

    void finish()
    {
        if (!collecting) return;
        collecting = false;
        for (int i = 0; i < ReasonCount; ++i)
            if (rejects[i]) sample.rejected |= 1u << i;

        if (!havePrevious || !(sample == previous))
        {
            auto const &s = sample;
            int const limit = s.shadows ? min(s.requested, s.allocated) : 0;
            LOG_F(INFO, "Polymer lights scene=%u pr_lighting=%d(%s) r_pr_defaultlights=%s "
                        "maxpasses_cfg=%d maxpasses_live=%d peak=%d active=%d visible=%d first=%u extra=%u "
                        "shadows_cfg=%d shadows_live=%d maps_cfg=%d allocated=%d limit=%d rendered=%d "
                        "rejects(off/priority/capacity/sector/slot)=%u/%u/%u/%u/%u",
                  scene, s.lighting, s.lighting == 0 ? "Off" : s.lighting == 1 ? "Full" :
                      s.lighting == 2 ? "Map only" : "Unknown",
                  s.defaults < 0 ? "n/a" : s.defaults ? "1" : "0",
                  s.configured, s.passes, s.peak, s.active, s.visible, first, extra,
                  s.shadows, int(limit > 0), s.requested, s.allocated, limit, s.drawn,
                  rejects[Off], rejects[Priority], rejects[Capacity], rejects[Sector], rejects[NoSlot]);
            previous = sample;
            havePrevious = true;
        }
        for (auto &count : rejects) count = 0;
    }
};
static PolymerLightTrace androidLightTrace;
}

void androidFinishLightTrace()
{
    if (AndroidProbeEnabled()) androidLightTrace.finish();
}
