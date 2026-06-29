#include "lexer.h"
#include <ctype.h>
#include <string.h>
#include <stdio.h>

static unsigned char peek(const Lexer* lexer, int offset) {
    if (lexer->current + offset < lexer->end) {
        return (unsigned char)*(lexer->current + offset);
    }
    return '\0';
}

static char advance(Lexer* lexer) {
    if (lexer->current >= lexer->end) return '\0';
    char c = *lexer->current++;
    if (c == '\n') {
        lexer->line++;
        lexer->col = 1;
    }
    else {
        lexer->col++;
    }
    return c;
}

static bool is_alpha(unsigned char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

static bool is_alnum(unsigned char c) {
    return is_alpha(c) || (c >= '0' && c <= '9');
}

static Token make_token(Lexer* lexer, TokenKind kind, const char* start, size_t length) {
    Token t;
    t.kind = kind;
    t.text = start;
    t.length = length;
    t.line = lexer->line;
    t.col = lexer->col - (int)length;
    return t;
}

static Token error_token(Lexer* lexer, const char* msg) {
    Token t;
    t.kind = TOKEN_ERROR;
    t.text = msg;
    t.length = strlen(msg);
    t.line = lexer->line;
    t.col = lexer->col;
    return t;
}

static void skip_whitespace_and_comments(Lexer* lexer) {
    while (1) {
        unsigned char c = peek(lexer, 0);
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            advance(lexer);
            continue;
        }
        if (c == '/' && peek(lexer, 1) == '/') {
            advance(lexer);
            advance(lexer);
            while (peek(lexer, 0) != '\n' && peek(lexer, 0) != '\0') {
                advance(lexer);
            }
            continue;
        }
        if (c == '/' && peek(lexer, 1) == '*') {
            advance(lexer);
            advance(lexer);
            while (1) {
                unsigned char c1 = peek(lexer, 0);
                if (c1 == '\0') break;
                if (c1 == '*' && peek(lexer, 1) == '/') {
                    advance(lexer);
                    advance(lexer);
                    break;
                }
                advance(lexer);
            }
            continue;
        }
        if (c == '#') {
            advance(lexer);
            while (peek(lexer, 0) != '\n' && peek(lexer, 0) != '\0') {
                advance(lexer);
            }
            continue;
        }
        break;
    }
}

bool lexer_init(Lexer* lexer, const char* source) {
    if (!source) return false;
    lexer->source = source;
    lexer->current = source;
    lexer->end = source + strlen(source);
    lexer->line = 1;
    lexer->col = 1;
    return true;
}

