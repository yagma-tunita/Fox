#include "memory.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

void* array_allocate(Ary* arr, int new_capacity) {
    if (new_capacity <= 0) {
        if (arr->data) {
            free(arr->data);
            arr->data = NULL;
        }
        arr->capacity = 0;
        arr->length = 0;
        return NULL;
    }

    size_t elem_size = sizeof(Object);
    void* new_data = realloc(arr->data, new_capacity * elem_size);
    if (!new_data) {
        fprintf(stderr, "Memory allocation failed for array (capacity: %d)\n", new_capacity);
        return NULL;
    }
    arr->data = new_data;
    arr->capacity = new_capacity;
    return new_data;
}

void array_free(Ary* arr) {
    if (arr->data) {
        free(arr->data);
        arr->data = NULL;
    }
    arr->capacity = 0;
    arr->length = 0;
}

int array_append(Ary* arr, Object* element) {
    if (!arr || !element) return -1;

    if (arr->length >= arr->capacity) {
        int new_cap = arr->capacity == 0 ? 4 : arr->capacity * 2;
        if (!array_allocate(arr, new_cap)) {
            return -1;
        }
    }

    Object* dest = (Object*)arr->data + arr->length;
    memcpy(dest, element, sizeof(Object));
    arr->length++;
    return arr->length - 1;
}

int array_pop(Ary* arr) {
    if (!arr || arr->length == 0) return -1;
    arr->length--;
    return arr->length;
}

Ary* array_concat(Ary* left, Ary* right) {
    if (!left || !right) return NULL;
    if (left->element_type != right->element_type) {
        fprintf(stderr, "Cannot concatenate arrays with different element types\n");
        return NULL;
    }

    Ary* result = (Ary*)malloc(sizeof(Ary));
    if (!result) {
        fprintf(stderr, "Memory allocation failed for concatenated array\n");
        return NULL;
    }

    result->element_type = left->element_type;
    result->length = left->length + right->length;
    result->capacity = result->length;
    result->data = malloc(result->capacity * sizeof(Object));
    if (!result->data) {
        fprintf(stderr, "Memory allocation failed for concatenated array data\n");
        free(result);
        return NULL;
    }

    /* 复制左数组 */
    memcpy(result->data, left->data, left->length * sizeof(Object));
    /* 复制右数组 */
    memcpy((char*)result->data + left->length * sizeof(Object),
        right->data, right->length * sizeof(Object));

    return result;
}