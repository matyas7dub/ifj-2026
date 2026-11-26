/*
 * IFJ Implementace překladače imperativního jazyka IFJ26
 * Varianta - vv-BVS
 *
 * Autoři:  xsedmim00 - Matyáš Sedmidubský
 */

#include "callers.h"
#include "error.h"
#include "expression.h"
#include "parser.h"
#include "symtable.h"
#include <stdlib.h>
#include <string.h>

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
  ScopeStack *head = checked_malloc(sizeof(ScopeStack));

  head->id = new_scope(get_current_scope());
  head->expected_type = expected_type;
  head->prev = current_scope;
  current_scope = head;
}
void pop_scope() {
  if (current_scope == NULL) {
    error_exit(ASSERTION_ERR);
  }

  ScopeStack *old = current_scope;
  current_scope = old->prev;
  free(old);
}
// pushes the root scope to allow analyzing multiple functions at the same time
void goto_root_scope() {
  ScopeStack *head = checked_malloc(sizeof(ScopeStack));

  head->id = ROOT_SCOPE;
  head->prev = current_scope;
  current_scope = head;
}
typedef struct SCallChain {
  char *id;
  struct SCallChain *prev;
} CallChain;
static CallChain *current_fn = NULL;
void push_fn(char *id) {
  if (id == NULL) {
    error_exit(ASSERTION_ERR);
  }

  CallChain *head = checked_malloc(sizeof(CallChain));

  head->id = id;
  head->prev = current_fn;
  current_fn = head;
}
void pop_fn() {
  if (current_fn == NULL) {
    error_exit(ASSERTION_ERR);
  }

  CallChain *old = current_fn;
  current_fn = old->prev;
  free(old);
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

    Expression *conversion_expr = checked_malloc(sizeof(Expression));
    FnCall *conversion_call = checked_malloc(sizeof(FnCall));
    char *fn = checked_strdup("$toDouble");
    FnArg *conversion_arg = checked_malloc(sizeof(FnArg));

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
void overload_builtin(char **builtin, FnArg **args) {
  if (builtin == NULL || args == NULL) {
    error_exit(ASSERTION_ERR);
  }

  char *new_name;
  if (strcmp(*builtin, "print") == 0) {
    if (*args == NULL) {
      // shouldn't happen
      error_exit(ARITY_ERR);
    }

    switch ((*args)->type) {
    case IntExpr:
      new_name = checked_strdup("$printInt");
      break;
    case DoubleExpr:
      new_name = checked_strdup("$printDouble");
      break;
    case StringExpr:
      new_name = checked_strdup("$printString");
      break;
    case UnitExpr:
      new_name = checked_strdup("$printUnit");
      break;
    case BooleanExpr:
      new_name = checked_strdup("$printBoolean");
      break;
    case UnknownExpr:
      error_exit(ASSERTION_ERR);
    }

    free(*builtin);
    *builtin = new_name;
  } else if (strcmp(*builtin, "toStr") == 0) {
    if (*args == NULL) {
      error_exit(ARITY_ERR);
    }

    switch ((*args)->type) {
    case IntExpr:
      new_name = checked_strdup("$toStrInt");
      break;
    case DoubleExpr:
      new_name = checked_strdup("$toStrDouble");
      break;
    case StringExpr:
      new_name = checked_strdup("$toStrString");
      break;
    case UnitExpr:
      new_name = checked_strdup("$toStrUnit");
      break;
    case BooleanExpr:
      new_name = checked_strdup("$toStrBoolean");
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
    error_line(MISSING_ERR, expr->line, "Use of undeclared variable \"%s\"\n",
               expr->data.text);
  }

  if (sym->data.var == NULL) {
    error_exit(ASSERTION_ERR);
  }

  switch (sym->kind) {
  case Variable:
    return sym->data.var->type;
  case Function:
    error_line(TYPE_ERR, expr->line,
               "Expected variable identifier, got function \"%s\"\n", sym->id);
  }

  // unreachable
  return UnitExpr;
}

void analyze_args(char *fn, FnParam *params, FnArg *args, uint32_t line) {
  if (params != NULL && args == NULL) {
    error_line(ARITY_ERR, line, "Function %s called with too few arguments\n",
               fn);
  } else if (params == NULL && args != NULL) {
    error_line(ARITY_ERR, line, "Function %s called with too many arguments\n",
               fn);
  } else if (params == NULL || args == NULL) {
    // called nullary function without arguments
    return;
  }

  if (args->type == UnknownExpr) {
    args->type = infer_expression_type(args->arg);
  }
  if (!compare_types(params->dec.type, args->type) &&
      !implicitly_convert(params->dec.type, args->type, &args->arg)) {
    error_line(ARITY_ERR, line,
               "%s argument doesn't match the \"%s\" parameter of %s\n",
               stringify_type(args->type), params->dec.symbol, fn);
  }

  analyze_args(fn, params->next, args->next, line);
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
    if (sym->kind != Function) {
      error_line(TYPE_ERR, expr->line,
                 "Expected function identifier, got variable \"%s\"\n",
                 sym->id);
    }
    fn = sym->data.fn;

    // everyone in the call chain can reach this function
    for (CallChain *caller = current_fn; caller != NULL;
         caller = caller->prev) {
      add_reachable(caller->id, fn->id);
    }

    // analyze only user functions, since builtins lack a body
    goto_root_scope();
    analyze_function(fn);
    pop_scope();
  } else {
    fn = get_builtin(expr->data.call->fn, expr->data.call->args);
    if (fn != NULL) {
      overload_builtin(&expr->data.call->fn, &expr->data.call->args);
    }
  }

  if (fn == NULL) {
    error_line(MISSING_ERR, expr->line, "Use of undeclared function \"%s\"\n",
               expr->data.call->fn);
  }

  analyze_args(fn->id, fn->params, expr->data.call->args, expr->line);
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
    error_line(TYPE_ERR, expr->line,
               "Operator `%s` only supports numeric operands\n",
               stringify_operator(expr->kind));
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
    error_line(TYPE_ERR, expr->line,
               "Operator `%s` only supports numeric operands and strings\n",
               stringify_operator(expr->kind));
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

  bool is_eq = false;
  switch (expr->kind) {
  case OpLt:
  case OpLte:
  case OpGt:
  case OpGte:
    break;
  case OpEq:
  case OpNeq:
    is_eq = true;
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

  // `==` and `!=` are allowed between any matching types
  if (is_eq && type_a == type_b) {
    return BooleanExpr;
  }

  if (!is_numeric(type_a) || !is_numeric(type_b)) {
    error_line(TYPE_ERR, expr->line,
               "Operator `%s` only supports numeric operands and strings\n",
               stringify_operator(expr->kind));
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
    error_line(TYPE_ERR, expr->line,
               "Operator `%s` only supports boolean operands\n",
               stringify_operator(expr->kind));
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
      error_line(TYPE_ERR, expr->line, "No `%s` operator for type %s\n",
                 stringify_operator(expr->kind), stringify_type(type));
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
      error_line(TYPE_ERR, expr->line,
                 "The `!` operator supports only boolean operands, not %s\n",
                 stringify_type(type));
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
        return true;
      }

      if (!compare_types(expected_type, type)) {
        if (implicitly_convert(expected_type, type,
                               &statement->value.expression)) {
          type = expected_type;
        } else {
          error_line(TYPE_ERR, statement->line,
                     "Expression should have a type of %s but has %s instead\n",
                     stringify_type(expected_type), stringify_type(type));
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
        error_line(TYPE_ERR, statement->line,
                   "Cannot declare %s with expression of type %s\n",
                   statement->value.declaration->symbol, stringify_type(type));
      }
    }
    statement->value.declaration->type = type;

    symbol_buffer = checked_malloc(sizeof(Symbol));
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
        error_line(TYPE_ERR, statement->line,
                   "This block cannot end with a declaration\n");
      }
    }
  case AssignmentStmt:
    type = infer_expression_type(statement->value.assignment->value);
    symbol_buffer =
        get_symbol(statement->value.assignment->symbol, get_current_scope());
    if (symbol_buffer == NULL) {
      error_line(MISSING_ERR, statement->line,
                 "Cannot assign to an undeclared variable %s\n",
                 statement->value.assignment->symbol);
    }
    if (symbol_buffer->kind != Variable || symbol_buffer->data.var->constant) {
      error_line(ASSIGN_ERR, statement->line, "Cannot assign to %s\n",
                 statement->value.assignment->symbol);
    }
    if (!compare_types(symbol_buffer->data.var->type, type) &&
        !implicitly_convert(symbol_buffer->data.var->type, type,
                            &statement->value.assignment->value)) {
      error_line(TYPE_ERR, statement->line,
                 "Cannot assign %s to a variable of type %s\n",
                 stringify_type(type),
                 stringify_type(symbol_buffer->data.var->type));
    }

    if (next != NULL) {
      return analyze_statements(next);
    } else {
      if (compare_types(expected_type, UnitExpr)) {
        return UnitExpr;
      } else {
        error_line(TYPE_ERR, statement->line,
                   "This block cannot end with an assigment\n");
      }
    }
  case ConditionalStmt:
    type = infer_expression_type(statement->value.conditional->condition);
    if (!compare_types(BooleanExpr, type)) {
      error_line(TYPE_ERR, statement->line,
                 "If statement condition must be of type Boolean\n");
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
      if (is_function_scope(current_scope)) {
        if (expected_type == UnitExpr || returns_early(statement) ||
            (expected_type == UnknownExpr && both_branches_unit)) {
          return UnitExpr;
        } else {
          error_line(TYPE_ERR, statement->line,
                     "\nAn if statement is allowed to be at the end of a "
                     "function body only if:\n"
                     "  - the function returns Unit\n"
                     "  - or all branches return early\n"
                     "  - or all branches evaluate to Unit\n");
        }
      } else {
        if (compare_types(expected_type, UnitExpr)) {
          return UnitExpr;
        } else {
          error_line(TYPE_ERR, statement->line,
                     "This block cannot end with an if statement\n");
        }
      }
    }
  case WhileStmt:
    type = infer_expression_type(statement->value.whileStmt->condition);
    if (!compare_types(BooleanExpr, type)) {
      error_line(TYPE_ERR, statement->line,
                 "Loop condition must be of type Boolean\n");
    }

    analyze_block(statement->value.whileStmt->body, UnknownExpr, NULL);

    if (next != NULL) {
      return analyze_statements(next);
    } else {
      if (compare_types(expected_type, UnitExpr)) {
        return UnitExpr;
      } else {
        error_line(TYPE_ERR, statement->line,
                   "This block cannot end with a loop\n");
      }
    }
  case ReturnStmt:
    expected_type = get_expected_return();
    if (expected_type == UnknownExpr) {
      error_line(TYPE_ERR, statement->line,
                 "Return statements are only allowed in functions that "
                 "have an explicit return type\n");
    }

    if (statement->value.returnStmt->value == NULL) {
      if (expected_type != UnitExpr) {
        error_line(
            TYPE_ERR, statement->line,
            "Bare return is only allowed in functions that return Unit\n");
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
          error_line(TYPE_ERR, statement->line,
                     "Expected %s, but returned %s\n",
                     stringify_type(expected_type), stringify_type(type));
        }
      }
    }

    if (next != NULL) {
      fprintf(stderr, "Unreachable code after return on line %u\n",
              statement->line);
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
        error_line(TYPE_ERR, statement->line,
                   "This block cannot end with a return\n");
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
    fprintf(stderr, "Function parameter %s of %s must have a known type\n",
            params->dec.symbol, current_fn->id);
    error_exit(TYPE_ERR);
  }

  Symbol *sym = checked_malloc(sizeof(Symbol));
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

  Symbol *sym = checked_malloc(sizeof(Symbol));
  sym->id = fn->id;
  sym->kind = Function;
  sym->data.fn = fn;
  fn->attributes &= ~(FN_ATTR_ANALYZED); // set analyzed to 0
  if (fn->attributes & FN_ATTR_MAIN) {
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

  // special case for direct recursion like err_recursion_unannotated
  if (fn->return_type == UnknownExpr) {
    for (CallChain *c = current_fn; c != NULL; c = c->prev) {
      if (strcmp(c->id, fn->id) == 0) {
        goto recursion_err;
      }
    }
  }

  if (fn->attributes & FN_ATTR_ANALYZED) {
    return;
  } else {
    fn->attributes |= FN_ATTR_ANALYZED;
  }

  push_fn(fn->id);

  if (fn->attributes & FN_ATTR_MAIN && fn->params != NULL) {
    fprintf(
        stderr,
        "%s cannot have any parameters, because it is annotated as `@main`\n",
        fn->id);
    error_exit(ARITY_ERR);
  }

  analyze_block(fn->body, fn->return_type, fn->params);
  ExpressionType type = fn->body->eval_type;

  if (fn->return_type == UnknownExpr) {
    if (recurses(fn->id)) {
    recursion_err:
      fprintf(stderr,
              "Function %s recurses, so it must have an annotated type\n",
              fn->id);
      error_exit(TYPE_ERR);
    }

    fn->return_type = type;
  } else {
    // types are checked in body analysis
  }

  if (fn->attributes & FN_ATTR_MAIN && fn->return_type != UnitExpr) {
    fprintf(stderr, "%s must return Unit, because it is annotated as `@main`\n",
            fn->id);
    error_exit(TYPE_ERR);
  }
  pop_fn();
}

void analyze_functions(FnDef *fn) {
  for (; fn != NULL; fn = fn->next) {
    analyze_function(fn);
  }
}

void analyze_program(Program *program) {
  if (program == NULL) {
    error_exit(ASSERTION_ERR);
  }

  // doesn't analyze, to allow out of order type inference
  insert_functions(program->functions);

  analyze_functions(program->functions);

  if (get_main() == NULL) {
    fprintf(stderr, "Missing @main function\n");
    error_exit(MISSING_ERR);
  }

  if (current_scope != NULL || current_fn != NULL) {
    error_exit(ASSERTION_ERR);
  }
}
