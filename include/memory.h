#ifndef FOX_MEMORY_H
#define FOX_MEMORY_H

#include "type.h"

void* array_allocate(Ary* arr, int new_capacity);
void array_free(Ary* arr);
int array_append(Ary* arr, Object* element);
int array_pop(Ary* arr);
Ary* array_concat(Ary* left, Ary* right);

#endif