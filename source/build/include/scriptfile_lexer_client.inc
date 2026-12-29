#include "scriptfile_lexer_api.h"

static void scriptLexerReport(ScriptLexerError error, const char *filename, int32_t line, const char *token)
{
    switch (error)
    {
    case ScriptLexerError::UnexpectedEof: LOG_F(ERROR, "%s:%d: Unexpected EOF!", filename, line); break;
    case ScriptLexerError::ExpectedInteger: LOG_F(ERROR, "%s:%d: Expected an integer, got '%s'", filename, line, token); break;
    case ScriptLexerError::ExpectedFloat: LOG_F(ERROR, "%s:%d: Expected a float, got '%s'", filename, line, token); break;
    case ScriptLexerError::ExpectedSymbol: LOG_F(ERROR, "%s:%d: Expected a symbol, got '%s'", filename, line, token); break;
    case ScriptLexerError::ExpectedBrace: LOG_F(ERROR, "%s:%d: Expected '{'", filename, line); break;
    }
}

#if defined(EDUKE_SHARED_SCRIPT_PREPARSE)
static const ScriptLexerOps lexerOps{scriptLexerReport,scriptfile_getsymbolvalue};
char *scriptfile_gettoken(scriptfile *sf) { return EDukeScriptGetToken(sf); }
int scriptfile_eof(scriptfile *sf) { return EDukeScriptEof(sf); }
int32_t scriptfile_getlinum(const scriptfile *sf, const char *ptr) { return EDukeScriptGetLine(sf,ptr); }
int32_t scriptfile_getstring(scriptfile *sf,char **st) { return EDukeScriptGetString(sf,st,&lexerOps); }
int32_t scriptfile_getnumber(scriptfile *sf,int32_t *num) { return EDukeScriptGetNumber(sf,num,&lexerOps); }
int32_t scriptfile_getdouble(scriptfile *sf,double *num) { return EDukeScriptGetDouble(sf,num,&lexerOps); }
int scriptfile_getsymbol(scriptfile *sf,int32_t *num) { return EDukeScriptGetSymbol(sf,num,&lexerOps); }
int32_t scriptfile_getbraces(scriptfile *sf,char **end) { return EDukeScriptGetBraces(sf,end,&lexerOps); }
#else
#define LEX_NAME(original, shared) original
#define LEX_OPS_PARAM
#define LEX_OPS_ARG
#define LEX_REPORT(kind, sf, ptr, tok) scriptLexerReport(ScriptLexerError::kind,(sf)->filename,scriptfile_getlinum(sf,ptr),tok)
#define LEX_SYMBOL(t, num) scriptfile_getsymbolvalue(t,num)
#include "scriptfile_lexer.inc"
#endif