Token lexer_next_token(Lexer* lexer) {
    skip_whitespace_and_comments(lexer);

    const char* start = lexer->current;
    unsigned char c = peek(lexer, 0);

    if (c == '\0') {
        return make_token(lexer, TOKEN_EOF, start, 0);
    }

    if (isdigit((unsigned char)c)) {
        if (c == '0' && (peek(lexer, 1) == 'x' || peek(lexer, 1) == 'X')) {
            advance(lexer);
            advance(lexer);
            if (!isxdigit((unsigned char)peek(lexer, 0))) {
                return error_token(lexer, "Invalid hexadecimal literal");
            }
            while (isxdigit((unsigned char)peek(lexer, 0))) {
                advance(lexer);
            }
            size_t len = lexer->current - start;
            return make_token(lexer, TOKEN_NUMBER, start, len);
        }

        advance(lexer);
        while (isdigit((unsigned char)peek(lexer, 0))) advance(lexer);
        if (peek(lexer, 0) == '.' && isdigit((unsigned char)peek(lexer, 1))) {
            advance(lexer);
            while (isdigit((unsigned char)peek(lexer, 0))) advance(lexer);
        }
        size_t len = lexer->current - start;
        return make_token(lexer, TOKEN_NUMBER, start, len);
    }

    if (is_alpha(c)) {
        advance(lexer);
        while (is_alnum(peek(lexer, 0))) advance(lexer);
        size_t len = lexer->current - start;

#define MATCH_KEYWORD(word, kind) \
    (len == sizeof(word)-1 && memcmp(start, word, len) == 0)

        if (MATCH_KEYWORD("var", 0))      return make_token(lexer, TOKEN_VAR, start, len);
        if (MATCH_KEYWORD("const", 0))    return make_token(lexer, TOKEN_CONST, start, len);
        if (MATCH_KEYWORD("func", 0))     return make_token(lexer, TOKEN_FUNC, start, len);
        if (MATCH_KEYWORD("return", 0))   return make_token(lexer, TOKEN_RETURN, start, len);
        if (MATCH_KEYWORD("if", 0))       return make_token(lexer, TOKEN_IF, start, len);
        if (MATCH_KEYWORD("else", 0))     return make_token(lexer, TOKEN_ELSE, start, len);
        if (MATCH_KEYWORD("then", 0))     return make_token(lexer, TOKEN_THEN, start, len);
        if (MATCH_KEYWORD("while", 0))    return make_token(lexer, TOKEN_WHILE, start, len);
        if (MATCH_KEYWORD("count", 0))    return make_token(lexer, TOKEN_COUNT, start, len);
        if (MATCH_KEYWORD("size", 0))     return make_token(lexer, TOKEN_SIZE, start, len);
        if (MATCH_KEYWORD("int", 0))      return make_token(lexer, TOKEN_INT, start, len);
        if (MATCH_KEYWORD("lint", 0))     return make_token(lexer, TOKEN_LINT, start, len);
        if (MATCH_KEYWORD("half", 0))     return make_token(lexer, TOKEN_HALF, start, len);
        if (MATCH_KEYWORD("byte", 0))     return make_token(lexer, TOKEN_BYTE, start, len);
        if (MATCH_KEYWORD("cbyte", 0))    return make_token(lexer, TOKEN_CBYTE, start, len);
        if (MATCH_KEYWORD("f32", 0))      return make_token(lexer, TOKEN_F32, start, len);
        if (MATCH_KEYWORD("f64", 0))      return make_token(lexer, TOKEN_F64, start, len);
        if (MATCH_KEYWORD("bool", 0))     return make_token(lexer, TOKEN_BOOL, start, len);
        if (MATCH_KEYWORD("nl", 0))       return make_token(lexer, TOKEN_NL, start, len);
        if (MATCH_KEYWORD("true", 0))     return make_token(lexer, TOKEN_TRUE, start, len);
        if (MATCH_KEYWORD("false", 0))    return make_token(lexer, TOKEN_FALSE, start, len);
        if (MATCH_KEYWORD("ary", 0))      return make_token(lexer, TOKEN_ARY, start, len);

#undef MATCH_KEYWORD
        return make_token(lexer, TOKEN_IDENTIFIER, start, len);
    }

    unsigned char next = peek(lexer, 1);

    if (c == '+' && next == '=') { advance(lexer); advance(lexer); return make_token(lexer, TOKEN_PLUS_ASSIGN, start, 2); }
    if (c == '-' && next == '=') { advance(lexer); advance(lexer); return make_token(lexer, TOKEN_MINUS_ASSIGN, start, 2); }
    if (c == '*' && next == '=') { advance(lexer); advance(lexer); return make_token(lexer, TOKEN_STAR_ASSIGN, start, 2); }
    if (c == '/' && next == '=') { advance(lexer); advance(lexer); return make_token(lexer, TOKEN_SLASH_ASSIGN, start, 2); }
    if (c == '%' && next == '=') { advance(lexer); advance(lexer); return make_token(lexer, TOKEN_MOD_ASSIGN, start, 2); }
    if (c == '&' && next == '=') { advance(lexer); advance(lexer); return make_token(lexer, TOKEN_AND_ASSIGN, start, 2); }
    if (c == '|' && next == '=') { advance(lexer); advance(lexer); return make_token(lexer, TOKEN_OR_ASSIGN, start, 2); }
    if (c == '^' && next == '=') { advance(lexer); advance(lexer); return make_token(lexer, TOKEN_XOR_ASSIGN, start, 2); }

    if (c == '<' && next == '<') {
        advance(lexer);
        advance(lexer);
        if (peek(lexer, 0) == '=') {
            advance(lexer);
            return make_token(lexer, TOKEN_LSHIFT_ASSIGN, start, 3);
        }
        return make_token(lexer, TOKEN_LSHIFT, start, 2);
    }
    if (c == '>' && next == '>') {
        advance(lexer);
        advance(lexer);
        if (peek(lexer, 0) == '=') {
            advance(lexer);
            return make_token(lexer, TOKEN_RSHIFT_ASSIGN, start, 3);
        }
        return make_token(lexer, TOKEN_RSHIFT, start, 2);
    }

    if (c == '=' && next == '=') { advance(lexer); advance(lexer); return make_token(lexer, TOKEN_EQ, start, 2); }
    if (c == '!' && next == '=') { advance(lexer); advance(lexer); return make_token(lexer, TOKEN_NE, start, 2); }
    if (c == '<' && next == '=') { advance(lexer); advance(lexer); return make_token(lexer, TOKEN_LE, start, 2); }
    if (c == '>' && next == '=') { advance(lexer); advance(lexer); return make_token(lexer, TOKEN_GE, start, 2); }

    if (c == '&' && next == '&') { advance(lexer); advance(lexer); return make_token(lexer, TOKEN_AND_AND, start, 2); }
    if (c == '|' && next == '|') { advance(lexer); advance(lexer); return make_token(lexer, TOKEN_OR_OR, start, 2); }

    if (c == '+' && next == '+') { advance(lexer); advance(lexer); return make_token(lexer, TOKEN_INC, start, 2); }
    if (c == '-' && next == '-') { advance(lexer); advance(lexer); return make_token(lexer, TOKEN_DEC, start, 2); }

    advance(lexer);
    switch (c) {
    case '+': return make_token(lexer, TOKEN_PLUS, start, 1);
    case '-': return make_token(lexer, TOKEN_MINUS, start, 1);
    case '*': return make_token(lexer, TOKEN_STAR, start, 1);
    case '/': return make_token(lexer, TOKEN_SLASH, start, 1);
    case '%': return make_token(lexer, TOKEN_MOD, start, 1);
    case '<': return make_token(lexer, TOKEN_LT, start, 1);
    case '>': return make_token(lexer, TOKEN_GT, start, 1);
    case '&': return make_token(lexer, TOKEN_AND, start, 1);
    case '|': return make_token(lexer, TOKEN_OR, start, 1);
    case '^': return make_token(lexer, TOKEN_XOR, start, 1);
    case '!': return make_token(lexer, TOKEN_NOT, start, 1);
    case '~': return make_token(lexer, TOKEN_TILDE, start, 1);
    case '=': return make_token(lexer, TOKEN_ASSIGN, start, 1);
    case '.': return make_token(lexer, TOKEN_DOT, start, 1);
    case ',': return make_token(lexer, TOKEN_COMMA, start, 1);
    case ';': return make_token(lexer, TOKEN_SEMICOLON, start, 1);
    case ':': return make_token(lexer, TOKEN_COLON, start, 1);
    case '?': return make_token(lexer, TOKEN_QUESTION, start, 1);
    case '(': return make_token(lexer, TOKEN_LPAREN, start, 1);
    case ')': return make_token(lexer, TOKEN_RPAREN, start, 1);
    case '[': return make_token(lexer, TOKEN_LBRACKET, start, 1);
    case ']': return make_token(lexer, TOKEN_RBRACKET, start, 1);
    case '{': return make_token(lexer, TOKEN_LBRACE, start, 1);
    case '}': return make_token(lexer, TOKEN_RBRACE, start, 1);
    case '@': return make_token(lexer, TOKEN_AT, start, 1);
    default:
        return error_token(lexer, "Illegal character");
    }
}

