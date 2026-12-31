#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
int32_t AndroidCompatCorrectFilename(char *filename, int32_t removefn, int32_t windowsSlashes);
char *AndroidCompatStrToken(char *s, const char *delim, char **ptrptr, int chop);
int32_t AndroidCompatWildMatch(const char *match, const char *wild, const char *toupperlookup);
#ifdef __cplusplus
}
#endif
