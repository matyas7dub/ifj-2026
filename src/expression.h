/*
 * IFJ Implementace překladače imperativního jazyka IFJ26
 * Varianta - vv-BVS
 *
 * Autoři:  xohnut01 - Martin Ohnút
 */

#ifndef EXPRESSION_H
#define EXPRESSION_H

#include "parser.h"
#include "scanner.h"
#include "stack.h"

typedef enum EExpressionKind {
  /* Literals */
  IntegerLiteral,
  DoubleLiteral,
  StringLiteral,
  BoolLiteral,
  UnitLiteral,
  IdentifierExpression, // Identifikátor proměnné (např. 'a')
  FunctionCallExpression,

  /* Unary operators */
  UnaryPos, // +
  UnaryNeg, // -

  /* Binary operators */
  BinaryMul, // *
  BinaryDiv, // /
  BinaryAdd, // +
  BinarySub, // -

  /* Compare operators */
  OpLt,  //  <
  OpLte, // <=
  OpGt,  //  >
  OpGte, // >=
  OpEq,  // ==
  OpNeq, // !=

  /* Logical operators */
  UnaryNot,   // !
  LogicalAnd, // &&
  LogicalOr   // ||
} ExpressionKind;

typedef struct SExpression Expression;

typedef struct SUnaryExpression {
  Expression *operand;
} UnaryExpression;

typedef struct SBinaryExpression {
  Expression *a;
  Expression *b;
} BinaryExpression;

typedef struct SFnArg FnArg;
struct SFnArg {
  Expression *arg;
  ExpressionType type;
  FnArg *next;
};

typedef struct SFnCall {
  char *fn;
  FnArg *args;
} FnCall;

typedef union UExpressionValue {
  UnaryExpression *unary;
  BinaryExpression *binary;
  FnCall *call;
  char *text;
} ExpressionValue;

struct SExpression {
  ExpressionKind kind;
  ExpressionValue data;
  uint32_t line;
};

const char *expression_kind_to_string(ExpressionKind kind);
int map_token_to_index(TokenType type);

/* Analyzes the expression using precedence parsing */
Expression *parse_expression(void);

/* Parses the expression, which may be empty */
Expression *parse_expression_maybe(void);

/* Creates leaf expression (literals) */
Expression *create_leaf_expression(StackItem item);

/* Creates an expression with a unary operator */
Expression *create_unary_expression(TokenType op, Expression *operand,
                                    uint32_t line);

/* Creates an expression with a binary operator */
Expression *create_binary_expression(TokenType op, Expression *left,
                                     Expression *right, uint32_t line);

/* Deallocates expression memory */
void free_expression(Expression *node);

/* Converts an expression type to a string, used for debugging */
const char *expression_kind_to_string(ExpressionKind kind);

/* Prints the AST for debugging. */
void debug_print_ast(Expression *node, int depth);

/* Converts a token type to its precedence table index. */
int map_token_to_index(TokenType type);

#endif