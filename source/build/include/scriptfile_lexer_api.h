#pragma once
#include "scriptfile.h"

enum class ScriptLexerError { UnexpectedEof, ExpectedInteger, ExpectedFloat, ExpectedSymbol, ExpectedBrace };
struct ScriptLexerOps {
    void (*report)(ScriptLexerError, const char *, int32_t, const char *);
    int32_t (*symbol)(char const *, int32_t *);
};
extern "C" {
char *EDukeScriptGetToken(scriptfile *);
int EDukeScriptEof(scriptfile *);
int32_t EDukeScriptGetLine(const scriptfile *, const char *);
int32_t EDukeScriptGetString(scriptfile *, char **, const ScriptLexerOps *);
int32_t EDukeScriptGetNumber(scriptfile *, int32_t *, const ScriptLexerOps *);
int32_t EDukeScriptGetDouble(scriptfile *, double *, const ScriptLexerOps *);
int EDukeScriptGetSymbol(scriptfile *, int32_t *, const ScriptLexerOps *);
int32_t EDukeScriptGetBraces(scriptfile *, char **, const ScriptLexerOps *);
}
