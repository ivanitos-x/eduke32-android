#include "core_miniz_allocator.h"
#include <stdlib.h>
#if defined(_MSC_VER)
static __declspec(thread) const EdukeMinizAllocator *current;
#else
static _Thread_local const EdukeMinizAllocator *current;
#endif
const EdukeMinizAllocator *eduke_core_miniz_push(const EdukeMinizAllocator *a)
{
    if (!a || !a->alloc || !a->realloc || !a->free) abort();
    const EdukeMinizAllocator *previous = current;
    current = a;
    return previous;
}
void eduke_core_miniz_pop(const EdukeMinizAllocator *previous) { current = previous; }
void *eduke_core_miniz_alloc(size_t n, int line, const char *file, const char *func)
{
    if (!current) abort(); // Never silently allocate from a different heap.
    return current->alloc(n, line, file, func);
}
void *eduke_core_miniz_realloc(void *p, size_t n, int line, const char *file, const char *func)
{
    if (!current) abort();
    return current->realloc(p, n, line, file, func);
}
void eduke_core_miniz_free(void *p)
{
    if (!current) abort();
    current->free(p);
}
