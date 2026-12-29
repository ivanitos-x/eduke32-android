#include "compat.h"
#include "android_script_parse.h"
#include "../../../source/mact/src/script_parse_kernel.inc"
extern "C" int32_t AndroidScript_ParseBuffer(int32_t handle, char *data, int32_t length, AndroidScriptParseCallbacks const *callbacks)
{
    return scriptParseKernel(handle, data, length, *callbacks);
}
