/*
 * IFJ Implementace překladače imperativního jazyka IFJ26
 * Varianta - vv-BVS
 *
 * Autoři:  xsedmim00 - Matyáš Sedmidubský
 */

#ifndef SYMTABLE_H
#define SYMTABLE_H

#include "bvs.h"
#include "expression.h"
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

// read-only access to the scope tree, used by drivers/tests
uint32_t get_scope_count(void);
Scope *get_scope(uint32_t scope_id);

Symbol *get_symbol(char *id, uint32_t scope_id);
void insert_symbol(Symbol *symbol, uint32_t scope_id);
/*
 * gets the relevant builtin function
 * Any types are infered from `call`
 * `NULL` in `args` will return the first builtin with a matching name
 */
FnDef *get_builtin(char *symbol, FnArg *args);

// insert the main function
void insert_main(Symbol *symbol);
Symbol *get_main();

void free_symtable();
#endif
