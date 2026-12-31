#include "polymer_sector_planes.h"
#include "android_probe.h"
// blah

#if defined USE_OPENGL && defined POLYMER

#include "compat.h"
#include "common.h"

#define POLYMER_C
#include "polymer.h"
#include "engine_priv.h"
#include "xxhash_config.h"
#include "texcache.h"
#ifdef __ANDROID__
#include "android_linked_water.h"
#include "polymer_android_visibility.h"
#include "polymer_android_shear.h"
#include "android_light_sort.h"
#include "android_art_sky_projection.h"
#if defined(EDUKE_ANDROID_VOIDSW) && DIAGNOSTICS
#include "android_sw_sky_trace.h"
#endif
#ifdef EDUKE_SHARED_POLYMER_FRUSTUM
#include "android_polymer_frustum.h"
#endif
#include "android_engine_lookup.h"
#ifdef YAX_ENABLE
#include "polymer_yax_visibility.h"
#endif
#if DIAGNOSTICS
#include "polymer_portal_geometry.h"
#include "polymer_portal_columns.h"
#include "polymer_portal_horizontal.h"
#endif
#include <algorithm>
#endif

// GLES2 has no rectangle samplers. Keep Polymer's indexed palette and mirror
// passes, using normalized coordinates on ordinary 2D textures on Android.
#ifdef __ANDROID__
# define PR_RECT_TARGET GL_TEXTURE_2D
# define PR_INDEX_FORMAT GL_LUMINANCE

#else
# define PR_RECT_TARGET GL_TEXTURE_RECTANGLE_ARB
# define PR_INDEX_FORMAT GL_RED

#endif

#ifdef __ANDROID__
#include "libtess2.h"
#include "android_tess_client.inc"
#else
#define LIBTESS2_IMPLEMENTATION

#include "libtess2.h"
#endif

#if defined(__ANDROID__) && defined(EDUKE_ANDROID_VOIDSW)
extern "C" __attribute__((visibility("hidden"))) bool SW_PolymerWallMirror(int wallnum);
extern "C" __attribute__((visibility("hidden"))) bool SW_PolymerMagicWall(int wallnum);
extern "C" __attribute__((visibility("hidden"))) bool SW_PolymerCameraSprite(int owner, int pic);
#if DIAGNOSTICS
#include "../include/android_sw_camera_probe.h"
#endif
#endif

static inline bool polymer_isordinarymirror(int wallnum)
{
#if defined(__ANDROID__) && defined(EDUKE_ANDROID_VOIDSW)
    return SW_PolymerWallMirror(wallnum);
#else
    return wall[wallnum].overpicnum == 560 && (wall[wallnum].cstat & 32);
#endif
}

// CVARS
#ifdef __APPLE__
int32_t pr_ati_textureformat_one = 0;
#endif
int32_t pr_artmapping         = 1;
int32_t pr_ati_fboworkaround  = 0;
int32_t pr_ati_nodepthoffset  = 0;
int32_t pr_billboardingmode   = 1;
int32_t pr_buckets            = 0;
double  pr_customaspect       = 0.0f;
int32_t pr_fov                = 512;
int32_t pr_gpusmoothing       = 1;
int32_t pr_highpalookups      = 1;
int32_t pr_hudangadd          = 0;
int32_t pr_hudfov             = 512;
float   pr_hudxadd            = 0.0f;
float   pr_hudyadd            = 0.0f;
float   pr_hudzadd            = 0.0f;
int32_t pr_lighting           = PR_DEFAULT_LIGHTING;
int32_t pr_maxlightpasses     = 10;
int32_t pr_maxlightpriority   = PR_MAXLIGHTPRIORITY;
int32_t pr_normalmapping      = 1;
int32_t pr_nullrender = 0;  // 1: no draw, 2: no draw or updates
int32_t pr_overridehud        = 0;
float   pr_overridemodelscale = 0.0f;
int32_t pr_overrideparallax   = 0;
int32_t pr_overridespecular   = 0;
float   pr_parallaxbias       = 0.0f;
float   pr_parallaxscale      = 0.1f;
int32_t pr_shadowcount        = PR_DEFAULT_SHADOW_COUNT;
int32_t pr_shadowdetail       = PR_DEFAULT_SHADOW_DETAIL;
int32_t pr_shadowfiltering    = 1;
int32_t pr_shadows            = PR_DEFAULT_SHADOWS;
#ifdef __ANDROID__
int32_t pr_playerShadow = 0;
int androidViewSprite = -1;
static int androidShadowSprite = -1;
float androidRayPitch, androidRayRoll, androidRayWidth, androidRayHeight;
#endif
#ifdef __ANDROID__
static int androidShadowTargets = 0;
#endif
float   pr_specularfactor     = 1.0f;
int32_t pr_specularmapping    = 1;
float   pr_specularpower      = 15.0f;
int32_t pr_verbosity          = 1;  // 0: silent, 1: errors and one-times, 2: multiple-times, 3: flood
int32_t pr_wireframe          = 0;
int32_t r_pr_constrained    = 1;
int32_t r_pr_maxlightpasses = PR_DEFAULT_MAX_LIGHT_PASSES;  // config value used to detect changes

GLenum mapvbousage   = GL_STREAM_DRAW;
GLenum modelvbousage = GL_STATIC_DRAW;

// BUILD DATA
_prsector *prsectors[MAXSECTORS];
_prwall *  prwalls[MAXWALLS];
_prsprite *prsprites[MAXSPRITES+MAXUNIQHUDID];


_prmaterial     mdspritematerial;
_prhighpalookup *prhighpalookups[MAXBASEPALS];

// One U8 texture per tile
GLuint prartmaps[MAXTILES];
#if defined(__ANDROID__) && defined(EDUKE_ANDROID_VOIDSW) && defined(EDUKE_TEST_SW_3338_PADDED_ART)
#include "legacy_npot_wall.h"
static GLuint pr3338PaddedArt;
extern "C" __attribute__((visibility("hidden"))) void polymer_invalidate3338PaddedArt(void)
{
    if (!pr3338PaddedArt)
        return;
    glDeleteTextures(1, &pr3338PaddedArt);
    pr3338PaddedArt = 0;
    // The original ART object can be independently re-created by UI/sprites.
    // Force this one wall to rebuild before using its deleted variant.
    if (numwalls > 2531 && prwalls[2531])
    {
        prwalls[2531]->flags.invalidtex = 1;
        prwalls[2531]->flags.uptodate = 0;
    }
}
#endif
// 256 U8U8U8 values per basepal
GLuint prbasepalmaps[MAXBASEPALS];
// numshades full indirections (32*256) per lookup
GLuint prlookups[MAXPALOOKUPS];
#ifdef __ANDROID__
int32_t pr_packedpalette=0; // A/B did not establish a gain on this phone.
static GLuint androidPackedPalettes[MAXBASEPALS][MAXPALOOKUPS];
static size_t androidPackedPaletteBytes;
static GLuint polymer_androidpackedpalette(int base,int pal)
{
    if ((unsigned)base>=MAXBASEPALS || (unsigned)pal>=MAXPALOOKUPS
        || !basepaltable[base] || !palookup[pal] || numshades<1 || numshades>256) return 0;
    GLuint &texture=androidPackedPalettes[base][pal];
    if(texture) return texture;
    size_t const bytes=size_t(numshades)*256*4;
    if(androidPackedPaletteBytes+bytes>16*1024*1024) return 0;
    auto pixels=(uint8_t*)Xmalloc(bytes);
    auto const palette=(uint8_t const*)basepaltable[base];
    for(int shade=0;shade<numshades;++shade) for(int index=0;index<256;++index) {
        int const mapped=palookup[pal][shade*256+index];
        size_t const dst=(size_t(shade)*256+index)*4;
        pixels[dst]=palette[mapped*3];pixels[dst+1]=palette[mapped*3+1];
        pixels[dst+2]=palette[mapped*3+2];pixels[dst+3]=255;
    }
    glGenTextures(1,&texture);buildgl_bindTexture(GL_TEXTURE_2D,texture);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,256,numshades,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    buildgl_bindTexture(GL_TEXTURE_2D,0);Xfree(pixels);
    androidPackedPaletteBytes+=bytes;
    return texture;
}
#endif

GLuint   prmapvbo;
GLintptr prwalldataoffset;

GLuint   prindexringvbo;
GLuint * prindexring;
GLintptr prindexringoffset;

constexpr const GLsizeiptr proneplanesize      = sizeof(_prvert) * 4;
constexpr const GLintptr   prwalldatasize      = sizeof(_prvert) * 4 * 3;  // wall, over and mask planes for every wall
constexpr const GLsizeiptr prindexringsize     = 65535;
constexpr const GLbitfield prindexringmapflags = GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT;

_prbucket *prbuckethead;
int32_t    prcanbucket;

#ifdef __ANDROID__
// Keep a program bound between world surfaces. GL4ES otherwise switches back
// to its fixed-function pipeline after every polygon, then immediately returns
// to the same Polymer shader. Restore the caller's shader state on scope exit.
static int androidMaterialBatchDepth;
int32_t pr_fastlight=0;
int32_t pr_lightstatecache=0;
static uint32_t androidFixedLightValid;
static GLfloat androidFixedLightValues[4][4];
static void polymer_androidlight(GLenum parameter,GLfloat const *value,unsigned slot,int count)
{
    uint32_t const flag=1u<<slot;
    size_t const bytes=count*sizeof(GLfloat);
    if(!pr_lightstatecache || !(androidFixedLightValid&flag)
        || Bmemcmp(androidFixedLightValues[slot],value,bytes)) {
        glLightfv(GL_LIGHT0,parameter,value);
        Bmemcpy(androidFixedLightValues[slot],value,bytes);androidFixedLightValid|=flag;
    }
}

int32_t pr_textbatch = 1;
int32_t polymer_textbatch_depth;
void polymer_begintextbatch(void)
{
    ++polymer_textbatch_depth;
    ++androidMaterialBatchDepth;
}
void polymer_endtextbatch(void)
{
    --polymer_textbatch_depth;
    if (--androidMaterialBatchDepth == 0)
    {
        buildgl_bindBuffer(GL_ARRAY_BUFFER, 0);
        buildgl_bindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
        buildgl_useShaderProgram(0);
    }
}
struct AndroidPolymerMaterialBatch
{
    AndroidPolymerMaterialBatch() { androidFixedLightValid=0; ++androidMaterialBatchDepth; }
    ~AndroidPolymerMaterialBatch()
    {
        if (--androidMaterialBatchDepth == 0)
        {
            buildgl_bindBuffer(GL_ARRAY_BUFFER, 0);
            buildgl_bindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
            buildgl_useShaderProgram(0);
        }
    }
};
#endif

#ifdef __ANDROID__
#include "polymer_android_lightscissor.h"
#endif

static inthashtable_t prprogramtable = { nullptr, INTHASH_SIZE(256) };
static GrowArray<_prprograminfo *> prprogramptrs;

static const _prvert  vertsprite[4] =
{
    {
        -0.5f, 0.0f, 0.0f,
        0.0f, 1.0f,
        0xff, 0xff, 0xff, 0xff,
    },
    {
        0.5f, 0.0f, 0.0f,
        1.0f, 1.0f,
        0xff, 0xff, 0xff, 0xff,
    },
    {
        0.5f, 1.0f, 0.0f,
        1.0f, 0.0f,
        0xff, 0xff, 0xff, 0xff,
    },
    {
        -0.5f, 1.0f, 0.0f,
        0.0f, 0.0f,
        0xff, 0xff, 0xff, 0xff,
    },
};

static const _prvert  horizsprite[4] =
{
    {
        -0.5f, 0.0f, 0.5f,
        0.0f, 0.0f,
        0xff, 0xff, 0xff, 0xff,
    },
    {
        0.5f, 0.0f, 0.5f,
        1.0f, 0.0f,
        0xff, 0xff, 0xff, 0xff,
    },
    {
        0.5f, 0.0f, -0.5f,
        1.0f, 1.0f,
        0xff, 0xff, 0xff, 0xff,
    },
    {
        -0.5f, 0.0f, -0.5f,
        0.0f, 1.0f,
        0xff, 0xff, 0xff, 0xff,
    },
};

#if defined(EDUKE_SHARED_IMMUTABLE_TABLES)
#include "android_immutable_tables.h"
#define skyboxdata AndroidPolymerSkyboxData
#else
static const GLfloat  skyboxdata[4 * 5 * 6] =
{
    // -ZY
    -0.5f, -0.5f, 0.5f,
    0.0f, 1.0f,
    -0.5f, -0.5f, -0.5f,
    1.0f, 1.0f,
    -0.5f, 0.5f, -0.5f,
    1.0f, 0.0f,
    -0.5f, 0.5f, 0.5f,
    0.0f, 0.0f,

    // XY
    -0.5f, -0.5f, -0.5f,
    0.0f, 1.0f,
    0.5f, -0.5f, -0.5f,
    1.0f, 1.0f,
    0.5f, 0.5f, -0.5f,
    1.0f, 0.0f,
    -0.5f, 0.5f, -0.5f,
    0.0f, 0.0f,

    // ZY
    0.5f, -0.5f, -0.5f,
    0.0f, 1.0f,
    0.5f, -0.5f, 0.5f,
    1.0f, 1.0f,
    0.5f, 0.5f, 0.5f,
    1.0f, 0.0f,
    0.5f, 0.5f, -0.5f,
    0.0f, 0.0f,

    // -XY
    0.5f, -0.5f, 0.5f,
    0.0f, 1.0f,
    -0.5f, -0.5f, 0.5f,
    1.0f, 1.0f,
    -0.5f, 0.5f, 0.5f,
    1.0f, 0.0f,
    0.5f, 0.5f, 0.5f,
    0.0f, 0.0f,

    // XZ
    -0.5f, 0.5f, -0.5f,
    1.0f, 1.0f,
    0.5f, 0.5f, -0.5f,
    1.0f, 0.0f,
    0.5f, 0.5f, 0.5f,
    0.0f, 0.0f,
    -0.5f, 0.5f, 0.5f,
    0.0f, 1.0f,

    // X-Z
    -0.5f, -0.5f, 0.5f,
    0.0f, 0.0f,
    0.5f, -0.5f, 0.5f,
    0.0f, 1.0f,
    0.5f, -0.5f, -0.5f,
    1.0f, 1.0f,
    -0.5f, -0.5f, -0.5f,
    1.0f, 0.0f,
};
#endif

GLuint          skyboxdatavbo;

GLfloat         artskydata[PSKYOFF_MAX*2];

// LIGHTS
static _prplanelist *plpool;
#pragma pack(push,1)
_prlight        prlights[PR_MAXLIGHTS];
int32_t         lightcount;
int32_t         curlight;
#pragma pack(pop)

#if defined(__ANDROID__) && DIAGNOSTICS
#include "polymer_android_lighttrace.h"
#endif


#ifdef __ANDROID__
// Build priority order once per view, then share it between all sprite/model
// light tests. The original loops repeatedly walk sparse light slots for each
// priority and each object. Keep the original priority/index ordering.
static int16_t androidOrderedLights[PR_MAXLIGHTS];
static int androidOrderedLightCount;
static int androidOrderedLightPriority = -1;
static bool androidLightOrderDirty = true;
static void polymer_androidlightorder(void)
{
    if (!androidLightOrderDirty && androidOrderedLightPriority == pr_maxlightpriority) return;
    androidOrderedLightCount = 0;
    for (int id = 0, active = 0; id < PR_MAXLIGHTS && active < lightcount; ++id)
        if (prlights[id].flags.active)
        {
            ++active;
            if (prlights[id].priority < pr_maxlightpriority)
                androidOrderedLights[androidOrderedLightCount++] = id;
        }
    AndroidSortLightIds(androidOrderedLights, androidOrderedLightCount, &prlights,
                        sizeof(prlights[0]), offsetof(_prlight, priority));
    androidOrderedLightPriority = pr_maxlightpriority;
    androidLightOrderDirty = false;
}
#endif

static const GLfloat  shadowBias[] =
{
    0.5, 0.0, 0.0, 0.0,
    0.0, 0.5, 0.0, 0.0,
    0.0, 0.0, 0.5, 0.0,
    0.5, 0.5, 0.5, 1.0
};

// MATERIALS
#ifdef NBLOOD_ANDROID_RENDER
static _prmaterial const *bloodSpriteMaterial;
#endif
#if defined(__ANDROID__) && defined(EDUKE_SHARED_POLYMER_SHADER_BITS)
#ifdef NBLOOD_ANDROID_RENDER
static_assert(PR_BIT_COUNT == 24 && PR_BIT_SPRITE_MASK == 22 && PR_BIT_FOOTER == 23, "Blood shader bit order");
#else
static_assert(PR_BIT_COUNT == 23 && PR_BIT_FOOTER == 22, "Polymer shader bit order");
#endif
#else
#include "polymer_shader_strings.inc"
static const _prprogrambit   prprogrambits[PR_BIT_COUNT] = {
#include "polymer_shader_fragments.inc"
};
#endif

int32_t         overridematerial;
int32_t         globaloldoverridematerial;

int32_t         rotatespritematerialbits;

// The persistent sky selection belongs to the main view, not a linked capture.
static bool     prdidsky;
static int16_t  cursky;
static char     curskypal;
static int8_t   curskyshade;
static float    curskyangmul = 1;

// RENDER TARGETS
_prrt           *prrts;
#ifdef __ANDROID__
static GLenum androidMirrorTargetStatus;
static uint32_t androidMirrorLastAllocation;
static bool polymer_prepareMirrorTarget();
static bool polymer_prepareViewTarget(_prrt &target,GLenum &status,const char *label);
struct LinkedRoomTarget
{
    _prrt texture;
    GLenum status;
    GLuint depthBuffer;
    uint32_t lastAllocation;
    bool hasSurface, hasOpaque, ready;
};
// A linked view may select a different panorama while drawing its destination.
// Keep that selection local to the successful capture; indoor main views reuse
// their previous sky, so leaking the destination sky changes the main view.
static bool androidSkyShadeSet;
static bool androidHasCeilingSky;
static uint8_t androidSkyXPanning, androidSkyYPanning;
struct LinkedSkySelection
{
    int16_t tile;
    char pal;
    int8_t shade;
    float angleMultiplier;
    bool shadeSet, hasCeiling, didSky;
    uint8_t xpanning, ypanning;
};
static LinkedSkySelection linkedParentSky;
static void polymer_saveLinkedSky()
{
    linkedParentSky = { cursky, curskypal, curskyshade, curskyangmul,
                        androidSkyShadeSet, androidHasCeilingSky, prdidsky,
                        androidSkyXPanning, androidSkyYPanning };
}
static void polymer_restoreLinkedSky()
{
    cursky = linkedParentSky.tile;
    curskypal = linkedParentSky.pal;
    curskyshade = linkedParentSky.shade;
    curskyangmul = linkedParentSky.angleMultiplier;
    androidSkyShadeSet = linkedParentSky.shadeSet;
    androidHasCeilingSky = linkedParentSky.hasCeiling;
    prdidsky = linkedParentSky.didSky;
    androidSkyXPanning = linkedParentSky.xpanning;
    androidSkyYPanning = linkedParentSky.ypanning;
}
struct LinkedRoomSurface { uint8_t target, alpha; bool opaque; }; // Target index plus one.
// Wall views never borrow a floor/ceiling capture, even on allocation failure.
#ifdef EDUKE_ANDROID_VOIDSW
static constexpr int kLinkedTargets = kPolymerLinkedWaterViews + kPolymerMagicWalls;
static int linkedWallIds[kPolymerMagicWalls];
static unsigned linkedWallIdle[kPolymerMagicWalls];
static GLboolean linkedWallDepthWrite;
static bool linkedWallAllocationFailed;
#else
static constexpr int kLinkedTargets = kPolymerLinkedWaterViews;
#endif
static LinkedRoomTarget linkedRoomTargets[kLinkedTargets]{};
static LinkedRoomSurface linkedRoomSurfaces[MAXSECTORS][2]{};
static bool polymer_prepareLinkedTarget(LinkedRoomTarget &target);
static int16_t const *linkedRoomSeeds = nullptr;
static int linkedRoomSeedCount = 0;
int32_t pr_linkedwater=0;
static int linkedRoomCapture = -1;
static GLint linkedRoomParent=0;
static bool linkedRoomOpaqueCompose = false;

static void polymer_freeLinkedTarget(LinkedRoomTarget &target, bool idle);
static void polymer_restoreLinkedParent()
{
    glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, linkedRoomParent);
    polymer_restoreLinkedSky();
#ifdef EDUKE_ANDROID_VOIDSW
    if (linkedRoomCapture >= kPolymerLinkedWaterViews)
        glDepthMask(linkedWallDepthWrite);
#endif
}

void polymer_linkedViewReset()
{
    if (linkedRoomCapture >= 0) polymer_restoreLinkedParent();
    linkedRoomCapture = -1;
    linkedRoomOpaqueCompose = false;
    for (auto &target : linkedRoomTargets) target.hasSurface = target.hasOpaque = target.ready = false;
#ifdef EDUKE_ANDROID_VOIDSW
    linkedWallAllocationFailed = false;
    for (int i = 0; i < kPolymerMagicWalls; ++i)
    {
        linkedWallIds[i] = -1;
        auto &target = linkedRoomTargets[kPolymerLinkedWaterViews + i];
        // Reuse briefly across turns. Release surplus full-size targets when idle.
        if (target.texture.color && ++linkedWallIdle[i] >= 240)
        {
            polymer_freeLinkedTarget(target, true);
            linkedWallIdle[i] = 0;
        }
    }
#endif
    Bmemset(linkedRoomSurfaces,0,sizeof(linkedRoomSurfaces));
    linkedRoomSeeds = nullptr;
    linkedRoomSeedCount = 0;
}
void polymer_linkedViewSurfaceAlpha(int slot, int sectorIndex, bool floor, uint8_t alpha)
{
    if ((unsigned)slot >= kPolymerLinkedWaterViews || (unsigned)sectorIndex >= (unsigned)numsectors) return;
    linkedRoomSurfaces[sectorIndex][floor ? 0 : 1] = { uint8_t(slot + 1), alpha, false };
    linkedRoomTargets[slot].hasSurface = true;
}
void polymer_linkedViewSurfaceOpaque(int slot, int sectorIndex, bool floor)
{
    if ((unsigned)slot >= kPolymerLinkedWaterViews || (unsigned)sectorIndex >= (unsigned)numsectors) return;
    linkedRoomSurfaces[sectorIndex][floor ? 0 : 1] = { uint8_t(slot + 1), 0, true };
    linkedRoomTargets[slot].hasSurface = linkedRoomTargets[slot].hasOpaque = true;
}
void polymer_linkedViewSurface(int sectorIndex, bool floor)
{
    polymer_linkedViewSurfaceAlpha(0, sectorIndex, floor, 0);
}
static bool polymer_linkedViewBeginSlot(int slot)
{
    auto &target = linkedRoomTargets[slot];
    if (linkedRoomCapture >= 0 || !target.hasSurface || !polymer_prepareLinkedTarget(target)) return false;
    polymer_saveLinkedSky();
    glGetIntegerv(GL_FRAMEBUFFER_BINDING_EXT,&linkedRoomParent);
    glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, target.texture.fbo);
    linkedRoomCapture = slot;
    target.ready = false;
    return true;
}
bool polymer_linkedViewBegin()
{
    return polymer_linkedViewBeginSlot(0);
}
bool polymer_linkedViewBeginPortal(int slot, int16_t const *seeds, int seedCount)
{
    if ((unsigned)slot >= kPolymerLinkedWaterViews || seedCount <= 0 || !polymer_linkedViewBeginSlot(slot)) return false;
    linkedRoomSeeds = seeds;
    linkedRoomSeedCount = seedCount;
    return true;
}
#ifdef EDUKE_ANDROID_VOIDSW
extern int32_t depth;
bool polymer_beginMagicWall(int wallId, int16_t const *seed)
{
    if (depth || linkedRoomCapture >= 0 || !seed || (unsigned)*seed >= (unsigned)numsectors ||
        (unsigned)wallId >= (unsigned)numwalls) return false;
    for (int i = 0; i < int(ARRAY_SIZE(linkedWallIds)); ++i)
    {
        if (linkedWallIds[i] >= 0) continue;
        int const slot = kPolymerLinkedWaterViews + i;
        auto &target = linkedRoomTargets[slot];
        if (linkedWallAllocationFailed && (!target.texture.color || target.texture.xdim != xdim ||
            target.texture.ydim != ydim || target.status != GL_FRAMEBUFFER_COMPLETE_EXT)) continue;
        target.hasSurface = target.hasOpaque = true;
        if (!polymer_linkedViewBeginSlot(slot))
        {
            linkedWallAllocationFailed = true;
            continue; // Later slots may already have a complete target.
        }
        // polymer_glinit clears depth on entry. GL respects the parent write mask.
        glGetBooleanv(GL_DEPTH_WRITEMASK, &linkedWallDepthWrite);
        glDepthMask(GL_TRUE);
        linkedWallIdle[i] = 0;
        linkedWallIds[i] = wallId;
        linkedRoomSeeds = seed;
        linkedRoomSeedCount = 1;
        return true;
    }
    return false;
}
#endif
void polymer_linkedViewEnd()
{
    if (linkedRoomCapture < 0) return;
    glFlush();
    polymer_restoreLinkedParent();
    linkedRoomTargets[linkedRoomCapture].ready = true;
    linkedRoomCapture = -1;
    linkedRoomSeeds = nullptr;
    linkedRoomSeedCount = 0;
}

static LinkedRoomTarget const *polymer_linkedSurfaceTarget(int sectorIndex, bool floor)
{
    auto const surface = linkedRoomSurfaces[sectorIndex][floor ? 0 : 1];
    if (linkedRoomCapture >= 0 || !surface.target) return nullptr;
    auto const &target = linkedRoomTargets[surface.target - 1];
    return target.ready ? &target : nullptr;
}

static bool polymer_opaqueLinkedSurface(int sectorIndex, bool floor)
{
    return linkedRoomSurfaces[sectorIndex][floor ? 0 : 1].opaque &&
           polymer_linkedSurfaceTarget(sectorIndex, floor) != nullptr;
}
static LinkedRoomTarget const *polymer_linkedTextureTarget(GLuint texture)
{
    if (linkedRoomCapture < 0)
        for (auto const &target : linkedRoomTargets)
            if (target.ready && texture == target.texture.color)
                return &target;
    return nullptr;
}

#endif

// CONTROL
#ifdef __ANDROID__
static void polymer_freeLinkedTarget(LinkedRoomTarget &target, bool idle)
{
    // GL can immediately recycle a deleted texture name. Drop only matching
    // Android 2D bindings while the renderer remains live.
    if (idle)
        for (auto &state : gl.state)
        {
            auto const id = GLuint(inthash_find(&state, GL_TEXTURE_2D));
            if (id && (id == target.texture.color || id == target.texture.z))
                inthash_add(&state, GL_TEXTURE_2D, -1, 1);
        }
    if (target.texture.color) glDeleteTextures(1, &target.texture.color);
    if (target.texture.z) glDeleteTextures(1, &target.texture.z);
    if (target.texture.fbo) glDeleteFramebuffersEXT(1, &target.texture.fbo);
    if (target.depthBuffer && glDeleteRenderbuffersEXT) glDeleteRenderbuffersEXT(1, &target.depthBuffer);
    target = {};
}

#endif

GLfloat         spritemodelview[16];
GLfloat         mdspritespace[4][4];
GLfloat         rootmodelviewmatrix[16];
GLfloat         *curmodelviewmatrix;
GLfloat         rootskymodelviewmatrix[16];
GLfloat         *curskymodelviewmatrix;

static int16_t  sectorqueue[MAXSECTORS];
static GLuint   queryid[MAXWALLS];
static uint8_t  drawingstate[bitmap_size(MAXSECTORS)];

int16_t         *cursectormasks;
int16_t         *cursectormaskcount;

float           horizang;
fix16_t         viewangle;

int32_t         depth;
_prmirror       mirrors[10];
#ifdef __ANDROID__
// One workspace per active mirror pass; its mask list survives until the
// matching drawmasks call. Avoid heap allocations for every rendered frame.
static int16_t androidSectorMasks[ARRAY_SIZE(mirrors) + 1][MAXSECTORS];
static int16_t androidSectorMaskCounts[ARRAY_SIZE(mirrors) + 1];
#endif

TESStesselator*  prtess;

#ifdef __ANDROID__
#if defined(EDUKE_ANDROID_VOIDSW) && DIAGNOSTICS
static SWSkyTraceGate swSkyTraceGate[3];
static SWSkyRoute swSkyFallbackRoute=SWSkyRoute::Planner;
#endif

// Extend the existing ART sky selection with the matching sector's panning.
static inline void androidSelectArtSky(int16_t picnum, uint8_t pal, int8_t shade,
                                      uint8_t xpanning, uint8_t ypanning)
{
    polymer_getsky(picnum, pal, shade);
    androidSkyXPanning = xpanning;
    androidSkyYPanning = ypanning;
}
#endif

_pranimatespritesinfo asi;

int32_t         polymersearching;

int32_t         culledface;

// EXTERNAL FUNCTIONS
#if defined(__ANDROID__) && DIAGNOSTICS
static struct
{
    unsigned generation, candidates, sectors;
    bool pass, sampler, counting;
} mirrorProbe;
#ifdef EDUKE_ANDROID_VOIDSW
static struct { bool label, closed, full, target, fallback; } swMirrorTrace;
#endif
static struct
{
    _prplane const *plane;
    GLint x, y;
} mirrorBaseProbe;
#endif

int32_t             polymer_init(void)
{
    int32_t         i, j, t = AndroidProbeEnabled() ? timerGetTicks() : 0;

    if (pr_verbosity >= 1) VLOG_F(LOG_PR, "Initializing Polymer subsystem...");

#ifdef __ANDROID__
    if (AndroidProbeEnabled()) LOG_F(INFO, "Polymer capabilities: NPOT=%d depth-texture=%d shadows=%d FBO=%d rectangle-texture=%d multitexture=%d occlusion-query=%d GLSL=%d.",
          glinfo.texnpot, glinfo.depthtex, glinfo.shadow, glinfo.fbos, glinfo.rect,
          glinfo.multitex, glinfo.occlusionqueries, glinfo.glsl);
#endif

#ifdef __ANDROID__
    // Occlusion queries only reduce overdraw. Shadow comparison and 3D LUTs
    // are optional effects, rather than prerequisites for Polymer lighting.
    androidShadowTargets = 0;
    pr_highpalookups = 0;
    pr_buckets = 0; // persistent buffer storage is unavailable in GLES2
    if (AndroidProbeEnabled()) LOG_F(INFO, "Polymer Android: normalized 2D palette/mirror textures, CPU portal visibility, 3D LUTs disabled.");
    if (!glinfo.texnpot || !glinfo.depthtex || !glinfo.fbos || !glinfo.multitex || !glinfo.glsl)
#else
    if (!glinfo.texnpot ||
        !glinfo.depthtex ||
        !glinfo.shadow ||
        !glinfo.fbos ||
        !glinfo.rect ||
        !glinfo.multitex ||
        !glinfo.occlusionqueries ||
        !glinfo.glsl)
#endif
    {
        VLOG_F(LOG_PR, "Your video card driver/combo doesn't support the necessary features!");
        VLOG_F(LOG_PR, "Disabling Polymer...");
#ifdef __ANDROID__
        LOG_F(ERROR, "Polymer initialization rejected: one or more required GL features are unavailable (see capabilities above).");
#endif
        return 0;
    }

    buildgl_resetStateAccounting();
    // clean up existing stuff since it will be initialized again if we're re-entering here
    polymer_uninit();
#if defined(__ANDROID__) && DIAGNOSTICS
    mirrorProbe = {mirrorProbe.generation + 1, 0, 0, false, false, false};
#endif

    Bmemset(&prsectors[0], 0, sizeof(prsectors));
    Bmemset(&prwalls[0], 0, sizeof(prwalls));

    prtess = tessNewTess(nullptr);

    if (prtess == 0)
    {
        VLOG_F(LOG_PR, "Tessellation object initialization failed!");
        return 0;
    }

    polymer_loadboard();

    polymer_initartsky();
    skyboxdatavbo = 0;

    i = 0;
    while (i < nextmodelid)
    {
        if (models[i])
        {
            md3model_t* m;

            m = (md3model_t*)models[i];
            m->indices = NULL;
        }
        i++;
    }

    overridematerial = 0xFFFFFFFF;

    polymersearching = FALSE;

    inthash_init(&prprogramtable);

#ifdef __ANDROID__
    polymer_initrendertargets(clamp(pr_shadowcount, 0, 2) + 1);
    if (AndroidProbeEnabled()) LOG_F(INFO, "Polymer Android: %d shadow maps available (enabled=%d).", androidShadowTargets, pr_shadows);
#else
    polymer_initrendertargets((pr_shadows ? pr_shadowcount : 0) + 1);
#endif

    // Prime highpalookup maps
    i = 0;
    while (pr_highpalookups && i < MAXBASEPALS)
    {
        if (prhighpalookups[i] == nullptr)
        {
            i++;
            continue;
        }
        j = 0;
        while (j < MAXPALOOKUPS)
        {
            if (prhighpalookups[i][j].data == nullptr)
            {
                j++;
                continue;
            }

            glGenTextures(1, &prhighpalookups[i][j].map);
            buildgl_bindTexture(GL_TEXTURE_3D, prhighpalookups[i][j].map);
            glTexImage3D(GL_TEXTURE_3D,                // target
                            0,                            // mip level
                            GL_RGBA,                      // internalFormat
                            PR_HIGHPALOOKUP_DIM,          // width
                            PR_HIGHPALOOKUP_DIM,          // height
                            PR_HIGHPALOOKUP_DIM,          // depth
                            0,                            // border
                            GL_BGRA,                      // upload format
                            GL_UNSIGNED_BYTE,             // upload component type
                            prhighpalookups[i][j].data);     // data pointer
            glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_BASE_LEVEL, 0);
            glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
            buildgl_bindTexture(GL_TEXTURE_3D, 0);
            j++;
        }
        i++;
    }

    buildgl_resetSamplerObjects();
    polymost_initdrawpoly();

#ifdef __ANDROID__
    // Compile common world/light variants on the loading screen, before the
    // player can hold movement while a new shader blocks the render thread.
    constexpr int baseProgram = (1 << PR_BIT_HEADER) | (1 << PR_BIT_FOOTER)
        | (1 << PR_BIT_DIFFUSE_MAP) | (1 << PR_BIT_DIFFUSE_MAP2)
        | (1 << PR_BIT_DIFFUSE_MODULATION);
    polymer_compileprogram(baseProgram); // menu RGBA glyphs
    polymer_compileprogram(baseProgram | (1 << PR_BIT_GLOW_MAP));
    polymer_compileprogram(baseProgram | (1 << PR_BIT_FOG) | (1 << PR_BIT_GLOW_MAP));
    polymer_compileprogram(baseProgram | (1 << PR_BIT_FOG));
    polymer_compileprogram(baseProgram | (1 << PR_BIT_POINT_LIGHT));
    polymer_compileprogram(baseProgram | (1 << PR_BIT_POINT_LIGHT) | (1 << PR_BIT_ANIM_INTERPOLATION));
    constexpr int artProgram = (1 << PR_BIT_HEADER) | (1 << PR_BIT_FOOTER)
        | (1 << PR_BIT_ART_MAP) | (1 << PR_BIT_DIFFUSE_MODULATION);
    polymer_compileprogram(artProgram);
    polymer_compileprogram(artProgram | (1 << PR_BIT_POINT_LIGHT));
    polymer_compileprogram(artProgram | (1 << PR_BIT_POINT_LIGHT) | (1 << PR_BIT_LIGHTING_PASS));
    polymer_compileprogram(artProgram | (1 << PR_BIT_MIRROR_MAP));
#endif

    if (AndroidProbeEnabled() && pr_verbosity >= 1) VLOG_F(LOG_PR, "Initialization complete in %d ms.", timerGetTicks()-t);

    return 1;
}

void                polymer_uninit(void)
{
    int32_t         i, j;

    if (prtess)
    {
        tessDeleteTess(prtess);
        prtess = NULL;
    }

#ifdef __ANDROID__
    polymer_linkedViewReset();
    for (auto &target : linkedRoomTargets)
    {
        polymer_freeLinkedTarget(target, false);
    }
#endif
    polymer_freeboard();
    polymer_initrendertargets(0);

    if (skyboxdatavbo) glDeleteBuffers(1, &skyboxdatavbo);
    if (prmapvbo) glDeleteBuffers(1, &prmapvbo);
    if (prindexringvbo) glDeleteBuffers(1, &prindexringvbo);

    i = 0;
    while (i < MAXBASEPALS)
    {
        if (prhighpalookups[i] == nullptr)
        {
            i++;
            continue;
        }

        j = 0;
        while (j < MAXPALOOKUPS)
        {
            if (prhighpalookups[i][j].map)
            {
                glDeleteTextures(1, &prhighpalookups[i][j].map);
                prhighpalookups[i][j].map = 0;
            }

            //if (prhighpalookups[i][j].data)
            //    DO_FREE_AND_NULL(prhighpalookups[i][j].data);

            j++;
        }

        //DO_FREE_AND_NULL(prhighpalookups[i]);
        i++;
    }

    i = 0;
    while (plpool)
    {
        _prplanelist*   next = plpool->n;

        Xfree(plpool);
        plpool = next;
        i++;
    }

    if (pr_verbosity >= 3)
        VLOG_F(LOG_PR, "freed %d planelists", i);

    inthash_free(&prprogramtable);

    for (auto &pr : prprogramptrs)
    {
        glDeleteProgram(pr->handle);
        DO_FREE_AND_NULL(pr);
    }

    if (pr_verbosity >= 2)
        VLOG_F(LOG_PR, "freed %" PRIiPTR " programs", prprogramptrs.size());

    prprogramptrs.clear();
}

static float polymer_verticalFov(int32_t ang)
{
    float fang = (float)ang * atanf(fviewingrange*(1.f/65536.f)) * (4.f/fPI);

    // use horizontal fov instead of vertical
    return atanf(tanf(fang * (fPI / 2048.f)) * float(windowxy2.y - windowxy1.y + 1) / float(windowxy2.x - windowxy1.x + 1) *
                      float(xdim) / float(ydim) * (3.f / 4.f)) * (2048.f / fPI);
}

static float polymer_projectionAspect()
{
    return pr_customaspect != 0.0f ? pr_customaspect :
           float(windowxy2.x-windowxy1.x+1) / float(windowxy2.y-windowxy1.y+1);
}

void                polymer_setaspect(int32_t ang)
{
    float const fang = polymer_verticalFov(ang);
    float const aspect = polymer_projectionAspect();

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
#ifdef __ANDROID__
    if (ang == pr_fov)
    {
        androidRayHeight = tanf(fang * (fPI/2048.f));
        androidRayWidth = androidRayHeight * aspect;
    }
#endif
    buildgl_setPerspective(fang * (360.f/2048.f), aspect, 0.01f, 100.0f);
}

void                polymer_glinit(void)
{
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClearStencil(0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    buildgl_setViewport(windowxy1.x, ydim-(windowxy2.y+1),windowxy2.x-windowxy1.x+1, windowxy2.y-windowxy1.y+1);

    buildgl_setEnabled(GL_DEPTH_TEST);
    buildgl_setDepthFunc(GL_LEQUAL);

    buildgl_setDisabled(GL_BLEND);
    buildgl_setDisabled(GL_ALPHA_TEST);

    if (pr_wireframe)
        glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
    else
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

    polymer_setaspect(pr_fov);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);

    glDisable(GL_FOG);

    culledface = GL_BACK;
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);

    buildgl_setEnabled(GL_CULL_FACE);
}

void                polymer_resetlights(void)
{
    int32_t         i;
    _prsector       *s;
    _prwall         *w;

    i = 0;
    while (i < numsectors)
    {
        s = prsectors[i];

        if (!s) {
            i++;
            continue;
        }

        polymer_resetplanelights(&s->floor);
        polymer_resetplanelights(&s->ceil);

        i++;
    }

    i = 0;
    while (i < numwalls)
    {
        w = prwalls[i];

        if (!w) {
            i++;
            continue;
        }

        polymer_resetplanelights(&w->wall);
        polymer_resetplanelights(&w->over);
        polymer_resetplanelights(&w->mask);

        i++;
    }

    i = 0;
    while (i < PR_MAXLIGHTS)
    {
        prlights[i].flags.active = 0;
        i++;
    }

    lightcount = 0;
#ifdef __ANDROID__
    androidLightOrderDirty = true;
#endif

    if (!engineLoadMHK(NULL))
        VLOG_F(LOG_PR, "Refreshed maphack data");
}

#ifdef __ANDROID__
void polymer_invalidateMirrorSector(int16_t sectnum)
{
    if ((unsigned)sectnum >= (unsigned)numsectors || !prsectors[sectnum])
        return;

    auto *const s = prsectors[sectnum];
    s->flags.invalidtex = 1;
    s->flags.uptodate = 0;
    for (int i = sector[sectnum].wallptr, end = i + sector[sectnum].wallnum; i < end; ++i)
    {
        int const ids[] = { i, wall[i].nextwall };
        for (int id : ids)
            if ((unsigned)id < (unsigned)numwalls && prwalls[id])
            {
                prwalls[id]->flags.invalidtex = 1;
                prwalls[id]->flags.uptodate = 0;
            }
    }
}
#endif

void                polymer_loadboard(void)
{
#ifdef __ANDROID__
#if defined(__ANDROID__) && DIAGNOSTICS
#ifdef EDUKE_ANDROID_VOIDSW
    mirrorProbe = {mirrorProbe.generation, 0, 0, false, false, false};
    swMirrorTrace = {};
    swCameraBoard = {};
#endif
    if (AndroidProbeEnabled()) androidLightTrace.newBoard();
#endif
    androidSkyShadeSet = false;
    androidHasCeilingSky = false;
    androidSkyXPanning = androidSkyYPanning = 0;
#if defined(EDUKE_ANDROID_VOIDSW) && DIAGNOSTICS
    for (auto &gate:swSkyTraceGate) gate=SWSkyTraceGate{};
#endif
#endif
    int32_t         i;

    polymer_freeboard();

#ifdef __ANDROID__
    // A cold level load can delete bound ART and palette textures without
    // the state reset done by a renderer switch. GL may recycle their names
    // immediately. Invalidate both upload and material fast paths before use.
    for (auto &state : gl.state)
        if (inthash_find(&state, GL_TEXTURE_2D) != -1)
            inthash_add(&state, GL_TEXTURE_2D, -1, 1);
#endif

    // in the big map buffer, sectors have floor and ceiling vertices for each wall first, then walls
    prwalldataoffset = numwalls * 2 * sizeof(_prvert);

    glGenBuffers(1, &prmapvbo);
    buildgl_bindBuffer(GL_ARRAY_BUFFER, prmapvbo);
    glBufferData(GL_ARRAY_BUFFER, prwalldataoffset + (numwalls * prwalldatasize), NULL, mapvbousage);
    buildgl_bindBuffer(GL_ARRAY_BUFFER, 0);

    glGenBuffers(1, &prindexringvbo);
    buildgl_bindBuffer(GL_ELEMENT_ARRAY_BUFFER, prindexringvbo);

    if (pr_buckets)
    {
        if (prindexring)
            glUnmapBuffer(GL_ELEMENT_ARRAY_BUFFER);
        glBufferStorage(GL_ELEMENT_ARRAY_BUFFER, prindexringsize * sizeof(GLuint), NULL, prindexringmapflags | GL_DYNAMIC_STORAGE_BIT);
        prindexring = (GLuint*)glMapBufferRange(GL_ELEMENT_ARRAY_BUFFER, 0, prindexringsize * sizeof(GLuint), prindexringmapflags);
    }

    buildgl_bindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);

    i = 0;
    while (i < numsectors)
    {
        polymer_initsector(i);
        polymer_updatesector(i);
        i++;
    }

    i = 0;
    while (i < numwalls)
    {
        polymer_initwall(i);
        polymer_updatewall(i);
        i++;
    }

    polymer_resetlights();

    if (pr_verbosity >= 1 && numsectors) VLOG_F(LOG_PR, "Board loaded.");
}

int32_t polymer_printtext256(int32_t xpos, int32_t ypos, int16_t col, int16_t backcol, const char *name, char fontsize)
{
    //POGOTODO: Polymer should implement this so it's no longer coupled with Polymost & reliant on the fixed-function pipeline
    buildgl_setEnabled(GL_TEXTURE_2D);
    int32_t returnVal = polymost_printtext256(xpos, ypos, col, backcol, name, fontsize);
    buildgl_setDisabled(GL_TEXTURE_2D);
    return returnVal;
}

void polymer_fillpolygon(int32_t npoints)
{
    //POGOTODO: Polymer should implement this so it's no longer coupled with Polymost & reliant on the fixed-function pipeline
    buildgl_setEnabled(GL_TEXTURE_2D);
    polymost_fillpolygon(npoints);
    buildgl_setDisabled(GL_TEXTURE_2D);
}

// The parallaxed ART sky angle divisor corresponding to a horizfrac of 32768.
#define DEFAULT_ARTSKY_ANGDIV 4.3027f

void polymer_drawrooms(int32_t daposx, int32_t daposy, int32_t daposz, fix16_t daang, fix16_t dahoriz, int16_t dacursectnum)
{
    int16_t         cursectnum;
    int32_t         i, cursectflorz=0, cursectceilz=0;
    float           skyhoriz, ang, tiltang;
    float           pos[3];
    pthtyp*         pth;

    if (videoGetRenderMode() == REND_CLASSIC) return;

    videoBeginDrawing();

    // TODO: support for screen resizing
    // frameoffset = frameplace + windowxy1.y*bytesperline + windowxy1.x;

    if (pr_verbosity >= 3) VLOG_F(LOG_PR, "Drawing rooms...");

    // fogcalc_old needs this
    gvisibility = ((float)globalvisibility)*FOGSCALE;

    ang = fix16_to_float(daang) * (360.f/2048.f);
    horizang = -(float)atan2f(fix16_to_float(dahoriz) - 100.f, 128.f) * (180.f * (float)M_1_PI);
    tiltang = (gtang * 90.0f);

    pos[0] = (float)daposy;
    pos[1] = -(float)(daposz) * (1.f/16.f);
    pos[2] = -(float)daposx;

    polymer_updatelights();
#if defined(__ANDROID__) && DIAGNOSTICS
    if (AndroidProbeEnabled()) androidLightTrace.begin(timerGetTicks());
    else if (androidLightTrace.havePrevious || androidLightTrace.collecting)
    {
        androidLightTrace.havePrevious = androidLightTrace.collecting = false;
        for (auto &count : androidLightTrace.rejects) count = 0;
    }
#endif
#ifdef __ANDROID__
    androidLightOrderDirty = true;
#endif

//     polymer_resetlights();
//     if (pr_lighting)
//         polymer_applylights();

    depth = 0;

#ifdef __ANDROID__
    androidRayPitch = horizang * (fPI/180.f);
    androidRayRoll = tiltang * (fPI/180.f);
    androidShadowSprite = -1;
    if ((unsigned)androidViewSprite < MAXSPRITES)
    {
        auto const &body = sprite[androidViewSprite];
        if (body.statnum < MAXSTATUS && body.sectnum >= 0 && body.xrepeat && body.yrepeat &&
            klabs(body.x-daposx) < 128 && klabs(body.y-daposy) < 128)
            androidShadowSprite = androidViewSprite;
    }
#endif
    if (pr_shadows && lightcount && (pr_shadowcount > 0))
        polymer_prepareshadows();

#ifdef __ANDROID__
    // The sky in the main view follows the player sector when it has a
    // parallax ceiling. Continue using the last visible sky indoors.
    if ((unsigned)dacursectnum < (unsigned)numsectors)
    {
        auto const &skySector = sector[dacursectnum];
        if ((skySector.ceilingstat & 1) && !polymer_opaqueLinkedSurface(dacursectnum,false))
        {
            androidSelectArtSky(skySector.ceilingpicnum, skySector.ceilingpal, skySector.ceilingshade,
                                skySector.ceilingxpanning, skySector.ceilingypanning);
            androidHasCeilingSky = true;
        }
        else if (!androidHasCeilingSky && (skySector.floorstat & 1) && !polymer_opaqueLinkedSurface(dacursectnum,true))
            androidSelectArtSky(skySector.floorpicnum, skySector.floorpal, skySector.floorshade,
                                skySector.floorxpanning, skySector.floorypanning);
    }
#endif

#ifdef __ANDROID__
    // polymer_glinit resets the perspective for every drawrooms call.
    // Apply after shadow maps, before sky, world, portals and masked geometry.
    static int lastShear = -1;
    if (AndroidProbeEnabled() && lastShear != !!r_yshearing)
    {
        lastShear = !!r_yshearing;
        LOG_F(INFO, "Android Polymer Y-shearing=%d", lastShear);
    }
    if (r_yshearing)
    {
        GLfloat shear[16];
        androidPolymerShear(fix16_to_float(dahoriz), tiltang * (fPI / 180.f), shear);
        glMatrixMode(GL_PROJECTION);
        glMultMatrixf(shear);
        glMatrixMode(GL_MODELVIEW);
        horizang = 0.f;
    }
#endif

    // hack for parallax skies
    skyhoriz = horizang;
    if (skyhoriz < -180.0f)
        skyhoriz += 360.0f;

#ifdef EXHUMED_CLASSIC_ART_SKY
    pth = nullptr;
#else
    drawingskybox = 1;
    pth = texcache_fetch(cursky, 0, 0, DAMETH_NOMASK);
    drawingskybox = 0;
#endif

    // if it's not a skybox, make the sky parallax
    // DEFAULT_ARTSKY_ANGDIV is computed from eyeballed values
    // need to recompute it if we ever change the max horiz amplitude
    if (!pth || !(pth->flags & PTH_SKYBOX))
        skyhoriz *= curskyangmul;

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    glRotatef(tiltang, 0.0f, 0.0f, -1.0f);
    glRotatef(skyhoriz, 1.0f, 0.0f, 0.0f);
    glRotatef(ang, 0.0f, 1.0f, 0.0f);

    glScalef(1.0f / 1000.0f, 1.0f / 1000.0f, 1.0f / 1000.0f);
    glTranslatef(-pos[0], -pos[1], -pos[2]);

    glGetFloatv(GL_MODELVIEW_MATRIX, rootskymodelviewmatrix);

    curskymodelviewmatrix = rootskymodelviewmatrix;

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    glRotatef(tiltang, 0.0f, 0.0f, -1.0f);
    glRotatef(horizang, 1.0f, 0.0f, 0.0f);
    glRotatef(ang, 0.0f, 1.0f, 0.0f);

    glScalef(1.0f / 1000.0f, 1.0f / 1000.0f, 1.0f / 1000.0f);
    glTranslatef(-pos[0], -pos[1], -pos[2]);

    glGetFloatv(GL_MODELVIEW_MATRIX, rootmodelviewmatrix);

    cursectnum = dacursectnum;
#ifdef __ANDROID__
    if (!linkedRoomSeeds)
#endif
        updatesector(daposx, daposy, &cursectnum);

    if (cursectnum >= 0 && cursectnum < numsectors)
        dacursectnum = cursectnum;
    else if (pr_verbosity>=2)
        VLOG_F(LOG_PR, "got sector %d after update!", cursectnum);

    // unflag all sectors
    i = numsectors-1;
    while (i >= 0)
    {
        prsectors[i]->flags.uptodate = 0;
        prsectors[i]->wallsproffset = 0.0f;
        prsectors[i]->floorsproffset = 0.0f;
        i--;
    }
    i = numwalls-1;
    while (i >= 0)
    {
        prwalls[i]->flags.uptodate = 0;
        i--;
    }

    if (searchit == 2 && !polymersearching)
    {
        globaloldoverridematerial = overridematerial;
        overridematerial = (1 << PR_BIT_DIFFUSE_MODULATION);
        overridematerial |= (1 << PR_BIT_DIFFUSE_MAP2);
        polymersearching = TRUE;
    }
    if (!searchit && polymersearching) {
        overridematerial = globaloldoverridematerial;
        polymersearching = FALSE;
    }

    if (dacursectnum > -1 && dacursectnum < numsectors)
        getzsofslope(dacursectnum, daposx, daposy, &cursectceilz, &cursectflorz);

    // external view (editor)
    if ((dacursectnum < 0) || (dacursectnum >= numsectors) ||
            (
#ifdef __ANDROID__
             !linkedRoomSeeds &&
#endif
             (daposz > cursectflorz || daposz < cursectceilz)))
    {
        prcanbucket = 1;

        if (!editstatus && pr_verbosity>=1)
        {
            if ((unsigned)dacursectnum < (unsigned)numsectors)
                VLOG_F(LOG_PR, "EXT sec=%d  z=%d (%d, %d)", dacursectnum, daposz, cursectflorz, cursectceilz);
            else
                VLOG_F(LOG_PR, "EXT sec=%d  z=%d", dacursectnum, daposz);
        }

        curmodelviewmatrix = rootmodelviewmatrix;
        i = numsectors-1;
        while (i >= 0)
        {
            polymer_updatesector(i);
            polymer_drawsector(i, FALSE);
            polymer_scansprites(i, tsprite, &spritesortcnt);
            i--;
        }

        i = numwalls-1;
        while (i >= 0)
        {
            polymer_updatewall(i);
            polymer_drawwall(wallsect[i], i);
            i--;
        }

        polymer_emptybuckets();

        viewangle = daang;
        videoEndDrawing();
        return;
    }

    // GO!
    polymer_displayrooms(dacursectnum);

    curmodelviewmatrix = rootmodelviewmatrix;

    // build globals used by rotatesprite
    viewangle = daang;
    set_globalang(daang);

    // polymost globals used by polymost_dorotatesprite
    gcosang = fcosglobalang*(1./262144.f);
    gsinang = fsinglobalang*(1./262144.f);
    gcosang2 = gcosang*fviewingrange*(1./65536.f);
    gsinang2 = gsinang*fviewingrange*(1./65536.f);

    if (pr_verbosity >= 3) VLOG_F(LOG_PR, "Rooms drawn.");
    videoEndDrawing();
}

void                polymer_drawmasks(void)
{
#ifdef __ANDROID__
    AndroidPolymerMaterialBatch materialBatch;
#endif
    buildgl_setEnabled(GL_ALPHA_TEST);
    buildgl_setEnabled(GL_BLEND);
//     buildgl_setEnabled(GL_POLYGON_OFFSET_FILL);

//     while (--spritesortcnt)
//     {
//         tspriteptr[spritesortcnt] = &tsprite[spritesortcnt];
//         polymer_drawsprite(spritesortcnt);
//     }

    buildgl_setEnabled(GL_CULL_FACE);

    if (cursectormaskcount) {
        // We (kind of) queue sector masks near to far, so drawing them in reverse
        // order is the sane approach here. Of course impossible cases will arise.
        while (*cursectormaskcount) {
            polymer_drawsector(cursectormasks[--(*cursectormaskcount)], TRUE);
        }

        // This should _always_ be called after a corresponding pr_displayrooms()
        // unless we're in "external view" mode, which was checked above.
        // Both the top-level game drawrooms and the recursive internal passes
        // should be accounted for here. If these free cause corruption, there's
        // an accounting bug somewhere.
#ifdef __ANDROID__
        cursectormaskcount = nullptr;
        cursectormasks = nullptr;
#else
        DO_FREE_AND_NULL(cursectormaskcount);
        DO_FREE_AND_NULL(cursectormasks);
#endif
    }

    buildgl_setDisabled(GL_CULL_FACE);

//     buildgl_setDisabled(GL_POLYGON_OFFSET_FILL);
    buildgl_setDisabled(GL_BLEND);
    buildgl_setDisabled(GL_ALPHA_TEST);

    //polymost_resetVertexPointers(1);
}


void                polymer_editorpick(void)
{
    GLubyte         picked[3];
    int16_t         num;

    glReadPixels(searchx, ydim - searchy, 1, 1, GL_RGB, GL_UNSIGNED_BYTE, picked);

    num = B_UNBUF16(&picked[1]);

    searchstat = picked[0];

    switch (searchstat) {
    case 0: // wall
    case 5: // botomwall
    case 4: // 1-way/masked wall
        searchsector = wallsect[num];
        searchbottomwall = searchwall = num;
        searchisbottom = (searchstat==5);
        if (searchstat == 5) {
            searchstat = 0;
            if (wall[num].nextwall >= 0 && (wall[num].cstat & 2)) {
                searchbottomwall = wall[num].nextwall;
            }
        }
        break;
    case 1: // floor
    case 2: // ceiling
        searchsector = num;

        // Apologies to Plagman for littering here, but this feature is quite essential
        {
            GLfloat model[16];
            glGetFloatv(GL_MODELVIEW_MATRIX, model);
            GLfloat proj[16];
            glGetFloatv(GL_PROJECTION_MATRIX, proj);
            GLint view[4];
            glGetIntegerv(GL_VIEWPORT, view);

            GLfloat bestwdistsq = (GLfloat)3.4e38, wdistsq;
            GLfloat w1[2], w2[2], w21[2], pw1[2], pw2[2];
            walltype *wal = &wall[sector[searchsector].wallptr];

            GLfloat dadepth;
            glReadPixels(searchx, ydim-searchy, 1,1, GL_DEPTH_COMPONENT, GL_FLOAT, &dadepth);
            GLfloat x,y,z;
            buildgl_unprojectMatrixToViewport({ fsearchx, fydim-fsearchy, dadepth},  model, proj, view,  &x, &y, &z);
            GLfloat scrx,scry,scrz;
            buildgl_unprojectMatrixToViewport({ fsearchx, fydim-fsearchy, 0.0},  model, proj, view,  &scrx, &scry, &scrz);

            GLfloat scr[3]    = { scrx, scry, scrz };
            GLfloat scrv[3]   = { x-scrx, y-scry, z-scrz };
            GLfloat scrvxz[2] = { x-scrx, z-scrz };

            if (prsectors[searchsector]==NULL)
            {
                //OSD_Printf("polymer_editorpick: prsectors[searchsector]==NULL !!!");
                searchwall = sector[num].wallptr;
            }
            else
            {
                auto pl = (searchstat==1) ? prsectors[searchsector]->ceil.plane:prsectors[searchsector]->floor.plane;

                if (pl == NULL)
                {
                    searchwall = sector[num].wallptr;
                    return;
                }

                GLfloat t = dot3f(pl,scrv);
                GLfloat svcoeff = -(dot3f(pl,scr)+pl[3])/t;

                // point on plane (x and z)
                GLfloat p[2] = { scrx + svcoeff*scrv[0], scrz + svcoeff*scrv[2] };
                int16_t bestk=0;
                GLfloat w1d, w2d;

                for (int k=0; k<sector[searchsector].wallnum; k++)
                {
                    w1[1] = -(float)wal[k].x;
                    w1[0] = (float)wal[k].y;
                    w2[1] = -(float)wall[wal[k].point2].x;
                    w2[0] = (float)wall[wal[k].point2].y;

                    GLfloat scrvxznorm = Bsqrtf(dot2f(scrvxz,scrvxz));
                    GLfloat scrvxzn[2] = { scrvxz[1]/scrvxznorm,
                                          -scrvxz[0]/scrvxznorm };
                    relvec2f(p,w1, pw1);
                    relvec2f(p,w2, pw2);
                    relvec2f(w2,w1, w21);

                    w1d = dot2f(scrvxzn,pw1);
                    w2d = dot2f(scrvxzn,pw2);
                    w2d = -w2d;
                    if (w1d <= 0 || w2d <= 0)
                        continue;

                    GLfloat scrpxz[2];
                    GLfloat ptonline[2] = { w2[0]+(w2d/(w1d+w2d))*w21[0],
                                            w2[1]+(w2d/(w1d+w2d))*w21[1] };
                    relvec2f(p,ptonline, scrpxz);
                    if (dot2f(scrvxz,scrpxz)<0)
                        continue;

                    wdistsq = dot2f(scrpxz,scrpxz);
                    if (wdistsq < bestwdistsq)
                    {
                        bestk = k;
                        bestwdistsq = wdistsq;
                    }
                }

                searchwall = sector[searchsector].wallptr + bestk;
            }
        }
        // :P

//        searchwall = sector[num].wallptr;
        break;
    case 3:
        // sprite
        searchsector = sprite[num].sectnum;
        searchwall = num;
        break;
    }

    searchit = 0;
}

void                polymer_inb4rotatesprite(int16_t tilenum, char pal, int8_t shade, int32_t method)
{
    _prmaterial     rotatespritematerial;

    polymer_getbuildmaterial(&rotatespritematerial, tilenum, pal, shade, 0, method);
    rotatespritematerialbits = polymer_bindmaterial(&rotatespritematerial, NULL, 0);
    buildgl_bindSamplerObject(0, PTH_CLAMPED | ((rotatespritematerialbits & (1 << PR_BIT_ART_MAP)) ? PTH_INDEXED : PTH_HIGHTILE));
#ifdef __ANDROID__
    if(polymost_prepareHudClientArrays()) return;
#endif
    buildgl_bindBuffer(GL_ARRAY_BUFFER, drawpolyVertsID);

    glVertexPointer(3, GL_FLOAT, 5*sizeof(float), 0);
    glTexCoordPointer(2, GL_FLOAT, 5*sizeof(float), (GLvoid*) (3*sizeof(float)));
}

void                polymer_postrotatesprite(void)
{
    polymer_unbindmaterial(rotatespritematerialbits);
#ifdef __ANDROID__
    if (!polymer_textbatch_depth)
#endif
        buildgl_bindBuffer(GL_ARRAY_BUFFER, 0);
}

static void         polymer_setupdiffusemodulation(_prplane *plane, GLubyte modulation, const GLubyte *data)
{
    plane->material.diffusemodulation[0] = modulation;
    plane->material.diffusemodulation[1] = ((GLubyte const *) data)[0];
    plane->material.diffusemodulation[2] = ((GLubyte const *) data)[1];
    plane->material.diffusemodulation[3] = 0xFF;
}

static void         polymer_drawsearchplane(_prplane *plane, GLubyte *oldcolor, GLubyte modulation, GLubyte const *data)
{
    Bmemcpy(oldcolor, plane->material.diffusemodulation, sizeof(GLubyte) * 4);

    polymer_setupdiffusemodulation(plane, modulation, data);

    polymer_drawplane(plane);

    Bmemcpy(plane->material.diffusemodulation, oldcolor, sizeof(GLubyte) * 4);
}

void                polymer_drawmaskwall(int32_t damaskwallcnt)
{
    GLubyte         oldcolor[4];

    if (pr_verbosity >= 3) VLOG_F(LOG_PR, "Masked wall %i", damaskwallcnt);

    int16_t const wallnum = maskwall[damaskwallcnt];

    auto sec = (usectorptr_t)&sector[wallsect[wallnum]];
    auto wal = &wall[wallnum];
    auto w   = prwalls[wallnum];
#if defined(__ANDROID__) && defined(EDUKE_ANDROID_VOIDSW) && DIAGNOSTICS
    if (!depth && searchit != 2)
        if (auto* t = swCameraTrace(wal->overpicnum)) t->wall = wallnum;
#endif

    buildgl_setEnabled(GL_CULL_FACE);

    if (searchit == 2) {
        polymer_drawsearchplane(&w->mask, oldcolor, 0x04, (GLubyte const *)&wallnum);
    } else {
        calc_and_apply_fog(fogshade(wal->shade, wal->pal), sec->visibility, get_floor_fogpal(sec));
#ifdef NEW_MAP_FORMAT
        uint8_t const blend = wal->blend;
#else
        uint8_t const blend = wallext[wallnum].blend;
#endif
        handle_blend(!!(wal->cstat & CSTAT_WALL_TRANSLUCENT), blend, !!(wal->cstat & CSTAT_WALL_TRANS_FLIP));
        polymer_drawplane(&w->mask);
    }

    buildgl_setDisabled(GL_CULL_FACE);
}

#if defined(__ANDROID__) && defined(EDUKE_ANDROID_VOIDSW)
__attribute__((visibility("hidden"))) bool SW_DrawPolymerLegacyVoxel(tspriteptr_t, int artTile);
#endif

#if defined(__ANDROID__) && !defined(NBLOOD_ANDROID_RENDER)
// Select the same palette-dependent model that polymer_drawmdsprite will use.
// The transient sprite palette still controls eligibility, as in Polymost.
static mdmodel_t *polymer_spriteDefModel(tspriteptr_t tspr)
{
    if (!usemodels || !mdinited || !models || nextmodelid <= 0 ||
        unsigned(tspr->picnum) >= MAXTILES || unsigned(tspr->owner) >= MAXSPRITES+MAXUNIQHUDID ||
        (tspr->clipdist & TSPR_FLAGS_SLAB) || (spriteext[tspr->owner].flags & SPREXT_NOTMD))
        return nullptr;

    auto const validMapping = [](int tile) -> mdmodel_t *
    {
        if (unsigned(tile) >= MAXTILES+EXTRATILES)
            return nullptr;
        auto const &mapping = tile2model[tile];
        if (unsigned(mapping.modelid) >= unsigned(nextmodelid) || mapping.framenum < 0)
            return nullptr;
        auto *const model = models[mapping.modelid];
        return model != (mdmodel_t *)-1 ? model : nullptr;
    };

    if (!validMapping(Ptile2tile(tspr->picnum, tspr->pal)))
        return nullptr;

    int const modelPal = (tspr->owner >= MAXSPRITES) ? tspr->pal : sprite[tspr->owner].pal;
    return validMapping(Ptile2tile(tspr->picnum, modelPal));
}
#endif

void                polymer_drawsprite(int32_t snum)
{
    int32_t         i, j, cs;
    _prsprite       *s;

    auto const tspr = tspriteptr[snum];
    usectorptr_t sec;

    if (pr_verbosity >= 3) VLOG_F(LOG_PR, "Sprite %i", snum);

#if defined(__ANDROID__) && defined(EDUKE_ANDROID_VOIDSW) && DIAGNOSTICS
    auto* cameraTrace = !depth ? swCameraTrace(tspr->picnum) : nullptr;
    if (cameraTrace)
    {
        ++cameraTrace->entered;
        cameraTrace->owner = tspr->owner;
        cameraTrace->route = "early-reject";
    }
#endif
    if (bad_tspr(tspr))
        return;

    auto const tsprflags = tspr->clipdist;

    if ((tsprflags & TSPR_FLAGS_NO_SHADOW) && (depth && !mirrors[depth-1].plane))
        return;

    if ((tsprflags & TSPR_FLAGS_INVISIBLE_WITH_SHADOW) && (!depth || mirrors[depth-1].plane))
        return;

    int const spritenum = tspr->owner;
    if ((unsigned)spritenum >= MAXSPRITES+MAXUNIQHUDID || (unsigned)tspr->sectnum >= (unsigned)numsectors) return;

#if defined(__ANDROID__) && defined(EDUKE_ANDROID_VOIDSW)
    int const artTile = tspr->picnum;
#endif
#if defined(__ANDROID__) && !defined(NBLOOD_ANDROID_RENDER)
    // Explicit SLAB picnum is already a voxel ID, never an animated ART tile.
    if (!(tsprflags & TSPR_FLAGS_SLAB))
#endif
    tileUpdatePicnum(&tspr->picnum, (unsigned)spritenum < MAXSPRITES ? spritenum+32768 : 0);
#if defined(__ANDROID__) && defined(EDUKE_ANDROID_VOIDSW) && DIAGNOSTICS
    if (cameraTrace) cameraTrace->route = unsigned(tspr->picnum) - 3830u < 8 ? "model-or-empty" : "remap";
#endif

    sec = (usectorptr_t)&sector[tspr->sectnum];
    calc_and_apply_fog(fogshade(tspr->shade, tspr->pal), sec->visibility, get_floor_fogpal((usectorptr_t)&sector[tspr->sectnum]));
    handle_blend(!!(tspr->cstat & CSTAT_SPRITE_TRANSLUCENT), tspr->blend, !!(tspr->cstat & CSTAT_SPRITE_TRANSLUCENT_INVERT));

#if defined(__ANDROID__) && !defined(NBLOOD_ANDROID_RENDER)
    if (unsigned(tspr->picnum) >= MAXTILES)
        return;

    auto *const model = polymer_spriteDefModel(tspr);
    bool const defVoxel = model && model->mdnum == 1;
    if (defVoxel)
    {
        // A DEF-model ID is not a voxflags index. Use the unmapped sentinel
        // even when a different legacy or modern voxel occupies the same tile.
        if ((!depth || mirrors[depth-1].plane) && polymer_voxdraw((voxmodel_t *)model, tspr, MAXVOXELS))
            return;
        // As in Polymost, a failed explicit DEF choice falls back to ART, not
        // an unrelated mapped voxel. This path follows usemodels, not usevoxels.
    }
    else
#else
    int32_t pTile = Ptile2tile(tspr->picnum,tspr->pal);
#endif

    if (usevoxels && !(spriteext[spritenum].flags & SPREXT_NOTMD)
        && (!depth || mirrors[depth-1].plane))
    {
        int const voxelId = (tsprflags & TSPR_FLAGS_SLAB) ? tspr->picnum : tiletovox[tspr->picnum];
        if ((unsigned)voxelId < MAXVOXELS && polymer_voxdraw(voxmodels[voxelId], tspr, voxelId))
            return;
    }
#if defined(__ANDROID__) && !defined(NBLOOD_ANDROID_RENDER)
    if (tsprflags & TSPR_FLAGS_SLAB)
        return; // A voxel ID is not a valid ART fallback.
#endif
#if defined(__ANDROID__) && defined(EDUKE_ANDROID_VOIDSW)
    if (!defVoxel && (!depth || mirrors[depth-1].plane) && SW_DrawPolymerLegacyVoxel(tspr, artTile)) return;
#endif

#if defined(__ANDROID__) && !defined(NBLOOD_ANDROID_RENDER)
    // MD2 loading already converts to MD3. Do not cast a voxel (or an invalid
    // palette-dependent model selection) to an md3model_t.
    if (model && model->mdnum == 3)
#else
    if (usemodels && tile2model[pTile].modelid >= 0 &&
        tile2model[pTile].framenum >= 0 &&
        !(spriteext[spritenum].flags & SPREXT_NOTMD) &&
        models[tile2model[pTile].modelid]->mdnum != 1)
#endif
    {
#if defined(__ANDROID__) && DIAGNOSTICS
        static uint8_t reportedModels[bitmap_size(MAXTILES)];
        if (AndroidProbeEnabled() && (unsigned)tspr->picnum < MAXTILES && !bitmap_test(reportedModels, tspr->picnum))
        {
            bitmap_set(reportedModels, tspr->picnum);
#if !defined(NBLOOD_ANDROID_RENDER)
            int const modelPal = (tspr->owner >= MAXSPRITES) ? tspr->pal : sprite[tspr->owner].pal;
            int const pTile = Ptile2tile(tspr->picnum, modelPal);
#endif
            LOG_F(INFO, "Android model dispatch: Polymer tile=%d palette=%d model=%d",
                  tspr->picnum, tspr->pal, tile2model[pTile].modelid);
        }
#endif
        buildgl_setEnabled(GL_CULL_FACE);
        SWITCH_CULL_DIRECTION;
        polymer_drawmdsprite(tspr);
        SWITCH_CULL_DIRECTION;
        buildgl_setDisabled(GL_CULL_FACE);
        return;
    }

    cs = tspr->cstat;

    // I think messing with the tspr is safe at this point?
    // If not, change that to modify a temp position in updatesprite itself.
    // I don't think this flags are meant to change on the fly so it'd possibly
    // be safe to cache a plane that has them applied.
    if (spriteext[spritenum].flags & SPREXT_AWAY1)
    {
        tspr->x += sintable[(tspr->ang + 512) & 2047] >> 13;
        tspr->y += sintable[tspr->ang & 2047] >> 13;
    }
    else if (spriteext[spritenum].flags & SPREXT_AWAY2)
    {
        tspr->x -= sintable[(tspr->ang + 512) & 2047] >> 13;
        tspr->y -= sintable[tspr->ang & 2047] >> 13;
    }

    polymer_updatesprite(snum);

    Bassert(spritenum < MAXSPRITES+MAXUNIQHUDID);
    s = prsprites[spritenum];

    if (s == NULL)
        return;

    switch (cs & CSTAT_SPRITE_ALIGNMENT)
    {
    case CSTAT_SPRITE_ALIGNMENT_WALL:
    {
        prsectors[tspr->sectnum]->wallsproffset += 0.5f;
        if (!depth || mirrors[depth-1].plane)
        {
#ifdef __ANDROID__
            // A large depth bias pulls distant sprites in front of unrelated walls.
            glPolygonOffset(0.f, s->wallOrnament ? -1.f : 0.f);
#else
            int const distance = clamp(sepldist(globalposx-tspr->x, globalposy-tspr->y) >> 2, 1, 2048);
            glPolygonOffset(-1.f / distance, -64);
#endif
        }
        break;
    }
    case CSTAT_SPRITE_ALIGNMENT_FLOOR:
    case CSTAT_SPRITE_ALIGNMENT_SLOPE:
        prsectors[tspr->sectnum]->floorsproffset += 0.5f;
        if (!depth || mirrors[depth-1].plane)
#ifdef __ANDROID__
            // Avoid a slope-dependent pull through distant ceilings. Keep a
            // one-unit offset for decals on the sector's actual planes.
            {
                int const z = tspr->z;
                bool const onPlane = z == getceilzofslope(tspr->sectnum,tspr->x,tspr->y) ||
                                     z == getflorzofslope(tspr->sectnum,tspr->x,tspr->y);
                glPolygonOffset(0.f, onPlane ? -1.f : 0.f);
            }
#else
            glPolygonOffset(-(1.f/min(2048, sepdist(globalposx-tspr->x, globalposy-tspr->y, globalposz-tspr->z)>>5)), -64);
#endif
        break;
    }

#ifdef __ANDROID__
    if ((cs & CSTAT_SPRITE_ALIGNMENT) == CSTAT_SPRITE_ALIGNMENT_FACING)
    {
        polymer_androidlightorder();
        s->plane.lightcount = 0;
        if (!depth || mirrors[depth-1].plane)
            for (int n = 0; n < androidOrderedLightCount && s->plane.lightcount < PR_MAXPLANELIGHTS; ++n)
            {
                int const id = androidOrderedLights[n];
                if (sepdist(prlights[id].x-tspr->x, prlights[id].y-tspr->y, prlights[id].z-tspr->z) < prlights[id].range + 256
                    && polymer_planeinlight(s->plane, prlights[id]))
                    s->plane.lights[s->plane.lightcount++] = id;
            }
    }
#else
    if ((cs & CSTAT_SPRITE_ALIGNMENT) == CSTAT_SPRITE_ALIGNMENT_FACING)
    {
        int32_t curpriority = 0;

        s->plane.lightcount = 0;

        while ((curpriority < pr_maxlightpriority) && (!depth || mirrors[depth-1].plane))
        {
            i = j = 0;
            while (j < lightcount)
            {
                while (!prlights[i].flags.active)
                    i++;

                if (prlights[i].priority == curpriority
                    && sepdist(prlights[i].x-tspr->x, prlights[i].y-tspr->y, prlights[i].z-tspr->z) < (prlights[i].range + 256))
                {
                    if (polymer_planeinlight(s->plane, prlights[i]))
                        s->plane.lights[s->plane.lightcount++] = i;
                }

                i++;
                j++;
            }
            curpriority++;
        }
    }

#endif

    if (automapping == 1)
        bitmap_set(show2dsprite, spritenum);

    if ((tspr->cstat & 64) && (tspr->cstat & CSTAT_SPRITE_ALIGNMENT))
    {
        if ((tspr->cstat & CSTAT_SPRITE_ALIGNMENT_FLOOR) && (tspr->cstat & CSTAT_SPRITE_YFLIP))
            SWITCH_CULL_DIRECTION;
        buildgl_setEnabled(GL_CULL_FACE);
    }

    if ((!depth || mirrors[depth-1].plane) && !pr_ati_nodepthoffset)
        buildgl_setEnabled(GL_POLYGON_OFFSET_FILL);

#ifdef NBLOOD_ANDROID_RENDER
    bloodSpriteMaterial = &s->plane.material;
#endif
    polymer_drawplane(&s->plane);
#if defined(__ANDROID__) && defined(EDUKE_ANDROID_VOIDSW) && DIAGNOSTICS
    if (cameraTrace)
    {
        ++cameraTrace->planes;
        cameraTrace->route = pr_nullrender ? "null" : searchit == 2 ? "search" :
                             s->plane.vertcount != 4 ? "nonquad" : "unmatched";
        cameraTrace->art = s->plane.material.artmap;
        cameraTrace->diffuse = s->plane.material.diffusemap;
    }
#endif
#if defined(__ANDROID__) && defined(EDUKE_ANDROID_VOIDSW)
    // Feed the next JS_DrawMirrors call only from a submitted main-view screen.
    // Initially zero-sized screens project as a point until the first camera update.
    if (!depth && !pr_nullrender && searchit != 2 && s->plane.vertcount == 4 &&
        SW_PolymerCameraSprite(spritenum, tspr->picnum))
    {
        GLfloat projection[16], frustum[20];
        glGetFloatv(GL_PROJECTION_MATRIX, projection);
        polymer_extractfrustum(rootmodelviewmatrix, projection, frustum);
        bool const inside = polymer_planeinfrustum(s->plane, frustum);
#if DIAGNOSTICS
        if (auto* t = swCameraTrace(tspr->picnum))
        {
            t->route = inside ? "visible" : "outside";
            ++t->matched;
            t->visible += inside;
        }
#endif
        if (inside)
            bitmap_set(gotpic, tspr->picnum);
    }
#endif
#ifdef NBLOOD_ANDROID_RENDER
    bloodSpriteMaterial = nullptr;
#endif

    if ((!depth || mirrors[depth-1].plane) && !pr_ati_nodepthoffset)
        buildgl_setDisabled(GL_POLYGON_OFFSET_FILL);

    if ((tspr->cstat & 64) && (tspr->cstat & CSTAT_SPRITE_ALIGNMENT))
    {
        if ((tspr->cstat & CSTAT_SPRITE_ALIGNMENT_FLOOR) && (tspr->cstat & CSTAT_SPRITE_YFLIP))
            SWITCH_CULL_DIRECTION;
        buildgl_setDisabled(GL_CULL_FACE);
    }
}

void                polymer_setanimatesprites(animatespritesptr animatesprites, int32_t x, int32_t y, int32_t z, int32_t a, int32_t smoothratio)
{
    asi.animatesprites = animatesprites;
    asi.x = x;
    asi.y = y;
    asi.z = z;
    asi.a = a;
    asi.smoothratio = smoothratio;
}

int16_t             polymer_addlight(_prlight* light)
{
    int32_t         lighti;

    if (lightcount >= PR_MAXLIGHTS || light->priority > pr_maxlightpriority || !pr_lighting)
    {
#if defined(__ANDROID__) && DIAGNOSTICS
        if (AndroidProbeEnabled()) androidLightTrace.reject(!pr_lighting ? PolymerLightTrace::Off :
            lightcount >= PR_MAXLIGHTS ? PolymerLightTrace::Capacity : PolymerLightTrace::Priority);
#endif
        return -1;
    }

    if ((light->sector == -1) || (light->sector >= numsectors))
    {
#if defined(__ANDROID__) && DIAGNOSTICS
        if (AndroidProbeEnabled()) androidLightTrace.reject(PolymerLightTrace::Sector);
#endif
        return -1;
    }

    lighti = 0;
    while ((lighti < PR_MAXLIGHTS) && (prlights[lighti].flags.active))
        lighti++;

    if (lighti == PR_MAXLIGHTS)
    {
#if defined(__ANDROID__) && DIAGNOSTICS
        if (AndroidProbeEnabled()) androidLightTrace.reject(PolymerLightTrace::NoSlot);
#endif
        return -1;
    }
#if 0
    // Spot lights disabled on ATI cards because they cause crashes with
    // Catalyst 12.8 drivers.
    // See: http://forums.duke4.net/topic/5723-hrp-polymer-crash/
    if (pr_ati_fboworkaround && light->radius)
        return -1;
#endif
    Bmemcpy(&prlights[lighti], light, sizeof(_prlight));

    if (light->radius) {
        polymer_processspotlight(&prlights[lighti]);

        // get the texture handle for the lightmap
        if (light->tilenum > 0) {
            int16_t     picnum = light->tilenum;
            pthtyp*     pth;

            tileUpdatePicnum(&picnum, 0);

            if (!waloff[picnum])
                tileLoad(picnum);

            pth = NULL;
            pth = texcache_fetch(picnum, 0, 0, DAMETH_NOMASK);

            if (pth)
                light->lightmap = pth->glpic;
        }
    }

    prlights[lighti].flags.isinview = 0;
    prlights[lighti].flags.active = 1;

    prlights[lighti].flags.invalidate = 0;

    prlights[lighti].planecount = 0;
    prlights[lighti].planelist = NULL;

    if (polymer_culllight(lighti))
        prlights[lighti].flags.invalidate = 1;

    lightcount++;
#ifdef __ANDROID__
    androidLightOrderDirty = true;
#endif

    return lighti;
}

void                polymer_deletelight(int16_t lighti)
{
    if (!prlights[lighti].flags.active)
    {
#ifdef DEBUGGINGAIDS
        if (pr_verbosity >= 2)
            VLOG_F(LOG_PR, "Called polymer_deletelight on inactive light");
        // currently known cases: when reloading maphack lights (didn't set maphacklightcnt=0
        // but did loadmaphack()->delete_maphack_lights() after polymer_resetlights())
#endif
        return;
    }

    polymer_removelight(lighti);

    prlights[lighti].flags.active = 0;

    lightcount--;
#ifdef __ANDROID__
    androidLightOrderDirty = true;
#endif
}

void                polymer_invalidatelights(void)
{
    int32_t         i = PR_MAXLIGHTS-1;

    do
        prlights[i].flags.invalidate = prlights[i].flags.active;
    while (i--);
}

#ifdef __ANDROID__
void polymer_resetMenuDefaults(void)
{
    pr_playerShadow = 0;
    polymer_applyMenuSettings(PR_DEFAULT_LIGHTING, PR_DEFAULT_MAX_LIGHT_PASSES,
                              PR_DEFAULT_SHADOWS, PR_DEFAULT_SHADOW_COUNT, PR_DEFAULT_SHADOW_DETAIL);
}

void polymer_applyMenuSettings(int lighting, int passes, int shadows, int count, int detail)
{
    bool const resizeShadows = clamp(pr_shadowcount, 0, 2) != clamp(count, 0, 2)
        || clamp(pr_shadowdetail, 0, 2) != clamp(detail, 0, 2);

    pr_lighting = lighting;
    r_pr_maxlightpasses = pr_maxlightpasses = passes;
    pr_shadows = shadows;
    pr_shadowcount = count;
    pr_shadowdetail = detail;

    if (resizeShadows && prrts)
    {
        polymer_initrendertargets(0);
        androidShadowTargets = 0;
        polymer_initrendertargets(clamp(pr_shadowcount, 0, 2) + 1);
    }
    polymer_invalidatelights();
}
#endif

void                polymer_texinvalidate(void)
{
    int32_t         i;

    i = 0;

    while (i < MAXSPRITES+MAXUNIQHUDID) {
        polymer_invalidatesprite(i);
        i++;
    }

    i = numsectors - 1;

    if (!numsectors || !prsectors[i])
        return;

    do
        prsectors[i--]->flags.invalidtex = 1;
    while (i >= 0);

    i = numwalls - 1;
    do
        prwalls[i--]->flags.invalidtex = 1;
    while (i >= 0);
}

void polymer_definehighpalookup(uint8_t basepalnum, uint8_t palnum, char *data)
{
    if (prhighpalookups[basepalnum] == nullptr)
        prhighpalookups[basepalnum] = (_prhighpalookup *)Xcalloc(sizeof(_prhighpalookup), MAXPALOOKUPS);

    Bassert(prhighpalookups[basepalnum][palnum].data == nullptr);

    prhighpalookups[basepalnum][palnum].data = (char *)Xmalloc(PR_HIGHPALOOKUP_DATA_SIZE);

    Bmemcpy(prhighpalookups[basepalnum][palnum].data, data, PR_HIGHPALOOKUP_DATA_SIZE);
}

bool polymer_havehighpalookup(uint8_t basepalnum, uint8_t palnum)
{
    return prhighpalookups[basepalnum] != nullptr && prhighpalookups[basepalnum][palnum].data != nullptr;
}


// CORE
#ifdef __ANDROID__
// Conservative test: a ray can reach a sector only if its horizontal
// angle is covered by every portal on at least one path to that sector.
static uint64_t polymer_angleMask(int first, int width)
{
    if (width >= 63)
        return UINT64_MAX;
    uint64_t mask = 0;
    for (int i = 0; i <= width; ++i)
        mask |= uint64_t(1) << ((first + i) & 63);
    return mask;
}

static bool polymer_androidPortalAngles(int startSector, uint64_t (&visible)[MAXSECTORS])
{
#ifdef YAX_ENABLE
    if (numyaxbunches)
        return false;
#endif
    uint8_t queued[MAXSECTORS]{};
    int16_t queue[MAXSECTORS];
    int head = 0, tail = 1;
    queue[0] = startSector;
    queued[startSector] = 1;
    visible[startSector] = UINT64_MAX;
    int checksLeft = numwalls * 3;

    auto angleBin = [](int point) {
        float const x = float(wall[point].x) - globalposx;
        float const y = float(wall[point].y) - globalposy;
        return int(floorf(atan2f(y, x) * float(32.0 * M_1_PI))) & 63;
    };

    while (head != tail)
    {
        int const current = queue[head++ % MAXSECTORS];
        queued[current] = 0;
        int const end = sector[current].wallptr + sector[current].wallnum;
        for (int w = sector[current].wallptr; w < end; ++w)
        {
            if (--checksLeft < 0)
                return false;
            int const next = wall[w].nextsector;
            if ((unsigned)next >= (unsigned)numsectors || (wall[w].cstat & 32) ||
                visible[next] == UINT64_MAX)
                continue;
            int first = angleBin(w);
            int last = angleBin(wall[w].point2);
            int width = (last - first) & 63;
            if (width > 32)
            {
                first = last;
                width = 64 - width;
            }
            uint64_t angleMask = UINT64_MAX;
            if (width < 31 && wall[w].x != globalposx && wall[w].y != globalposy &&
                wall[wall[w].point2].x != globalposx && wall[wall[w].point2].y != globalposy)
                angleMask = polymer_angleMask(first - 1, width + 2);
            uint64_t const added = visible[current] & angleMask & ~visible[next];
            if (!added)
                continue;
            visible[next] |= added;
            if (!queued[next])
            {
                queued[next] = 1;
                queue[tail++ % MAXSECTORS] = next;
            }
        }
    }
    return true;
}

// Screen bounds are conservative and use the same pitch, roll, aspect and
// optional Y-shear as drawrooms. A region can grow across separate apertures.
struct WaterScreenBounds
{
    float left = 1.e30f, bottom = 1.e30f, right = -1.e30f, top = -1.e30f;

    float area() const
    {
        return max(0.f, right - left) * max(0.f, top - bottom);
    }

    bool include(WaterScreenBounds const &other)
    {
        if (!other.area() ||
            (other.left >= left && other.right <= right && other.bottom >= bottom && other.top <= top))
            return false;
        left = min(left, other.left);
        right = max(right, other.right);
        bottom = min(bottom, other.bottom);
        top = max(top, other.top);
        return true;
    }

    WaterScreenBounds intersection(WaterScreenBounds const &other) const
    {
        return { max(left, other.left), max(bottom, other.bottom), min(right, other.right), min(top, other.top) };
    }
};

struct WaterProjection
{
    struct Point { float x, y, depth; };
    int32_t x, y, z;
    float cy, sy, cp, sp, cr, sr, sx, syScale, shearX, shearY;

    Point point(int32_t wx, int32_t wy, int32_t wz) const
    {
        float const dx = float(wx) - x, dy = float(wy) - y;
        float const up = (float(z) - wz) * (1.f / 16.f);
        float const side = dy * cy - dx * sy;
        float const forward = dx * cy + dy * sy;
        float const eyeUp = up * cp + forward * sp;
        float const depth = forward * cp - up * sp;
        return { (side * cr + eyeUp * sr) * sx - shearX * depth,
                 (eyeUp * cr - side * sr) * syScale - shearY * depth, depth };
    }

    void edge(WaterScreenBounds &bounds, Point a, Point b) const
    {
        // Keep geometry between the eye and Polymer's near plane conservative
        // for wall apertures. Clip crossing edges before the perspective divide.
        constexpr float nearDepth = 0.001f;
        if (a.depth < nearDepth && b.depth < nearDepth) return;
        if (b.depth < a.depth) std::swap(a, b);
        if (a.depth < nearDepth)
        {
            float const t = (nearDepth - a.depth) / (b.depth - a.depth);
            a = { a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, nearDepth };
        }
        constexpr float margin = 0.004f;
        float const ax = a.x / a.depth, ay = a.y / a.depth;
        float const bx = b.x / b.depth, by = b.y / b.depth;
        bounds.left = min(bounds.left, min(ax, bx) - margin);
        bounds.right = max(bounds.right, max(ax, bx) + margin);
        bounds.bottom = min(bounds.bottom, min(ay, by) - margin);
        bounds.top = max(bounds.top, max(ay, by) + margin);
    }
};

static WaterScreenBounds polymer_waterAperture(WaterProjection const &view, int current, int next, int w)
{
    auto const &a = wall[w], &b = wall[a.point2];
    int32_t ceilingA[2], floorA[2], ceilingB[2], floorB[2];
    getzsofslope(current, a.x, a.y, &ceilingA[0], &floorA[0]);
    getzsofslope(next, a.x, a.y, &ceilingA[1], &floorA[1]);
    getzsofslope(current, b.x, b.y, &ceilingB[0], &floorB[0]);
    getzsofslope(next, b.x, b.y, &ceilingB[1], &floorB[1]);

    bool const skyAbove = (sector[current].ceilingstat & sector[next].ceilingstat & 1) != 0;
    bool const skyBelow = (sector[current].floorstat & sector[next].floorstat & 1) != 0;
    if (!skyAbove && !skyBelow)
        for (int c = 0; c < 2; ++c)
            for (int f = 0; f < 2; ++f)
                if (ceilingA[c] >= floorA[f] && ceilingB[c] >= floorB[f])
                    return {};

    // A pessimistic height at either endpoint could hide a sloped opening
    // whose top or bottom changes owner along the wall.
    int const top = skyAbove ? min(min(ceilingA[0], ceilingB[0]), min(ceilingA[1], ceilingB[1]))
                            : max(min(ceilingA[0], ceilingB[0]), min(ceilingA[1], ceilingB[1]));
    int const bottom = skyBelow ? max(max(floorA[0], floorB[0]), max(floorA[1], floorB[1]))
                                : min(max(floorA[0], floorB[0]), max(floorA[1], floorB[1]));
    auto const at = view.point(a.x, a.y, top), ab = view.point(a.x, a.y, bottom);
    auto const bt = view.point(b.x, b.y, top), bb = view.point(b.x, b.y, bottom);
    WaterScreenBounds bounds;
    view.edge(bounds, at, bt);
    view.edge(bounds, bt, bb);
    view.edge(bounds, bb, ab);
    view.edge(bounds, ab, at);
    return bounds;
}

static WaterProjection polymer_linkedVisibility(int startSector, int32_t x, int32_t y, int32_t z,
                                                fix16_t ang, fix16_t horiz, WaterScreenBounds *visible,
                                                bool &complete)
{
    float const yaw = fix16_to_float(ang) * (fPI / 1024.f);
    float const roll = gtang * (fPI / 2.f);
    float const horizon = fix16_to_float(horiz);
    float const pitch = r_yshearing ? 0.f : -atan2f(horizon - 100.f, 128.f);
    float const height = tanf(polymer_verticalFov(pr_fov) * (fPI / 2048.f));
    float const aspect = polymer_projectionAspect();
    // Match glMultMatrixf(shear) after the perspective matrix.
    float shear[16];
    androidPolymerShear(horizon, roll, shear);
    WaterProjection const view{ x, y, z, cosf(yaw), sinf(yaw), cosf(pitch), sinf(pitch), cosf(roll), sinf(roll),
                                1.f / (height * aspect), 1.f / height,
                                r_yshearing ? shear[8] / (height * aspect) : 0.f,
                                r_yshearing ? shear[9] / height : 0.f };
    uint8_t queued[MAXSECTORS]{};
    int16_t queue[MAXSECTORS];
    int head = 0, tail = 1;
    int checksLeft = numwalls * 3;
    queue[0] = startSector;
    queued[startSector] = 1;
    visible[startSector] = { -1.f, -1.f, 1.f, 1.f };
    while (head != tail && checksLeft > 0)
    {
        int const current = queue[head++ % MAXSECTORS];
        queued[current] = 0;
        auto const &sec = sector[current];
        for (int w = sec.wallptr, end = sec.wallptr + sec.wallnum; w < end && checksLeft-- > 0; ++w)
        {
            int const next = wall[w].nextsector;
            if ((unsigned)next >= (unsigned)numsectors || (wall[w].cstat & 32) || !wallvisible(x, y, w))
                continue;
            auto const &from = visible[current];
            auto const &to = visible[next];
            if (to.left <= from.left && to.right >= from.right && to.bottom <= from.bottom && to.top >= from.top)
                continue;
            if (visible[next].include(from.intersection(polymer_waterAperture(view, current, next, w))) && !queued[next])
            {
                queued[next] = 1;
                queue[tail++ % MAXSECTORS] = next;
            }
        }
    }

    complete = checksLeft > 0;
    return view;
}

#ifdef EDUKE_ANDROID_VOIDSW
unsigned polymer_visibleMagicWalls(int source, int x, int y, int z, fix16_t ang, fix16_t horiz,
                                   int const *walls, int count)
{
    auto initialSector = int16_t(source);
    updatesector(x, y, &initialSector);
    if ((unsigned)initialSector < (unsigned)numsectors) source = initialSector;
    if ((unsigned)source >= (unsigned)numsectors) return 0;
    WaterScreenBounds visible[MAXSECTORS];
    bool complete;
    auto const view = polymer_linkedVisibility(source, x, y, z, ang, horiz, visible, complete);
    unsigned mask = 0;
    for (int i = 0; i < count && i < kPolymerMagicWalls; ++i)
    {
        int const w = walls[i];
        if ((unsigned)w >= (unsigned)numwalls || !wallvisible(x, y, w)) continue;
        int const owner = sectorofwall(w);
        if ((unsigned)owner >= (unsigned)numsectors) continue;
        // Test the whole source opening, independent of dummy-sector heights.
        // If traversal hit its work bound, fall back to the full viewport.
        auto const bounds = complete ? visible[owner] : WaterScreenBounds{-1.f,-1.f,1.f,1.f};
        if (bounds.intersection(polymer_waterAperture(view, owner, owner, w)).area() > 0.f)
            mask |= 1u << i;
    }
    return mask;
}
#endif

void polymer_linkedWaterVisibility(int startSector, int32_t x, int32_t y, int32_t z, fix16_t ang, fix16_t horiz,
                                   uint8_t const *surfaces, float *coverage)
{
    auto initialSector = int16_t(startSector);
    updatesector(x, y, &initialSector);
    if ((unsigned)initialSector < (unsigned)numsectors) startSector = initialSector;

    WaterScreenBounds visible[MAXSECTORS];
    bool complete;
    auto const view = polymer_linkedVisibility(startSector, x, y, z, ang, horiz, visible, complete);
    for (int s = 0; s < numsectors; ++s)
    {
        if (!surfaces[s] || !visible[s].area()) continue;
        auto const &sec = sector[s];
        int32_t const waterZ = surfaces[s] == 1 ? sec.floorz : sec.ceilingz;
        WaterScreenBounds bounds;
        for (int w = sec.wallptr, end = sec.wallptr + sec.wallnum; w < end; ++w)
        {
            auto const &a = wall[w], &b = wall[a.point2];
            view.edge(bounds, view.point(a.x, a.y, waterZ), view.point(b.x, b.y, waterZ));
        }
        coverage[s] = visible[s].intersection(bounds).area();
    }
}
#endif

#ifdef __ANDROID__
static bool polymer_makeMirrorProjection(_prplane const &mirror, GLfloat const (&model)[16],
                                  GLfloat const (&parent)[16], GLfloat (&projection)[16])
{
    // GL4ES does not apply a disabled legacy user plane to the Polymer
    // shaders. Use the mirror surface as the GPU near plane instead. This
    // excludes geometry between the reflected eye and the mirror surface.
    if (!mirror.buffer || mirror.vertcount != 4 || parent[11] != -1.f || parent[15] != 0.f ||
        parent[1] != 0.f || parent[4] != 0.f || parent[0] == 0.f || parent[5] == 0.f || parent[14] == 0.f)
        return false;

    auto const &v = *mirror.buffer;
    GLfloat plane[4] = {};
    GLfloat const point[3] = {v.x, v.y, v.z};
    // Polymer's view has uniform scale and an orthogonal (reflected)
    // basis, so the upper 3x3 maps the normal up to a scalar.
    for (int row = 0; row < 3; ++row)
    {
        GLfloat eyePoint = model[12 + row];
        for (int col = 0; col < 3; ++col)
        {
            plane[row] += model[4 * col + row] * mirror.plane[col];
            eyePoint += model[4 * col + row] * point[col];
        }
        plane[3] -= plane[row] * eyePoint;
    }
    GLfloat const length = sqrtf(plane[0]*plane[0] + plane[1]*plane[1] + plane[2]*plane[2]);
    if (!(length > 1.e-8f)) return false;
    GLfloat const flip = plane[3] > 0.f ? -1.f : 1.f;
    for (float &coefficient : plane) coefficient *= flip/length;
    if (!(plane[3] < -0.0002f)) return false;
    // Leave the exact coplanar surface out of its own reflection.
    plane[3] -= 0.0001f;
    auto sign = [](float v) { return v < 0.f ? -1.f : 1.f; };
    GLfloat const opposite[4] = {
        (sign(plane[0]) + parent[8]) / parent[0],
        (sign(plane[1]) + parent[9]) / parent[5],
        -1.f, (1.f + parent[10]) / parent[14]
    };
    GLfloat dot = 0.f;
    for (int i = 0; i < 4; ++i) dot += plane[i] * opposite[i];
    if (!(dot > 1.e-5f)) return false;
    Bmemcpy(projection, parent, sizeof(projection));
    for (int col = 0; col < 4; ++col)
        projection[4 * col + 2] = 2.f * plane[col] / dot - parent[4 * col + 3];
    return true;
}
#endif

#if defined(__ANDROID__) && DIAGNOSTICS
// Strictly opt-in Debug-only shadow evaluation. No change to sectorqueue,
// original angle filter, GPU query, wall or sprite rendering decisions.
struct AndroidPortalApertureProbe
{
    size_t offsets[MAXSECTORS+1];
    portal_aperture::Edge edges[MAXWALLS];
    portal_aperture::Bounds bounds[MAXSECTORS];
    portal_aperture::ColumnEdge columnEdges[MAXWALLS];
    portal_aperture::Columns columns[MAXSECTORS];
    portal_aperture::HorizontalMask horizontal[MAXSECTORS];
    uint8_t queued[MAXSECTORS];
    size_t queue[MAXSECTORS];
    uint32_t lastTick=0;
    unsigned samples=0;

    bool begin(int start)
    {
        if (!AndroidProbeEnabled() || depth || linkedRoomSeeds ||
            linkedRoomCapture>=0 || linkedRoomSeedCount>1 || pr_nullrender ||
            searchit || editstatus || start<0 || start>=numsectors ||
            numsectors>MAXSECTORS || numwalls<0 || numwalls>MAXWALLS ||
            samples>=24)
            return false;
#ifdef YAX_ENABLE
        if (numyaxbunches) return false;
#endif
        uint32_t const now=timerGetTicks();
        if (samples && uint32_t(now-lastTick)<2000u) return false;
        lastTick=now;
        ++samples;
        return true;
    }

    static bool wallInSector(int w,int se)
    {
        if (w<0 || w>=numwalls || se<0 || se>=numsectors) return false;
        auto const &sec=sector[se];
        int const first=sec.wallptr, end=first+sec.wallnum;
        return first>=0 && end>=first && end<=numwalls && w>=first && w<end;
    }

    enum class Reason { Projected, Unseen, Exceptional, Invalid, Mismatch };

    static portal_aperture::Bounds aperture(int current,int next,int w,
                    portal_aperture::ViewTransform const &view,Reason &reason,
                    portal_aperture::Columns &strips)
    {
        using namespace portal_aperture;
        strips=Columns::full();
        reason=Reason::Unseen;
        auto *const mesh=prwalls[w];
        // Unvisited walls may be stale. Never use them as evidence; their
        // graph edge remains completely open in this diagnostic.
        if (!bitmap_test(drawingstate,current) || !mesh || !mesh->flags.uptodate ||
            mesh->flags.empty || !mesh->mask.buffer || mesh->mask.vertcount!=4)
            return Bounds::full();
        auto const &a=wall[w];
        auto const &sec=sector[current], &other=sector[next];
        reason=Reason::Exceptional;
        // Polymer suppresses under/over walls across continuous parallax.
        // Masked/translucent and special underover bits are also uncertain.
        if ((a.cstat&(48|128|512)) || ((sec.ceilingstat|sec.floorstat|other.ceilingstat|other.floorstat)&1) ||
            (mesh->underover & ~3) || sec.floorz==sec.ceilingz ||
            other.floorz==other.ceilingz)
            return Bounds::full();
        reason=Reason::Invalid;
        if (!wallInSector(a.point2,current) || !wallInSector(a.nextwall,next))
            return Bounds::full();
        auto const &b=wall[a.point2], &rev=wall[a.nextwall];
        if (rev.nextwall!=w || rev.nextsector!=current || !wallInSector(rev.point2,next))
            return Bounds::full();
        auto const &revPoint2=wall[rev.point2];
        if (rev.x!=b.x || rev.y!=b.y || revPoint2.x!=a.x || revPoint2.y!=a.y)
            return Bounds::full();

        BuildEndpoint aa{a.x,a.y,0,0,0,0},bb{b.x,b.y,0,0,0,0};
        getzsofslope(current,aa.x,aa.y,&aa.currentCeiling,&aa.currentFloor);
        getzsofslope(next,aa.x,aa.y,&aa.nextCeiling,&aa.nextFloor);
        getzsofslope(current,bb.x,bb.y,&bb.currentCeiling,&bb.currentFloor);
        getzsofslope(next,bb.x,bb.y,&bb.nextCeiling,&bb.nextFloor);
        WorldPoint q[4];
        reconstructMask(aa,bb,q);
        reason=Reason::Mismatch;
        for (int i=0;i<4;++i)
        {
            auto const &v=mesh->mask.buffer[i];
            if (q[i].x!=v.x || q[i].y!=v.y || q[i].z!=v.z)
                return Bounds::full();
        }
        reason=Reason::Projected;
        ClipPoint clip[4];
        for (int i=0;i<4;++i) clip[i]=view.point(q[i]);
        strips=projectColumns(clip);
        return project(clip,4,.004);
    }

    void horizontalShadow(int start,bool useAngles,const uint64_t (&angles)[MAXSECTORS],int visited,uint64_t rate)
    {
        using namespace portal_aperture;
        uint64_t const tick=timerGetNanoTicks();
        auto withinBudget=[&](){return timerGetNanoTicks()-tick<=rate/100;};
        bool topology=true;
        int uncertainTopology=0;
        // Validate reciprocal portal geometry before using any exclusion,
        // including edges not reached by the fine graph. No cached mesh
        // state, parallax flags, or wall texture assumptions are needed.
        for(int s=0;s<numsectors&&topology;++s)
        {
            auto const &sec=sector[s];
            int const first=sec.wallptr,end=first+sec.wallnum;
            if(first<0||end<first||end>numwalls){topology=false;break;}
            for(int w=first;w<end;++w)
            {
                if((w&31)==0&&!withinBudget())
                {
                    LOG_F(INFO,"Polymer horizontal SHADOW sample=%u complete=0 reason=validation-budget",samples);
                    return;
                }
                auto const &a=wall[w];
                int const next=a.nextsector;
                if(next<0)continue;
                if(!wallInSector(a.point2,s)||!wallInSector(a.nextwall,next))
                {topology=false;break;}
                auto const &b=wall[a.point2], &rev=wall[a.nextwall];
                if(!wallInSector(rev.point2,next)){topology=false;break;}
                // A few authored maps have valid indices but asymmetric
                // reverse links. Keep that directed edge entirely open,
                // rather than pretending the reciprocal model is certain.
                if(rev.nextwall!=w||rev.nextsector!=s||rev.x!=b.x||rev.y!=b.y||
                    wall[rev.point2].x!=a.x||wall[rev.point2].y!=a.y)++uncertainTopology;
            }
        }
        if(!topology)
        {
            LOG_F(INFO,"Polymer horizontal SHADOW sample=%u complete=0 reason=invalid-topology",samples);
            return;
        }
        auto range=[&](size_t s,size_t &first,size_t &end){
            auto const &sec=sector[s];first=size_t(sec.wallptr);end=first+size_t(sec.wallnum);return true;
        };
        auto portal=[&](size_t current,size_t w,HorizontalPortal &edge){
            auto const &a=wall[w];
            edge.next=a.nextsector;
            edge.oneWay=(a.cstat&32)!=0;
            if(edge.next<0)return true;
            auto const &b=wall[a.point2],&rev=wall[a.nextwall];
            edge.a={a.x,a.y};edge.b={b.x,b.y};
            edge.uncertain=rev.nextwall!=int(w)||rev.nextsector!=int(current)||rev.x!=b.x||
                rev.y!=b.y||wall[rev.point2].x!=a.x||wall[rev.point2].y!=a.y;
            return true;
        };
        size_t checks=0;
        bool const complete=propagateHorizontal(size_t(numsectors),size_t(start),size_t(numwalls),
            size_t(numwalls)*3,{globalposx,globalposy},horizontal,queued,queue,range,portal,withinBudget,checks);
        int oldAny=0,fineAny=0,oldOnly=0,fineOnly=0,drawn=0,drawnFineEmpty=0,drawnOldOnly=0;
        int details[8],detailCount=0;
        if(complete)
        {
            for(int s=0;s<numsectors;++s)
            {
                bool const old=useAngles&&angles[s]!=0,fine=!horizontal[s].empty();
                fineAny+=fine;
                if(useAngles){oldAny+=old;oldOnly+=old&&!fine;fineOnly+=fine&&!old;}
                if(bitmap_test(drawingstate,s))
                {
                    ++drawn;
                    if(!fine)
                    {
                        ++drawnFineEmpty;
                        drawnOldOnly+=old;
                        if(detailCount<int(ARRAY_SIZE(details)))details[detailCount++]=s;
                    }
                }
            }
        }
        double const elapsed=(timerGetNanoTicks()-tick)*1000./rate;
        LOG_F(INFO,"Polymer horizontal SHADOW sample=%u start=%d pos=%d,%d,%d yawQ16=%d horizQ16=%d queued=%d drawn=%d oldComplete=%d complete=%d oldAny=%d fineAny=%d oldOnly=%d fineOnly=%d drawnFineEmpty=%d drawnOldOnly=%d uncertain=%d checks=%u ms=%.3f",
            samples,start,globalposx,globalposy,globalposz,qglobalang,qglobalhoriz,visited,drawn,
            int(useAngles),int(complete),oldAny,fineAny,oldOnly,fineOnly,drawnFineEmpty,drawnOldOnly,uncertainTopology,unsigned(checks),elapsed);
        for(int i=0;i<detailCount;++i)
        {
            int const s=details[i];
            LOG_F(INFO,"Polymer horizontal SHADOW sample=%u potentially-extra sector=%d ceil=%d floor=%d",
                samples,s,int(sector[s].ceilingpicnum),int(sector[s].floorpicnum));
        }
    }

    void finish(int start, const GLfloat (&model)[16], const GLfloat (&projection)[16],
                bool useAngles,const uint64_t (&angles)[MAXSECTORS],int visited)
    {
        using namespace portal_aperture;
        // This samples only an ordinary single-root game view; the normal
        // renderer still runs exactly as before. Skip when auxiliary linked
        // floor/wall composition can invalidate a regular portal graph.
        for (auto const &target:linkedRoomTargets)
            if (target.hasSurface || target.hasOpaque) return;
#ifdef EDUKE_ANDROID_VOIDSW
        // Game-native FAF markers (game.h: FAF_PLACE_MIRROR_PIC and
        // FAF_MIRROR_PIC); the adjacent tile marks the companion surface.
        // A board with either marker is outside the ordinary graph model.
        for (int s=0;s<numsectors;++s)
        {
            auto const &sec=sector[s];
            auto const linked=[](int tile){return (tile>=341 && tile<=342) || (tile>=2356 && tile<=2357);};
            if (linked(sec.ceilingpicnum)||linked(sec.floorpicnum)) return;
        }
        for (int w=0;w<numwalls;++w)
            if ((wall[w].cstat&32) && (unsigned)(wall[w].overpicnum-6000)<8) return;
#endif
        uint64_t const rate=timerGetNanoTickRate();
        if (!rate) return;
        horizontalShadow(start,useAngles,angles,visited,rate);
        uint64_t const tick0=timerGetNanoTicks();
        ViewTransform const view(model,projection);
        if (!view.valid) return;
        size_t count=0;
        int projected=0, unseen=0, exceptional=0, mismatch=0, full=0;
        for (int s=0;s<numsectors;++s)
        {
            offsets[s]=count;
            auto const &sec=sector[s];
            int const first=sec.wallptr,end=first+sec.wallnum;
            if (first<0 || end<first || end>numwalls)
            {
                LOG_F(INFO,"Polymer aperture probe: aborted invalid sector wall range");
                return;
            }
            for (int w=first;w<end;++w)
            {
                auto const &wal=wall[w];
                int const next=wal.nextsector;
                if (next<0) continue;
                if (next>=numsectors || count>=MAXWALLS)
                {
                    LOG_F(INFO,"Polymer aperture probe: aborted invalid portal topology");
                    return;
                }
                // Validate graph topology independently of whether a wall
                // was drawn, since stale unseen meshes provide no evidence.
                if (!wallInSector(wal.point2,s) || !wallInSector(wal.nextwall,next) ||
                    wall[wal.nextwall].nextwall!=w || wall[wal.nextwall].nextsector!=s ||
                    !wallInSector(wall[wal.nextwall].point2,next))
                {
                    LOG_F(INFO,"Polymer columns SHADOW aborted invalid reciprocal portal");
                    return;
                }
                // Bounded work and sample duration; no partial result counts.
                if (projected>=1024 || (count%32==0 && timerGetNanoTicks()-tick0>rate/25))
                {
                    LOG_F(INFO,"Polymer columns SHADOW aborted preprocessing budget");
                    return;
                }
                Reason reason=Reason::Unseen;
                Columns strips;
                Bounds const a=aperture(s,next,w,view,reason,strips);
                if (reason==Reason::Invalid)
                {
                    LOG_F(INFO,"Polymer columns SHADOW aborted malformed portal geometry");
                    return;
                }
                switch (reason)
                {
                    case Reason::Projected: ++projected; break;
                    case Reason::Unseen: ++unseen; break;
                    case Reason::Exceptional: ++exceptional; break;
                    case Reason::Invalid: break;
                    case Reason::Mismatch: ++mismatch; break;
                }
                if (a.left==-1. && a.bottom==-1. && a.right==1. && a.top==1.) ++full;
                columnEdges[count]={size_t(next),strips};
                edges[count++]={size_t(next),a};
            }
        }
        offsets[numsectors]=count;
        uint64_t const tick1=timerGetNanoTicks();
        bool const complete=propagate(size_t(numsectors),size_t(start),offsets,edges,count,
                    size_t(numwalls)*3,bounds,queued,queue);
        uint64_t const tick2=timerGetNanoTicks();
        bool const columnsComplete=propagateColumns(size_t(numsectors),size_t(start),offsets,
                    columnEdges,count,size_t(numwalls)*3,columns,queued,queue);
        uint64_t const tick3=timerGetNanoTicks();
        int rectangleEmpty=0, columnEmpty=0, columnsOnly=0, rectangleOnly=0;
        if (complete && columnsComplete)
            for (int s=0;s<numsectors;++s)
                if (bitmap_test(drawingstate,s))
                {
                    bool const r=bounds[s].isEmpty(),c=columns[s].isEmpty();
                    rectangleEmpty+=r;columnEmpty+=c;
                    columnsOnly+=c&&!r;rectangleOnly+=r&&!c;
                }
        LOG_F(INFO,"Polymer columns SHADOW sample=%u start=%d visited=%d edges=%u projected=%d full=%d unseen=%d exceptional=%d mismatch=%d complete=%d rectEmpty=%d columnEmpty=%d columnsOnly=%d rectangleOnly=%d prepMs=%.3f rectMs=%.3f columnMs=%.3f angles=%d GLquery=%d",
            samples,start,visited,unsigned(count),projected,full,unseen,exceptional,mismatch,
            int(complete&&columnsComplete),rectangleEmpty,columnEmpty,columnsOnly,rectangleOnly,
            (tick1-tick0)*1000./rate,(tick2-tick1)*1000./rate,(tick3-tick2)*1000./rate,
            int(useAngles),int(glinfo.occlusionqueries));
    }
};
static AndroidPortalApertureProbe androidPortalApertureProbe;
#endif

#if defined(__ANDROID__) && defined(YAX_ENABLE)
static bool polymer_yaxPlaneInFrustum(int16_t target,bool ceiling,const float *frustum)
{
    if ((unsigned)target >= (unsigned)numsectors || !prsectors[target]) return false;
    auto const *const mesh=prsectors[target];
    auto const &plane=ceiling?mesh->ceil:mesh->floor;
    if (mesh->flags.uptodate && !mesh->flags.empty && plane.buffer && plane.vertcount>=3)
        return polymer_planeinfrustum(plane,frustum);

    auto const &sec=sector[target];
    int const first=sec.wallptr, count=sec.wallnum;
    if (first<0 || count<3 || first>numwalls || count>numwalls-first) return true;
    if (((sec.ceilingstat|sec.floorstat)&2) &&
        (wall[first].point2<first || wall[first].point2>=first+count)) return true;

    return polymer_yax_visibility::currentPlaneVisible(count,frustum,[&](int j){
        auto const &w=wall[first+j];
        int32_t cz,fz;
        getzsofslope(target,w.x,w.y,&cz,&fz);
        return polymer_yax_visibility::fromBuild(w.x,w.y,ceiling?cz:fz);
    });
}
#endif

static void         polymer_displayrooms(const int16_t dacursectnum)
{
#ifdef __ANDROID__
    AndroidPolymerMaterialBatch materialBatch;
    bool mirrorProjectionLoaded = false;
#if DIAGNOSTICS
    bool const measureView = AndroidProbeEnabled();
#endif
#if defined(POLYMER_FRAME_PROFILE) && DIAGNOSTICS
    uint64_t const profileStart = measureView ? timerGetNanoTicks() : 0;
    uint64_t profilePortalDraw = 0;
#endif
    uint64_t portalAngles[MAXSECTORS]{};
    bool const usePortalAngles = depth == 0 && linkedRoomSeedCount <= 1 &&
                                 !(linkedRoomCapture >= 0 && linkedRoomTargets[linkedRoomCapture].hasOpaque) &&
                                 polymer_androidPortalAngles(dacursectnum, portalAngles);
#if DIAGNOSTICS
    bool const samplePortalAperture=androidPortalApertureProbe.begin(dacursectnum);
#endif
#endif
    usectorptr_t      sec;
    int32_t         i;
#ifdef YAX_ENABLE
    int16_t         bunchnum;
    int16_t         ns;
#endif
    GLint           result;
    int16_t         doquery;
    int32_t         front;
    int32_t         back;
    GLfloat         localskymodelviewmatrix[16];
    GLfloat         localmodelviewmatrix[16];
    GLfloat         localprojectionmatrix[16];
    float           frustum[5 * 4];
    int32_t         localspritesortcnt;
    tspritetype     localtsprite[MAXSPRITESONSCREEN];
    int16_t         localmaskwall[MAXWALLSB];
    int16_t         localmaskwallcnt;
    _prmirror       mirrorlist[10];
    int             mirrorcount;
    int16_t         *localsectormasks;
    int16_t         *localsectormaskcount;
    int32_t         gx, gy, gz, px, py, pz;
    float           coeff;

    auto *const parentModelview = curmodelviewmatrix;
    curmodelviewmatrix = localmodelviewmatrix;
    glGetFloatv(GL_MODELVIEW_MATRIX, localmodelviewmatrix);
    glGetFloatv(GL_PROJECTION_MATRIX, localprojectionmatrix);

    polymer_extractfrustum(localmodelviewmatrix, localprojectionmatrix, frustum);
#ifdef __ANDROID__
    AndroidLightScissorView lightScissors(depth == 0, localmodelviewmatrix, localprojectionmatrix);
#endif
#ifdef __ANDROID__
    AndroidVisibilityFrame cpuVisibility(depth == 0);
    auto wallFacesView = [&](int id) { return cpuVisibility.visible(id); };
#else
    auto wallFacesView = [](int id) { return wallvisible(globalposx, globalposy, id); };
#endif

    Bmemset(queryid, 0, sizeof(GLuint) * numwalls);
    Bmemset(drawingstate, 0, sizeof(drawingstate));

    front = 0;
    back = 1;
    sectorqueue[0] = dacursectnum;
    bitmap_set(drawingstate, dacursectnum);
#ifdef __ANDROID__
    if (depth == 0)
        for (int n = 1; n < linkedRoomSeedCount; ++n)
        {
            int16_t const seed = linkedRoomSeeds[n];
            if (bitmap_test(drawingstate, seed)) continue;
            sectorqueue[back++] = seed;
            bitmap_set(drawingstate, seed);
        }
#endif

    localspritesortcnt = localmaskwallcnt = 0;

    mirrorcount = 0;

#ifdef __ANDROID__
    localsectormasks = androidSectorMasks[depth];
    localsectormaskcount = &androidSectorMaskCounts[depth];
    *localsectormaskcount = 0;
#else
    localsectormasks = (int16_t *)Xmalloc(sizeof(int16_t) * numsectors);
    localsectormaskcount = (int16_t *)Xcalloc(1, sizeof(int16_t));
#endif
    cursectormasks = localsectormasks;
    cursectormaskcount = localsectormaskcount;

    buildgl_setDisabled(GL_DEPTH_TEST);
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    polymer_drawsky(cursky, curskypal, curskyshade);
    buildgl_setEnabled(GL_DEPTH_TEST);

#ifdef __ANDROID__
    // Clip only wall mirrors, after the sky. Leave linked room portals
    // and shadow maps alone; the ordinary camera keeps its own projection.
    if (depth && mirrors[depth - 1].plane && mirrors[depth - 1].wallnum >= 0)
    {
        GLfloat clipped[16];
        if (polymer_makeMirrorProjection(*mirrors[depth - 1].plane, localmodelviewmatrix, localprojectionmatrix, clipped))
        {
            glMatrixMode(GL_PROJECTION);
            glPushMatrix();
            glLoadMatrixf(clipped);
            glMatrixMode(GL_MODELVIEW);
            polymer_extractfrustum(localmodelviewmatrix, clipped, frustum);
            mirrorProjectionLoaded = true;
        }
    }
    // Sky GL submission overlaps the worker's immutable CPU batch. Join before
    // consuming any result or entering recursive mirror views.
    cpuVisibility.finish();
#endif

    // depth-only occlusion testing pass
//     overridematerial = 0;

    prcanbucket = 1;
#ifdef __ANDROID__
    // Shadow and mirror views must not select the next main-view sky.
    // A sky chosen from the player sector also takes priority over traversal order.
    prdidsky = depth != 0 || ((sector[dacursectnum].ceilingstat & 1) && !polymer_opaqueLinkedSurface(dacursectnum,false));
#else
    prdidsky = false;
#endif

#if defined(__ANDROID__) && DIAGNOSTICS
    uint64_t const passStart = measureView ? timerGetNanoTicks() : 0;
    uint64_t sectorUpdateTicks = 0, sectorDrawTicks = 0, wallDrawTicks = 0;
    int wallDrawCount = 0;
#endif
    while (front != back)
    {
        sec = (usectorptr_t)&sector[sectorqueue[front]];

#if defined(__ANDROID__) && DIAGNOSTICS
        uint64_t const sectorStart = measureView ? timerGetNanoTicks() : 0;
#endif
        polymer_pokesector(sectorqueue[front]);
#if defined(__ANDROID__) && DIAGNOSTICS
        uint64_t const sectorUpdated = measureView ? timerGetNanoTicks() : 0;
        if (measureView) sectorUpdateTicks += sectorUpdated - sectorStart;
#endif
#if defined(__ANDROID__) && DIAGNOSTICS
        if (depth && mirrorProbe.counting) ++mirrorProbe.sectors;
#endif
        polymer_drawsector(sectorqueue[front], FALSE);
#if defined(__ANDROID__) && DIAGNOSTICS
        if (measureView) sectorDrawTicks += timerGetNanoTicks() - sectorUpdated;
#endif
        polymer_scansprites(sectorqueue[front], localtsprite, &localspritesortcnt);

        doquery = 0;

        i = sec->wallnum-1;
        do
        {
            // if we have a level boundary somewhere in the sector,
            // consider these walls as visportals
            if (glinfo.occlusionqueries && wall[sec->wallptr + i].nextsector < 0 && pr_buckets == 0)
                doquery = 1;
        }
        while (--i >= 0);

        i = sec->wallnum-1;
        while (i >= 0)
        {
#ifdef NBLOOD_ANDROID_RENDER
            // Blood assigns a dynamic mirror picnum to solid one-way walls.
            // Only the non-Polymer renderer temporarily adds a neighbor sector.
            int16_t const solidId = sec->wallptr + i;
            auto const &solid = wall[solidId];
            if (!depth && solid.nextsector < 0 && (solid.cstat & 32) &&
                solid.picnum >= r_rortexture && solid.picnum < r_rortexture + r_rortexturerange &&
                mirrorcount < ARRAY_SIZE(mirrorlist) && (overridematerial & (1 << PR_BIT_MIRROR_MAP)) &&
                wallFacesView(solidId))
            {
                auto *const surface = prwalls[solidId];
                if ((surface->underover & 1) && surface->wall.vertcount == 4 &&
                    polymer_planeinfrustum(surface->wall, frustum))
                    mirrorlist[mirrorcount++] = { &surface->wall, sectorqueue[front], solidId };
            }
#endif
#if defined(__ANDROID__) && DIAGNOSTICS
            if (!depth && !mirrorProbe.pass && AndroidProbeEnabled())
            {
                int const w = sec->wallptr + i;
#ifdef EDUKE_ANDROID_VOIDSW
                if (!swMirrorTrace.label && (unsigned)(wall[w].overpicnum - 6000) < 8)
                {
                    swMirrorTrace.label = true;
                    LOG_F(INFO, "SW mirror init=%u first label wall=%d sector=%d tile=%d cstat=%u registeredOrdinary=%d",
                          mirrorProbe.generation, w, int(sectorqueue[front]), int(wall[w].overpicnum),
                          unsigned(wall[w].cstat), int(polymer_isordinarymirror(w)));
                }
#endif
                if (polymer_isordinarymirror(w))
                {
                    bool const facing = wallFacesView(w);
                    bool const inFrustum = wall[w].nextsector >= 0 &&
                        polymer_planeinfrustum(prwalls[w]->mask, frustum);
                    unsigned const state = (wall[w].nextsector >= 0) | (unsigned(facing) << 1) |
                        (unsigned(inFrustum) << 2) | (unsigned(bool(overridematerial & (1 << PR_BIT_MIRROR_MAP))) << 3);
                    if (!(mirrorProbe.candidates & (1u << state)))
                    {
                        mirrorProbe.candidates |= 1u << state;
                        LOG_F(INFO, "Polymer mirror init=%u candidate wall=%d neighbor=%d facing=%d frustum=%d material=%d",
                              mirrorProbe.generation, w, int(wall[w].nextsector), int(facing), int(inFrustum), int(state >> 3));
                    }
                }
            }
#endif
            if ((wall[sec->wallptr + i].nextsector >= 0) &&
                (wallFacesView(sec->wallptr + i)) &&
                (polymer_planeinfrustum(prwalls[sec->wallptr + i]->mask, frustum)))
            {
                if ((prwalls[sec->wallptr + i]->mask.vertcount == 4) &&
                    !(prwalls[sec->wallptr + i]->underover & 4) &&
                    !(prwalls[sec->wallptr + i]->underover & 8))
                {
                    // early exit for closed sectors
                    _prwall         *w;

                    w = prwalls[sec->wallptr + i];

                    if ((w->mask.buffer[0].y >= w->mask.buffer[3].y) &&
                        (w->mask.buffer[1].y >= w->mask.buffer[2].y))
                    {
#if defined(__ANDROID__) && defined(EDUKE_ANDROID_VOIDSW) && DIAGNOSTICS
                        if (!depth && !swMirrorTrace.closed && AndroidProbeEnabled() && polymer_isordinarymirror(sec->wallptr + i))
                        {
                            swMirrorTrace.closed = true;
                            LOG_F(INFO, "SW mirror init=%u wall=%d rejected closed mask", mirrorProbe.generation, sec->wallptr + i);
                        }
#endif
                        i--;
                        continue;
                    }
                }

                if ((wall[sec->wallptr + i].cstat & 48) == 16)
                {
                    int pic = wall[sec->wallptr + i].overpicnum;

                    if (tilesiz[pic].x > 0 && tilesiz[pic].y > 0)
                        localmaskwall[localmaskwallcnt++] = sec->wallptr + i;
                }

#if defined(__ANDROID__) && defined(EDUKE_ANDROID_VOIDSW) && DIAGNOSTICS
                if (!depth && mirrorcount >= ARRAY_SIZE(mirrorlist) && !swMirrorTrace.full &&
                    AndroidProbeEnabled() && polymer_isordinarymirror(sec->wallptr + i))
                {
                    swMirrorTrace.full = true;
                    LOG_F(INFO, "SW mirror init=%u wall=%d rejected full list", mirrorProbe.generation, sec->wallptr + i);
                }
#endif
                if (!depth && (overridematerial & (1 << PR_BIT_MIRROR_MAP)) &&
                     mirrorcount < ARRAY_SIZE(mirrorlist) &&
                     polymer_isordinarymirror(sec->wallptr + i))
                {
                    mirrorlist[mirrorcount].plane = &prwalls[sec->wallptr + i]->mask;
                    mirrorlist[mirrorcount].sectnum = sectorqueue[front];
                    mirrorlist[mirrorcount].wallnum = sec->wallptr + i;
                    mirrorcount++;
                }

                if (!(wall[sec->wallptr + i].cstat & 32)) {
                    if (doquery && !bitmap_test(drawingstate, wall[sec->wallptr + i].nextsector))
                    {
                        float pos[3], sqdist;
                        int32_t oldoverridematerial;

                        pos[0] = fglobalposy;
                        pos[1] = fglobalposz * (-1.f/16.f);
                        pos[2] = -fglobalposx;

                        sqdist = prwalls[sec->wallptr + i]->mask.plane[0] * pos[0] +
                                 prwalls[sec->wallptr + i]->mask.plane[1] * pos[1] +
                                 prwalls[sec->wallptr + i]->mask.plane[2] * pos[2] +
                                 prwalls[sec->wallptr + i]->mask.plane[3];

                        // hack to avoid occlusion querying portals that are too close to the viewpoint
                        // this is needed because of the near z-clipping plane;
                        if (sqdist < 100)
                            queryid[sec->wallptr + i] = 0xFFFFFFFF;
                        else {
                            _prwall         *w;

                            w = prwalls[sec->wallptr + i];

                            glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
                            glDepthMask(GL_FALSE);

                            //buildgl_bindSamplerObject(0, PTH_DEPTH_SAMPLER);

                            glGenQueries(1, &queryid[sec->wallptr + i]);
                            glBeginQuery(GL_SAMPLES_PASSED, queryid[sec->wallptr + i]);

                            oldoverridematerial = overridematerial;
                            overridematerial = 0;

                            if ((w->underover & 4) && (w->underover & 1))
                                polymer_drawplane(&w->wall);
                            polymer_drawplane(&w->mask);
                            if ((w->underover & 8) && (w->underover & 2))
                                polymer_drawplane(&w->over);

                            overridematerial = oldoverridematerial;

                            glEndQuery(GL_SAMPLES_PASSED);

                            glDepthMask(GL_TRUE);
                            glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
                        }
                    } else
                        queryid[sec->wallptr + i] = 0xFFFFFFFF;
                }
            }

            i--;
        }

        // Cram as much CPU or GPU work as we can between queuing the
        // occlusion queries and reaping them.
        i = sec->wallnum-1;
        do
        {
            if (wallFacesView(sec->wallptr + i))
            {
#if defined(__ANDROID__) && DIAGNOSTICS
                uint64_t const wallStart = measureView ? timerGetNanoTicks() : 0;
#endif
                polymer_drawwall(sectorqueue[front], sec->wallptr + i);
#if defined(__ANDROID__) && DIAGNOSTICS
                if (measureView) wallDrawTicks += timerGetNanoTicks() - wallStart;
                if (measureView) ++wallDrawCount;
#endif
            }
        }
        while (--i >= 0);
#ifdef YAX_ENABLE
        // queue ROR neighbors
        if ((bunchnum = yax_getbunch(sectorqueue[front], YAX_FLOOR)) >= 0) {

            for (SECTORS_OF_BUNCH(bunchnum, YAX_CEILING, ns)) {

                if (ns >= 0 && !bitmap_test(drawingstate, ns) &&
#ifdef __ANDROID__
                    polymer_yaxPlaneInFrustum(ns, true, frustum)) {
#else
                    polymer_planeinfrustum(prsectors[ns]->ceil, frustum)) {
#endif

                    sectorqueue[back++] = ns;
                    bitmap_set(drawingstate, ns);
                }
            }
        }

        if ((bunchnum = yax_getbunch(sectorqueue[front], YAX_CEILING)) >= 0) {

            for (SECTORS_OF_BUNCH(bunchnum, YAX_FLOOR, ns)) {

                if (ns >= 0 && !bitmap_test(drawingstate, ns) &&
#ifdef __ANDROID__
                    polymer_yaxPlaneInFrustum(ns, false, frustum)) {
#else
                    polymer_planeinfrustum(prsectors[ns]->floor, frustum)) {
#endif

                    sectorqueue[back++] = ns;
                    bitmap_set(drawingstate, ns);
                }
            }
        }
#endif
        i = sec->wallnum-1;
        do
        {
            if ((queryid[sec->wallptr + i]) && !bitmap_test(drawingstate, wall[sec->wallptr + i].nextsector))
            {
                // REAP
                result = 0;
                if (doquery && (queryid[sec->wallptr + i] != 0xFFFFFFFF))
                {
                    glGetQueryObjectiv(queryid[sec->wallptr + i],
                                           GL_QUERY_RESULT,
                                           &result);
                    glDeleteQueries(1, &queryid[sec->wallptr + i]);
                } else if (queryid[sec->wallptr + i] == 0xFFFFFFFF)
                    result = 1;

                queryid[sec->wallptr + i] = 0;

#ifdef __ANDROID__
                if (usePortalAngles && !portalAngles[wall[sec->wallptr + i].nextsector])
                    continue;
#endif
                if (result || !doquery)
                {
                    sectorqueue[back++] = wall[sec->wallptr + i].nextsector;
                    bitmap_set(drawingstate, wall[sec->wallptr + i].nextsector);
                }
            } else if (queryid[sec->wallptr + i] &&
                       queryid[sec->wallptr + i] != 0xFFFFFFFF)
            {
                glDeleteQueries(1, &queryid[sec->wallptr + i]);
                queryid[sec->wallptr + i] = 0;
            }
        }
        while (--i >= 0);

        front++;
    }

#if defined(__ANDROID__) && DIAGNOSTICS
    if (samplePortalAperture)
    {
        androidPortalApertureProbe.finish(dacursectnum,localmodelviewmatrix,
                localprojectionmatrix,usePortalAngles,portalAngles,front);
    }
#endif
#if defined(__ANDROID__) && DIAGNOSTICS
    if (measureView)
    {
        uint64_t const passEnd = timerGetNanoTicks();
        uint64_t const tickRate = timerGetNanoTickRate();
        static uint64_t lastPassLog;
        if (depth == 0 && passEnd - passStart >= tickRate / 10 && passEnd - lastPassLog >= tickRate)
        {
            lastPassLog = passEnd;
            auto const ms = [tickRate](uint64_t ticks) { return 1000.0 * ticks / tickRate; };
            uint64_t const other = passEnd - passStart - sectorUpdateTicks - sectorDrawTicks - wallDrawTicks;
            LOG_F(INFO, "Polymer slow traversal: sectors=%d walls=%d update=%.1fms sectorDraw=%.1fms wallDraw=%.1fms other=%.1fms",
                  front, wallDrawCount, ms(sectorUpdateTicks), ms(sectorDrawTicks), ms(wallDrawTicks), ms(other));
        }
    }
#endif
    polymer_emptybuckets();

    // do the actual shaded drawing

    if (pr_buckets)
    {
        overridematerial = 0xFFFFFFFF;

        //go through the sector queue again
        front = 0;
        while (front < back)
        {
            sec = (usectorptr_t)&sector[sectorqueue[front]];

            polymer_drawsector(sectorqueue[front], 0);

            i = 0;
            while (i < sec->wallnum)
            {
                polymer_drawwall(sectorqueue[front], sec->wallptr + i);

                i++;
            }

            front++;
        }
    }

#if defined(POLYMER_FRAME_PROFILE) && DIAGNOSTICS
    uint64_t const profilePortalsBegin = measureView ? timerGetNanoTicks() : 0;
#endif
#ifdef __ANDROID__
    if (mirrorcount && !polymer_prepareMirrorTarget())
    {
#if defined(EDUKE_ANDROID_VOIDSW) && DIAGNOSTICS
        if (!swMirrorTrace.target && AndroidProbeEnabled())
        {
            swMirrorTrace.target = true;
            LOG_F(INFO, "SW mirror init=%u wall=%d target unavailable cachedStatus=0x%x view=%dx%d",
                  mirrorProbe.generation, int(mirrorlist[0].wallnum), unsigned(androidMirrorTargetStatus), xdim, ydim);
        }
#endif
        mirrorcount = 0; // The ordinary surface was already drawn.
    }
#endif
    i = mirrorcount-1;
    while (i >= 0)
    {
#if defined(POLYMER_FRAME_PROFILE) && DIAGNOSTICS
        uint64_t const profilePortalViewBegin = measureView ? timerGetNanoTicks() : 0;
#endif
        GLint parentFramebuffer = 0;
        auto *const parentSkyModelview = curskymodelviewmatrix;
        auto const parentViewAngle = viewangle;
        auto const parentGlobalAngle = qglobalang;
        glGetIntegerv(GL_FRAMEBUFFER_BINDING_EXT, &parentFramebuffer);
#ifdef __ANDROID__
        glFlush();
#endif
#if defined(__ANDROID__) && DIAGNOSTICS
        bool const reportMirrorPass = AndroidProbeEnabled() && !mirrorProbe.pass;
        GLint probeX = -1, probeY = -1;
        GLubyte probeReflection[4] = {}, probeBefore[4] = {}, probeAfter[4] = {};
        if (reportMirrorPass && mirrorlist[i].plane->vertcount == 4)
        {
            // Project a point inside the actual mirror, not an arbitrary viewport point.
            auto const *verts = mirrorlist[i].plane->buffer;
            GLfloat world[4] = {}, eye[4] = {}, clip[4] = {};
            for (int v = 0; v < 4; ++v)
            {
                world[0] += verts[v].x * .25f;
                world[1] += verts[v].y * .25f;
                world[2] += verts[v].z * .25f;
            }
            world[3] = 1.f;
            GLint viewport[4];
            GLfloat model[16], projection[16];
            glGetIntegerv(GL_VIEWPORT, viewport);
            glGetFloatv(GL_MODELVIEW_MATRIX, model);
            glGetFloatv(GL_PROJECTION_MATRIX, projection);
            for (int row = 0; row < 4; ++row)
                for (int col = 0; col < 4; ++col)
                    eye[row] += model[col*4+row] * world[col];
            for (int row = 0; row < 4; ++row)
                for (int col = 0; col < 4; ++col)
                    clip[row] += projection[col*4+row] * eye[col];
            if (clip[3] > 0.f && fabsf(clip[0]) < clip[3] &&
                fabsf(clip[1]) < clip[3] && fabsf(clip[2]) < clip[3])
            {
                int const x = viewport[0] + int((clip[0]/clip[3]+1.f)*.5f*viewport[2]);
                int const y = viewport[1] + int((clip[1]/clip[3]+1.f)*.5f*viewport[3]);
                if (x >= 0 && y >= 0 && x < prrts[0].xdim && y < prrts[0].ydim)
                {
                    probeX = x;
                    probeY = y;
                    glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, probeBefore);
                }
            }
        }
#endif
        glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, prrts[0].fbo);
#if defined(__ANDROID__) && DIAGNOSTICS
        bool sampleMirror = false;
        GLubyte mirrorBefore[5][4] = {};
        int mirrorSampleX[5] = {}, mirrorSampleY[5] = {};
        if (reportMirrorPass)
        {
            mirrorProbe.pass = true;
            mirrorProbe.counting = true;
            mirrorProbe.sectors = 0;
            auto const status = androidMirrorTargetStatus;
            sampleMirror = status == GL_FRAMEBUFFER_COMPLETE_EXT && prrts[0].xdim > 0 && prrts[0].ydim > 0;
            LOG_F(INFO, "Polymer reflection init=%u wall=%d sector=%d fboStatus=0x%x target=%dx%d view=%dx%d",
                  mirrorProbe.generation, mirrorlist[i].wallnum, mirrorlist[i].sectnum, unsigned(status),
                  prrts[0].xdim, prrts[0].ydim, xdim, ydim);
        }
#endif
        glPushAttrib(GL_VIEWPORT_BIT);
        glViewport(windowxy1.x, ydim-(windowxy2.y+1),windowxy2.x-windowxy1.x+1, windowxy2.y-windowxy1.y+1);

#ifdef __ANDROID__
        GLboolean colorWrite[4], depthWrite;
        glGetBooleanv(GL_COLOR_WRITEMASK, colorWrite);
        glGetBooleanv(GL_DEPTH_WRITEMASK, &depthWrite);
        bool const scissor = glIsEnabled(GL_SCISSOR_TEST);
        if (scissor)
            glDisable(GL_SCISSOR_TEST);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glDepthMask(GL_TRUE);
#endif
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
#ifdef __ANDROID__
        glDepthMask(depthWrite);
        glColorMask(colorWrite[0], colorWrite[1], colorWrite[2], colorWrite[3]);
        if (scissor)
            glEnable(GL_SCISSOR_TEST);
#endif
#if defined(__ANDROID__) && DIAGNOSTICS
        if (sampleMirror)
        {
            static constexpr int columns[] = {2,1,3,1,3}, rows[] = {2,1,1,3,3};
            int const width = windowxy2.x - windowxy1.x + 1, height = windowxy2.y - windowxy1.y + 1;
            for (int sample = 0; sample < 5; ++sample)
            {
                mirrorSampleX[sample] = clamp(windowxy1.x + width*columns[sample]/4, 0, prrts[0].xdim-1);
                mirrorSampleY[sample] = clamp(ydim-windowxy2.y-1 + height*rows[sample]/4, 0, prrts[0].ydim-1);
                glReadPixels(mirrorSampleX[sample], mirrorSampleY[sample], 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, mirrorBefore[sample]);
            }
        }
#endif

        Bmemcpy(localskymodelviewmatrix, curskymodelviewmatrix, sizeof(GLfloat) * 16);
        curskymodelviewmatrix = localskymodelviewmatrix;

        glMatrixMode(GL_MODELVIEW);
        glPushMatrix();

        GLdouble const plane[4] = { mirrorlist[i].plane->plane[0],
                                    mirrorlist[i].plane->plane[1],
                                    mirrorlist[i].plane->plane[2],
                                    mirrorlist[i].plane->plane[3] };

        glClipPlane(GL_CLIP_PLANE0, plane);
        polymer_inb4mirror(mirrorlist[i].plane->buffer, mirrorlist[i].plane->plane);
        SWITCH_CULL_DIRECTION;
        //buildgl_setEnabled(GL_CLIP_PLANE0);

        if (mirrorlist[i].wallnum >= 0)
            renderPrepareMirror(globalposx, globalposy, globalposz, qglobalang, qglobalhoriz,
                                mirrorlist[i].wallnum, &gx, &gy, &viewangle);

        gx = globalposx;
        gy = globalposy;
        gz = globalposz;

        // map the player pos from build to polymer
        px = globalposy;
        py = -globalposz / 16;
        pz = -globalposx;

        // calculate new player position on the other side of the mirror
        // this way the basic build visibility shit can be used (wallvisible)
        coeff = mirrorlist[i].plane->plane[0] * px +
                mirrorlist[i].plane->plane[1] * py +
                mirrorlist[i].plane->plane[2] * pz +
                mirrorlist[i].plane->plane[3];

        coeff /= (float)(mirrorlist[i].plane->plane[0] * mirrorlist[i].plane->plane[0] +
                         mirrorlist[i].plane->plane[1] * mirrorlist[i].plane->plane[1] +
                         mirrorlist[i].plane->plane[2] * mirrorlist[i].plane->plane[2]);

        px = (int32_t)(-coeff*mirrorlist[i].plane->plane[0]*2 + px);
        py = (int32_t)(-coeff*mirrorlist[i].plane->plane[1]*2 + py);
        pz = (int32_t)(-coeff*mirrorlist[i].plane->plane[2]*2 + pz);

        // map back from polymer to build
        set_globalpos(-pz, px, -py * 16);

        mirrors[depth++] = mirrorlist[i];
        polymer_displayrooms(mirrorlist[i].sectnum);
#if defined(POLYMER_FRAME_PROFILE) && DIAGNOSTICS
        if (measureView) profilePortalDraw += timerGetNanoTicks() - profilePortalViewBegin;
#endif
        depth--;
#if defined(__ANDROID__) && DIAGNOSTICS
        if (reportMirrorPass)
        {
            mirrorProbe.counting = false;
            LOG_F(INFO, "Polymer reflection init=%u submitted sectors=%u", mirrorProbe.generation, mirrorProbe.sectors);
        }
        if (sampleMirror)
        {
            if (probeX >= 0)
                glReadPixels(probeX, probeY, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, probeReflection);
            int changed = 0, nonblack = 0;
            for (int sample = 0; sample < 5; ++sample)
            {
                GLubyte pixel[4] = {};
                glReadPixels(mirrorSampleX[sample], mirrorSampleY[sample], 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
                changed += Bmemcmp(pixel, mirrorBefore[sample], 3) != 0;
                nonblack += (pixel[0] | pixel[1] | pixel[2]) != 0;
            }
            LOG_F(INFO, "Polymer reflection init=%u FBO samples changed=%d/5 nonblack=%d/5", mirrorProbe.generation, changed, nonblack);
        }
#endif

        cursectormasks = localsectormasks;
        cursectormaskcount = localsectormaskcount;
        curskymodelviewmatrix = parentSkyModelview;
        viewangle = parentViewAngle;
        set_globalang(parentGlobalAngle);

        set_globalpos(gx, gy, gz);

        buildgl_setDisabled(GL_CLIP_PLANE0);
        SWITCH_CULL_DIRECTION;
        glMatrixMode(GL_MODELVIEW);
        glPopMatrix();

        glPopAttrib();
#ifdef __ANDROID__
        glFlush();
#endif
        glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, parentFramebuffer);

#if defined(__ANDROID__) && DIAGNOSTICS
        if (reportMirrorPass)
        {
            GLint viewport[4], framebuffer, depthFunction;
            GLboolean colorMask[4], depthMask;
            GLfloat modelview[16];
            glGetIntegerv(GL_VIEWPORT, viewport);
            glGetIntegerv(GL_FRAMEBUFFER_BINDING_EXT, &framebuffer);
            glGetIntegerv(GL_DEPTH_FUNC, &depthFunction);
            glGetBooleanv(GL_COLOR_WRITEMASK, colorMask);
            glGetBooleanv(GL_DEPTH_WRITEMASK, &depthMask);
            glGetFloatv(GL_MODELVIEW_MATRIX, modelview);
            float matrixDelta = 0.f;
            for (int element = 0; element < 16; ++element)
                matrixDelta = max(matrixDelta, fabsf(modelview[element] - curmodelviewmatrix[element]));
            LOG_F(INFO, "Polymer mirror init=%u compose fbo=%d/%d viewport=%d,%d %dx%d modelDelta=%.6f rgba=%d%d%d%d depthWrite=%d depthTest=%d func=0x%x",
                  mirrorProbe.generation, framebuffer, parentFramebuffer, viewport[0], viewport[1], viewport[2], viewport[3],
                  matrixDelta, colorMask[0], colorMask[1], colorMask[2], colorMask[3], depthMask,
                  int(glIsEnabled(GL_DEPTH_TEST)), unsigned(depthFunction));
        }
#endif
        mirrorlist[i].plane->material.mirrormap = prrts[0].color;
#if defined(__ANDROID__) && DIAGNOSTICS
        if (sampleMirror && probeX >= 0)
            mirrorBaseProbe = { mirrorlist[i].plane, probeX, probeY };
#endif
#if defined(__ANDROID__) && defined(EDUKE_ANDROID_VOIDSW)
        // The scene is already lit inside the reflection target.
        // Do not add or overwrite it with the placeholder wall's light passes.
        auto *const reflectedPlane = mirrorlist[i].plane;
        auto const savedLightCount = reflectedPlane->lightcount;
        if (mirrorlist[i].wallnum >= 0 && SW_PolymerWallMirror(mirrorlist[i].wallnum))
            reflectedPlane->lightcount = 0;
#endif
        polymer_drawplane(mirrorlist[i].plane);
#if defined(__ANDROID__) && defined(EDUKE_ANDROID_VOIDSW)
        reflectedPlane->lightcount = savedLightCount;
#endif
        mirrorlist[i].plane->material.mirrormap = 0;
#if defined(__ANDROID__) && DIAGNOSTICS
        mirrorBaseProbe = {};
        if (sampleMirror && probeX >= 0)
        {
            glReadPixels(probeX, probeY, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, probeAfter);
            LOG_F(INFO, "Polymer mirror init=%u wall=%d pixel=%d,%d reflection=%u,%u,%u before=%u,%u,%u after=%u,%u,%u",
                  mirrorProbe.generation, mirrorlist[i].wallnum, probeX, probeY,
                  unsigned(probeReflection[0]), unsigned(probeReflection[1]), unsigned(probeReflection[2]),
                  unsigned(probeBefore[0]), unsigned(probeBefore[1]), unsigned(probeBefore[2]),
                  unsigned(probeAfter[0]), unsigned(probeAfter[1]), unsigned(probeAfter[2]));
        }
        else if (reportMirrorPass)
            LOG_F(INFO, "Polymer mirror init=%u wall=%d no interior pixel sampled",
                  mirrorProbe.generation, mirrorlist[i].wallnum);
#endif

        i--;
    }

#if defined(POLYMER_FRAME_PROFILE) && DIAGNOSTICS
    if (measureView && depth == 0)
    {
        static uint64_t mainTicks, portalTicks, portalDrawTicks, surfacesTicks;
        static unsigned frames, portals;
        mainTicks += profilePortalsBegin - profileStart;
        portalTicks += timerGetNanoTicks() - profilePortalsBegin;
        portalDrawTicks += profilePortalDraw;
        surfacesTicks += sectorDrawTicks + wallDrawTicks;
        portals += mirrorcount;
        if (++frames == 120)
        {
            double const toMs = 1000.0 / (timerGetNanoTickRate() * frames);
            LOG_F(INFO, "Polymer frame profile: main=%.2f ms surfaces=%.2f ms portals=%.2f ms linkedView=%.2f ms views=%.2f",
                  mainTicks * toMs, surfacesTicks * toMs, portalTicks * toMs, portalDrawTicks * toMs, double(portals) / frames);
            mainTicks = portalTicks = portalDrawTicks = surfacesTicks = 0;
            frames = portals = 0;
        }
    }
#endif
    spritesortcnt = localspritesortcnt;
    Bmemcpy(tsprite, localtsprite, sizeof(tspritetype) * spritesortcnt);
    maskwallcnt = localmaskwallcnt;
    Bmemcpy(maskwall, localmaskwall, sizeof(int16_t) * maskwallcnt);

    if (depth)
    {
        set_globalang(viewangle);

        if (mirrors[depth - 1].plane)
            display_mirror = 1;
        polymer_animatesprites();
#ifdef __ANDROID__
        // A null plane denotes a light depth pass, never a mirror or camera.
        // Game animation may have removed the first-person body. Restore only
        // its temporary render copy, retaining the original owner for models.
        if (!mirrors[depth-1].plane && androidShadowSprite >= 0)
        {
            int const self = androidShadowSprite;
            int slot = -1;
            for (int n=0; n<spritesortcnt; ++n)
                if (tsprite[n].owner == self) { slot=n; break; }
            if (!pr_playerShadow)
            {
                if (slot >= 0) tsprite[slot].clipdist |= TSPR_FLAGS_NO_SHADOW;
            }
            else if (slot >= 0 || spritesortcnt < MAXSPRITESONSCREEN)
            {
                bool const missing = slot < 0;
                if (missing) slot = spritesortcnt++;
                auto &body = tsprite[slot];
                if (missing || body.owner != self || !body.xrepeat || !body.yrepeat)
                    renderMakeTSpriteFromSprite(&body, self);
                body.cstat &= ~32768;
                body.clipdist &= ~TSPR_FLAGS_NO_SHADOW;
                body.clipdist |= TSPR_FLAGS_INVISIBLE_WITH_SHADOW;
            }
        }
#endif
        if (mirrors[depth - 1].plane)
            display_mirror = 0;

        buildgl_setDisabled(GL_CULL_FACE);
        renderDrawMasks();
        buildgl_setEnabled(GL_CULL_FACE);
    }
#ifdef __ANDROID__
    if (mirrorProjectionLoaded)
    {
        glMatrixMode(GL_PROJECTION);
        glPopMatrix();
        glMatrixMode(GL_MODELVIEW);
    }
#endif
    curmodelviewmatrix = parentModelview;
}

static void         polymer_emptybuckets(void)
{
    _prbucket *bucket = prbuckethead;

    if (pr_buckets == 0)
        return;

    buildgl_bindBuffer(GL_ARRAY_BUFFER, prmapvbo);
    glVertexPointer(3, GL_FLOAT, sizeof(_prvert), NULL);
    glTexCoordPointer(2, GL_FLOAT, sizeof(_prvert), (GLvoid *)(3 * sizeof(GLfloat)));

    buildgl_bindBuffer(GL_ELEMENT_ARRAY_BUFFER, prindexringvbo);

    uint32_t indexcount = 0;
    while (bucket != NULL)
    {
        indexcount += bucket->count;

        bucket = bucket->next;
    }

    // ensure space in index ring, wrap otherwise
    if (indexcount + prindexringoffset >= (unsigned)prindexringsize)
    {
        glUnmapBuffer(GL_ELEMENT_ARRAY_BUFFER);
        prindexring = (GLuint *)glMapBufferRange(GL_ELEMENT_ARRAY_BUFFER, 0, prindexringsize * sizeof(GLuint), GL_MAP_INVALIDATE_BUFFER_BIT | prindexringmapflags);
        prindexringoffset = 0;
    }

    // put indices in the ring, all at once
    bucket = prbuckethead;

    while (bucket != NULL)
    {
        if (bucket->count == 0)
        {
            bucket = bucket->next;
            continue;
        }

        memcpy(&prindexring[prindexringoffset], bucket->indices, bucket->count * sizeof(GLuint));

        bucket->indiceoffset = (GLuint*)(prindexringoffset * sizeof(GLuint));

        prindexringoffset += bucket->count;

        bucket = bucket->next;
    }

    bucket = prbuckethead;

    while (bucket != NULL)
    {
        if (bucket->count == 0)
        {
            bucket = bucket->next;
            continue;
        }

        int32_t materialbits = polymer_bindmaterial(&bucket->material, NULL, 0);
        glDrawElements(GL_TRIANGLES, bucket->count, GL_UNSIGNED_INT, bucket->indiceoffset);

        polymer_unbindmaterial(materialbits);

        bucket->count = 0;

        bucket = bucket->next;
    }

    buildgl_bindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    buildgl_bindBuffer(GL_ARRAY_BUFFER, 0);

    prcanbucket = 0;
}

#ifdef __ANDROID__
#include "android_polymer_bucket_key.h"
#endif
static hashtable_t h_buckets      = { 2048, NULL };

static _prbucket*   polymer_findbucket(int16_t tilenum, char pal)
{
    char propstr[16];

#ifdef __ANDROID__
    AndroidPolymerBucketKey(propstr, tilenum, pal);
#else
    Bsprintf(propstr, "%d_%d", tilenum, pal);
#endif

    _prbucket *bucketptr = (_prbucket *)(prbuckethead ? hash_find(&h_buckets, propstr) : -1);

    // no buckets or no bucket found, create one
    if ((intptr_t)bucketptr == -1)
    {
        bucketptr = (_prbucket *)Xmalloc(sizeof (_prbucket));

        if (h_buckets.items == NULL)
            hash_init(&h_buckets);

        // insert, since most likely to use same pattern next frame
        // will need to reorder by MRU first every once in a while
        // or move to hashing lookup
        bucketptr->next = prbuckethead;
        prbuckethead = bucketptr;

        bucketptr->tilenum = tilenum;
        bucketptr->pal = pal;

        bucketptr->invalidmaterial = 1;

        bucketptr->count = 0;
        bucketptr->buffersize = 1024;
        bucketptr->indices = (GLuint *)Xmalloc(bucketptr->buffersize * sizeof(GLuint));

        hash_add(&h_buckets, propstr, (intptr_t)bucketptr, 1);
    }

    return bucketptr;
}

static void         polymer_bucketplane(_prplane* plane)
{
    _prbucket *bucketptr = plane->bucket;
    uint32_t neededindicecount;
    int32_t i;

    // we don't keep buffers for quads
    neededindicecount = (plane->indicescount == 0) ? 6 : plane->indicescount;

    // ensure size
    while (bucketptr->count + neededindicecount >= bucketptr->buffersize)
    {
        bucketptr->buffersize *= 2;
        bucketptr->indices = (GLuint *)Xrealloc(bucketptr->indices, bucketptr->buffersize * sizeof(GLuint));
    }

    // queue indices
    i = 0;

    if (plane->indicescount > 0)
    {
        while (i < plane->indicescount)
            bucketptr->indices[bucketptr->count++] = plane->indices[i++] + plane->mapvbo_vertoffset;
    }
    else
    {
        static const uint32_t quadindices[6] = { 0, 1, 2, 0, 2, 3 };

        while (i < 6)
            bucketptr->indices[bucketptr->count++] = quadindices[i++] + plane->mapvbo_vertoffset;
    }
}

static FORCE_INLINE _prprograminfo *polymer_getprogram(int32_t materialbits)
{
    intptr_t progptr = inthash_find(&prprogramtable, materialbits);
    return (progptr != -1) ? (_prprograminfo *)progptr : polymer_compileprogram(materialbits);
}

static void         polymer_drawplane(_prplane* plane)
{
    int32_t         materialbits;

    if (pr_nullrender >= 1) return;

    // debug code for drawing plane inverse TBN
//     glDisable(GL_TEXTURE_2D);
//     glBegin(GL_LINES);
//     glColor4f(1.0, 0.0, 0.0, 1.0);
//     glVertex3f(plane->buffer[0],
//                 plane->buffer[1],
//                 plane->buffer[2]);
//     glVertex3f(plane->buffer[0] + plane->t[0] * 50,
//                 plane->buffer[1] + plane->t[1] * 50,
//                 plane->buffer[2] + plane->t[2] * 50);
//     glColor4f(0.0, 1.0, 0.0, 1.0);
//     glVertex3f(plane->buffer[0],
//                 plane->buffer[1],
//                 plane->buffer[2]);
//     glVertex3f(plane->buffer[0] + plane->b[0] * 50,
//                 plane->buffer[1] + plane->b[1] * 50,
//                 plane->buffer[2] + plane->b[2] * 50);
//     glColor4f(0.0, 0.0, 1.0, 1.0);
//     glVertex3f(plane->buffer[0],
//                 plane->buffer[1],
//                 plane->buffer[2]);
//     glVertex3f(plane->buffer[0] + plane->n[0] * 50,
//                 plane->buffer[1] + plane->n[1] * 50,
//                 plane->buffer[2] + plane->n[2] * 50);
//     glEnd();
//     glEnable(GL_TEXTURE_2D);

    // debug code for drawing plane normals
//     glDisable(GL_TEXTURE_2D);
//     glBegin(GL_LINES);
//     glColor4f(1.0, 1.0, 1.0, 1.0);
//     glVertex3f(plane->buffer[0],
//                 plane->buffer[1],
//                 plane->buffer[2]);
//     glVertex3f(plane->buffer[0] + plane->plane[0] * 50,
//                 plane->buffer[1] + plane->plane[1] * 50,
//                 plane->buffer[2] + plane->plane[2] * 50);
//     glEnd();
//     glEnable(GL_TEXTURE_2D);

    if (pr_buckets && prcanbucket && plane->bucket)
    {
        polymer_bucketplane(plane);
        return;
    }

    glNormal3f((float)(plane->plane[0]), (float)(plane->plane[1]), (float)(plane->plane[2]));

    GLuint planevbo;
    GLintptr geomfbooffset;

    if (plane->mapvbo_vertoffset != (uint32_t)-1)
    {
#ifdef __ANDROID__
        // Map geometry already lives in CPU arrays. GL4ES consumes it at draw time.
        planevbo = 0;
        geomfbooffset = 0;
#else
        planevbo = prmapvbo;
        geomfbooffset = plane->mapvbo_vertoffset * sizeof(_prvert);
#endif
    }
    else
    {
        planevbo = plane->vbo;
        geomfbooffset = 0;
    }

    if (planevbo)
    {
        buildgl_bindBuffer(GL_ARRAY_BUFFER, planevbo);
        glVertexPointer(3, GL_FLOAT, sizeof(_prvert), (GLvoid *)(geomfbooffset));
        glTexCoordPointer(2, GL_FLOAT, sizeof(_prvert), (GLvoid *)(geomfbooffset + (3 * sizeof(GLfloat))));
        if (plane->indices)
            buildgl_bindBuffer(GL_ELEMENT_ARRAY_BUFFER, plane->ivbo);
    } else {
        // A preceding batched plane may have retained its VBO bindings.
        buildgl_bindBuffer(GL_ARRAY_BUFFER, 0);
        buildgl_bindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
        glVertexPointer(3, GL_FLOAT, sizeof(_prvert), &plane->buffer->x);
        glTexCoordPointer(2, GL_FLOAT, sizeof(_prvert), &plane->buffer->u);
    }

    curlight = 0;
    do {
#ifdef __ANDROID__
        AndroidLightScissorPass lightScissor(curlight > 0 && curlight < plane->lightcount ? plane->lights[curlight] : -1);
#endif
        materialbits = polymer_bindmaterial(&plane->material, plane->lights, plane->lightcount);
        auto &prprogram = *polymer_getprogram(materialbits);

        if (materialbits & (1 << PR_BIT_NORMAL_MAP))
        {
            glVertexAttrib3fv(prprogram.attrib_T, &plane->tbn[0][0]);
            glVertexAttrib3fv(prprogram.attrib_B, &plane->tbn[1][0]);
            glVertexAttrib3fv(prprogram.attrib_N, &plane->tbn[2][0]);
        }

        if (plane->indices)
        {
            if (planevbo)
                glDrawElements(GL_TRIANGLES, plane->indicescount, GL_UNSIGNED_SHORT, NULL);
            else
                glDrawElements(GL_TRIANGLES, plane->indicescount, GL_UNSIGNED_SHORT, plane->indices);
        } else
#ifdef __ANDROID__
            glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
#else
            glDrawArrays(GL_QUADS, 0, 4);
#endif

#if defined(__ANDROID__) && DIAGNOSTICS
        // Compare the base draw with the same pixel after subsequent light passes.
        if (mirrorBaseProbe.plane == plane && curlight == 0)
        {
            GLint const x = mirrorBaseProbe.x, y = mirrorBaseProbe.y;
            GLint box[4] = {}, equation = 0, func = 0;
            GLubyte pixel[4] = {};
            glGetIntegerv(GL_SCISSOR_BOX, box);
            glGetIntegerv(GL_BLEND_EQUATION, &equation);
            glGetIntegerv(GL_DEPTH_FUNC, &func);
            glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
            LOG_F(INFO, "Polymer mirror init=%u base=%u,%u,%u uv=%.5f,%.5f bits=0x%x lights=%d depth=%d/0x%x alpha=%d blend=%d/0x%x cull=%d scissor=%d inside=%d",
                  mirrorProbe.generation, unsigned(pixel[0]), unsigned(pixel[1]), unsigned(pixel[2]),
                  (x+.5f)/prrts[0].xdim, (y+.5f)/prrts[0].ydim, unsigned(materialbits), int(plane->lightcount),
                  int(glIsEnabled(GL_DEPTH_TEST)), unsigned(func), int(glIsEnabled(GL_ALPHA_TEST)),
                  int(glIsEnabled(GL_BLEND)), unsigned(equation), int(glIsEnabled(GL_CULL_FACE)),
                  int(glIsEnabled(GL_SCISSOR_TEST)), int(x >= box[0] && x < box[0]+box[2] && y >= box[1] && y < box[1]+box[3]));
        }
#endif
        polymer_unbindmaterial(materialbits);

        if (plane->lightcount && (!depth || mirrors[depth-1].plane))
            prlights[plane->lights[curlight]].flags.isinview = 1;

        curlight++;
    } while ((curlight < plane->lightcount) && (curlight < pr_maxlightpasses) && (!depth || mirrors[depth-1].plane));

    if (planevbo
#ifdef __ANDROID__
        && androidMaterialBatchDepth == 0
#endif
       )
    {
        buildgl_bindBuffer(GL_ARRAY_BUFFER, 0);
        if (plane->indices)
            buildgl_bindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    }
}

static inline void  polymer_inb4mirror(_prvert* buffer, const GLfloat* plane)
{
    float           pv;
    float           reflectionmatrix[16];

    pv = buffer->x * plane[0] +
         buffer->y * plane[1] +
         buffer->z * plane[2];

    reflectionmatrix[0] = 1 - (2 * plane[0] * plane[0]);
    reflectionmatrix[1] = -2 * plane[0] * plane[1];
    reflectionmatrix[2] = -2 * plane[0] * plane[2];
    reflectionmatrix[3] = 0;

    reflectionmatrix[4] = -2 * plane[0] * plane[1];
    reflectionmatrix[5] = 1 - (2 * plane[1] * plane[1]);
    reflectionmatrix[6] = -2 * plane[1] * plane[2];
    reflectionmatrix[7] = 0;

    reflectionmatrix[8] = -2 * plane[0] * plane[2];
    reflectionmatrix[9] = -2 * plane[1] * plane[2];
    reflectionmatrix[10] = 1 - (2 * plane[2] * plane[2]);
    reflectionmatrix[11] = 0;

    reflectionmatrix[12] = 2 * pv * plane[0];
    reflectionmatrix[13] = 2 * pv * plane[1];
    reflectionmatrix[14] = 2 * pv * plane[2];
    reflectionmatrix[15] = 1;

    glMultMatrixf(reflectionmatrix);

    glPushMatrix();
    glLoadMatrixf(curskymodelviewmatrix);
    glMultMatrixf(reflectionmatrix);
    glGetFloatv(GL_MODELVIEW_MATRIX, curskymodelviewmatrix);
    glPopMatrix();
}

static void         polymer_animatesprites(void)
{
    if (asi.animatesprites)
        asi.animatesprites(globalposx, globalposy, globalposz, fix16_to_int(viewangle), asi.smoothratio);
}

static void         polymer_freeboard(void)
{
#if defined(__ANDROID__) && defined(EDUKE_ANDROID_VOIDSW) && defined(EDUKE_TEST_SW_3338_PADDED_ART)
    polymer_invalidate3338PaddedArt();
#endif
    int32_t         i;

    i = 0;
    while (i < MAXSECTORS)
    {
        if (prsectors[i])
        {
            Xfree(prsectors[i]->verts);
            Xfree(prsectors[i]->floor.buffer);
            Xfree(prsectors[i]->ceil.buffer);
            Xfree(prsectors[i]->floor.indices);
            Xfree(prsectors[i]->ceil.indices);
            if (prsectors[i]->ceil.vbo) glDeleteBuffers(1, &prsectors[i]->ceil.vbo);
            if (prsectors[i]->ceil.ivbo) glDeleteBuffers(1, &prsectors[i]->ceil.ivbo);
            if (prsectors[i]->floor.vbo) glDeleteBuffers(1, &prsectors[i]->floor.vbo);
            if (prsectors[i]->floor.ivbo) glDeleteBuffers(1, &prsectors[i]->floor.ivbo);

            DO_FREE_AND_NULL(prsectors[i]);
        }

        i++;
    }

    i = 0;
    while (i < MAXWALLS)
    {
        if (prwalls[i])
        {
            Xfree(prwalls[i]->bigportal);
            Xfree(prwalls[i]->mask.buffer);
            Xfree(prwalls[i]->over.buffer);
            // Xfree(prwalls[i]->cap);
            Xfree(prwalls[i]->wall.buffer);
            if (prwalls[i]->wall.vbo) glDeleteBuffers(1, &prwalls[i]->wall.vbo);
            if (prwalls[i]->over.vbo) glDeleteBuffers(1, &prwalls[i]->over.vbo);
            if (prwalls[i]->mask.vbo) glDeleteBuffers(1, &prwalls[i]->mask.vbo);
            if (prwalls[i]->stuffvbo) glDeleteBuffers(1, &prwalls[i]->stuffvbo);

            DO_FREE_AND_NULL(prwalls[i]);
        }

        i++;
    }

    i = 0;
    while (i < MAXSPRITES+MAXUNIQHUDID)
    {
        if (prsprites[i])
        {
            if (prsprites[i]->plane.vbo) glDeleteBuffers(1, &prsprites[i]->plane.vbo);
            DO_FREE_AND_NULL(prsprites[i]);
        }

        i++;
    }

    i = 0;
    while (i < MAXTILES)
    {
        polymer_invalidateartmap(i);
        i++;
    }

    i = 0;
    while (i < MAXBASEPALS)
    {
        if (prbasepalmaps[i])
        {
            glDeleteTextures(1, &prbasepalmaps[i]);
            prbasepalmaps[i] = 0;
        }

        i++;
    }

#ifdef __ANDROID__
    for(int base=0;base<MAXBASEPALS;++base) for(int pal=0;pal<MAXPALOOKUPS;++pal)
        if(androidPackedPalettes[base][pal]) {
            glDeleteTextures(1,&androidPackedPalettes[base][pal]);
            androidPackedPalettes[base][pal]=0;
        }
    androidPackedPaletteBytes=0;
#endif
    i = 0;
    while (i < MAXPALOOKUPS)
    {
        if (prlookups[i])
        {
            glDeleteTextures(1, &prlookups[i]);
            prlookups[i] = 0;
        }

        i++;
    }
}

// SECTORS
static int32_t      polymer_initsector(int16_t sectnum)
{
    usectorptr_t sec;
    _prsector*      s;

    if (pr_verbosity >= 3) VLOG_F(LOG_PR, "Initializing sector %i", sectnum);

    sec = (usectorptr_t)&sector[sectnum];
    s = (_prsector *)Xcalloc(1, sizeof(_prsector));

    s->verts = (GLfloat *)Xcalloc(sec->wallnum, sizeof(GLfloat) * 3);
    s->floor.buffer = (_prvert *)Xcalloc(sec->wallnum, sizeof(_prvert));
    s->floor.vertcount = sec->wallnum;
    s->ceil.buffer = (_prvert *)Xcalloc(sec->wallnum, sizeof(_prvert));
    s->ceil.vertcount = sec->wallnum;

    glGenBuffers(1, &s->floor.vbo);
    glGenBuffers(1, &s->ceil.vbo);
    glGenBuffers(1, &s->floor.ivbo);
    glGenBuffers(1, &s->ceil.ivbo);

    buildgl_bindBuffer(GL_ARRAY_BUFFER, s->floor.vbo);
    glBufferData(GL_ARRAY_BUFFER, sec->wallnum * sizeof(GLfloat) * 5, NULL, mapvbousage);

    buildgl_bindBuffer(GL_ARRAY_BUFFER, s->ceil.vbo);
    glBufferData(GL_ARRAY_BUFFER, sec->wallnum * sizeof(GLfloat) * 5, NULL, mapvbousage);

    buildgl_bindBuffer(GL_ARRAY_BUFFER, 0);

    s->flags.empty = 1; // let updatesector know that everything needs to go

    prsectors[sectnum] = s;

    if (pr_verbosity >= 2) VLOG_F(LOG_PR, "Initialized sector %i.", sectnum);

    return 1;
}

#define NBYTES_SECTOR_CEILINGSTAT_THROUGH_VISIBILITY \
    (offsetof(sectortype, visibility)+sizeof(sector[0].visibility) - offsetof(sectortype, ceilingstat))

static int32_t      polymer_updatesector(int16_t sectnum)
{
    if (pr_nullrender >= 3) return 0;

    _prsector *s = prsectors[sectnum];

    if (s == NULL)
    {
        if (pr_verbosity >= 1) VLOG_F(LOG_PR, "Can't update uninitialized sector %i.", sectnum);
        return -1;
    }
    auto sec = (usectorptr_t)&sector[sectnum];

    float secangsin = 2;
    float secangcos = 2;
    float relscalefactorfloor = 0.f;
    float relscalefactorceil = 0.f;

    int32_t needfloor = 0;
    int32_t wallinvalidate = 0;

    // geometry
    auto wal = (uwallptr_t)&wall[sec->wallptr];
    int i = 0;

    do
    {
        if ((-wal->x != Blrintf(s->verts[(i*3)+2])))
        {
            s->verts[(i*3)+2] = s->floor.buffer[i].z = s->ceil.buffer[i].z = -(float)wal->x;
            needfloor = wallinvalidate = 1;
        }

        if ((wal->y != Blrintf(s->verts[i*3])))
        {
            s->verts[i*3] = s->floor.buffer[i].x = s->ceil.buffer[i].x = (float)wal->y;
            needfloor = wallinvalidate = 1;
        }

        i++;
        wal++;
    }
    while (i < sec->wallnum);

    if (needfloor ||
            (s->flags.empty) ||
            (sec->floorz != s->floorz) ||
            (sec->ceilingz != s->ceilingz) ||
            (sec->floorheinum != s->floorheinum) ||
            (sec->ceilingheinum != s->ceilingheinum) ||
            polymer_sector_planes::slopeActivationChanged(sec->floorstat, s->floorstat, sec->floorheinum) ||
            polymer_sector_planes::slopeActivationChanged(sec->ceilingstat, s->ceilingstat, sec->ceilingheinum))
    {
        wallinvalidate = 1;

        wal = (uwallptr_t)&wall[sec->wallptr];
        i = 0;

        int32_t ceilz, florz;

        while (i < sec->wallnum)
        {
            getzsofslope(sectnum, wal->x, wal->y, &ceilz, &florz);
            s->floor.buffer[i].y = -(float)(florz) * (1.f/16.f);
            s->ceil.buffer[i].y = -(float)(ceilz) * (1.f/16.f);

            i++;
            wal++;
        }

        s->floorz = sec->floorz;
        s->ceilingz = sec->ceilingz;
        s->floorheinum = sec->floorheinum;
        s->ceilingheinum = sec->ceilingheinum;
    }
    else if (sec->visibility != s->visibility)
        wallinvalidate = 1;

    int16_t floorpicnum = sec->floorpicnum;
    tileUpdatePicnum(&floorpicnum, sectnum);

    int16_t ceilingpicnum = sec->ceilingpicnum;
    tileUpdatePicnum(&ceilingpicnum, sectnum);

    if ((!s->flags.empty) && (!needfloor) &&
            (floorpicnum == s->floorpicnum_anim) &&
            (ceilingpicnum == s->ceilingpicnum_anim) &&
#ifdef USE_STRUCT_TRACKERS
            (s->trackedrev == sectorchanged[sectnum]))
#else
            !Bmemcmp(&s->ceilingstat, &sec->ceilingstat, NBYTES_SECTOR_CEILINGSTAT_THROUGH_VISIBILITY))
#endif
        goto attributes;

    if (((sec->floorstat & 64) || (sec->ceilingstat & 64)) &&
        ((secangcos == 2) && (secangsin == 2)))
    {
        // relative-aligned floors apparently have a scaling bug in classic related to length of firstwall
        // lifting polymost code to replicate here
        vec2_t const xy = { wall[wall[sec->wallptr].point2].x - wall[sec->wallptr].x,
                            wall[wall[sec->wallptr].point2].y - wall[sec->wallptr].y };

        float len = Bsqrtf(xy.x * xy.x + xy.y * xy.y);

        if (sec->floorstat & 2 || sec->ceilingstat & 2)
        {
            int i = krecipasm(nsqrtasm(uhypsq(xy.x,xy.y)));
            float relscalefactor = i * (1.f/1073741824.f) * len;

            if (sec->floorstat & 2)
                relscalefactorfloor = relscalefactor;

            if (sec->ceilingstat & 2)
                relscalefactorceil = relscalefactor;
        }

        if (!(sec->floorstat & 2) || !(sec->ceilingstat & 2))
        {
            int i = nsqrtasm(uhypsq(xy.x,xy.y)); if (i == 0) i = 1024; else i = tabledivide32(1048576, i);
            float relscalefactor = i * (1.f/1048576.f) * len;

            if (!(sec->floorstat & 2))
                relscalefactorfloor = relscalefactor;

            if (!(sec->ceilingstat & 2))
                relscalefactorceil = relscalefactor;
        }

        // now sanely compute relative firstwall angle
        float arctan = atan2f(xy.y, xy.x) + (M_PI / 2.f);
        secangcos    = cosf(arctan);
        secangsin    = sinf(arctan);
    }

    wal = (uwallptr_t)&wall[sec->wallptr];
    i = 0;
    while (i < sec->wallnum)
    {
        int j = 2;

        uint16_t curstat   = sec->floorstat;
        auto     curbuffer = s->floor.buffer;
        int16_t  curpicnum = floorpicnum;
        float currelscalefactor = relscalefactorfloor;
        uint8_t curxpanning = sec->floorxpanning;
        uint8_t  curypanning = sec->floorypanning;
        float tex, tey;
        float xpancoef, ypancoef;
        int32_t heidiff;

        while (j)
        {
            if (j == 1)
            {
                curstat   = sec->ceilingstat;
                curbuffer = s->ceil.buffer;
                curpicnum = ceilingpicnum;

                curxpanning = sec->ceilingxpanning;
                curypanning = sec->ceilingypanning;
                currelscalefactor = relscalefactorceil;
            }

            if (!waloff[curpicnum])
                tileLoad(curpicnum);

            // relative texturing
            if (curstat & 64)
            {
                xpancoef = (float)(wal->x - wall[sec->wallptr].x) * currelscalefactor;
                ypancoef = (float)(wall[sec->wallptr].y - wal->y) * currelscalefactor;

                tex = xpancoef * secangsin + ypancoef * secangcos;
                tey = xpancoef * secangcos - ypancoef * secangsin;
            } else {
                tex = wal->x;
                tey = -wal->y;
            }

            if ((curstat & (2+64)) == (2+64))
            {
                heidiff = (int32_t)(curbuffer[i].y - curbuffer[0].y);
                // don't forget the sign, tey could be negative with concave sectors
                if (tey >= 0)
                    tey = Bsqrtf((float)((tey * tey) + (heidiff * heidiff)));
                else
                    tey = -Bsqrtf((float)((tey * tey) + (heidiff * heidiff)));
            }

            if (curstat & 4)
                swapfloat(&tex, &tey);

            if (curstat & 16) tex = -tex;
            if (curstat & 32) tey = -tey;

            float const scalecoef = (curstat & 8) ? 8.0f : 16.0f;

            if (curxpanning)
            {
                xpancoef = (float)(pow2long[picsiz[curpicnum] & 15]);
                xpancoef *= (float)(curxpanning) / (256.0f * (float)(tilesiz[curpicnum].x));
            }
            else
                xpancoef = 0;

            if (curypanning)
            {
                ypancoef = (float)(pow2long[picsiz[curpicnum] >> 4]);
                ypancoef *= (float)(curypanning) / (256.0f * (float)(tilesiz[curpicnum].y));
            }
            else
                ypancoef = 0;

            curbuffer[i].u = (tex / (scalecoef * tilesiz[curpicnum].x)) + xpancoef;
            curbuffer[i].v = (tey / (scalecoef * tilesiz[curpicnum].y)) + ypancoef;

            j--;
        }
        i++;
        wal++;
    }

    s->floorxpanning   = sec->floorxpanning;
    s->ceilingxpanning = sec->ceilingxpanning;
    s->floorypanning   = sec->floorypanning;
    s->ceilingypanning = sec->ceilingypanning;

#ifdef USE_STRUCT_TRACKERS
    s->trackedrev = sectorchanged[sectnum];
#endif

    i = -1;

attributes:
    if (i == -1 || wallinvalidate)
    {
        if (pr_nullrender < 2)
        {
            /*buildgl_bindBuffer(GL_ARRAY_BUFFER, s->floor.vbo);
            glBufferSubData(GL_ARRAY_BUFFER, 0, sec->wallnum * sizeof(GLfloat)* 5, s->floor.buffer);
            buildgl_bindBuffer(GL_ARRAY_BUFFER, s->ceil.vbo);
            glBufferSubData(GL_ARRAY_BUFFER, 0, sec->wallnum * sizeof(GLfloat)* 5, s->ceil.buffer);
            */

            s->floor.mapvbo_vertoffset = sec->wallptr * 2;
            s->ceil.mapvbo_vertoffset = s->floor.mapvbo_vertoffset + sec->wallnum;

#ifndef __ANDROID__
            GLintptr sector_offset = s->floor.mapvbo_vertoffset * sizeof(_prvert);
            GLsizeiptr cur_sector_size = sec->wallnum * sizeof(_prvert);
            buildgl_bindBuffer(GL_ARRAY_BUFFER, prmapvbo);
            // floor
            glBufferSubData(GL_ARRAY_BUFFER, sector_offset, cur_sector_size, s->floor.buffer);
            // ceiling
            glBufferSubData(GL_ARRAY_BUFFER, sector_offset + cur_sector_size, cur_sector_size, s->ceil.buffer);
            buildgl_bindBuffer(GL_ARRAY_BUFFER, 0);
#endif
        }
    }

    if ((!s->flags.empty) && (!s->flags.invalidtex) &&
            (floorpicnum == s->floorpicnum_anim) &&
            (ceilingpicnum == s->ceilingpicnum_anim) &&
            !Bmemcmp(&s->ceilingstat, &sec->ceilingstat, NBYTES_SECTOR_CEILINGSTAT_THROUGH_VISIBILITY))
        goto finish;

    s->floor.bucket = polymer_getbuildmaterial(&s->floor.material, floorpicnum, sec->floorpal, sec->floorshade, sec->visibility, (sec->floorstat & 384) ? DAMETH_MASK : DAMETH_NOMASK);

    if (sec->floorstat & 256) {
        if (sec->floorstat & 128) {
            s->floor.material.diffusemodulation[3] = 0x55;
        } else {
            s->floor.material.diffusemodulation[3] = 0xAA;
        }
    }

    s->ceil.bucket = polymer_getbuildmaterial(&s->ceil.material, ceilingpicnum, sec->ceilingpal, sec->ceilingshade, sec->visibility, (sec->ceilingstat & 384) ? DAMETH_MASK : DAMETH_NOMASK);

    if (sec->ceilingstat & 256) {
        if (sec->ceilingstat & 128) {
            s->ceil.material.diffusemodulation[3] = 0x55;
        } else {
            s->ceil.material.diffusemodulation[3] = 0xAA;
        }
    }

    s->flags.invalidtex = 0;

    // copy ceilingstat through visibility members
    Bmemcpy((char *)s + offsetof(_prsector, ceilingstat), (char const *)sec + offsetof(sectortype, ceilingstat), NBYTES_SECTOR_CEILINGSTAT_THROUGH_VISIBILITY);
    s->floorpicnum_anim = floorpicnum;
    s->ceilingpicnum_anim = ceilingpicnum;

finish:

    if (needfloor)
    {
        if (polymer_buildfloor(sectnum) != -1)
        {
            if (pr_nullrender < 2)
            {
                if (s->oldindicescount < s->indicescount)
                {
                    buildgl_bindBuffer(GL_ELEMENT_ARRAY_BUFFER, s->floor.ivbo);
                    glBufferData(GL_ELEMENT_ARRAY_BUFFER, s->indicescount * sizeof(GLushort), NULL, mapvbousage);
                    buildgl_bindBuffer(GL_ELEMENT_ARRAY_BUFFER, s->ceil.ivbo);
                    glBufferData(GL_ELEMENT_ARRAY_BUFFER, s->indicescount * sizeof(GLushort), NULL, mapvbousage);
                    s->oldindicescount = s->indicescount;
                }
                buildgl_bindBuffer(GL_ELEMENT_ARRAY_BUFFER, s->floor.ivbo);
                glBufferSubData(GL_ELEMENT_ARRAY_BUFFER, 0, s->indicescount * sizeof(GLushort), s->floor.indices);
                buildgl_bindBuffer(GL_ELEMENT_ARRAY_BUFFER, s->ceil.ivbo);
                glBufferSubData(GL_ELEMENT_ARRAY_BUFFER, 0, s->indicescount * sizeof(GLushort), s->ceil.indices);
                buildgl_bindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
            }
        }
        else needfloor = -1;
    }

    // Wall/portal vertices have already changed, independently of whether
    // the floor contour can be tessellated (e.g. a moving door collapses it).
    // Publish the epoch even on tessellation failure, but do not compute
    // invalid floor/ceiling planes or alter their previous index fallback.
    if (wallinvalidate)
        s->invalidid++;

    if (wallinvalidate && needfloor != -1)
    {
        polymer_invalidatesectorlights(sectnum);
        polymer_computeplane(&s->floor);
        polymer_computeplane(&s->ceil);
    }

    s->flags.empty = 0;
    s->flags.uptodate = 1;

    if (pr_verbosity >= 3) VLOG_F(LOG_PR, "Updated sector %i.", sectnum);

    return 0;
}

static int32_t      polymer_buildfloor(int16_t sectnum)
{
    // This function tesselates the floor/ceiling of a sector and stores the triangles in a display list.
    if (pr_verbosity >= 2) VLOG_F(LOG_PR, "Tessellating floor of sector %i", sectnum);

    _prsector *s = prsectors[sectnum];
    auto sec = (usectorptr_t)&sector[sectnum];

     if (s == NULL)
        return -1;

    int i=0, j=0, k=0;

    tessSetOption(prtess, TESS_CONSTRAINED_DELAUNAY_TRIANGULATION, r_pr_constrained);

    do
    {
        j++;
        if (wall[sec->wallptr+i].point2 < sec->wallptr+i)
        {
            tessAddContour(prtess, 3, s->verts + (3 * k), sizeof(float) * 3, j);
            k += j;
            j=0;
        }
    }
    while (++i < sec->wallnum);

    if (!tessTesselate(prtess, TESS_WINDING_POSITIVE, TESS_POLYGONS, 3, 3, nullptr))
    {
        debug_break();
        return -1;
    }

    int numvertices = tessGetVertexCount(prtess);
    int numelements = tessGetElementCount(prtess);
    auto elements = tessGetElements(prtess);
    auto index = tessGetVertexIndices(prtess);

    if (!numelements || !numvertices)
        return -1;

    // check for tessellation results that have undefined elements or less indices than we already had
    if (s->floor.indices)
    {
        if (numelements * 3 < s->indicescount)
            return 1;

        for (i = 0; i < numelements * 3; i++)
            if (index[elements[i]] == TESS_UNDEF && numelements * 3 <= s->indicescount)
                    return 1;
    }

    if (s->floor.indices == nullptr || s->indicescount != numelements * 3)
    {
        s->floor.indices = (GLushort *)Xrealloc(s->floor.indices, numelements * 3 * sizeof(GLushort));
        s->ceil.indices  = (GLushort *)Xrealloc(s->ceil.indices, numelements * 3 * sizeof(GLushort));
        s->indicescount  = numelements * 3;
    }

    for (j=0; j < s->indicescount; j++)
    {
        // FIXME: the tessellator is merging invalid features in the input,
        // which causes problems with some of the "Star Trek" doors in Duke.
        // the tessellator's behavior is correct, we just aren't handling it right yet

        s->ceil.indices[j] = index[elements[j]];

        if (index[elements[j]] == TESS_UNDEF)
        {
            LOG_F(WARNING, "sector %d is a very sad sector", sectnum);
            s->ceil.indices[j] = 0;
        }
        s->floor.indices[s->indicescount-j-1] = s->ceil.indices[j];
    }

    s->floor.indicescount = s->ceil.indicescount = s->indicescount;

    if (pr_verbosity >= 3) VLOG_F(LOG_PR, "Tessellated floor of sector %i.", sectnum);

    return 1;
}

#ifdef __ANDROID__
static void polymer_drawLinkedPlane(_prplane &plane, LinkedRoomTarget const *linked, uint8_t alpha, bool opaque)
{
    if(!linked){polymer_drawplane(&plane);return;}
    auto old=plane.material.mirrormap;
    auto oldAlpha=plane.material.diffusemodulation[3];
    bool const oldOpaque = linkedRoomOpaqueCompose;
    int const oldOverride = overridematerial;
    uint16_t const oldLights = plane.lightcount;
    GLboolean depthWrite = GL_TRUE;
    bool alphaTest = false, blend = false;
    if (opaque)
    {
        // Capture already contains its own lighting and RGB; do not shade
        // the connecting plane or discard it based on the marker texture.
        linkedRoomOpaqueCompose = true;
        overridematerial = (1 << PR_BIT_MIRROR_MAP) | (1 << PR_BIT_DIFFUSE_MODULATION);
        plane.material.diffusemodulation[3] = 255;
        plane.lightcount = 0;
        alphaTest = glIsEnabled(GL_ALPHA_TEST);
        blend = glIsEnabled(GL_BLEND);
        glGetBooleanv(GL_DEPTH_WRITEMASK,&depthWrite);
        buildgl_setDisabled(GL_ALPHA_TEST);
        buildgl_setDisabled(GL_BLEND);
        glDepthMask(GL_TRUE);
    }
    if (alpha) plane.material.diffusemodulation[3]=alpha;
    int const bucket=prcanbucket;prcanbucket=0;
    plane.material.mirrormap = linked->texture.color;
    polymer_drawplane(&plane);
    plane.material.mirrormap=old;plane.material.diffusemodulation[3]=oldAlpha;prcanbucket=bucket;
    if (opaque)
    {
        if (alphaTest) buildgl_setEnabled(GL_ALPHA_TEST);
        else buildgl_setDisabled(GL_ALPHA_TEST);
        if (blend) buildgl_setEnabled(GL_BLEND);
        else buildgl_setDisabled(GL_BLEND);
        glDepthMask(depthWrite);
        plane.lightcount = oldLights;
        overridematerial = oldOverride;
        linkedRoomOpaqueCompose = oldOpaque;
    }
}
#endif

static void polymer_drawsector(int16_t sectnum, int32_t domasks)
{
    if (pr_verbosity >= 3) VLOG_F(LOG_PR, "Drawing sector %i", sectnum);

    if (automapping)
        bitmap_set(show2dsector, sectnum);

    bitmap_set(gotsector, sectnum);

    auto sec        = (usectorptr_t)&sector[sectnum];
    auto s          = prsectors[sectnum];
    int  queuedmask = FALSE;
#ifdef __ANDROID__
    auto const *linkedFloor = depth ? nullptr : polymer_linkedSurfaceTarget(sectnum, true);
    auto const *linkedCeil = depth ? nullptr : polymer_linkedSurfaceTarget(sectnum, false);
    auto drawLinked=[&](_prplane &plane, LinkedRoomTarget const *linked, bool floor){
        auto const surface = linkedRoomSurfaces[sectnum][floor ? 0 : 1];
        polymer_drawLinkedPlane(plane, linked, surface.alpha, surface.opaque);
    };
#endif

    // If you're thinking of 'optimizing' the following logic, you'd better
    // provide compelling evidence that the generated code is more efficient
    // than what GCC can come up with on its own.

    int32_t draw = TRUE;

    // Draw masks regardless; avoid all non-masks TROR links
#ifdef __ANDROID__
    if (linkedFloor) draw = !domasks;
    else
#endif
    if (sec->floorstat & 384) {
        draw = domasks;
    }
#ifdef YAX_ENABLE
    else if (yax_getbunch(sectnum, YAX_FLOOR) >= 0) {
        draw = FALSE;
    }
#endif

    // Parallaxed
    if ((sec->floorstat & 1)
#ifdef __ANDROID__
        && !(linkedFloor && linkedRoomSurfaces[sectnum][0].opaque)
#endif
        ) {
        draw = FALSE;

#ifdef __ANDROID__
        // A parallax floor is only a fallback for maps with no ceiling sky.
        // Keep looking for a ceiling in the rest of the visible sectors.
        if (!prdidsky && !androidHasCeilingSky && !androidSkyShadeSet)
            androidSelectArtSky(sec->floorpicnum, sec->floorpal, sec->floorshade,
                                sec->floorxpanning, sec->floorypanning);
#else
        if (!prdidsky)
        {
            polymer_getsky(sec->floorpicnum, sec->floorpal, sec->floorshade);
            prdidsky = true;
        }
#endif
    }

    GLubyte oldcolor[4];

    // this relies on getzsofslope() not clamping the x/y to the sector coordinates.
    // by calling getzsofslope with coordinates outside of the sector in question,
    // the slope is extended infinitely and we can test against it to determine visibility.

    int32_t ceilZ, floorZ;
    getzsofslope(sectnum, globalposx, globalposy, &ceilZ, &floorZ);

    if (globalposz <= floorZ) {
        if (draw || (searchit == 2)) {
            if (searchit == 2) {
                polymer_drawsearchplane(&s->floor, oldcolor, 0x02, (GLubyte *) &sectnum);
            }
            else {
                calc_and_apply_fog(fogshade(sec->floorshade, sec->floorpal), sec->visibility,
                    get_floor_fogpal(sec));
#ifdef __ANDROID__
                drawLinked(s->floor,linkedFloor,true);
#else
                polymer_drawplane(&s->floor);
#endif
            }
        } else if (!domasks && cursectormaskcount && sec->floorstat & 384
#ifdef __ANDROID__
                   && !linkedFloor
#endif
                   ) {
            // If we just skipped a mask, queue it for later
            cursectormasks[(*cursectormaskcount)++] = sectnum;
            // Don't queue it twice if the ceiling is also a mask, though.
            queuedmask = TRUE;
        }
    }

    draw = TRUE;
    // Draw masks regardless; avoid all non-masks TROR links
#ifdef __ANDROID__
    if (linkedCeil) draw = !domasks;
    else
#endif
    if (sec->ceilingstat & 384) {
        draw = domasks;
    }
#ifdef YAX_ENABLE
    else if (yax_getbunch(sectnum, YAX_CEILING) >= 0) {
        draw = FALSE;
    }
#endif

    // Parallaxed
    if ((sec->ceilingstat & 1)
#ifdef __ANDROID__
        && !(linkedCeil && linkedRoomSurfaces[sectnum][1].opaque)
#endif
        ) {
        draw = FALSE;

        if (!prdidsky)
        {
#ifdef __ANDROID__
            androidHasCeilingSky = true;
            if (!androidSkyShadeSet || cursky != sec->ceilingpicnum || curskypal != sec->ceilingpal)
                androidSelectArtSky(sec->ceilingpicnum, sec->ceilingpal, sec->ceilingshade,
                                    sec->ceilingxpanning, sec->ceilingypanning);
#else
            polymer_getsky(sec->ceilingpicnum, sec->ceilingpal, sec->ceilingshade);
#endif
            prdidsky = true;
        }
    }

    if (globalposz >= ceilZ) {
        if (draw || (searchit == 2)) {
            if (searchit == 2) {
                polymer_drawsearchplane(&s->ceil, oldcolor, 0x01, (GLubyte *) &sectnum);
            }
            else {
                calc_and_apply_fog(fogshade(sec->ceilingshade, sec->ceilingpal), sec->visibility,
                                   get_ceiling_fogpal(sec));
#ifdef __ANDROID__
                drawLinked(s->ceil,linkedCeil,false);
#else
                polymer_drawplane(&s->ceil);
#endif
            }
        } else if (!domasks && !queuedmask && cursectormaskcount &&
                   (sec->ceilingstat & 384)
#ifdef __ANDROID__
                   && !linkedCeil
#endif
                   ) {
            // If we just skipped a mask, queue it for later
            cursectormasks[(*cursectormaskcount)++] = sectnum;
        }
    }

    if (pr_verbosity >= 4) VLOG_F(LOG_PR, "Finished drawing sector %i.", sectnum);
}

// WALLS
static int32_t      polymer_initwall(int16_t wallnum)
{
    _prwall         *w;

    if (pr_verbosity >= 3) VLOG_F(LOG_PR, "Initializing wall %i", wallnum);

    w = (_prwall *)Xcalloc(1, sizeof(_prwall));

    if (w->mask.buffer == NULL) {
        w->mask.buffer = (_prvert *)Xmalloc(4 * sizeof(_prvert));
        w->mask.vertcount = 4;
    }
    if (w->bigportal == NULL)
        w->bigportal = (GLfloat *)Xmalloc(4 * sizeof(GLfloat) * 5);
    //if (w->cap == NULL)
    //    w->cap = (GLfloat *)Xmalloc(4 * sizeof(GLfloat) * 3);

    glGenBuffers(1, &w->wall.vbo);
    glGenBuffers(1, &w->over.vbo);
    glGenBuffers(1, &w->mask.vbo);
    glGenBuffers(1, &w->stuffvbo);

    buildgl_bindBuffer(GL_ARRAY_BUFFER, w->wall.vbo);
    glBufferData(GL_ARRAY_BUFFER, 4 * sizeof(GLfloat) * 5, NULL, mapvbousage);

    buildgl_bindBuffer(GL_ARRAY_BUFFER, w->over.vbo);
    glBufferData(GL_ARRAY_BUFFER, 4 * sizeof(GLfloat) * 5, NULL, mapvbousage);

    buildgl_bindBuffer(GL_ARRAY_BUFFER, w->mask.vbo);
    glBufferData(GL_ARRAY_BUFFER, 4 * sizeof(GLfloat) * 5, NULL, mapvbousage);

    buildgl_bindBuffer(GL_ARRAY_BUFFER, w->stuffvbo);
    glBufferData(GL_ARRAY_BUFFER, 8 * sizeof(GLfloat) * 5, NULL, mapvbousage);

    buildgl_bindBuffer(GL_ARRAY_BUFFER, 0);

    w->flags.empty = 1;

    prwalls[wallnum] = w;

    if (pr_verbosity >= 2) VLOG_F(LOG_PR, "Initialized wall %i.", wallnum);

    return 1;
}

// TODO: r_npotwallmode. Needs polymost_is_npotmode() handling among others.
#define DAMETH_WALL 0

static float calc_ypancoef(char curypanning, int16_t curpicnum, int32_t dopancor)
{
#ifdef NEW_MAP_FORMAT
    if (g_loadedMapVersion >= 10)
        return curypanning / 256.0f;
#endif
    {
        float ypancoef = (float)(pow2long[picsiz[curpicnum] >> 4]);

        if (ypancoef < tilesiz[curpicnum].y)
            ypancoef *= 2;

        if (dopancor)
        {
            int32_t yoffs = Blrintf((ypancoef - tilesiz[curpicnum].y) * (255.0f / ypancoef));
            if (curypanning > 256 - yoffs)
                curypanning -= yoffs;
        }

        ypancoef *= (float)curypanning / (256.0f * (float)tilesiz[curpicnum].y);

        return ypancoef;
    }
}

#define NBYTES_WALL_CSTAT_THROUGH_YPANNING \
    (offsetof(walltype, ypanning)+sizeof(wall[0].ypanning) - offsetof(walltype, cstat))

#if defined(__ANDROID__) && defined(EDUKE_ANDROID_VOIDSW) && defined(EDUKE_TEST_SW_3338_PADDED_ART)
static bool polymer_install3338PaddedArt(_prwall *w, walltype const *wal,
                                         int wallnum, int sectnum, int tilenum)
{
    // Deliberately limited to the observed legacy wall and original indexed ART.
    // Other walls, modern maps, replacements, mirrors, cameras, sprites and UI
    // continue to use their existing materials and texture coordinates.
    if (wallnum != 2531 || sectnum != 397 || tilenum != 3338 ||
        g_loadedMapVersion >= 10 || !glinfo.texnpot ||
        wal->cstat != 2 || wal->xrepeat != 21 || wal->yrepeat != 6 ||
        wal->xpanning != 168 || wal->ypanning != 2 ||
        tilesiz[3338].x != 169 || tilesiz[3338].y != 149 ||
        (picanm[3338].tileflags & TILEFLAGS_TRUENPOT) ||
        !waloff[3338] || !w->over.material.artmap ||
        w->over.material.artmap != prartmaps[3338] || w->over.material.mirrormap)
        return false;
    if (!pr3338PaddedArt)
    {
        constexpr int width = 169, height = 149, period = 256;
        auto *pixels = (uint8_t *)Xmalloc(width * period);
        legacyNpotExpandArt(pixels, (uint8_t const *)waloff[3338], width, height, period);
        glGenTextures(1, &pr3338PaddedArt);
        if (pr3338PaddedArt)
        {
            buildgl_bindTexture(GL_TEXTURE_2D, pr3338PaddedArt);
            glTexImage2D(GL_TEXTURE_2D, 0, PR_INDEX_FORMAT, width, period, 0,
                         PR_INDEX_FORMAT, GL_UNSIGNED_BYTE, pixels);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, 0);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
            buildgl_bindTexture(GL_TEXTURE_2D, 0);
#if DIAGNOSTICS
            if (AndroidProbeEnabled())
                LOG_F(INFO, "SW3338 padded ART base=%u variant=%u size=169x256", unsigned(prartmaps[3338]), unsigned(pr3338PaddedArt));
#endif
        }
        Xfree(pixels);
        if (!pr3338PaddedArt)
            return false;
    }
    w->over.material.artmap = pr3338PaddedArt;
    w->over.bucket = nullptr;
    return true;
}
#endif

static void         polymer_updatewall(int16_t wallnum)
{
    int16_t         nwallnum, nnwallnum, curpicnum, wallpicnum, walloverpicnum, nwallpicnum;
    char            curxpanning, curypanning, underwall, overwall, curpal;
    int8_t          curshade;
    walltype        *wal;
    sectortype      *sec, *nsec;
    _prwall         *w;
    _prsector       *s, *ns;
    int32_t         xref, yref;
    float           ypancoef, dist;
    int32_t         i;
    uint32_t        invalid;
    int32_t         sectofwall = wallsect[wallnum];

    if (pr_nullrender >= 3) return;

    // yes, this function is messy and unefficient
    // it also works, bitches

    if (sectofwall < 0 || sectofwall >= numsectors || wallnum < 0 || wallnum > numwalls)
        return;

    sec = &sector[sectofwall];

    if (sec->wallptr > wallnum || wallnum >= (sec->wallptr + sec->wallnum))
        return; // yay, corrupt map

    // Equal base Z only implies zero height when the effective slopes
    // also match. A sloped room can open away from its first wall.
    if (polymer_sector_planes::coincident(sec->ceilingz, sec->floorz,
            sec->ceilingstat, sec->floorstat, sec->ceilingheinum, sec->floorheinum))
    {
        if (pr_verbosity >= 2)
            VLOG_F(LOG_PR, "Skipped wall %i.", wallnum);
        return;
    }

    wal = &wall[wallnum];
    nwallnum = wal->nextwall;

    w = prwalls[wallnum];
    s = prsectors[sectofwall];
    invalid = s->invalidid;
    if (nwallnum >= 0 && nwallnum < numwalls && wal->nextsector >= 0 && wal->nextsector < numsectors)
    {
        ns = prsectors[wal->nextsector];
        invalid += ns->invalidid;
        nsec = &sector[wal->nextsector];
    }
    else
    {
        ns = NULL;
        nsec = NULL;
    }

    if (w->wall.buffer == NULL) {
        w->wall.buffer = (_prvert *)Xcalloc(4, sizeof(_prvert));  // XXX
        w->wall.vertcount = 4;
    }

    globalorientation = wal->cstat;
    wallpicnum = wal->picnum;
    tileUpdatePicnum(&wallpicnum, wallnum+16384);

    walloverpicnum = wal->overpicnum;
    if (walloverpicnum>=0)
        tileUpdatePicnum(&walloverpicnum, wallnum+16384);

    if (nwallnum >= 0 && nwallnum < numwalls)
    {
        globalorientation = wall[wallnum].cstat;
        nwallpicnum = wall[nwallnum].picnum;
        tileUpdatePicnum(&nwallpicnum, wallnum+16384);
    }
    else
        nwallpicnum = 0;

    if ((!w->flags.empty) && (!w->flags.invalidtex) &&
            (w->invalidid == invalid) &&
            (wallpicnum == w->picnum_anim) &&
            (walloverpicnum == w->overpicnum_anim) &&
#ifdef USE_STRUCT_TRACKERS
            (w->trackedrev == wallchanged[wallnum]) &&
#else
            !Bmemcmp(&wal->cstat, &w->cstat, NBYTES_WALL_CSTAT_THROUGH_YPANNING) &&
#endif
            ((nwallnum < 0 || nwallnum > numwalls) ||
             ((nwallpicnum == w->nwallpicnum) &&
              (wall[nwallnum].xpanning == w->nwallxpanning) &&
              (wall[nwallnum].ypanning == w->nwallypanning) &&
              (wall[nwallnum].cstat == w->nwallcstat) &&
              (wall[nwallnum].shade == w->nwallshade))))
    {
        w->flags.uptodate = 1;
        return; // screw you guys I'm going home
    }
    else
    {
        w->invalidid = invalid;

        Bmemcpy((char *)w + offsetof(_prwall, cstat), (char *)wal + offsetof(walltype, cstat), NBYTES_WALL_CSTAT_THROUGH_YPANNING);

        w->picnum_anim = wallpicnum;
        w->overpicnum_anim = walloverpicnum;
#ifdef USE_STRUCT_TRACKERS
        w->trackedrev = wallchanged[wallnum];
#endif
        if (nwallnum >= 0 && nwallnum < numwalls)
        {
            w->nwallpicnum = nwallpicnum;
            w->nwallxpanning = wall[nwallnum].xpanning;
            w->nwallypanning = wall[nwallnum].ypanning;
            w->nwallcstat = wall[nwallnum].cstat;
            w->nwallshade = wall[nwallnum].shade;
        }
    }

    w->underover = underwall = overwall = 0;

    if (wal->cstat & 8)
        xref = 1;
    else
        xref = 0;

    if ((unsigned)wal->nextsector >= (unsigned)numsectors || !ns)
    {
        Bmemcpy(w->wall.buffer, &s->floor.buffer[wallnum - sec->wallptr], sizeof(GLfloat) * 3);
        Bmemcpy(&w->wall.buffer[1], &s->floor.buffer[wal->point2 - sec->wallptr], sizeof(GLfloat) * 3);
        Bmemcpy(&w->wall.buffer[2], &s->ceil.buffer[wal->point2 - sec->wallptr], sizeof(GLfloat) * 3);
        Bmemcpy(&w->wall.buffer[3], &s->ceil.buffer[wallnum - sec->wallptr], sizeof(GLfloat) * 3);

        if (wal->nextsector < 0)
            curpicnum = wallpicnum;
        else
            curpicnum = walloverpicnum;

        w->wall.bucket = polymer_getbuildmaterial(&w->wall.material, curpicnum, wal->pal, wal->shade, sec->visibility, DAMETH_WALL);

        if (wal->cstat & 4)
            yref = sec->floorz;
        else
            yref = sec->ceilingz;

        if ((wal->cstat & 32) && (wal->nextsector >= 0))
        {
            if ((!(wal->cstat & 2) && (wal->cstat & 4)) || ((wal->cstat & 2) && (wall[nwallnum].cstat & 4)))
                yref = sec->ceilingz;
            else
                yref = nsec->floorz;
        }

        if (wal->ypanning)
            // white (but not 1-way)
            ypancoef = calc_ypancoef(wal->ypanning, curpicnum, !(wal->cstat & 4));
        else
            ypancoef = 0;

        i = 0;
        while (i < 4)
        {
            if ((i == 0) || (i == 3))
                dist = (float)xref;
            else
                dist = (float)(xref == 0);

            w->wall.buffer[i].u = ((dist * 8.0f * wal->xrepeat) + wal->xpanning) / (float)(tilesiz[curpicnum].x);
            w->wall.buffer[i].v = (-(float)(yref + (w->wall.buffer[i].y * 16)) / ((tilesiz[curpicnum].y * 2048.0f) / (float)(wal->yrepeat))) + ypancoef;

            if (wal->cstat & 256) w->wall.buffer[i].v = -w->wall.buffer[i].v;

            i++;
        }

        w->underover |= 1;
    }
    else
    {
        nnwallnum = wall[nwallnum].point2;

        if ((s->floor.buffer[wallnum - sec->wallptr].y < ns->floor.buffer[nnwallnum - nsec->wallptr].y) ||
            (s->floor.buffer[wal->point2 - sec->wallptr].y < ns->floor.buffer[nwallnum - nsec->wallptr].y))
            underwall = 1;

        if ((underwall) || (wal->cstat & 16) || (wal->cstat & 32))
        {
            int32_t refwall;

            if (s->floor.buffer[wallnum - sec->wallptr].y < ns->floor.buffer[nnwallnum - nsec->wallptr].y)
                Bmemcpy(w->wall.buffer, &s->floor.buffer[wallnum - sec->wallptr], sizeof(GLfloat) * 3);
            else
                Bmemcpy(w->wall.buffer, &ns->floor.buffer[nnwallnum - nsec->wallptr], sizeof(GLfloat) * 3);
            Bmemcpy(&w->wall.buffer[1], &s->floor.buffer[wal->point2 - sec->wallptr], sizeof(GLfloat) * 3);
            Bmemcpy(&w->wall.buffer[2], &ns->floor.buffer[nwallnum - nsec->wallptr], sizeof(GLfloat) * 3);
            Bmemcpy(&w->wall.buffer[3], &ns->floor.buffer[nnwallnum - nsec->wallptr], sizeof(GLfloat) * 3);

            if (wal->cstat & 2)
                refwall = nwallnum;
            else
                refwall = wallnum;

            curpicnum = (wal->cstat & 2) ? nwallpicnum : wallpicnum;
            curpal = wall[refwall].pal;
            curshade = wall[refwall].shade;
            curxpanning = wall[refwall].xpanning;
            curypanning = wall[refwall].ypanning;

            w->wall.bucket = polymer_getbuildmaterial(&w->wall.material, curpicnum, curpal, curshade, sec->visibility, DAMETH_WALL);

            if (!(wall[refwall].cstat&4))
                yref = nsec->floorz;
            else
                yref = sec->ceilingz;

            if (curypanning)
                // under
                ypancoef = calc_ypancoef(curypanning, curpicnum, !(wall[refwall].cstat & 4));
            else
                ypancoef = 0;

            i = 0;
            while (i < 4)
            {
                if ((i == 0) || (i == 3))
                    dist = (float)xref;
                else
                    dist = (float)(xref == 0);

                w->wall.buffer[i].u = ((dist * 8.0f * wal->xrepeat) + curxpanning) / (float)(tilesiz[curpicnum].x);
                w->wall.buffer[i].v = (-(float)(yref + (w->wall.buffer[i].y * 16)) / ((tilesiz[curpicnum].y * 2048.0f) / (float)(wal->yrepeat))) + ypancoef;

                if ((!(wal->cstat & 2) && (wal->cstat & 256)) ||
                    ((wal->cstat & 2) && (wall[nwallnum].cstat & 256)))
                    w->wall.buffer[i].v = -w->wall.buffer[i].v;

                i++;
            }

            if (underwall)
                w->underover |= 1;

            Bmemcpy(w->mask.buffer, &w->wall.buffer[3], sizeof(GLfloat) * 5);
            Bmemcpy(&w->mask.buffer[1], &w->wall.buffer[2], sizeof(GLfloat) * 5);
        }
        else
        {
            Bmemcpy(w->mask.buffer, &s->floor.buffer[wallnum - sec->wallptr], sizeof(GLfloat) * 5);
            Bmemcpy(&w->mask.buffer[1], &s->floor.buffer[wal->point2 - sec->wallptr], sizeof(GLfloat) * 5);
        }

        if ((s->ceil.buffer[wallnum - sec->wallptr].y > ns->ceil.buffer[nnwallnum - nsec->wallptr].y) ||
            (s->ceil.buffer[wal->point2 - sec->wallptr].y > ns->ceil.buffer[nwallnum - nsec->wallptr].y))
            overwall = 1;

        if ((overwall) || (wal->cstat & 48))
        {
            if (w->over.buffer == NULL) {
                w->over.buffer = (_prvert *)Xmalloc(4 * sizeof(_prvert));
                w->over.vertcount = 4;
            }

            Bmemcpy(w->over.buffer, &ns->ceil.buffer[nnwallnum - nsec->wallptr], sizeof(GLfloat) * 3);
            Bmemcpy(&w->over.buffer[1], &ns->ceil.buffer[nwallnum - nsec->wallptr], sizeof(GLfloat) * 3);
            if (s->ceil.buffer[wal->point2 - sec->wallptr].y > ns->ceil.buffer[nwallnum - nsec->wallptr].y)
                Bmemcpy(&w->over.buffer[2], &s->ceil.buffer[wal->point2 - sec->wallptr], sizeof(GLfloat) * 3);
            else
                Bmemcpy(&w->over.buffer[2], &ns->ceil.buffer[nwallnum - nsec->wallptr], sizeof(GLfloat) * 3);
            Bmemcpy(&w->over.buffer[3], &s->ceil.buffer[wallnum - sec->wallptr], sizeof(GLfloat) * 3);

            curpicnum = wallpicnum;

            w->over.bucket = polymer_getbuildmaterial(&w->over.material, curpicnum, wal->pal, wal->shade, sec->visibility, DAMETH_WALL);
#if defined(__ANDROID__) && defined(EDUKE_ANDROID_VOIDSW) && defined(EDUKE_TEST_SW_3338_PADDED_ART)
            bool const padded3338 = polymer_install3338PaddedArt(w, wal, wallnum, sectofwall, curpicnum);
#endif

            if (wal->cstat & 48)
            {
                // mask
#if defined(__ANDROID__) && defined(EDUKE_ANDROID_VOIDSW)
                if (SW_PolymerWallMirror(wallnum) || SW_PolymerMagicWall(wallnum))
                {
                    // MIRRORLABEL art is deliberately zero-sized. The screen-coordinate
                    // reflection needs an opaque plane, not that missing texture.
                    polymer_getscratchmaterial(&w->mask.material);
                    w->mask.bucket = nullptr;
                    w->mask.material.diffusemodulation[0] =
                        w->mask.material.diffusemodulation[1] =
                        w->mask.material.diffusemodulation[2] = 0;
                }
                else
#endif
                w->mask.bucket = polymer_getbuildmaterial(&w->mask.material, walloverpicnum, wal->pal, wal->shade, sec->visibility, DAMETH_WALL | ((wal->cstat & 48) == 48 ? DAMETH_NOMASK : DAMETH_MASK));

                if (wal->cstat & 128)
                {
                    if (wal->cstat & 512)
                        w->mask.material.diffusemodulation[3] = 0x55;
                    else
                        w->mask.material.diffusemodulation[3] = 0xAA;
                }
            }

            if (wal->cstat & 4)
                yref = sec->ceilingz;
            else
                yref = nsec->ceilingz;

            if (wal->ypanning)
                // over
                ypancoef = calc_ypancoef(wal->ypanning, curpicnum, wal->cstat & 4);
            else
                ypancoef = 0;

            i = 0;
            while (i < 4)
            {
                if ((i == 0) || (i == 3))
                    dist = (float)xref;
                else
                    dist = (float)(xref == 0);

                w->over.buffer[i].u = ((dist * 8.0f * wal->xrepeat) + wal->xpanning) / (float)(tilesiz[curpicnum].x);
                w->over.buffer[i].v = (-(float)(yref + (w->over.buffer[i].y * 16)) / ((tilesiz[curpicnum].y * 2048.0f) / (float)(wal->yrepeat))) + ypancoef;

                if (wal->cstat & 256) w->over.buffer[i].v = -w->over.buffer[i].v;
#if defined(__ANDROID__) && defined(EDUKE_ANDROID_VOIDSW) && defined(EDUKE_TEST_SW_3338_PADDED_ART)
                if (padded3338)
                    w->over.buffer[i].v *= 149.f / 256.f;
#endif

                i++;
            }

            if (overwall)
                w->underover |= 2;

            Bmemcpy(&w->mask.buffer[2], &w->over.buffer[1], sizeof(GLfloat) * 5);
            Bmemcpy(&w->mask.buffer[3], &w->over.buffer[0], sizeof(GLfloat) * 5);

            if ((wal->cstat & 16) || (wal->cstat & 32))
            {
                const int botSwap = (wal->cstat & 4);

                if (wal->cstat & 32)
                {
                    // 1-sided wall
                    if (nsec)
                        yref = botSwap ? sec->ceilingz : nsec->ceilingz;
                    else
                        yref = botSwap ? sec->floorz : sec->ceilingz;
                }
                else
                {
                    // masked wall
                    if (botSwap)
                        yref = min(sec->floorz, nsec->floorz);
                    else
                        yref = max(sec->ceilingz, nsec->ceilingz);
                }

                curpicnum = walloverpicnum;

#if defined(__ANDROID__) && defined(EDUKE_ANDROID_VOIDSW)
                if (SW_PolymerWallMirror(wallnum) || SW_PolymerMagicWall(wallnum))
                    ypancoef = 0;
                else
#endif
                if (wal->ypanning)
                    // mask / 1-way
                    ypancoef = calc_ypancoef(wal->ypanning, curpicnum, 0);
                else
                    ypancoef = 0;

                i = 0;
                while (i < 4)
                {
                    if ((i == 0) || (i == 3))
                        dist = (float)xref;
                    else
                        dist = (float)(xref == 0);

#if defined(__ANDROID__) && defined(EDUKE_ANDROID_VOIDSW)
                    if (SW_PolymerWallMirror(wallnum) || SW_PolymerMagicWall(wallnum))
                    {
                        // Finite nondegenerate UVs keep the tangent frame valid.
                        // The reflection itself uses gl_FragCoord.
                        w->mask.buffer[i].u = (i == 0 || i == 3) ? 0.f : 1.f;
                        w->mask.buffer[i].v = (i < 2) ? 1.f : 0.f;
                    }
                    else
#endif
                    {
                        w->mask.buffer[i].u = ((dist * 8.0f * wal->xrepeat) + wal->xpanning) / (float)(tilesiz[curpicnum].x);
                        w->mask.buffer[i].v = (-(float)(yref + (w->mask.buffer[i].y * 16)) / ((tilesiz[curpicnum].y * 2048.0f) / (float)(wal->yrepeat))) + ypancoef;
                    }

                    if (wal->cstat & 256) w->mask.buffer[i].v = -w->mask.buffer[i].v;

                    i++;
                }
            }
        }
        else
        {
            Bmemcpy(&w->mask.buffer[2], &s->ceil.buffer[wal->point2 - sec->wallptr], sizeof(GLfloat) * 5);
            Bmemcpy(&w->mask.buffer[3], &s->ceil.buffer[wallnum - sec->wallptr], sizeof(GLfloat) * 5);
        }
    }

    // make sure shade color handling is correct below XXX
    if (wal->nextsector < 0)
        Bmemcpy(w->mask.buffer, w->wall.buffer, sizeof(_prvert) * 4);

    Bmemcpy(w->bigportal, &s->floor.buffer[wallnum - sec->wallptr], sizeof(GLfloat) * 3);
    Bmemcpy(&w->bigportal[5], &s->floor.buffer[wal->point2 - sec->wallptr], sizeof(GLfloat) * 3);
    Bmemcpy(&w->bigportal[10], &s->ceil.buffer[wal->point2 - sec->wallptr], sizeof(GLfloat) * 3);
    Bmemcpy(&w->bigportal[15], &s->ceil.buffer[wallnum - sec->wallptr], sizeof(GLfloat) * 3);

    //Bmemcpy(&w->cap[0], &s->ceil.buffer[wallnum - sec->wallptr], sizeof(GLfloat) * 3);
    //Bmemcpy(&w->cap[3], &s->ceil.buffer[wal->point2 - sec->wallptr], sizeof(GLfloat) * 3);
    //Bmemcpy(&w->cap[6], &s->ceil.buffer[wal->point2 - sec->wallptr], sizeof(GLfloat) * 3);
    //Bmemcpy(&w->cap[9], &s->ceil.buffer[wallnum - sec->wallptr], sizeof(GLfloat) * 3);
    //w->cap[7] += 1048576; // this number is the result of 1048574 + 2
    //w->cap[10] += 1048576; // this one is arbitrary

    if (w->underover & 1)
        polymer_computeplane(&w->wall);
    if (w->underover & 2)
        polymer_computeplane(&w->over);
    polymer_computeplane(&w->mask);

    if (pr_nullrender < 2)
    {
        const GLintptr thiswalloffset = prwalldataoffset + (prwalldatasize * wallnum);
        const GLintptr thisoveroffset = thiswalloffset + proneplanesize;
        const GLintptr thismaskoffset = thisoveroffset + proneplanesize;
#ifndef __ANDROID__
        buildgl_bindBuffer(GL_ARRAY_BUFFER, prmapvbo);
        glBufferSubData(GL_ARRAY_BUFFER, thiswalloffset, proneplanesize, w->wall.buffer);
        buildgl_bindBuffer(GL_ARRAY_BUFFER, prmapvbo);
        if (w->over.buffer)
            glBufferSubData(GL_ARRAY_BUFFER, thisoveroffset, proneplanesize, w->over.buffer);
        buildgl_bindBuffer(GL_ARRAY_BUFFER, prmapvbo);
        glBufferSubData(GL_ARRAY_BUFFER, thismaskoffset, proneplanesize, w->mask.buffer);
        buildgl_bindBuffer(GL_ARRAY_BUFFER, w->stuffvbo);
        glBufferSubData(GL_ARRAY_BUFFER, 0, 4 * sizeof(GLfloat)* 5, w->bigportal);
        //glBufferSubData(GL_ARRAY_BUFFER, 4 * sizeof(GLfloat)* 5, 4 * sizeof(GLfloat)* 3, w->cap);
        buildgl_bindBuffer(GL_ARRAY_BUFFER, 0);
#endif

        w->wall.mapvbo_vertoffset = thiswalloffset / sizeof(_prvert);
        w->over.mapvbo_vertoffset = thisoveroffset / sizeof(_prvert);
        w->mask.mapvbo_vertoffset = thismaskoffset / sizeof(_prvert);
    }

#if defined(__ANDROID__) && defined(EDUKE_SW_NPOT_TRACE) && DIAGNOSTICS
    static unsigned npotWalls;
    if (wallnum == 2531 && (wallpicnum == 3338 || walloverpicnum == 3338) &&
        AndroidProbeEnabled() && npotWalls < 8)
    {
        ++npotWalls;
        LOG_F(INFO, "SW3338 wall=%d sector=%d pic=%d over=%d cstat=%u repeat=%u,%u pan=%u,%u alignFloor=%d",
            int(wallnum), int(sectofwall), int(wallpicnum), int(walloverpicnum), unsigned(wal->cstat),
            unsigned(wal->xrepeat), unsigned(wal->yrepeat), unsigned(wal->xpanning), unsigned(wal->ypanning), !!(wal->cstat&4));
        if ((w->underover & 1) && w->wall.buffer)
            LOG_F(INFO, "SW3338 lower UV %g,%g %g,%g %g,%g %g,%g", double(w->wall.buffer[0].u), double(w->wall.buffer[0].v),
                double(w->wall.buffer[1].u), double(w->wall.buffer[1].v), double(w->wall.buffer[2].u), double(w->wall.buffer[2].v),
                double(w->wall.buffer[3].u), double(w->wall.buffer[3].v));
        if ((w->underover & 2) && w->over.buffer)
            LOG_F(INFO, "SW3338 upper UV %g,%g %g,%g %g,%g %g,%g", double(w->over.buffer[0].u), double(w->over.buffer[0].v),
                double(w->over.buffer[1].u), double(w->over.buffer[1].v), double(w->over.buffer[2].u), double(w->over.buffer[2].v),
                double(w->over.buffer[3].u), double(w->over.buffer[3].v));
    }
#endif
    w->flags.empty = 0;
    w->flags.uptodate = 1;
    w->flags.invalidtex = 0;

    if (pr_verbosity >= 3) VLOG_F(LOG_PR, "Updated wall %i.", wallnum);
}

static void         polymer_drawwall(int16_t sectnum, int16_t wallnum)
{
    usectorptr_t sec;
    walltype        *wal;
    _prwall         *w;
    GLubyte         oldcolor[4];
    int32_t         parallaxedfloor = 0, parallaxedceiling = 0;

    if (pr_verbosity >= 3) VLOG_F(LOG_PR, "Drawing wall %i", wallnum);

    sec = (usectorptr_t)&sector[sectnum];
    wal = &wall[wallnum];
    w = prwalls[wallnum];

    if ((sec->floorstat & 1) && (wal->nextsector >= 0) &&
        (sector[wal->nextsector].floorstat & 1))
        parallaxedfloor = 1;

    if ((sec->ceilingstat & 1) && (wal->nextsector >= 0) &&
        (sector[wal->nextsector].ceilingstat & 1))
        parallaxedceiling = 1;

#if defined(__ANDROID__) && defined(EDUKE_ANDROID_VOIDSW) && DIAGNOSTICS
    if (!depth && searchit != 2)
    {
        if (auto* t = swCameraTrace(wal->picnum)) t->wall = wallnum;
        if (auto* t = swCameraTrace(wal->overpicnum)) t->wall = wallnum;
    }
#endif
    calc_and_apply_fog(fogshade(wal->shade, wal->pal), sec->visibility, get_floor_fogpal(sec));

    if ((w->underover & 1) && (!parallaxedfloor || (searchit == 2)))
    {
        if (searchit == 2) {
            polymer_drawsearchplane(&w->wall, oldcolor, 0x05, (GLubyte *) &wallnum);
        }
        else
            polymer_drawplane(&w->wall);
    }

    if ((w->underover & 2) && (!parallaxedceiling || (searchit == 2)))
    {
        if (searchit == 2) {
            polymer_drawsearchplane(&w->over, oldcolor, 0x00, (GLubyte *) &wallnum);
        }
        else
            polymer_drawplane(&w->over);
    }

    if ((wall[wallnum].cstat & 32) && (wall[wallnum].nextsector >= 0))
    {
        if (searchit == 2) {
            polymer_drawsearchplane(&w->mask, oldcolor, 0x04, (GLubyte *) &wallnum);
        }
        else
        {
#if defined(__ANDROID__) && defined(EDUKE_ANDROID_VOIDSW)
            LinkedRoomTarget const *linked = nullptr;
            if (!depth && linkedRoomCapture < 0)
                for (int i = 0; i < int(ARRAY_SIZE(linkedWallIds)); ++i)
                    if (linkedWallIds[i] == wallnum && linkedRoomTargets[kPolymerLinkedWaterViews + i].ready)
                        linked = &linkedRoomTargets[kPolymerLinkedWaterViews + i];
            polymer_drawLinkedPlane(w->mask, linked, 0, true);
#else
            polymer_drawplane(&w->mask);
#endif
        }
    }

    //if (!searchit && (sector[sectnum].ceilingstat & 1) &&
    //    ((wall[wallnum].nextsector < 0) ||
    //    !(sector[wall[wallnum].nextsector].ceilingstat & 1)))
    //{
    //    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);

    //    buildgl_bindBuffer(GL_ARRAY_BUFFER, w->stuffvbo);
    //    glVertexPointer(3, GL_FLOAT, 0, (const GLvoid*)(4 * sizeof(GLfloat) * 5));

    //    glDrawArrays(GL_QUADS, 0, 4);

    //    buildgl_bindBuffer(GL_ARRAY_BUFFER, 0);

    //    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    //}

    if (automapping)
        bitmap_set(show2dwall, wallnum);

    if (pr_verbosity >= 3) VLOG_F(LOG_PR, "Finished drawing wall %i.", wallnum);
}

// HSR
static void         polymer_computeplane(_prplane* p)
{
    GLfloat         vec1[5], vec2[5], norm, r;// BxN[3], NxT[3], TxB[3];
    int32_t         i;
    _prvert*        buffer;
    GLfloat*        plane;

    if (p->indices && (p->indicescount < 3))
        return; // corrupt sector (E3L4, I'm looking at you)

    buffer = p->buffer;
    plane = p->plane;

    i = 0;
    do
    {
        int const imax = (p->indices) ? (p->indicescount) : (p->vertcount);
        int const index0 = INDICE(0);
        if (index0 > imax) return;
        int const index1 = INDICE(1);
        if (index1 > imax) return;
        int const index2 = INDICE(2);
        if (index2 > imax) return;

        vec1[0] = buffer[index1].x - buffer[index0].x; //x1
        vec1[1] = buffer[index1].y - buffer[index0].y; //y1
        vec1[2] = buffer[index1].z - buffer[index0].z; //z1
        vec1[3] = buffer[index1].u - buffer[index0].u; //s1
        vec1[4] = buffer[index1].v - buffer[index0].v; //t1

        vec2[0] = buffer[index2].x - buffer[index1].x; //x2
        vec2[1] = buffer[index2].y - buffer[index1].y; //y2
        vec2[2] = buffer[index2].z - buffer[index1].z; //z2
        vec2[3] = buffer[index2].u - buffer[index1].u; //s2
        vec2[4] = buffer[index2].v - buffer[index1].v; //t2

        buildgl_crossproduct(vec2, vec1, plane);

        norm = plane[0] * plane[0] + plane[1] * plane[1] + plane[2] * plane[2];

        // hack to work around a precision issue with slopes
        if (norm >= 15000)
        {
            float tangent[3][3];
            float det;

            // normalize the normal/plane equation and calculate its plane norm
            norm = -1.f/Bsqrtf(norm);
            plane[0] *= norm;
            plane[1] *= norm;
            plane[2] *= norm;
            plane[3] = -(plane[0] * buffer->x + plane[1] * buffer->y + plane[2] * buffer->z);

            // calculate T and B
            r = 1.f / (vec1[3] * vec2[4] - vec2[3] * vec1[4]);

            // tangent
            tangent[0][0] = (vec2[4] * vec1[0] - vec1[4] * vec2[0]) * r;
            tangent[0][1] = (vec2[4] * vec1[1] - vec1[4] * vec2[1]) * r;
            tangent[0][2] = (vec2[4] * vec1[2] - vec1[4] * vec2[2]) * r;

            buildgl_normalize(&tangent[0][0]);

            // bitangent
            tangent[1][0] = (vec1[3] * vec2[0] - vec2[3] * vec1[0]) * r;
            tangent[1][1] = (vec1[3] * vec2[1] - vec2[3] * vec1[1]) * r;
            tangent[1][2] = (vec1[3] * vec2[2] - vec2[3] * vec1[2]) * r;

            buildgl_normalize(&tangent[1][0]);

            // normal
            tangent[2][0] = plane[0];
            tangent[2][1] = plane[1];
            tangent[2][2] = plane[2];

            INVERT_3X3(p->tbn, det, tangent);

            break;
        }
        i+= (p->indices) ? 3 : 1;
    }
    while ((p->indices && i < p->indicescount) ||
          (!p->indices && i < p->vertcount));
}


static FORCE_INLINE void polymer_transformpoint(const float *inpos, float *pos, const float *matrix)
{
    pos[0] = inpos[0] * matrix[0] +
             inpos[1] * matrix[4] +
             inpos[2] * matrix[8] +
                      + matrix[12];
    pos[1] = inpos[0] * matrix[1] +
             inpos[1] * matrix[5] +
             inpos[2] * matrix[9] +
                      + matrix[13];
    pos[2] = inpos[0] * matrix[2] +
             inpos[1] * matrix[6] +
             inpos[2] * matrix[10] +
                      + matrix[14];
}

static inline void  polymer_pokesector(int16_t const sectnum)
{
    auto sec = (usectorptr_t)&sector[sectnum];
    auto s   = prsectors[sectnum];
    auto wal = (uwallptr_t)&wall[sec->wallptr];
    int  i   = 0;

    if (!s->flags.uptodate)
        polymer_updatesector(sectnum);

    do
    {
        if ((wal->nextsector >= 0) && (!prsectors[wal->nextsector]->flags.uptodate))
            polymer_updatesector(wal->nextsector);
        if (!prwalls[sec->wallptr + i]->flags.uptodate)
            polymer_updatewall(sec->wallptr + i);
        wal++;
    }
    while (++i < sec->wallnum);
}

static void         polymer_extractfrustum(GLfloat* modelview, GLfloat* projection, float* frustum)
{
#if defined(__ANDROID__) && defined(EDUKE_SHARED_POLYMER_FRUSTUM)
    EDukeExtractPolymerFrustum(modelview, projection, frustum);
#else
    GLfloat         matrix[16];
    int32_t         i;

#ifdef __ANDROID__
    // The matrices are already on the CPU. Avoid making GL4ES dirty its texture
    // matrix state and query it back just to extract the view frustum.
    for (int col = 0; col < 4; ++col)
        for (int row = 0; row < 4; ++row)
            matrix[col * 4 + row] = projection[row] * modelview[col * 4]
                + projection[4 + row] * modelview[col * 4 + 1]
                + projection[8 + row] * modelview[col * 4 + 2]
                + projection[12 + row] * modelview[col * 4 + 3];
#else
    glMatrixMode(GL_TEXTURE);
    glLoadMatrixf(projection);
    glMultMatrixf(modelview);
    glGetFloatv(GL_TEXTURE_MATRIX, matrix);
    glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);
#endif

    i = 0;
    do
    {
        uint32_t ii = i<<2, iii = (i<<2) + 3;

        frustum[i] = matrix[iii] + matrix[ii];               // left
        frustum[i + 4] = matrix[iii] - matrix[ii];           // right
        frustum[i + 8] = matrix[iii] - matrix[ii + 1];     // top
        frustum[i + 12] = matrix[iii] + matrix[ii + 1];    // bottom
        frustum[i + 16] = matrix[iii] - matrix[ii + 2];    // far
    }
    while (++i < 4);
#endif

    if (pr_verbosity >= 3) VLOG_F(LOG_PR, "Frustum extracted.");
}

static inline int polymer_planeinfrustum(_prplane const &plane, const float* frustum)
{
    int i=4, j, k;

    do
    {
        int const ii = i * 4;
        j = k = plane.vertcount - 1;

        do
        {
            k -= ((frustum[ii+0] * plane.buffer[j].x +
                   frustum[ii+1] * plane.buffer[j].y +
                   frustum[ii+2] * plane.buffer[j].z +
                   frustum[ii+3]) < 0.f);
        }
        while (j--);

        if (k == -1)
            return 0; // OUT !
    }
    while (i--);

    return 1;
}

static inline void  polymer_scansprites(int16_t sectnum, tspriteptr_t localtsprite, int32_t* localspritesortcnt)
{
    for (int i = headspritesect[sectnum];i >=0;i = nextspritesect[i])
    {
        auto spr = (uspriteptr_t)&sprite[i];
        if ((((spr->cstat&0x8000) == 0) || (showinvisibility)) &&
                (spr->xrepeat > 0) && (spr->yrepeat > 0) &&
                (*localspritesortcnt < MAXSPRITESONSCREEN))
        {
            // this function's localtsprite is either the tsprite global or
            // polymer_drawroom's locattsprite, so no aliasing
            renderMakeTSpriteFromSprite(&localtsprite[(*localspritesortcnt)++], i);
#if defined(__ANDROID__) && defined(EDUKE_ANDROID_VOIDSW) && DIAGNOSTICS
            if (!depth)
                if (auto* t = swCameraTrace(spr->picnum)) ++t->scanned;
#endif
        }
    }
}

#ifdef __ANDROID__
static bool polymer_snapWallOrnament(tspritetype const &spr, float &angle, float (&position)[3])
{
    constexpr float maxWallDistance = 8.f;
    constexpr float wallInset = 4.f;
    float closestDistance = maxWallDistance;
    int const top = spr.z - ((tilesiz[spr.picnum].y * spr.yrepeat) << 2);
    int const firstWall = sector[spr.sectnum].wallptr;
    int const endWall = firstWall + sector[spr.sectnum].wallnum;
    vec2f_t bestNormal = {};
    float bestDistance = 0.f;
    fix16_t bestAngle = 0;

    for (int i = firstWall; i < endWall; ++i)
    {
        auto const &start = wall[i];
        auto const &end = POINT2(i);
        int const dx = end.x - start.x;
        int const dy = end.y - start.y;
        if (!(dx || dy))
            continue;

        float const length = hypotf(float(dx), float(dy));
        vec2f_t const normal = { -float(dy) / length, float(dx) / length };
        float const x = float(spr.x - start.x);
        float const y = float(spr.y - start.y);
        float const distance = x * normal.x + y * normal.y;
        float const along = x * normal.y - y * normal.x;
        if (fabsf(distance) >= closestDistance || along < 0.f || along > length)
            continue;

        fix16_t const wallAngle = (gethiq16angle(-dx, -dy) + F16(1536)) & 0x7FFFFFF;
        if (fix16_to_float(fix16_abs(getq16angledelta(fix16_from_int(spr.ang), wallAngle))) > MAXINTERSECTIONANGDIFF)
            continue;

        if (start.nextsector >= 0 && !(start.cstat & CSTAT_WALL_1WAY))
        {
            auto const &neighbor = sector[start.nextsector];
            if (neighbor.ceilingz <= top && neighbor.floorz >= spr.z)
                continue;
        }

        closestDistance = fabsf(distance);
        bestNormal = normal;
        bestDistance = distance;
        bestAngle = wallAngle;
    }

    if (closestDistance == maxWallDistance)
        return false;

    angle = fix16_to_float((bestAngle + F16(1024)) & 0x7FFFFFF) * (360.f / 2048.f);
    float const inset = max(0.f, wallInset - bestDistance);
    position[0] += bestNormal.y * inset;
    position[2] -= bestNormal.x * inset;
    return true;
}
#endif

void                polymer_updatesprite(int32_t snum)
{
    int32_t         xsize, ysize, i, j;
    int32_t         tilexoff, tileyoff, xoff, yoff, centeryoff=0, heinum;
    auto const      tspr = tspriteptr[snum];
    float           xratio, yratio, ang;
    float           spos[3];
    const _prvert   *inbuffer;
    uint8_t         flipu, flipv;
    _prsprite       *s;

    const uint32_t cs = tspr->cstat;
    const uint32_t alignmask = (cs & CSTAT_SPRITE_ALIGNMENT);
    const uint8_t flooraligned = !!(cs & CSTAT_SPRITE_ALIGNMENT_FLOOR);

    if (pr_nullrender >= 3) return;

    if (pr_verbosity >= 3) VLOG_F(LOG_PR, "Updating sprite %i", snum);

    int32_t const curpicnum = tspr->picnum;

    if (tspr->owner < 0 || curpicnum < 0) return;

    if ((unsigned)tspr->owner >= MAXSPRITES+MAXUNIQHUDID) return;
    s = prsprites[tspr->owner];

    if (s == NULL)
    {
        s = prsprites[tspr->owner] = (_prsprite *)Xcalloc(1, sizeof(_prsprite));

        s->plane.buffer = s->quad;
        s->plane.vertcount = 4;
        s->plane.mapvbo_vertoffset = -1;
        s->hash = 0xDEADBEEF;
    }

#ifndef __ANDROID__
    if ((tspr->cstat & CSTAT_SPRITE_ALIGNMENT) && !s->plane.vbo)
    {
        if (pr_nullrender < 2)
        {
            glGenBuffers(1, &s->plane.vbo);
            buildgl_bindBuffer(GL_ARRAY_BUFFER, s->plane.vbo);
            glBufferData(GL_ARRAY_BUFFER, 4 * sizeof(_prvert), NULL, mapvbousage);
        }
    }
#endif

    if ((tspr->cstat & CSTAT_SPRITE_ALIGNMENT) && searchit != 2)
    {
        uint32_t const changed = XXH3_64bits((uint8_t *) tspr, offsetof(spritetype, owner));

        if (changed == s->hash)
            return;

        s->hash = changed;
    }

    polymer_getbuildmaterial(&s->plane.material, curpicnum, tspr->pal, tspr->shade,
                             sector[tspr->sectnum].visibility, DAMETH_MASK | DAMETH_CLAMPED);

    if (tspr->cstat & 2)
    {
        if (tspr->cstat & 512)
            s->plane.material.diffusemodulation[3] = 0x55;
        else
            s->plane.material.diffusemodulation[3] = 0xAA;
    }

    float f = s->plane.material.diffusemodulation[3] * (1.0f - spriteext[tspr->owner].alpha);
    s->plane.material.diffusemodulation[3] = (GLubyte)f;

    if (searchit == 2)
    {
        polymer_setupdiffusemodulation(&s->plane, 0x03, (GLubyte *) &tspr->owner);
        s->hash = 0xDEADBEEF;
    }

    if ((tspr->cstat & CSTAT_SPRITE_ALIGNMENT) == CSTAT_SPRITE_ALIGNMENT_FACING)
        xratio = (float)(tspr->xrepeat) * 0.20f; // 32 / 160
    else
        xratio = (float)(tspr->xrepeat) * 0.25f;

    yratio = (float)(tspr->yrepeat) * 0.25f;

    xsize = tilesiz[curpicnum].x;
    ysize = tilesiz[curpicnum].y;

    if (usehightile && h_xsize[curpicnum])
    {
        xsize = h_xsize[curpicnum];
        ysize = h_ysize[curpicnum];
    }

    xsize = (int32_t)(xsize * xratio);
    ysize = (int32_t)(ysize * yratio);

    tilexoff = (usehightile && h_xsize[curpicnum]) ? h_xoffs[curpicnum] : picanm[curpicnum].xofs;
    tileyoff = (usehightile && h_xsize[curpicnum]) ? h_yoffs[curpicnum] : picanm[curpicnum].yofs;

    heinum = tspriteGetSlope(tspr);

    if (heinum == 0)
    {
        tilexoff += (int32_t)tspr->xoffset;
        tileyoff += (int32_t)tspr->yoffset;
    }

    xoff = (int32_t)(tilexoff * xratio);
    yoff = (int32_t)(tileyoff * yratio);

    if ((tspr->cstat & 128) && !flooraligned)
    {
        if (alignmask == CSTAT_SPRITE_ALIGNMENT_FACING)
            yoff -= ysize / 2;
        else
            centeryoff = ysize / 2;
    }

    spos[0] = (float)tspr->y;
    spos[1] = -(float)(tspr->z) * (1.f/16.f);
    spos[2] = -(float)tspr->x;

#ifdef __ANDROID__
    // Build T(position)*Ry(-yaw)*Rx(-pitch)*T(offset)*S directly. The
    // compatibility GL stack is unnecessary for a CPU-only sprite transform.
    auto spriteTransform = [&](float yaw, float pitch, float tx, float ty, float tz,
                               float sx, float sy, float sz) {
        float const a = yaw * (float(M_PI) / 180.f);
        float const h = pitch * (float(M_PI) / 180.f);
        float const ca = cosf(a), sa = sinf(a), ch = cosf(h), sh = sinf(h);
        float const r[9] = { ca, 0.f, sa, sa*sh, ch, -ca*sh, -sa*ch, sh, ca*ch };
        for (int row = 0; row < 3; ++row)
        {
            spritemodelview[row] = r[row] * sx;
            spritemodelview[4+row] = r[3+row] * sy;
            spritemodelview[8+row] = r[6+row] * sz;
            spritemodelview[12+row] = spos[row] + r[row]*tx + r[3+row]*ty + r[6+row]*tz;
        }
        spritemodelview[3] = spritemodelview[7] = spritemodelview[11] = 0.f;
        spritemodelview[15] = 1.f;
    };
#else
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
#endif

    inbuffer = vertsprite;

    {
        const uint8_t xflip = !!(cs & CSTAT_SPRITE_XFLIP);
        const uint8_t yflip = !!(cs & CSTAT_SPRITE_YFLIP);

        // Initially set flipu and flipv.
        flipu = (xflip ^ flooraligned);
        flipv = (yflip && !flooraligned);

        if (pr_billboardingmode && alignmask == CSTAT_SPRITE_ALIGNMENT_FACING)
        {
            // do surgery on the face tspr to make it look like a wall sprite
            tspr->cstat |= CSTAT_SPRITE_ALIGNMENT_WALL;
            tspr->ang = (fix16_to_int(viewangle) + 1024) & 2047;
        }

        if (flipu)
            xoff = -xoff;

        if (yflip && alignmask != CSTAT_SPRITE_ALIGNMENT_FACING)
            yoff = -yoff;
    }

    switch (tspr->cstat & CSTAT_SPRITE_ALIGNMENT)
    {
    case CSTAT_SPRITE_ALIGNMENT_FACING:
        ang = (float)((fix16_to_int(viewangle)) & 2047) * (360.f/2048.f);

#ifdef __ANDROID__
        spriteTransform(ang, horizang, -xoff, yoff, 0.f, xsize, ysize, 1.f);
#else
        glTranslatef(spos[0], spos[1], spos[2]);
        glRotatef(-ang, 0.0f, 1.0f, 0.0f);
        glRotatef(-horizang, 1.0f, 0.0f, 0.0f);
        glTranslatef((float)(-xoff), (float)(yoff), 0.0f);
        glScalef((float)(xsize), (float)(ysize), 1.0f);
#endif
        break;
    case CSTAT_SPRITE_ALIGNMENT_WALL:
        {
            ang = (float)((tspr->ang + 1024) & 2047) * (360.f / 2048.f);

#ifdef __ANDROID__
            s->wallOrnament = polymer_snapWallOrnament(*tspr, ang, spos);
#else
            int const wallnum = polymost_findintersectingwall(*tspr);
            if (wallnum >= 0)
            {
                auto const &start = wall[wallnum];
                auto const &end = POINT2(wallnum);
                int const dx = end.x - start.x;
                int const dy = end.y - start.y;
                fix16_t const ang16 = (gethiq16angle(-dx, -dy) + F16(1536)) & 0x7FFFFFF;

                if ((dx || dy) && fix16_to_float(fix16_abs(getq16angledelta(fix16_from_int(tspr->ang), ang16))) <= MAXINTERSECTIONANGDIFF)
                {
                    ang = fix16_to_float(((ang16 + F16(1024)) & 0x7FFFFFF)) * (360.f / 2048.f);

                    // Keep the whole quad just inside the sector so distant walls
                    // cannot hide it when depth precision falls off.
                    float const invLength = 1.f / hypotf(float(dx), float(dy));
                    vec2f_t const normal = { -float(dy) * invLength, float(dx) * invLength };
                    float const distance = float(tspr->x - start.x) * normal.x + float(tspr->y - start.y) * normal.y;
                    float const inset = max(0.f, 2.f - distance);
                    spos[0] += normal.y * inset;
                    spos[2] -= normal.x * inset;
                }
            }
#endif

#ifdef __ANDROID__
            spriteTransform(ang, 0.f, -xoff, yoff-centeryoff, 0.f, xsize, ysize, 1.f);
#else
            glTranslatef(spos[0], spos[1], spos[2]);
            glRotatef(-ang, 0.0f, 1.0f, 0.0f);
            glTranslatef((float)(-xoff), (float)(yoff - centeryoff), 0.0f);
            glScalef((float)(xsize), (float)(ysize), 1.0f);
#endif
            break;
        }
    case CSTAT_SPRITE_ALIGNMENT_FLOOR:
    case CSTAT_SPRITE_ALIGNMENT_SLOPE:
    {
        float const sang = atan2f(float(heinum), 4096.f) * (180.f * float(M_1_PI));
        ang = (float)((tspr->ang + 1024) & 2047) * (360.f/2048.f);

#ifdef __ANDROID__
        float inset = 1.f;
#ifdef NBLOOD_ANDROID_RENDER
        // Build Z grows down. The normal floor inset would bury a ceiling
        // decal or leave a decal 16 Z units below it coplanar.
        int const gap = tspr->z - getceilzofslope(tspr->sectnum, tspr->x, tspr->y);
        if (!heinum && gap >= 0 && gap <= 16)
            inset = -1.f;
#endif
        spriteTransform(ang, sang, -xoff, inset, yoff, xsize, 1.f, ysize);
#else
        glTranslatef(spos[0], spos[1], spos[2]);
        glRotatef(-ang, 0.0f, 1.0f, 0.0f);
        glRotatef(-sang, 1.0f, 0.0f, 0.0f);
        glTranslatef((float)(-xoff), 1.0f, (float)(yoff));
        glScalef((float)(xsize), 1.0f, (float)(ysize));
#endif

        inbuffer = horizsprite;
        break;
    }
    }

#ifndef __ANDROID__
    glGetFloatv(GL_MODELVIEW_MATRIX, spritemodelview);
    glPopMatrix();
#endif

    s->plane.buffer = s->quad;
    Bmemcpy(s->quad, inbuffer, sizeof(s->quad));

    if (flipu || flipv)
    {
        i = 0;
        do
        {
            if (flipu)
                s->plane.buffer[i].u =
                (s->plane.buffer[i].u - 1.0f) * -1.0f;
            if (flipv)
                s->plane.buffer[i].v =
                (s->plane.buffer[i].v - 1.0f) * -1.0f;
        }
        while (++i < 4);
    }

    i = 0;
    do
        polymer_transformpoint(&inbuffer[i].x, &s->plane.buffer[i].x, spritemodelview);
    while (++i < 4);

    polymer_computeplane(&s->plane);

#ifndef __ANDROID__
    if (pr_nullrender < 2)
    {
        if (alignmask != CSTAT_SPRITE_ALIGNMENT_FACING)
        {
            buildgl_bindBuffer(GL_ARRAY_BUFFER, s->plane.vbo);
            glBufferSubData(GL_ARRAY_BUFFER, 0, 4 * sizeof(_prvert), s->plane.buffer);
            buildgl_bindBuffer(GL_ARRAY_BUFFER, 0);
        }
        else if (s->plane.vbo) // clean up the vbo if a wall/floor sprite becomes a face sprite
        {
            glDeleteBuffers(1, &s->plane.vbo);
            s->plane.vbo = 0;
        }
    }
#endif

#ifdef __ANDROID__
    if (alignmask != CSTAT_SPRITE_ALIGNMENT_FACING)
    {
        polymer_androidlightorder();
        polymer_resetplanelights(&s->plane);
        for (int n = 0; n < androidOrderedLightCount; ++n)
        {
            int const id = androidOrderedLights[n];
            if (polymer_planeinlight(s->plane, prlights[id])) polymer_addplanelight(&s->plane, id);
        }
    }
#else
    if (alignmask != CSTAT_SPRITE_ALIGNMENT_FACING)
    {
        int32_t curpriority = 0;

        polymer_resetplanelights(&s->plane);

        while (curpriority < pr_maxlightpriority)
        {
            i = j = 0;
            while (j < lightcount)
            {
                while (!prlights[i].flags.active)
                    i++;

                if (prlights[i].priority != curpriority)
                {
                    i++;
                    j++;
                    continue;
                }

                if (polymer_planeinlight(s->plane, prlights[i]))
                    polymer_addplanelight(&s->plane, i);
                i++;
                j++;
            }
            curpriority++;
        }
    }
#endif
}

// SKIES
static void polymer_getsky(int16_t picnum, uint8_t pal, int8_t shade)
{
    int32_t horizfrac;

#ifdef __ANDROID__
    // Pick one authored shade for this panorama independently of the
    // entry sector. In Build a lower shade value is brighter.
    if (!androidSkyShadeSet || cursky != picnum || curskypal != pal)
    {
        int8_t skyShade = shade;
        for (int i = 0; i < numsectors; ++i)
        {
            auto const &sec = sector[i];
            if ((sec.ceilingstat & 1) && sec.ceilingpicnum == picnum && sec.ceilingpal == pal)
                skyShade = min<int8_t>(skyShade, sec.ceilingshade);
            if ((sec.floorstat & 1) && sec.floorpicnum == picnum && sec.floorpal == pal)
                skyShade = min<int8_t>(skyShade, sec.floorshade);
        }
        curskyshade = skyShade;
    }
    androidSkyShadeSet = true;
#else
    curskyshade = shade;
#endif
    cursky = picnum;
    curskypal = pal;

    getpsky(cursky, &horizfrac, NULL, NULL, NULL);

    switch (horizfrac)
    {
    case 0:
        // psky always at same level wrt screen
        curskyangmul = 0.f;
        break;
    case 65536:
        // psky horiz follows camera horiz
        curskyangmul = 1.f;
        break;
    default:
        // sky has hard-coded parallax
        curskyangmul = 1 / DEFAULT_ARTSKY_ANGDIV;
        break;
    }
}

void         polymer_drawsky(int16_t tilenum, char palnum, int8_t shade)
{
    float           pos[3];
#ifndef EXHUMED_CLASSIC_ART_SKY
    pthtyp*         pth;
#endif

    pos[0] = fglobalposy;
    pos[1] = fglobalposz * (-1.f/16.f);
    pos[2] = -fglobalposx;

    glPushMatrix();
    glLoadIdentity();

    glLoadMatrixf(curskymodelviewmatrix);

    glTranslatef(pos[0], pos[1], pos[2]);
    glScalef(1000.0f, 1000.0f, 1000.0f);

#ifdef EXHUMED_CLASSIC_ART_SKY
    const int oldUseHighTile = usehightile;
    usehightile = 0;
    polymer_drawartsky(tilenum, palnum, shade);
    usehightile = oldUseHighTile;
#else
    drawingskybox = 1;
    pth = texcache_fetch(tilenum, 0, 0, DAMETH_NOMASK);
    drawingskybox = 0;

    if (pth && (pth->flags & PTH_SKYBOX))
        polymer_drawskybox(tilenum, palnum, shade);
    else
        polymer_drawartsky(tilenum, palnum, shade);
#endif

    glPopMatrix();
}

static void         polymer_initartsky(void)
{
    constexpr double factor = 2.0 * PI / (double)PSKYOFF_MAX;

    for (int i = 0; i < PSKYOFF_MAX; i++)
    {
        artskydata[i * 2 + 0] = -cosf(i * factor);
        artskydata[i * 2 + 1] = sinf(i * factor);
    }
}

static inline void polymer_drawartskyquad(int32_t p1, int32_t p2, GLfloat top, GLfloat bottom, GLfloat u0 = 0.0f, GLfloat u1 = 1.0f)
{
    polymost_startBufferedDrawing(4);
    polymost_bufferVert({ artskydata[(p1 * 2) + 1], top, artskydata[p1 * 2] }, { u0, 0.f });
    polymost_bufferVert({ artskydata[(p1 * 2) + 1], bottom, artskydata[p1 * 2] }, { u0, 1.f });
    polymost_bufferVert({ artskydata[(p2 * 2) + 1], bottom, artskydata[p2 * 2] }, { u1, 1.f });
    polymost_bufferVert({ artskydata[(p2 * 2) + 1], top, artskydata[p2 * 2] }, { u1, 0.f });
#ifdef __ANDROID__
    polymost_finishBufferedDrawing(GL_TRIANGLE_FAN);
#else
    polymost_finishBufferedDrawing(GL_QUADS);
#endif
}


#ifdef __ANDROID__
#if defined(EDUKE_ANDROID_VOIDSW) && DIAGNOSTICS
// Diagnostic only, automatically bounded per loaded board. GL getters can
// synchronize, so sample before one actual draw, never every strip. No
// glGetError: reading it would consume the game's error state.
static void swSkyTrace(SWSkyRoute route,int tile,int panel,int shade,int pal,
                       int strips=0,int vertices=0,float const *first=nullptr)
{
    if ((unsigned)tile>=MAXTILES || (unsigned)panel>=MAXTILES)return;
    const int lane=depth?2:((linkedRoomCapture>=0||linkedRoomSeeds)?1:0);
    const uint32_t now=timerGetTicks();
    SWSkyTraceKey key{route,tile,panel,qglobalang,qglobalhoriz,androidSkyXPanning,androidSkyYPanning,gtang};
    if(!swSkyTraceGate[lane].accept(now,key,lane==2?8u:SWSkyTraceGate::maxSamples))return;

    int32_t frac=0,bits=0,yoffs=0,yscale=0;
    auto const *offsets=getpsky(tile,&frac,&bits,&yoffs,&yscale);
    GLfloat p[16],m[16],mvp[16];
    glGetFloatv(GL_PROJECTION_MATRIX,p);
    glGetFloatv(GL_MODELVIEW_MATRIX,m);
    swSkyMvp(p,m,mvp);
    GLint mode=0,program=0,array=0,active=0,client=0,texture=0;
    glGetIntegerv(GL_MATRIX_MODE,&mode);glGetIntegerv(GL_CURRENT_PROGRAM,&program);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING,&array);glGetIntegerv(GL_ACTIVE_TEXTURE,&active);
    glGetIntegerv(GL_CLIENT_ACTIVE_TEXTURE,&client);glGetIntegerv(GL_TEXTURE_BINDING_2D,&texture);
    LOG_F(INFO,"SW_SKY_TRACE %u lane=%d route=%s tile=%d %dx%d panel=%d %dx%d shade=%d pal=%d type=%d bits=%d offset0=%d frac=%d yoff=%d scale=%d pan=%u,%u range=%d xdimen=%d ydimen=%d yawQ16=%d horizQ16=%d gtang=%.7g roll=%.7g depth=%d linked=%d strips=%d verts=%d",
          swSkyTraceGate[lane].samples,lane,swSkyRouteName(route),tile,int(tilesiz[tile].x),int(tilesiz[tile].y),
          panel,int(tilesiz[panel].x),int(tilesiz[panel].y),shade,pal,int(parallaxtype),bits,int(offsets[0]),frac,yoffs,yscale,
          unsigned(androidSkyXPanning),unsigned(androidSkyYPanning),viewingrange,xdimen,ydimen,qglobalang,qglobalhoriz,
          double(gtang),double(gtang*(fPI/2.f)),depth,linkedRoomCapture,strips,vertices);
    LOG_F(INFO,"SW_SKY_GL lane=%d mode=%x program=%d buffer=%d active=%x client=%x texture=%d PidentityErr=%.6g MidentityErr=%.6g MVPidentityErr=%.6g first=%g,%g,%g uv=%g,%g",
          lane,mode,program,array,active,client,texture,double(swSkyIdentityError(p)),double(swSkyIdentityError(m)),
          double(swSkyIdentityError(mvp)),first?double(first[0]):0.,first?double(first[1]):0.,first?double(first[2]):0.,
          first?double(first[3]):0.,first?double(first[4]):0.);
    char data[3][256]{};
    float const *matrices[3]={p,m,mvp};
    for(int a=0;a<3;++a)
    {
        size_t len=0;
        for(int i=0;i<16&&len<sizeof(data[a]);++i)
        {
            int n=snprintf(data[a]+len,sizeof(data[a])-len,"%s%.6g",i?",":"",double(matrices[a][i]));
            if(n<0)break;
            len+=size_t(n);
        }
    }
    LOG_F(INFO,"SW_SKY_MVP lane=%d P=[%s] M=[%s] MVP=[%s]",lane,data[0],data[1],data[2]);
}
#endif
static bool androidDrawFlatArtSky(int16_t tilenum, char palnum, int8_t shade,
                                 int32_t dapskybits, int32_t skyYOffset, int32_t skyYScale,
                                 int16_t const *skyTiles, GLfloat const (*glcolors)[3])
{
    // Ordinary main view only. Nested reflections retain the established
    // sky projection and clip state; true DEF cubemaps take a separate path.
    if (depth != 0 || linkedRoomSeeds || linkedRoomCapture >= 0 || viewingrange <= 0)
    {
#if defined(EDUKE_ANDROID_VOIDSW) && DIAGNOSTICS
        swSkyFallbackRoute=depth?SWSkyRoute::Nested:
            ((linkedRoomSeeds||linkedRoomCapture>=0)?SWSkyRoute::Linked:SWSkyRoute::InvalidView);
#endif
        return false;
    }

    int32_t horizfrac;
    getpsky(tilenum, &horizfrac, NULL, NULL, NULL);
    AndroidArtSkyInput in{};
    in.width = xdimen; in.height = ydimen;
    in.halfX = xdimen >> 1; in.halfY = ydimen >> 1;
    in.viewingRange = viewingrange; in.xdimScale = xdimscale;
    in.skyBits = dapskybits;
    in.baseTileWidth = tilesiz[tilenum].x; in.baseTileHeight = tilesiz[tilenum].y;
    in.logTileWidth = picsiz[tilenum] & 15; in.logTileHeight = picsiz[tilenum] >> 4;
    in.horizonFraction = horizfrac; in.yOffset = skyYOffset; in.yScale = skyYScale;
    in.xPanning = androidSkyXPanning; in.yPanning = androidSkyYPanning;
    in.yawQ16 = qglobalang; in.horizon = fix16_to_int(qglobalhoriz);
    in.parallaxType = parallaxtype;
    in.modernNPOT = g_loadedMapVersion >= 10 || (picanm[tilenum].tileflags & TILEFLAGS_TRUENPOT);
    in.roll = gtang * (fPI/2.f);
    for (int i=0; i<(1<<dapskybits); ++i)
    {
        in.panelWidth[i] = tilesiz[skyTiles[i]].x;
        in.panelHeight[i] = tilesiz[skyTiles[i]].y;
    }
    struct ClassicAngleTables
    {
        int16_t sine[2048],radar[1280];
        int32_t qradar[10240];
        ClassicAngleTables() { AndroidInitAngleTables(sine,radar,qradar); }
    };
    static ClassicAngleTables angles;
    static AndroidArtSkyPlan plan;
    if (!androidPlanArtSky(in,plan,angles.qradar,angles.sine))
    {
#if defined(EDUKE_ANDROID_VOIDSW) && DIAGNOSTICS
        swSkyFallbackRoute=SWSkyRoute::Planner;
        if(plan.quads.size()>=AndroidArtSkyPlan::maxQuads)swSkyFallbackRoute=SWSkyRoute::Budget;
        if(!in.modernNPOT && in.baseTileHeight<=512 && (1<<in.logTileHeight)!=in.baseTileHeight)
            swSkyFallbackRoute=SWSkyRoute::LegacyNPOT;
        for(int p=0;p<(1<<in.skyBits);++p)
            if(in.panelHeight[p]!=in.baseTileHeight)swSkyFallbackRoute=SWSkyRoute::MixedHeight;
#endif
        return false;
    }

    // ART parallax is an infinite screen-plane background, not world
    // geometry. Restore both matrices immediately after the bounded draw.
    // Leave the original shader/material, depth and texture-cache path.
    bool const flatSkyCull = glIsEnabled(GL_CULL_FACE);
    buildgl_setDisabled(GL_CULL_FACE);
    buildgl_setEnabled(GL_TEXTURE_2D);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    // Polymost's nonpersistent staging array is only eight vertices. Give
    // sky strips their own fixed-capacity client memory; never write into
    // the shared stream. GL4ES arrays_to_renderlist copies client arrays,
    // and the direct path consumes them at draw time. Alternate addresses
    // so non-default-VAO cached vertex states cannot reuse a previous batch.
    static AndroidArtSkyBatch batches[2];
    static unsigned nextBatch=0;
#if defined(EDUKE_ANDROID_VOIDSW) && DIAGNOSTICS
    bool firstTraceBatch=true;
#endif
    int boundPanel=-1;
    for (size_t i=0; i<plan.quads.size();)
    {
        int const panel=plan.quads[i].panel;
        if (panel != boundPanel)
        {
            if (boundPanel >= 0)
            {
                polymost_resetVertexPointers();
                polymer_postrotatesprite();
            }
            boundPanel=panel;
            glClientActiveTexture(GL_TEXTURE0);
            polymer_inb4rotatesprite(skyTiles[boundPanel], palnum, shade, DAMETH_CLAMPED);
            glColor4f(glcolors[boundPanel][0], glcolors[boundPanel][1], glcolors[boundPanel][2], 1.0f);
        }
        auto &batch=batches[nextBatch++&1u];
        batch.count=0;
        while(i<plan.quads.size() && plan.quads[i].panel==panel &&
              androidAppendArtSkyQuad(in,plan,plan.quads[i],batch))++i;
        buildgl_bindBuffer(GL_ARRAY_BUFFER,0);
        glClientActiveTexture(GL_TEXTURE0);
        glVertexPointer(3,GL_FLOAT,5*sizeof(float),batch.vertices);
        glTexCoordPointer(2,GL_FLOAT,5*sizeof(float),batch.vertices[0]+3);
#ifdef USE_GLEXT
        if (r_detailmapping)
        {
            glClientActiveTexture(GL_TEXTURE3);
            glTexCoordPointer(2,GL_FLOAT,5*sizeof(float),batch.vertices[0]+3);
        }
        if (r_glowmapping)
        {
            glClientActiveTexture(GL_TEXTURE4);
            glTexCoordPointer(2,GL_FLOAT,5*sizeof(float),batch.vertices[0]+3);
        }
        glClientActiveTexture(GL_TEXTURE0);
#endif
#if defined(EDUKE_ANDROID_VOIDSW) && DIAGNOSTICS
        if(firstTraceBatch)
        {
            swSkyTrace(SWSkyRoute::Flat,tilenum,skyTiles[boundPanel],shade,palnum,int(plan.quads.size()),
                       batch.count,batch.vertices[0]);
            firstTraceBatch=false;
        }
#endif
        glDrawArrays(GL_TRIANGLES,0,batch.count);
    }
    if (boundPanel>=0)
    {
        polymost_resetVertexPointers();
        polymer_postrotatesprite();
    }
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    if (flatSkyCull) buildgl_setEnabled(GL_CULL_FACE);
    return true;
}
#endif

static void         polymer_drawartsky(int16_t tilenum, char palnum, int8_t shade)
{
    pthtyp*         pth;
    int16_t         skyTiles[PSKYOFF_MAX];
    GLfloat         glcolors[PSKYOFF_MAX][3];
    int32_t         i, j;
    constexpr GLfloat baseHalfHeight = 2.45f / 2.0f;

    int32_t dapskybits, skyYOffset, skyYScale;
    const int8_t *dapskyoff = getpsky(tilenum, NULL, &dapskybits, &skyYOffset, &skyYScale);
    dapskybits = clamp(dapskybits, 0, 4);

    // Match the ART mapping used by Polymost: positive texture Y offset
    // places the center of the image above the unshifted horizon.
    float const scale = skyYScale > 0 ? skyYScale / 65536.f : 1.f;
    float const halfHeight = baseHalfHeight * scale;
    int const tileHeight = tilesiz[tilenum].y;
    float const center = tileHeight > 0 ? 2.f * halfHeight * skyYOffset / tileHeight : 0.f;
    const int32_t numskytiles = 1<<dapskybits;
    const int32_t numskytilesm1 = numskytiles-1;

#ifdef __ANDROID__
    bool legacyArtSky = true;
#endif
    i = 0;
    while (i < numskytiles)
    {
        int16_t picnum = tilenum + dapskyoff[i];
        // Prevent oob by bad user input:
        picnum = clamp<int16_t>(picnum, 0, MAXTILES - 1);

        tileUpdatePicnum(&picnum, 0);
        if (!waloff[picnum])
            tileLoad(picnum);
        pth = texcache_fetch(picnum, palnum, 0, DAMETH_NOMASK);
        skyTiles[i] = picnum;
#ifdef __ANDROID__
        if (pth && (pth->flags & PTH_HIGHTILE)) legacyArtSky = false;
#endif

        glcolors[i][0] = glcolors[i][1] = glcolors[i][2] = getshadefactor(shade);

        if (pth)
        {
            // tinting
            polytintflags_t const tintflags = hictinting[palnum].f;
            if (!(tintflags & HICTINT_PRECOMPUTED))
            {
                if (pth->flags & PTH_HIGHTILE)
                {
                    if (pth->palnum != palnum || (pth->effects & HICTINT_IN_MEMORY) || (tintflags & HICTINT_APPLYOVERALTPAL))
                        hictinting_apply(glcolors[i], palnum);
                }
                else if (tintflags & (HICTINT_USEONART|HICTINT_ALWAYSUSEART))
                    hictinting_apply(glcolors[i], palnum);
            }

            // global tinting
            if ((pth->flags & PTH_HIGHTILE) && have_basepal_tint())
                hictinting_apply(glcolors[i], MAXPALOOKUPS-1);

            globaltinting_apply(glcolors[i]);
        }

        i++;
    }
#ifdef __ANDROID__
    if (legacyArtSky && androidDrawFlatArtSky(tilenum, palnum, shade, dapskybits, skyYOffset, skyYScale, skyTiles, glcolors))
    {
        buildgl_bindSamplerObject(0, 0);
        buildgl_setDisabled(GL_TEXTURE_2D);
        return;
    }
#endif
    buildgl_setEnabled(GL_TEXTURE_2D);
    i = 0;
    j = 0;
    int32_t const increment = PSKYOFF_MAX>>max(3, dapskybits);  // In Polymer, an ART sky has 8 or 16 sides...
//    buildgl_bindSamplerObject(0, PTH_TEMP_SKY_HACK);
    while (i < PSKYOFF_MAX)
    {
#ifdef __ANDROID__
        // Keep the ART tile count from the map independently of the
        // number of faces used to draw the sky.
        int const facesPerTile = (PSKYOFF_MAX / increment) / numskytiles;
        int const tileofs = (j / facesPerTile) & numskytilesm1;
        float const u0 = float(j % facesPerTile) / facesPerTile;
        float const u1 = u0 + 1.0f / facesPerTile;
#else
        int const tileofs = j & numskytilesm1;
        constexpr float u0 = 0.0f, u1 = 1.0f;
#endif

        polymer_inb4rotatesprite(skyTiles[tileofs], palnum, shade, DAMETH_CLAMPED);
        glColor4f(glcolors[tileofs][0], glcolors[tileofs][1], glcolors[tileofs][2], 1.0f);
#if defined(__ANDROID__) && defined(EDUKE_ANDROID_VOIDSW) && DIAGNOSTICS
        if(i==0) swSkyTrace(legacyArtSky?swSkyFallbackRoute:SWSkyRoute::HighTile,tilenum,skyTiles[tileofs],shade,palnum,
                           PSKYOFF_MAX/increment,4);
#endif
        polymer_drawartskyquad(i, (i + increment) & (PSKYOFF_MAX - 1), center + halfHeight, center - halfHeight, u0, u1);
        polymer_postrotatesprite();

        i += increment;
        ++j;
    }

    buildgl_bindSamplerObject(0, 0);
    buildgl_setDisabled(GL_TEXTURE_2D);
}

static void         polymer_drawskybox(int16_t tilenum, char palnum, int8_t shade)
{
    pthtyp*         pth;
    int32_t         i;
    GLfloat         color[3];

    if (skyboxdatavbo == 0)
    {
        glGenBuffers(1, &skyboxdatavbo);

        buildgl_bindBuffer(GL_ARRAY_BUFFER, skyboxdatavbo);
        glBufferData(GL_ARRAY_BUFFER, 4 * sizeof(GLfloat) * 5 * 6, skyboxdata, modelvbousage);

        buildgl_bindBuffer(GL_ARRAY_BUFFER, 0);
    }

    buildgl_bindBuffer(GL_ARRAY_BUFFER, skyboxdatavbo);

    tileUpdatePicnum(&tilenum, 0);

    _prmaterial     skymaterial;
    drawingskybox = 1;
    polymer_getbuildmaterial(&skymaterial, tilenum, palnum, shade, 0, PTH_HIGHTILE|PTH_CLAMPED);
    auto skymaterialbits = polymer_bindmaterial(&skymaterial, NULL, 0);
    buildgl_bindSamplerObject(0, PTH_HIGHTILE|PTH_CLAMPED);

    i = 0;
    while (i < 6)
    {
        drawingskybox = i + 1;
        pth = texcache_fetch(tilenum, palnum, 0, DAMETH_CLAMPED);

        color[0] = color[1] = color[2] = getshadefactor(shade);

        if (pth)
        {
            // tinting
            polytintflags_t const tintflags = hictinting[palnum].f;
            if (!(tintflags & HICTINT_PRECOMPUTED))
            {
                if (pth->flags & PTH_HIGHTILE)
                {
                    if (pth->palnum != palnum || (pth->effects & HICTINT_IN_MEMORY) || (tintflags & HICTINT_APPLYOVERALTPAL))
                        hictinting_apply(color, palnum);
                }
                else if (tintflags & (HICTINT_USEONART|HICTINT_ALWAYSUSEART))
                    hictinting_apply(color, palnum);
            }

            // global tinting
            if ((pth->flags & PTH_HIGHTILE) && have_basepal_tint())
                hictinting_apply(color, MAXPALOOKUPS-1);

            globaltinting_apply(color);
        }

        glColor4f(color[0], color[1], color[2], 1.0);
        buildgl_setEnabled(GL_TEXTURE_2D);
        buildgl_bindTexture(GL_TEXTURE_2D, pth ? pth->glpic : 0);
        glVertexPointer(3, GL_FLOAT, 5 * sizeof(GLfloat), (GLfloat*)(4 * 5 * i * sizeof(GLfloat)));
        glTexCoordPointer(2, GL_FLOAT, 5 * sizeof(GLfloat), (GLfloat*)(((4 * 5 * i) + 3) * sizeof(GLfloat)));
#if defined(__ANDROID__) && defined(EDUKE_ANDROID_VOIDSW) && DIAGNOSTICS
        if(i==0)swSkyTrace(SWSkyRoute::DefCube,tilenum,tilenum,shade,palnum,6,4);
#endif
#ifdef __ANDROID__
            glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
#else
            glDrawArrays(GL_QUADS, 0, 4);
#endif
        buildgl_setDisabled(GL_TEXTURE_2D);

        i++;
    }
    drawingskybox = 0;

    polymer_unbindmaterial(skymaterialbits);
    buildgl_bindBuffer(GL_ARRAY_BUFFER, 0);
}

// MDSPRITES
void polymer_drawmdsprite(tspriteptr_t tspr)
{
    md3model_t*     m;
    mdskinmap_t*    sk;
    md3surf_t       *s;
    char            targetpal, usinghighpal, foundpalskin;
    float           spos2[3], spos[3], tspos[3], lpos[3], tlpos[3], vec[3], mat[4][4];
    float           ang;
    float           scale;
    double          det;
    int32_t         surfi, i, j;
    GLubyte*        color;
    int32_t         materialbits;
    float           sradius, lradius;
    int16_t         modellights[PR_MAXPLANELIGHTS];
    char            modellightcount;
    uint8_t         curpriority;

    uint8_t lpal = (tspr->owner >= MAXSPRITES) ? tspr->pal : sprite[tspr->owner].pal;

    m = (md3model_t*)models[tile2model[Ptile2tile(tspr->picnum,lpal)].modelid];
    updateanimation((md2model_t *)m,tspr,lpal);

    if (m->indices == NULL)
        polymer_loadmodelvbos(m);

    auto const tsprflags = tspr->clipdist;

    // Hackish, but that means it's a model drawn by rotatesprite.
    if (tspriteptr[maxspritesonscreen] == tspr) {
        spos[0] = fglobalposy;
        spos[1] = fglobalposz * (-1.f/16.f);
        spos[2] = -fglobalposx;

        // The coordinates are actually floats disguised as int in this case
        vec3f_t v = *(vec3f_t*)&tspr->xyz;

        spos2[0] = v.y - fglobalposy;
        spos2[1] = (v.z - fglobalposz) * (-1.f/16.f);
        spos2[2] = fglobalposx - v.x;

        ang = fix16_to_float((fix16_from_int((tspr->ang+spriteext[tspr->owner].mdangoff-globalang) & 2047) + qglobalang) & 0x7FFFFFF) * (360.f/2048.f);
    } else {
        spos[0] = (float)tspr->y+spriteext[tspr->owner].mdposition_offset.y;
        spos[1] = -(float)(tspr->z+spriteext[tspr->owner].mdposition_offset.z) * (1.f/16.f);
        spos[2] = -(float)(tspr->x+spriteext[tspr->owner].mdposition_offset.x);

        spos2[0] = spos2[1] = spos2[2] = 0.0f;

        ang = (float)((tspr->ang+spriteext[tspr->owner].mdangoff) & 2047) * (360.f/2048.f);
    }

    ang -= 90.0f;

    if (tspr->cstat & CSTAT_SPRITE_ALIGNMENT_FLOOR)
        ang -= 90.0f;

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    scale = m->scale * 0.25f;

    if (pr_overridemodelscale) {
        scale *= pr_overridemodelscale;
    } else {
        scale *= m->bscale;
    }

    if (tspriteptr[maxspritesonscreen] == tspr) {
        float playerang = fix16_to_float(qglobalang & 0x7FFFFFF) * (360.f/2048.f) - 90.0f;
        float radplayerang = fix16_to_float(qglobalang & 0x7FFFFFF) * (2.0f * fPI / 2048.0f);
        float cosminusradplayerang = cosf(-radplayerang);
        float sinminusradplayerang = sinf(-radplayerang);
        float hudzoom = 65536.f / spriteext[tspr->owner].mdpivot_offset.z;

        glTranslatef(spos[0], spos[1], spos[2]);
        glRotatef(horizang, -cosminusradplayerang, 0.0f, sinminusradplayerang);
        glRotatef(spriteext[tspr->owner].mdroll * (360.f/2048.f), sinminusradplayerang, 0.0f, cosminusradplayerang);
        glRotatef(-playerang, 0.0f, 1.0f, 0.0f);
        glScalef(hudzoom, 1.0f, 1.0f);
        glRotatef(playerang, 0.0f, 1.0f, 0.0f);
        glTranslatef(spos2[0], spos2[1], spos2[2]);
        glRotatef(-ang, 0.0f, 1.0f, 0.0f);
    } else {
        glTranslatef(spos[0], spos[1], spos[2]);
        glRotatef(-ang, 0.0f, 1.0f, 0.0f);
    }
    if (tspr->cstat & CSTAT_SPRITE_ALIGNMENT_FLOOR)
    {
        glTranslatef(0.0f, 0.0, -(float)(tilesiz[tspr->picnum].y * tspr->yrepeat) / 8.0f);
        glRotatef(90.0f, 0.0f, 0.0f, 1.0f);
    }
    else
        glRotatef(-90.0f, 1.0f, 0.0f, 0.0f);

    if ((tspr->cstat & 128) && !(tspr->cstat & CSTAT_SPRITE_ALIGNMENT_FLOOR))
        glTranslatef(0.0f, 0.0, -(float)(tilesiz[tspr->picnum].y * tspr->yrepeat) / 8.0f);

    // yoffset differs from zadd in that it does not follow cstat&8 y-flipping
    glTranslatef(0.0f, 0.0, m->yoffset * 64 * scale * tspr->yrepeat);

    if (tspr->cstat & 8)
    {
        glTranslatef(0.0f, 0.0, (float)(tilesiz[tspr->picnum].y * tspr->yrepeat) / 4.0f);
        glScalef(1.0f, 1.0f, -1.0f);
    }

    if (tspr->cstat & 4)
        glScalef(1.0f, -1.0f, 1.0f);

    if (!(tspr->cstat & 4) != !(tspr->cstat & 8)) {
        // Only inverting one coordinate will reverse the winding order of
        // faces, so we need to account for that when culling.
        SWITCH_CULL_DIRECTION;
    }

    glScalef(scale * tspr->xrepeat, scale * tspr->xrepeat, scale * tspr->yrepeat);
    glTranslatef(0.0f, 0.0, m->zadd * 64);

    // scripted model rotation
    if (tspr->owner < MAXSPRITES &&
        (spriteext[tspr->owner].mdpitch || spriteext[tspr->owner].mdroll))
    {
        float       pitchang, rollang, offsets[3];

        pitchang = (float)(spriteext[tspr->owner].mdpitch) * (360.f/2048.f);
        rollang = (float)(spriteext[tspr->owner].mdroll) * (360.f/2048.f);

        offsets[0] = -spriteext[tspr->owner].mdpivot_offset.x / (scale * tspr->xrepeat);
        offsets[1] = -spriteext[tspr->owner].mdpivot_offset.y / (scale * tspr->xrepeat);
        offsets[2] = (float)(spriteext[tspr->owner].mdpivot_offset.z) * (1.f/16.f) / (scale * tspr->yrepeat);

        glTranslatef(-offsets[0], -offsets[1], -offsets[2]);

        glRotatef(pitchang, 0.0f, 1.0f, 0.0f);
        glRotatef(rollang, -1.0f, 0.0f, 0.0f);

        glTranslatef(offsets[0], offsets[1], offsets[2]);
    }

    glGetFloatv(GL_MODELVIEW_MATRIX, spritemodelview);

    glPopMatrix();
    glPushMatrix();
    glMultMatrixf(spritemodelview);

    // invert this matrix to get the polymer -> mdsprite space
    memcpy(mat, spritemodelview, sizeof(float) * 16);
    INVERT_4X4(mdspritespace, det, mat);

    // debug code for drawing the model bounding sphere
//     glDisable(GL_TEXTURE_2D);
//     glBegin(GL_LINES);
//     glColor4f(1.0, 0.0, 0.0, 1.0);
//     glVertex3f(m->head.frames[m->cframe].cen.x,
//                 m->head.frames[m->cframe].cen.y,
//                 m->head.frames[m->cframe].cen.z);
//     glVertex3f(m->head.frames[m->cframe].cen.x + m->head.frames[m->cframe].r,
//                 m->head.frames[m->cframe].cen.y,
//                 m->head.frames[m->cframe].cen.z);
//     glColor4f(0.0, 1.0, 0.0, 1.0);
//     glVertex3f(m->head.frames[m->cframe].cen.x,
//                 m->head.frames[m->cframe].cen.y,
//                 m->head.frames[m->cframe].cen.z);
//     glVertex3f(m->head.frames[m->cframe].cen.x,
//                 m->head.frames[m->cframe].cen.y + m->head.frames[m->cframe].r,
//                 m->head.frames[m->cframe].cen.z);
//     glColor4f(0.0, 0.0, 1.0, 1.0);
//     glVertex3f(m->head.frames[m->cframe].cen.x,
//                 m->head.frames[m->cframe].cen.y,
//                 m->head.frames[m->cframe].cen.z);
//     glVertex3f(m->head.frames[m->cframe].cen.x,
//                 m->head.frames[m->cframe].cen.y,
//                 m->head.frames[m->cframe].cen.z + m->head.frames[m->cframe].r);
//     glEnd();
//     glEnable(GL_TEXTURE_2D);

    polymer_getscratchmaterial(&mdspritematerial);

    color = mdspritematerial.diffusemodulation;

    color[0] = color[1] = color[2] =
        (GLubyte)(((float)(numshades-min(max((tspr->shade * shadescale)+m->shadeoff,0.f),(float)numshades)))/((float)numshades) * 0xFF);

    usinghighpal = (pr_highpalookups && polymer_havehighpalookup(curbasepal, tspr->pal) && prhighpalookups[curbasepal][tspr->pal].map);

    // tinting
    polytintflags_t const tintflags = hictinting[tspr->pal].f;
    if (!usinghighpal && !(tintflags & HICTINT_PRECOMPUTED))
    {
        if (!(m->flags&1))
            hictinting_apply_ub(color, tspr->pal);
        else globalnoeffect=1; //mdloadskin reads this
    }

    // global tinting
    if (!usinghighpal && have_basepal_tint())
        hictinting_apply_ub(color, MAXPALOOKUPS-1);

    globaltinting_apply_ub(color);

    if (tspr->cstat & 2)
    {
        if (!(tspr->cstat&512))
            color[3] = 0xAA;
        else
            color[3] = 0x55;
    } else
        color[3] = 0xFF;

    {
        double f = color[3] * (1.0f - spriteext[tspr->owner].alpha);
        color[3] = (GLubyte)f;
    }

    if (searchit == 2)
    {
        color[0] = 0x03;
        color[1] = ((GLubyte *)(&tspr->owner))[0];
        color[2] = ((GLubyte *)(&tspr->owner))[1];
        color[3] = 0xFF;
    }

    if (pr_gpusmoothing)
        mdspritematerial.frameprogress = m->interpol;

    mdspritematerial.mdspritespace = GL_TRUE;

    modellightcount = 0;
    curpriority = 0;

    // light culling
    if (lightcount && (!depth || mirrors[depth-1].plane))
    {
        sradius = (m->head.frames[m->cframe].r * (1 - m->interpol)) +
                  (m->head.frames[m->nframe].r * m->interpol);

        sradius *= max(scale * tspr->xrepeat, scale * tspr->yrepeat);
        sradius /= 1000.0f;

        spos[0] = (m->head.frames[m->cframe].cen.x * (1 - m->interpol)) +
                  (m->head.frames[m->nframe].cen.x * m->interpol);
        spos[1] = (m->head.frames[m->cframe].cen.y * (1 - m->interpol)) +
                  (m->head.frames[m->nframe].cen.y * m->interpol);
        spos[2] = (m->head.frames[m->cframe].cen.z * (1 - m->interpol)) +
                  (m->head.frames[m->nframe].cen.z * m->interpol);

        polymer_transformpoint(spos, tspos, spritemodelview);
        polymer_transformpoint(tspos, spos, rootmodelviewmatrix);

#ifdef __ANDROID__
        polymer_androidlightorder();
        for (int n = 0; n < androidOrderedLightCount && modellightcount < PR_MAXPLANELIGHTS; ++n)
        {
            i = androidOrderedLights[n];
                lradius = prlights[i].range / 1000.0f;

                lpos[0] = (float)prlights[i].y;
                lpos[1] = -(float)prlights[i].z * (1.f/16.f);
                lpos[2] = -(float)prlights[i].x;

                polymer_transformpoint(lpos, tlpos, rootmodelviewmatrix);

                vec[0] = tlpos[0] - spos[0];
                vec[0] *= vec[0];
                vec[1] = tlpos[1] - spos[1];
                vec[1] *= vec[1];
                vec[2] = tlpos[2] - spos[2];
                vec[2] *= vec[2];

                if ((vec[0] + vec[1] + vec[2]) <= ((sradius+lradius) * (sradius+lradius)))
                    modellights[modellightcount++] = i;

        }
#else
        while (curpriority < pr_maxlightpriority)
        {
            i = j = 0;
            while (j < lightcount && modellightcount < PR_MAXPLANELIGHTS)
            {
                while (!prlights[i].flags.active)
                    i++;

                if (prlights[i].priority != curpriority)
                {
                    i++;
                    j++;
                    continue;
                }

                lradius = prlights[i].range / 1000.0f;

                lpos[0] = (float)prlights[i].y;
                lpos[1] = -(float)prlights[i].z * (1.f/16.f);
                lpos[2] = -(float)prlights[i].x;

                polymer_transformpoint(lpos, tlpos, rootmodelviewmatrix);

                vec[0] = tlpos[0] - spos[0];
                vec[0] *= vec[0];
                vec[1] = tlpos[1] - spos[1];
                vec[1] *= vec[1];
                vec[2] = tlpos[2] - spos[2];
                vec[2] *= vec[2];

                if ((vec[0] + vec[1] + vec[2]) <= ((sradius+lradius) * (sradius+lradius)))
                    modellights[modellightcount++] = i;

                i++;
                j++;
            }
            curpriority++;
        }
#endif
    }

    for (surfi=0;surfi<m->head.numsurfs;surfi++)
    {
        s = &m->head.surfs[surfi];
        //float *v0 = &s->geometry[m->cframe*s->numverts*15];
        //float *v1 = &s->geometry[m->nframe*s->numverts*15];

        // debug code for drawing model normals
//         glDisable(GL_TEXTURE_2D);
//         glBegin(GL_LINES);
//         glColor4f(1.0, 1.0, 1.0, 1.0);
//
//         int i = 0;
//         while (i < s->numverts)
//         {
//             glVertex3f(v0[(i * 6) + 0],
//                         v0[(i * 6) + 1],
//                         v0[(i * 6) + 2]);
//             glVertex3f(v0[(i * 6) + 0] + v0[(i * 6) + 3] * 100,
//                         v0[(i * 6) + 1] + v0[(i * 6) + 4] * 100,
//                         v0[(i * 6) + 2] + v0[(i * 6) + 5] * 100);
//             i++;
//         }
//         glEnd();
//         glEnable(GL_TEXTURE_2D);


        targetpal = tspr->pal;
        foundpalskin = 0;

        for (sk = m->skinmap; sk; sk = sk->next)
            if ((int32_t)sk->palette == tspr->pal &&
                 sk->skinnum == tile2model[Ptile2tile(tspr->picnum,lpal)].skinnum &&
                 sk->surfnum == surfi)
        {
            if (sk->specpower != 1.0)
                mdspritematerial.specmaterial[0] = sk->specpower;
            mdspritematerial.specmaterial[1] = sk->specfactor;
            foundpalskin = 1;
        }

        // If we have a global palette tint, the palskin won't do us any good
        if (curbasepal)
            foundpalskin = 0;

        if (!foundpalskin && usinghighpal) {
            // We don't have a specific skin defined for this palette
            // Use the base skin instead and plug in our highpalookup map
            targetpal = 0;
            mdspritematerial.highpalookupmap = prhighpalookups[curbasepal][tspr->pal].map;
        }

        mdspritematerial.diffusemap =
                mdloadskin((md2model_t *)m,tile2model[Ptile2tile(tspr->picnum,lpal)].skinnum,targetpal,surfi);
        if (!mdspritematerial.diffusemap)
            continue;

        if (!(tsprflags & TSPR_FLAGS_MDHACK))
        {
            mdspritematerial.detailmap =
                    mdloadskin((md2model_t *)m,tile2model[Ptile2tile(tspr->picnum,lpal)].skinnum,DETAILPAL,surfi);

            for (sk = m->skinmap; sk; sk = sk->next)
                if ((int32_t)sk->palette == DETAILPAL &&
                    sk->skinnum == tile2model[Ptile2tile(tspr->picnum,lpal)].skinnum &&
                    sk->surfnum == surfi)
                    mdspritematerial.detailscale[0] = mdspritematerial.detailscale[1] = sk->param;

            mdspritematerial.specmap =
                    mdloadskin((md2model_t *)m,tile2model[Ptile2tile(tspr->picnum,lpal)].skinnum,SPECULARPAL,surfi);

            mdspritematerial.normalmap =
                    mdloadskin((md2model_t *)m,tile2model[Ptile2tile(tspr->picnum,lpal)].skinnum,NORMALPAL,surfi);

            for (sk = m->skinmap; sk; sk = sk->next)
                if ((int32_t)sk->palette == NORMALPAL &&
                    sk->skinnum == tile2model[Ptile2tile(tspr->picnum,lpal)].skinnum &&
                    sk->surfnum == surfi) {
                    mdspritematerial.normalbias[0] = sk->specpower;
                    mdspritematerial.normalbias[1] = sk->specfactor;
                }

            mdspritematerial.glowmap =
                    mdloadskin((md2model_t *)m,tile2model[Ptile2tile(tspr->picnum,lpal)].skinnum,GLOWPAL,surfi);
        }

        glEnableClientState(GL_NORMAL_ARRAY);

        buildgl_bindBuffer(GL_ARRAY_BUFFER, m->texcoords[surfi]);
        glTexCoordPointer(2, GL_FLOAT, 0, 0);

        buildgl_bindBuffer(GL_ARRAY_BUFFER, m->geometry[surfi]);
        glVertexPointer(3, GL_FLOAT, sizeof(float) * 15, (GLfloat*)(m->cframe * s->numverts * sizeof(float) * 15));
        glNormalPointer(GL_FLOAT, sizeof(float) * 15, (GLfloat*)(m->cframe * s->numverts * sizeof(float) * 15) + 3);

        mdspritematerial.tbn = (GLfloat*)(m->cframe * s->numverts * sizeof(float) * 15) + 6;

        if (pr_gpusmoothing) {
            mdspritematerial.nextframedata = (GLfloat*)(m->nframe * s->numverts * sizeof(float) * 15);
        }

        buildgl_bindBuffer(GL_ELEMENT_ARRAY_BUFFER, m->indices[surfi]);

        curlight = 0;
        do {
            materialbits = polymer_bindmaterial(&mdspritematerial, modellights, modellightcount);
            glDrawElements(GL_TRIANGLES, s->numtris * 3, GL_UNSIGNED_INT, 0);
            polymer_unbindmaterial(materialbits);
        } while ((++curlight < modellightcount) && (curlight < pr_maxlightpasses));

        buildgl_bindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
        buildgl_bindBuffer(GL_ARRAY_BUFFER, 0);

        glDisableClientState(GL_NORMAL_ARRAY);
    }

    glPopMatrix();

    if (!(tspr->cstat & 4) != !(tspr->cstat & 8)) {
        SWITCH_CULL_DIRECTION;
    }

    globalnoeffect = 0;
}

static void         polymer_loadmodelvbos(md3model_t* m)
{
    int32_t         i;
    md3surf_t       *s;

    m->indices = (GLuint *)Xmalloc(m->head.numsurfs * sizeof(GLuint));
    m->texcoords = (GLuint *)Xmalloc(m->head.numsurfs * sizeof(GLuint));
    m->geometry = (GLuint *)Xmalloc(m->head.numsurfs * sizeof(GLuint));

    glGenBuffers(m->head.numsurfs, m->indices);
    glGenBuffers(m->head.numsurfs, m->texcoords);
    glGenBuffers(m->head.numsurfs, m->geometry);

    i = 0;
    while (i < m->head.numsurfs)
    {
        s = &m->head.surfs[i];

        buildgl_bindBuffer(GL_ELEMENT_ARRAY_BUFFER, m->indices[i]);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, s->numtris * sizeof(md3tri_t), s->tris, modelvbousage);

        buildgl_bindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);

        buildgl_bindBuffer(GL_ARRAY_BUFFER, m->texcoords[i]);
        glBufferData(GL_ARRAY_BUFFER, s->numverts * sizeof(md3uv_t), s->uv, modelvbousage);

        buildgl_bindBuffer(GL_ARRAY_BUFFER, m->geometry[i]);
        glBufferData(GL_ARRAY_BUFFER, s->numframes * s->numverts * sizeof(float) * (15), s->geometry, modelvbousage);

        buildgl_bindBuffer(GL_ARRAY_BUFFER, 0);
        i++;
    }
}

// MATERIALS
static void         polymer_getscratchmaterial(_prmaterial* material)
{
    // this function returns a material that won't validate any bits
    // make sure to keep it up to date with the validation logic in bindmaterial

    // PR_BIT_ANIM_INTERPOLATION
    material->frameprogress = 0.0f;
    material->nextframedata = (float*)-1;
    // PR_BIT_NORMAL_MAP
    material->normalmap = 0;
    material->normalbias[0] = material->normalbias[1] = 0.0f;
    material->tbn = NULL;
    // PR_BIT_ART_MAP
    material->artmap = 0;
    material->basepalmap = 0;
    material->lookupmap = 0;
#ifdef __ANDROID__
    material->packedlookupmap=0;
#endif
    // PR_BIT_DIFFUSE_MAP
    material->diffusemap = 0;
    material->diffusescale[0] = material->diffusescale[1] = 1.0f;
    // PR_BIT_HIGHPALOOKUP_MAP
    material->highpalookupmap = 0;
    // PR_BIT_DIFFUSE_DETAIL_MAP
    material->detailmap = 0;
    material->detailscale[0] = material->detailscale[1] = 1.0f;
    // PR_BIT_DIFFUSE_MODULATION
    material->diffusemodulation[0] =
            material->diffusemodulation[1] =
            material->diffusemodulation[2] =
            material->diffusemodulation[3] = 0xFF;
    // PR_BIT_SPECULAR_MAP
    material->specmap = 0;
    // PR_BIT_SPECULAR_MATERIAL
    material->specmaterial[0] = 15.0f;
    material->specmaterial[1] = 1.0f;
    // PR_BIT_MIRROR_MAP
    material->mirrormap = 0;
    // PR_BIT_GLOW_MAP
    material->glowmap = 0;
    // PR_BIT_PROJECTION_MAP
    material->mdspritespace = GL_FALSE;
}

static void         polymer_setupartmap(int16_t tilenum, char pal, int32_t meth)
{
    if (!prartmaps[tilenum]) {
        char *tilebuffer = (char *) waloff[tilenum];
        char *tempbuffer = (char *) Xmalloc(tilesiz[tilenum].x * tilesiz[tilenum].y);
        int i, j, k;

        i = k = 0;
        while (i < tilesiz[tilenum].y) {
            j = 0;
            while (j < tilesiz[tilenum].x) {
                tempbuffer[k] = tilebuffer[(j * tilesiz[tilenum].y) + i];
                k++;
                j++;
            }
            i++;
        }

        glGenTextures(1, &prartmaps[tilenum]);
        buildgl_bindTexture(GL_TEXTURE_2D, prartmaps[tilenum]);
        glTexImage2D(GL_TEXTURE_2D,
            0,
            PR_INDEX_FORMAT,
            tilesiz[tilenum].x,
            tilesiz[tilenum].y,
            0,
            PR_INDEX_FORMAT,
            GL_UNSIGNED_BYTE,
            tempbuffer);
#if defined(__ANDROID__) && defined(EDUKE_ANDROID_VOIDSW) && DIAGNOSTICS
        if (auto* t = swCameraTrace(tilenum))
        {
            ++t->uploads;
            if (t->sampled && t->sampledRender == t->renders && tilesiz[tilenum].x == 128 && tilesiz[tilenum].y == 128)
            {
                t->uploadFrame = t->renders;
                t->uploadName = prartmaps[tilenum];
                t->uploadHash = SwCameraTrace::hash((unsigned char const*)tempbuffer, true);
            }
        }
#endif

#if defined(__ANDROID__) && defined(EDUKE_SW_NPOT_TRACE) && DIAGNOSTICS
        static unsigned npotUploads;
        if (tilenum == 3338 && tilesiz[tilenum].x == 169 && tilesiz[tilenum].y == 149 &&
            AndroidProbeEnabled() && npotUploads < 8)
        {
            ++npotUploads;
            uint32_t hash = 2166136261u;
            for (int j=0; j<169*149; ++j)
                hash = (hash ^ (uint8_t)tempbuffer[j]) * 16777619u;
            LOG_F(INFO, "SW3338 ART texture=%u map=%d size=169x149 picsiz=%u flags=%u meth=0x%x hash=%08x",
                unsigned(prartmaps[tilenum]), int(g_loadedMapVersion), unsigned(picsiz[tilenum]),
                unsigned(picanm[tilenum].tileflags), unsigned(meth), unsigned(hash));
        }
#endif
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, 0);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, meth & DAMETH_CLAMPED ? GL_CLAMP_TO_EDGE : GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, meth & DAMETH_CLAMPED ? GL_CLAMP_TO_EDGE : GL_REPEAT);
        buildgl_bindTexture(GL_TEXTURE_2D, 0);
        Xfree(tempbuffer);
    }

    if (!prbasepalmaps[curbasepal]) {
        glGenTextures(1, &prbasepalmaps[curbasepal]);
        buildgl_bindTexture(GL_TEXTURE_2D, prbasepalmaps[curbasepal]);
        glTexImage2D(GL_TEXTURE_2D,
            0,
            GL_RGB,
            256,
            1,
            0,
            GL_RGB,
            GL_UNSIGNED_BYTE,
            basepaltable[curbasepal]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, 0);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        buildgl_bindTexture(GL_TEXTURE_2D, 0);
    }

    if (!prlookups[pal]) {
        glGenTextures(1, &prlookups[pal]);
        buildgl_bindTexture(PR_RECT_TARGET, prlookups[pal]);
        glTexImage2D(PR_RECT_TARGET,
            0,
            PR_INDEX_FORMAT,
            256,
            numshades,
            0,
            PR_INDEX_FORMAT,
            GL_UNSIGNED_BYTE,
            palookup[pal]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, 0);
        glTexParameteri(PR_RECT_TARGET, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(PR_RECT_TARGET, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(PR_RECT_TARGET, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(PR_RECT_TARGET, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        buildgl_bindTexture(PR_RECT_TARGET, 0);
    }
}

static _prbucket*   polymer_getbuildmaterial(_prmaterial* material, int16_t tilenum, char pal, int8_t shade, int8_t vis, int32_t cmeth)
{
    // find corresponding bucket; XXX key that with pr_buckets later, need to be tied to restartvid
    _prbucket *bucketptr = polymer_findbucket(tilenum, pal);

    polymer_getscratchmaterial(material);

    if (!waloff[tilenum])
        tileLoad(tilenum);

    // PR_BIT_DIFFUSE_MAP
    pthtyp *pth = texcache_fetch(tilenum, pal, 0, cmeth);

    if (pth)
    {
        material->diffusemap = pth->glpic;

        if (pth->hicr)
        {
            material->diffusescale[0] = pth->hicr->scale.x;
            material->diffusescale[1] = pth->hicr->scale.y;
        }
    }

    int32_t usinghighpal = 0;

    // Lazily fill in all the textures we need, move this to precaching later
    if (polymer_useartmapping() && !(globalflags & GLOBAL_NO_GL_TILESHADES) && polymer_eligible_for_artmap(tilenum, pth))
    {
        polytintflags_t const tintflags = hictinting[pal].f;

        if (tintflags & (HICTINT_USEONART|HICTINT_ALWAYSUSEART))
        {
            if (!(tintflags & HICTINT_APPLYOVERPALSWAP))
                pal = 0;
        }

        if (!prartmaps[tilenum] || !prbasepalmaps[curbasepal] || !prlookups[pal])
            polymer_setupartmap(tilenum, pal, cmeth);

        material->artmap = prartmaps[tilenum];
        material->basepalmap = prbasepalmaps[curbasepal];
        material->lookupmap = prlookups[pal];
#ifdef __ANDROID__
        material->packedlookupmap=polymer_androidpackedpalette(curbasepal,(uint8_t)pal);
#endif

        if (!material->basepalmap || !material->lookupmap) {
            material->artmap = 0;
        }

        material->shadeoffset = shade;
        material->visibility = (uint8_t)(vis+16);

        globaltinting_apply_ub(material->diffusemodulation);
        // all the stuff below is mutually exclusive with artmapping
        goto done;
    }

    // PR_BIT_HIGHPALOOKUP_MAP
    if (pr_highpalookups && polymer_havehighpalookup(curbasepal, pal)
        && prhighpalookups[curbasepal][pal].map && hicfindsubst(tilenum, 0)
        && (curbasepal || (hicfindsubst(tilenum, pal)->palnum != pal)))
    {
        material->highpalookupmap = prhighpalookups[curbasepal][pal].map;
        pal = 0;
        usinghighpal = 1;
    }

    if (pth)
    {
        if (pth->hicr)
        {
            // PR_BIT_SPECULAR_MATERIAL
            if (pth->hicr->specpower != 1.0f)
                material->specmaterial[0] = pth->hicr->specpower;
            material->specmaterial[1] = pth->hicr->specfactor;
        }

        // PR_BIT_DIFFUSE_MODULATION
        material->diffusemodulation[0] =
            material->diffusemodulation[1] =
            material->diffusemodulation[2] =
            (GLubyte)(getshadefactor(shade) * 0xFF);

        // tinting
        polytintflags_t const tintflags = hictinting[pal].f;
        if (!(tintflags & HICTINT_PRECOMPUTED))
        {
            if (pth->flags & PTH_HIGHTILE)
            {
                if (pth->palnum != pal || (pth->effects & HICTINT_IN_MEMORY) || (tintflags & HICTINT_APPLYOVERALTPAL))
                    hictinting_apply_ub(material->diffusemodulation, pal);
            }
            else if (tintflags & (HICTINT_USEONART|HICTINT_ALWAYSUSEART))
                hictinting_apply_ub(material->diffusemodulation, pal);
        }

        // global tinting
        if ((pth->flags & PTH_HIGHTILE) && !usinghighpal && have_basepal_tint())
            hictinting_apply_ub(material->diffusemodulation, MAXPALOOKUPS-1);

        globaltinting_apply_ub(material->diffusemodulation);

        // PR_BIT_GLOW_MAP
        if (r_fullbrights && pth->flags & PTH_HASFULLBRIGHT)
            material->glowmap = pth->ofb->glpic;
    }

    // PR_BIT_DIFFUSE_DETAIL_MAP
    if (hicfindsubst(tilenum, DETAILPAL, 1) && (pth = texcache_fetch(tilenum, DETAILPAL, 0, DAMETH_NOMASK)) &&
        pth->hicr && (pth->hicr->palnum == DETAILPAL))
    {
        material->detailmap = pth->glpic;
        material->detailscale[0] = pth->hicr->scale.x;
        material->detailscale[1] = pth->hicr->scale.y;
    }

    // PR_BIT_GLOW_MAP
    if (hicfindsubst(tilenum, GLOWPAL, 1) && (pth = texcache_fetch(tilenum, GLOWPAL, 0, DAMETH_MASK)) &&
        pth->hicr && (pth->hicr->palnum == GLOWPAL))
        material->glowmap = pth->glpic;

    // PR_BIT_SPECULAR_MAP
    if (hicfindsubst(tilenum, SPECULARPAL, 1) && (pth = texcache_fetch(tilenum, SPECULARPAL, 0, DAMETH_NOMASK)) &&
        pth->hicr && (pth->hicr->palnum == SPECULARPAL))
        material->specmap = pth->glpic;

    // PR_BIT_NORMAL_MAP
    if (hicfindsubst(tilenum, NORMALPAL, 1) && (pth = texcache_fetch(tilenum, NORMALPAL, 0, DAMETH_NOMASK)) &&
        pth->hicr && (pth->hicr->palnum == NORMALPAL))
    {
        material->normalmap = pth->glpic;
        material->normalbias[0] = pth->hicr->specpower;
        material->normalbias[1] = pth->hicr->specfactor;
    }

done:
#if defined(__ANDROID__) && defined(EDUKE_SW_NPOT_TRACE) && DIAGNOSTICS
    static unsigned npotMaterials;
    if (tilenum == 3338 && AndroidProbeEnabled() && npotMaterials < 12)
    {
        ++npotMaterials;
        LOG_F(INFO, "SW3338 material art=%u diffuse=%u base=%u lookup=%u packed=%u shade=%d visibility=%g scale=%g,%g",
            unsigned(material->artmap), unsigned(material->diffusemap), unsigned(material->basepalmap),
            unsigned(material->lookupmap), unsigned(material->packedlookupmap), int(material->shadeoffset),
            double(material->visibility), double(material->diffusescale[0]), double(material->diffusescale[1]));
    }
#endif
    if (bucketptr->invalidmaterial != 0)
    {
        bucketptr->material = *material;
        bucketptr->invalidmaterial = 0;
    }

    return bucketptr;
}

#ifdef __ANDROID__
void polymer_precacheuitile(int32_t tile, int32_t pal)
{
    if ((unsigned)tile >= MAXTILES || (unsigned)pal >= MAXPALOOKUPS
        || tilesiz[tile].x <= 0 || tilesiz[tile].y <= 0) return;
    _prmaterial material;
    polymer_getbuildmaterial(&material, tile, pal, 0, -16, DAMETH_CLAMPED | DAMETH_MASK);
}
#endif

static inline void polymer_bindmaterialtexture(int texunit, GLenum target, GLuint texture, int32_t samplerFlags)
{
    buildgl_bindSamplerObject(texunit, samplerFlags);
#ifdef __ANDROID__
    // Palettes and lookup maps are shared by most surfaces. Do not switch
    // texture units at all when the expected texture is already bound there.
    if ((uint32_t)inthash_find(&gl.state[texunit], target) == texture)
        return;
#endif
    buildgl_activeTexture(texunit + GL_TEXTURE0);
    buildgl_bindTexture(target, texture);
}

static int32_t      polymer_bindmaterial(const _prmaterial *material, const int16_t* lights, int matlightcount)
{
    int32_t         programbits;
    int32_t         texunit;

    programbits = 0;

    // --------- bit validation

    // PR_BIT_ANIM_INTERPOLATION
    if (material->nextframedata != ((float*)-1))
        programbits |= (1 << PR_BIT_ANIM_INTERPOLATION);

    // PR_BIT_LIGHTING_PASS
    if (curlight && matlightcount)
        programbits |= (1 << PR_BIT_LIGHTING_PASS);

    // PR_BIT_NORMAL_MAP
    if (pr_normalmapping && material->normalmap)
        programbits |= (1 << PR_BIT_NORMAL_MAP);

    // PR_BIT_ART_MAP
    if (polymer_useartmapping() && material->artmap &&
        !(globalflags & GLOBAL_NO_GL_TILESHADES) &&
        (overridematerial & (1 << PR_BIT_ART_MAP))) {
        programbits |= (1 << PR_BIT_ART_MAP);
#ifdef __ANDROID__
        if(pr_packedpalette && material->packedlookupmap) programbits |= (1 << PR_BIT_PACKED_PALETTE);
#endif
    } else
    // PR_BIT_DIFFUSE_MAP
    if (material->diffusemap) {
        programbits |= (1 << PR_BIT_DIFFUSE_MAP);
        programbits |= (1 << PR_BIT_DIFFUSE_MAP2);
    }

    // PR_BIT_HIGHPALOOKUP_MAP
    if (material->highpalookupmap)
        programbits |= (1 << PR_BIT_HIGHPALOOKUP_MAP);

    // PR_BIT_DIFFUSE_DETAIL_MAP
    if (r_detailmapping && material->detailmap)
        programbits |= (1 << PR_BIT_DIFFUSE_DETAIL_MAP);

    // PR_BIT_DIFFUSE_MODULATION
    programbits |= (1 << PR_BIT_DIFFUSE_MODULATION);

    // PR_BIT_SPECULAR_MAP
    if (pr_specularmapping && material->specmap)
        programbits |= (1 << PR_BIT_SPECULAR_MAP);

    // PR_BIT_SPECULAR_MATERIAL
    if ((material->specmaterial[0] != 15.0) || (material->specmaterial[1] != 1.0) || pr_overridespecular)
        programbits |= (1 << PR_BIT_SPECULAR_MATERIAL);

    // PR_BIT_MIRROR_MAP
    if (!curlight && material->mirrormap)
        programbits |= (1 << PR_BIT_MIRROR_MAP);

    // PR_BIT_FOG
    if (!material->artmap && !curlight && !material->mirrormap)
        programbits |= (1 << PR_BIT_FOG);

    // PR_BIT_GLOW_MAP
    if (!curlight && r_glowmapping && material->glowmap)
        programbits |= (1 << PR_BIT_GLOW_MAP);

    // PR_BIT_POINT_LIGHT
    if (matlightcount) {
        programbits |= (1 << PR_BIT_POINT_LIGHT);
        // PR_BIT_SPOT_LIGHT
        if (prlights[lights[curlight]].radius) {
            programbits |= (1 << PR_BIT_SPOT_LIGHT);
            // PR_BIT_SHADOW_MAP
            if (prlights[lights[curlight]].rtindex != -1) {
                programbits |= (1 << PR_BIT_SHADOW_MAP);
                programbits |= (1 << PR_BIT_PROJECTION_MAP);
            }
            // PR_BIT_LIGHT_MAP
            if (prlights[lights[curlight]].lightmap) {
                programbits |= (1 << PR_BIT_LIGHT_MAP);
                programbits |= (1 << PR_BIT_PROJECTION_MAP);
            }
        }
    }

    // material override
    programbits &= overridematerial;

    programbits |= (1 << PR_BIT_HEADER);
#ifdef NBLOOD_ANDROID_RENDER
    if (material == bloodSpriteMaterial)
        programbits |= (1 << PR_BIT_SPRITE_MASK);
#endif
    programbits |= (1 << PR_BIT_FOOTER);

    // --------- program compiling
#ifdef __ANDROID__
    // Indexed flat planes use one normal for every vertex; it was normalized
    // in the vertex shader. Models, normal maps and custom specular stay exact.
    if(pr_fastlight && (programbits&(1<<PR_BIT_ART_MAP)) && (programbits&(1<<PR_BIT_POINT_LIGHT))
        && !(programbits&(1<<PR_BIT_NORMAL_MAP)) && !(programbits&(1<<PR_BIT_ANIM_INTERPOLATION)))
        programbits|=(1<<PR_BIT_FAST_LIGHT_MATH);
#endif
    auto *program = polymer_getprogram(programbits);
#ifdef __ANDROID__
    if (!program && (programbits & (1 << PR_BIT_MIRROR_MAP)))
    {
#if defined(EDUKE_ANDROID_VOIDSW) && DIAGNOSTICS
        if (!swMirrorTrace.fallback && AndroidProbeEnabled())
        {
            swMirrorTrace.fallback = true;
            LOG_F(INFO, "SW mirror init=%u shader fallback bits=0x%x texture=%u",
                  mirrorProbe.generation, unsigned(programbits), unsigned(material->mirrormap));
        }
#endif
        auto fallback = *material;
        fallback.mirrormap = 0;
        return polymer_bindmaterial(&fallback, lights, matlightcount);
    }
#endif
    auto &prprogram = *program;

#ifdef __ANDROID__
    if (gl.currentShaderProgramID != prprogram.handle)
#endif
        buildgl_useShaderProgram(prprogram.handle);

#ifdef __ANDROID__
    bool const initializeSamplers = !(prprogram.androidUniformCacheFlags & 1);
# define PR_SET_SAMPLER(location, unit) do { if (initializeSamplers) glUniform1i(location, unit); } while (0)
# define PR_SET_VEC2(location, member, flag, pointer) do { \
    GLfloat const *value = (pointer); \
    if (!(prprogram.androidUniformCacheFlags & flag) || Bmemcmp(value, prprogram.member, sizeof(prprogram.member))) { \
        glUniform2fv(location, 1, value); Bmemcpy(prprogram.member, value, sizeof(prprogram.member)); \
        prprogram.androidUniformCacheFlags |= flag; \
    } } while (0)
# define PR_SET_ART_FLOAT(location, member, flag, expression) do { \
    GLfloat const value = (expression); \
    if (!(prprogram.androidUniformCacheFlags & flag) || prprogram.member != value) { \
        glUniform1f(location, value); prprogram.member = value; prprogram.androidUniformCacheFlags |= flag; \
    } } while (0)
#else
# define PR_SET_SAMPLER(location, unit) glUniform1i(location, unit)
# define PR_SET_VEC2(location, member, flag, pointer) glUniform2fv(location, 1, pointer)
# define PR_SET_ART_FLOAT(location, member, flag, expression) glUniform1f(location, expression)
#endif

    // --------- bit setup

    texunit = 0;
    buildgl_bindSamplerObject(texunit, (programbits & (1 << PR_BIT_ART_MAP)) ? PTH_INDEXED : PTH_HIGHTILE);

    // PR_BIT_ANIM_INTERPOLATION
    if (programbits & (1 << PR_BIT_ANIM_INTERPOLATION))
    {
        glEnableVertexAttribArray(prprogram.attrib_nextFrameData);
        if (prprogram.attrib_nextFrameNormal != -1)
            glEnableVertexAttribArray(prprogram.attrib_nextFrameNormal);
        glVertexAttribPointer(prprogram.attrib_nextFrameData,
                               3, GL_FLOAT, GL_FALSE,
                               sizeof(float) * 15,
                               material->nextframedata);
        if (prprogram.attrib_nextFrameNormal != -1)
            glVertexAttribPointer(prprogram.attrib_nextFrameNormal,
                                   3, GL_FLOAT, GL_FALSE,
                                   sizeof(float) * 15,
                                   material->nextframedata + 3);

        glUniform1f(prprogram.uniform_frameProgress, material->frameprogress);
    }

    // PR_BIT_LIGHTING_PASS
    if (programbits & (1 << PR_BIT_LIGHTING_PASS))
    {
        glPushAttrib(GL_COLOR_BUFFER_BIT);
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE);

        if (prlights[lights[curlight]].publicflags.negative) {
            glBlendEquation(GL_FUNC_REVERSE_SUBTRACT);
        }

    }

#ifdef __ANDROID__
    GLfloat const correction[4] = {
        (programbits & (1 << PR_BIT_LIGHTING_PASS)) ? min(1.0f, g_glColorCorrection.x) : g_glColorCorrection.x,
        g_glColorCorrection.y, g_glColorCorrection.z, g_glColorCorrection.w
    };
    if (!(prprogram.androidUniformCacheFlags & 2)
        || Bmemcmp(correction, prprogram.androidColorCorrection, sizeof(correction)))
    {
        glUniform4fv(prprogram.uniform_colorCorrection, 1, correction);
        Bmemcpy(prprogram.androidColorCorrection, correction, sizeof(correction));
        prprogram.androidUniformCacheFlags |= 2;
    }
#else
    if (programbits & (1 << PR_BIT_LIGHTING_PASS))
        glUniform4f(prprogram.uniform_colorCorrection, min(1.0f, g_glColorCorrection.x), g_glColorCorrection.y, g_glColorCorrection.z, g_glColorCorrection.w);
    else
        glUniform4f(prprogram.uniform_colorCorrection, g_glColorCorrection.x, g_glColorCorrection.y, g_glColorCorrection.z, g_glColorCorrection.w);
#endif

    // PR_BIT_NORMAL_MAP
    if (programbits & (1 << PR_BIT_NORMAL_MAP))
    {
        float pos[3], bias[2];

        pos[0] = fglobalposy;
        pos[1] = fglobalposz * (-1.f/16.f);
        pos[2] = -fglobalposx;

        polymer_bindmaterialtexture(texunit, GL_TEXTURE_2D, material->normalmap, (programbits & (1 << PR_BIT_ART_MAP)) ? PTH_INDEXED : PTH_HIGHTILE);

        if (material->mdspritespace == GL_TRUE) {
            float mdspritespacepos[3];
            polymer_transformpoint(pos, mdspritespacepos, (float *)mdspritespace);
            glUniform3fv(prprogram.uniform_eyePosition, 1, mdspritespacepos);
        } else
            glUniform3fv(prprogram.uniform_eyePosition, 1, pos);
        PR_SET_SAMPLER(prprogram.uniform_normalMap, texunit);
        if (pr_overrideparallax) {
            bias[0] = pr_parallaxscale;
            bias[1] = pr_parallaxbias;
            PR_SET_VEC2(prprogram.uniform_normalBias, androidNormalBias, 1024, bias);
        } else
            glUniform2fv(prprogram.uniform_normalBias, 1, material->normalbias);

        if (material->tbn) {
            glEnableVertexAttribArray(prprogram.attrib_T);
            glEnableVertexAttribArray(prprogram.attrib_B);
            glEnableVertexAttribArray(prprogram.attrib_N);

            glVertexAttribPointer(prprogram.attrib_T,
                                      3, GL_FLOAT, GL_FALSE,
                                      sizeof(float) * 15,
                                      material->tbn);
            glVertexAttribPointer(prprogram.attrib_B,
                                      3, GL_FLOAT, GL_FALSE,
                                      sizeof(float) * 15,
                                      material->tbn + 3);
            glVertexAttribPointer(prprogram.attrib_N,
                                      3, GL_FLOAT, GL_FALSE,
                                      sizeof(float) * 15,
                                      material->tbn + 6);
        }

        texunit++;
    }

    // PR_BIT_ART_MAP
    if (programbits & (1 << PR_BIT_ART_MAP))
    {
        polymer_bindmaterialtexture(texunit, GL_TEXTURE_2D, material->artmap, PTH_INDEXED);

        PR_SET_SAMPLER(prprogram.uniform_artMap, texunit);

        texunit++;

        polymer_bindmaterialtexture(texunit, GL_TEXTURE_2D, material->basepalmap, PTH_INDEXED|PTH_CLAMPED);

        PR_SET_SAMPLER(prprogram.uniform_basePalMap, texunit);

        texunit++;

#ifdef __ANDROID__
        bool const packed=programbits & (1 << PR_BIT_PACKED_PALETTE);
        polymer_bindmaterialtexture(texunit,PR_RECT_TARGET,packed?material->packedlookupmap:material->lookupmap,PTH_INDEXED|PTH_CLAMPED);
#else
        polymer_bindmaterialtexture(texunit, PR_RECT_TARGET, material->lookupmap, PTH_INDEXED|PTH_CLAMPED);
#endif

        PR_SET_SAMPLER(prprogram.uniform_lookupMap, texunit);
#ifdef __ANDROID__
        GLfloat const lookupScale[2] = { 1.f / 256.f, 1.f / numshades };
        if (!(prprogram.androidUniformCacheFlags & 8)
            || Bmemcmp(lookupScale, prprogram.androidLookupScale, sizeof(lookupScale)))
        {
            glUniform2fv(prprogram.uniform_lookupScale, 1, lookupScale);
            Bmemcpy(prprogram.androidLookupScale, lookupScale, sizeof(lookupScale));
            prprogram.androidUniformCacheFlags |= 8;
        }
#endif

        texunit++;

        PR_SET_ART_FLOAT(prprogram.uniform_shadeOffset, androidShadeOffset, 16, (GLfloat)material->shadeoffset);
        if (r_usenewshading == 4)
        {
            // the fog in Polymer is a sphere insted of a plane, the furthest visible point should be the same as Polymost
            PR_SET_ART_FLOAT(prprogram.uniform_visibility, androidVisibility, 32, globalvisibility / 262144.f * material->visibility);
        }
        else
        {
            static constexpr float material_visibility_divisor = 16.f;

            // NOTE: the denominator was 1.024, but we increase it towards a bit
            // farther far clipoff distance to account for the fact that the
            // distance to the fragment is the common Euclidean one, as opposed to
            // the "ortho" distance of Build.
            static constexpr float factor_new = 1.f / ((2048.f * (1.07f / 1.024f) * (150.f / 230.f) / 35.f) * material_visibility_divisor);

            static constexpr float factor_old = 1.f / ((2048.f * (1.07f / 1.024f) / 35.f) * material_visibility_divisor);

            PR_SET_ART_FLOAT(prprogram.uniform_visibility, androidVisibility, 32, globalvisibility * material->visibility * r_usenewshading > 1 ? factor_new : factor_old);
        }
    }

    // PR_BIT_DIFFUSE_MAP
    if (programbits & (1 << PR_BIT_DIFFUSE_MAP))
    {
        polymer_bindmaterialtexture(texunit, GL_TEXTURE_2D, material->diffusemap, (programbits & (1 << PR_BIT_ART_MAP)) ? PTH_INDEXED : PTH_HIGHTILE);

        PR_SET_SAMPLER(prprogram.uniform_diffuseMap, texunit);
#ifdef __ANDROID__
        if (!(prprogram.androidUniformCacheFlags & 4)
            || Bmemcmp(material->diffusescale, prprogram.androidDiffuseScale, sizeof(prprogram.androidDiffuseScale)))
        {
            glUniform2fv(prprogram.uniform_diffuseScale, 1, material->diffusescale);
            Bmemcpy(prprogram.androidDiffuseScale, material->diffusescale, sizeof(prprogram.androidDiffuseScale));
            prprogram.androidUniformCacheFlags |= 4;
        }
#else
        glUniform2fv(prprogram.uniform_diffuseScale, 1, material->diffusescale);
#endif

        texunit++;
    }

    // PR_BIT_HIGHPALOOKUP_MAP
    if (programbits & (1 << PR_BIT_HIGHPALOOKUP_MAP))
    {
        polymer_bindmaterialtexture(texunit, GL_TEXTURE_3D, material->highpalookupmap, PTH_CLAMPED);

        PR_SET_SAMPLER(prprogram.uniform_highPalookupMap, texunit);

        texunit++;
    }

    // PR_BIT_DIFFUSE_DETAIL_MAP
    if (programbits & (1 << PR_BIT_DIFFUSE_DETAIL_MAP))
    {
        float scale[2];

        // scale by the diffuse map scale if we're not doing normal mapping
        if (!(programbits & (1 << PR_BIT_NORMAL_MAP)))
        {
            scale[0] = material->diffusescale[0] * material->detailscale[0];
            scale[1] = material->diffusescale[1] * material->detailscale[1];
        } else {
            scale[0] = material->detailscale[0];
            scale[1] = material->detailscale[1];
        }

        polymer_bindmaterialtexture(texunit, GL_TEXTURE_2D, material->detailmap, PTH_HIGHTILE);

        PR_SET_SAMPLER(prprogram.uniform_detailMap, texunit);
        PR_SET_VEC2(prprogram.uniform_detailScale, androidDetailScale, 64, scale);

        texunit++;
    }

    // PR_BIT_DIFFUSE_MODULATION
    if (programbits & (1 << PR_BIT_DIFFUSE_MODULATION))
    {
            glColor4ub(material->diffusemodulation[0],
                        material->diffusemodulation[1],
                        material->diffusemodulation[2],
                        material->diffusemodulation[3]);
    }

    // PR_BIT_SPECULAR_MAP
    if (programbits & (1 << PR_BIT_SPECULAR_MAP))
    {
        polymer_bindmaterialtexture(texunit, GL_TEXTURE_2D, material->specmap, (programbits & (1 << PR_BIT_ART_MAP)) ? PTH_INDEXED : PTH_HIGHTILE);

        PR_SET_SAMPLER(prprogram.uniform_specMap, texunit);

        texunit++;
    }

    // PR_BIT_SPECULAR_MATERIAL
    if (programbits & (1 << PR_BIT_SPECULAR_MATERIAL))
    {
        float specmaterial[2];

        if (pr_overridespecular) {
            specmaterial[0] = pr_specularpower;
            specmaterial[1] = pr_specularfactor;
            PR_SET_VEC2(prprogram.uniform_specMaterial, androidSpecMaterial, 128, specmaterial);
        } else
            PR_SET_VEC2(prprogram.uniform_specMaterial, androidSpecMaterial, 128, material->specmaterial);
    }

    // PR_BIT_MIRROR_MAP
    if (programbits & (1 << PR_BIT_MIRROR_MAP))
    {
        polymer_bindmaterialtexture(texunit, PR_RECT_TARGET, material->mirrormap, PTH_CLAMPED);

        PR_SET_SAMPLER(prprogram.uniform_mirrorMap, texunit);
#ifdef __ANDROID__
        auto const *linked = polymer_linkedTextureTarget(material->mirrormap);
#if DIAGNOSTICS
        if(linked && AndroidProbeEnabled()){
            static GLuint reportedTargets[kLinkedTargets]{};
            auto &reportedTarget = reportedTargets[linked - linkedRoomTargets];
            if (reportedTarget != linked->texture.color)
            {
                reportedTarget = linked->texture.color;
                LOG_F(INFO, "Polymer linked-room composed color=%u alpha=%u",
                      unsigned(reportedTarget), unsigned(material->diffusemodulation[3]));
            }
        }
#endif
        auto const &target = linked ? linked->texture : prrts[0];
        glUniform1i(prprogram.uniform_linkedView, linked ? (linkedRoomOpaqueCompose ? 2 : 1) : 0);
        GLfloat const mirrorScale[2]={1.f/target.xdim,1.f/target.ydim};
        PR_SET_VEC2(prprogram.uniform_mirrorScale, androidMirrorScale, 256, mirrorScale);
#if DIAGNOSTICS
        if (!linked && !mirrorProbe.sampler && AndroidProbeEnabled())
        {
            mirrorProbe.sampler = true;
            GLint actualProgram, active, boundTexture, sampler = -1;
            GLfloat actualScale[2] = {};
            glGetIntegerv(GL_CURRENT_PROGRAM, &actualProgram);
            glGetIntegerv(GL_ACTIVE_TEXTURE, &active);
            GLenum const textureUnit = GL_TEXTURE0 + texunit;
            if (unsigned(active) != textureUnit) glActiveTexture(textureUnit);
            glGetIntegerv(GL_TEXTURE_BINDING_2D, &boundTexture);
            if (unsigned(active) != textureUnit) glActiveTexture(active);
            if (prprogram.uniform_mirrorMap >= 0)
                glGetUniformiv(prprogram.handle, prprogram.uniform_mirrorMap, &sampler);
            if (prprogram.uniform_mirrorScale >= 0)
                glGetUniformfv(prprogram.handle, prprogram.uniform_mirrorScale, actualScale);
            LOG_F(INFO, "Polymer mirror init=%u shader=%d/%u active=%d/%d texture=%d/%u unit=%d/%d scale=%.7f,%.7f samplerInit=%d",
                  mirrorProbe.generation, actualProgram, unsigned(prprogram.handle), active-GL_TEXTURE0,
                  int(gl.currentActiveTexture)-GL_TEXTURE0, boundTexture, unsigned(material->mirrormap),
                  sampler, texunit, actualScale[0], actualScale[1], int(initializeSamplers));
        }
#endif
#endif

        texunit++;
    }
#ifdef PR_LINEAR_FOG
    if (programbits & (1 << PR_BIT_FOG))
    {
#ifdef __ANDROID__
        GLint const linearFog = r_usenewshading >= 2;
        if (!(prprogram.androidUniformCacheFlags & 512) || prprogram.androidLinearFog != linearFog) {
            glUniform1i(prprogram.uniform_linearFog, linearFog);
            prprogram.androidLinearFog=linearFog; prprogram.androidUniformCacheFlags |= 512;
        }
#else
        glUniform1i(prprogram.uniform_linearFog, r_usenewshading >= 2);
#endif
    }
#endif
    // PR_BIT_GLOW_MAP
    if (programbits & (1 << PR_BIT_GLOW_MAP))
    {
        polymer_bindmaterialtexture(texunit, GL_TEXTURE_2D, material->glowmap, PTH_HIGHTILE|PTH_CLAMPED);

        PR_SET_SAMPLER(prprogram.uniform_glowMap, texunit);

        texunit++;
    }

    // PR_BIT_POINT_LIGHT
    if (programbits & (1 << PR_BIT_POINT_LIGHT))
    {
#if defined(__ANDROID__) && DIAGNOSTICS
        if (androidLightTrace.collecting) androidLightTrace.bind(lights[curlight], curlight);
#endif
        float inpos[4]={0,0,0,1}, pos[4]={0,0,0,1};
        float range[2];
        float color[4]={0,0,0,1};

        inpos[0] = (float)prlights[lights[curlight]].y;
        inpos[1] = -(float)prlights[lights[curlight]].z * (1.f/16.f);
        inpos[2] = -(float)prlights[lights[curlight]].x;

        polymer_transformpoint(inpos, pos, curmodelviewmatrix);

        // PR_BIT_SPOT_LIGHT
        if (programbits & (1 << PR_BIT_SPOT_LIGHT))
        {
            float sinang, cosang, sinhorizang, coshorizangs;
            float indir[3], dir[3];

            cosang = (float)(sintable[(-prlights[lights[curlight]].angle+1024)&2047]) / 16383.0f;
            sinang = (float)(sintable[(-prlights[lights[curlight]].angle+512)&2047]) / 16383.0f;
            coshorizangs = (float)(sintable[(getangle(128, prlights[lights[curlight]].horiz-100)+1024)&2047]) / 16383.0f;
            sinhorizang = (float)(sintable[(getangle(128, prlights[lights[curlight]].horiz-100)+512)&2047]) / 16383.0f;

            indir[0] = inpos[0] + sinhorizang * cosang;
            indir[1] = inpos[1] - coshorizangs;
            indir[2] = inpos[2] - sinhorizang * sinang;

            polymer_transformpoint(indir, dir, curmodelviewmatrix);

            dir[0] -= pos[0];
            dir[1] -= pos[1];
            dir[2] -= pos[2];

            indir[0] = (float)(sintable[(prlights[lights[curlight]].radius+512)&2047]) / 16383.0f;
            indir[1] = (float)(sintable[(prlights[lights[curlight]].faderadius+512)&2047]) / 16383.0f;
            indir[1] = 1.f / (indir[1] - indir[0]);

            glUniform3fv(prprogram.uniform_spotDir, 1, dir);
            glUniform2fv(prprogram.uniform_spotRadius, 1, indir);

            // PR_BIT_PROJECTION_MAP
            if (programbits & (1 << PR_BIT_PROJECTION_MAP))
            {
                GLfloat matrix[16];

                glMatrixMode(GL_TEXTURE);
                glLoadMatrixf(shadowBias);
                glMultMatrixf(prlights[lights[curlight]].proj);
                glMultMatrixf(prlights[lights[curlight]].transform);
                if (material->mdspritespace == GL_TRUE)
                    glMultMatrixf(spritemodelview);
                glGetFloatv(GL_TEXTURE_MATRIX, matrix);
                glLoadIdentity();
                glMatrixMode(GL_MODELVIEW);

                glUniformMatrix4fv(prprogram.uniform_shadowProjMatrix, 1, GL_FALSE, matrix);

                // PR_BIT_SHADOW_MAP
                if (programbits & (1 << PR_BIT_SHADOW_MAP))
                {
                    polymer_bindmaterialtexture(texunit, prrts[prlights[lights[curlight]].rtindex].target, prrts[prlights[lights[curlight]].rtindex].z, PTH_DEPTH_SAMPLER);

                    PR_SET_SAMPLER(prprogram.uniform_shadowMap, texunit);

                    texunit++;
                }

                // PR_BIT_LIGHT_MAP
                if (programbits & (1 << PR_BIT_LIGHT_MAP))
                {
                    polymer_bindmaterialtexture(texunit, GL_TEXTURE_2D, prlights[lights[curlight]].lightmap, PTH_CLAMPED);

                    PR_SET_SAMPLER(prprogram.uniform_lightMap, texunit);

                    texunit++;
                }
            }
        }

        range[0] = prlights[lights[curlight]].range * (1.f/1000.f);
        range[1] = 1.f/(range[0]*range[0]);

        color[0] = prlights[lights[curlight]].color[0] * (1.f/255.f);
        color[1] = prlights[lights[curlight]].color[1] * (1.f/255.f);
        color[2] = prlights[lights[curlight]].color[2] * (1.f/255.f);

        // If this isn't a lighting-only pass, just negate the components
        if (!curlight && prlights[lights[curlight]].publicflags.negative) {
            color[0] = -color[0];
            color[1] = -color[1];
            color[2] = -color[2];
        }

#ifdef __ANDROID__
        polymer_androidlight(GL_AMBIENT,pos,0,4);
        polymer_androidlight(GL_DIFFUSE,color,1,4);
#else
        glLightfv(GL_LIGHT0, GL_AMBIENT, pos);
        glLightfv(GL_LIGHT0, GL_DIFFUSE, color);
#endif
        if (material->mdspritespace == GL_TRUE) {
            float mdspritespacepos[4]={0,0,0,1};
            polymer_transformpoint(inpos, mdspritespacepos, (float *)mdspritespace);
#ifdef __ANDROID__
            polymer_androidlight(GL_SPECULAR,mdspritespacepos,2,4);
#else
            glLightfv(GL_LIGHT0, GL_SPECULAR, mdspritespacepos);
#endif
        } else {
#ifdef __ANDROID__
            polymer_androidlight(GL_SPECULAR,inpos,2,4);
#else
            glLightfv(GL_LIGHT0, GL_SPECULAR, inpos);
#endif
        }
#ifdef __ANDROID__
        polymer_androidlight(GL_LINEAR_ATTENUATION,&range[1],3,1);
#else
        glLightfv(GL_LIGHT0, GL_LINEAR_ATTENUATION, &range[1]);
#endif
    }

#ifdef __ANDROID__
    prprogram.androidUniformCacheFlags |= 1;
#endif
#undef PR_SET_SAMPLER
#undef PR_SET_ART_FLOAT
#undef PR_SET_VEC2
    buildgl_activeTexture(GL_TEXTURE0);

    return programbits;
}

static void         polymer_unbindmaterial(int32_t programbits)
{
    auto &prprogram = *polymer_getprogram(programbits);
    // repair any dirty GL state here

    // PR_BIT_ANIM_INTERPOLATION
    if (programbits & (1 << PR_BIT_ANIM_INTERPOLATION))
    {
        if (prprogram.attrib_nextFrameNormal != -1)
            glDisableVertexAttribArray(prprogram.attrib_nextFrameNormal);
        glDisableVertexAttribArray(prprogram.attrib_nextFrameData);
    }

    // PR_BIT_LIGHTING_PASS
    if (programbits & (1 << PR_BIT_LIGHTING_PASS))
    {
        glPopAttrib();
    }

    // PR_BIT_NORMAL_MAP
    if (programbits & (1 << PR_BIT_NORMAL_MAP))
    {
        glDisableVertexAttribArray(prprogram.attrib_T);
        glDisableVertexAttribArray(prprogram.attrib_B);
        glDisableVertexAttribArray(prprogram.attrib_N);
    }

#ifdef __ANDROID__
    if (androidMaterialBatchDepth == 0)
#endif
        buildgl_useShaderProgram(0);
}

static _prprograminfo *polymer_compileprogram(int32_t programbits)
{
    int32_t         i, enabledbits;
    GLuint          vert, frag, program;
    const GLchar*      source[PR_BIT_COUNT * 2];
    GLchar       infobuffer[PR_INFO_LOG_BUFFER_SIZE];
    GLint           linkstatus = GL_FALSE;
    GLint           vertstatus = GL_FALSE, fragstatus = GL_FALSE;

#if defined(__ANDROID__) && defined(EDUKE_SHARED_POLYMER_SHADER_BITS)
    const _prprogrambit *const prprogrambits = EDukePolymerShaderBits(
#ifdef NBLOOD_ANDROID_RENDER
        true
#else
        false
#endif
    );
#endif

    // --------- VERTEX
    vert = glCreateShader(GL_VERTEX_SHADER);

    enabledbits = i = 0;
    while (i < PR_BIT_COUNT)
    {
        if (programbits & (1 << i))
            source[enabledbits++] = prprogrambits[i].vert_def;
        i++;
    }
    i = 0;
    while (i < PR_BIT_COUNT)
    {
        if (programbits & (1 << i))
            source[enabledbits++] = prprogrambits[i].vert_prog;
        i++;
    }

    glShaderSource(vert, enabledbits, source, NULL);

    glCompileShader(vert);
    glGetShaderiv(vert, GL_COMPILE_STATUS, &vertstatus);

    // --------- FRAGMENT
    frag = glCreateShader(GL_FRAGMENT_SHADER);

    enabledbits = i = 0;
    while (i < PR_BIT_COUNT)
    {
        if (programbits & (1 << i))
            source[enabledbits++] = prprogrambits[i].frag_def;
        i++;
    }
    i = 0;
    while (i < PR_BIT_COUNT)
    {
        if (programbits & (1 << i))
            source[enabledbits++] = prprogrambits[i].frag_prog;
        i++;
    }

    glShaderSource(frag, enabledbits, (const GLchar**)source, NULL);

    glCompileShader(frag);
    glGetShaderiv(frag, GL_COMPILE_STATUS, &fragstatus);

    // --------- PROGRAM
    program = glCreateProgram();

    glAttachShader(program, vert);
    glAttachShader(program, frag);

    glLinkProgram(program);

    glGetProgramiv(program, GL_LINK_STATUS, &linkstatus);

#ifdef __ANDROID__
    if (!vertstatus || !fragstatus || !linkstatus)
    {
        infobuffer[0] = '\0';
        glGetShaderInfoLog(vert, PR_INFO_LOG_BUFFER_SIZE, NULL, infobuffer);
        LOG_F(ERROR, "Polymer vertex shader failed (bits %o, status %d): %s", (unsigned)programbits, vertstatus, infobuffer);
        glGetShaderInfoLog(frag, PR_INFO_LOG_BUFFER_SIZE, NULL, infobuffer);
        LOG_F(ERROR, "Polymer fragment shader failed (bits %o, status %d): %s", (unsigned)programbits, fragstatus, infobuffer);
        glGetProgramInfoLog(program, PR_INFO_LOG_BUFFER_SIZE, NULL, infobuffer);
        LOG_F(ERROR, "Polymer program link failed (bits %o, status %d): %s", (unsigned)programbits, linkstatus, infobuffer);
        if (programbits & (1 << PR_BIT_MIRROR_MAP))
        {
            glDeleteShader(vert);
            glDeleteShader(frag);
            glDeleteProgram(program);
            // Negative result only. The program table is reset on reinit.
            inthash_add(&prprogramtable, programbits, 0, 0);
            return nullptr;
        }
    }
#if DIAGNOSTICS
    else if (AndroidProbeEnabled() && pr_verbosity >= 1)
        LOG_F(INFO, "Polymer shader program linked (bits %o).", (unsigned)programbits);
#endif
#endif

    auto &prprogram = *(_prprograminfo *)Xcalloc(1, sizeof(_prprograminfo));
    prprogram.handle = program;

#ifdef DEBUGGINGAIDS
    if (pr_verbosity >= 1)
#else
    if (pr_verbosity >= 2)
#endif
        if (AndroidProbeEnabled()) VLOG_F(LOG_PR, "Compiling program with bits (octal) %o", (unsigned)programbits);
    if (!linkstatus) {
        VLOG_F(LOG_PR, "Failed to compile program with bits (octal) %o!", (unsigned)programbits);
        if (pr_verbosity >= 1)
        {
            glGetProgramInfoLog(program, PR_INFO_LOG_BUFFER_SIZE, NULL, infobuffer);
            VLOG_F(LOG_PR, "Linking log:\n%s", infobuffer);

            glGetShaderInfoLog(vert, PR_INFO_LOG_BUFFER_SIZE, NULL, infobuffer);
            VLOG_F(LOG_PR, "Vertex compile log:\n%s", infobuffer);

            glGetShaderInfoLog(frag, PR_INFO_LOG_BUFFER_SIZE, NULL, infobuffer);
            VLOG_F(LOG_PR, "Fragment compile log:\n%s", infobuffer);

            glGetShaderSource(vert, PR_INFO_LOG_BUFFER_SIZE, NULL, infobuffer);
            VLOG_F(LOG_PR, "Vertex source dump:\n%s", infobuffer);

            glGetShaderSource(frag, PR_INFO_LOG_BUFFER_SIZE, NULL, infobuffer);
            VLOG_F(LOG_PR, "Fragment source dump:\n%s", infobuffer);
        }
    }

    glDeleteShader(vert);
    glDeleteShader(frag);

    // --------- ATTRIBUTE/UNIFORM LOCATIONS

    prprogram.uniform_colorCorrection = glGetUniformLocation(program, "u_colorCorrection");

    if (programbits & (1 << PR_BIT_ANIM_INTERPOLATION))
    {
        prprogram.attrib_nextFrameData   = glGetAttribLocation(program, "nextFrameData");
        prprogram.attrib_nextFrameNormal = glGetAttribLocation(program, "nextFrameNormal");
        prprogram.uniform_frameProgress  = glGetUniformLocation(program, "frameProgress");
    }

    if (programbits & (1 << PR_BIT_NORMAL_MAP))
    {
        prprogram.attrib_T = glGetAttribLocation(program, "T");
        prprogram.attrib_B = glGetAttribLocation(program, "B");
        prprogram.attrib_N = glGetAttribLocation(program, "N");
        prprogram.uniform_eyePosition = glGetUniformLocation(program, "eyePosition");
        prprogram.uniform_normalMap = glGetUniformLocation(program, "normalMap");
        prprogram.uniform_normalBias  = glGetUniformLocation(program, "normalBias");
    }

    if (programbits & (1 << PR_BIT_ART_MAP))
    {
        prprogram.uniform_artMap      = glGetUniformLocation(program, "artMap");
        prprogram.uniform_basePalMap = glGetUniformLocation(program, "basePalMap");
        prprogram.uniform_lookupMap = glGetUniformLocation(program, "lookupMap");
#ifdef __ANDROID__
        prprogram.uniform_lookupScale = glGetUniformLocation(program, "lookupScale");
#endif
        prprogram.uniform_shadeOffset = glGetUniformLocation(program, "shadeOffset");
        prprogram.uniform_visibility  = glGetUniformLocation(program, "visibility");
    }

    if (programbits & (1 << PR_BIT_DIFFUSE_MAP))
    {
        prprogram.uniform_diffuseMap   = glGetUniformLocation(program, "diffuseMap");
        prprogram.uniform_diffuseScale = glGetUniformLocation(program, "diffuseScale");
    }

    if (programbits & (1 << PR_BIT_HIGHPALOOKUP_MAP)) prprogram.uniform_highPalookupMap = glGetUniformLocation(program, "highPalookupMap");

    if (programbits & (1 << PR_BIT_DIFFUSE_DETAIL_MAP))
    {
        prprogram.uniform_detailMap   = glGetUniformLocation(program, "detailMap");
        prprogram.uniform_detailScale = glGetUniformLocation(program, "detailScale");
    }

    if (programbits & (1 << PR_BIT_SPECULAR_MAP))      prprogram.uniform_specMap          = glGetUniformLocation(program, "specMap");
    if (programbits & (1 << PR_BIT_SPECULAR_MATERIAL)) prprogram.uniform_specMaterial     = glGetUniformLocation(program, "specMaterial");
    if (programbits & (1 << PR_BIT_MIRROR_MAP))
    {
        prprogram.uniform_mirrorMap = glGetUniformLocation(program, "mirrorMap");
#ifdef __ANDROID__
        prprogram.uniform_mirrorScale = glGetUniformLocation(program, "mirrorScale");
        prprogram.uniform_linkedView = glGetUniformLocation(program,"linkedView");
#endif
    }
#ifdef PR_LINEAR_FOG
    if (programbits & (1 << PR_BIT_FOG))               prprogram.uniform_linearFog        = glGetUniformLocation(program, "linearFog");
#endif
    if (programbits & (1 << PR_BIT_GLOW_MAP))          prprogram.uniform_glowMap          = glGetUniformLocation(program, "glowMap");
    if (programbits & (1 << PR_BIT_PROJECTION_MAP))    prprogram.uniform_shadowProjMatrix = glGetUniformLocation(program, "shadowProjMatrix");
    if (programbits & (1 << PR_BIT_SHADOW_MAP))        prprogram.uniform_shadowMap        = glGetUniformLocation(program, "shadowMap");
    if (programbits & (1 << PR_BIT_LIGHT_MAP))         prprogram.uniform_lightMap         = glGetUniformLocation(program, "lightMap");

    if (programbits & (1 << PR_BIT_SPOT_LIGHT))
    {
        prprogram.uniform_spotDir = glGetUniformLocation(program, "spotDir");
        prprogram.uniform_spotRadius = glGetUniformLocation(program, "spotRadius");
    }

    inthash_add(&prprogramtable, programbits, (intptr_t)&prprogram, 0);
    prprogramptrs.append(&prprogram);
    return prprogramptrs.last();
}

// LIGHTS
static void         polymer_removelight(int16_t lighti)
{
    _prplanelist*   oldhead;

    while (prlights[lighti].planelist)
    {
        polymer_deleteplanelight(prlights[lighti].planelist->plane, lighti);
        oldhead = prlights[lighti].planelist;
        prlights[lighti].planelist = prlights[lighti].planelist->n;
        oldhead->n = plpool;
        plpool = oldhead;
        plpool->plane = NULL;
    }
    prlights[lighti].planecount = 0;
    prlights[lighti].planelist = NULL;
}

static void         polymer_updatelights(void)
{
    int32_t         i = 0;

    do
    {
        _prlight* light = &prlights[i];

        if (light->flags.active && light->flags.invalidate) {
            // highly suboptimal
            polymer_removelight(i);

            if (light->radius)
                polymer_processspotlight(light);

            if (!polymer_culllight(i))
                light->flags.invalidate = 0;
        }

        if (light->flags.active) {
            // get the texture handle for the lightmap
            if (light->radius && light->tilenum > 0)
            {
                int16_t     picnum = light->tilenum;
                pthtyp*     pth;

                tileUpdatePicnum(&picnum, 0);

                if (!waloff[picnum])
                    tileLoad(picnum);

                pth = NULL;
                pth = texcache_fetch(picnum, 0, 0, DAMETH_NOMASK);

                if (pth)
                    light->lightmap = pth->glpic;
            }

            light->rtindex = -1;
        }
    }
    while (++i < PR_MAXLIGHTS);
}

static FORCE_INLINE void  polymer_resetplanelights(_prplane* plane)
{
    Bmemset(&plane->lights[0], -1, sizeof(plane->lights[0]) * plane->lightcount);
    plane->lightcount = 0;
}

static void         polymer_addplanelight(_prplane* plane, int16_t lighti)
{
    _prplanelist*   oldhead;
    int32_t         i = 0;

    if (plane->lightcount)
    {
        if (plane->lightcount == PR_MAXPLANELIGHTS - 1)
            return;

        do
        {
            if (plane->lights[i++] == lighti)
                goto out;
        }
        while (i < plane->lightcount);

        i = 0;
        while (i < plane->lightcount && prlights[plane->lights[i]].priority < prlights[lighti].priority)
            i++;
        Bmemmove(&plane->lights[i+1], &plane->lights[i], sizeof(int16_t) * (plane->lightcount - i));
    }

    plane->lights[i] = lighti;
    plane->lightcount++;

out:
    oldhead = prlights[lighti].planelist;
    while (oldhead != NULL)
    {
        if (oldhead->plane == plane) return;
        oldhead = oldhead->n;
    }

    oldhead = prlights[lighti].planelist;
    if (plpool == NULL)
    {
        prlights[lighti].planelist = (_prplanelist *) Xmalloc(sizeof(_prplanelist));
        prlights[lighti].planelist->n = oldhead;
    }
    else
    {
        prlights[lighti].planelist = plpool;
        plpool = plpool->n;
        prlights[lighti].planelist->n = oldhead;
    }

    prlights[lighti].planelist->plane = plane;
    prlights[lighti].planecount++;
}

static FORCE_INLINE void polymer_deleteplanelight(_prplane *const plane, int16_t const lighti)
{
    for (int i = plane->lightcount - 1; i >= 0; --i)
    {
        if (plane->lights[i] == lighti)
        {
            Bmemmove(&plane->lights[i], &plane->lights[i+1], sizeof(int16_t) * (plane->lightcount - i));
            plane->lightcount--;
            return;
        }
    }
}

static int polymer_planeinlight(_prplane const &plane, _prlight const &light)
{
    if (!plane.vertcount)
        return 0;

    if (light.radius)
        return polymer_planeinfrustum(plane, light.frustum);

    float const lightpos[3] = { (float)light.y,
                               -(float)light.z * (1.f/16.f),
                               -(float)light.x };
    int i = 0, j, k, l;

    do
    {
        j = k = l = 0;

        do
        {
            if ((&plane.buffer[j].x)[i] > (lightpos[i] + light.range)) k++;
            if ((&plane.buffer[j].x)[i] < (lightpos[i] - light.range)) l++;
        }
        while (++j < plane.vertcount);

        if ((k == plane.vertcount) || (l == plane.vertcount))
            return 0;
    }
    while (++i < 3);

    return 1;
}

static FORCE_INLINE void polymer_invalidateplanelights(_prplane const &plane)
{
    int i = plane.lightcount;

    while (i--)
    {
        if (((unsigned)plane.lights[i] < PR_MAXPLANELIGHTS) && (prlights[plane.lights[i]].flags.active))
            prlights[plane.lights[i]].flags.invalidate = 1;
    }
}

static void polymer_invalidatesectorlights(int16_t const sectnum)
{
    auto s = prsectors[sectnum];
    auto sec = (usectorptr_t)&sector[sectnum];

    if (!s)
        return;

    polymer_invalidateplanelights(s->floor);
    polymer_invalidateplanelights(s->ceil);

    int i = sec->wallnum;

    while (i--)
    {
        _prwall *w;
        if (!(w = prwalls[sec->wallptr + i])) continue;

        polymer_invalidateplanelights(w->wall);
        polymer_invalidateplanelights(w->over);
        polymer_invalidateplanelights(w->mask);
    }
}

static void polymer_processspotlight(_prlight *const light)
{
    // hack to avoid lights beams perpendicular to walls
    if ((light->horiz <= 100) && (light->horiz > 90))
        light->horiz = 90;

    if ((light->horiz > 100) && (light->horiz < 110))
        light->horiz = 110;

    float const lightpos[3] = { (float)light->y,
                               -(float)light->z * (1.f/16.f),
                               -(float)light->x };

    // calculate the spot light transformations and matrices
    float const radius   = (float)(light->radius) * (360.f/2048.f);
    float const ang      = (float)(light->angle) * (360.f/2048.f);
    float const horizang = (float)(-getangle(128, light->horiz-100)) * (360.f/2048.f);

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    buildgl_setPerspective(radius * 2, 1, 0.1f, light->range * (1.f/1000.f));
    glGetFloatv(GL_PROJECTION_MATRIX, light->proj);
    glPopMatrix();

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glRotatef(horizang, 1.0f, 0.0f, 0.0f);
    glRotatef(ang, 0.0f, 1.0f, 0.0f);
    glScalef(1.0f / 1000.0f, 1.0f / 1000.0f, 1.0f / 1000.0f);
    glTranslatef(-lightpos[0], -lightpos[1], -lightpos[2]);
    glGetFloatv(GL_MODELVIEW_MATRIX, light->transform);
    glPopMatrix();

    polymer_extractfrustum(light->transform, light->proj, light->frustum);

    light->rtindex = -1;
    light->lightmap = 0;
}

static int polymer_culllight(int16_t lighti)
{
    _prlight const &light = prlights[lighti];

    int32_t front = 0;
    int32_t back  = 1;
#ifdef YAX_ENABLE
    int16_t bunchnum;
#endif

    if (!sectorsareconnected(globalcursectnum, light.sector)) return 1;

    Bmemset(drawingstate, 0, sizeof(drawingstate));
    bitmap_set(drawingstate, light.sector);
    sectorqueue[0] = light.sector;

    do
    {
        auto s   = prsectors[sectorqueue[front]];
        auto sec = (usectorptr_t)&sector[sectorqueue[front]];

        polymer_pokesector(sectorqueue[front]);

#ifdef YAX_ENABLE
        int checkror = FALSE;
#endif

        if (!(sec->floorstat & 1))
        {
            int32_t zdiff = light.z - s->floorz;
            if (zdiff < 0)
                zdiff = -zdiff;
            zdiff >>= 4;

            if (!light.radius) {
                if (zdiff < light.range) {
                    polymer_addplanelight(&s->floor, lighti);
#ifdef YAX_ENABLE
                    checkror = TRUE;
#endif
                }
            } else if (polymer_planeinlight(s->floor, light)) {
                polymer_addplanelight(&s->floor, lighti);
#ifdef YAX_ENABLE
                checkror = TRUE;
#endif
            }
        }

#ifdef YAX_ENABLE
        // queue ROR neighbors
        if (checkror &&
            (bunchnum = yax_getbunch(sectorqueue[front], YAX_FLOOR)) >= 0) {

            for (int16_t SECTORS_OF_BUNCH(bunchnum, YAX_CEILING, ns)) {

                if (ns >= 0 && !bitmap_test(drawingstate, ns) &&
                    polymer_planeinlight(prsectors[ns]->ceil, light)) {

                    sectorqueue[back++] = ns;
                    bitmap_set(drawingstate, ns);
                }
            }
        }
        checkror = FALSE;
#endif

        if (!(sec->ceilingstat & 1))
        {
            int32_t zdiff = light.z - s->ceilingz;
            if (zdiff < 0)
                zdiff = -zdiff;
            zdiff >>= 4;

            if (!light.radius) {
                if (zdiff < light.range) {
                    polymer_addplanelight(&s->ceil, lighti);
#ifdef YAX_ENABLE
                    checkror = TRUE;
#endif
                }
            } else if (polymer_planeinlight(s->ceil, light)) {
                polymer_addplanelight(&s->ceil, lighti);
#ifdef YAX_ENABLE
                checkror = TRUE;
#endif
            }
        }

#ifdef YAX_ENABLE
        // queue ROR neighbors
        if (checkror &&
            (bunchnum = yax_getbunch(sectorqueue[front], YAX_CEILING)) >= 0) {

            for (int16_t SECTORS_OF_BUNCH(bunchnum, YAX_FLOOR, ns)) {

                if (ns >= 0 && !bitmap_test(drawingstate, ns) &&
                    polymer_planeinlight(prsectors[ns]->floor, light)) {

                    sectorqueue[back++] = ns;
                    bitmap_set(drawingstate, ns);
                }
            }
        }
#endif
        int i = 0;
        do
        {
            auto w    = prwalls[sec->wallptr + i];
            auto wal  = (uwallptr_t)&wall[sec->wallptr + i];
            auto nsec = (wal->nextsector >= 0 && wal->nextsector < numsectors) ? (usectorptr_t)&sector[wal->nextsector] : nullptr;

            int j = 0;

            if (!wallvisible(light.x, light.y, sec->wallptr + i) && (wal->nextwall == -1 || !wallvisible(light.x, light.y, wal->nextwall)))
                continue;

            if (!(sec->floorstat & 1 && nsec && nsec->floorstat & 1))
            {
                if (polymer_planeinlight(w->wall, light)) {
                    polymer_addplanelight(&w->wall, lighti);
                    j++;
                }
            }

            if (!(sec->ceilingstat & 1 && nsec && nsec->ceilingstat & 1))
            {
                if (polymer_planeinlight(w->over, light)) {
                    polymer_addplanelight(&w->over, lighti);
                    j++;
                }
            }

            // assume the light hits the middle section if it hits the top and bottom
            if (wallvisible(light.x, light.y, sec->wallptr + i) && (j == 2 || polymer_planeinlight(w->mask, light)))
            {
                if ((w->mask.vertcount == 4) &&
                    (w->mask.buffer[0].y >= w->mask.buffer[3].y) &&
                    (w->mask.buffer[1].y >= w->mask.buffer[2].y))
                    continue;

                polymer_addplanelight(&w->mask, lighti);

                int ns = wall[sec->wallptr + i].nextsector;

                if (((unsigned)ns < MAXSECTORS) && !bitmap_test(drawingstate, ns))
                {
                    bitmap_set(drawingstate, ns);

                    if (getsectordist(light.xy, ns) < light.range)
                        sectorqueue[back++] = ns;
                }
            }
        }
        while (++i < sec->wallnum);

        for (int16_t SPRITES_OF_SECT(sectorqueue[front], i))
        {
            _prsprite *s = prsprites[i];

            if ((sprite[i].cstat & CSTAT_SPRITE_ALIGNMENT) == CSTAT_SPRITE_ALIGNMENT_FACING || s == NULL)
                continue;

            if (polymer_planeinlight(s->plane, light))
                polymer_addplanelight(&s->plane, lighti);
        }

        front++;
    }
    while (front != back);

    return 0;
}

static void         polymer_prepareshadows(void)
{
#ifdef __ANDROID__
    GLint parentFramebuffer = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING_EXT, &parentFramebuffer);
#endif
    // for wallvisible()
    int32_t gx = globalposx;
    int32_t gy = globalposy;
    int32_t gz = globalposz;
    // build globals used by drawmasks
    fix16_t oviewangle = viewangle;
    fix16_t oglobalang = qglobalang;

    int i=0, j=0, k=0;

#ifdef __ANDROID__
    int const shadowLimit = min(pr_shadowcount, androidShadowTargets);
#else
    int const shadowLimit = pr_shadowcount;
#endif
    while ((k < lightcount) && (j < shadowLimit))
    {
        while (!prlights[i].flags.active)
            i++;

        if (prlights[i].radius && prlights[i].publicflags.emitshadow &&
            prlights[i].flags.isinview)
        {
            prlights[i].flags.isinview = 0;
            prlights[i].rtindex = j + 1;
            if (pr_verbosity >= 3) VLOG_F(LOG_PR, "Drawing shadow %i", i);

            glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, prrts[prlights[i].rtindex].fbo);
            glPushAttrib(GL_VIEWPORT_BIT);
            glViewport(0, 0, prrts[prlights[i].rtindex].xdim, prrts[prlights[i].rtindex].ydim);

            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

            glMatrixMode(GL_PROJECTION);
            glPushMatrix();
            glLoadMatrixf(prlights[i].proj);
            glMatrixMode(GL_MODELVIEW);
            glLoadMatrixf(prlights[i].transform);

            buildgl_setEnabled(GL_POLYGON_OFFSET_FILL);
            glPolygonOffset(5, SHADOW_DEPTH_OFFSET);

            set_globalpos(prlights[i].x, prlights[i].y, prlights[i].z);

            // build globals used by rotatesprite
            viewangle = fix16_from_int(prlights[i].angle);
            set_globalang(fix16_from_int(prlights[i].angle));

            int32_t oldoverridematerial = overridematerial;
            // smooth model shadows
            overridematerial = (1 << PR_BIT_ANIM_INTERPOLATION);
            // used by alpha-testing for sprite silhouette
            overridematerial |= (1 << PR_BIT_DIFFUSE_MAP);
            overridematerial |= (1 << PR_BIT_DIFFUSE_MAP2);

            // to force sprite drawing
            mirrors[depth++].plane = NULL;
            polymer_displayrooms(prlights[i].sector);
#if defined(__ANDROID__) && DIAGNOSTICS
            if (androidLightTrace.collecting) ++androidLightTrace.sample.drawn;
#endif
            depth--;

            overridematerial = oldoverridematerial;

            buildgl_setDisabled(GL_POLYGON_OFFSET_FILL);

            glMatrixMode(GL_PROJECTION);
            glPopMatrix();

            glPopAttrib();
            glBindFramebufferEXT(GL_FRAMEBUFFER_EXT,
#ifdef __ANDROID__
                                 parentFramebuffer
#else
                                 0
#endif
            );

            j++;
        }
        i++;
        k++;
    }

    set_globalpos(gx, gy, gz);

    viewangle = oviewangle;
    set_globalang(oglobalang);
}

// RENDER TARGETS
#ifdef __ANDROID__
static bool polymer_prepareViewTarget(_prrt &target,GLenum &status,const char *label)
{
    if (xdim <= 0 || ydim <= 0)
        return false;
    if (target.xdim == xdim && target.ydim == ydim && status == GL_FRAMEBUFFER_COMPLETE_EXT)
        return true;

    target.xdim = xdim;
    target.ydim = ydim;
    status = 0;
    auto const drainErrors = []()
    {
        GLenum first = GL_NO_ERROR;
        for (int i = 0; i < 16; ++i)
        {
            GLenum const error = glGetError();
            if (error == GL_NO_ERROR) break;
            if (first == GL_NO_ERROR) first = error;
        }
        return first;
    };
    GLenum const priorError = drainErrors();
    GLint previousFbo = 0, previousTexture = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING_EXT, &previousFbo);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &previousTexture);
    GLenum const queryError = drainErrors();
    if (queryError != GL_NO_ERROR)
    {
        LOG_F(WARNING, "Polymer %s target binding query failed: priorGL=0x%x query=0x%x",
              label, unsigned(priorError), unsigned(queryError));
        return false;
    }
    // Restore the actual logical binding on the current texture unit.
    // BuildGL's texture accounting and shadow targets remain untouched.
    auto const resize = [&](GLuint &texture, GLenum format, GLenum type)
    {
        if (!texture) glGenTextures(1, &texture);
        GLenum const generateError = drainErrors();
        if (!texture || generateError != GL_NO_ERROR) return false;
        glBindTexture(GL_TEXTURE_2D, texture);
        if (drainErrors() != GL_NO_ERROR) return false;
        // Limited NPOT GL4ES implementations choose backing storage using
        // sampler state at TexImage time; avoid repeat/mipmap defaults.
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        if (drainErrors() != GL_NO_ERROR) return false;
        glTexImage2D(GL_TEXTURE_2D, 0, format, xdim, ydim, 0, format, type, nullptr);
        // Failed reallocation can leave the old image attached and complete.
        return drainErrors() == GL_NO_ERROR;
    };
    bool const colorReady = resize(target.color, GL_RGB, GL_UNSIGNED_BYTE);
    bool const depthReady = resize(target.z, GL_DEPTH_COMPONENT, GL_UNSIGNED_SHORT);
    glBindTexture(GL_TEXTURE_2D, previousTexture);
    GLenum const textureRestore = drainErrors();
    if (colorReady && depthReady && textureRestore == GL_NO_ERROR)
    {
        if (!target.fbo) glGenFramebuffersEXT(1, &target.fbo);
        GLenum const generateError = drainErrors();
        if (target.fbo && generateError == GL_NO_ERROR)
        {
            glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, target.fbo);
            if (drainErrors() == GL_NO_ERROR)
            {
                glFramebufferTexture2DEXT(GL_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT, GL_TEXTURE_2D, target.color, 0);
                GLenum const colorAttachError = drainErrors();
                glFramebufferTexture2DEXT(GL_FRAMEBUFFER_EXT, GL_DEPTH_ATTACHMENT_EXT, GL_TEXTURE_2D, target.z, 0);
                GLenum const depthAttachError = drainErrors();
                if (colorAttachError == GL_NO_ERROR && depthAttachError == GL_NO_ERROR)
                {
                    status = glCheckFramebufferStatusEXT(GL_FRAMEBUFFER_EXT);
                    if (drainErrors() != GL_NO_ERROR) status = 0;
                }
            }
            glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, previousFbo);
            if (drainErrors() != GL_NO_ERROR) status = 0;
        }
    }
    if (status != GL_FRAMEBUFFER_COMPLETE_EXT)
        LOG_F(WARNING, "Polymer %s target resize failed (%dx%d, priorGL 0x%x, status 0x%x).",
              label, xdim, ydim, unsigned(priorError), unsigned(status));
    return status == GL_FRAMEBUFFER_COMPLETE_EXT;
}
static bool polymer_prepareMirrorTarget()
{
    if (!prrts || xdim <= 0 || ydim <= 0) return false;
    bool const sameSize = prrts[0].xdim == xdim && prrts[0].ydim == ydim;
    if (sameSize && androidMirrorTargetStatus == GL_FRAMEBUFFER_COMPLETE_EXT) return true;
    uint32_t const now = timerGetTicks();
    // Retry a failed allocation at the same size, but never every frame.
    if (sameSize && now - androidMirrorLastAllocation < 1000) return false;
    androidMirrorLastAllocation = now;
    return polymer_prepareViewTarget(prrts[0], androidMirrorTargetStatus, "mirror");
}
// A linked room is sampled only for colour. Depth is a private renderbuffer,
// not a sampled shadow texture. Allocate from a known GL error boundary and
// verify completeness even if unrelated prior rendering left a GL error.
static bool polymer_prepareLinkedTarget(LinkedRoomTarget &target)
{
    auto &t = target.texture;
    auto &linkedRoomStatus = target.status;
    auto &linkedRoomLastAlloc = target.lastAllocation;
    auto &linkedRoomDepthRB = target.depthBuffer;
    if(xdim<=0 || ydim<=0)return false;
    if(t.xdim==xdim && t.ydim==ydim && linkedRoomStatus==GL_FRAMEBUFFER_COMPLETE_EXT)return true;
    uint32_t const now=timerGetTicks();
    if(t.xdim==xdim && t.ydim==ydim && linkedRoomLastAlloc && now-linkedRoomLastAlloc<1000)return false;
    linkedRoomLastAlloc=now;
    t.xdim=xdim;t.ydim=ydim;linkedRoomStatus=0;
    auto drainErrors=[](){GLenum first=GL_NO_ERROR;for(int i=0;i<16;++i){auto e=glGetError();if(e==GL_NO_ERROR)break;if(first==GL_NO_ERROR)first=e;}return first;};
    GLenum const oldError=drainErrors();
    GLint oldFbo=0,oldTex=0,oldRb=0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING_EXT,&oldFbo);
    glGetIntegerv(GL_TEXTURE_BINDING_2D,&oldTex);
    bool const rbAvailable=glGenRenderbuffersEXT && glBindRenderbufferEXT && glRenderbufferStorageEXT && glFramebufferRenderbufferEXT;
    if(rbAvailable)glGetIntegerv(GL_RENDERBUFFER_BINDING_EXT,&oldRb);
    drainErrors();
    if(!t.color)glGenTextures(1,&t.color);
    glBindTexture(GL_TEXTURE_2D,t.color);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,xdim,ydim,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    GLenum const colorError=drainErrors();
    GLenum depthError=GL_NO_ERROR,attachError=GL_NO_ERROR;
    if(t.color && colorError==GL_NO_ERROR && rbAvailable){
        if(!linkedRoomDepthRB)glGenRenderbuffersEXT(1,&linkedRoomDepthRB);
        glBindRenderbufferEXT(GL_RENDERBUFFER_EXT,linkedRoomDepthRB);
        glRenderbufferStorageEXT(GL_RENDERBUFFER_EXT,GL_DEPTH_COMPONENT16,xdim,ydim);
        depthError=drainErrors();
        if(linkedRoomDepthRB && depthError==GL_NO_ERROR){
            if(!t.fbo)glGenFramebuffersEXT(1,&t.fbo);
            if(t.fbo){
                glBindFramebufferEXT(GL_FRAMEBUFFER_EXT,t.fbo);
                glFramebufferTexture2DEXT(GL_FRAMEBUFFER_EXT,GL_COLOR_ATTACHMENT0_EXT,GL_TEXTURE_2D,t.color,0);
                glFramebufferRenderbufferEXT(GL_FRAMEBUFFER_EXT,GL_DEPTH_ATTACHMENT_EXT,GL_RENDERBUFFER_EXT,linkedRoomDepthRB);
                linkedRoomStatus=glCheckFramebufferStatusEXT(GL_FRAMEBUFFER_EXT);
                attachError=drainErrors();
                if(attachError!=GL_NO_ERROR)linkedRoomStatus=0;
            }
        }
    }
    glBindFramebufferEXT(GL_FRAMEBUFFER_EXT,oldFbo);
    if(rbAvailable)glBindRenderbufferEXT(GL_RENDERBUFFER_EXT,oldRb);
    glBindTexture(GL_TEXTURE_2D,oldTex);
    drainErrors();
    LOG_F(INFO,"Polymer linked-room allocation %dx%d: priorGL=0x%x rgba=0x%x depthRB=0x%x attachment=0x%x FBO=0x%x",
          xdim,ydim,unsigned(oldError),unsigned(colorError),unsigned(depthError),unsigned(attachError),unsigned(linkedRoomStatus));
    if(linkedRoomStatus!=GL_FRAMEBUFFER_COMPLETE_EXT){
        // GL4ES devices with no renderbuffer extension can use the proven
        // colour/depth texture target used by the wall mirror renderer.
        t.xdim=t.ydim=0;
        drainErrors();
        polymer_prepareViewTarget(t,linkedRoomStatus,"linked-room texture fallback");
    }
    if(linkedRoomStatus==GL_FRAMEBUFFER_COMPLETE_EXT)
        LOG_F(INFO,"Polymer linked-room target ready %dx%d fbo=%u color=%u",xdim,ydim,unsigned(t.fbo),unsigned(t.color));
    return linkedRoomStatus==GL_FRAMEBUFFER_COMPLETE_EXT;
}

#endif

static void         polymer_initrendertargets(int32_t count)
{
    int32_t         i;

    static int32_t ocount;

    if (count == 0)  // uninit
    {
#ifdef __ANDROID__
        androidMirrorTargetStatus = 0;
        androidMirrorLastAllocation = 0;
#endif
        if (prrts)
        {
            for (i=0; i<ocount; i++)
            {
                if (prrts[i].color)
                {
                    glDeleteTextures(1, &prrts[i].color);
                    prrts[i].color = 0;
                }
                glDeleteTextures(1, &prrts[i].z);
                prrts[i].z = 0;

                glDeleteFramebuffersEXT(1, &prrts[i].fbo);
                prrts[i].fbo = 0;
            }
            DO_FREE_AND_NULL(prrts);
        }

        ocount = 0;
        return;
    }

    ocount = count;
    //////////

    prrts = (_prrt *)Xcalloc(count, sizeof(_prrt));

#ifdef __ANDROID__
    prrts[0].target = GL_TEXTURE_2D;
    polymer_prepareMirrorTarget();
    i = 1;
#else
    i = 0;
#endif
    while (i < count)
    {
        if (!i) {
            prrts[i].target = PR_RECT_TARGET;
            prrts[i].xdim = xdim;
            prrts[i].ydim = ydim;

            glGenTextures(1, &prrts[i].color);
            buildgl_bindTexture(prrts[i].target, prrts[i].color);

            glTexImage2D(prrts[i].target, 0, GL_RGB, prrts[i].xdim, prrts[i].ydim, 0, GL_RGB, GL_UNSIGNED_BYTE, NULL);
            glTexParameteri(prrts[i].target, GL_TEXTURE_BASE_LEVEL, 0);
            glTexParameteri(prrts[i].target, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(prrts[i].target, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexParameteri(prrts[i].target, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(prrts[i].target, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        } else {
            prrts[i].target = GL_TEXTURE_2D;
#ifdef __ANDROID__
            prrts[i].xdim = prrts[i].ydim = 128 << clamp(pr_shadowdetail, 0, 2);
#else
            prrts[i].xdim = prrts[i].ydim = 128 << pr_shadowdetail;
#endif
            prrts[i].color = 0;

            if (pr_ati_fboworkaround) {
                glGenTextures(1, &prrts[i].color);
                buildgl_bindTexture(prrts[i].target, prrts[i].color);

                glTexImage2D(prrts[i].target, 0, GL_RGB, prrts[i].xdim, prrts[i].ydim, 0, GL_RGB, GL_UNSIGNED_BYTE, NULL);
                glTexParameteri(prrts[i].target, GL_TEXTURE_BASE_LEVEL, 0);
                glTexParameteri(prrts[i].target, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
                glTexParameteri(prrts[i].target, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
                glTexParameteri(prrts[i].target, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTexParameteri(prrts[i].target, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            }
        }

        glGenTextures(1, &prrts[i].z);
        buildgl_bindTexture(prrts[i].target, prrts[i].z);

        glTexImage2D(prrts[i].target, 0, GL_DEPTH_COMPONENT, prrts[i].xdim, prrts[i].ydim, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_SHORT, NULL);
        glTexParameteri(prrts[i].target, GL_TEXTURE_BASE_LEVEL, 0);
#ifdef __ANDROID__
        glTexParameteri(prrts[i].target, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(prrts[i].target, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
#else
        glTexParameteri(prrts[i].target, GL_TEXTURE_MIN_FILTER, pr_shadowfiltering ? GL_LINEAR : GL_NEAREST);
        glTexParameteri(prrts[i].target, GL_TEXTURE_MAG_FILTER, pr_shadowfiltering ? GL_LINEAR : GL_NEAREST);
#endif
        glTexParameteri(prrts[i].target, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(prrts[i].target, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
#ifndef __ANDROID__
        if (i && glinfo.shadow)
        {
            glTexParameteri(prrts[i].target, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_R_TO_TEXTURE);
            glTexParameteri(prrts[i].target, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
            glTexParameteri(prrts[i].target, GL_DEPTH_TEXTURE_MODE, GL_ALPHA);
        }
#endif

        glGenFramebuffersEXT(1, &prrts[i].fbo);
        glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, prrts[i].fbo);

        if (prrts[i].color)
            glFramebufferTexture2DEXT(GL_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT,
                                       prrts[i].target, prrts[i].color, 0);
        else {
            glDrawBuffer(GL_NONE);
            glReadBuffer(GL_NONE);
        }
        glFramebufferTexture2DEXT(GL_FRAMEBUFFER_EXT, GL_DEPTH_ATTACHMENT_EXT, prrts[i].target, prrts[i].z, 0);

        if (glCheckFramebufferStatusEXT(GL_FRAMEBUFFER_EXT) != GL_FRAMEBUFFER_COMPLETE_EXT)
        {
            VLOG_F(LOG_PR, "FBO #%d initialization failed.", i);
        }
#ifdef __ANDROID__
        else if (i == androidShadowTargets + 1)
            ++androidShadowTargets;
#endif

        buildgl_bindTexture(prrts[i].target, 0);
        glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, 0);

        i++;
    }
}

#endif
