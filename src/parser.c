#define _CRT_SECURE_NO_WARNINGS 1

#include "parser.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- 安全内存分配 ---- */
static void* safe_malloc(size_t size) {
    void* ptr = malloc(size);
    if (!ptr) {
        fprintf(stderr, "Fatal error: memory allocation failed (%zu bytes)\n", size);
        exit(1);
    }
    return ptr;
}

static void* safe_realloc(void* ptr, size_t new_size) {
    void* new_ptr = realloc(ptr, new_size);
    if (!new_ptr && new_size > 0) {
        fprintf(stderr, "Fatal error: memory reallocation failed (%zu bytes)\n", new_size);
        exit(1);
    }
    return new_ptr;
}

/* ---- 向前查看一个 token（不消费） ---- */
static TokenKind parser_peek_next_token_kind(Parser* parser) {
    Lexer temp = parser->lexer;
    Token next = lexer_next_token(&temp);
    return next.kind;
}

/* ---- 解析器辅助 ---- */
static void parser_advance(Parser* parser) {
    parser->current_token = lexer_next_token(&parser->lexer);
    if (parser->current_token.kind == TOKEN_ERROR) {
        parser->had_error = 1;
        fprintf(stderr, "Lexer error: %.*s at line %d col %d\n",
            (int)parser->current_token.length,
            parser->current_token.text,
            parser->current_token.line,
            parser->current_token.col);
    }
}

static TokenKind parser_peek(Parser* parser) {
    return parser->current_token.kind;
}

static int parser_match(Parser* parser, TokenKind kind) {
    if (parser_peek(parser) == kind) {
        parser_advance(parser);
        return 1;
    }
    return 0;
}

static void parser_expect(Parser* parser, TokenKind kind, const char* msg) {
    if (!parser_match(parser, kind)) {
        parser->had_error = 1;
        fprintf(stderr, "Syntax error (line %d, col %d): expected %s, got '%.*s'\n",
            parser->current_token.line,
            parser->current_token.col,
            msg,
            (int)parser->current_token.length,
            parser->current_token.text);
    }
}

static char* copy_identifier(const char* start, size_t len) {
    char* s = (char*)safe_malloc(len + 1);
    memcpy(s, start, len);
    s[len] = '\0';
    return s;
}

/* ---- AST 节点工厂 ---- */
static NumberNode* make_number_node(double value) {
    NumberNode* node = (NumberNode*)safe_malloc(sizeof(NumberNode));
    node->type = AST_NUMBER;
    node->value = value;
    return node;
}

static BoolNode* make_bool_node(int value) {
    BoolNode* node = (BoolNode*)safe_malloc(sizeof(BoolNode));
    node->type = AST_BOOL;
    node->value = value;
    return node;
}

static IdentifierNode* make_identifier_node(const char* start, size_t len) {
    IdentifierNode* node = (IdentifierNode*)safe_malloc(sizeof(IdentifierNode));
    node->type = AST_IDENTIFIER;
    node->name = copy_identifier(start, len);
    return node;
}

static NLNode* make_nl_node(void) {
    NLNode* node = (NLNode*)safe_malloc(sizeof(NLNode));
    node->type = AST_NL;
    return node;
}

static UnaryNode* make_unary_node(TokenKind op, int is_postfix, AstNode* operand) {
    UnaryNode* node = (UnaryNode*)safe_malloc(sizeof(UnaryNode));
    node->type = AST_UNARY;
    node->op = op;
    node->is_postfix = is_postfix;
    node->operand = operand;
    return node;
}

static BinaryNode* make_binary_node(AstNode* left, TokenKind op, AstNode* right) {
    BinaryNode* node = (BinaryNode*)safe_malloc(sizeof(BinaryNode));
    node->type = AST_BINARY;
    node->op = op;
    node->left = left;
    node->right = right;
    return node;
}

static ArrayConcatNode* make_array_concat_node(AstNode* left, AstNode* right) {
    ArrayConcatNode* node = (ArrayConcatNode*)safe_malloc(sizeof(ArrayConcatNode));
    node->type = AST_ARRAY_CONCAT;
    node->left = left;
    node->right = right;
    return node;
}

static MemberNode* make_member_node(AstNode* object, int kind) {
    MemberNode* node = (MemberNode*)safe_malloc(sizeof(MemberNode));
    node->type = AST_MEMBER;
    node->object = object;
    node->kind = kind;
    return node;
}

static IndexNode* make_index_node(AstNode* array, AstNode* index, int is_lvalue) {
    IndexNode* node = (IndexNode*)safe_malloc(sizeof(IndexNode));
    node->type = AST_INDEX;
    node->array = array;
    node->index = index;
    node->is_lvalue = is_lvalue;
    return node;
}

static IndexAssignNode* make_index_assign_node(AstNode* array, AstNode* index, AstNode* value) {
    IndexAssignNode* node = (IndexAssignNode*)safe_malloc(sizeof(IndexAssignNode));
    node->type = AST_INDEX_ASSIGN;
    node->array = array;
    node->index = index;
    node->value = value;
    return node;
}

static CastNode* make_cast_node(Type target_type, Type elem_type, AstNode* cap,
    int is_dyn, AstNode* expr) {
    CastNode* node = (CastNode*)safe_malloc(sizeof(CastNode));
    node->type = AST_CAST;
    node->target_type = target_type;
    node->element_type = elem_type;
    node->capacity_expr = cap;
    node->is_dynamic = is_dyn;
    node->expr = expr;
    return node;
}

static ArrayLiteralNode* make_array_literal_node(Type elem_type, AstNode** elems, int count) {
    ArrayLiteralNode* node = (ArrayLiteralNode*)safe_malloc(sizeof(ArrayLiteralNode));
    node->type = AST_ARRAY_LITERAL;
    node->element_type = elem_type;
    node->elements = elems;
    node->count = count;
    return node;
}

static DeclarationNode* make_declaration_node(int is_const, Type var_type, Type elem_type,
    AstNode* cap, int is_dyn,
    const char* name, size_t len, AstNode* init) {
    DeclarationNode* node = (DeclarationNode*)safe_malloc(sizeof(DeclarationNode));
    node->type = AST_DECLARATION;
    node->is_const = is_const;
    node->var_type = var_type;
    node->element_type = elem_type;
    node->capacity_expr = cap;
    node->is_dynamic = is_dyn;
    node->name = copy_identifier(name, len);
    node->init_expr = init;
    return node;
}

