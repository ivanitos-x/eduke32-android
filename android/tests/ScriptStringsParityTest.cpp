// Compile the entire driver so public entry points use their actual script database.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <vector>
#include "compat.h"

static FILE *trace;
static int live;
static void record(void const *data, size_t bytes)
{
    if (fwrite(data, 1, bytes, trace) != bytes) std::abort();
}
static void number(int n) { record(&n, sizeof(n)); }
static void *allocate(size_t n, bool zero)
{
    number(zero ? -int(n) : int(n));
    ++live;
    void *p = zero ? calloc(n, 1) : malloc(n);
    if (!p) std::abort();
    return p;
}
static char *duplicate(char const *s)
{
    size_t n = strlen(s) + 1;
    return static_cast<char *>(memcpy(allocate(n, false), s, n));
}
static void release(void *ptr)
{
    if (ptr) --live;
    free(ptr);
}
#undef Xmalloc
#undef Xcalloc
#undef Xstrdup
#undef Xfree
#define Xmalloc(n) allocate(n, false)
#define Xcalloc(n,s) allocate((n)*(s), true)
#define Xstrdup(s) duplicate(s)
#define Xfree(p) release(p)
#include "scriplib.cpp"

namespace loguru {
void log_and_abort(int, char const *, char const *, unsigned, char const *, ...) { std::abort(); }
}

static void checkRead(int h, char const *entry)
{
    char first[512], second[512];
    memset(first, 0x55, sizeof(first));
    memset(second, 0x66, sizeof(second));
    number(SCRIPT_GetString(h, "test", entry, first));
    record(first, sizeof(first));
    number(SCRIPT_GetDoubleString(h, "test", entry, first, second));
    record(first, sizeof(first));
    record(second, sizeof(second));
    char *allocated = nullptr;
    number(SCRIPT_GetStringPtr(h, "test", entry, &allocated));
    if (allocated) record(allocated, strlen(allocated)+1);
    release(allocated);
}

int main()
{
    trace = fopen("trace.bin", "wb");
    if (!trace) return 1;
    int handles[] = {SCRIPT_Init("left"), SCRIPT_Init("right")};
    std::vector<std::string> values = {
        "", "a", "a\tb c", "a\\", "\"", "\"a\\", "\"a\\q\"", "x\ty",
        "\"first\"  \"second\"", "\"first\"\tlast", "\r\n\t\x01", "\xc3\xa9"
    };
    for (int i=1; i<=255; ++i) values.emplace_back(1, char(i));
    std::mt19937 random(316);
    for (int i=0; i<512; ++i)
    {
        std::string s;
        for (int n=random()%96; n>0; --n) s += char(1 + random()%255);
        values.push_back(s);
    }

    for (size_t i=0; i<values.size(); ++i)
    {
        int h = handles[i%2];
        char const *a = values[i].c_str(), *b = values[(i+7)%values.size()].c_str();
        SCRIPT_PutString(h, "test", "one", i ? a : nullptr);
        SCRIPT_PutDoubleString(h, "test", "two", i%11 ? a : nullptr, i%13 ? b : nullptr);
        SCRIPT_AddEntry(h, "test", "raw", a);
        for (auto entry : {"one", "two", "raw"})
        {
            auto raw = SCRIPT_GetRaw(h, "test", entry);
            record(raw, strlen(raw)+1);
            checkRead(h, entry);
        }
        char *dest = nullptr;
        char *start = values[i].data();
        number(int(SCRIPT_ParseString(&dest, start) - start));
        record(dest, strlen(dest)+1);
        release(dest);
    }
    for (int h : handles)
    {
        checkRead(h, "two");
        checkRead(h, "missing");
        SCRIPT_Free(h);
    }
    if (live || fclose(trace)) return 2;
    printf("PASS %zu script cases, two handles, no outstanding allocations\n", values.size());
}
