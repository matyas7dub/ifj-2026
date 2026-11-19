#include "bvs.h"
#include "error.h"
#include "expression.h"
#include "parser.h"
#include "symtable.h"
#include <string.h>

// prevents infinite recursion
static BVSNodePtr analyzed_functions;

typedef struct SFnAnalysisStack {
  const char *id;
  struct SFnAnalysisStack *prev;
} FnAnalysisStack;

static FnAnalysisStack *analysis_stack = NULL;

static bool is_currently_analyzing(const char *id) {
  if (id == NULL) {
    error_exit(ASSERTION_ERR);
  }

  for (FnAnalysisStack *node = analysis_stack; node != NULL; node = node->prev) {
    if (strcmp(node->id, id) == 0) {
      return true;
    }
  }

  return false;
}

static void push_analyzing(const char *id) {
  FnAnalysisStack *node = malloc(sizeof(FnAnalysisStack));
  if (node == NULL) {
    error_exit(INTERNAL_ERR);
  }

  node->id = id;
  node->prev = analysis_stack;
  analysis_stack = node;
}

static void pop_analyzing(void) {
  if (analysis_stack == NULL) {
    error_exit(ASSERTION_ERR);
  }

  FnAnalysisStack *old = analysis_stack;
  analysis_stack = old->prev;
  free(old);
}

typedef struct SScopeStack {
  uint32_t id;
  ExpressionType expected_type;
  struct SScopeStack *prev;
} ScopeStack;
static ScopeStack *current_scope = NULL;
uint32_t get_current_scope() {
  if (current_scope == NULL) {
    return ROOT_SCOPE;
  }

  return current_scope->id;
}
void push_scope(ExpressionType expected_type) {
  ScopeStack *head = malloc(sizeof(ScopeStack));
  if (head == NULL) {
    error_exit(INTERNAL_ERR);
  }

  head->id = new_scope(get_current_scope());
  head->expected_type = expected_type;
  head->prev = current_scope;
  current_scope = head;
}
void pop_scope() {
  ScopeStack *old = current_scope;
  current_scope = old->prev;
  free(old);
}
// pushes the root scope to allow analyzing multiple functions at the same time
void goto_root_scope() {
  ScopeStack *head = malloc(sizeof(ScopeStack));
  if (head == NULL) {
    error_exit(INTERNAL_ERR);
  }

  head->id = ROOT_SCOPE;
  head->prev = current_scope;
  current_scope = head;
}

bool compare_types(ExpressionType strong, ExpressionType weak) {
  if (weak == UnknownExpr) {
    error_exit(ASSERTION_ERR);
  }

  if (strong == UnknownExpr) {
    return true;
  }

  return strong == weak;
}

bool is_function_scope(ScopeStack *scope) {
  if (scope == NULL) {
    error_exit(ASSERTION_ERR);
  }

  return scope->prev == NULL || scope->prev->id == ROOT_SCOPE;
}

ExpressionType get_expected_return() {
  if (current_scope == NULL) {
    error_exit(ASSERTION_ERR);
  }

  ScopeStack *top_scope = current_scope;
  while (!is_function_scope(top_scope)) {
    top_scope = top_scope->prev;
  }

  return top_scope->expected_type;
}

ExpressionType get_expected_eval() {
  if (current_scope == NULL) {
    error_exit(ASSERTION_ERR);
  }

  return current_scope->expected_type;
}

// the only allowed implicit conversion is Int->Double
bool implicitly_convert(ExpressionType strong, ExpressionType weak,
                        Expression **convertable) {
  if (strong == DoubleExpr && weak == IntExpr) {
    if (convertable == NULL || *convertable == NULL) {
      error_exit(ASSERTION_ERR);
    }

    Expression *conversion_expr = malloc(sizeof(Expression));
    FnCall *conversion_call = malloc(sizeof(FnCall));
    char *fn = strdup("$toDouble");
    FnArg *conversion_arg = malloc(sizeof(FnArg));
    if (conversion_expr == NULL || conversion_call == NULL || fn == NULL ||
        conversion_arg == NULL) {
      error_exit(INTERNAL_ERR);
    }

    conversion_arg->type = weak;
    conversion_arg->arg = *convertable;
    conversion_arg->next = NULL;
    conversion_call->fn = fn;
    conversion_call->args = conversion_arg;
    conversion_expr->data.call = conversion_call;
    conversion_expr->kind = FunctionCallExpression;
    *convertable = conversion_expr;

    return true;
  }

  return false;
}