static AssignmentNode* make_assignment_node(const char* name, size_t len, AstNode* value) {
    AssignmentNode* node = (AssignmentNode*)safe_malloc(sizeof(AssignmentNode));
    node->type = AST_ASSIGNMENT;
    node->name = copy_identifier(name, len);
    node->value_expr = value;
    return node;
}

static MultiAssignNode* make_multi_assign_node(char** names, int name_count, AstNode* value) {
    MultiAssignNode* node = (MultiAssignNode*)safe_malloc(sizeof(MultiAssignNode));
    node->type = AST_MULTI_ASSIGN;
    node->names = names;
    node->name_count = name_count;
    node->value_expr = value;
    return node;
}

static ReturnNode* make_return_node(AstNode** exprs, int expr_count) {
    ReturnNode* node = (ReturnNode*)safe_malloc(sizeof(ReturnNode));
    node->type = AST_RETURN;
    node->exprs = exprs;
    node->expr_count = expr_count;
    return node;
}

/* 修改：接受已分配的 name，不再内部复制 */
static FuncDefNode* make_func_def_node(char* name, ParamDef* params, int param_count,
    Type* return_types, int return_count, AstNode* body) {
    FuncDefNode* node = (FuncDefNode*)safe_malloc(sizeof(FuncDefNode));
    node->type = AST_FUNC_DEF;
    node->name = name;              /* 直接持有调用者分配的字符串 */
    node->params = params;
    node->param_count = param_count;
    node->return_types = return_types;
    node->return_count = return_count;
    node->body = body;
    return node;
}

/* 修改：接受已分配的 name，不再内部复制 */
static CallNode* make_call_node(char* name, AstNode** args, int arg_count) {
    CallNode* node = (CallNode*)safe_malloc(sizeof(CallNode));
    node->type = AST_FUNC_CALL;
    node->name = name;              /* 直接持有调用者分配的字符串 */
    node->args = args;
    node->arg_count = arg_count;
    return node;
}

static IfNode* make_if_node(AstNode* cond, AstNode* then_body, AstNode* else_body) {
    IfNode* node = (IfNode*)safe_malloc(sizeof(IfNode));
    node->type = AST_IF;
    node->condition = cond;
    node->then_body = then_body;
    node->else_body = else_body;
    return node;
}

static WhileNode* make_while_node(AstNode* cond, AstNode* body) {
    WhileNode* node = (WhileNode*)safe_malloc(sizeof(WhileNode));
    node->type = AST_WHILE;
    node->condition = cond;
    node->body = body;
    return node;
}

static CountNode* make_count_node(AstNode* count_expr, AstNode* body) {
    CountNode* node = (CountNode*)safe_malloc(sizeof(CountNode));
    node->type = AST_COUNT;
    node->count_expr = count_expr;
    node->body = body;
    return node;
}

static void program_add_statement(ProgramNode* prog, AstNode* stmt) {
    if (prog->statement_count >= prog->capacity) {
        prog->capacity = prog->capacity == 0 ? 4 : prog->capacity * 2;
        AstNode** new_statements = (AstNode**)safe_realloc(prog->statements,
            sizeof(AstNode*) * prog->capacity);
        prog->statements = new_statements;
    }
    prog->statements[prog->statement_count++] = stmt;
}

/* ---- 前向声明 ---- */
static AstNode* parse_expression(Parser* parser);
static AstNode* parse_statement(Parser* parser);
static ProgramNode* parse_block(Parser* parser);
static AstNode* parse_func_def(Parser* parser);
static AstNode* parse_return(Parser* parser);
static AstNode* parse_declaration(Parser* parser);
static AstNode* parse_if(Parser* parser);
static AstNode* parse_while(Parser* parser);
static AstNode* parse_count(Parser* parser);

/* ---- 类型解析 ---- */
static Type parse_type(Parser* parser) {
    TokenKind kind = parser_peek(parser);
    switch (kind) {
    case TOKEN_INT:   parser_advance(parser); return INT;
    case TOKEN_LINT:  parser_advance(parser); return LINT;
    case TOKEN_HALF:  parser_advance(parser); return HALF;
    case TOKEN_BYTE:  parser_advance(parser); return BYTE;
    case TOKEN_CBYTE: parser_advance(parser); return CBYTE;
    case TOKEN_F32:   parser_advance(parser); return F32;
    case TOKEN_F64:   parser_advance(parser); return F64;
    case TOKEN_BOOL:  parser_advance(parser); return BOOL;
    case TOKEN_NL:    parser_advance(parser); return NL;
    default:
        return INFER;
    }
}

/* ---- 数组类型解析 ---- */
static Type parse_array_type(Parser* parser, char** out_name, Type* out_elem_type, AstNode** out_cap) {
    parser_expect(parser, TOKEN_ARY, "'ary'");

    Token name_tok = parser->current_token;
    if (name_tok.kind != TOKEN_IDENTIFIER) {
        parser->had_error = 1;
        fprintf(stderr, "Syntax error: expected array name after 'ary'\n");
        return INFER;
    }
    parser_advance(parser);
    *out_name = copy_identifier(name_tok.text, name_tok.length);

    Type elem = parse_type(parser);
    if (elem == INFER) {
        parser->had_error = 1;
        fprintf(stderr, "Syntax error: expected element type for array\n");
        return INFER;
    }
    *out_elem_type = elem;

    AstNode* cap = NULL;
    if (parser_match(parser, TOKEN_COLON)) {
        cap = parse_expression(parser);
    }
    *out_cap = cap;

    return ARY;
}

/* ---- 参数解析 ---- */
static ParamDef* parse_params(Parser* parser, int* count) {
    ParamDef* params = NULL;
    int capacity = 0;
    *count = 0;

    while (parser_peek(parser) != TOKEN_LBRACE &&
        parser_peek(parser) != TOKEN_OR &&
        parser_peek(parser) != TOKEN_EOF) {
        Type param_type = parse_type(parser);
        if (param_type == INFER) {
            parser->had_error = 1;
            fprintf(stderr, "Syntax error: expected parameter type\n");
            return params;
        }
        Token name_tok = parser->current_token;
        if (name_tok.kind != TOKEN_IDENTIFIER) {
            parser->had_error = 1;
            fprintf(stderr, "Syntax error: expected parameter name\n");
            return params;
        }
        parser_advance(parser);

        if (*count >= capacity) {
            capacity = capacity == 0 ? 4 : capacity * 2;
            params = (ParamDef*)safe_realloc(params, capacity * sizeof(ParamDef));
        }
        params[*count].name = copy_identifier(name_tok.text, name_tok.length);
        params[*count].type = param_type;
        (*count)++;

        if (parser_peek(parser) == TOKEN_COMMA) {
            parser_advance(parser);
        }
        else {
            break;
        }
    }
    return params;
}

