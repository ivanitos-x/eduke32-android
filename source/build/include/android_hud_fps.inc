#ifdef __ANDROID__
#include "android_menu_runtime.h"
static void AndroidDrawHudFPS(int32_t fps)
{
    bool modern = ud.screen_size == 4 && ud.althud;
#ifdef SPLITSCREEN_MOD_HACKS
    modern = modern && !g_fakeMultiMode;
#endif
    int const numberTile = modern ? althud_numbertile : DIGITALNUM;
    int const numberPalette = modern ? althud_numberpal : 0;
    auto const pos = AndroidGetFpsPosition(xdim, ydim);
    G_DrawTXDigiNumZ(numberTile, pos.x << 16, (pos.y << 16) - 4 * pos.zoom, fps, -16, numberPalette,
                     RS_ALIGN_L | RS_NOCLIP | ROTATESPRITE_FULL16, 0, 0, xdim - 1, ydim - 1, mulscale16(36045, pos.zoom));
}
#endif
