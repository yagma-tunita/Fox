#define _CRT_SECURE_NO_WARNINGS 1

#include "evaluator.h"
#include "memory.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
#include <setjmp.h>

/* ---- 外部声明（来自 parser.c） ---- */
extern const char* type_to_str(Type t);

/* ---- 用于 return 的非局部跳转（栈支持嵌套） ---- */
static jmp_buf* return_jmp_stack = NULL;
static int return_stack_size = 0;
static int return_stack_capacity = 0;
static Object return_value_obj;
static int has_returned = 0;

static void push_return_context(void) {
    if (return_stack_size >= return_stack_capacity) {
        return_stack_capacity = return_stack_capacity == 0 ? 4 : return_stack_capacity * 2;
        return_jmp_stack = (jmp_buf*)realloc(return_jmp_stack, return_stack_capacity * sizeof(jmp_buf));
        if (!return_jmp_stack) {
            fprintf(stderr, "Fatal: realloc failed for return stack\n");
            exit(1);
        }
    }
    return_stack_size++;
}

static void pop_return_context(void) {
    if (return_stack_size > 0) return_stack_size--;
}

static jmp_buf* current_return_jmp_buf(void) {
    if (return_stack_size == 0) return NULL;
    return &return_jmp_stack[return_stack_size - 1];
}

/* ---- 辅助函数 ---- */
static int is_truthy(Object obj) {
    if (obj.type == NL) return 0;
    if (obj.type == BOOL) return obj.value.b;
    if (obj.type == INT) return obj.value.i32 != 0;
    if (obj.type == LINT) return obj.value.i64 != 0;
    if (obj.type == HALF) return obj.value.i16 != 0;
    if (obj.type == BYTE || obj.type == CBYTE) return obj.value.i8 != 0;
    if (obj.type == F32) return obj.value.f32 != 0.0f;
    if (obj.type == F64) return obj.value.f64 != 0.0;
    return 1;
}

static Type promote_type(Type a, Type b) {
    static Type chain[] = { BYTE, CBYTE, HALF, INT, LINT, F32, F64 };
    int idx_a = -1, idx_b = -1;
    for (int i = 0; i < 7; i++) {
        if (chain[i] == a) idx_a = i;
        if (chain[i] == b) idx_b = i;
    }
    if (idx_a == -1) idx_a = 0;
    if (idx_b == -1) idx_b = 0;
    return (idx_a > idx_b) ? chain[idx_a] : chain[idx_b];
}

static Object cast_object(Object obj, Type target_type) {
    if (target_type == ARY) {
        if (obj.type == ARY) return obj;
        else {
            fprintf(stderr, "Cast error: cannot cast non-array to array\n");
            Object err = { .type = NL };
            return err;
        }
    }
    if (obj.type == target_type) return obj;

    Object result;
    result.type = target_type;
    double val = 0.0;
    switch (obj.type) {
    case INT:   val = (double)obj.value.i32; break;
    case LINT:  val = (double)obj.value.i64; break;
    case HALF:  val = (double)obj.value.i16; break;
    case BYTE:  val = (double)obj.value.i8; break;
    case CBYTE: val = (double)obj.value.i8; break;
    case F32:   val = (double)obj.value.f32; break;
    case F64:   val = obj.value.f64; break;
    case BOOL:  val = obj.value.b ? 1.0 : 0.0; break;
    case NL:    val = 0.0; break;
    default:    val = 0.0; break;
    }
    switch (target_type) {
    case INT:
        if (val > (double)INT32_MAX || val < (double)INT32_MIN) {
            fprintf(stderr, "Runtime warning: integer overflow in cast, clamping to INT32 range\n");
            val = (val > 0) ? (double)INT32_MAX : (double)INT32_MIN;
        }
        result.value.i32 = (int32_t)val;
        break;
    case LINT:
        if (val > (double)INT64_MAX || val < (double)INT64_MIN) {
            fprintf(stderr, "Runtime warning: integer overflow in cast, clamping to INT64 range\n");
            val = (val > 0) ? (double)INT64_MAX : (double)INT64_MIN;
        }
        result.value.i64 = (int64_t)val;
        break;
    case HALF:
        if (val > (double)INT16_MAX || val < (double)INT16_MIN) {
            fprintf(stderr, "Runtime warning: integer overflow in cast, clamping to INT16 range\n");
            val = (val > 0) ? (double)INT16_MAX : (double)INT16_MIN;
        }
        result.value.i16 = (int16_t)val;
        break;
    case BYTE:
    case CBYTE:
        if (val > (double)INT8_MAX || val < (double)INT8_MIN) {
            fprintf(stderr, "Runtime warning: integer overflow in cast, clamping to INT8 range\n");
            val = (val > 0) ? (double)INT8_MAX : (double)INT8_MIN;
        }
        result.value.i8 = (int8_t)val;
        break;
    case F32:
        result.value.f32 = (float)val;
        break;
    case F64:
        result.value.f64 = val;
        break;
    case BOOL:
        result.value.b = (val != 0.0);
        break;
    case NL:
        break;
    default:
        fprintf(stderr, "Cast error: cannot cast to type %d\n", target_type);
        result.type = NL;
        break;
    }
    return result;
}

