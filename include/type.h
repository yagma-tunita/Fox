#ifndef FOX_TYPE_H
#define FOX_TYPE_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

typedef enum {
    INT,
    LINT,
    HALF,
    BYTE,
    CBYTE,
    F32,
    F64,
    BOOL,
    NL,
    ARY,
    INFER
} Type;

typedef struct Ary {
    Type    element_type;
    int     length;
    int     capacity;
    void* data;
} Ary;

typedef union {
    int32_t   i32;
    int64_t   i64;
    int16_t   i16;
    int8_t    i8;
    float     f32;
    double    f64;
    bool      b;
    Ary* ary;
} Value;

typedef struct Object {
    Type   type;
    Value  value;
} Object;

#endif