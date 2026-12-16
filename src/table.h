#ifndef CLOX_TABLE_H
#define CLOX_TABLE_H

#include "common.h"
#include "value.h"

// ObjString lives in object.h; table only stores pointers.
typedef struct ObjString ObjString;
typedef struct Heap Heap;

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
void free_table(Heap* heap, Table* table);
bool table_get(Table* table, ObjString* key, Value* value);
bool table_set(Heap* heap, Table* table, ObjString* key, Value value);
bool table_delete(Table* table, ObjString* key);
void table_add_all(Heap* heap, Table* from, Table* to);
ObjString* table_find_string(Table* table, const char* chars, int length,
                             uint32_t hash);
void table_remove_white(Heap* heap, Table* table);
void mark_table(Heap* heap, Table* table);

#endif // CLOX_TABLE_H
