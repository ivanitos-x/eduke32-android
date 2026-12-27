#pragma once
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct EdukeMinizAllocator {
    void *(*alloc)(size_t, int, const char *, const char *);
    void *(*realloc)(void *, size_t, int, const char *, const char *);
    void (*free)(void *);
} EdukeMinizAllocator;
/* One call owns a scope; nested client/custom callbacks can restore the prior
 * scope. State and allocated memory never switch engine heaps. */
const EdukeMinizAllocator *eduke_core_miniz_push(const EdukeMinizAllocator *);
void eduke_core_miniz_pop(const EdukeMinizAllocator *);
#if defined(__GNUC__)
#define EDUKE_MINIZ_HIDDEN __attribute__((visibility("hidden")))
#else
#define EDUKE_MINIZ_HIDDEN
#endif
EDUKE_MINIZ_HIDDEN void *eduke_core_miniz_alloc(size_t, int, const char *, const char *);
EDUKE_MINIZ_HIDDEN void *eduke_core_miniz_realloc(void *, size_t, int, const char *, const char *);
EDUKE_MINIZ_HIDDEN void eduke_core_miniz_free(void *);
#undef EDUKE_MINIZ_HIDDEN
#ifdef __cplusplus
}
#endif