static int64_t to_integer(Object obj) {
    Object tmp = cast_object(obj, LINT);
    return tmp.value.i64;
}

/* ---- 一元运算 ---- */
static Object eval_unary_op(TokenKind op, Object operand, int is_postfix) {
    if (op == TOKEN_PLUS) return operand;
    if (op == TOKEN_MINUS) {
        Object result = cast_object(operand, F64);
        result.value.f64 = -result.value.f64;
        return cast_object(result, operand.type);
    }
    if (op == TOKEN_NOT) {
        Object result;
        result.type = BOOL;
        result.value.b = !is_truthy(operand);
        return result;
    }
    if (op == TOKEN_TILDE) {
        int64_t v = to_integer(operand);
        v = ~v;
        return cast_object((Object) { .type = LINT, .value.i64 = v }, operand.type);
    }
    fprintf(stderr, "Unary operator not supported in eval_unary_op\n");
    Object err = { .type = NL };
    return err;
}

/* ---- 二元运算 ---- */
static Object eval_binary(BinaryNode* bin, Environment* env) {
    /* ---- 短路逻辑（优先处理） ---- */
    if (bin->op == TOKEN_AND_AND) {
        Object left = eval(bin->left, env);
        if (!is_truthy(left)) {
            Object result;
            result.type = BOOL;
            result.value.b = 0;
            return result;
        }
        Object right = eval(bin->right, env);
        Object result;
        result.type = BOOL;
        result.value.b = is_truthy(right);
        return result;
    }
    if (bin->op == TOKEN_OR_OR) {
        Object left = eval(bin->left, env);
        if (is_truthy(left)) {
            Object result;
            result.type = BOOL;
            result.value.b = 1;
            return result;
        }
        Object right = eval(bin->right, env);
        Object result;
        result.type = BOOL;
        result.value.b = is_truthy(right);
        return result;
    }

    /* ---- 非短路运算：正常求值左右操作数 ---- */
    Object left = eval(bin->left, env);
    Object right = eval(bin->right, env);

    if (left.type == NL) { left.type = INT; left.value.i32 = 0; }
    if (right.type == NL) { right.type = INT; right.value.i32 = 0; }

    Type result_type = promote_type(left.type, right.type);
    left = cast_object(left, result_type);
    right = cast_object(right, result_type);

    Object result;
    result.type = result_type;

    switch (bin->op) {
    case TOKEN_PLUS: {
        if (result_type == F32 || result_type == F64) {
            double v = (result_type == F32) ? (double)left.value.f32 + (double)right.value.f32 : left.value.f64 + right.value.f64;
            result = cast_object((Object) { .type = F64, .value.f64 = v }, result_type);
        }
        else {
            int64_t v = (int64_t)left.value.i32 + (int64_t)right.value.i32;
            result = cast_object((Object) { .type = LINT, .value.i64 = v }, result_type);
        }
        break;
    }
    case TOKEN_MINUS: {
        if (result_type == F32 || result_type == F64) {
            double v = (result_type == F32) ? (double)left.value.f32 - (double)right.value.f32 : left.value.f64 - right.value.f64;
            result = cast_object((Object) { .type = F64, .value.f64 = v }, result_type);
        }
        else {
            int64_t v = (int64_t)left.value.i32 - (int64_t)right.value.i32;
            result = cast_object((Object) { .type = LINT, .value.i64 = v }, result_type);
        }
        break;
    }
    case TOKEN_STAR: {
        if (result_type == F32 || result_type == F64) {
            double v = (result_type == F32) ? (double)left.value.f32 * (double)right.value.f32 : left.value.f64 * right.value.f64;
            result = cast_object((Object) { .type = F64, .value.f64 = v }, result_type);
        }
        else {
            int64_t v = (int64_t)left.value.i32 * (int64_t)right.value.i32;
            result = cast_object((Object) { .type = LINT, .value.i64 = v }, result_type);
        }
        break;
    }
    case TOKEN_SLASH: {
        if (result_type == F32 || result_type == F64) {
            double right_val = (result_type == F32) ? (double)right.value.f32 : right.value.f64;
            if (right_val == 0.0) {
                fprintf(stderr, "Runtime error: division by zero\n");
                result.type = NL;
                break;
            }
            double v = (result_type == F32) ? (double)left.value.f32 / right_val : left.value.f64 / right_val;
            result = cast_object((Object) { .type = F64, .value.f64 = v }, result_type);
        }
        else {
            int64_t left_val = (int64_t)left.value.i32;
            int64_t right_val = (int64_t)right.value.i32;
            if (right_val == 0) {
                fprintf(stderr, "Runtime error: integer division by zero\n");
                result.type = NL;
                break;
            }
            int64_t v = left_val / right_val;
            result = cast_object((Object) { .type = LINT, .value.i64 = v }, result_type);
        }
        break;
    }
    case TOKEN_MOD: {
        if (result_type == F32 || result_type == F64) {
            fprintf(stderr, "Runtime error: modulo requires integer operands\n");
            result.type = NL;
            break;
        }
        int64_t left_val = (int64_t)left.value.i32;
        int64_t right_val = (int64_t)right.value.i32;
        if (right_val == 0) {
            fprintf(stderr, "Runtime error: modulo by zero\n");
            result.type = NL;
            break;
        }
        int64_t v = left_val % right_val;
        result = cast_object((Object) { .type = LINT, .value.i64 = v }, result_type);
        break;
    }
    case TOKEN_EQ: {
        Object l = cast_object(left, F64);
        Object r = cast_object(right, F64);
        result.type = BOOL;
        result.value.b = (l.value.f64 == r.value.f64);
        break;
    }
    case TOKEN_NE: {
        Object l = cast_object(left, F64);
        Object r = cast_object(right, F64);
        result.type = BOOL;
        result.value.b = (l.value.f64 != r.value.f64);
        break;
    }
    case TOKEN_LT: {
        Object l = cast_object(left, F64);
        Object r = cast_object(right, F64);
        result.type = BOOL;
        result.value.b = (l.value.f64 < r.value.f64);
        break;
    }
    case TOKEN_GT: {
        Object l = cast_object(left, F64);
        Object r = cast_object(right, F64);
        result.type = BOOL;
        result.value.b = (l.value.f64 > r.value.f64);
        break;
    }
    case TOKEN_LE: {
        Object l = cast_object(left, F64);
        Object r = cast_object(right, F64);
        result.type = BOOL;
        result.value.b = (l.value.f64 <= r.value.f64);
        break;
    }
    case TOKEN_GE: {
        Object l = cast_object(left, F64);
        Object r = cast_object(right, F64);
        result.type = BOOL;
        result.value.b = (l.value.f64 >= r.value.f64);
        break;
    }
    case TOKEN_AND: {
        int64_t l = to_integer(left);
        int64_t r = to_integer(right);
        int64_t v = l & r;
        result = cast_object((Object) { .type = LINT, .value.i64 = v }, left.type);
        break;
    }
    case TOKEN_OR: {
        int64_t l = to_integer(left);
        int64_t r = to_integer(right);
        int64_t v = l | r;
        result = cast_object((Object) { .type = LINT, .value.i64 = v }, left.type);
        break;
    }
    case TOKEN_XOR: {
        int64_t l = to_integer(left);
        int64_t r = to_integer(right);
        int64_t v = l ^ r;
        result = cast_object((Object) { .type = LINT, .value.i64 = v }, left.type);
        break;
    }
    case TOKEN_LSHIFT: {
        int64_t l = to_integer(left);
        int64_t r = to_integer(right);
        int64_t v = l << r;
        result = cast_object((Object) { .type = LINT, .value.i64 = v }, left.type);
        break;
    }
    case TOKEN_RSHIFT: {
        int64_t l = to_integer(left);
        int64_t r = to_integer(right);
        int64_t v = l >> r;
        result = cast_object((Object) { .type = LINT, .value.i64 = v }, left.type);
        break;
    }
    default:
        fprintf(stderr, "Runtime error: unknown binary operator %d\n", bin->op);
        result.type = NL;
        break;
    }
    return result;
}