/*
 * renames builtins to their generated names
 *
 * WARNING the `**builtin` pointer *cannot* point to the `id` field in the
 * static builtin allocation
 */
void builtin_fix(char **builtin, FnArg **args) {
  if (builtin == NULL || args == NULL) {
    error_exit(ASSERTION_ERR);
  }

  char *new_name;
  if (strcmp(*builtin, "print") == 0) {
    if (*args == NULL) {
      // shouldn't happen
      error_exit(CARDINALITY_ERR);
    }

    switch ((*args)->type) {
    case IntExpr:
      new_name = strdup("$printInt");
      break;
    case DoubleExpr:
      new_name = strdup("$printDouble");
      break;
    case StringExpr:
      new_name = strdup("$printString");
      break;
    case UnitExpr:
      new_name = strdup("$printUnit");
      break;
    case BooleanExpr:
      new_name = strdup("$printBoolean");
      break;
    case UnknownExpr:
      error_exit(ASSERTION_ERR);
    }

    free(*builtin);
    *builtin = new_name;
  } else if (strcmp(*builtin, "toStr") == 0) {
    if (*args == NULL) {
      error_exit(CARDINALITY_ERR);
    }

    switch ((*args)->type) {
    case IntExpr:
      new_name = strdup("$toStrInt");
      break;
    case DoubleExpr:
      new_name = strdup("$toStrDouble");
      break;
    case StringExpr:
      new_name = strdup("$toStrString");
      break;
    case UnitExpr:
      new_name = strdup("$toStrUnit");
      break;
    case BooleanExpr:
      new_name = strdup("$toStrBoolean");
      break;
    case UnknownExpr:
      error_exit(ASSERTION_ERR);
    }

    free(*builtin);
    *builtin = new_name;
  }
}

bool is_numeric(ExpressionType val) {
  switch (val) {
  case IntExpr:
  case DoubleExpr:
    return true;

  case StringExpr:
  case UnitExpr:
  case BooleanExpr:
  case UnknownExpr:
    return false;
  }

  // unreachable
  return false;
}

ExpressionType infer_expression_type(Expression *expr);

ExpressionType infer_variable_type(Expression *expr) {
  if (expr == NULL || expr->kind != IdentifierExpression ||
      expr->data.text == NULL) {
    error_exit(ASSERTION_ERR);
  }

  Symbol *sym = get_symbol(expr->data.text, get_current_scope());
  if (sym == NULL) {
    fprintf(stderr, "Use of undeclared variable \"%s\"\n", expr->data.text);
    error_exit(MISSING_ERR);
  }

  if (sym->data.var == NULL) {
    error_exit(ASSERTION_ERR);
  }

  switch (sym->kind) {
  case Variable:
    return sym->data.var->type;
  case Function:
    fprintf(stderr, "Expected variable identifier, got function \"%s\"\n",
            sym->id);
    error_exit(TYPE_ERR);
  }

  // unreachable
  return UnitExpr;
}

void analyze_args(char *fn, FnParam *params, FnArg *args) {
  if (params != NULL && args == NULL) {
    fprintf(stderr, "Function %s called with too few arguments\n", fn);
    error_exit(CARDINALITY_ERR);
  } else if (params == NULL && args != NULL) {
    fprintf(stderr, "Function %s called with too many arguments\n", fn);
    error_exit(CARDINALITY_ERR);
  } else if (params == NULL || args == NULL) {
    // called nullary function without arguments
    return;
  }

  if (args->type == UnknownExpr) {
    args->type = infer_expression_type(args->arg);
  }
  if (!compare_types(params->dec.type, args->type) &&
      !implicitly_convert(params->dec.type, args->type, &args->arg)) {
    fprintf(stderr, "%s argument doesn't match the \"%s\" parameter of %s\n",
            stringify_type(args->type), params->dec.symbol, fn);
    error_exit(TYPE_ERR);
  }

  analyze_args(fn, params->next, args->next);
}

void analyze_function(FnDef *fn);

