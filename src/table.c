#include "table.h"

#include "memory.h"
#include "object.h"
#include "value.h"

#define TABLE_MAX_LOAD 0.75

void init_table(Table* table) {
  table->count = 0;
  table->capacity = 0;
  table->entries = nullptr;
}

void free_table(VM* vm, Table* table) {
  FREE_ARRAY(vm, Entry, table->entries, table->capacity);
  init_table(table);
}

static Entry* find_entry(Entry* entries, int capacity, ObjString* key) {
  uint32_t index = key->hash & (uint32_t)(capacity - 1);
  Entry* tombstone = nullptr;

  for (;;) {
    Entry* entry = &entries[index];
    if (entry->key == nullptr) {
      if (IS_NIL(entry->value)) {
        return tombstone != nullptr ? tombstone : entry;
      }
      if (tombstone == nullptr) {
        tombstone = entry;
      }
    } else if (entry->key == key) {
      return entry;
    }

    index = (index + 1) & (uint32_t)(capacity - 1);
  }
}

bool table_get(Table* table, ObjString* key, Value* value) {
  if (table->count == 0) {
    return false;
  }

  Entry* entry = find_entry(table->entries, table->capacity, key);
  if (entry->key == nullptr) {
    return false;
  }

  *value = entry->value;
  return true;
}

static void adjust_capacity(VM* vm, Table* table, int capacity) {
  Entry* entries = ALLOCATE(vm, Entry, capacity);
  for (int i = 0; i < capacity; i++) {
    entries[i].key = nullptr;
    entries[i].value = NIL_VAL;
  }

  table->count = 0;
  for (int i = 0; i < table->capacity; i++) {
    Entry* entry = &table->entries[i];
    if (entry->key == nullptr) {
      continue;
    }

    Entry* dest = find_entry(entries, capacity, entry->key);
    dest->key = entry->key;
    dest->value = entry->value;
    table->count++;
  }

  FREE_ARRAY(vm, Entry, table->entries, table->capacity);
  table->entries = entries;
  table->capacity = capacity;
}

bool table_set(VM* vm, Table* table, ObjString* key, Value value) {
  if (table->count + 1 > table->capacity * TABLE_MAX_LOAD) {
    int capacity = GROW_CAPACITY(table->capacity);
    adjust_capacity(vm, table, capacity);
  }

  Entry* entry = find_entry(table->entries, table->capacity, key);
  bool is_new_key = entry->key == nullptr;
  if (is_new_key && IS_NIL(entry->value)) {
    table->count++;
  }

  entry->key = key;
  entry->value = value;
  return is_new_key;
}

bool table_delete(Table* table, ObjString* key) {
  if (table->count == 0) {
    return false;
  }

  Entry* entry = find_entry(table->entries, table->capacity, key);
  if (entry->key == nullptr) {
    return false;
  }

  entry->key = nullptr;
  entry->value = BOOL_VAL(true);
  return true;
}

void table_add_all(VM* vm, Table* from, Table* to) {
  for (int i = 0; i < from->capacity; i++) {
    Entry* entry = &from->entries[i];
    if (entry->key != nullptr) {
      table_set(vm, to, entry->key, entry->value);
    }
  }
}

ObjString* table_find_string(Table* table, const char* chars, int length,
                             uint32_t hash) {
  if (table->count == 0) {
    return nullptr;
  }

  uint32_t index = hash & (uint32_t)(table->capacity - 1);
  for (;;) {
    Entry* entry = &table->entries[index];
    if (entry->key == nullptr) {
      if (IS_NIL(entry->value)) {
        return nullptr;
      }
    } else if (entry->key->length == length && entry->key->hash == hash &&
               memcmp(entry->key->chars, chars, (size_t)length) == 0) {
      return entry->key;
    }

    index = (index + 1) & (uint32_t)(table->capacity - 1);
  }
}

void table_remove_white(VM* vm, Table* table) {
  (void)vm;
  for (int i = 0; i < table->capacity; i++) {
    Entry* entry = &table->entries[i];
    if (entry->key != nullptr && !entry->key->obj.is_marked) {
      table_delete(table, entry->key);
    }
  }
}

void mark_table(VM* vm, Table* table) {
  for (int i = 0; i < table->capacity; i++) {
    Entry* entry = &table->entries[i];
    mark_object(vm, (Obj*)entry->key);
    mark_value(vm, entry->value);
  }
}
