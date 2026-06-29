#ifndef FOX_AST_H
#define FOX_AST_H

#include "type.h"
#include "token.h"
#include <stddef.h>

typedef enum {
    AST_PROGRAM,
    AST_DECLARATION,
    AST_ASSIGNMENT,
    AST_MULTI_ASSIGN,
    AST_NUMBER,
    AST_BOOL,
    AST_IDENTIFIER,
    AST_BINARY,
    AST_UNARY,
    AST_IF,
    AST_WHILE,
    AST_COUNT,
    AST_CAST,
    AST_ARRAY_LITERAL,
    AST_NL,
    AST_MEMBER,
    AST_INDEX,
    AST_INDEX_ASSIGN,
    AST_ARRAY_CONCAT,
    AST_FUNC_DEF,
    AST_RETURN,
    AST_FUNC_CALL
} AstNodeType;

typedef struct AstNode {
    AstNodeType type;
} AstNode;

typedef struct {
    AstNodeType type;
    AstNode** statements;
    int         statement_count;
    int         capacity;
} ProgramNode;

typedef struct {
    AstNodeType type;
    int         is_const;
    Type        var_type;
    Type        element_type;
    AstNode* capacity_expr;
    int         is_dynamic;
    char* name;
    AstNode* init_expr;
} DeclarationNode;

/* ---- 赋值节点（单变量） ---- */
typedef struct {
    AstNodeType type;
    char* name;
    AstNode* value_expr;
} AssignmentNode;

/* ---- 多变量赋值：a, b, c = f(); ---- */
typedef struct {
    AstNodeType type;       /* AST_MULTI_ASSIGN */
    char** names;      /* 变量名数组 */
    int         name_count;
    AstNode* value_expr; /* 右侧表达式（必须返回数组） */
} MultiAssignNode;

typedef struct {
    AstNodeType type;
    double      value;
} NumberNode;

typedef struct {
    AstNodeType type;
    int         value;
} BoolNode;

typedef struct {
    AstNodeType type;
    char* name;
} IdentifierNode;

typedef struct {
    AstNodeType type;
    TokenKind   op;
    AstNode* left;
    AstNode* right;
} BinaryNode;

typedef struct {
    AstNodeType type;
    TokenKind   op;
    int         is_postfix;
    AstNode* operand;
} UnaryNode;

typedef struct {
    AstNodeType type;
    AstNode* condition;
    AstNode* then_body;
    AstNode* else_body;
} IfNode;

typedef struct {
    AstNodeType type;
    AstNode* condition;
    AstNode* body;
} WhileNode;

typedef struct {
    AstNodeType type;
    AstNode* count_expr;
    AstNode* body;
} CountNode;

typedef struct {
    AstNodeType type;
    Type        target_type;
    Type        element_type;
    AstNode* capacity_expr;
    int         is_dynamic;
    AstNode* expr;
} CastNode;

typedef struct {
    AstNodeType type;
    Type        element_type;
    AstNode** elements;
    int         count;
} ArrayLiteralNode;

typedef struct {
    AstNodeType type;
} NLNode;

/* a.size 成员访问 */
typedef struct {
    AstNodeType type;
    AstNode* object;
    int         kind;
} MemberNode;

/* a[0] 索引访问（只读） */
typedef struct {
    AstNodeType type;
    AstNode* array;
    AstNode* index;
    int         is_lvalue;
} IndexNode;

/* a[0] = 10 索引赋值 */
typedef struct {
    AstNodeType type;
    AstNode* array;
    AstNode* index;
    AstNode* value;
} IndexAssignNode;

/* 数组拼接 */
typedef struct {
    AstNodeType type;
    AstNode* left;
    AstNode* right;
} ArrayConcatNode;

/* ---- 函数相关 ----
 * 参数定义
 */
typedef struct ParamDef {
    char* name;
    Type  type;
} ParamDef;

/* 函数定义节点 */
typedef struct {
    AstNodeType type;          /* AST_FUNC_DEF */
    char* name;
    ParamDef* params;
    int         param_count;
    Type* return_types;  /* 返回类型数组，void 用 NL 表示 */
    int         return_count;  /* 0 表示 void */
    AstNode* body;          /* ProgramNode* */
} FuncDefNode;

/* 返回语句节点 */
typedef struct {
    AstNodeType type;          /* AST_RETURN */
    AstNode** exprs;         /* 返回值表达式列表 */
    int         expr_count;    /* 0 表示 return;（无返回值） */
} ReturnNode;

/* 函数调用节点 */
typedef struct {
    AstNodeType type;          /* AST_FUNC_CALL */
    char* name;
    AstNode** args;
    int         arg_count;
} CallNode;

#endif