/* ---- 数组相关求值 ---- */
static Object eval_array_literal(ArrayLiteralNode* node, Environment* env) {
    Object result;
    result.type = NL;

    if (node->count == 0) {
        Ary* ary = (Ary*)malloc(sizeof(Ary));
        if (!ary) {
            fprintf(stderr, "Memory allocation failed for empty array\n");
            return result;
        }
        ary->element_type = INT;
        ary->length = 0;
        ary->capacity = 0;
        ary->data = NULL;
        result.type = ARY;
        result.value.ary = ary;
        return result;
    }

    Object* elements = (Object*)malloc(node->count * sizeof(Object));
    if (!elements) {
        fprintf(stderr, "Memory allocation failed for array elements\n");
        return result;
    }

    Type elem_type = INFER;
    for (int i = 0; i < node->count; ++i) {
        elements[i] = eval(node->elements[i], env);
        if (elements[i].type == NL) {
            elements[i].type = INT;
            elements[i].value.i32 = 0;
        }
        if (i == 0) {
            elem_type = elements[i].type;
        }
        else if (elem_type != elements[i].type) {
            elem_type = promote_type(elem_type, elements[i].type);
        }
    }

    for (int i = 0; i < node->count; ++i) {
        elements[i] = cast_object(elements[i], elem_type);
    }

    Ary* ary = (Ary*)malloc(sizeof(Ary));
    if (!ary) {
        fprintf(stderr, "Memory allocation failed for array\n");
        free(elements);
        return result;
    }
    ary->element_type = elem_type;
    ary->length = node->count;
    ary->capacity = node->count;
    ary->data = malloc(node->count * sizeof(Object));
    if (!ary->data) {
        fprintf(stderr, "Memory allocation failed for array data\n");
        free(ary);
        free(elements);
        return result;
    }
    memcpy(ary->data, elements, node->count * sizeof(Object));
    free(elements);

    result.type = ARY;
    result.value.ary = ary;
    return result;
}

