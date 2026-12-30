#include "android_sf2_bank.h"
#include <stdio.h>
#include <stdlib.h>
#ifdef _WIN32
#include <string.h>
#define strcasecmp _stricmp
#else
#include <strings.h>
#endif

int AndroidSF2_LoadBank(const char *name, int (*loadFile)(const char *), int (*loadVfs)(const char *))
{
    if (name[0] == '/' && loadFile(name))
        return SF2_AbsoluteBank;

    int const result = loadVfs(name);
    // An existing but unreadable mod bank must not be silently replaced.
    if (result != SF2_VfsMissing)
        return result == SF2_VfsLoaded ? SF2_ModBank : SF2_NoBank;

    if (strcasecmp(name, "GeneralUser GS SoftSynth v1.44.sf2") && strcasecmp(name, "generaluser.sf2"))
        return SF2_NoBank;

    char const *home = getenv("HOME");
    if (!home)
        return SF2_NoBank;

    // Preserve the original attempt even when the formatted path is truncated.
    char bundled[SF2_PathCapacity];
    snprintf(bundled, sizeof(bundled), "%s/.config/eduke32/GeneralUser GS SoftSynth v1.44.sf2", home);
    return loadFile(bundled) ? SF2_BundledBank : SF2_NoBank;
}
