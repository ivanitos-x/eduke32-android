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
    int const z = clamp(bloodEmissionLightZ(emission, top, bottom, (pSprite->cstat & CSTAT_SPRITE_YFLIP) != 0), ceiling+1, floor-1);
    bool const coneTorch = pSprite->type == kDecorationTorch ||
        (pSprite->type == 0 && (pSprite->picnum == 560 || pSprite->picnum == 564));
    // Point emitters never consume a cone or its wall geometry.
    int const firstWall = sector[sect].wallptr, wallCount = sector[sect].wallnum;
    bool validBoundaries = coneTorch && firstWall >= 0 && wallCount > 0 && int64_t(firstWall)+wallCount <= numwalls;
    for (int i=0;validBoundaries && i<wallCount;++i)
        validBoundaries = (unsigned)wall[firstWall+i].point2 < (unsigned)numwalls;
    auto const boundary = [&](int index) {
        auto const &a = wall[firstWall+index];
        auto const &b = wall[a.point2];
        return BloodTorchBoundary{a.x,a.y,b.x,b.y};
    };
    auto const classify = [&](int index,int px,int py) {
        auto const &w = wall[firstWall+index];
        if (z <= getceilzofslope(sect,px,py) || z >= getflorzofslope(sect,px,py))
            return BloodTorchBoundaryKind::Ambiguous;
        if (w.nextwall < 0 && w.nextsector < 0)
            return BloodTorchBoundaryKind::Solid;
        if ((unsigned)w.nextwall >= (unsigned)numwalls || (unsigned)w.nextsector >= (unsigned)numsectors ||
            wall[w.nextwall].nextwall != firstWall+index ||
            ((w.cstat | wall[w.nextwall].cstat) & (CSTAT_WALL_MASKED | CSTAT_WALL_1WAY)) ||
            z <= getceilzofslope(w.nextsector,px,py) || z >= getflorzofslope(w.nextsector,px,py))
            return BloodTorchBoundaryKind::Ambiguous;
        return BloodTorchBoundaryKind::OpenPortal;
    };
    int const inward = validBoundaries && !(pSprite->cstat & CSTAT_SPRITE_ALIGNMENT)
        ? bloodTorchMountAngle(x,y,wallCount,boundary,classify,[](int a,int b){ return getangle(a,b); }) : -1;
    auto const spot = validBoundaries ? bloodTorchMountedSpot(pSprite->type,pSprite->picnum,pSprite->ang,inward,[&](int angle,int distance) {
        int64_t const wideX = int64_t(x) + mulscale14(distance,sintable[(angle+512)&2047]);
        int64_t const wideY = int64_t(y) + mulscale14(distance,sintable[angle]);
        if(wideX < INT32_MIN || wideX > INT32_MAX || wideY < INT32_MIN || wideY > INT32_MAX)
            return false;
        int const px = int(wideX), py = int(wideY);
        return inside(px,py,sect) == 1 && z > getceilzofslope(sect,px,py)
            && z < getflorzofslope(sect,px,py) && bloodTorchPointClear(px,py,wallCount,boundary)
            && cansee(x,y,z,sect,px,py,z,sect);
    }) : BloodTorchSpot{};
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
