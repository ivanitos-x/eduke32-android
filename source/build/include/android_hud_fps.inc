#ifdef __ANDROID__
static void AndroidDrawHudFPS(int32_t fps)
{
    bool modern = ud.screen_size == 4 && ud.althud;
#ifdef SPLITSCREEN_MOD_HACKS
    modern = modern && !g_fakeMultiMode;
#endif
    int const numberTile = modern ? althud_numbertile : DIGITALNUM;
    int const numberPalette = modern ? althud_numberpal : 0;
    int const y = modern && ud.hudontop == 1 ? 41 : 13;
    G_DrawTXDigiNumZ(numberTile, 20 << 16, y << 16, fps, -16, numberPalette,
                     RS_ALIGN_L | ROTATESPRITE_FULL16, 0, 0, xdim - 1, ydim - 1, 36045);
}
#endif
