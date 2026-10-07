#ifndef SYMTABLE_H
#define SYMTABLE_H

#include "bvs.h"
// including this only for the types
// at some point I would like to make a header files with just those, so that
// the dependency graph is closer to a tree
#include "parser.h"

#include <stdbool.h>
#include <stdint.h>

typedef enum ESymbolKind { Variable, Function } SymbolKind;

typedef union USymbolData {
  Declaration *var;
  FnDef *fn;
} SymbolData;

typedef struct SSymbol {
  char *id;
  SymbolKind kind;
  SymbolData data;
} Symbol;

typedef struct SScope {
  uint32_t parent;
  BVSNodePtr tree;
} Scope;

#define ROOT_SCOPE 0

uint32_t new_scope(uint32_t parent);
uint32_t get_scope_depth(uint32_t scope_id);
void init_symtable();

Symbol *get_symbol(char *id, uint32_t scope_id);
void insert_symbol(Symbol *symbol, uint32_t scope_id);

// insert the main function
void insert_main(Symbol *symbol);
Symbol *get_main();

void free_symtable();
#endif
