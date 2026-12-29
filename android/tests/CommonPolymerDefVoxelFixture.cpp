#include <cassert>
#include <cstdint>
#include <cstdio>

constexpr int MAXTILES = 32, EXTRATILES = 16, MAXSPRITES = 16, MAXUNIQHUDID = 4, MAXVOXELS = 8;
constexpr int SPREXT_NOTMD = 1, TSPR_FLAGS_SLAB = 1, FLOOR = 32;
constexpr int GL_CULL_FACE = 0;
#define SWITCH_CULL_DIRECTION ((void)0)
constexpr unsigned bitmap_size(unsigned n) { return (n + 7) / 8; }
bool AndroidProbeEnabled() { return true; }
bool bitmap_test(uint8_t const *b, unsigned n) { return b[n/8] & (1u << (n%8)); }
void bitmap_set(uint8_t *b, unsigned n) { b[n/8] |= 1u << (n%8); }
#define LOG_F(level, fmt, ...) ((void)std::printf(fmt "\n", __VA_ARGS__))

struct mdmodel_t { int mdnum; };
using voxmodel_t = mdmodel_t;
struct tsprite { int owner, picnum, pal, cstat, clipdist; };
using tspriteptr_t = tsprite *;
struct { int flags; } spriteext[MAXSPRITES + MAXUNIQHUDID];
struct { int pal; } sprite[MAXSPRITES];
struct { int modelid, framenum, pal, nexttile; } tile2model[MAXTILES+EXTRATILES];
mdmodel_t defVoxelModel{1}, md3Model{3}, mappedVoxelModel{1}, slabVoxelModel{1};
mdmodel_t *modelList[3] = { &defVoxelModel, &md3Model, nullptr };
mdmodel_t **models = modelList;
int nextmodelid = 3, mdinited = 1;
int usemodels = 1, usevoxels = 1;
int tiletovox[MAXTILES];
voxmodel_t *voxmodels[MAXVOXELS];
struct { bool plane; } mirrors[1];
int depth = 0, voxelCalls, modelCalls, artCalls, swCalls, nbCalls, animCalls, lastId;
bool drawSuccess, swSuccess, nbSuccess;
mdmodel_t *lastModel;
int animDelta;

int Ptile2tile(int tile, int pal)
{
    assert(unsigned(tile) < MAXTILES);
    int result = tile;
    while ((tile = tile2model[tile].nexttile) != -1)
        if (tile2model[tile].pal == pal) { result = tile; break; }
    return result;
}
void tileUpdatePicnum(int *tile, int)
{
    ++animCalls; *tile += animDelta;
}
bool polymer_voxdraw(voxmodel_t *m, tspriteptr_t spr, int id)
{
    ++voxelCalls; lastModel = m; lastId = id;
    // Mirror production's owner, alignment, and pointer validators.
    return drawSuccess && m && m != (voxmodel_t *)-1 && unsigned(spr->owner) < MAXSPRITES && !(spr->cstat & FLOOR);
}
bool SW_DrawPolymerLegacyVoxel(tspriteptr_t spr, int)
{
    ++swCalls;
    return swSuccess && usevoxels && !(spr->clipdist & TSPR_FLAGS_SLAB) && !(spriteext[spr->owner].flags & SPREXT_NOTMD);
}
bool NBloodDrawPolymerVoxel(tspriteptr_t)
{
    ++nbCalls; return nbSuccess;
}
void buildgl_setEnabled(int) {}
void buildgl_setDisabled(int) {}
void polymer_drawmdsprite(tspriteptr_t spr)
{
    ++modelCalls;
    auto p = spr->owner >= MAXSPRITES ? spr->pal : sprite[spr->owner].pal;
    auto m = models[tile2model[Ptile2tile(spr->picnum,p)].modelid];
    assert(m && m != (mdmodel_t *)-1 && m->mdnum == 3);
    lastModel = m;
}
#if !defined(NBLOOD_ANDROID_RENDER)
#include "route_helper.inc"
#endif
void route(tspriteptr_t tspr)
{
    auto const spritenum = tspr->owner;
    auto const tsprflags = tspr->clipdist;
    auto const artTile = tspr->picnum;
#include "route_anim.inc"
#if defined(NBLOOD_ANDROID_RENDER)
#include "route_dispatch_nblood.inc"
#else
#include "route_dispatch.inc"
#endif
    ++artCalls;
}

tsprite setup()
{
    for (auto &m : tile2model) m={-1,-1,0,-1};
    for (auto &m : tiletovox) m=-1;
    for (auto &m : voxmodels) m=nullptr;
    for (auto &s : sprite) s.pal=0;
    for (auto &e : spriteext) e.flags=0;
    modelList[0]=&defVoxelModel; modelList[1]=&md3Model; modelList[2]=nullptr;
    models=modelList; nextmodelid=3; mdinited=1;
    usemodels=usevoxels=1; depth=0; mirrors[0].plane=false;
    voxelCalls=modelCalls=artCalls=swCalls=nbCalls=animCalls=0;
    lastId=-1; lastModel=nullptr;
    drawSuccess=true; swSuccess=nbSuccess=false; animDelta=0;
    return {0,3,0,0,0};
}
void base(int id) { tile2model[3].modelid=id; tile2model[3].framenum=0; }
void mapped() { tiletovox[3]=2; voxmodels[2]=&mappedVoxelModel; }
void palMapping(int pal, int id)
{
    tile2model[3].nexttile=MAXTILES;
    tile2model[MAXTILES]={id,0,pal,-1};
}
void defOnly() { assert(voxelCalls==1 && lastModel==&defVoxelModel && lastId==MAXVOXELS && !modelCalls && !artCalls && !swCalls); }
void artOnly() { assert(artCalls==1 && !voxelCalls && !modelCalls); }

