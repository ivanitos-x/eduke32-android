// A single first-person visual owner, using the existing per-sprite Polymer
// light slot only while it is unoccupied. Native DeleteLight and renderer reset
// retire this ownership before a sprite/light slot can be reused.
static int nbloodHeldProxOwner = -1;
__attribute__((visibility("hidden"))) void NBloodForgetHeldProxSprite(int spriteNum)
{
    if (spriteNum == -1 || spriteNum == nbloodHeldProxOwner) nbloodHeldProxOwner = -1;
}
static void NBloodClearHeldProxLight()
{
    if (nbloodHeldProxOwner >= 0)
    {
        const int owner = nbloodHeldProxOwner;
        nbloodHeldProxOwner = -1;
        DeleteLight(owner);
    }
}
__attribute__((visibility("hidden"))) int NBloodHeldProxRange(PLAYER const *, int);
__attribute__((visibility("hidden"))) void NBloodUpdateHeldProxLight(PLAYER *player, int clock)
{
    int candidate = -1, range = 0;
    if (videoGetRenderMode() == REND_POLYMER && pr_lighting == 1 && player &&
        player->pSprite && player->pXSprite && player->pXSprite->health > 0)
    {
        auto const s = player->pSprite;
        if (unsigned(s->index) < kMaxSprites && s == &sprite[s->index] && s->statnum == kStatDude &&
            unsigned(s->sectnum) < unsigned(numsectors) && player->zWeapon >= sector[s->sectnum].ceilingz &&
            player->zWeapon <= sector[s->sectnum].floorz && (range = NBloodHeldProxRange(player,clock)) > 0)
            candidate = s->index;
    }
    if (candidate != nbloodHeldProxOwner) NBloodClearHeldProxLight();
    if (candidate < 0) return;
    auto &owned = gPolymerLight[candidate];
    if (nbloodHeldProxOwner != candidate && owned.lightptr) return;
    G_AddGameLight(0, candidate, player->pSprite->z - player->zWeapon, range, 144 << 8, PR_LIGHT_PRIO_HIGH_GAME);
    if (owned.lightptr && owned.lightId >= 0)
    {
        // This render-owned light is not governed by the simulation countdown.
        owned.lightcount = 0;
        nbloodHeldProxOwner = candidate;
    }
}