/* ---- 返回类型解析 ---- */
static Type* parse_return_types(Parser* parser, int* count) {
    Type* types = NULL;
    int capacity = 0;
    *count = 0;

    if (parser_peek(parser) == TOKEN_LBRACE) {
        return NULL;
    }

    while (parser_peek(parser) != TOKEN_LBRACE && parser_peek(parser) != TOKEN_EOF) {
        Type t = parse_type(parser);
        if (t == INFER) {
            parser->had_error = 1;
            fprintf(stderr, "Syntax error: expected return type\n");
            return types;
        }
        if (*count >= capacity) {
            capacity = capacity == 0 ? 4 : capacity * 2;
            types = (Type*)safe_realloc(types, capacity * sizeof(Type));
        }
        types[*count] = t;
        (*count)++;

        if (parser_peek(parser) == TOKEN_COMMA) {
            parser_advance(parser);
        }
        else {
            break;
        }
    }
    return types;
}

/* ---- 表达式解析 ---- */
static AstNode* parse_primary(Parser* parser) {
    Token tok = parser->current_token;

    if (tok.kind == TOKEN_NUMBER) {
        parser_advance(parser);
        double val;
        if (tok.text[0] == '0' && (tok.text[1] == 'x' || tok.text[1] == 'X')) {
            unsigned int hex_val;
            sscanf(tok.text, "%x", &hex_val);
            val = (double)hex_val;
        }
        else {
            sscanf(tok.text, "%lf", &val);
        }
        return (AstNode*)make_number_node(val);
    }

    if (tok.kind == TOKEN_TRUE) {
        parser_advance(parser);
        return (AstNode*)make_bool_node(1);
    }
    if (tok.kind == TOKEN_FALSE) {
        parser_advance(parser);
        return (AstNode*)make_bool_node(0);
    }

    if (tok.kind == TOKEN_NL) {
        parser_advance(parser);
        return (AstNode*)make_nl_node();
    }

    if (tok.kind == TOKEN_LPAREN) {
        parser_advance(parser);
        AstNode* expr = parse_expression(parser);
        parser_expect(parser, TOKEN_RPAREN, "')'");
        return expr;
    }

    if (tok.kind == TOKEN_LBRACE) {
        parser_advance(parser);
        AstNode** elements = NULL;
        int count = 0;
        int capacity = 0;

        while (parser_peek(parser) != TOKEN_RBRACE && parser_peek(parser) != TOKEN_EOF) {
            AstNode* elem = parse_expression(parser);
            if (!elem) break;
            if (count >= capacity) {
                capacity = capacity == 0 ? 4 : capacity * 2;
                elements = (AstNode**)safe_realloc(elements, sizeof(AstNode*) * capacity);
            }
            elements[count++] = elem;
            if (parser_peek(parser) == TOKEN_COMMA) {
                parser_advance(parser);
            }
            else {
                break;
            }
        }
        parser_expect(parser, TOKEN_RBRACE, "'}'");
        return (AstNode*)make_array_literal_node(INFER, elements, count);
    }

    if (tok.kind == TOKEN_IDENTIFIER) {
        parser_advance(parser);
        if (parser_peek(parser) == TOKEN_LPAREN) {
            parser_advance(parser);
            AstNode** args = NULL;
            int arg_count = 0;
            int cap = 0;

            while (parser_peek(parser) != TOKEN_RPAREN && parser_peek(parser) != TOKEN_EOF) {
                AstNode* arg = parse_expression(parser);
                if (!arg) break;
                if (arg_count >= cap) {
                    cap = cap == 0 ? 4 : cap * 2;
                    args = (AstNode**)safe_realloc(args, sizeof(AstNode*) * cap);
                }
                args[arg_count++] = arg;
                if (parser_peek(parser) == TOKEN_COMMA) {
                    parser_advance(parser);
                }
                else {
                    break;
                }
            }
            parser_expect(parser, TOKEN_RPAREN, "')'");
            char* func_name = copy_identifier(tok.text, tok.length);
            return (AstNode*)make_call_node(func_name, args, arg_count);
        }
        return (AstNode*)make_identifier_node(tok.text, tok.length);
    }

    parser->had_error = 1;
    fprintf(stderr, "Syntax error: expected number, bool, identifier, '(' or '{', got '%.*s'\n",
        (int)tok.length, tok.text);
    return NULL;
}

static AstNode* parse_postfix(Parser* parser) {
    AstNode* node = parse_primary(parser);
    if (!node) return NULL;

    while (1) {
        TokenKind op = parser_peek(parser);

        if (op == TOKEN_INC || op == TOKEN_DEC) {
            if (node->type != AST_IDENTIFIER && node->type != AST_INDEX) {
                parser->had_error = 1;
                fprintf(stderr, "Syntax error: ++/-- only allowed on variables or array indices\n");
                return node;
            }
            parser_advance(parser);
            node = (AstNode*)make_unary_node(op, 1, node);
            continue;
        }

        if (op == TOKEN_DOT) {
            parser_advance(parser);
            Token next = parser->current_token;
            if (next.kind != TOKEN_SIZE) {
                parser->had_error = 1;
                fprintf(stderr, "Syntax error: expected 'size' after '.'\n");
                return node;
            }
            parser_advance(parser);
            node = (AstNode*)make_member_node(node, 0);
            continue;
        }

        if (op == TOKEN_LBRACKET) {
            parser_advance(parser);
            AstNode* index = parse_expression(parser);
            parser_expect(parser, TOKEN_RBRACKET, "']'");
            node = (AstNode*)make_index_node(node, index, 1);
            continue;
        }

        break;
    }

    return node;
}

static AstNode* parse_unary(Parser* parser) {
    TokenKind op = parser_peek(parser);

    // 强制类型转换： (类型) 表达式
    if (op == TOKEN_LPAREN) {
        // 保存状态以便回退
        Lexer saved_lexer = parser->lexer;
        Token saved_token = parser->current_token;
        int saved_error = parser->had_error;

        parser_advance(parser);
        Type target_type = parse_type(parser);
        if (target_type != INFER && parser_peek(parser) == TOKEN_RPAREN) {
            // 确实是类型转换
            parser_advance(parser);
            AstNode* operand = parse_unary(parser); // 递归解析操作数
            Type elem_type = INFER;
            AstNode* cap = NULL;
            int is_dyn = 0;
            if (target_type == ARY) {
                parser->had_error = 1;
                fprintf(stderr, "Syntax error: array cast not supported\n");
                return NULL;
            }
            return (AstNode*)make_cast_node(target_type, elem_type, cap, is_dyn, operand);
        }
        else {
            // 不是类型转换，回退
            parser->lexer = saved_lexer;
            parser->current_token = saved_token;
            parser->had_error = saved_error;
            return parse_postfix(parser);
        }
    }

    if (op == TOKEN_PLUS || op == TOKEN_MINUS ||
        op == TOKEN_NOT || op == TOKEN_TILDE ||
        op == TOKEN_INC || op == TOKEN_DEC) {
        parser_advance(parser);
        AstNode* operand = parse_unary(parser);
        return (AstNode*)make_unary_node(op, 0, operand);
    }

    return parse_postfix(parser);
}

