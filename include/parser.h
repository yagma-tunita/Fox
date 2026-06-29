#ifndef FOX_PARSER_H
#define FOX_PARSER_H

#include "ast.h"
#include "lexer.h"
#include <stdbool.h>

typedef struct {
    Lexer   lexer;
    Token   current_token;
    int     had_error;
    Type    last_array_elem_type;
    AstNode* last_array_capacity;
    int     last_array_is_dynamic;
} Parser;

bool parser_init(Parser* parser, const char* source);
ProgramNode* parse_program(Parser* parser);
void print_ast(AstNode* node, int indent);
void free_ast(AstNode* node);
const char* type_to_str(Type t); 

#endif