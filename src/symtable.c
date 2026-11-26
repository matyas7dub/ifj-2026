/*
 * IFJ Implementace překladače imperativního jazyka IFJ26
 * Varianta - vv-BVS
 *
 * Autoři:  xsedmim00 - Matyáš Sedmidubský
 */

#include "bst.h"
#include "error.h"
#include "expression.h"
#include "parser.h"
#include "symtable.h"
#include <stdlib.h>
#include <string.h>

#define SYMTABLE_INIT_CAP 8

#define static_param(name, sym, var_type, next_ptr)                            \
  static FnParam name = {                                                      \
      .next = next_ptr,                                                        \
      .dec =                                                                   \
          {                                                                    \
              .constant = true,                                                \
              .symbol = sym,                                                   \
              .type = var_type,                                                \
          },                                                                   \
  }

// we can't just do print(toStr(arg)), because the format differs
static_param(printIntParam, "value", IntExpr, NULL);
static FnDef printIntBuiltin = {
    .id = "print",
    .return_type = UnitExpr,
    .params = &printIntParam,
};
static_param(printDoubleParam, "value", DoubleExpr, NULL);
static FnDef printDoubleBuiltin = {
    .id = "print",
    .return_type = UnitExpr,
    .params = &printDoubleParam,
};
static_param(printStringParam, "value", StringExpr, NULL);
static FnDef printStringBuiltin = {
    .id = "print",
    .return_type = UnitExpr,
    .params = &printStringParam,
};
static_param(printUnitParam, "value", UnitExpr, NULL);
static FnDef printUnitBuiltin = {
    .id = "print",
    .return_type = UnitExpr,
    .params = &printUnitParam,
};
static_param(printBooleanParam, "value", BooleanExpr, NULL);
static FnDef printBooleanBuiltin = {
    .id = "print",
    .return_type = UnitExpr,
    .params = &printBooleanParam,
};
static FnDef readLineBuiltin = {
    .id = "readLine",
    .return_type = StringExpr,
};
static FnDef readIntBuiltin = {
    .id = "readInt",
    .return_type = IntExpr,
};
static FnDef readDoubleBuiltin = {
    .id = "readDouble",
    .return_type = DoubleExpr,
};
static FnDef readBooleanBuiltin = {
    .id = "readBoolean",
    .return_type = BooleanExpr,
};
static_param(toStrIntParam, "value", IntExpr, NULL);
static FnDef toStrIntBuiltin = {
    .id = "toStr",
    .return_type = StringExpr,
    .params = &toStrIntParam,
};
static_param(toStrDoubleParam, "value", DoubleExpr, NULL);
static FnDef toStrDoubleBuiltin = {
    .id = "toStr",
    .return_type = StringExpr,
    .params = &toStrDoubleParam,
};
// "useless" but simplifies Any handling
static_param(toStrStringParam, "value", StringExpr, NULL);
static FnDef toStrStringBuiltin = {
    .id = "toStr",
    .return_type = StringExpr,
    .params = &toStrStringParam,
};
static_param(toStrUnitParam, "value", UnitExpr, NULL);
static FnDef toStrUnitBuiltin = {
    .id = "toStr",
    .return_type = StringExpr,
    .params = &toStrUnitParam,
};
static_param(toStrBooleanParam, "value", BooleanExpr, NULL);
static FnDef toStrBooleanBuiltin = {
    .id = "toStr",
    .return_type = StringExpr,
    .params = &toStrBooleanParam,
};
static_param(toIntParam, "value", DoubleExpr, NULL);
static FnDef toIntBuiltin = {
    .id = "toInt",
    .return_type = IntExpr,
    .params = &toIntParam,
};
static_param(toDoubleParam, "value", IntExpr, NULL);
static FnDef toDoubleBuiltin = {
    .id = "$toDouble",
    .return_type = DoubleExpr,
    .params = &toDoubleParam,
};
static_param(strLengthParam, "value", StringExpr, NULL);
static FnDef strLengthBuiltin = {
    .id = "strLength",
    .return_type = IntExpr,
    .params = &strLengthParam,
};
static_param(subStrEndParam, "end", IntExpr, NULL);
static_param(subStrStartParam, "start", IntExpr, &subStrEndParam);
static_param(subStrValueParam, "value", StringExpr, &subStrStartParam);
static FnDef subStrBuiltin = {
    .id = "subStr",
    .return_type = StringExpr,
    .params = &subStrValueParam,
};
static_param(ordIndexParam, "index", IntExpr, NULL);
static_param(ordValueParam, "value", StringExpr, &ordIndexParam);
static FnDef ordBuiltin = {
    .id = "ord",
    .return_type = IntExpr,
    .params = &ordValueParam,
};
static_param(chrParam, "code", IntExpr, NULL);
static FnDef chrBuiltin = {
    .id = "chr",
    .return_type = StringExpr,
    .params = &chrParam,
};

static FnDef *builtins[] = {
    &printIntBuiltin,  &printDoubleBuiltin,  &printStringBuiltin,
    &printUnitBuiltin, &printBooleanBuiltin, &readLineBuiltin,
    &readIntBuiltin,   &readDoubleBuiltin,   &readBooleanBuiltin,
    &toStrIntBuiltin,  &toStrDoubleBuiltin,  &toStrStringBuiltin,
    &toStrUnitBuiltin, &toStrBooleanBuiltin, &toIntBuiltin,
    &toDoubleBuiltin,  &strLengthBuiltin,    &subStrBuiltin,
    &ordBuiltin,       &chrBuiltin};

