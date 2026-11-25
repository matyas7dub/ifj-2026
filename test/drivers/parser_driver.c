// parser_driver.c -- filter driver for the parser.
//
// Reads IFJ source on stdin, parses it and dumps the resulting AST on
// stdout. On a syntax error the parser calls error_exit(), so the process
// dies with the proper exit code before anything is printed.

#include "expression.h"
#include "parser.h"

#include <stdio.h>

static const char *stringify_expr_type(ExpressionType type) {
  switch (type) {
  case IntExpr:
    return "Int";
  case DoubleExpr:
    return "Double";
  case StringExpr:
    return "String";
  case UnitExpr:
    return "Unit";
  case BooleanExpr:
    return "Boolean";
  case UnknownExpr:
    return "?";
  default:
    return "INVALID";
  }
}

static void print_expression(const Expression *expr) {
  if (expr == NULL) {
    fputs("(no expression)", stdout);
    return;
  }

  const char *kind = expression_kind_to_string(expr->kind);

  switch (expr->kind) {
  // Listy: kind + attribute text
  case IntegerLiteral:
  case DoubleLiteral:
  case StringLiteral:
  case BoolLiteral:
  case UnitLiteral:
  case IdentifierExpression:
    printf("(%s %s)", kind, expr->data.text != NULL ? expr->data.text : "?");
    break;

  // Unární operátory
  case UnaryPos:
  case UnaryNeg:
    printf("(%s ", kind);
    print_expression(expr->data.unary->operand);
    putchar(')');
    break;

  case FunctionCallExpression:
    printf("(FnCall %s",
           expr->data.call->fn != NULL ? expr->data.call->fn : "?");
    for (uint32_t i = 0; i < expr->data.call->arg_count; i++) {
      putchar(' ');
      print_expression(expr->data.call->args[i]);
    }
    putchar(')');
    break;

  // Binární operátory
  default:
    printf("(%s ", kind);
    print_expression(expr->data.binary->a);
    putchar(' ');
    print_expression(expr->data.binary->b);
    putchar(')');
    break;
  }
}

static void print_indent(int depth) {
  for (int i = 0; i < depth; i++) {
    fputs("  ", stdout);
  }
}

static void print_statements(const Statement *stmts, int depth) {
  for (const Statement *stmt = stmts; stmt != NULL; stmt = stmt->next) {
    print_indent(depth);

    switch (stmt->kind) {
    case ExpressionStmt:
      fputs("expr ", stdout);
      print_expression(stmt->value.expression);
      break;

    case DeclarationStmt: {
      const Declaration *decl = stmt->value.declaration;
      printf("%s %s", decl->constant ? "val" : "var", decl->symbol);
      if (decl->type != UnknownExpr) {
        printf(": %s", stringify_expr_type(decl->type));
      }
      fputs(" = ", stdout);
      print_expression(decl->value);
      break;
    }

    case AssignmentStmt:
      printf("assign %s = ", stmt->value.assignment->symbol);
      print_expression(stmt->value.assignment->value);
      break;

    case ConditionalStmt: {
      const Conditional *cond = stmt->value.conditional;
      fputs("if ", stdout);
      print_expression(cond->condition);
      putchar('\n');
      print_statements(cond->true_branch, depth + 1);
      print_indent(depth);
      fputs("else\n", stdout);
      print_statements(cond->false_branch, depth + 1);
      continue; // branches already ended with a newline
    }

    case WhileStmt: {
      const While *whileStmt = stmt->value.whileStmt;
      fputs("while ", stdout);
      print_expression(whileStmt->condition);
      putchar('\n');
      print_statements(whileStmt->body, depth + 1);
      continue; // body already ended with a newline
    }

    case ReturnStmt:
      fputs("return ", stdout);
      print_expression(stmt->value.returnStmt->value);
      break;
    }

    putchar('\n');
  }
}

static void print_program(const Program *program) {
  for (const FnDef *fn = program->functions; fn != NULL; fn = fn->next) {
    printf("func %s(", fn->id);
    for (const FnParam *param = fn->params; param != NULL;
         param = param->next) {
      printf("%s%s: %s", param == fn->params ? "" : ", ", param->id,
             stringify_expr_type(param->type));
    }
    printf(") -> %s\n", stringify_expr_type(fn->return_type));
    print_statements(fn->body, 1);
  }
}

int main(void) {
  input_string = string_malloc();
  string_input(&input_string);
  Tokens tokens = get_tokens(&input_string);

  Program *program = parse_program(tokens.arrayPtr, tokens.length);
  free_tokens(&tokens);
  string_free(&input_string);

  print_program(program);

  free_program(program);
  return 0;
}
