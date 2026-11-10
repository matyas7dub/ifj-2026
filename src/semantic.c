#include "error.h"
#include "parser.h"
#include "symtable.h"

typedef struct SScopeStack {
  uint32_t id;
  struct SScopeStack *prev;
} ScopeStack;
static ScopeStack *current_scope = NULL;
uint32_t get_current_scope() {
  if (current_scope == NULL) {
    return ROOT_SCOPE;
  }

  return current_scope->id;
}
void push_scope() {
  ScopeStack *head = malloc(sizeof(ScopeStack));
  if (head == NULL) {
    error_exit(INTERNAL_ERR);
  }

  head->id = new_scope(get_current_scope());
  head->prev = current_scope;
  current_scope = head;
}
void pop_scope() {
  ScopeStack *old = current_scope;
  current_scope = old->prev;
  free(old);
}

bool compare_types(ExpressionType strong, ExpressionType weak) {
  if (weak == UnknownExpr) {
    error_exit(TYPE_ERR);
  }

  if (strong == UnknownExpr) {
    return true;
  }

  if (weak == IntExpr && strong == DoubleExpr) {
    return true;
  }

  return strong == weak;
}

// TODO
ExpressionType infer_expression_type(Expression *expr) { return UnknownExpr; }

void analyze_block(StatementBlock *block, ExpressionType expected_return,
                   FnParam *args);

// returns the value of the last statement
ExpressionType analyze_statements(Statement *statement,
                                  ExpressionType expected_return) {
  if (statement == NULL) {
    error_exit(ASSERTION_ERR);
  }

  Statement *next = statement->next;
  ExpressionType type = UnknownExpr;
  Symbol *symbol_buffer = NULL;

  switch (statement->kind) {
  case ExpressionStmt:
    if (next != NULL) {
      return analyze_statements(next, expected_return);
    } else {
      type = infer_expression_type(statement->value.expression);

      // checking because there might have been an ealy return the function
      // definition doesn't know about
      if (compare_types(expected_return, type)) {
        return type;
      } else {
        error_exit(TYPE_ERR);
      }
    }
  case DeclarationStmt:
    type = infer_expression_type(statement->value.declaration->value);
    if (!compare_types(statement->value.declaration->type, type)) {
      error_exit(TYPE_ERR);
    }
    statement->value.declaration->type = type;

    symbol_buffer = malloc(sizeof(Symbol));
    symbol_buffer->id = statement->value.declaration->symbol;
    symbol_buffer->kind = Variable;
    symbol_buffer->data.var = statement->value.declaration;
    insert_symbol(symbol_buffer, get_current_scope());

    if (next != NULL) {
      return analyze_statements(next, expected_return);
    } else {
      return UnitExpr;
    }
  case AssignmentStmt:
    type = infer_expression_type(statement->value.assignment->value);
    symbol_buffer =
        get_symbol(statement->value.assignment->symbol, get_current_scope());
    if (symbol_buffer == NULL) {
      error_exit(MISSING_ERR);
    }
    if (symbol_buffer->kind != Variable || symbol_buffer->data.var->constant) {
      error_exit(ASSIGN_ERR);
    }
    if (!compare_types(symbol_buffer->data.var->type, type)) {
      error_exit(TYPE_ERR);
    }
    if (next != NULL) {
      return analyze_statements(next, expected_return);
    } else {
      return UnitExpr;
    }
  case ConditionalStmt:
    type = infer_expression_type(statement->value.conditional->condition);
    if (!compare_types(BooleanExpr, type)) {
      error_exit(TYPE_ERR);
    }

    // TODO check these with Control extension
    analyze_block(statement->value.conditional->true_branch, expected_return,
                  NULL);
    analyze_block(statement->value.conditional->false_branch, expected_return,
                  NULL);

    if (next != NULL) {
      return analyze_statements(next, expected_return);
    } else {
      return UnitExpr;
    }
  case WhileStmt:
    type = infer_expression_type(statement->value.whileStmt->condition);
    if (!compare_types(BooleanExpr, type)) {
      error_exit(TYPE_ERR);
    }

    analyze_block(statement->value.whileStmt->body, expected_return, NULL);

    if (next != NULL) {
      return analyze_statements(next, expected_return);
    } else {
      return UnitExpr;
    }
  case ReturnStmt:
    if (statement->value.returnStmt->value != NULL) {
      type = infer_expression_type(statement->value.returnStmt->value);
    } else {
      type = UnitExpr;
    }

    if (expected_return == UnknownExpr) {
      expected_return = type;
    } else if (!compare_types(expected_return, type)) {
      error_exit(TYPE_ERR);
    }

    if (next != NULL) {
      // TODO: statement position metadata
      fprintf(stderr, "Unreachable code after return\n");
      analyze_statements(next, expected_return);
    }

    if (get_scope_depth(get_current_scope()) != 1) {
      // we are not in a function
      // `return type` could lead to assigning the *function* return value
      // to a variable inside the function (I don't mean recursion)
      return UnitExpr;
    } else {
      return type;
    }
  }

  // unreachable
  return UnitExpr;
}

void insert_params(FnParam *params, uint32_t scope_id) {
  if (params == NULL) {
    return;
  }

  if (params->dec.type == UnknownExpr) {
    fprintf(stderr, "Function parameter %s must have a known type\n",
            params->dec.symbol);
    error_exit(TYPE_ERR);
  }

  Symbol *sym = malloc(sizeof(Symbol));
  if (sym == NULL) {
    error_exit(INTERNAL_ERR);
  }
  sym->id = params->dec.symbol;
  sym->kind = Variable;
  sym->data.var = &params->dec;
  insert_symbol(sym, scope_id);

  insert_params(params->next, scope_id);
}

// `expected_return` is the expected type for `return` keywords
void analyze_block(StatementBlock *block, ExpressionType expected_return,
                   FnParam *params) {
  if (block == NULL) {
    error_exit(ASSERTION_ERR);
  }

  if (block->statements == NULL) {
    error_exit(SYNTAX_ERR); // empty block
  }

  push_scope();
  insert_params(params, get_current_scope());
  block->scope_id = get_current_scope();
  block->eval_type = analyze_statements(block->statements, expected_return);
  pop_scope();
}

void analyze_functions(FnDef *fn) {
  if (fn == NULL) {
    return;
  }

  Symbol *sym = malloc(sizeof(Symbol));
  if (sym == NULL) {
    error_exit(INTERNAL_ERR);
  }
  sym->id = fn->id;
  sym->kind = Function;
  sym->data.fn = fn;
  if (fn->is_main) {
    insert_main(sym);
    if (fn->params != NULL) {
      fprintf(
          stderr,
          "%s cannot have any parameters, because it is annotated as `@main`\n",
          fn->id);
      error_exit(CARDINALITY_ERR);
    }
  } else {
    insert_symbol(sym, get_current_scope());
  }

  analyze_block(fn->body, fn->return_type, fn->params);
  ExpressionType type = fn->body->eval_type;

  if (fn->return_type == UnknownExpr) {
    fn->return_type = type;
  } else if (!compare_types(fn->return_type, type)) {
    fprintf(stderr, "%s's body doesn't return %s\n", fn->id,
            stringify_type(fn->return_type));
    error_exit(TYPE_ERR);
  }

  analyze_functions(fn->next);
}

void analyze_program(Program *program) {
  if (program == NULL) {
    error_exit(ASSERTION_ERR);
  }

  analyze_functions(program->functions);

  if (get_main() == NULL) {
    error_exit(MISSING_ERR);
  }
}
