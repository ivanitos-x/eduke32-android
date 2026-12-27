/* Preserve existing client symbols and the owning engine's allocator.
 * Shared codec calls are bounded by thread-local, reentrant allocator scopes. */
#include "miniz.h"
#include "core_miniz_allocator.h"

static void *local_alloc(size_t n, int line, const char *file, const char *func)
{
#ifdef DEBUGGINGAIDS
    xalloc_set_location(line, file, func);
#else
    (void)line; (void)file; (void)func;
#endif
    return _xmalloc(n);
}
static void *local_realloc(void *p, size_t n, int line, const char *file, const char *func)
{
#ifdef DEBUGGINGAIDS
    xalloc_set_location(line, file, func);
#else
    (void)line; (void)file; (void)func;
#endif
    return _xrealloc(p, n);
}
static void local_free(void *p) { _xfree(p); }
static const EdukeMinizAllocator local_allocator = { local_alloc, local_realloc, local_free };

#define EDUKE_MINIZ_RESULT(ret, name, params, args) extern ret eduke_core_##name params;
#define EDUKE_MINIZ_VOID(ret, name, params, args) extern ret eduke_core_##name params;
#define EDUKE_MINIZ_STREAM_INIT EDUKE_MINIZ_RESULT
#include "core_miniz_api.inc"
#undef EDUKE_MINIZ_STREAM_INIT
#undef EDUKE_MINIZ_RESULT
#undef EDUKE_MINIZ_VOID

#define EDUKE_MINIZ_RESULT(ret, name, params, args) MINIZ_EXPORT ret name params { \
    const EdukeMinizAllocator *previous = eduke_core_miniz_push(&local_allocator); \
    ret result = eduke_core_##name args; eduke_core_miniz_pop(previous); return result; }
#define EDUKE_MINIZ_VOID(ret, name, params, args) MINIZ_EXPORT ret name params { \
    const EdukeMinizAllocator *previous = eduke_core_miniz_push(&local_allocator); \
    eduke_core_##name args; eduke_core_miniz_pop(previous); }
/* The shared implementation may install default callbacks on a stream.
 * Retain the original client-local callback addresses; this also lets a
 * caller invoke the saved callback outside an existing codec call safely.
 * Caller-supplied callbacks and opaque data are never changed. */
#define EDUKE_MINIZ_STREAM_INIT(ret, name, params, args) MINIZ_EXPORT ret name params { \
    const EdukeMinizAllocator *previous = eduke_core_miniz_push(&local_allocator); \
    ret result = eduke_core_##name args; \
    if (pStream && pStream->zalloc == eduke_core_miniz_def_alloc_func) pStream->zalloc = miniz_def_alloc_func; \
    if (pStream && pStream->zfree == eduke_core_miniz_def_free_func) pStream->zfree = miniz_def_free_func; \
    eduke_core_miniz_pop(previous); return result; }
#include "core_miniz_api.inc"
#undef EDUKE_MINIZ_STREAM_INIT
#undef EDUKE_MINIZ_RESULT
#undef EDUKE_MINIZ_VOID
