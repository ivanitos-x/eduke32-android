// BloodCM E1M1 uses adjacent SE50s, not lights centered on the torch.
// Search from the flame into open space. No map-specific coordinates, and
// never move the actor or allow a candidate to cross an occluding wall.
if (pSprite->statnum == kStatDecoration)
{
    bool const visible = !(pSprite->cstat & 32768) && pSprite->xrepeat && pSprite->yrepeat
        && !(pSprite->flags & (kHitagFree | kHitagRespawn));
    auto const emission = bloodEmission(kStatDecoration, pSprite->type, pSprite->picnum,
        visible && (pSprite->extra <= 0 || (pSprite->extra < kMaxXSprites && xsprite[pSprite->extra].state)));
    auto const clearDecoration = [&]() {
        if (owned.lightptr) DeleteLight(nSprite);
        owned.lightcount = 0;
    };
    if (!emission.range || !AndroidBloodLightsEnabled())
    {
        clearDecoration();
        return;
    }
    int top, bottom;
    GetSpriteExtents(pSprite, &top, &bottom);
    int const sect = pSprite->sectnum, x = pSprite->x, y = pSprite->y;
    int const ceiling = getceilzofslope(sect, x, y), floor = getflorzofslope(sect, x, y);
    if (floor - ceiling < 3)
    {
        clearDecoration();
        return;
    }
    int const z = clamp(emission.atTop ? top : top + (bottom-top)/2, ceiling+1, floor-1);
    auto const spot = bloodTorchSpot(pSprite->type, pSprite->picnum, pSprite->ang, [&](int angle, int distance) {
        int const px = x + mulscale14(distance, sintable[(angle+512)&2047]);
        int const py = y + mulscale14(distance, sintable[angle]);
        return inside(px, py, sect) == 1 && z > getceilzofslope(sect, px, py)
            && z < getflorzofslope(sect, px, py) && cansee(x, y, z, sect, px, py, z, sect);
    });
    if (!spot.offset)
    {
        // Small candles, glowing props and enclosed flames remain local point sources.
        if (owned.lightptr && owned.lightptr->radius) clearDecoration();
        G_AddGameLight(0, nSprite, pSprite->z-z, emission.range, emission.color, PR_LIGHT_PRIO_LOW_GAME);
    }
    else
    {
        _prlight lamp{};
        lamp.x = x + mulscale14(spot.offset, sintable[(spot.angle+512)&2047]);
        lamp.y = y + mulscale14(spot.offset, sintable[spot.angle]);
        lamp.z = z;
        lamp.sector = sect;
        lamp.owner = nSprite;
        lamp.range = spot.range;
        lamp.angle = spot.angle;
        lamp.horiz = 100;
        lamp.radius = 376; // Duke SE50 shade -60, radius = 2*(128-shade)
        lamp.faderadius = 282;
        lamp.color[0] = 255;
        lamp.color[1] = 100;
        lamp.priority = PR_LIGHT_PRIO_HIGH_GAME;
        lamp.publicflags.emitshadow = 1;
        auto const old = owned.lightptr;
        if (old && (!old->radius || old->x != lamp.x || old->y != lamp.y || old->z != z ||
                    old->sector != sect || old->angle != lamp.angle || old->range != lamp.range))
            clearDecoration();
        if (!owned.lightptr)
        {
            owned.lightId = polymer_addlight(&lamp);
            if (owned.lightId >= 0)
            {
                owned.lightptr = &prlights[owned.lightId];
                owned.lightmaxrange = lamp.range;
            }
        }
    }
    if (owned.lightptr) owned.lightcount = 2;
    return;
}
// A projectile can reuse a torch slot. G_AddGameLight only updates point
// position and color, so release the old cone before handing off.
if (owned.lightptr && owned.lightptr->radius)
{
    DeleteLight(nSprite);
    owned.lightcount = 0;
}
