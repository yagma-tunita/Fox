#ifndef FOX_EVALUATOR_H
#define FOX_EVALUATOR_H

#include "ast.h"
#include "environment.h"

Object eval(AstNode* node, Environment* env);
void eval_program(ProgramNode* prog, Environment* env);

#endif