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

/*
  Precedencni tabulka pro IFJ26
  Sloupce a radky v pořadí:
  0: TOKEN_PLUS (+)
  1: TOKEN_MINUS (-)
  2: TOKEN_MUL (*)
  3: TOKEN_DIV (/)
  4: TOKEN_LESS (<)
  5: TOKEN_LESS_EQ (<=)
  6: TOKEN_GREATER (>)
  7: TOKEN_GREATER_EQ (>=)
  8: TOKEN_EQ (==)
  9: TOKEN_NOT_EQ (!=)
  10: SYMBOL_OPENING_ROUND_BRACKET (()
  11: SYMBOL_CLOSING_ROUND_BRACKET ())
  12: TOKEN_IDENTIFIER / LITERAL (i)
  13: SYMBOL_EOF / END ($)

  Legenda relací:
  '<' (0 / SHIFT)
  '>' (1 / REDUCE)
  '=' (2 / EQUAL)
  'E' (3 / ERROR)
*/

// Vstupy/Symboly:
//                +    -    *    /    <   <=    >   >=   ==   !=    (    )    i    $

// Dopředná deklarace struktury Expression, aby ji StackItem mohl použít
typedef struct SExpression Expression;

extern char prec_table[16][16];

typedef enum EExpressionType {
  IntExpr,
  DoubleExpr,
  StringExpr,
  UnitExpr,
  BooleanExpr,
  UnknownExpr
} ExpressionType;

typedef enum EExpressionKind {
    // --- Listy (Termy: literály a identifikátory) ---
    IntegerLiteral,
    DoubleLiteral,
    StringLiteral,
    BoolLiteral,
    UnitLiteral,
    IdentifierExpression, // Identifikátor proměnné (např. 'a')

    // --- Unární operátory (priorita 1) ---
    UnaryPos, // unární +
    UnaryNeg, // unární -

    // --- Binární operátory (priorita 2 až 5) ---
    BinaryMul,     // * (priorita 2, levá)
    BinaryDiv,     // / (priorita 2, levá)
    BinaryAdd,     // + (priorita 3, levá - pro čísla i řetězce/konkatenaci)
    BinarySub,     // - (priorita 3, levá)
    
    // --- Relační operátory (priorita 4 a 5) ---
    OpLt,          // <  (priorita 4, bez asociativity)
    OpLte,         // <= (priorita 4, bez asociativity)
    OpGt,          // >  (priorita 4, bez asociativity)
    OpGte,         // >= (priorita 4, bez asociativity)
    OpEq,          // == (priorita 5, bez asociativity)
    OpNeq          // != (priorita 5, bez asociativity)
} ExpressionKind;

const char *expression_kind_to_string(ExpressionKind kind);
int map_token_to_index(TokenType type);

typedef struct SUnaryExpression {
    Expression *operand;
} UnaryExpression;

typedef struct SBinaryExpression {
    Expression *a;
    Expression *b;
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
    char *text;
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
