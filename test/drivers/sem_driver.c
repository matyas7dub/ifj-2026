// sem_driver.c -- filter driver for semantic analysis.
//
// Reads IFJ source on stdin, parses it, runs semantic analysis and dumps the
// resulting symtable tree followed by the AST on stdout. Semantic analysis
// fills in inferred types (function return types, declaration types, block
// eval types), so the AST dump can differ from the parser driver's dump.
// Errors abort via error_exit() before anything is printed.

#include "ast_dump.h"
#include "bvs.h"
#include "callers.h"
#include "error.h"
#include "parser.h"
#include "semantic.h"
#include "symtable.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct SScopeLabel {
  const char *kind; // "fn", "if", "else" or "while"
  const char *name; // function id, NULL for nested blocks
} ScopeLabel;

static void print_indent(int depth) {
  for (int i = 0; i < depth; i++) {
    fputs("  ", stdout);
  }
}

static void print_fn_signature(const FnDef *fn) {
  fputs("func ", stdout);
  if (fn->attributes & FN_ATTR_MAIN) {
    fputs("@main ", stdout);
  }
  printf("%s(", fn->id);
  for (const FnParam *param = fn->params; param != NULL; param = param->next) {
    printf("%s%s: %s", param == fn->params ? "" : ", ", param->dec.symbol,
           dump_type_name(param->dec.type));
  }
  printf(") -> %s\n", dump_type_name(fn->return_type));
}

static void print_symbol(const Symbol *symbol) {
  switch (symbol->kind) {
  case Function:
    print_fn_signature(symbol->data.fn);
    break;
  case Variable:
    printf("var %s: %s\n", symbol->id,
           symbol->data.var != NULL ? dump_type_name(symbol->data.var->type)
                                    : "?");
    break;
  }
}

// in-order traversal -> symbols sorted by id, independent of tree shape
static void print_symbols(BVSNodePtr tree, int depth) {
  if (tree == NULL) {
    return;
  }

  print_symbols(tree->left, depth);
  print_indent(depth);
  print_symbol(tree->value);
  print_symbols(tree->right, depth);
}

static void print_scope(uint32_t scope_id, int depth, uint32_t scope_count,
                        const ScopeLabel *labels) {
  Scope *scope = get_scope(scope_id);

  print_indent(depth);
  printf("scope %u", scope_id);
  if (scope_id == ROOT_SCOPE) {
    fputs(" (root)", stdout);
  } else if (labels[scope_id].kind != NULL) {
    if (labels[scope_id].name != NULL) {
      printf(" (%s %s)", labels[scope_id].kind, labels[scope_id].name);
    } else {
      printf(" (%s)", labels[scope_id].kind);
    }
  }
  putchar('\n');

  print_symbols(scope->tree, depth + 1);

  for (uint32_t child = 0; child < scope_count; child++) {
    if (child != scope_id && get_scope(child)->parent == scope_id) {
      print_scope(child, depth + 1, scope_count, labels);
    }
  }
}

static void label_statements(const Statement *stmts, ScopeLabel *labels,
                             uint32_t scope_count);

static void label_block(const StatementBlock *block, const char *kind,
                        const char *name, ScopeLabel *labels,
                        uint32_t scope_count) {
  if (block == NULL) {
    return;
  }

  if (block->scope_id < scope_count) {
    labels[block->scope_id].kind = kind;
    labels[block->scope_id].name = name;
  }
  label_statements(block->statements, labels, scope_count);
}

static void label_statements(const Statement *stmts, ScopeLabel *labels,
                             uint32_t scope_count) {
  for (const Statement *stmt = stmts; stmt != NULL; stmt = stmt->next) {
    switch (stmt->kind) {
    case ConditionalStmt:
      label_block(stmt->value.conditional->true_branch, "if", NULL, labels,
                  scope_count);
      label_block(stmt->value.conditional->false_branch, "else", NULL, labels,
                  scope_count);
      break;
    case WhileStmt:
      label_block(stmt->value.whileStmt->body, "while", NULL, labels,
                  scope_count);
      break;
    default:
      break;
    }
  }
}

static void dump_symtable(const Program *program) {
  uint32_t scope_count = get_scope_count();
  ScopeLabel *labels = calloc(scope_count, sizeof(ScopeLabel));
  if (labels == NULL) {
    error_exit(INTERNAL_ERR);
  }

  for (const FnDef *fn = program->functions; fn != NULL; fn = fn->next) {
    label_block(fn->body, "fn", fn->id, labels, scope_count);
  }

  print_scope(ROOT_SCOPE, 0, scope_count, labels);
  free(labels);
}

int main(void) {
  input_string = string_malloc();
  string_input(&input_string);
  Tokens tokens = get_tokens(&input_string);

  Program *program = parse_program(tokens.arrayPtr, tokens.length);
  free_tokens(&tokens);
  string_free(&input_string);

  init_symtable();
  init_callers();
  analyze_program(program);

  puts("[symtable]");
  dump_symtable(program);
  puts("[ast]");
  dump_program(program);

  free_callers();
  free_symtable();
  free_program(program);
  return 0;
}