static AstNode* parse_multiplicative(Parser* parser) {
    AstNode* left = parse_unary(parser);
    if (!left) return NULL;
    while (parser_peek(parser) == TOKEN_STAR ||
        parser_peek(parser) == TOKEN_SLASH ||
        parser_peek(parser) == TOKEN_MOD) {
        TokenKind op = parser_peek(parser);
        parser_advance(parser);
        AstNode* right = parse_unary(parser);
        if (!right) return left;
        left = (AstNode*)make_binary_node(left, op, right);
    }
    return left;
}

static AstNode* parse_additive(Parser* parser) {
    AstNode* left = parse_multiplicative(parser);
    if (!left) return NULL;
    while (parser_peek(parser) == TOKEN_PLUS || parser_peek(parser) == TOKEN_MINUS) {
        TokenKind op = parser_peek(parser);
        parser_advance(parser);
        AstNode* right = parse_multiplicative(parser);
        if (!right) return left;
        if (op == TOKEN_PLUS) {
            left = (AstNode*)make_array_concat_node(left, right);
        }
        else {
            left = (AstNode*)make_binary_node(left, TOKEN_MINUS, right);
        }
    }
    return left;
}

static AstNode* parse_shift(Parser* parser) {
    AstNode* left = parse_additive(parser);
    if (!left) return NULL;
    while (parser_peek(parser) == TOKEN_LSHIFT || parser_peek(parser) == TOKEN_RSHIFT) {
        TokenKind op = parser_peek(parser);
        parser_advance(parser);
        AstNode* right = parse_additive(parser);
        if (!right) return left;
        left = (AstNode*)make_binary_node(left, op, right);
    }
    return left;
}

static AstNode* parse_comparison(Parser* parser) {
    AstNode* left = parse_shift(parser);
    if (!left) return NULL;
    while (parser_peek(parser) == TOKEN_LT || parser_peek(parser) == TOKEN_GT ||
        parser_peek(parser) == TOKEN_LE || parser_peek(parser) == TOKEN_GE ||
        parser_peek(parser) == TOKEN_EQ || parser_peek(parser) == TOKEN_NE) {
        TokenKind op = parser_peek(parser);
        parser_advance(parser);
        AstNode* right = parse_shift(parser);
        if (!right) return left;
        left = (AstNode*)make_binary_node(left, op, right);
    }
    return left;
}

static AstNode* parse_bitwise_and(Parser* parser) {
    AstNode* left = parse_comparison(parser);
    if (!left) return NULL;
    while (parser_peek(parser) == TOKEN_AND) {
        parser_advance(parser);
        AstNode* right = parse_comparison(parser);
        if (!right) return left;
        left = (AstNode*)make_binary_node(left, TOKEN_AND, right);
    }
    return left;
}

static AstNode* parse_bitwise_xor(Parser* parser) {
    AstNode* left = parse_bitwise_and(parser);
    if (!left) return NULL;
    while (parser_peek(parser) == TOKEN_XOR) {
        parser_advance(parser);
        AstNode* right = parse_bitwise_and(parser);
        if (!right) return left;
        left = (AstNode*)make_binary_node(left, TOKEN_XOR, right);
    }
    return left;
}

static AstNode* parse_bitwise_or(Parser* parser) {
    AstNode* left = parse_bitwise_xor(parser);
    if (!left) return NULL;
    while (parser_peek(parser) == TOKEN_OR) {
        parser_advance(parser);
        AstNode* right = parse_bitwise_xor(parser);
        if (!right) return left;
        left = (AstNode*)make_binary_node(left, TOKEN_OR, right);
    }
    return left;
}

static AstNode* parse_logical_and(Parser* parser) {
    AstNode* left = parse_bitwise_or(parser);
    if (!left) return NULL;
    while (parser_peek(parser) == TOKEN_AND_AND) {
        parser_advance(parser);
        AstNode* right = parse_bitwise_or(parser);
        if (!right) return left;
        left = (AstNode*)make_binary_node(left, TOKEN_AND_AND, right);
    }
    return left;
}

static AstNode* parse_logical_or(Parser* parser) {
    AstNode* left = parse_logical_and(parser);
    if (!left) return NULL;
    while (parser_peek(parser) == TOKEN_OR_OR) {
        parser_advance(parser);
        AstNode* right = parse_logical_and(parser);
        if (!right) return left;
        left = (AstNode*)make_binary_node(left, TOKEN_OR_OR, right);
    }
    return left;
}

static AstNode* parse_expression(Parser* parser) {
    return parse_logical_or(parser);
}

/* ---- 语句解析 ---- */
static ProgramNode* parse_block(Parser* parser) {
    if (!parser_match(parser, TOKEN_LBRACE)) {
        parser->had_error = 1;
        fprintf(stderr, "Syntax error: expected '{'\n");
        return NULL;
    }

    ProgramNode* block = (ProgramNode*)safe_malloc(sizeof(ProgramNode));
    block->type = AST_PROGRAM;
    block->statements = NULL;
    block->statement_count = 0;
    block->capacity = 0;

    while (parser_peek(parser) != TOKEN_RBRACE && parser_peek(parser) != TOKEN_EOF) {
        AstNode* stmt = parse_statement(parser);
        if (stmt) {
            program_add_statement(block, stmt);
        }

        if (parser->had_error) {
            while (parser_peek(parser) != TOKEN_SEMICOLON &&
                parser_peek(parser) != TOKEN_RBRACE &&
                parser_peek(parser) != TOKEN_EOF) {
                parser_advance(parser);
            }
            if (parser_peek(parser) == TOKEN_SEMICOLON) {
                parser_advance(parser);
            }
            parser->had_error = 0;
        }
    }

    if (parser_peek(parser) == TOKEN_RBRACE) {
        parser_advance(parser);
    }
    else {
        parser->had_error = 1;
        fprintf(stderr, "Syntax error: expected '}' to close block\n");
        while (parser_peek(parser) != TOKEN_RBRACE && parser_peek(parser) != TOKEN_EOF) {
            parser_advance(parser);
        }
        if (parser_peek(parser) == TOKEN_RBRACE) {
            parser_advance(parser);
        }
    }

    return block;
}

