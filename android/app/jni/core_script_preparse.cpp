#include "compat.h"
#include "scriptfile.h"
#include "scriptfile_preparse.inc"

extern "C" void EDukeScriptPreparse(scriptfile *sf, char *text, int32_t length,
                                    int32_t *(*allocateLineOffsets)(size_t))
{
    scriptfilePreparse(sf, text, length, allocateLineOffsets);
}

#include "scriptfile_symbols_api.h"
#include "scriptfile_symbols_kernel.inc"

extern "C" char *EDukeScriptFindSymbol(char *table, int32_t length, char const *name)
{
    return scriptSymbolValueAddress(table, length, name);
}
