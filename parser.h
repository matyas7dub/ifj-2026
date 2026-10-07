#ifndef PARSER_H
#define PARSER_H

#include <stdbool.h>
#include <stdint.h>

#include "scanner.h"

/* LL Gramatika

// ZACATEK PROGRAMU A HLAVNI STRUKTURA
<start> -> import ifj26.* <program>
<program> -> <definice-fce> <definice-funkci>

// SEZNAM DEFINIC FUNKCI
<definice-funkci> -> <definice-fce> <definice-funkci>
<definice-funkci> -> e

// DEFINICE FUNKCE
<definice-funkce> -> def  id (<parametry-1>) <dobrovolna-definice-typu> =
<zacatek-list-prikazu>

// SEZNAM PARAMETRU
<parametry-1> -> id: <typ> <parametry-2>
<parametry-1> -> e
<parametry-2> -> , id: <typ> <parametry-2>
<parametry-2> -> e

// BLOK KODU
//blok musí mit telo proto toto pravidlo
<zacatek-list-prikazu> -> <prikaz> <list-prikazu>
<list-prikazu> -> <prikaz> <list-prikazu>
<list-prikazu> -> e

// SAMOSTATNY VYRAZ JAKO PRIKAZ
<prikaz> -> vyraz

// PRIRAZENI PROMENNE
<prikaz> -> id <prirazeni-nebo-volani>
<prirazeni-nebo-volani> -> (<seznam-argumentu-1>)
<prirazeni-nebo-volani> -> = <vyraz-nebo-volani>

<vyraz-nebo-volani> -> vyraz
<vyraz-nebo-volani> -> <prirazeni-nebo-volani-1>)

// SEZNAM ARGUMENTU
<seznam-argumentu-1> -> id <seznam-argumentu-2>
<seznam-argumentu-1> -> literal <seznam-argumentu-2>
<seznam-argumentu-1> -> e
<seznam-argumentu-2> -> , id <seznam-argumentu-2>
<seznam-argumentu-2> -> , literal <seznam-argumentu-2>
<seznam-argumentu-2> -> e

// DEFINICE PROMENNE
<prikaz> -> var <definice-promenne>
<prikaz> -> val <definice-promenne>
<definice-promenne> -> <typ-promenne> id <dobrovolna-definice-typu> =
<výraz-nebo-volání> <typ-promenne> -> var <typ-promenne> -> val

<dobrovolna-definice-typu> -> : <typ>
<dobrovolna-definice-typu> -> e

// IF
<prikaz> -> if <if>
// else je povinna (bez rozsireni)
<if> -> <podminka> then <zacatek-list-prikazu> else <zacatek-list-prikazu>

// WHILE
<prikaz> -> while <while>
<while> -> <podminka> do <zacatek-list-prikazu>

// TYPY
<typ> -> Int
<typ> -> Double
<typ> -> String
<typ> -> Unit

// PODMINKA
<podmínka> -> <promenna-nebo-vyraz> <relacni-operator> <promenna-nebo-vyraz>

// RELACNI OPERATORY
<relacni-operator> -> <
<relacni-operator> -> <=
<relacni-operator> -> >
<relacni-operator> -> >=
<relacni-operator> -> ==
<relacni-operator> -> !=

// RETURN
<prikaz> -> return <return>
<return> -> vyraz
<return> -> id
<return> -> literal
<return> -> e

*/

typedef enum EExpressionType {
  IntExpr,
  DoubleExpr,
  StringExpr,
  UnitExpr,
  BooleanExpr,
  UnknownExpr
} ExpressionType;

typedef enum EExpressionKind {
  IntegerLiteral,
  IntegerPos, // unary +
  IntegerNeg, // unary -
  IntegerMul,
  IntegerDiv,
  IntegerAdd, // binary +
  IntegerSub, // binary -
  IntegerLt,
  IntegerLte,
  IntegerGt,
  IntegerGte,
  IntegerEq,
  IntegerNeq,

  DoubleLiteral,
  DoublePos,
  DoubleNeg,
  DoubleMul,
  DoubleDiv,
  DoubleAdd,
  DoubleSub,
  DoubleLt,
  DoubleLte,
  DoubleGt,
  DoubleGte,
  DoubleEq,
  DoubleNeq,

  StringLiteral,
  StringConcat,
  // lexicographical comparisons
  StringLt,
  StringLte,
  StringGt,
  StringGte,
  StringEq,
  StringNeq,

  FnCallExpression,

  BoolLiteral,
  BoolNot,
  BoolAnd,
  BoolOr,

  UnitLiteral
} ExpressionKind;

typedef struct SUnaryExpression {
  char *symbol;
} UnaryExpression;

typedef struct SBinaryExpression {
  char *a;
  char *b;
} BinaryExpression;

typedef struct SFnCall {
  char *fn;
  ExpressionKind *args;
  uint32_t arg_count;
  ExpressionKind *out;
} FnCall;

typedef union UExpressionValue {
  UnaryExpression *unary;
  BinaryExpression *binary;
  FnCall *call;
} ExpressionValue;

typedef struct SExpression {
  ExpressionKind kind;
  ExpressionValue data;
} Expression;

typedef struct SDeclaration {
  bool constant;
  char *symbol;
  ExpressionType type;
  Expression *value;
} Declaration;

typedef struct SAssignment {
  char *symbol;
  Expression *value;
} Assignment;

typedef struct SReturn {
  Expression *value;
} Return;

typedef struct SConditional Conditional;
typedef struct SWhile While;

// Stmt == Statement
typedef enum EStatementKind {
  ExpressionStmt,
  DeclarationStmt,
  AssignmentStmt,
  ConditionalStmt,
  WhileStmt,
  ReturnStmt,
} StatementKind;

typedef union UStatementUnion {
  Expression *expression;
  Declaration *declaration;
  Assignment *assignment;
  Conditional *conditional;
  While *whileStmt;
  Return *returnStmt;
  void *ptr; // used for simpler allocation
} StatementUnion;

typedef struct SStatement Statement;
struct SStatement {
  Statement *next;
  StatementKind kind;
  StatementUnion value;
};

struct SConditional {
  Expression *condition;
  Statement *true_branch;
  Statement *false_branch;
};

struct SWhile {
  Expression *condition;
  Statement *body;
};

typedef struct SFnParam FnParam;
struct SFnParam {
  FnParam *next;
  char *id;
  ExpressionType type;
};

typedef struct SFnDef FnDef;
struct SFnDef {
  FnDef *next;
  char *id;
  FnParam *params;
  ExpressionType return_type;
  Statement *body;
};

typedef struct SProgram {
  FnDef *functions;
} Program;

Program parse_program(Token *tokens, uint32_t token_count);

#endif