static AstNode* parse_statement(Parser* parser) {
    TokenKind kind = parser_peek(parser);

    switch (kind) {
    case TOKEN_FUNC:
        return parse_func_def(parser);

    case TOKEN_RETURN:
        return parse_return(parser);

    case TOKEN_VAR:
    case TOKEN_CONST:
        return parse_declaration(parser);

    case TOKEN_IDENTIFIER: {
        Token tok = parser->current_token;
        parser_advance(parser);

        if (parser_peek(parser) == TOKEN_INC || parser_peek(parser) == TOKEN_DEC) {
            TokenKind op = parser_peek(parser);
            parser_advance(parser);
            parser_expect(parser, TOKEN_SEMICOLON, "';'");
            AstNode* ident = (AstNode*)make_identifier_node(tok.text, tok.length);
            return (AstNode*)make_unary_node(op, 1, ident);
        }

        if (parser_peek(parser) == TOKEN_LBRACKET) {
            parser_advance(parser);
            AstNode* index = parse_expression(parser);
            parser_expect(parser, TOKEN_RBRACKET, "']'");

            if (parser_peek(parser) == TOKEN_ASSIGN) {
                parser_advance(parser);
                AstNode* value = parse_expression(parser);
                parser_expect(parser, TOKEN_SEMICOLON, "';'");
                AstNode* array = (AstNode*)make_identifier_node(tok.text, tok.length);
                return (AstNode*)make_index_assign_node(array, index, value);
            }
            else {
                parser->had_error = 1;
                fprintf(stderr, "Syntax error: expected assignment after array index\n");
                return NULL;
            }
        }

        TokenKind op = parser_peek(parser);

        if (op == TOKEN_ASSIGN ||
            op == TOKEN_PLUS_ASSIGN || op == TOKEN_MINUS_ASSIGN ||
            op == TOKEN_STAR_ASSIGN || op == TOKEN_SLASH_ASSIGN ||
            op == TOKEN_MOD_ASSIGN || op == TOKEN_AND_ASSIGN ||
            op == TOKEN_OR_ASSIGN || op == TOKEN_XOR_ASSIGN ||
            op == TOKEN_LSHIFT_ASSIGN || op == TOKEN_RSHIFT_ASSIGN) {

            parser_advance(parser);

            if (op == TOKEN_ASSIGN) {
                AstNode* value = parse_expression(parser);
                parser_expect(parser, TOKEN_SEMICOLON, "';'");
                return (AstNode*)make_assignment_node(tok.text, tok.length, value);
            }
            else {
                AstNode* right = parse_expression(parser);
                parser_expect(parser, TOKEN_SEMICOLON, "';'");

                TokenKind binary_op;
                switch (op) {
                case TOKEN_PLUS_ASSIGN:  binary_op = TOKEN_PLUS; break;
                case TOKEN_MINUS_ASSIGN: binary_op = TOKEN_MINUS; break;
                case TOKEN_STAR_ASSIGN:  binary_op = TOKEN_STAR; break;
                case TOKEN_SLASH_ASSIGN: binary_op = TOKEN_SLASH; break;
                case TOKEN_MOD_ASSIGN:   binary_op = TOKEN_MOD; break;
                case TOKEN_AND_ASSIGN:   binary_op = TOKEN_AND; break;
                case TOKEN_OR_ASSIGN:    binary_op = TOKEN_OR; break;
                case TOKEN_XOR_ASSIGN:   binary_op = TOKEN_XOR; break;
                case TOKEN_LSHIFT_ASSIGN: binary_op = TOKEN_LSHIFT; break;
                case TOKEN_RSHIFT_ASSIGN: binary_op = TOKEN_RSHIFT; break;
                default: binary_op = TOKEN_PLUS; break;
                }

                AstNode* left = (AstNode*)make_identifier_node(tok.text, tok.length);
                AstNode* binary = (AstNode*)make_binary_node(left, binary_op, right);
                return (AstNode*)make_assignment_node(tok.text, tok.length, binary);
            }
        }

        parser->had_error = 1;
        fprintf(stderr, "Syntax error: standalone identifier not allowed as statement\n");
        return NULL;
    }

    case TOKEN_IF:
        return parse_if(parser);

    case TOKEN_WHILE:
        return parse_while(parser);

    case TOKEN_COUNT:
        return parse_count(parser);

    case TOKEN_LBRACE:
        return (AstNode*)parse_block(parser);

    default:
        fprintf(stderr, "Syntax error: invalid statement start, token kind=%s, text='%.*s'\n",
            token_kind_str(kind), (int)parser->current_token.length, parser->current_token.text);
        parser->had_error = 1;
        return NULL;
    }
}

/* ---- 函数定义 ---- */
static AstNode* parse_func_def(Parser* parser) {
    parser_match(parser, TOKEN_FUNC);

    Token name_tok = parser->current_token;
    if (name_tok.kind != TOKEN_IDENTIFIER) {
        parser->had_error = 1;
        fprintf(stderr, "Syntax error: expected function name\n");
        return NULL;
    }
    parser_advance(parser);

    parser_expect(parser, TOKEN_COLON, "':'");

    int param_count = 0;
    ParamDef* params = NULL;
    Type* return_types = NULL;
    int return_count = 0;

    TokenKind current = parser_peek(parser);
    int has_params = 0;

    if (current == TOKEN_INT || current == TOKEN_LINT || current == TOKEN_HALF ||
        current == TOKEN_BYTE || current == TOKEN_CBYTE || current == TOKEN_F32 ||
        current == TOKEN_F64 || current == TOKEN_BOOL || current == TOKEN_NL ||
        current == TOKEN_ARY) {
        TokenKind next = parser_peek_next_token_kind(parser);
        if (next == TOKEN_IDENTIFIER) {
            has_params = 1;
        }
    }

    if (has_params) {
        params = parse_params(parser, &param_count);
        if (parser_peek(parser) == TOKEN_OR) {
            parser_advance(parser);
            return_types = parse_return_types(parser, &return_count);
        }
    }
    else {
        if (parser_peek(parser) == TOKEN_OR) {
            parser_advance(parser);
            return_types = parse_return_types(parser, &return_count);
        }
        else if (parser_peek(parser) != TOKEN_LBRACE) {
            parser->had_error = 1;
            fprintf(stderr, "Syntax error: expected '|' or '{' after ':' in function definition\n");
            while (parser_peek(parser) != TOKEN_OR &&
                parser_peek(parser) != TOKEN_LBRACE &&
                parser_peek(parser) != TOKEN_EOF) {
                parser_advance(parser);
            }
            if (parser_peek(parser) == TOKEN_OR) {
                parser_advance(parser);
                return_types = parse_return_types(parser, &return_count);
            }
        }
    }

    if (parser_peek(parser) != TOKEN_LBRACE) {
        parser->had_error = 1;
        fprintf(stderr, "Syntax error: function body must be a block\n");
        while (parser_peek(parser) != TOKEN_LBRACE && parser_peek(parser) != TOKEN_EOF) {
            parser_advance(parser);
        }
    }
    AstNode* body = (AstNode*)parse_block(parser);
    if (!body) {
        parser->had_error = 1;
        return NULL;
    }

    /* 复制函数名 */
    char* func_name = copy_identifier(name_tok.text, name_tok.length);
    return (AstNode*)make_func_def_node(func_name, params, param_count,
        return_types, return_count, body);
}