static Object eval_array_concat(ArrayConcatNode* node, Environment* env) {
    Object left_obj = eval(node->left, env);
    Object right_obj = eval(node->right, env);

    if (left_obj.type == ARY && right_obj.type == ARY) {
        Ary* left = left_obj.value.ary;
        Ary* right = right_obj.value.ary;

        if (left->element_type != right->element_type) {
            fprintf(stderr, "Runtime error: cannot concatenate arrays of different types (%s vs %s)\n",
                type_to_str(left->element_type), type_to_str(right->element_type));
            Object err = { .type = NL };
            return err;
        }

        Ary* result = array_concat(left, right);
        if (!result) {
            fprintf(stderr, "Runtime error: array concatenation failed\n");
            Object err = { .type = NL };
            return err;
        }

        Object obj;
        obj.type = ARY;
        obj.value.ary = result;
        return obj;
    }

    /* 否则作为普通加法 */
    if (left_obj.type == NL) { left_obj.type = INT; left_obj.value.i32 = 0; }
    if (right_obj.type == NL) { right_obj.type = INT; right_obj.value.i32 = 0; }

    Type result_type = promote_type(left_obj.type, right_obj.type);
    left_obj = cast_object(left_obj, result_type);
    right_obj = cast_object(right_obj, result_type);

    Object result;
    result.type = result_type;
    if (result_type == F32 || result_type == F64) {
        double v = (result_type == F32) ? (double)left_obj.value.f32 + (double)right_obj.value.f32 : left_obj.value.f64 + right_obj.value.f64;
        result = cast_object((Object) { .type = F64, .value.f64 = v }, result_type);
    }
    else {
        int64_t v = (int64_t)left_obj.value.i32 + (int64_t)right_obj.value.i32;
        result = cast_object((Object) { .type = LINT, .value.i64 = v }, result_type);
    }
    return result;
}

