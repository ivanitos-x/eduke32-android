#pragma once
// Immutable Polymer shader source fragments; all GL programs remain client-owned.
typedef struct      s_prprogrambit {
    const char*           vert_def;
    const char*           vert_prog;
    const char*           frag_def;
    const char*           frag_prog;
}                   _prprogrambit;

#ifdef __cplusplus
extern "C" const _prprogrambit *EDukePolymerShaderBits(bool blood);
#endif
