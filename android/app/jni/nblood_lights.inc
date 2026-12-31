// Called from actDoLight after its sector and lifetime checks. Only actual
// missiles and deployed mines emit light. Ammo and inventory pickups do not.
if ((pSprite->statnum == kStatProjectile || pSprite->statnum == kStatFlare) &&
    (pSprite->type == kMissileFlareRegular || pSprite->type == kMissileFlareAlt))
{
    G_AddGameLight(0, nSprite, 128, 1024, 144 | (50 << 8) | (20 << 16), PR_LIGHT_PRIO_LOW_GAME);
    if (gPolymerLight[nSprite].lightptr) gPolymerLight[nSprite].lightcount = 2;
    return;
}
if (pSprite->statnum == kStatThing && pSprite->type == kThingArmedProxBomb)
{
    // BloodCM advances its phase by 64 at 30 Hz. Use simulation time, not FPS.
    int const phase = (int(gFrameClock) & 127) * 16;
    int range = klabs(sintable[phase]) / 16;
    // The original ground animation is ART 3444..3448. viewProcessSprites
    // selects a different tile bank (3449+) while this object is airborne.
    // The renderer uses the simulation clock *after* ProcessFrame's increment.
    int const base = pSprite->picnum, ext = pSprite->extra;
    if (base == 3444 && picanm[base].num == 4 && picanm[base].sf == (PICANM_ANIMTYPE_FWD | 4) &&
        picanm[base].extra == 3 && ext > 0 && ext < kMaxXSprites &&
        gSpriteHit[ext].florhit != 0)
    {
        int const tile = base + NBloodAnimationOffsetAtClock(base, 32768+nSprite, (int)(gFrameClock+kTicsPerFrame));
        if (tile >= 3444 && tile <= 3448 && tilesiz[tile].x == 29 && tilesiz[tile].y == 14 && waloff[tile])
        {
            int const originalRange = NBloodOriginalProxRange(tile, Bcrc32((void const *)waloff[tile], 29*14, 0));
            if (originalRange >= 0) range = originalRange;
        }
    }
    if (range)
    {
        G_AddGameLight(0, nSprite, 128, range, 144 << 8, PR_LIGHT_PRIO_LOW_GAME);
        if (gPolymerLight[nSprite].lightptr) gPolymerLight[nSprite].lightcount = 2;
    }
    else if (gPolymerLight[nSprite].lightptr)
        DeleteLight(nSprite);
    return;
}
// A detonated mine can reuse the same sprite slot for the explosion.
if (pSprite->statnum == kStatExplosion && gPolymerLight[nSprite].lightcount)
{
    if (gPolymerLight[nSprite].lightptr) DeleteLight(nSprite);
    gPolymerLight[nSprite].lightcount = 0;
}
