#pragma once
#include <stdint.h>
// The returned value address aliases caller-owned packed storage; no state is shared.
extern "C" char *EDukeScriptFindSymbol(char *table, int32_t length, char const *name);