const char* token_kind_str(TokenKind kind) {
#define T(k) case k: return #k
    switch (kind) {
        T(TOKEN_IDENTIFIER);
        T(TOKEN_NUMBER);
        T(TOKEN_VAR);
        T(TOKEN_CONST);
        T(TOKEN_FUNC);
        T(TOKEN_RETURN);
        T(TOKEN_IF);
        T(TOKEN_ELSE);
        T(TOKEN_THEN);
        T(TOKEN_WHILE);
        T(TOKEN_COUNT);
        T(TOKEN_SIZE);
        T(TOKEN_INT);
        T(TOKEN_LINT);
        T(TOKEN_HALF);
        T(TOKEN_BYTE);
        T(TOKEN_CBYTE);
        T(TOKEN_F32);
        T(TOKEN_F64);
        T(TOKEN_BOOL);
        T(TOKEN_NL);
        T(TOKEN_TRUE);
        T(TOKEN_FALSE);
        T(TOKEN_ARY);
        T(TOKEN_PLUS);
        T(TOKEN_MINUS);
        T(TOKEN_STAR);
        T(TOKEN_SLASH);
        T(TOKEN_MOD);
        T(TOKEN_LT);
        T(TOKEN_GT);
        T(TOKEN_AND);
        T(TOKEN_OR);
        T(TOKEN_XOR);
        T(TOKEN_NOT);
        T(TOKEN_TILDE);
        T(TOKEN_ASSIGN);
        T(TOKEN_PLUS_ASSIGN);
        T(TOKEN_MINUS_ASSIGN);
        T(TOKEN_STAR_ASSIGN);
        T(TOKEN_SLASH_ASSIGN);
        T(TOKEN_MOD_ASSIGN);
        T(TOKEN_AND_ASSIGN);
        T(TOKEN_OR_ASSIGN);
        T(TOKEN_XOR_ASSIGN);
        T(TOKEN_LSHIFT_ASSIGN);
        T(TOKEN_RSHIFT_ASSIGN);
        T(TOKEN_LSHIFT);
        T(TOKEN_RSHIFT);
        T(TOKEN_DOT);
        T(TOKEN_COMMA);
        T(TOKEN_SEMICOLON);
        T(TOKEN_COLON);
        T(TOKEN_QUESTION);
        T(TOKEN_LPAREN);
        T(TOKEN_RPAREN);
        T(TOKEN_LBRACKET);
        T(TOKEN_RBRACKET);
        T(TOKEN_LBRACE);
        T(TOKEN_RBRACE);
        T(TOKEN_INC);
        T(TOKEN_DEC);
        T(TOKEN_EQ);
        T(TOKEN_NE);
        T(TOKEN_LE);
        T(TOKEN_GE);
        T(TOKEN_AND_AND);
        T(TOKEN_OR_OR);
        T(TOKEN_AT);
        T(TOKEN_EOF);
        T(TOKEN_ERROR);
    default: return "UNKNOWN";
    }
#undef T
}