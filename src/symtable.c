#include "bvs.h"
#include "error.h"
#include "symtable.h"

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
    Scope *new_scopes =
        realloc(table.scopes, sizeof(Scope) * table.scope_capacity);
    if (new_scopes == NULL) {
      error_exit(INTERNAL_ERR);
    }
    table.scopes = new_scopes;
  }

  table.scopes[id].parent = parent;
  bvs_init(&table.scopes[id].tree);
  return id;
}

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
  table.scope_capacity = 8;
  table.scopes = malloc(table.scope_capacity * sizeof(Scope));
  if (table.scopes == NULL) {
    error_exit(INTERNAL_ERR);
  }

  // assert that this is the first scope
  if (new_scope(ROOT_SCOPE) != ROOT_SCOPE) {
    error_exit(ASSERTION_ERR);
  }

  // TODO: insert builtins into the root scope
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

/*
 * symbol is a unique pointer allocated on the heap
 */
void insert_symbol(Symbol *symbol, uint32_t scope_id) {
  if (symbol == NULL) {
    error_exit(ASSERTION_ERR);
  }

  Scope *scope = get_scope(scope_id);
  if (bvs_search(scope->tree, symbol->id) != NULL) {
    fprintf(stderr, "Cannot declare \"%s\" twice in the same scope",
            symbol->id);
    error_exit(DECLARATION_ERR);
  }

  int result = bvs_insert(&scope->tree, symbol->id, symbol);
  if (result == 0) {
    error_exit(INTERNAL_ERR);
  }
}

void insert_main(Symbol *symbol) {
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
    bvs_dispose(&table.scopes[i].tree);
  }
  free(table.scopes);
  table.scope_capacity = 0;
  table.scope_count = 0;
}