ExpressionType analyze_function_call(Expression *expr) {
  if (expr == NULL || expr->kind != FunctionCallExpression ||
      expr->data.call == NULL) {
    error_exit(ASSERTION_ERR);
  }

  for (FnArg *arg = expr->data.call->args; arg != NULL; arg = arg->next) {
    arg->type = infer_expression_type(arg->arg);
  }

  FnDef *fn = NULL;
  Symbol *sym = get_symbol(expr->data.call->fn, get_current_scope());
  if (sym != NULL) {
    switch (sym->kind) {
    case Variable:
      fprintf(stderr, "Expected function identifier, got variable \"%s\"\n",
              sym->id);
      error_exit(TYPE_ERR);
    case Function:
      break;
    }
    fn = sym->data.fn;

    if (is_currently_analyzing(fn->id) && get_expected_return() == UnknownExpr) {
      fprintf(stderr,
              "Function %s recurses, so it must have an annotated type\n",
              fn->id);
      error_exit(SEMANTIC_ERR);
    }

    // analyze only user functions, since builtins lack a body
    goto_root_scope();
    analyze_function(fn);
    pop_scope();
  } else {
    fn = get_builtin(expr->data.call->fn, expr->data.call->args);
    if (fn != NULL) {
      builtin_fix(&expr->data.call->fn, &expr->data.call->args);
    }
  }

  if (fn == NULL) {
    fprintf(stderr, "Use of undeclared function \"%s\"\n", expr->data.call->fn);
    error_exit(MISSING_ERR);
  }

  analyze_args(fn->id, fn->params, expr->data.call->args);

  return fn->return_type;
}

char *stringify_operator(ExpressionKind kind) {
  switch (kind) {
  case UnaryPos:
  case BinaryAdd:
    return "+";
  case UnaryNeg:
    return "-";
  case BinaryMul:
    return "*";
  case BinaryDiv:
    return "/";
  case BinarySub:
    return "-";
  case OpLt:
    return "<";
  case OpLte:
    return "<=";
  case OpGt:
    return ">";
  case OpGte:
    return ">=";
  case OpEq:
    return "==";
  case OpNeq:
    return "!=";
  case UnaryNot:
    return "!";
  case LogicalAnd:
    return "&&";
  case LogicalOr:
    return "||";

  // these are here to avoid crashing
  case IntegerLiteral:
  case DoubleLiteral:
  case StringLiteral:
  case BoolLiteral:
  case UnitLiteral:
    return "(literal)";
  case IdentifierExpression:
    return "(identifier)";
  case FunctionCallExpression:
    return "(function call)";
  }

  // unreachable
  return "";
}

ExpressionType analyze_numeric_binary(Expression *expr) {
  if (expr == NULL || expr->data.binary == NULL) {
    error_exit(ASSERTION_ERR);
  }

  switch (expr->kind) {
  case BinaryMul:
  case BinaryDiv:
  case BinarySub:
    break;
  default:
    error_exit(ASSERTION_ERR);
  }

  ExpressionType type_a = infer_expression_type(expr->data.binary->a);
  ExpressionType type_b = infer_expression_type(expr->data.binary->b);

  if (!is_numeric(type_a) || !is_numeric(type_b)) {
    fprintf(stderr, "Operator `%s` only supports numeric operands\n",
            stringify_operator(expr->kind));
    error_exit(TYPE_ERR);
  }

  if (type_a == DoubleExpr && type_b == IntExpr) {
    implicitly_convert(DoubleExpr, IntExpr, &expr->data.binary->b);
    return DoubleExpr;
  } else if (type_b == DoubleExpr && type_a == IntExpr) {
    implicitly_convert(DoubleExpr, IntExpr, &expr->data.binary->a);
    return DoubleExpr;
  }
  // types must match
  return type_a;
}

