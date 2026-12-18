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
    int const range = klabs(sintable[phase]) / 16;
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
