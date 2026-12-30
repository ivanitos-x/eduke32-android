#ifdef _WIN32
#include <string.h>
#define Bstrcasecmp _stricmp
#else
#include <strings.h>
#define Bstrcasecmp strcasecmp
#endif
#include "../../../source/build/src/mhk_tokens.h"

extern "C" int32_t AndroidMhkToken(char const *text)
{
    return mhk::lookup(text);
}
