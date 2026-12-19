#pragma once
#include "android_runtime_options.h"

// Called synchronously on the simulation thread only. Include visible item
// sprites in this scan without making them solid to movement or weapons.
struct AndroidWorldTap
{
    hitdata_t hit{};
    int distance = 0;
    int rayX = 0, rayY = 0;
    bool accepted = false;
    float screenX = 0, screenY = 0;
    float capX = 0, capY = 0;

    // Let the owning game activate only the sector under the player.
    // Direct wall/switch/pickup targets win; no input or sprite tap is not a sector tap.
    bool useCurrentSector(bool directTarget, bool currentOperable) const
    {
        return accepted && hit.sprite < 0 && !directTarget && currentOperable;
    }

    template<class Candidate>
    bool take(int self, vec3_t eye, int angle, int horizon, int reach, Candidate candidate)
    {
#ifdef __ANDROID__
        // Each engine calls this for its local simulation even without a tap.
        extern int androidViewSprite;
        androidViewSprite = self;
#endif
        accepted = false;
        float x, y;
        if (!AndroidTakeWorldTap(&x, &y, &capX, &capY)) return false;
        screenX = x;
        screenY = y;
        return scan(self, eye, angle, horizon, reach, x, y, candidate);
    }

    template<class Candidate>
    bool tryNearbySprite(int self, vec3_t eye, int angle, int horizon, int reach,
                         int16_t const *candidates, int candidateCount, Candidate candidate)
    {
        if (!accepted || hit.sprite >= 0 || !candidateCount || !(capX > 0 && capY > 0)) return false;
        static constexpr int offsets[][2] = {{-1,0},{1,0},{0,-1},{0,1},{-1,-1},{-1,1},{1,-1},{1,1}};
        static constexpr float fractions[] = {.25f,.5f,1.f};
        AndroidWorldTap selected;
        float bestDistanceSquared = 3.f;
        bool tied = false;
        for (float const fraction : fractions)
        {
            if (fraction * fraction > bestDistanceSquared) break;
            for (auto const &offset : offsets)
            {
                // Fractions are measured in display space, independent of render resolution.
                float const distanceSquared = fraction * fraction * (offset[0]*offset[0] + offset[1]*offset[1]);
                if (distanceSquared > bestDistanceSquared) continue;
                AndroidWorldTap sample;
                float const dx = fraction*offset[0]*capX;
                float const dy = fraction*offset[1]*capY;
                if (!sample.scan(self, eye, angle, horizon, reach,
                                 screenX + dx, screenY + dy,
                                 candidate,candidates,candidateCount) ||
                    sample.hit.sprite < 0 || !candidate(sample.hit.sprite)) continue;
                int index=0;
                while(index<candidateCount && candidates[index]!=sample.hit.sprite) ++index;
                if(index==candidateCount) continue;
                // Require a visible chord at least twice this offset. This can
                // conservatively reject tiny or partially obscured switches.
                AndroidWorldTap inner;
                if (!inner.scan(self, eye, angle, horizon, reach, screenX + 3*dx, screenY + 3*dy,
                                candidate,candidates,candidateCount) || inner.hit.sprite != sample.hit.sprite) continue;
                if (distanceSquared < bestDistanceSquared)
                {
                    selected = sample;
                    bestDistanceSquared = distanceSquared;
                    tied = false;
                }
                else if (selected.hit.sprite != sample.hit.sprite)
                    tied = true;
            }
        }
        if (tied || bestDistanceSquared > 2.f) return false;
        hit = selected.hit;
        distance = selected.distance;
        rayX = selected.rayX;
        rayY = selected.rayY;
        return true;
    }

private:
    template<class Candidate>
    bool scan(int self, vec3_t eye, int angle, int horizon, int reach, float x, float y, Candidate candidate,
              int16_t const *candidates = nullptr, int candidateCount = MAXSPRITES)
    {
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
        float side = (2.f * px / width - 1.f) * viewingrange / 65536.f;
        float down = (2.f * py - height) * viewingrange / (width * float(yxaspect))
                         - (horizon - 100) / 160.f;
        float forward = 1.f;
#ifdef __ANDROID__
        if (videoGetRenderMode() == REND_POLYMOST && !r_yshearing)
        {
            // Invert the renderer's pitch rotation before applying yaw.
            float const slope = (100.f-horizon) * yxaspect / (65536.f*160.f);
            float const vertical = (2.f*py-height)*viewingrange/(width*65536.f);
            float const scale = 1.f/sqrtf(1.f+slope*slope);
            down = (vertical+slope)*scale;
            forward = (1.f-vertical*slope)*scale;
        }
        if (videoGetRenderMode() == REND_POLYMER)
        {
            extern float androidRayWidth, androidRayHeight, androidRayPitch, androidRayRoll;
            if (androidRayWidth <= 0 || androidRayHeight <= 0) return false;
            float const right = (2.f * px / width - 1.f) * androidRayWidth;
            float const vertical = (2.f * py / height - 1.f) * androidRayHeight;
            float const c = cosf(androidRayRoll), s = sinf(androidRayRoll);
            side = right*c + vertical*s;
            float const y = vertical*c - right*s;
            down = y*cosf(androidRayPitch) + sinf(androidRayPitch);
            forward = cosf(androidRayPitch) - y*sinf(androidRayPitch);
            if (r_yshearing)
            {
                down = y + tanf(androidRayPitch);
                forward = 1.f;
            }
        }
#endif
        int const cs = sintable[(angle+512)&2047], sn = sintable[angle&2047];
        int const dx = int(cs * forward - sn * side), dy = int(sn * forward + cs * side);
        rayX = dx; rayY = dy;
        int const dz = int(down * 16384.f * 16.f);

        int16_t changed[MAXSPRITES];
        int count = 0;
        for (int index = 0; index < candidateCount; ++index)
        {
            int const i = candidates ? candidates[index] : index;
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
