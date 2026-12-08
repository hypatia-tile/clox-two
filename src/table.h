#ifndef CLOX_TABLE_H
#define CLOX_TABLE_H

#include "common.h"
#include "value.h"

// ObjString lives in object.h; table only stores pointers.
typedef struct ObjString ObjString;
typedef struct VM VM;

typedef struct {
  ObjString* key;
  Value value;
} Entry;

typedef struct {
  int count;
  int capacity;
  Entry* entries;
} Table;

void init_table(Table* table);
void free_table(VM* vm, Table* table);
bool table_get(Table* table, ObjString* key, Value* value);
bool table_set(VM* vm, Table* table, ObjString* key, Value value);
bool table_delete(Table* table, ObjString* key);
void table_add_all(VM* vm, Table* from, Table* to);
ObjString* table_find_string(Table* table, const char* chars, int length,
                             uint32_t hash);
void table_remove_white(VM* vm, Table* table);
void mark_table(VM* vm, Table* table);

#endif // CLOX_TABLE_H