/* ---- return 语句 ---- */
static AstNode* parse_return(Parser* parser) {
    parser_match(parser, TOKEN_RETURN);

    AstNode** exprs = NULL;
    int expr_count = 0;
    int capacity = 0;

    if (parser_peek(parser) != TOKEN_SEMICOLON) {
        while (1) {
            AstNode* expr = parse_expression(parser);
            if (!expr) break;
            if (expr_count >= capacity) {
                capacity = capacity == 0 ? 4 : capacity * 2;
                exprs = (AstNode**)safe_realloc(exprs, sizeof(AstNode*) * capacity);
            }
            exprs[expr_count++] = expr;
            if (parser_peek(parser) == TOKEN_COMMA) {
                parser_advance(parser);
            }
            else {
                break;
            }
        }
    }

    parser_expect(parser, TOKEN_SEMICOLON, "';'");
    return (AstNode*)make_return_node(exprs, expr_count);
}

/* ---- if 语句 ---- */
static AstNode* parse_if(Parser* parser) {
    parser_match(parser, TOKEN_IF);
    parser_expect(parser, TOKEN_LPAREN, "'('");
    AstNode* cond = parse_expression(parser);
    parser_expect(parser, TOKEN_RPAREN, "')'");
    parser_expect(parser, TOKEN_THEN, "'then'");

    if (parser_peek(parser) != TOKEN_LBRACE) {
        parser->had_error = 1;
        fprintf(stderr, "Syntax error: 'then' must be followed by '{'\n");
        return NULL;
    }
    AstNode* then_body = (AstNode*)parse_block(parser);

    AstNode* else_body = NULL;
    if (parser_peek(parser) == TOKEN_ELSE) {
        parser_advance(parser);
        parser_expect(parser, TOKEN_THEN, "'then'");
        if (parser_peek(parser) != TOKEN_LBRACE) {
            parser->had_error = 1;
            fprintf(stderr, "Syntax error: 'else' must be followed by '{'\n");
            return NULL;
        }
        else_body = (AstNode*)parse_block(parser);
    }

    return (AstNode*)make_if_node(cond, then_body, else_body);
}

/* ---- while 循环 ---- */
static AstNode* parse_while(Parser* parser) {
    parser_match(parser, TOKEN_WHILE);
    AstNode* cond = parse_expression(parser);

    if (parser_peek(parser) != TOKEN_LBRACE) {
        parser->had_error = 1;
        fprintf(stderr, "Syntax error: while body must be '{' wrapped\n");
        return NULL;
    }
    AstNode* body = (AstNode*)parse_block(parser);

    return (AstNode*)make_while_node(cond, body);
}

/* ---- count 计数循环 ---- */
static AstNode* parse_count(Parser* parser) {
    parser_match(parser, TOKEN_COUNT);
    AstNode* count_expr = parse_expression(parser);
    parser_expect(parser, TOKEN_COLON, "':'");

    if (parser_peek(parser) != TOKEN_LBRACE) {
        parser->had_error = 1;
        fprintf(stderr, "Syntax error: count body must be '{' wrapped\n");
        return NULL;
    }
    AstNode* body = (AstNode*)parse_block(parser);

    return (AstNode*)make_count_node(count_expr, body);
}

/* ---- 声明 ---- */
static AstNode* parse_declaration(Parser* parser) {
    int is_const = 0;
    if (parser_peek(parser) == TOKEN_CONST) {
        is_const = 1;
        parser_advance(parser);
    }
    else if (parser_peek(parser) == TOKEN_VAR) {
        parser_advance(parser);
    }
    else {
        parser->had_error = 1;
        return NULL;
    }

    Type var_type = INFER;
    Type elem_type = INFER;
    AstNode* cap = NULL;
    char* name = NULL;

    if (parser_peek(parser) == TOKEN_ARY) {
        var_type = parse_array_type(parser, &name, &elem_type, &cap);
        if (var_type != ARY) {
            parser->had_error = 1;
            return NULL;
        }
    }
    else {
        var_type = parse_type(parser);
        Token name_tok = parser->current_token;
        if (name_tok.kind != TOKEN_IDENTIFIER) {
            parser->had_error = 1;
            fprintf(stderr, "Syntax error: expected variable name\n");
            return NULL;
        }
        parser_advance(parser);
        name = copy_identifier(name_tok.text, name_tok.length);
    }

    if (!name) {
        parser->had_error = 1;
        return NULL;
    }

    AstNode* init = NULL;
    if (parser_match(parser, TOKEN_ASSIGN)) {
        init = parse_expression(parser);
    }
    else {
        if (is_const) {
            parser->had_error = 1;
            fprintf(stderr, "Syntax error: const '%s' must be initialized\n", name);
            free(name);
            return NULL;
        }
    }

    parser_expect(parser, TOKEN_SEMICOLON, "';'");

    DeclarationNode* node = make_declaration_node(is_const, var_type, elem_type,
        cap, (is_const == 0), name, strlen(name), init);
    free(name);
    return (AstNode*)node;
}

bool parser_init(Parser* parser, const char* source) {
    if (!lexer_init(&parser->lexer, source)) return false;
    parser->had_error = 0;
    parser->last_array_elem_type = INFER;
    parser->last_array_capacity = NULL;
    parser->last_array_is_dynamic = 0;
    parser_advance(parser);
    return true;
}