static Object eval_member(MemberNode* node, Environment* env) {
    Object obj = eval(node->object, env);
    if (obj.type != ARY) {
        fprintf(stderr, "Runtime error: member access on non-array\n");
        Object err = { .type = NL };
        return err;
    }
    Ary* ary = obj.value.ary;
    if (node->kind == 0) {
        Object result;
        result.type = INT;
        result.value.i32 = ary->length;
        return result;
    }
    fprintf(stderr, "Runtime error: unknown member kind %d\n", node->kind);
    Object err = { .type = NL };
    return err;
}

static Object eval_index(IndexNode* node, Environment* env) {
    Object array_obj = eval(node->array, env);
    if (array_obj.type != ARY) {
        fprintf(stderr, "Runtime error: index access on non-array\n");
        Object err = { .type = NL };
        return err;
    }
    Ary* ary = array_obj.value.ary;

    Object index_obj = eval(node->index, env);
    index_obj = cast_object(index_obj, INT);
    int idx = index_obj.value.i32;

    if (idx < 0 || idx >= ary->length) {
        fprintf(stderr, "Runtime error: array index out of bounds (%d, length %d)\n", idx, ary->length);
        Object err = { .type = NL };
        return err;
    }

    Object* elem = (Object*)ary->data + idx;
    return *elem;
}

static Object eval_index_assign(IndexAssignNode* node, Environment* env) {
    Object array_obj = eval(node->array, env);
    if (array_obj.type != ARY) {
        fprintf(stderr, "Runtime error: index assignment on non-array\n");
        Object err = { .type = NL };
        return err;
    }
    Ary* ary = array_obj.value.ary;

    Object index_obj = eval(node->index, env);
    index_obj = cast_object(index_obj, INT);
    int idx = index_obj.value.i32;

    if (idx < 0 || idx >= ary->length) {
        fprintf(stderr, "Runtime error: array index out of bounds (%d, length %d)\n", idx, ary->length);
        Object err = { .type = NL };
        return err;
    }

    Object val = eval(node->value, env);
    Object converted = cast_object(val, ary->element_type);
    Object* elem = (Object*)ary->data + idx;
    *elem = converted;
    return converted;
}

/* ---- 函数相关求值 ---- */
static Object eval_func_body(AstNode* body, Environment* env) {
    has_returned = 0;
    push_return_context();
    jmp_buf* buf = current_return_jmp_buf();
    if (setjmp(*buf) == 0) {
        eval(body, env);
        pop_return_context();
        Object void_obj = { .type = NL };
        return void_obj;
    }
    else {
        pop_return_context();
        has_returned = 1;
        return return_value_obj;
    }
}

