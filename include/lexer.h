#ifndef FOX_LEXER_H
#define FOX_LEXER_H

#include "token.h"
#include <stdbool.h>

typedef struct Lexer 
{
    const char* source;
    const char* current;
    const char* end;
    int         line;
    int         col;
} Lexer;

bool lexer_init(Lexer* lexer, const char* source);
Token lexer_next_token(Lexer* lexer);
const char* token_kind_str(TokenKind kind);

#endif // FOX_LEXER_H