ProgramNode* parse_program(Parser* parser) {
    ProgramNode* prog = (ProgramNode*)safe_malloc(sizeof(ProgramNode));
    prog->type = AST_PROGRAM;
    prog->statements = NULL;
    prog->statement_count = 0;
    prog->capacity = 0;

    while (parser_peek(parser) != TOKEN_EOF) {
        AstNode* stmt = parse_statement(parser);
        if (stmt) program_add_statement(prog, stmt);
        if (parser->had_error) {
            while (parser_peek(parser) != TOKEN_SEMICOLON &&
                parser_peek(parser) != TOKEN_RBRACE &&
                parser_peek(parser) != TOKEN_EOF) {
                parser_advance(parser);
            }
            if (parser_peek(parser) == TOKEN_SEMICOLON) parser_advance(parser);
            parser->had_error = 0;
        }
    }
    return prog;
}

/* ---- AST 打印 ---- */
static void print_indent(int indent) {
    for (int i = 0; i < indent; ++i) printf("  ");
}

const char* type_to_str(Type t) {
    switch (t) {
    case INT:   return "int";
    case LINT:  return "lint";
    case HALF:  return "half";
    case BYTE:  return "byte";
    case CBYTE: return "cbyte";
    case F32:   return "f32";
    case F64:   return "f64";
    case BOOL:  return "bool";
    case NL:    return "nl";
    case ARY:   return "ary";
    default:    return "infer";
    }
}

static const char* op_to_str(TokenKind op) {
    switch (op) {
    case TOKEN_PLUS:      return "+";
    case TOKEN_MINUS:     return "-";
    case TOKEN_STAR:      return "*";
    case TOKEN_SLASH:     return "/";
    case TOKEN_MOD:       return "%";
    case TOKEN_EQ:        return "==";
    case TOKEN_NE:        return "!=";
    case TOKEN_LT:        return "<";
    case TOKEN_GT:        return ">";
    case TOKEN_LE:        return "<=";
    case TOKEN_GE:        return ">=";
    case TOKEN_AND:       return "&";
    case TOKEN_OR:        return "|";
    case TOKEN_XOR:       return "^";
    case TOKEN_LSHIFT:    return "<<";
    case TOKEN_RSHIFT:    return ">>";
    case TOKEN_AND_AND:   return "&&";
    case TOKEN_OR_OR:     return "||";
    case TOKEN_NOT:       return "!";
    case TOKEN_TILDE:     return "~";
    case TOKEN_INC:       return "++";
    case TOKEN_DEC:       return "--";
    default:              return "?";
    }
}

void print_ast(AstNode* node, int indent) {
    if (!node) return;

    switch (node->type) {
    case AST_PROGRAM: {
        ProgramNode* p = (ProgramNode*)node;
        printf("Program\n");
        for (int i = 0; i < p->statement_count; ++i) {
            print_indent(indent + 1);
            print_ast(p->statements[i], indent + 1);
        }
        break;
    }

    case AST_DECLARATION: {
        DeclarationNode* d = (DeclarationNode*)node;
        print_indent(indent);
        if (d->var_type == ARY) {
            printf("%s ary %s %s", d->is_const ? "const" : "var", d->name, type_to_str(d->element_type));
            if (d->capacity_expr) {
                printf(" : ");
                print_ast(d->capacity_expr, 0);
            }
            printf(" = ");
            if (d->init_expr) print_ast(d->init_expr, 0);
            else printf("nl");
        }
        else {
            printf("%s %s %s = ",
                d->is_const ? "const" : "var",
                type_to_str(d->var_type),
                d->name);
            if (d->init_expr) print_ast(d->init_expr, 0);
            else printf("nl");
        }
        printf("\n");
        break;
    }

    case AST_ASSIGNMENT: {
        AssignmentNode* a = (AssignmentNode*)node;
        print_indent(indent);
        printf("%s = ", a->name);
        print_ast(a->value_expr, 0);
        printf("\n");
        break;
    }

    case AST_MULTI_ASSIGN: {
        MultiAssignNode* m = (MultiAssignNode*)node;
        print_indent(indent);
        for (int i = 0; i < m->name_count; i++) {
            printf("%s", m->names[i]);
            if (i < m->name_count - 1) printf(", ");
        }
        printf(" = ");
        print_ast(m->value_expr, 0);
        printf("\n");
        break;
    }

    case AST_NUMBER: {
        NumberNode* n = (NumberNode*)node;
        printf("%g", n->value);
        break;
    }

    case AST_BOOL: {
        BoolNode* b = (BoolNode*)node;
        printf("%s", b->value ? "true" : "false");
        break;
    }

    case AST_IDENTIFIER: {
        IdentifierNode* i = (IdentifierNode*)node;
        printf("%s", i->name);
        break;
    }

    case AST_BINARY: {
        BinaryNode* b = (BinaryNode*)node;
        printf("(");
        print_ast(b->left, 0);
        printf(" %s ", op_to_str(b->op));
        print_ast(b->right, 0);
        printf(")");
        break;
    }

    case AST_ARRAY_CONCAT: {
        ArrayConcatNode* c = (ArrayConcatNode*)node;
        printf("(");
        print_ast(c->left, 0);
        printf(" + ");
        print_ast(c->right, 0);
        printf(")");
        break;
    }

    case AST_UNARY: {
        UnaryNode* u = (UnaryNode*)node;
        const char* op_str = op_to_str(u->op);
        if (u->is_postfix) {
            print_ast(u->operand, 0);
            printf("%s", op_str);
        }
        else {
            printf("%s", op_str);
            print_ast(u->operand, 0);
        }
        break;
    }

    case AST_MEMBER: {
        MemberNode* m = (MemberNode*)node;
        print_ast(m->object, 0);
        if (m->kind == 0) printf(".size");
        break;
    }

    case AST_INDEX: {
        IndexNode* in = (IndexNode*)node;
        print_ast(in->array, 0);
        printf("[");
        print_ast(in->index, 0);
        printf("]");
        break;
    }

    case AST_INDEX_ASSIGN: {
        IndexAssignNode* in = (IndexAssignNode*)node;
        print_ast(in->array, 0);
        printf("[");
        print_ast(in->index, 0);
        printf("] = ");
        print_ast(in->value, 0);
        break;
    }

    case AST_CAST: {
        CastNode* c = (CastNode*)node;
        printf("(");
        print_ast(c->expr, 0);
        printf(" as %s)", type_to_str(c->target_type));
        break;
    }

    case AST_ARRAY_LITERAL: {
        ArrayLiteralNode* a = (ArrayLiteralNode*)node;
        printf("{");
        for (int i = 0; i < a->count; ++i) {
            print_ast(a->elements[i], 0);
            if (i < a->count - 1) printf(", ");
        }
        printf("}");
        break;
    }

    case AST_NL: {
        printf("nl");
        break;
    }

    case AST_FUNC_DEF: {
        FuncDefNode* f = (FuncDefNode*)node;
        print_indent(indent);
        printf("func %s: ", f->name);
        for (int i = 0; i < f->param_count; i++) {
            printf("%s %s", type_to_str(f->params[i].type), f->params[i].name);
            if (i < f->param_count - 1) printf(", ");
        }
        if (f->return_count > 0) {
            printf(" | ");
            for (int i = 0; i < f->return_count; i++) {
                printf("%s", type_to_str(f->return_types[i]));
                if (i < f->return_count - 1) printf(", ");
            }
        }
        else {
            printf(" | void");
        }
        printf("\n");
        print_ast(f->body, indent + 1);
        break;
    }

    case AST_RETURN: {
        ReturnNode* r = (ReturnNode*)node;
        print_indent(indent);
        printf("return");
        for (int i = 0; i < r->expr_count; i++) {
            printf(" ");
            print_ast(r->exprs[i], 0);
            if (i < r->expr_count - 1) printf(", ");
        }
        printf("\n");
        break;
    }

    case AST_FUNC_CALL: {
        CallNode* c = (CallNode*)node;
        printf("%s(", c->name);
        for (int i = 0; i < c->arg_count; i++) {
            print_ast(c->args[i], 0);
            if (i < c->arg_count - 1) printf(", ");
        }
        printf(")");
        break;
    }

    case AST_IF: {
        IfNode* i = (IfNode*)node;
        print_indent(indent);
        printf("if (");
        print_ast(i->condition, 0);
        printf(") then\n");
        print_ast(i->then_body, indent + 1);
        if (i->else_body) {
            print_indent(indent);
            printf("else then\n");
            print_ast(i->else_body, indent + 1);
        }
        break;
    }

    case AST_WHILE: {
        WhileNode* w = (WhileNode*)node;
        print_indent(indent);
        printf("while ");
        print_ast(w->condition, 0);
        printf("\n");
        print_ast(w->body, indent + 1);
        break;
    }

    case AST_COUNT: {
        CountNode* c = (CountNode*)node;
        print_indent(indent);
        printf("count ");
        print_ast(c->count_expr, 0);
        printf(" :\n");
        print_ast(c->body, indent + 1);
        break;
    }

    default:
        print_indent(indent);
        printf("Unknown node\n");
        break;
    }
}

