// Keep the engine-local public C ABI and heap/error ownership.
#include "compat.h"
#include "baselayer.h"
#include "sjson.h"
#include "core_sjson_allocator.h"

static void *local_alloc(size_t size, int line, const char *file, const char *func)
{
#ifdef DEBUGGINGAIDS
    xalloc_set_location(line, file, func);
#else
    (void)line; (void)file; (void)func;
#endif
    return xmalloc(size);
}
static void *local_realloc(void *ptr, size_t size, int line, const char *file, const char *func)
{
#ifdef DEBUGGINGAIDS
    xalloc_set_location(line, file, func);
#else
    (void)line; (void)file; (void)func;
#endif
    return xrealloc(ptr, size);
}
static void local_free(void *ptr) { xfree(ptr); }
static void local_fatal(int line, const char *file, const char *func)
{
#ifdef DEBUGGINGAIDS
    initprintf("exit(%d) at %s:%d in %s()\n", EXIT_FAILURE, file, line, func);
#else
    (void)line; (void)file; (void)func;
#endif
    engineDestroyAllocator();
    exit(EXIT_FAILURE);
}
static void local_abort(const char *reason, const char *file, unsigned line)
{
    loguru::log_and_abort(0, "ABORT: ", file, line, "%s", reason);
}
static const EdukeSjsonAllocator allocator = {local_alloc, local_realloc, local_free, local_fatal, local_abort};
struct ScopedOwner {
    const EdukeSjsonAllocator *previous = eduke_core_sjson_push(&allocator);
    ~ScopedOwner() { eduke_core_sjson_pop(previous); }
};
#define EDUKE_SJSON_RESULT(ret,name,params,args) extern "C" ret eduke_core_##name params;
#define EDUKE_SJSON_VOID(ret,name,params,args) extern "C" ret eduke_core_##name params;
#include "core_sjson_api.inc"
#undef EDUKE_SJSON_RESULT
#undef EDUKE_SJSON_VOID
#define EDUKE_SJSON_RESULT(ret,name,params,args) extern "C" ret name params { ScopedOwner scope; return eduke_core_##name args; }
#define EDUKE_SJSON_VOID(ret,name,params,args) extern "C" ret name params { ScopedOwner scope; eduke_core_##name args; }
#include "core_sjson_api.inc"
#undef EDUKE_SJSON_RESULT
#undef EDUKE_SJSON_VOID
