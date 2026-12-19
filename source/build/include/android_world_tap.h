#pragma once
#include "android_runtime_options.h"

// Called synchronously on the simulation thread only. Include visible item
// sprites in this scan without making them solid to movement or weapons.
struct AndroidWorldTap
{
    hitdata_t hit{};
    int distance = 0;
    bool accepted = false;

    // Let the owning game activate only the sector under the player.
    // Direct wall/switch/pickup targets win; no input or sprite tap is not a sector tap.
    bool useCurrentSector(bool directTarget, bool currentOperable) const
    {
        return accepted && hit.sprite < 0 && !directTarget && currentOperable;
    }

    template<class Candidate>
    bool take(int self, vec3_t eye, int angle, int horizon, int reach, Candidate candidate)
    {
        accepted = false;
        float x, y;
        if (!AndroidTakeWorldTap(&x, &y)) return false;
        int const sect = sprite[self].sectnum;
        int const width = windowxy2.x - windowxy1.x + 1;
        int const height = windowxy2.y - windowxy1.y + 1;
        float const px = x * xdim - windowxy1.x;
        float const py = y * ydim - windowxy1.y;
        if (sect < 0 || width <= 0 || height <= 0 || yxaspect <= 0 || viewingrange <= 0 ||
            !(px >= 0 && px < width && py >= 0 && py < height)) return false;
        accepted = true;

        // Build uses 16 vertical units per horizontal unit and a 160-unit
        // half-width. Undo viewport scaling before rotating into world space.
        float const side = (2.f * px / width - 1.f) * viewingrange / 65536.f;
        float const down = (2.f * py - height) * viewingrange / (width * float(yxaspect))
                         - (horizon - 100) / 160.f;
        int const cs = sintable[(angle+512)&2047], sn = sintable[angle&2047];
        int const dx = int(cs - sn * side), dy = int(sn + cs * side);
        int const dz = int(down * 16384.f * 16.f);

        int16_t changed[MAXSPRITES];
        int count = 0;
        for (int i = 0; i < MAXSPRITES; ++i)
        {
            auto &s = sprite[i];
            if (s.statnum >= MAXSTATUS || s.sectnum < 0 || (s.cstat & 0x8100) ||
                i == self || !s.xrepeat || !s.yrepeat ||
                klabs(s.x-eye.x) > reach || klabs(s.y-eye.y) > reach || !candidate(i))
                continue;
            changed[count++] = i;
            s.cstat |= 256;
        }
        int const saved = sprite[self].cstat;
        sprite[self].cstat &= ~256;
        hitscan(&eye, sect, dx, dy, dz, &hit, CLIPMASK1 | 1);
        sprite[self].cstat = saved;
        while (count) sprite[changed[--count]].cstat &= ~256;

        if (hit.sect < 0 || klabs(hit.x-eye.x) >= reach || klabs(hit.y-eye.y) >= reach)
            return false;
        distance = ksqrt((hit.x-eye.x)*(hit.x-eye.x) + (hit.y-eye.y)*(hit.y-eye.y));
        if (distance >= reach) return false;
        if (hit.sprite < 0) return true;
        auto const &s = sprite[hit.sprite];
        int const sx = s.x-eye.x, sy = s.y-eye.y;
        return klabs(sx)<reach && klabs(sy)<reach && sx*sx+sy*sy < reach*reach &&
               s.sectnum >= 0 && s.xrepeat && s.yrepeat && !(s.cstat & 32768) && cansee(eye.x, eye.y, eye.z, sect, s.x, s.y, hit.z, s.sectnum);
    }
};
