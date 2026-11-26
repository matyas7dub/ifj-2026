/*
 * IFJ Implementace překladače imperativního jazyka IFJ26
 * Varianta - vv-BVS
 *
 * Autoři:  xsedmim00 - Matyáš Sedmidubský
 */

#include "ast_dump.h"
#include "expression.h"
#include <stdio.h>

const char *dump_type_name(ExpressionType type) {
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
  case UnaryNot:
    printf("(%s ", kind);
    print_expression(expr->data.unary->operand);
    putchar(')');
    break;

  case FunctionCallExpression:
    printf("(FnCall %s",
           expr->data.call->fn != NULL ? expr->data.call->fn : "?");
    for (FnArg *arg = expr->data.call->args; arg != NULL; arg = arg->next) {
      putchar(' ');
      print_expression(arg->arg);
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
        printf(": %s", dump_type_name(decl->type));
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
      print_statements(cond->true_branch->statements, depth + 1);
      print_indent(depth);
      fputs("else\n", stdout);
      print_statements(cond->false_branch->statements, depth + 1);
      continue; // branches already ended with a newline
    }

    case WhileStmt: {
      const While *whileStmt = stmt->value.whileStmt;
      fputs("while ", stdout);
      print_expression(whileStmt->condition);
      putchar('\n');
      print_statements(whileStmt->body->statements, depth + 1);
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

void dump_program(const Program *program) {
  for (const FnDef *fn = program->functions; fn != NULL; fn = fn->next) {
    printf("func %s(", fn->id);
    for (const FnParam *param = fn->params; param != NULL;
         param = param->next) {
      printf("%s%s: %s", param == fn->params ? "" : ", ", param->dec.symbol,
             dump_type_name(param->dec.type));
    }
    printf(") -> %s\n", dump_type_name(fn->return_type));
    print_statements(fn->body->statements, 1);
  }
}
