#pragma once
#include <stddef.h>
struct EdukeSjsonAllocator {
    void *(*alloc)(size_t, int, const char *, const char *);
    void *(*realloc)(void *, size_t, int, const char *, const char *);
    void (*free)(void *);
    void (*fatal)(int, const char *, const char *);
    void (*abort_with_reason)(const char *, const char *, unsigned);
};
extern "C" const EdukeSjsonAllocator *eduke_core_sjson_push(const EdukeSjsonAllocator *);
extern "C" void eduke_core_sjson_pop(const EdukeSjsonAllocator *);
