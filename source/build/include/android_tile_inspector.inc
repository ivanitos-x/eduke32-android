// Included exactly once in the owning Build engine translation unit.
// NBlood provides its own native Build headers and tile-loader adapter.
#include "android_tile_inspector.h"
#include "android_runtime_options.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cmath>

#ifndef ANDROID_TILE_INSPECTOR_LOAD_PIXELS
#define ANDROID_TILE_INSPECTOR_LOAD_PIXELS tileLoadPixels
#endif

#if defined(__ANDROID__) && DIAGNOSTICS
// Shared Build-engine query and ART preview. All data is read on the owning
// render/game thread, never through a Java/UI-thread JNI getter.
namespace AndroidTileInspector {
constexpr int kPreviewSide = 96;
constexpr unsigned kSampleMs = 250, kSyncMs = 1000;

struct Target {
    const char *kind = nullptr;
    int index = -1, tile = -1, sect = -1, lo = 0, hi = 0;
};

struct State {
    bool reported = false;
    bool sampledThisFrame = false;
    unsigned lastSample = 0, lastSync = 0;
    char line[128]{}, caption[64]{};
    int width = 0, height = 0;
    std::array<uint32_t, kPreviewSide*kPreviewSide> pixels{};
};
static State &state() { static State value; return value; }

// A reset is sent only once per transition. Re-enabling diagnostics forces
// a complete sample rather than retaining the old board's texture.
void clear() {
    auto &s = state();
    if (s.reported && AndroidDiagnosticsEnabled())
        AndroidReportTileInspector("", "", 0, 0, nullptr);
    s.reported = s.sampledThisFrame = false;
    s.lastSample = s.lastSync = 0;
    s.line[0] = s.caption[0] = 0;
    s.width = s.height = 0;
}

static Target query(int self, const vec3_t &eye, int sect, int angle,
                    float horizon, float centerHorizon, VisibleSprite visibleSprite)
{
    Target out;
    if ((unsigned)sect >= (unsigned)numsectors || !std::isfinite(horizon))
        return out;

    // Center ray: Polymer uses a 128-unit pitch reference, classic uses 160.
    // Polymost's non-sheared view rotates using its aspect-adjusted slope.
    float slope = (centerHorizon - horizon) / 160.f;
    if (videoGetRenderMode() == REND_POLYMER)
        slope = (100.f - horizon) / 128.f;
    else if (videoGetRenderMode() == REND_POLYMOST && !r_yshearing)
        slope *= yxaspect / 65536.f;
    if (!std::isfinite(slope) || slope < -16.f || slope > 16.f)
        return out;

    // Like the existing Android interactive tap, test sprites that are
    // visible but don't block normal gameplay hitscans; restore flags before
    // rendering or publishing. Invisible/control sprites and the camera
    // body must not obscure the inspected object.
    struct SavedFlags { int16_t index; uint16_t cstat; };
    std::array<SavedFlags, MAXSPRITES> saved;
    int changed = 0;
    for (int i = 0; i < MAXSPRITES; ++i) {
        auto &sp = sprite[i];
        if (sp.statnum >= MAXSTATUS || (unsigned)sp.sectnum >= (unsigned)numsectors)
            continue;
        bool const visible = i != self && sp.xrepeat && sp.yrepeat &&
            !(sp.cstat & 32768) && (unsigned)sp.picnum < MAXTILES && (!visibleSprite || visibleSprite(i));
        uint16_t const before = sp.cstat;
        uint16_t const after = visible ? before | 256 : before & ~256;
        if (before != after) {
            saved[changed++] = {int16_t(i), before};
            sp.cstat = after;
        }
    }
    hitdata_t hit{};
    int const dz = int(slope * (16384.f * 16.f));
    // Masked and one-way portal walls can display a separate ART tile.
    hitscan(&eye, int16_t(sect), sintable[(angle+512)&2047],
            sintable[angle&2047], dz, &hit, CLIPMASK1 | 16 | 32);
    while (changed) {
        const auto &f = saved[--changed];
        sprite[f.index].cstat = f.cstat;
    }

    if ((unsigned)hit.sect >= (unsigned)numsectors)
        return out;
    out.sect = hit.sect;
    if ((unsigned)hit.sprite < MAXSPRITES) {
        auto const &s = sprite[hit.sprite];
        if (s.statnum >= MAXSTATUS || (unsigned)s.sectnum >= (unsigned)numsectors)
            return Target{};
        out = {"SPRITE", hit.sprite, s.picnum, s.sectnum, s.lotag, s.hitag};
    } else if ((unsigned)hit.wall < (unsigned)numwalls) {
        auto const &w = wall[hit.wall];
        int tile = w.picnum;
        if ((unsigned)w.nextsector < (unsigned)numsectors) {
            int32_t cz, fz;
            getzsofslope(w.nextsector, hit.x, hit.y, &cz, &fz);
            if (hit.z > cz && hit.z < fz && (w.cstat & (16|32)))
                tile = w.overpicnum;
            else if (hit.z >= fz && (w.cstat & 2) &&
                     (unsigned)w.nextwall < (unsigned)numwalls)
                tile = wall[w.nextwall].picnum;
        }
        out = {"WALL", hit.wall, tile, hit.sect, w.lotag, w.hitag};
    } else {
        int32_t cz, fz;
        getzsofslope(hit.sect, hit.x, hit.y, &cz, &fz);
        auto const &s = sector[hit.sect];
        int64_t dceil = int64_t(hit.z) - cz, dfloor = int64_t(hit.z) - fz;
        if (dceil < 0) dceil = -dceil;
        if (dfloor < 0) dfloor = -dfloor;
        bool const floor = dfloor < dceil || (dfloor == dceil && dz >= 0);
        out = {floor ? "FLOOR" : "CEILING", hit.sect,
               floor ? s.floorpicnum : s.ceilingpicnum, hit.sect, s.lotag, s.hitag};
    }
    if ((unsigned)out.tile >= MAXTILES) return Target{};
    return out;
}

void sample(unsigned now, int self, int32_t x, int32_t y, int32_t z, int sect,
            int angle, float horizon, float centerHorizon, VisibleSprite visibleSprite)
{
    if (!AndroidDiagnosticsEnabled()) { clear(); return; }
    auto &s = state();
    s.sampledThisFrame = true;
    if (s.reported && now - s.lastSample < kSampleMs) return;
    s.lastSample = now;
    auto const t = query(self, vec3_t{x,y,z}, sect, angle, horizon, centerHorizon, visibleSprite);

    char line[128]{}, caption[64]{};
    int pw = 0, ph = 0;
    std::array<uint32_t, kPreviewSide*kPreviewSide> pixels;
    if (!t.kind) {
        std::snprintf(line, sizeof(line), "TILE --");
    } else {
        std::snprintf(line, sizeof(line), "TILE %d | %s %d | SECTOR %d | LOTAG %d | HITAG %d",
                      t.tile, t.kind, t.index, t.sect, t.lo, t.hi);
        auto const size = tilesiz[t.tile];
        int const w = size.x, h = size.y;
        auto const originalPalette = basepaltable[0];
        if (originalPalette && w > 0 && h > 0 &&
            (waloff[t.tile] || (int64_t(w)*h <= 16*1024*1024 && ANDROID_TILE_INSPECTOR_LOAD_PIXELS(int16_t(t.tile)))))
        {
            auto const data = reinterpret_cast<const uint8_t *>(waloff[t.tile]);
            int const maxSide = std::max(w, h);
            pw = maxSide <= kPreviewSide ? w : std::max(1, w*kPreviewSide/maxSide);
            ph = maxSide <= kPreviewSide ? h : std::max(1, h*kPreviewSide/maxSide);
            // ART data is column-major (x * height + y); Java bitmaps use
            // row-major ARGB. Index 255 is the transparent ART color.
            for (int y = 0; y < ph; ++y)
                for (int x = 0; x < pw; ++x) {
                    auto const c = data[(x*w/pw)*h + (y*h/ph)];
                    auto const p = originalPalette + 3*c;
                    pixels[y*pw+x] = c == 255 ? 0u :
                        (0xff000000u | (uint32_t(p[0])<<16) | (uint32_t(p[1])<<8) | p[2]);
                }
            std::snprintf(caption, sizeof(caption), "TILE %d\n%d \xc3\x97 %d", t.tile, w, h);
        }
        else {
            size_t const used = std::strlen(line);
            std::snprintf(line + used, sizeof(line) - used, " | NO ART PREVIEW");
        }
    }
    bool const force = !s.reported || now - s.lastSync >= kSyncMs;
    bool const imageChanged = !s.reported || pw != s.width || ph != s.height ||
        std::strcmp(caption, s.caption) ||
        (pw && std::memcmp(pixels.data(), s.pixels.data(), size_t(pw*ph)*sizeof(uint32_t)));
    bool const textChanged = !s.reported || std::strcmp(line, s.line);
    if (force || textChanged || imageChanged) {
        // Null pixels preserve the unchanged image. Periodic full refresh
        // also handles a newly created view after an Android focus change.
        AndroidReportTileInspector(line, caption, pw, ph,
                                   pw && (force || imageChanged) ? pixels.data() : nullptr);
        if (force) s.lastSync = now;
        std::strcpy(s.line, line);
        std::strcpy(s.caption, caption);
        s.width = pw; s.height = ph;
        if (pw) std::memcpy(s.pixels.data(), pixels.data(), size_t(pw*ph)*sizeof(uint32_t));
        s.reported = true;
    }
}

void endFrame()
{
    auto &s = state();
    // A page without a primary gameplay view is a menu, loading screen,
    // transition or cutscene. Never let the prior object's preview linger.
    if (!AndroidDiagnosticsEnabled() || !s.sampledThisFrame) clear();
    s.sampledThisFrame = false;
}
}
#endif
