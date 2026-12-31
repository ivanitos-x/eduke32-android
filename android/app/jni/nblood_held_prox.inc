// Purely visual phase of the original idle PROXIDLE QAV (27).
static bool nbloodOriginalProxIdle = false;
__attribute__((visibility("hidden"))) int NBloodHeldProxRange(PLAYER const *player, int clock)
{
    if (!nbloodOriginalProxIdle || !player || player->curWeapon != kWeaponProxyTNT ||
        player->weaponQav != 27 || (player->weaponState != 7 && player->weaponState != 9) ||
        player->weaponTimer != 0 || clock < 0)
        return 0;
    QAV const *qav = weaponQAV[27];
    if (!qav || qav->nFrames != 10 || qav->ticksPerFrame != 5 || qav->at10 != 50)
        return 0;
    const int frame = (clock % qav->at10) / qav->ticksPerFrame;
    constexpr int tiles[] = {3184,3199,3200,3201,3202};
    constexpr uint32_t crc[] = {0x7aab81d4,0x7e70eb5f,0xb16eef45,0xb69b39c6,0xd8040fe6};
    constexpr int range[] = {1536,1280,896,512,896};
    const int phase = frame / 2, led = tiles[phase];
    if (qav->frames[frame].tiles[2].picnum != led || tilesiz[led].x != 28 ||
        tilesiz[led].y != 26 || !waloff[led] || picanm[led].num != 0 ||
        Bcrc32((void const *)waloff[led], 28*26, 0) != crc[phase])
        return 0;
    return range[phase];
}
