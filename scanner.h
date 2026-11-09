// Author: xhankod00

#ifndef IFJ_2026_SCANNER_H
#define IFJ_2026_SCANNER_H
#include <stddef.h>
#include <stdint.h>

typedef enum {
  // KEYWORDS
  TOKEN_DEF,        // def
  TOKEN_DO,         // do
  TOKEN_ELSE,       // else
  TOKEN_IF,         // if
  TOKEN_IMPORT,     // import
  TOKEN_RETURN,     // return
  TOKEN_THEN,       // then
  TOKEN_UNIT,       // unit
  TOKEN_VAL,        // val
  TOKEN_VAR,        // var
  TOKEN_WHILE,      // while
  TOKEN_BOOLEAN,    // boolean
  TOKEN_CASE,       // case
  TOKEN_CLASS,      // class
  TOKEN_EXTENSION,  // extension
  TOKEN_FOR,        // for
  TOKEN_LIST,       // list
  TOKEN_MATCH,      // match
  TOKEN_TYPE,       // type
  TOKEN_INT,        // int
  TOKEN_DOUBLE,     // double
  TOKEN_STRING,     // string
  TOKEN_TRUE,       // true
  TOKEN_FALSE,      // false
  TOKEN_NULL,       // null
  TOKEN_IDENTIFIER, // function name for example

  // SYMBOLS
  SYMBOL_MINUS,                   //-
  SYMBOL_MULTIPLY,                //*
  SYMBOL_PLUS,                    //+
  SYMBOL_DIVIDE,                  // /
  SYMBOL_EQUALS,                  // ==
  SYMBOL_NOT_EQUALS,              // !=
  SYMBOL_NOT,                     // !
  SYMBOL_AND,                     // &&
  SYMBOL_OR,                      // ||
  SYMBOL_GREATER,                 // >
  SYMBOL_LESS,                    // <
  SYMBOL_GREATER_OR_EQUAL,        // >=
  SYMBOL_LESS_OR_EQUAL,           // <=
  SYMBOL_ASSIGN,                  // =
  SYMBOL_OPENING_ROUND_BRACKET,   // (
  SYMBOL_CLOSING_ROUND_BRACKET,   // )
  SYMBOL_OPENING_COMPLEX_BRACKET, // {
  SYMBOL_CLOSING_COMPLEX_BRACKET, // }
  SYMBOL_DOUBLE_DOTS,             // :
  SYMBOL_SEMICOLON,               // ;
  SYMBOL_MAIN,                    // @main
  SYMBOL_DOT,                     // .

  // DATA TYPES
  TYPE_STRING,  // "string"
  TYPE_INT,     // int
  TYPE_BOOLEAN, // boolean
  TYPE_DOUBLE,  // float

  // EOF
  SYMBOL_EOF, // EOF

  // INDENTS
  INDENT,
  DEDENT
} TokenType;

typedef struct {
  TokenType type;
  char *attribute;
  uint32_t line;
  uint32_t column;
} Token;

typedef struct {
  uint32_t capacity;
  uint32_t length;
  Token *arrayPtr;
} Tokens;

struct String {
  char *data;
  size_t length;
  size_t capacity;
};

Tokens get_tokens(struct String *input_string);

// Bezpecne uvolni cele pole tokenov vratane ich atributov
void free_tokens(Tokens *tokens);

#endif // IFJ_2026_SCANNER_H