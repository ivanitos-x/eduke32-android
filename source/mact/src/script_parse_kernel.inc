// Derived from the GPL-licensed MACT scriplib.cpp; retain its license.
static int32_t scriptParseKernel(int32_t scripthandle, char *data, int32_t length, AndroidScriptParseCallbacks const &callbacks)
{
    if (!data || length < 0) return 1;

    char const *currentsection = "";
    char const *currententry   = NULL;
    char const *currentvalue   = NULL;

    char *fence  = data + length;
    char  ch     = 0;
    char  lastch = 0;

    enum
    {
        ParsingIdle,
        ParsingSectionBegin,
        ParsingSectionName,
        ParsingEntry,
        ParsingValueBegin,
        ParsingValue
    };

    enum
    {
        ExpectingSection = 1,
        ExpectingEntry = 2,
        ExpectingAssignment = 4,
        ExpectingValue = 8,
        ExpectingComment = 16
    };


#define SETERR(v) do { if (v>errlevel||errlevel==0) errlevel=v; } while (0)

    char *sp = data;
    char *dp = data;

    int state    = ParsingIdle;
    int expect   = ExpectingSection | ExpectingEntry;
    int linenum  = 1;
    int errlevel = 0;

#define EATLINE(p) while (length > 0 && *p != '\n' && *p != '\r') { p++; length--; }
#define LETTER() { lastch = ch; ch = *(sp++); length--; }

    while (length > 0)
    {
        switch (state)
        {
        case ParsingIdle:
            LETTER();
            switch (ch)
            {
                // whitespace
            case ' ':
            case '\t': continue;
            case '\n': if (lastch == '\r') continue; linenum++; continue;
            case '\r': linenum++; continue;

            case ';':
                /*case '#':*/
                EATLINE(sp);
                continue;

            case '[': if (!(expect & ExpectingSection))
                {
                    // Unexpected section start
                    callbacks.diagnostic(AndroidScriptDiagnostic::UnexpectedSection, linenum, 0);
                    SETERR(-1);
                    EATLINE(sp);
                    continue;
                }
                else
                {
                    state = ParsingSectionBegin;
                    continue;
                }

            default:  if (isalpha(ch))
                {
                    if (!(expect & ExpectingEntry))
                    {
                        // Unexpected name start
                        callbacks.diagnostic(AndroidScriptDiagnostic::UnexpectedEntry, linenum, 0);
                        SETERR(-1);
                        EATLINE(sp);
                        continue;
                    }
                    else
                    {
                        currententry = dp = sp-1;
                        state = ParsingEntry;
                        continue;
                    }
                }
                else
                {
                    // Unexpected character
                    callbacks.diagnostic(AndroidScriptDiagnostic::IllegalCharacter, linenum, ch);
                    SETERR(-1);
                    EATLINE(sp);
                    continue;
                }
            }

        case ParsingSectionBegin:
            currentsection = dp = sp;
            state = ParsingSectionName;
            fallthrough__;
        case ParsingSectionName:
            LETTER();
            switch (ch)
            {
            case '\n':
            case '\r':	// Unexpected newline
                callbacks.diagnostic(AndroidScriptDiagnostic::UnexpectedNewline, linenum, 0);
                SETERR(-1);
                state = ParsingIdle;
                linenum++;
                continue;

            case ']':
                *(dp) = 0;	// Add new section
                expect = ExpectingSection | ExpectingEntry;
                state = ParsingIdle;
                EATLINE(sp);
                continue;

            default:
                dp++;
                continue;
            }

        case ParsingEntry:
            LETTER();
            switch (ch)
            {
            case ';':
                /*case '#':*/
                // unexpected comment
                EATLINE(sp);
                callbacks.diagnostic(AndroidScriptDiagnostic::UnexpectedComment, linenum, 0);
                SETERR(-1);
                fallthrough__;
            case '\n':
            case '\r':
                // Unexpected newline
                callbacks.diagnostic(AndroidScriptDiagnostic::UnexpectedNewline, linenum, 0);
                SETERR(-1);
                expect = ExpectingSection | ExpectingEntry;
                state = ParsingIdle;
                linenum++;
                continue;

            case '=':
                // Entry name finished, now for the value
                while (*dp == ' ' || *dp == '\t') dp--;
                *(++dp) = 0;
                state = ParsingValueBegin;
                continue;

            default:
                dp++;
                continue;
            }

        case ParsingValueBegin:
            currentvalue = dp = sp;
            state = ParsingValue;
            fallthrough__;
        case ParsingValue:
            LETTER();
            switch (ch)
            {
            case '\n':
            case '\r':
                // value complete, add it using parsed name
                while (*dp == ' ' || *dp == '\t') dp--;
                *(dp) = 0;
                while (*currentvalue == ' ' || *currentvalue == '\t') currentvalue++;
                state = ParsingIdle;
                linenum++;

                callbacks.addSection(scripthandle,currentsection);
                callbacks.addEntry(scripthandle,currentsection,currententry,currentvalue);
                continue;

            default:
                dp++;
                continue;
            }

        default: length=0;
            continue;
        }
    }

    if (sp > fence) callbacks.diagnostic(AndroidScriptDiagnostic::OutsideFence, 0, 0);

    return errlevel;
}
#undef SETERR
#undef EATLINE
#undef LETTER
