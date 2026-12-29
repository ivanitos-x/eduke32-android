// The historical caller contract is an in-place, nul-terminated path,
// with one spare byte if removefn introduces a slash into an empty string.
// Keep read >= write throughout; dot-dot pops the last output component
// instead of indexing the former fixed 64-element token array.
static int32_t compatCorrectFilename(char *filename, int32_t removefn, int32_t windowsSlashes)
{
    auto slash = [windowsSlashes](char c) { return c == '/' || (windowsSlashes && c == '\\'); };
    const bool leading = slash(filename[0]);
    char const *end = filename + strlen(filename);
    bool trailing = end != filename && slash(end[-1]);
    char *const floor = filename + leading;
    char *out = floor;
    char const *in = filename;
    auto pop = [&] {
        while (out > floor && out[-1] != '/') --out;
        if (out > floor) --out;
    };
    if (leading) filename[0] = '/';
    while (in < end)
    {
        if (slash(*in)) { ++in; continue; }
        char const *const start = in;
        while (in < end && !slash(*in)) ++in;
        size_t const length = size_t(in - start);
        if (length == 1 && start[0] == '.') continue;
        if (length == 2 && start[0] == '.' && start[1] == '.') { pop(); continue; }
        if (out > floor) *out++ = '/';
        memmove(out, start, length);
        out += length;
    }
    if (!trailing && removefn) { pop(); trailing = true; }
    if (trailing && !(leading && out == floor)) *out++ = '/';
    *out = 0;
    return 0;
}

static char *compatStrToken(char *s, const char *delim, char **ptrptr, int chop)
{
    if (!ptrptr) return nullptr;
    char *p = s ? s : *ptrptr;
    if (!p) return nullptr;
    while (*p != 0 && strchr(delim, *p)) p++;
    if (*p == 0) { *ptrptr = nullptr; return nullptr; }
    char *const start = p;
    while (*p != 0 && !strchr(delim, *p)) p++;
    if (*p == 0) *ptrptr = nullptr;
    else
    {
        if (chop) *(p++) = 0;
        *ptrptr = p;
    }
    return start;
}