int main()
{
#if defined(NBLOOD_ANDROID_RENDER)
    auto s=setup(); nbSuccess=true;
    route(&s);
    assert(nbCalls==1 && !artCalls && !modelCalls && !voxelCalls);
    s=setup(); s.clipdist=TSPR_FLAGS_SLAB; route(&s);
    assert(nbCalls==1 && !artCalls);
#else
    auto s=setup(); base(0); usevoxels=0; route(&s); defOnly();
    s=setup(); base(0); mapped(); route(&s); defOnly(); // DEF precedes mapped voxel
    s=setup(); base(0); mapped(); drawSuccess=false; swSuccess=true; route(&s);
    assert(voxelCalls==1 && lastId==MAXVOXELS && artCalls==1 && !swCalls); // failed DEF -> ART
    s=setup(); base(0); mapped(); s.cstat=FLOOR; route(&s);
    assert(voxelCalls==1 && lastId==MAXVOXELS && artCalls==1 && !swCalls);
    s=setup(); base(0); mapped(); depth=1; route(&s);
    artOnly(); assert(!swCalls); // suppress in shadow pass
    s=setup(); base(0); depth=1; mirrors[0].plane=true; route(&s); defOnly();

    // Transient palette eligibility differs from actual owner palette.
    s=setup(); base(0); palMapping(7,1); s.pal=7; route(&s); defOnly();
    s=setup(); base(1); palMapping(7,0); s.pal=7; route(&s);
    assert(modelCalls==1 && lastModel==&md3Model && !voxelCalls && !artCalls);
    s=setup(); base(1); palMapping(7,0); sprite[0].pal=7; route(&s); defOnly();
    s=setup(); base(0); palMapping(7,1); sprite[0].pal=7; route(&s);
    assert(modelCalls==1 && lastModel==&md3Model && !voxelCalls && !artCalls);
    s=setup(); base(0); palMapping(7,1); s.owner=MAXSPRITES; s.pal=7; route(&s);
    assert(modelCalls==1 && lastModel==&md3Model); // HUD must not index original sprite array
    s=setup(); base(1); palMapping(7,0); s.owner=MAXSPRITES; s.pal=7; route(&s);
    assert(voxelCalls==1 && lastId==MAXVOXELS && artCalls==1); // production voxel owner guard
    s=setup(); base(0); s.pal=9; route(&s); defOnly(); // unmapped palette fallback

    s=setup(); base(3); route(&s); artOnly(); // invalid model ID
    s=setup(); base(2); route(&s); artOnly(); // null model
    s=setup(); base(2); modelList[2]=(mdmodel_t *)-1; route(&s); artOnly();
    s=setup(); base(0); tile2model[3].framenum=-1; route(&s); artOnly();
    s=setup(); base(1); palMapping(7,2); sprite[0].pal=7; route(&s); artOnly();
    s=setup(); base(0); mdinited=0; route(&s); artOnly();
    s=setup(); base(0); models=nullptr; route(&s); artOnly();
    s=setup(); base(0); mapped(); spriteext[0].flags=SPREXT_NOTMD; route(&s); artOnly();
    s=setup(); base(0); mapped(); usemodels=0; route(&s);
    assert(voxelCalls==1 && lastId==2 && lastModel==&mappedVoxelModel);
    s=setup(); base(1); mapped(); route(&s);
    assert(voxelCalls==1 && lastId==2 && !modelCalls); // old nonvoxel precedence retained
    s=setup(); base(1); mapped(); usevoxels=0; route(&s);
    assert(modelCalls==1 && lastModel==&md3Model && !voxelCalls);
    s=setup(); base(1); route(&s);
    assert(modelCalls==1 && lastModel==&md3Model && !voxelCalls);

    // SLAB is an independent voxel ID: don't animate or dispatch a model or ART.
    s=setup(); base(0); mapped(); s.clipdist=TSPR_FLAGS_SLAB; voxmodels[3]=&slabVoxelModel; animDelta=1;
    route(&s); assert(s.picnum==3 && animCalls==0 && voxelCalls==1 && lastId==3 && lastModel==&slabVoxelModel);
    s=setup(); base(0); mapped(); s.clipdist=TSPR_FLAGS_SLAB; drawSuccess=false;
    route(&s); assert(voxelCalls==1 && !modelCalls && !artCalls && !swCalls && !animCalls);
    s=setup(); base(0); s.clipdist=TSPR_FLAGS_SLAB; s.picnum=MAXVOXELS; route(&s);
    assert(!voxelCalls && !modelCalls && !artCalls && !animCalls);
    s=setup(); base(0); s.clipdist=TSPR_FLAGS_SLAB; usevoxels=0; route(&s);
    assert(!voxelCalls && !modelCalls && !artCalls && !animCalls);

    // For ordinary ART, the existing animation remap remains in place.
    s=setup(); animDelta=1; tile2model[4]={0,0,0,-1}; route(&s); defOnly();
    assert(animCalls==1 && s.picnum==4);
#if defined(EDUKE_ANDROID_VOIDSW)
    s=setup(); swSuccess=true; route(&s); assert(swCalls==1 && !artCalls);
    s=setup(); swSuccess=true; base(0); route(&s); defOnly();
#endif
#endif
    puts("Shared Polymer DEF/SLAB, owner palettes, fallback passed");
}
