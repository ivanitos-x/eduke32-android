#ifdef EDUKE_SHARED_SCRIPT_PREPARSE
extern "C" void EDukeScriptPreparse(scriptfile *sf, char *text, int32_t length,
                                    int32_t *(*allocateLineOffsets)(size_t));
#else
#include "scriptfile_preparse.inc"
#endif

void scriptfile_preparse(scriptfile *sf, char *text, int32_t length)
{
    auto const allocate = [](size_t bytes) { return static_cast<int32_t *>(Xmalloc(bytes)); };
#ifdef EDUKE_SHARED_SCRIPT_PREPARSE
    EDukeScriptPreparse(sf, text, length, allocate);
#else
    scriptfilePreparse(sf, text, length, allocate);
#endif
}
