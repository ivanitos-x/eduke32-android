#include <cstring>
#include "android_compat_path.h"
#include "../../../source/build/src/compat_path_kernel.inc"
extern "C" int32_t AndroidCompatCorrectFilename(char *filename, int32_t removefn, int32_t windowsSlashes)
{
    return compatCorrectFilename(filename, removefn, windowsSlashes);
}
extern "C" char *AndroidCompatStrToken(char *s, const char *delim, char **ptrptr, int chop)
{
    return compatStrToken(s, delim, ptrptr, chop);
}

#include "../../../source/build/src/wildmatch_kernel.inc"
extern "C" int32_t AndroidCompatWildMatch(const char *match, const char *wild, const char *toupperlookup)
{
    return compatWildMatch(match, wild, toupperlookup);
}
