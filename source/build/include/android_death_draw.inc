#ifdef __ANDROID__
template<class Draw>
static void AndroidDrawDeathScreen(char const *message, char const *saveName, Draw draw)
{
    char buffer[1024];
    if (!message || !*message)
        message = saveName ? "Load last game:" : "Restart this level?";

    int lines = 1;
    for (auto ch = message; *ch; ++ch)
        lines += (*ch == '\n');

    if (saveName)
    {
        Bsnprintf(buffer, sizeof(buffer), "%s\n\"%s\"", message, saveName);
        message = buffer;
        ++lines;
    }

    videoFadeToBlack(1);
    draw(message, lines, saveName ? "Tap to load. Back to cancel." : "Tap to restart. Back to cancel.");
}

#ifndef EDUKE_ANDROID_VOIDSW
static void Menu_DrawAndroidDeathPrompt(const vec2_t &origin)
{
    AndroidDrawDeathScreen(apStrings[QUOTE_DEAD], androidDeathSave ? androidDeathSave->name : nullptr,
        [&](char const *message, int lines, char const *hint) {
            Menu_DrawVerifyPrompt(origin.x, origin.y, message, lines);
            mgametextcenter(origin.x, origin.y + (90 << 16) + MF_Bluefont.get_yline() * lines, hint);
            Menu_DrawCursorLeft(M_RESETPLAYER.cursorpos.x, M_RESETPLAYER.cursorpos.y, 65536);
        });
}
#endif
#endif
