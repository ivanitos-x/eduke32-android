#pragma once
#include <stdint.h>
// Caller-owned callbacks preserve each engine's script DB and diagnostics.
enum class AndroidScriptDiagnostic : int32_t {
    UnexpectedSection, UnexpectedEntry, IllegalCharacter, UnexpectedNewline,
    UnexpectedComment, OutsideFence
};
struct AndroidScriptParseCallbacks {
    void (*addSection)(int32_t, char const *);
    void (*addEntry)(int32_t, char const *, char const *, char const *);
    void (*diagnostic)(AndroidScriptDiagnostic, int32_t, int32_t);
};
extern "C" int32_t AndroidScript_ParseBuffer(int32_t, char *, int32_t, AndroidScriptParseCallbacks const *);

// Synchronous callbacks. Only the originating client owns and frees the buffers.
using ScriptStringAllocate = char *(*)(int32_t);
extern "C" char *AndroidScript_DecodeString(char **dest, char *cursor, ScriptStringAllocate allocateZeroed);
extern "C" char *AndroidScript_EncodeStrings(char const *first, char const *second, ScriptStringAllocate allocate);
