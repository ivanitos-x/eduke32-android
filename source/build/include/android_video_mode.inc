#if defined(__ANDROID__) && defined(POLYMER)
bool videoSetAndroidRenderer(int32_t renderer)
{
    if (nogl)
        return false;

    int const previous = videoGetRenderMode();
    if (previous == renderer)
        return true;
    if (previous != REND_CLASSIC && renderer != REND_CLASSIC)
        return videoSetRenderMode(renderer) == 0 && videoGetRenderMode() == renderer;

    static int hardwareDepth = 32;
    int const previousDepth = bpp;
    if (previousDepth > 8)
        hardwareDepth = previousDepth;

    int const width = xres, height = yres;
    int const scale = upscalefactor;
    int const full = fullscreen;
    int const viewRange = viewingrange, aspect = yxaspect;

    // Release Polymer lights while the old renderer and its context are still active.
    if (previous == REND_POLYMER)
        videoSetRenderMode(REND_POLYMOST);

    glrendmode = REND_POLYMOST;
    int const nextDepth = renderer == REND_CLASSIC ? 8 : hardwareDepth;
    if (videoSetGameMode(full, width, height, nextDepth, scale) == 0
        && (renderer != REND_POLYMER || videoSetRenderMode(renderer) == 0)
        && videoGetRenderMode() == renderer)
    {
        renderSetAspect(viewRange, aspect);
        return true;
    }

    LOG_F(ERROR, "Android renderer switch failed. Restoring the previous mode.");
    glrendmode = previous == REND_POLYMER ? REND_POLYMER : REND_POLYMOST;
    videoResetMode();
    if (videoSetGameMode(full, width, height, previousDepth, scale) == 0)
        renderSetAspect(viewRange, aspect);
    return false;
}
#endif
