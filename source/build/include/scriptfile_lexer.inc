// Original Build scriptfile token and scalar reader, shared without changing cursor semantics.
#define ISWS(x) ((x == ' ') || (x == '\t') || (x == '\r') || (x == '\n'))
static inline void skipoverws(scriptfile *sf) { if ((sf->textptr < sf->eof) && (!sf->textptr[0])) sf->textptr++; }
static inline void skipovertoken(scriptfile *sf) { while ((sf->textptr < sf->eof) && (sf->textptr[0])) sf->textptr++; }

int LEX_NAME(scriptfile_eof, Eof)(scriptfile *sf)
{
    skipoverws(sf);
    return !!(sf->textptr >= sf->eof);
}

char *LEX_NAME(scriptfile_gettoken, GetToken)(scriptfile *sf)
{
    if (LEX_NAME(scriptfile_eof, Eof)(sf)) return NULL;

    char *start = sf->ltextptr = sf->textptr;
    skipovertoken(sf);
    return start;
}


static int scriptfile_eof_error(scriptfile *sf LEX_OPS_PARAM)
{
    if (LEX_NAME(scriptfile_eof, Eof)(sf))
    {
        LEX_REPORT(UnexpectedEof, sf, sf->textptr, nullptr);
        return -1;
    }

    return 0;
}

int32_t LEX_NAME(scriptfile_getstring, GetString)(scriptfile *sf, char **retst LEX_OPS_PARAM)
{
    (*retst) = LEX_NAME(scriptfile_gettoken, GetToken)(sf);
    if (*retst == NULL)
    {
        LEX_REPORT(UnexpectedEof, sf, sf->textptr, nullptr);
        return -2;
    }
    return 0;
}

int32_t LEX_NAME(scriptfile_getnumber, GetNumber)(scriptfile *sf, int32_t *num LEX_OPS_PARAM)
{
    if (scriptfile_eof_error(sf LEX_OPS_ARG)) return -1;

    while ((sf->textptr[0] == '0') && isdigit(sf->textptr[1]))
        sf->textptr++; //hack to treat octal numbers like decimal

    sf->ltextptr = sf->textptr;
    (*num) = strtol((const char *)sf->textptr,&sf->textptr,0);
    if (!ISWS(*sf->textptr) && *sf->textptr)
    {
        char *p = sf->textptr;
        skipovertoken(sf);
        LEX_REPORT(ExpectedInteger, sf, sf->ltextptr, p);
        return -2;
    }
    return 0;
}

static double parsedouble(char *ptr, char **end)
{
    int32_t beforedecimal = 1, negative = 0, dig;
    int32_t exposgn = 0, expo = 0;
    double num = 0.0, decpl = 0.1;
    char *p;

    p = ptr;
    if (*p == '-') negative = 1, p++;
    else if (*p == '+') p++;
    for (;; p++)
    {
        if (isdigit(*p))
        {
            dig = *p - '0';
            if (beforedecimal) num = num * 10.0 + dig;
            else if (exposgn) expo = expo*10 + dig;
            else
            {
                num += (double)dig * decpl;
                decpl /= 10.0;
            }
        }
        else if (*p == '.')
        {
            if (beforedecimal) beforedecimal = 0;
            else break;
        }
        else if ((*p == 'E') || (*p == 'e'))
        {
            exposgn = 1;
            if (p[1] == '-') { exposgn = -1; p++; }
            else if (p[1] == '+') p++;
        }
        else break;
    }

    if (end) *end = p;
    if (exposgn) num *= pow(10.0,(double)(expo*exposgn));
    return negative ? -num : num;
}

int32_t LEX_NAME(scriptfile_getdouble, GetDouble)(scriptfile *sf, double *num LEX_OPS_PARAM)
{
    if (scriptfile_eof_error(sf LEX_OPS_ARG))
        return -1;

    sf->ltextptr = sf->textptr;

    // On Linux, locale settings interfere with interpreting x.y format numbers
    //(*num) = strtod((const char *)sf->textptr,&sf->textptr);
    (*num) = parsedouble(sf->textptr, &sf->textptr);

    if (!ISWS(*sf->textptr) && *sf->textptr)
    {
        char *p = sf->textptr;
        skipovertoken(sf);
        LEX_REPORT(ExpectedFloat, sf, sf->ltextptr, p);
        return -2;
    }
    return 0;
}

int LEX_NAME(scriptfile_getsymbol, GetSymbol)(scriptfile *sf, int32_t *num LEX_OPS_PARAM)
{
    char *t = LEX_NAME(scriptfile_gettoken, GetToken)(sf);
    if (!t) return -1;

    char *  e;
    int32_t v = Bstrtol(t, &e, 10);

    if (*e)
    {
        // looks like a string, so find it in the symbol table
        if (LEX_SYMBOL(t, num)) return 0;
        LEX_REPORT(ExpectedSymbol, sf, sf->ltextptr, t);
        return -2;
    }

    *num = v;
    return 0;
}

int32_t LEX_NAME(scriptfile_getbraces, GetBraces)(scriptfile *sf, char **braceend LEX_OPS_PARAM)
{
    if (scriptfile_eof_error(sf LEX_OPS_ARG))
        return -1;

    if (sf->textptr[0] != '{')
    {
        LEX_REPORT(ExpectedBrace, sf, sf->textptr, nullptr);
        return -1;
    }

    char *bracestart = ++sf->textptr;
    int   bracecnt   = 1;

    do
    {
        if (sf->textptr >= sf->eof)
            return 0;
        else if (sf->textptr[0] == '{')
            bracecnt++;
        else if (sf->textptr[0] == '}')
            if (!(--bracecnt))
                break;
        sf->textptr++;
    } while (1);

    (*braceend) = sf->textptr;
    sf->textptr = bracestart;
    return 0;
}


int32_t LEX_NAME(scriptfile_getlinum, GetLine)(const scriptfile *sf, const char *ptr)
{
    int32_t i, stp;
    intptr_t ind;

    //for(i=0;i<sf->linenum;i++) if (sf->lineoffs[i] >= ind) return i+1; //brute force algo

    ind = ((intptr_t)ptr) - ((intptr_t)sf->textbuf);

    for (stp=1; stp+stp<sf->linenum; stp+=stp) { } //stp = highest power of 2 less than sf->linenum
    for (i=0; stp; stp>>=1)
        if ((i+stp-1 < sf->linenum) && (sf->lineoffs[i+stp-1] < ind)) i += stp;
    return i+1; //i = index to highest lineoffs which is less than ind; convert to 1-based line numbers
}


#undef ISWS
#undef LEX_NAME
#undef LEX_OPS_PARAM
#undef LEX_OPS_ARG
#undef LEX_REPORT
#undef LEX_SYMBOL
