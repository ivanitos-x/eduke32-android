#include "compat.h"
#include "scriptfile_lexer_api.h"

#define LEX_NAME(original, shared) EDukeScript##shared
#define LEX_OPS_PARAM , const ScriptLexerOps *ops
#define LEX_OPS_ARG , ops
#define LEX_REPORT(kind, sf, ptr, tok) ops->report(ScriptLexerError::kind,(sf)->filename,EDukeScriptGetLine(sf,ptr),tok)
#define LEX_SYMBOL(t, num) ops->symbol(t,num)
#include "scriptfile_lexer.inc"
