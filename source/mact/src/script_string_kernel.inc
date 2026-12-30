// String handling from scriplib.cpp. Each engine supplies its own allocator.
// The returned cursor and caller-owned destination follow the legacy parser.
static char *scriptDecodeString(char **dest, char *p, ScriptStringAllocate allocateZeroed)
{
    int32_t c = 0;
    char ch;

    if (!(*dest))
    {
        // find length
        char *q = p;

        if (*q == '\"')
        {
            // quoted string
            q++;
            while ((ch = *(q++)) && ch != '\"')
            {
                if (ch == '\\')
                {
                    ch = *(q++);

                    if (!ch)
                        break;
                }

                c++;
            }
        }
        else
        {
            while ((ch = *(q++)) && ch != ' ' && ch != '\t')
                c++;
        }

        // allocate
        *dest = allocateZeroed(c+1);
        c = 0;
    }

    if (*p == '\"')
    {
        // quoted string
        p++;
        while ((ch = *(p++)))
        {
            switch (ch)
            {
            case '\\':
                ch = *(p++);
                switch (ch)
                {
                case 0:   return p;
                case 'n': (*dest)[c++] = '\n'; break;
                case 'r': (*dest)[c++] = '\r'; break;
                case 't': (*dest)[c++] = '\t'; break;
                default:  (*dest)[c++] = ch; break;
                }
                break;
            case '\"':
                (*dest)[c] = 0;
                return p;
            default:
                (*dest)[c++] = ch;
                break;
            }
        }
        return p;
    }
    else
    {
        while ((ch = *(p++)))
        {
            if (ch == ' ' || ch == '\t') { (*dest)[c] = 0; break; }
            else (*dest)[c++] = ch;
        }
    }

    return p;
}

static int32_t scriptQuotedLength(char const *s)
{
    int32_t length = 2;
    for (; *s; ++s)
    {
        if (*s == '\r' || *s == '\n' || *s == '\t' || *s == '\\' || *s == '"')
            length += 2;
        else if (*s >= ' ')
            ++length;
    }
    return length;
}

static char *scriptWriteQuoted(char *out, char const *s)
{
    *out++ = '"';
    for (; *s; ++s)
    {
        switch (*s)
        {
            case '\r': *out++ = '\\'; *out++ = 'r'; break;
            case '\n': *out++ = '\\'; *out++ = 'n'; break;
            case '\t': *out++ = '\\'; *out++ = 't'; break;
            case '\\': case '"': *out++ = '\\'; *out++ = *s; break;
            default: if (*s >= ' ') *out++ = *s; break;
        }
    }
    *out++ = '"';
    return out;
}

// A null second argument selects a single value. Callers normalize a missing
// second value of a pair to an empty string before entering this function.
static char *scriptEncodeStrings(char const *first, char const *second, ScriptStringAllocate allocate)
{
    if (!first) first = "";
    int32_t length = scriptQuotedLength(first) + 1;
    if (second) length += 1 + scriptQuotedLength(second);
    char *raw = allocate(length);
    char *out = scriptWriteQuoted(raw, first);
    if (second)
    {
        *out++ = ' ';
        out = scriptWriteQuoted(out, second);
    }
    *out = 0;
    return raw;
}