/* ---- AST 释放 ---- */
void free_ast(AstNode* node) {
    if (!node) return;

    switch (node->type) {
    case AST_PROGRAM: {
        ProgramNode* p = (ProgramNode*)node;
        for (int i = 0; i < p->statement_count; ++i) {
            free_ast(p->statements[i]);
        }
        free(p->statements);
        free(p);
        break;
    }

    case AST_DECLARATION: {
        DeclarationNode* d = (DeclarationNode*)node;
        free(d->name);
        free_ast(d->init_expr);
        free_ast(d->capacity_expr);
        free(d);
        break;
    }

    case AST_ASSIGNMENT: {
        AssignmentNode* a = (AssignmentNode*)node;
        free(a->name);
        free_ast(a->value_expr);
        free(a);
        break;
    }

    case AST_MULTI_ASSIGN: {
        MultiAssignNode* m = (MultiAssignNode*)node;
        for (int i = 0; i < m->name_count; i++) {
            free(m->names[i]);
        }
        free(m->names);
        free_ast(m->value_expr);
        free(m);
        break;
    }

    case AST_NUMBER:
    case AST_BOOL:
    case AST_NL:
        free(node);
        break;

    case AST_IDENTIFIER: {
        IdentifierNode* i = (IdentifierNode*)node;
        free(i->name);
        free(i);
        break;
    }

    case AST_BINARY: {
        BinaryNode* b = (BinaryNode*)node;
        free_ast(b->left);
        free_ast(b->right);
        free(b);
        break;
    }

    case AST_ARRAY_CONCAT: {
        ArrayConcatNode* c = (ArrayConcatNode*)node;
        free_ast(c->left);
        free_ast(c->right);
        free(c);
        break;
    }

    case AST_UNARY: {
        UnaryNode* u = (UnaryNode*)node;
        free_ast(u->operand);
        free(u);
        break;
    }

    case AST_MEMBER: {
        MemberNode* m = (MemberNode*)node;
        free_ast(m->object);
        free(m);
        break;
    }

    case AST_INDEX: {
        IndexNode* in = (IndexNode*)node;
        free_ast(in->array);
        free_ast(in->index);
        free(in);
        break;
    }

    case AST_INDEX_ASSIGN: {
        IndexAssignNode* in = (IndexAssignNode*)node;
        free_ast(in->array);
        free_ast(in->index);
        free_ast(in->value);
        free(in);
        break;
    }

    case AST_CAST: {
        CastNode* c = (CastNode*)node;
        free_ast(c->expr);
        free_ast(c->capacity_expr);
        free(c);
        break;
    }

    case AST_IF: {
        IfNode* i = (IfNode*)node;
        free_ast(i->condition);
        free_ast(i->then_body);
        free_ast(i->else_body);
        free(i);
        break;
    }

    case AST_WHILE: {
        WhileNode* w = (WhileNode*)node;
        free_ast(w->condition);
        free_ast(w->body);
        free(w);
        break;
    }

    case AST_COUNT: {
        CountNode* c = (CountNode*)node;
        free_ast(c->count_expr);
        free_ast(c->body);
        free(c);
        break;
    }

    case AST_ARRAY_LITERAL: {
        ArrayLiteralNode* a = (ArrayLiteralNode*)node;
        for (int i = 0; i < a->count; ++i) {
            free_ast(a->elements[i]);
        }
        free(a->elements);
        free(a);
        break;
    }

    case AST_FUNC_DEF: {
        FuncDefNode* f = (FuncDefNode*)node;
        free(f->name);               /* 现在由这里释放 */
        for (int i = 0; i < f->param_count; i++) {
            free(f->params[i].name);
        }
        free(f->params);
        free(f->return_types);
        free_ast(f->body);
        free(f);
        break;
    }

    case AST_RETURN: {
        ReturnNode* r = (ReturnNode*)node;
        for (int i = 0; i < r->expr_count; i++) {
            free_ast(r->exprs[i]);
        }
        free(r->exprs);
        free(r);
        break;
    }

    case AST_FUNC_CALL: {
        CallNode* c = (CallNode*)node;
        free(c->name);               /* 现在由这里释放 */
        for (int i = 0; i < c->arg_count; i++) {
            free_ast(c->args[i]);
        }
        free(c->args);
        free(c);
        break;
    }

    default:
        free(node);
        break;
    }
}