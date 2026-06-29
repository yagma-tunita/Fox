#ifndef FOX_TOKEN_H
#define FOX_TOKEN_H

#include "type.h"
#include <stddef.h>

typedef enum {
    // ---- 字面量与标识符 ----
    TOKEN_IDENTIFIER,
    TOKEN_NUMBER,

    // ---- 关键字 ----
    TOKEN_VAR,
    TOKEN_CONST,
    TOKEN_IF,
    TOKEN_ELSE,
    TOKEN_THEN,
    TOKEN_WHILE,
    TOKEN_COUNT,
    TOKEN_SIZE,
    TOKEN_INT,
    TOKEN_LINT,
    TOKEN_HALF,
    TOKEN_BYTE,
    TOKEN_CBYTE,
    TOKEN_F32,
    TOKEN_F64,
    TOKEN_BOOL,
    TOKEN_NL,
    TOKEN_TRUE,
    TOKEN_FALSE,
    TOKEN_ARY,
    TOKEN_FUNC,
    TOKEN_RETURN,

    // ---- 赋值运算符 ----
    TOKEN_ASSIGN,
    TOKEN_PLUS_ASSIGN,
    TOKEN_MINUS_ASSIGN,
    TOKEN_STAR_ASSIGN,
    TOKEN_SLASH_ASSIGN,
    TOKEN_MOD_ASSIGN,
    TOKEN_AND_ASSIGN,
    TOKEN_OR_ASSIGN,
    TOKEN_XOR_ASSIGN,
    TOKEN_LSHIFT_ASSIGN,
    TOKEN_RSHIFT_ASSIGN,

    // ---- 位移运算符 ----
    TOKEN_LSHIFT,
    TOKEN_RSHIFT,

    // ---- 单字符运算符 / 标点 ----
    TOKEN_PLUS,
    TOKEN_MINUS,
    TOKEN_STAR,
    TOKEN_SLASH,
    TOKEN_MOD,
    TOKEN_LT,
    TOKEN_GT,
    TOKEN_AND,
    TOKEN_OR,
    TOKEN_XOR,
    TOKEN_NOT,
    TOKEN_TILDE,
    TOKEN_DOT,
    TOKEN_COMMA,
    TOKEN_SEMICOLON,
    TOKEN_COLON,
    TOKEN_QUESTION,
    TOKEN_LPAREN,
    TOKEN_RPAREN,
    TOKEN_LBRACKET,
    TOKEN_RBRACKET,
    TOKEN_LBRACE,
    TOKEN_RBRACE,

    // ---- 双字符运算符 ----
    TOKEN_INC,
    TOKEN_DEC,
    TOKEN_EQ,
    TOKEN_NE,
    TOKEN_LE,
    TOKEN_GE,
    TOKEN_AND_AND,
    TOKEN_OR_OR,

    // ---- 自定义符号 ----
    TOKEN_AT,

    // ---- 特殊 ----
    TOKEN_EOF,
    TOKEN_ERROR

} TokenKind;

typedef struct {
    TokenKind   kind;
    const char* text;
    size_t      length;
    int         line;
    int         col;
} Token;

#endif