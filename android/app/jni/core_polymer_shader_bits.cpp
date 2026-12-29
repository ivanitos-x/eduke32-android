#include "polymer_shader_bits.h"

#define PR_LINEAR_FOG
#include "polymer_shader_strings.inc"

namespace {
const _prprogrambit shaderBits[] = {
#include "polymer_shader_fragments.inc"
};

#define NBLOOD_ANDROID_RENDER
const _prprogrambit bloodShaderBits[] = {
#include "polymer_shader_fragments.inc"
};
#undef NBLOOD_ANDROID_RENDER

static_assert(sizeof(shaderBits) / sizeof(*shaderBits) == 23, "Polymer fragment count");
static_assert(sizeof(bloodShaderBits) / sizeof(*bloodShaderBits) == 24, "Blood fragment count");
static_assert(sizeof(_prprogrambit) == 4 * sizeof(char *), "Fragment layout");
}

extern "C" const _prprogrambit *EDukePolymerShaderBits(bool blood)
{
    return blood ? bloodShaderBits : shaderBits;
}