ExpressionType analyze_strnumeric_binary(Expression *expr) {
  if (expr == NULL || expr->data.binary == NULL) {
    error_exit(ASSERTION_ERR);
  }

  switch (expr->kind) {
  case BinaryAdd:
    break;
  default:
    error_exit(ASSERTION_ERR);
  }

  ExpressionType type_a = infer_expression_type(expr->data.binary->a);
  ExpressionType type_b = infer_expression_type(expr->data.binary->b);

  if (type_a == StringExpr && type_b == StringExpr) {
    return StringExpr;
  }

  if (!is_numeric(type_a) || !is_numeric(type_b)) {
    fprintf(stderr,
            "Operator `%s` only supports numeric operands and strings\n",
            stringify_operator(expr->kind));
    error_exit(TYPE_ERR);
  }

  if (type_a == DoubleExpr && type_b == IntExpr) {
    implicitly_convert(DoubleExpr, IntExpr, &expr->data.binary->b);
    return DoubleExpr;
  } else if (type_b == DoubleExpr && type_a == IntExpr) {
    implicitly_convert(DoubleExpr, IntExpr, &expr->data.binary->a);
    return DoubleExpr;
  }
  // types must match
  return type_a;
}

ExpressionType analyze_comp_binary(Expression *expr) {
  if (expr == NULL || expr->data.binary == NULL) {
    error_exit(ASSERTION_ERR);
  }

  switch (expr->kind) {
  case OpLt:
  case OpLte:
  case OpGt:
  case OpGte:
  case OpEq:
  case OpNeq:
    break;
  default:
    error_exit(ASSERTION_ERR);
  }

  ExpressionType type_a = infer_expression_type(expr->data.binary->a);
  ExpressionType type_b = infer_expression_type(expr->data.binary->b);

  // lexical comparison between strings is also allowed
  if (type_a == StringExpr && type_b == StringExpr) {
    return BooleanExpr;
  }

  if (!is_numeric(type_a) || !is_numeric(type_b)) {
    fprintf(stderr,
            "Operator `%s` only supports numeric operands and strings\n",
            stringify_operator(expr->kind));
    error_exit(TYPE_ERR);
  }

  if (type_a == DoubleExpr && type_b == IntExpr) {
    implicitly_convert(DoubleExpr, IntExpr, &expr->data.binary->b);
  } else if (type_b == DoubleExpr && type_a == IntExpr) {
    implicitly_convert(DoubleExpr, IntExpr, &expr->data.binary->a);
  }

  return BooleanExpr;
}

ExpressionType analyze_logic_binary(Expression *expr) {
  if (expr == NULL || expr->data.binary == NULL) {
    error_exit(ASSERTION_ERR);
  }

  switch (expr->kind) {
  case LogicalAnd:
  case LogicalOr:
    break;
  default:
    error_exit(ASSERTION_ERR);
  }

  ExpressionType type_a = infer_expression_type(expr->data.binary->a);
  ExpressionType type_b = infer_expression_type(expr->data.binary->b);

  if (type_a != BooleanExpr || type_b != BooleanExpr) {
    fprintf(stderr, "Operator `%s` only supports boolean operands\n",
            stringify_operator(expr->kind));
    error_exit(TYPE_ERR);
  }

  return BooleanExpr;
}

ExpressionType infer_expression_type(Expression *expr) {
  if (expr == NULL) {
    error_exit(ASSERTION_ERR);
  }

  ExpressionType type = UnitExpr;

  switch (expr->kind) {
  case IntegerLiteral:
    return IntExpr;
  case DoubleLiteral:
    return DoubleExpr;
  case StringLiteral:
    return StringExpr;
  case BoolLiteral:
    return BooleanExpr;
  case UnitLiteral:
    return UnitExpr;

  case IdentifierExpression:
    return infer_variable_type(expr);

  case FunctionCallExpression:
    return analyze_function_call(expr);

  case UnaryPos:
  case UnaryNeg:
    type = infer_expression_type(expr->data.unary->operand);
    if (!is_numeric(type)) {
      fprintf(stderr, "No `%s` operator for type %s\n",
              stringify_operator(expr->kind), stringify_type(type));
      error_exit(TYPE_ERR);
    }
    return type;

  case BinaryMul:
  case BinaryDiv:
  case BinarySub:
    return analyze_numeric_binary(expr);

  case BinaryAdd:
    return analyze_strnumeric_binary(expr);

  case OpLt:
  case OpLte:
  case OpGt:
  case OpGte:
  case OpEq:
  case OpNeq:
    return analyze_comp_binary(expr);

  case UnaryNot:
    type = infer_expression_type(expr->data.unary->operand);
    if (type != BooleanExpr) {
      fprintf(stderr,
              "The `!` operator supports only boolean operands, not %s\n",
              stringify_type(type));
      error_exit(TYPE_ERR);
    }
    return BooleanExpr;

  case LogicalAnd:
  case LogicalOr:
    return analyze_logic_binary(expr);
  }

  // unreachable
  return UnitExpr;
}