static Object eval_func_call(CallNode* node, Environment* env) {
    Function* func = env_get_function(env, node->name);
    if (!func) {
        fprintf(stderr, "Runtime error: function '%s' not defined\n", node->name);
        Object err = { .type = NL };
        return err;
    }
    if (node->arg_count != func->param_count) {
        fprintf(stderr, "Runtime error: function '%s' expects %d arguments, got %d\n",
            func->name, func->param_count, node->arg_count);
        Object err = { .type = NL };
        return err;
    }
    Environment* local_env = env_push_scope(env);
    for (int i = 0; i < func->param_count; i++) {
        Object arg_val = eval(node->args[i], env);
        arg_val = cast_object(arg_val, func->params[i].type);
        env_set(local_env, func->params[i].name, arg_val, 0);
    }
    Object result = eval_func_body(func->body, local_env);
    if (func->return_count == 0) {
        if (result.type != NL) {
            fprintf(stderr, "Runtime warning: void function '%s' returned value\n", func->name);
        }
        result.type = NL;
    }
    else {
        if (result.type == ARY) {
            Ary* ary = result.value.ary;
            if (ary->length != func->return_count) {
                fprintf(stderr, "Runtime error: function '%s' returns %d values, got %d\n",
                    func->name, func->return_count, ary->length);
                result.type = NL;
            }
            else {
                Object* elems = (Object*)ary->data;
                for (int i = 0; i < func->return_count; i++) {
                    elems[i] = cast_object(elems[i], func->return_types[i]);
                }
            }
        }
        else if (func->return_count == 1) {
            result = cast_object(result, func->return_types[0]);
        }
        else {
            fprintf(stderr, "Runtime error: function '%s' expects %d return values, got single value\n",
                func->name, func->return_count);
            result.type = NL;
        }
    }
    env_pop_scope(local_env);
    return result;
}

