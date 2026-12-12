#ifdef __ANDROID__
static void Menu_DrawAndroidDeathPrompt(const vec2_t &origin)
{
    char const *message = apStrings[QUOTE_DEAD];
    if (!message || !*message)
        message = androidDeathSave ? "Load last game:" : "Restart this level?";

    int lines = 1;
    for (auto ch = message; *ch; ++ch)
        lines += (*ch == '\n');

    if (androidDeathSave)
    {
        Bsnprintf(tempbuf, sizeof(tempbuf), "%s\n\"%s\"", message, androidDeathSave->name);
        message = tempbuf;
        ++lines;
    }

    videoFadeToBlack(1);
    Menu_DrawVerifyPrompt(origin.x, origin.y, message, lines);
    mgametextcenter(origin.x, origin.y + (90 << 16) + MF_Bluefont.get_yline() * lines,
                   androidDeathSave ? "Tap to load. Back to cancel." : "Tap to restart. Back to cancel.");
    Menu_DrawCursorLeft(M_RESETPLAYER.cursorpos.x, M_RESETPLAYER.cursorpos.y, 65536);
}
#endif
