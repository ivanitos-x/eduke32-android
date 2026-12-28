#pragma once

#include <stddef.h>

struct AndroidOggAllocator {
    void *(*allocate)(size_t);
    void *(*resize)(void *,size_t);
    void (*release)(void *);
};