bool returns_early(Statement *statement) {
  if (statement == NULL) {
    return false;
  }

  switch (statement->kind) {
  case ExpressionStmt:
  case DeclarationStmt:
  case AssignmentStmt:
  case WhileStmt: // body never has to run
    return returns_early(statement->next);
  case ConditionalStmt:
    return returns_early(statement->next) ||
           (returns_early(
                statement->value.conditional->true_branch->statements) &&
            (statement->value.conditional->false_branch == NULL ||
             returns_early(
                 statement->value.conditional->false_branch->statements)));
  case ReturnStmt:
    return true;
  }

  // unreachable
  return false;
}

void analyze_block(StatementBlock *block, ExpressionType expected_eval_type,
                   FnParam *args);

// returns the value of the last statement
ExpressionType analyze_statements(Statement *statement) {
  if (statement == NULL) {
    error_exit(ASSERTION_ERR);
  }

  Statement *next = statement->next;
  ExpressionType type = UnknownExpr;
  ExpressionType expected_type = get_expected_eval();
  Symbol *symbol_buffer = NULL;

  switch (statement->kind) {
  case ExpressionStmt:
    if (next != NULL) {
      infer_expression_type(statement->value.expression);
      return analyze_statements(next);
    } else {
      type = infer_expression_type(statement->value.expression);

      if (is_function_scope(current_scope) &&
          get_expected_return() == UnitExpr) {
        return UnitExpr;
      }

      if (!compare_types(expected_type, type)) {
        if (implicitly_convert(expected_type, type,
                               &statement->value.expression)) {
          type = expected_type;
        } else {
          error_exit(TYPE_ERR);
        }
      }
      return type;
    }
  case DeclarationStmt:
    type = infer_expression_type(statement->value.declaration->value);
    if (!compare_types(statement->value.declaration->type, type)) {
      if (implicitly_convert(statement->value.declaration->type, type,
                             &statement->value.declaration->value)) {
        type = statement->value.declaration->type;
      } else {
        error_exit(TYPE_ERR);
      }
    }
    statement->value.declaration->type = type;

    symbol_buffer = malloc(sizeof(Symbol));
    symbol_buffer->id = statement->value.declaration->symbol;
    symbol_buffer->kind = Variable;
    symbol_buffer->data.var = statement->value.declaration;
    insert_symbol(symbol_buffer, get_current_scope());

    if (next != NULL) {
      return analyze_statements(next);
    } else {
      if (compare_types(expected_type, UnitExpr)) {
        return UnitExpr;
      } else {
        error_exit(TYPE_ERR);
      }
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
    if (!compare_types(symbol_buffer->data.var->type, type) &&
        !implicitly_convert(symbol_buffer->data.var->type, type,
                            &statement->value.assignment->value)) {
      error_exit(TYPE_ERR);
    }
    if (next != NULL) {
      return analyze_statements(next);
    } else {
      if (compare_types(expected_type, UnitExpr)) {
        return UnitExpr;
      } else {
        error_exit(TYPE_ERR);
      }
    }
  case ConditionalStmt:
    type = infer_expression_type(statement->value.conditional->condition);
    if (!compare_types(BooleanExpr, type)) {
      error_exit(TYPE_ERR);
    }

    bool both_branches_unit = false;
    analyze_block(statement->value.conditional->true_branch, UnknownExpr, NULL);
    if (statement->value.conditional->false_branch != NULL) {
      analyze_block(statement->value.conditional->false_branch, UnknownExpr,
                    NULL);
      both_branches_unit =
          statement->value.conditional->true_branch->eval_type == UnitExpr &&
          statement->value.conditional->false_branch->eval_type == UnitExpr;
    }

    if (next != NULL) {
      return analyze_statements(next);
    } else {
      if (expected_type == UnitExpr || returns_early(statement) ||
          (expected_type == UnknownExpr && both_branches_unit)) {
        return UnitExpr;
      } else {
        fprintf(stderr, "An if statement is allowed to be at the end of a "
                        "function body only if:\n"
                        "  - the function returns Unit\n"
                        "  - all branches return early\n"
                        "  - all branches evaluate to Unit\n");
        error_exit(TYPE_ERR);
      }
    }
  case WhileStmt:
    type = infer_expression_type(statement->value.whileStmt->condition);
    if (!compare_types(BooleanExpr, type)) {
      error_exit(TYPE_ERR);
    }

    analyze_block(statement->value.whileStmt->body, UnknownExpr, NULL);

    if (next != NULL) {
      return analyze_statements(next);
    } else {
      if (compare_types(expected_type, UnitExpr)) {
        return UnitExpr;
      } else {
        error_exit(TYPE_ERR);
      }
    }
  case ReturnStmt:
    expected_type = get_expected_return();
    if (expected_type == UnknownExpr) {
      fprintf(stderr, "Return statements are only allowed in functions that "
                      "have an explicit return type\n");
      error_exit(TYPE_ERR);
    }

    if (statement->value.returnStmt->value == NULL) {
      if (expected_type != UnitExpr) {
        fprintf(stderr,
                "Bare return is only allowed in functions that return Unit\n");
        error_exit(TYPE_ERR);
      } else {
        type = UnitExpr;
      }
    } else {
      type = infer_expression_type(statement->value.returnStmt->value);
      if (expected_type != UnitExpr && !compare_types(expected_type, type)) {
        if (implicitly_convert(expected_type, type,
                               &statement->value.returnStmt->value)) {
          type = expected_type;
        } else {
          fprintf(stderr, "Expected %s, but returned %s\n",
                  stringify_type(expected_type), stringify_type(type));
          error_exit(TYPE_ERR);
        }
      }
    }

    if (next != NULL) {
      // TODO: statement position metadata
      fprintf(stderr, "Unreachable code after return\n");
      analyze_statements(next);
    } else {
      if (is_function_scope(current_scope)) {
        if (expected_type == UnitExpr) {
          return UnitExpr;
        }
      } else {
        type = UnitExpr;
      }

      expected_type = get_expected_eval();
      if (compare_types(expected_type, type)) {
        return UnitExpr;
      } else {
        error_exit(TYPE_ERR);
      }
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

  push_scope(expected_return);
  insert_params(params, get_current_scope());
  block->scope_id = get_current_scope();
  block->eval_type = analyze_statements(block->statements);
  pop_scope();
}

void insert_functions(FnDef *fn) {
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
  } else {
    insert_symbol(sym, get_current_scope());
  }

  insert_functions(fn->next);
}

void analyze_function(FnDef *fn) {
  if (fn == NULL) {
    error_exit(ASSERTION_ERR);
  }

  if (bvs_search(analyzed_functions, fn->id) != NULL) {
    return;
  }

  if (is_currently_analyzing(fn->id)) {
    if (fn->return_type == UnknownExpr) {
      fprintf(stderr,
              "Function %s recurses, so it must have an annotated type\n",
              fn->id);
      error_exit(SEMANTIC_ERR);
    }
    return;
  }

  push_analyzing(fn->id);

  if (fn->is_main && fn->params != NULL) {
    fprintf(
        stderr,
        "%s cannot have any parameters, because it is annotated as `@main`\n",
        fn->id);
    error_exit(CARDINALITY_ERR);
  }

  analyze_block(fn->body, fn->return_type, fn->params);
  ExpressionType type = fn->body->eval_type;

  if (fn->return_type == UnknownExpr) {
    fn->return_type = type;
  } else {
    // types are checked in body analysis
  }

  if (fn->is_main && fn->return_type != UnitExpr) {
    fprintf(stderr, "%s must return Unit, because it is annotated as `@main`\n",
            fn->id);
    error_exit(TYPE_ERR);
  }

  pop_analyzing();
  bvs_insert(&analyzed_functions, fn->id, fn);
}

void analyze_functions(FnDef *fn) {
  while (fn != NULL) {
    analyze_function(fn);
    fn = fn->next;
  }
}

void analyze_program(Program *program) {
  if (program == NULL) {
    error_exit(ASSERTION_ERR);
  }

  init_symtable();
  bvs_init(&analyzed_functions);
  // doesn't analyze, to allow out of order type inference
  insert_functions(program->functions);

  analyze_functions(program->functions);

  if (get_main() == NULL) {
    error_exit(MISSING_ERR);
  }

  bvs_dispose(&analyzed_functions);
}
