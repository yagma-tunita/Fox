#include "environment.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* ---- 初始化 ---- */
Environment* env_init(void) {
    Environment* env = (Environment*)malloc(sizeof(Environment));
    if (!env) {
        fprintf(stderr, "Fatal: env_init malloc failed\n");
        exit(1);
    }
    env->head = NULL;
    env->funcs = NULL;
    env->parent = NULL;
    return env;
}

/* ---- 变量操作 ---- */
static EnvEntry* env_find(Environment* env, const char* name) {
    EnvEntry* entry = env->head;
    while (entry) {
        if (strcmp(entry->name, name) == 0) return entry;
        entry = entry->next;
    }
    return NULL;
}

void env_set(Environment* env, const char* name, Object value, int is_const) {
    EnvEntry* existing = env_find(env, name);
    if (existing) {
        // 如果变量已存在且为常量，拒绝修改
        if (existing->is_const) {
            fprintf(stderr, "Runtime error: cannot assign to constant '%s'\n", name);
            return;
        }
        existing->value = value;
        // 保留原有的 is_const 标志（不更新）
        return;
    }
    // 新变量
    EnvEntry* entry = (EnvEntry*)malloc(sizeof(EnvEntry));
    if (!entry) {
        fprintf(stderr, "Fatal: env_set malloc(entry) failed\n");
        exit(1);
    }
    entry->name = (char*)malloc(strlen(name) + 1);
    if (!entry->name) {
        fprintf(stderr, "Fatal: env_set malloc(name) failed\n");
        exit(1);
    }
    strcpy(entry->name, name);
    entry->value = value;
    entry->is_const = is_const;
    entry->next = env->head;
    env->head = entry;
}

Object* env_get(Environment* env, const char* name) {
    EnvEntry* entry = env_find(env, name);
    if (entry) return &entry->value;
    if (env->parent) return env_get(env->parent, name);
    return NULL;
}

int env_is_const(Environment* env, const char* name) {
    EnvEntry* entry = env_find(env, name);
    if (entry) return entry->is_const;
    if (env->parent) return env_is_const(env->parent, name);
    return 0;
}

/* ---- 函数操作 ---- */
void env_add_function(Environment* env, FuncDefNode* node) {
    Function* func = (Function*)malloc(sizeof(Function));
    if (!func) {
        fprintf(stderr, "Fatal: env_add_function malloc failed\n");
        exit(1);
    }
    func->name = (char*)malloc(strlen(node->name) + 1);
    strcpy(func->name, node->name);

    func->param_count = node->param_count;
    if (node->param_count > 0) {
        func->params = (ParamDef*)malloc(node->param_count * sizeof(ParamDef));
        for (int i = 0; i < node->param_count; i++) {
            func->params[i].name = (char*)malloc(strlen(node->params[i].name) + 1);
            strcpy(func->params[i].name, node->params[i].name);
            func->params[i].type = node->params[i].type;
        }
    }
    else {
        func->params = NULL;
    }

    func->return_count = node->return_count;
    if (node->return_count > 0) {
        func->return_types = (Type*)malloc(node->return_count * sizeof(Type));
        for (int i = 0; i < node->return_count; i++) {
            func->return_types[i] = node->return_types[i];
        }
    }
    else {
        func->return_types = NULL;
    }

    func->body = node->body;
    func->next = env->funcs;
    env->funcs = func;
}

Function* env_get_function(Environment* env, const char* name) {
    Function* f = env->funcs;
    while (f) {
        if (strcmp(f->name, name) == 0) return f;
        f = f->next;
    }
    if (env->parent) return env_get_function(env->parent, name);
    return NULL;
}

/* ---- 作用域 ---- */
Environment* env_push_scope(Environment* parent) {
    Environment* env = env_init();
    env->parent = parent;
    return env;
}

Environment* env_pop_scope(Environment* env) {
    if (!env) return NULL;
    Environment* parent = env->parent;
    env_free(env);
    return parent;
}

/* ---- 释放 ---- */
void env_free(Environment* env) {
    if (!env) return;

    EnvEntry* entry = env->head;
    while (entry) {
        EnvEntry* next = entry->next;
        free(entry->name);
        free(entry);
        entry = next;
    }
    env->head = NULL;

    Function* func = env->funcs;
    while (func) {
        Function* next = func->next;
        free(func->name);
        if (func->params) {
            for (int i = 0; i < func->param_count; i++) {
                free(func->params[i].name);
            }
            free(func->params);
        }
        if (func->return_types) {
            free(func->return_types);
        }
        free(func);
        func = next;
    }
    env->funcs = NULL;

    free(env);
}