/* ---- 主求值函数 ---- */
Object eval(AstNode* node, Environment* env) {
    if (!node) {
        Object nl_obj = { .type = NL };
        return nl_obj;
    }
    switch (node->type) {
    case AST_PROGRAM: {
        ProgramNode* prog = (ProgramNode*)node;
        Object last = { .type = NL };
        for (int i = 0; i < prog->statement_count; ++i) {
            last = eval(prog->statements[i], env);
        }
        return last;
    }
    case AST_FUNC_DEF: {
        FuncDefNode* func = (FuncDefNode*)node;
        env_add_function(env, func);
        Object void_obj = { .type = NL };
        return void_obj;
    }
    case AST_RETURN: {
        ReturnNode* ret = (ReturnNode*)node;
        Object ret_val;
        if (ret->expr_count == 0) {
            ret_val.type = NL;
        }
        else if (ret->expr_count == 1) {
            ret_val = eval(ret->exprs[0], env);
        }
        else {
            Object* values = (Object*)malloc(ret->expr_count * sizeof(Object));
            Type elem_type = INFER;
            for (int i = 0; i < ret->expr_count; i++) {
                values[i] = eval(ret->exprs[i], env);
                if (values[i].type == NL) {
                    values[i].type = INT;
                    values[i].value.i32 = 0;
                }
                if (i == 0) elem_type = values[i].type;
                else if (elem_type != values[i].type) {
                    elem_type = promote_type(elem_type, values[i].type);
                }
            }
            for (int i = 0; i < ret->expr_count; i++) {
                values[i] = cast_object(values[i], elem_type);
            }
            Ary* ary = (Ary*)malloc(sizeof(Ary));
            ary->element_type = elem_type;
            ary->length = ret->expr_count;
            ary->capacity = ret->expr_count;
            ary->data = values;
            ret_val.type = ARY;
            ret_val.value.ary = ary;
        }
        return_value_obj = ret_val;
        has_returned = 1;
        jmp_buf* buf = current_return_jmp_buf();
        if (buf) {
            longjmp(*buf, 1);
        }
        else {
            fprintf(stderr, "Runtime error: return outside of function\n");
            return ret_val;
        }
        /* unreachable */
        return ret_val;
    }
    case AST_FUNC_CALL:
        return eval_func_call((CallNode*)node, env);
    case AST_DECLARATION: {
        DeclarationNode* decl = (DeclarationNode*)node;
        Object value;
        if (decl->init_expr) {
            value = eval(decl->init_expr, env);
            if (decl->var_type == ARY) {
                if (value.type != ARY) {
                    fprintf(stderr, "Runtime error: array declaration requires array initializer\n");
                    value.type = NL;
                }
            }
            else if (decl->var_type != INFER) {
                value = cast_object(value, decl->var_type);
            }
        }
        else {
            value.type = NL;
        }
        env_set(env, decl->name, value, decl->is_const);
        return value;
    }
    case AST_ASSIGNMENT: {
        AssignmentNode* assign = (AssignmentNode*)node;
        Object* existing = env_get(env, assign->name);
        if (!existing) {
            fprintf(stderr, "Runtime error: variable '%s' not defined\n", assign->name);
            Object err = { .type = NL };
            return err;
        }
        if (env_is_const(env, assign->name)) {
            fprintf(stderr, "Runtime error: cannot assign to constant '%s'\n", assign->name);
            Object err = { .type = NL };
            return err;
        }
        Object value = eval(assign->value_expr, env);
        value = cast_object(value, existing->type);
        env_set(env, assign->name, value, 0);
        return value;
    }
    case AST_MULTI_ASSIGN: {
        MultiAssignNode* m = (MultiAssignNode*)node;
        Object value = eval(m->value_expr, env);
        if (value.type != ARY) {
            fprintf(stderr, "Runtime error: multi-assignment requires array\n");
            Object err = { .type = NL };
            return err;
        }
        Ary* ary = value.value.ary;
        if (ary->length != m->name_count) {
            fprintf(stderr, "Runtime error: multi-assignment: %d values, %d variables\n",
                ary->length, m->name_count);
            Object err = { .type = NL };
            return err;
        }
        Object* elems = (Object*)ary->data;
        for (int i = 0; i < m->name_count; i++) {
            Object* existing = env_get(env, m->names[i]);
            if (!existing) {
                fprintf(stderr, "Runtime error: variable '%s' not defined\n", m->names[i]);
                continue;
            }
            if (env_is_const(env, m->names[i])) {
                fprintf(stderr, "Runtime error: cannot assign to constant '%s'\n", m->names[i]);
                continue;
            }
            Object converted = cast_object(elems[i], existing->type);
            env_set(env, m->names[i], converted, 0);
        }
        return value;
    }
    case AST_NUMBER: {
        NumberNode* num = (NumberNode*)node;
        Object obj;
        if (num->value == (int)num->value) {
            obj.type = INT;
            obj.value.i32 = (int32_t)num->value;
        }
        else {
            obj.type = F64;
            obj.value.f64 = num->value;
        }
        return obj;
    }
    case AST_BOOL: {
        BoolNode* bnode = (BoolNode*)node;
        Object obj;
        obj.type = BOOL;
        obj.value.b = bnode->value ? 1 : 0;
        return obj;
    }
    case AST_IDENTIFIER: {
        IdentifierNode* ident = (IdentifierNode*)node;
        Object* found = env_get(env, ident->name);
        if (!found) {
            fprintf(stderr, "Runtime error: variable '%s' not defined\n", ident->name);
            Object err = { .type = NL };
            return err;
        }
        return *found;
    }
    case AST_BINARY:
        return eval_binary((BinaryNode*)node, env);
    case AST_UNARY: {
        UnaryNode* unary = (UnaryNode*)node;
        if (unary->op == TOKEN_INC || unary->op == TOKEN_DEC) {
            if (unary->operand->type != AST_IDENTIFIER) {
                fprintf(stderr, "Runtime error: ++/-- only on variables\n");
                Object err = { .type = NL };
                return err;
            }
            IdentifierNode* ident = (IdentifierNode*)unary->operand;
            Object* existing = env_get(env, ident->name);
            if (!existing) {
                fprintf(stderr, "Runtime error: variable '%s' not defined\n", ident->name);
                Object err = { .type = NL };
                return err;
            }
            if (env_is_const(env, ident->name)) {
                fprintf(stderr, "Runtime error: cannot modify constant '%s'\n", ident->name);
                Object err = { .type = NL };
                return err;
            }
            Object int_val = cast_object(*existing, LINT);
            int64_t old = int_val.value.i64;
            int64_t new_val = (unary->op == TOKEN_INC) ? old + 1 : old - 1;
            Object new_obj = cast_object((Object) { .type = LINT, .value.i64 = new_val }, existing->type);
            env_set(env, ident->name, new_obj, 0);
            if (unary->is_postfix) {
                return cast_object((Object) { .type = LINT, .value.i64 = old }, existing->type);
            }
            else {
                return new_obj;
            }
        }
        Object operand = eval(unary->operand, env);
        return eval_unary_op(unary->op, operand, unary->is_postfix);
    }
    case AST_ARRAY_LITERAL:
        return eval_array_literal((ArrayLiteralNode*)node, env);
    case AST_ARRAY_CONCAT:
        return eval_array_concat((ArrayConcatNode*)node, env);
    case AST_MEMBER:
        return eval_member((MemberNode*)node, env);
    case AST_INDEX:
        return eval_index((IndexNode*)node, env);
    case AST_INDEX_ASSIGN:
        return eval_index_assign((IndexAssignNode*)node, env);
    case AST_CAST: {
        CastNode* cast = (CastNode*)node;
        Object obj = eval(cast->expr, env);
        return cast_object(obj, cast->target_type);
    }
    case AST_IF: {
        IfNode* ifnode = (IfNode*)node;
        Object cond = eval(ifnode->condition, env);
        if (is_truthy(cond)) {
            return eval(ifnode->then_body, env);
        }
        else if (ifnode->else_body) {
            return eval(ifnode->else_body, env);
        }
        Object nl_obj = { .type = NL };
        return nl_obj;
    }
    case AST_WHILE: {
        WhileNode* whilenode = (WhileNode*)node;
        Object last = { .type = NL };
        while (1) {
            Object cond = eval(whilenode->condition, env);
            if (!is_truthy(cond)) break;
            last = eval(whilenode->body, env);
        }
        return last;
    }
    case AST_COUNT: {
        CountNode* countnode = (CountNode*)node;
        Object count_obj = eval(countnode->count_expr, env);
        count_obj = cast_object(count_obj, INT);
        int n = count_obj.value.i32;
        if (n < 0) n = 0;
        Object last = { .type = NL };
        for (int i = 0; i < n; ++i) {
            last = eval(countnode->body, env);
        }
        return last;
    }
    case AST_NL: {
        Object nl_obj = { .type = NL };
        return nl_obj;
    }
    default:
        fprintf(stderr, "Runtime error: unsupported node type %d\n", node->type);
        Object err = { .type = NL };
        return err;
    }
}

/* ---- 程序入口 ---- */
void eval_program(ProgramNode* prog, Environment* env) {
    for (int i = 0; i < prog->statement_count; i++) {
        eval(prog->statements[i], env);
    }
    Function* main_func = env_get_function(env, "main");
    if (main_func) {
        if (main_func->param_count != 0) {
            fprintf(stderr, "Runtime error: main must have no parameters\n");
            return;
        }
        if (main_func->return_count != 0 && main_func->return_count != 1) {
            fprintf(stderr, "Runtime error: main must return void or int\n");
            return;
        }
        CallNode fake_call;
        fake_call.type = AST_FUNC_CALL;
        fake_call.name = "main";
        fake_call.args = NULL;
        fake_call.arg_count = 0;
        Object result = eval_func_call(&fake_call, env);
        if (main_func->return_count == 1) {
            if (result.type == INT && result.value.i32 != 0) {
                fprintf(stderr, "main returned %d (error)\n", result.value.i32);
                exit(result.value.i32);
            }
        }
    }
}