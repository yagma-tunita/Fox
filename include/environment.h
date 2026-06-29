#ifndef FOX_ENVIRONMENT_H
#define FOX_ENVIRONMENT_H

#include "type.h"
#include "ast.h"

/* ---- 变量条目 ---- */
typedef struct EnvEntry {
    char* name;
    Object      value;
    int         is_const;
    struct EnvEntry* next;
} EnvEntry;

/* ---- 函数条目 ---- */
typedef struct Function {
    char* name;
    ParamDef* params;
    int         param_count;
    Type* return_types;
    int         return_count;
    AstNode* body;          /* ProgramNode* */
    struct Function* next;
} Function;

/* ---- 环境 ---- */
typedef struct Environment {
    EnvEntry* head;          /* 变量 */
    Function* funcs;         /* 函数表 */
    struct Environment* parent; /* 父环境（用于作用域） */
} Environment;

/* ---- API ---- */
Environment* env_init(void);
void env_free(Environment* env);

/* 变量操作 */
void env_set(Environment* env, const char* name, Object value, int is_const);
Object* env_get(Environment* env, const char* name);
int env_is_const(Environment* env, const char* name);

/* 函数操作 */
void env_add_function(Environment* env, FuncDefNode* node);
Function* env_get_function(Environment* env, const char* name);

/* 作用域 */
Environment* env_push_scope(Environment* parent);
Environment* env_pop_scope(Environment* env);

#endif