#define BUILTIN_COUNT (sizeof(builtins) / sizeof(FnDef *))

struct Symtable {
  Scope *scopes;
  uint32_t scope_count;
  uint32_t scope_capacity;

  Symbol *main_fn; // marked as @main
};

static struct Symtable table = {0};

uint32_t new_scope(uint32_t parent) {
  uint32_t id = table.scope_count++;

  if (id + 1 > table.scope_capacity) {
    table.scope_capacity *= 2;
    table.scopes =
        checked_realloc(table.scopes, sizeof(Scope) * table.scope_capacity);
  }

  table.scopes[id].parent = parent;
  bvs_init(&table.scopes[id].tree);
  return id;
}

uint32_t get_scope_count(void) { return table.scope_count; }

Scope *get_scope(uint32_t scope_id) {
  if (scope_id >= table.scope_count) {
    error_exit(ASSERTION_ERR);
  }

  return table.scopes + scope_id;
}

uint32_t get_scope_depth(uint32_t scope_id) {
  if (scope_id == ROOT_SCOPE) {
    return 0;
  }

  Scope *scope = get_scope(scope_id);
  return 1 + get_scope_depth(scope->parent);
}

void init_symtable() {
  table.scope_capacity = SYMTABLE_INIT_CAP;
  table.scopes = checked_malloc(table.scope_capacity * sizeof(Scope));

  // assert that this is the first scope
  if (new_scope(ROOT_SCOPE) != ROOT_SCOPE) {
    error_exit(ASSERTION_ERR);
  }
}

Symbol *get_symbol(char *id, uint32_t scope_id) {
  Scope *scope = get_scope(scope_id);
  BVSNodePtr result = bvs_search(scope->tree, id);

  if (result != NULL) {
    return result->value;
  } else if (scope->parent != scope_id) {
    return get_symbol(id, scope->parent);
  } else {
    return NULL;
  }
}

FnDef *get_builtin(char *symbol, FnArg *args) {
  if (symbol == NULL) {
    error_exit(ASSERTION_ERR);
  }

  bool found_candidate = false;

  for (uint32_t i = 0; i < BUILTIN_COUNT; i++) {
    if (strcmp(builtins[i]->id, symbol) == 0) {
      found_candidate = true;

      // for checking redeclarations
      if (args == NULL) {
        return builtins[i];
      }

      // first parameter is Any
      if (strcmp(builtins[i]->id, "toStr") == 0 ||
          strcmp(builtins[i]->id, "print") == 0) {
        FnParam *param = builtins[i]->params;
        if (param != NULL && args != NULL && param->dec.type == args->type) {
          return builtins[i];
        }
      } else {
        return builtins[i];
      }
    }
  }

  if (found_candidate) {
    fprintf(stderr, "No %s implementation matches signature `%s(", symbol,
            symbol);
    for (FnArg *arg = args; arg != NULL; arg = arg->next) {
      fprintf(stderr, "%s, ", stringify_type(arg->type));
    }
    fprintf(stderr, ")`\n");
    error_exit(ASSERTION_ERR);
  }

  return NULL;
}

/*
 * symbol is a unique pointer allocated on the heap
 */
void insert_symbol(Symbol *symbol, uint32_t scope_id) {
  if (symbol == NULL) {
    error_exit(ASSERTION_ERR);
  }

  Scope *scope = get_scope(scope_id);
  if (bvs_search(scope->tree, symbol->id) != NULL) {
    fprintf(stderr, "Cannot declare \"%s\" twice in the same scope\n",
            symbol->id);
    error_exit(DECLARATION_ERR);
  }
  if (get_builtin(symbol->id, NULL) != NULL) {
    fprintf(stderr, "Cannot redeclare builtin \"%s\"\n", symbol->id);
    error_exit(DECLARATION_ERR);
  }

  int result = bvs_insert(&scope->tree, symbol->id, symbol);
  if (result == 0) {
    error_exit(INTERNAL_ERR);
  }
}

void insert_main(Symbol *symbol) {
  if (table.main_fn != NULL) {
    fprintf(stderr, "Only one `@main` annotation is allowed\n");
    error_exit(DECLARATION_ERR);
  }

  if (symbol == NULL || symbol->kind != Function) {
    error_exit(ASSERTION_ERR);
  }

  insert_symbol(symbol, ROOT_SCOPE);
  table.main_fn = symbol;
}

Symbol *get_main() { return table.main_fn; }

void free_symbols(BVSNodePtr tree) {
  if (tree == NULL) {
    return;
  }

  free(tree->value);
  free_symbols(tree->left);
  free_symbols(tree->right);
}

void free_symtable() {
  for (uint32_t i = 0; i < table.scope_count; i++) {
    free_symbols(table.scopes[i].tree);
    bvs_dispose(&table.scopes[i].tree, NULL);
  }
  free(table.scopes);
  table.scope_capacity = 0;
  table.scope_count = 0;
}
