/*
 * IFJ Implementace překladače imperativního jazyka IFJ26
 * Varianta - vv-BVS
 *
 * Autoři:  xhankod00 - Dávid Hanko
 */

#ifndef IFJ_2026_SCANNER_H
#define IFJ_2026_SCANNER_H
#include "input.h"
#include <stddef.h>
#include <stdint.h>

typedef enum {
  // KEYWORDS
  KEYWORD_DEF,       // def
  KEYWORD_DO,        // do
  KEYWORD_ELSE,      // else
  KEYWORD_IF,        // if
  KEYWORD_IMPORT,    // import
  KEYWORD_RETURN,    // return
  KEYWORD_THEN,      // then
  KEYWORD_UNIT,      // Unit
  KEYWORD_VAL,       // val
  KEYWORD_VAR,       // var
  KEYWORD_WHILE,     // while
  KEYWORD_BOOLEAN,   // Boolean
  KEYWORD_CASE,      // case
  KEYWORD_CLASS,     // class
  KEYWORD_EXTENSION, // extension
  KEYWORD_FOR,       // for
  KEYWORD_LIST,      // List
  KEYWORD_MATCH,     // match
  KEYWORD_TYPE,      // type
  KEYWORD_INT,       // Int
  KEYWORD_DOUBLE,    // Double
  KEYWORD_STRING,    // String
  KEYWORD_TRUE,      // true
  KEYWORD_FALSE,     // false

  // SYMBOLS
  SYMBOL_MINUS,                   // -
  SYMBOL_MULTIPLY,                // *
  SYMBOL_PLUS,                    // +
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
  SYMBOL_DOT,                     // .
  SYMBOL_COMMA,                   // ,
  SYMBOL_IMPORT_IFJ26,            // import ifj26.*

  // LITERALS
  LITERAL_STRING,  // "string"
  LITERAL_INT,     // 123
  LITERAL_BOOLEAN, // true, false
  LITERAL_DOUBLE,  // 123.0
  LITERAL_UNIT,    // ()

  // OTHER TOKENS
  TOKEN_IDENTIFIER, // function name for example
  TOKEN_MAIN,       // @main
  TOKEN_EOF,        // EOF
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

Tokens get_tokens(String *input_string);

// Bezpecne uvolni cele pole tokenov vratane ich atributov
void free_tokens(Tokens *tokens);

char *stringify_token(TokenType type);

#endif // IFJ_2026_SCANNER_H
