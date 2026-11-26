/*
 * Lexical analysis for IFJ26
 * Author: xhankod00
 */

#include "error.h"
#include "scanner.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_INDENT_LEVEL 255

typedef struct {
  const char *data;
  size_t lenght;
  size_t index;
} Buffer;

typedef struct {
  int levels[MAX_INDENT_LEVEL];
  int top;
} Indents;

// Lexical analyses states
typedef enum {
  START,
  INDENT_STATE,
  PENDING_DEDENT,
  NUMBER,
  IDENTIFIER,
  STRING,
  MULTILINE_STRING,
  STRING_PREFIX,
  STRING_SECOND_QUOTE,
  STRING_ESCAPE,
  STRING_FIRST_HEX,
  STRING_SECOND_HEX,
  COMMENT,
  SLASH,
  BLOCK_COMMENT,
  BLOCK_STAR,
  BLOCK_SLASH,
  BLOCK_END,
  BLOCK_TRAILING,
  GREATER,
  LESS,
  EQUAL,
  NOT,
  AND,
  OR,
  IMPORT,
  MAIN,
  END_OF_FILE,
  ACCEPT
} LexerState;

typedef struct {
  Buffer *buffer;
  Token *token;
  LexerState state;
  int current_line;
  int current_column;
  int token_line;
  int token_column;
  Indents indents;
  int pending_dedents;
  bool found_indent;
  int space_count;
  bool line_has_token;
  bool after_identifier;
  char *lexeme;
  size_t lenght;
  size_t capacity;
  // variables for state conversion
  bool is_number;
  int quote_run;
  int first_hex_digit;
  int comment_level;
  bool has_newline_comment;
  size_t import_index;
  size_t import_start_index;
  int import_state_column;
  size_t main_index;
} LexicalData;

// Maps a keyword to its token type
typedef struct {
  const char *keyword;
  TokenType type;
} KeywordMap;

// Check if the word is a keyword or just an identifier
static const KeywordMap keywords[] = {{"def", KEYWORD_DEF},
                                      {"do", KEYWORD_DO},
                                      {"else", KEYWORD_ELSE},
                                      {"if", KEYWORD_IF},
                                      {"import", KEYWORD_IMPORT},
                                      {"return", KEYWORD_RETURN},
                                      {"then", KEYWORD_THEN},
                                      {"Unit", KEYWORD_UNIT},
                                      {"val", KEYWORD_VAL},
                                      {"var", KEYWORD_VAR},
                                      {"while", KEYWORD_WHILE},
                                      {"Boolean", KEYWORD_BOOLEAN},
                                      {"case", KEYWORD_CASE},
                                      {"class", KEYWORD_CLASS},
                                      {"extension", KEYWORD_EXTENSION},
                                      {"for", KEYWORD_FOR},
                                      {"List", KEYWORD_LIST},
                                      {"match", KEYWORD_MATCH},
                                      {"type", KEYWORD_TYPE},
                                      {"Int", KEYWORD_INT},
                                      {"Double", KEYWORD_DOUBLE},
                                      {"String", KEYWORD_STRING},
                                      {"true", KEYWORD_TRUE},
                                      {"false", KEYWORD_FALSE},
                                      {NULL, 0}};

// Set up the input buffer
Buffer init_lexer_buffer(String *str) {
  Buffer buffer;
  buffer.data = str->data;
  buffer.lenght = str->length;
  buffer.index = 0;
  return buffer;
}

int lexer_getc(Buffer *buffer) {
  if (buffer->index < buffer->lenght) {
    return (unsigned char)buffer->data[buffer->index++];
  } else {
    return EOF;
  }
}

void lexer_ungetc(Buffer *buffer, int c) {
  if (c != EOF && buffer->index > 0) {
    buffer->index--;
  }
}

static int lexer_next(LexicalData *data) {
  int c = lexer_getc(data->buffer);
  if (c != EOF) {
    data->current_column++;
  }
  return c;
}

static void lexer_push_back(LexicalData *data, int c) {
  if (c != EOF) {
    lexer_ungetc(data->buffer, c);
    data->current_column--;
  }
}

static void lexer_newline(LexicalData *data) {
  data->current_line++;
  data->current_column = 1;
  data->after_identifier = false;
}

static void lexer_begin_line(LexicalData *data) {
  lexer_newline(data);
  data->found_indent = true;
  data->space_count = 0;
}

static void lexer_accept_at(LexicalData *data, TokenType type, char *attribute,
                            int line, int column) {
  data->token->type = type;
  data->token->line = (uint32_t)line;
  data->token->column = (uint32_t)column;
  data->token->attribute = attribute;
  data->after_identifier = (type == TOKEN_IDENTIFIER);
  data->state = ACCEPT;
}

// Save a finished token
static void lexer_accept(LexicalData *data, TokenType type, char *attribute) {
  lexer_accept_at(data, type, attribute, data->token_line, data->token_column);
}

static void lexeme_init(LexicalData *data, size_t capacity) {
  data->lexeme = malloc(capacity);
  if (data->lexeme == NULL) {
    fprintf(stderr, "Chyba: nepodarilo sa alokovat pamat!\n");
    error_exit(INTERNAL_ERR);
  }
  data->lenght = 0;
  data->capacity = capacity;
}

static void lexeme_append(LexicalData *data, int c) {
  if (data->lenght + 1 >= data->capacity) {
    data->capacity *= 2;
    char *new_buffer = realloc(data->lexeme, data->capacity);
    if (new_buffer == NULL) {
      fprintf(stderr, "Chyba pri realokacii pamate!\n");
      error_exit(INTERNAL_ERR);
    }
    data->lexeme = new_buffer;
  }
  data->lexeme[data->lenght++] = (char)c;
}

static char *lexeme_take(LexicalData *data) {
  if (data->lenght + 1 >= data->capacity) {
    data->capacity *= 2;
    char *new_buffer = realloc(data->lexeme, data->capacity);
    if (new_buffer == NULL) {
      fprintf(stderr, "Chyba pri realokacii pamate!\n");
      error_exit(INTERNAL_ERR);
    }
    data->lexeme = new_buffer;
  }
  data->lexeme[data->lenght] = '\0';
  char *result = data->lexeme;
  data->lexeme = NULL;
  data->lenght = 0;
  return result;
}

// Set up the indentation stack
void indent_stack_init(Indents *indents) {
  indents->top = 0;
  indents->levels[0] = 0;
}

// Add a new indentation level
void indent_increase(Indents *indents, int level) {
  if (indents->top + 1 < MAX_INDENT_LEVEL) {
    indents->top++;
    indents->levels[indents->top] = level;
  } else {
    fprintf(stderr, "Chyba: prekroceny maximalny level indentu!\n");
    error_exit(INTERNAL_ERR);
  }
}

// Remove the last indentation level
void indent_decrease(Indents *indents) {
  if (indents->top > 0) {
    indents->top--;
  } else {
    fprintf(stderr, "Chyba: pokus o zmensenie indentu pod 0!\n");
    error_exit(INTERNAL_ERR);
  }
}

// Get the current indentation level
int indent_current_level(Indents *indents) {
  return indents->levels[indents->top];
}

// Check if the word is a keyword or just an identifier
TokenType resolve_keyword(const char *lexeme) {
  int i = 0;
  while (keywords[i].keyword != NULL) {
    if (strcmp(lexeme, keywords[i].keyword) == 0) {
      return keywords[i].type;
    }
    i++;
  }
  return TOKEN_IDENTIFIER;
}

static int hex_value(int c) {
  if (c >= '0' && c <= '9')
    return c - '0';
  if (c >= 'a' && c <= 'f')
    return c - 'a' + 10;
  if (c >= 'A' && c <= 'F')
    return c - 'A' + 10;
  return -1;
}

static void finish_identifier(LexicalData *data) {
  char *lexeme = lexeme_take(data);
  TokenType type = resolve_keyword(lexeme);
  if (type == TOKEN_IDENTIFIER) {
    lexer_accept(data, TOKEN_IDENTIFIER, lexeme);
  } else {
    free(lexeme);
    lexer_accept(data, type, NULL);
  }
}

static void number_error(LexicalData *data, bool is_double) {
  if (is_double) {
    fprintf(stderr, "Chyba: nespravne desatinne cislo na riadku %d!\n",
            data->token_line);
  } else {
    fprintf(stderr, "Chyba: nespravny integer na riadku %d!\n",
            data->token_line);
  }
  error_exit(LEX_ERR);
}

static void finish_number(LexicalData *data) {
  char *lexeme = lexeme_take(data);
  size_t length = strlen(lexeme);
  bool is_double = strchr(lexeme, '.') != NULL || strchr(lexeme, 'e') != NULL ||
                   strchr(lexeme, 'E') != NULL || lexeme[length - 1] == 'd' ||
                   lexeme[length - 1] == 'D';
  size_t suffix_length = 0;

  if (is_double && (lexeme[length - 1] == 'd' || lexeme[length - 1] == 'D')) {
    suffix_length = 1;
  }

  // Check the number before converting it. Underscores are only separators.
  size_t digits_before_dot = 0;
  size_t digits_after_dot = 0;
  size_t exponent_digits = 0;
  bool after_dot = false;
  bool in_exponent = false;
  bool exponent_sign = false;
  bool previous_underscore = false;

  for (size_t i = 0; i < length - suffix_length; i++) {
    char c = lexeme[i];
    if (c == '_') {
      if (i == 0 || previous_underscore || i + 1 == length - suffix_length ||
          !isdigit((unsigned char)lexeme[i - 1]) ||
          !isdigit((unsigned char)lexeme[i + 1])) {
        number_error(data, is_double);
      }
      previous_underscore = true;
      continue;
    }
    previous_underscore = false;

    if (isdigit((unsigned char)c)) {
      if (in_exponent) {
        exponent_digits++;
      } else if (after_dot) {
        digits_after_dot++;
      } else {
        digits_before_dot++;
      }
      continue;
    }

    if (c == '.' && !after_dot && !in_exponent && digits_before_dot > 0) {
      after_dot = true;
      continue;
    }

    if ((c == 'e' || c == 'E') && !in_exponent &&
        (digits_before_dot > 0 || digits_after_dot > 0)) {
      in_exponent = true;
      continue;
    }

    if ((c == '+' || c == '-') && in_exponent && !exponent_sign &&
        exponent_digits == 0 &&
        (lexeme[i - 1] == 'e' || lexeme[i - 1] == 'E')) {
      exponent_sign = true;
      continue;
    }

    number_error(data, is_double);
  }

  if (digits_before_dot == 0 || (after_dot && digits_after_dot == 0) ||
      (in_exponent && exponent_digits == 0) ||
      (!is_double && digits_before_dot > 1 && lexeme[0] == '0')) {
    number_error(data, is_double);
  }

  // strtol does not accept separators. Remove them in place for integers.
  if (!is_double) {
    size_t write_index = 0;
    for (size_t read_index = 0; read_index < length; read_index++) {
      if (lexeme[read_index] != '_') {
        lexeme[write_index++] = lexeme[read_index];
      }
    }
    lexeme[write_index] = '\0';

    char *end = NULL;
    errno = 0;
    long value = strtol(lexeme, &end, 10);
    if (end == lexeme || *end != '\0' || errno == ERANGE || value > INT_MAX) {
      free(lexeme);
      number_error(data, false);
    }
    lexer_accept(data, LITERAL_INT, lexeme);
    return;
  }

  // strtod does not accept separators or the d/D suffix.
  char *normalized = malloc(length + 1);
  if (normalized == NULL) {
    fprintf(stderr, "Chyba: nepodarilo sa alokovat pamat!\n");
    error_exit(INTERNAL_ERR);
  }
  size_t normalized_length = 0;
  for (size_t i = 0; i < length - suffix_length; i++) {
    if (lexeme[i] != '_') {
      normalized[normalized_length++] = lexeme[i];
    }
  }
  normalized[normalized_length] = '\0';

  char *end = NULL;
  errno = 0;
  strtod(normalized, &end);
  if (end == normalized || *end != '\0' || errno == ERANGE) {
    free(normalized);
    free(lexeme);
    number_error(data, true);
  }

  free(normalized);
  lexer_accept(data, LITERAL_DOUBLE, lexeme);
}

// Main function that returns one token at a time
static void get_token(LexicalData *data, Token *token) {
  data->token = token;
  data->state = data->pending_dedents > 0 ? PENDING_DEDENT : START;

  for (;;) {
    switch (data->state) {
    case PENDING_DEDENT:
      data->pending_dedents--;
      lexer_accept_at(data, DEDENT, NULL, data->current_line, 0);
      break;

    case START: {
      int c = lexer_next(data);
      if (c == EOF) {
        data->state = END_OF_FILE;
        break;
      }
      if (c == '\n') {
        lexer_begin_line(data);
        break;
      }
      if (c == '\t') {
        error_exit(LEX_ERR);
      }
      if (data->found_indent && c == ' ') {
        data->space_count++;
        break;
      }
      if (data->found_indent) {
        data->found_indent = false;
        if (c == '/') {
          data->token_line = data->current_line;
          data->token_column = data->current_column - 1;
          data->state = SLASH;
        } else {
          lexer_push_back(data, c);
          data->state = INDENT_STATE;
        }
        break;
      }
      if (isspace(c)) {
        break;
      }

      data->token_line = data->current_line;
      data->token_column = data->current_column - 1;

      if (c == '"') {
        data->state = STRING_PREFIX;
      } else if (c == '/') {
        data->state = SLASH;
      } else if (c == 'i') {
        data->import_index = 0;
        data->import_start_index = data->buffer->index;
        data->import_state_column = data->current_column;
        data->state = IMPORT;
      } else if (isalpha(c) || c == '_') {
        lexeme_init(data, 16);
        lexeme_append(data, c);
        data->state = IDENTIFIER;
      } else if (c >= '0' && c <= '9') {
        lexeme_init(data, 16);
        lexeme_append(data, c);
        data->is_number = true;
        data->state = NUMBER;
      } else {
        switch (c) {
        case '>':
          data->state = GREATER;
          break;
        case '<':
          data->state = LESS;
          break;
        case '=':
          data->state = EQUAL;
          break;
        case '!':
          data->state = NOT;
          break;
        case '&':
          data->state = AND;
          break;
        case '|':
          data->state = OR;
          break;
        case '@':
          data->main_index = 0;
          data->state = MAIN;
          break;
        case '(':
          if (!data->after_identifier) {
            int next = lexer_next(data);
            if (next == ')') {
              lexer_accept(data, LITERAL_UNIT, NULL);
              break;
            }
            lexer_push_back(data, next);
          }
          lexer_accept(data, SYMBOL_OPENING_ROUND_BRACKET, NULL);
          break;
        case ')':
          lexer_accept(data, SYMBOL_CLOSING_ROUND_BRACKET, NULL);
          break;
        case '{':
          lexer_accept(data, SYMBOL_OPENING_COMPLEX_BRACKET, NULL);
          break;
        case '}':
          lexer_accept(data, SYMBOL_CLOSING_COMPLEX_BRACKET, NULL);
          break;
        case ':':
          lexer_accept(data, SYMBOL_DOUBLE_DOTS, NULL);
          break;
        case ';':
          lexer_accept(data, SYMBOL_SEMICOLON, NULL);
          break;
        case '*':
          lexer_accept(data, SYMBOL_MULTIPLY, NULL);
          break;
        case '+':
          lexer_accept(data, SYMBOL_PLUS, NULL);
          break;
        case '-':
          lexer_accept(data, SYMBOL_MINUS, NULL);
          break;
        case '.':
          lexer_accept(data, SYMBOL_DOT, NULL);
          break;
        case ',':
          lexer_accept(data, SYMBOL_COMMA, NULL);
          break;
        default:
          error_exit(LEX_ERR);
        }
      }
      break;
    }

    case INDENT_STATE: {
      int current_level = indent_current_level(&data->indents);
      if (data->space_count > current_level) {
        indent_increase(&data->indents, data->space_count);
        data->line_has_token = true;
        lexer_accept_at(data, INDENT, NULL, data->current_line,
                        data->space_count);
      } else if (data->space_count < current_level) {
        int needed = 0;
        while (data->indents.top - needed > 0 &&
               data->indents.levels[data->indents.top - needed] >
                   data->space_count) {
          needed++;
        }
        for (int i = 0; i < needed; i++) {
          indent_decrease(&data->indents);
        }
        if (indent_current_level(&data->indents) != data->space_count) {
          fprintf(stderr, "Chyba: nespravny dedent na riadku %d!\n",
                  data->current_line);
          error_exit(LEX_ERR);
        }
        data->pending_dedents = needed - 1;
        data->line_has_token = true;
        lexer_accept_at(data, DEDENT, NULL, data->current_line,
                        data->space_count);
      } else {
        data->line_has_token = true;
        data->state = START;
      }
      break;
    }

    case IDENTIFIER: {
      int c = lexer_next(data);
      if (c == EOF || !(isalnum(c) || c == '_')) {
        lexer_push_back(data, c);
        finish_identifier(data);
      } else {
        lexeme_append(data, c);
      }
      break;
    }

    case NUMBER: {
      int c = lexer_next(data);
      if (c == EOF) {
        finish_number(data);
        break;
      }
      bool is_exp_sign = data->is_number && (c == '+' || c == '-') &&
                         (data->lexeme[data->lenght - 1] == 'e' ||
                          data->lexeme[data->lenght - 1] == 'E');
      if (!(isalnum(c) || c == '_' || (data->is_number && c == '.') ||
            is_exp_sign)) {
        lexer_push_back(data, c);
        finish_number(data);
        break;
      }
      if (data->is_number && isalpha(c) && c != 'e' && c != 'E') {
        data->is_number = false;
      }
      lexeme_append(data, c);
      break;
    }

    case STRING_PREFIX: {
      int c = lexer_next(data);
      if (c == '"') {
        data->state = STRING_SECOND_QUOTE;
      } else {
        lexer_push_back(data, c);
        lexeme_init(data, 32);
        data->state = STRING;
      }
      break;
    }

    case STRING_SECOND_QUOTE: {
      int c = lexer_next(data);
      if (c == '"') {
        lexeme_init(data, 32);
        data->quote_run = 0;
        data->state = MULTILINE_STRING;
      } else {
        lexer_push_back(data, c);
        lexeme_init(data, 32);
        lexer_accept(data, LITERAL_STRING, lexeme_take(data));
      }
      break;
    }

    case STRING: {
      int c = lexer_next(data);
      if (c == EOF || c == '\n') {
        error_exit(LEX_ERR);
      }
      if (c == '"') {
        lexer_accept(data, LITERAL_STRING, lexeme_take(data));
      } else if (c == '\\') {
        data->state = STRING_ESCAPE;
      } else {
        lexeme_append(data, c);
      }
      break;
    }

    case STRING_ESCAPE: {
      int c = lexer_next(data);
      switch (c) {
      case 'n':
        lexeme_append(data, '\n');
        data->state = STRING;
        break;
      case '"':
        lexeme_append(data, '"');
        data->state = STRING;
        break;
      case '\\':
        lexeme_append(data, '\\');
        data->state = STRING;
        break;
      case 'r':
        lexeme_append(data, '\r');
        data->state = STRING;
        break;
      case 't':
        lexeme_append(data, '\t');
        data->state = STRING;
        break;
      case 'x':
        data->state = STRING_FIRST_HEX;
        break;
      default:
        error_exit(LEX_ERR);
      }
      break;
    }

    case STRING_FIRST_HEX: {
      int digit = hex_value(lexer_next(data));
      if (digit < 0) {
        fprintf(stderr,
                "Chyba: nespravna hexa escape sekvencia na riadku %d!\n",
                data->current_line);
        error_exit(LEX_ERR);
      }
      data->first_hex_digit = digit;
      data->state = STRING_SECOND_HEX;
      break;
    }

    case STRING_SECOND_HEX: {
      int digit = hex_value(lexer_next(data));
      if (digit < 0) {
        fprintf(stderr,
                "Chyba: nespravna hexa escape sekvencia na riadku %d!\n",
                data->current_line);
        error_exit(LEX_ERR);
      }
      lexeme_append(data, data->first_hex_digit * 16 + digit);
      data->state = STRING;
      break;
    }

    case MULTILINE_STRING: {
      int c = lexer_next(data);
      if (c == EOF) {
        fprintf(stderr, "Chyba: neukonceny viacriadkovy string!\n");
        error_exit(LEX_ERR);
      }
      if (c == '\n') {
        lexer_newline(data);
      }
      if (c == '"') {
        data->quote_run++;
        if (data->quote_run == 3) {
          lexer_accept(data, LITERAL_STRING, lexeme_take(data));
        }
        break;
      }
      while (data->quote_run > 0) {
        lexeme_append(data, '"');
        data->quote_run--;
      }
      lexeme_append(data, c);
      break;
    }

    case SLASH: {
      int c = lexer_next(data);
      if (c == '/') {
        data->state = COMMENT;
      } else if (c == '*') {
        data->comment_level = 1;
        data->has_newline_comment = false;
        data->state = BLOCK_COMMENT;
      } else {
        lexer_push_back(data, c);
        lexer_accept(data, SYMBOL_DIVIDE, NULL);
      }
      break;
    }

    case COMMENT: {
      int c = lexer_next(data);
      if (c == '\n') {
        lexer_begin_line(data);
        data->line_has_token = false;
        data->state = START;
      } else if (c == EOF) {
        data->state = END_OF_FILE;
      }
      break;
    }

    case BLOCK_COMMENT:
    case BLOCK_STAR:
    case BLOCK_SLASH: {
      LexerState previous_state = data->state;
      int c = lexer_next(data);
      if (c == EOF) {
        fprintf(stderr, "Chyba: neukonceny blokovy komentar na riadku %d!\n",
                data->token_line);
        error_exit(LEX_ERR);
      }
      if (c == '\n') {
        data->has_newline_comment = true;
        lexer_newline(data);
      }

      if (previous_state == BLOCK_STAR && c == '/') {
        data->comment_level--;
        data->state = data->comment_level == 0 ? BLOCK_END : BLOCK_COMMENT;
      } else if (previous_state == BLOCK_SLASH && c == '*') {
        data->comment_level++;
        data->state = BLOCK_COMMENT;
      } else if (c == '*') {
        data->state = BLOCK_STAR;
      } else if (c == '/') {
        data->state = BLOCK_SLASH;
      } else {
        data->state = BLOCK_COMMENT;
      }
      break;
    }

    case BLOCK_END:
      if (data->has_newline_comment && !data->line_has_token) {
        data->state = BLOCK_TRAILING;
      } else {
        data->state = START;
      }
      break;

    case BLOCK_TRAILING: {
      int c = lexer_next(data);
      if (c == EOF) {
        data->state = END_OF_FILE;
      } else if (c == '\n') {
        lexer_begin_line(data);
        data->line_has_token = false;
        data->state = START;
      } else if (c == '\t' || !isspace(c)) {
        fprintf(stderr, "Chyba po komentari na riadku %d!\n",
                data->current_line);
        error_exit(LEX_ERR);
      }
      break;
    }

    case GREATER: {
      int c = lexer_next(data);
      if (c == '=') {
        lexer_accept(data, SYMBOL_GREATER_OR_EQUAL, NULL);
      } else {
        lexer_push_back(data, c);
        lexer_accept(data, SYMBOL_GREATER, NULL);
      }
      break;
    }

    case LESS: {
      int c = lexer_next(data);
      if (c == '=') {
        lexer_accept(data, SYMBOL_LESS_OR_EQUAL, NULL);
      } else {
        lexer_push_back(data, c);
        lexer_accept(data, SYMBOL_LESS, NULL);
      }
      break;
    }

    case EQUAL: {
      int c = lexer_next(data);
      if (c == '=') {
        lexer_accept(data, SYMBOL_EQUALS, NULL);
      } else {
        lexer_push_back(data, c);
        lexer_accept(data, SYMBOL_ASSIGN, NULL);
      }
      break;
    }

    case NOT: {
      int c = lexer_next(data);
      if (c == '=') {
        lexer_accept(data, SYMBOL_NOT_EQUALS, NULL);
      } else {
        lexer_push_back(data, c);
        lexer_accept(data, SYMBOL_NOT, NULL);
      }
      break;
    }

    case AND:
      if (lexer_next(data) != '&') {
        fprintf(stderr, "Chyba: ocakavane && na riadku %d!\n",
                data->token_line);
        error_exit(LEX_ERR);
      }
      lexer_accept(data, SYMBOL_AND, NULL);
      break;

    case OR:
      if (lexer_next(data) != '|') {
        fprintf(stderr, "Chyba: ocakavane || na riadku %d!\n",
                data->token_line);
        error_exit(LEX_ERR);
      }
      lexer_accept(data, SYMBOL_OR, NULL);
      break;

    case IMPORT: {
      static const char import_suffix[] = "mport ifj26.*";
      int c = lexer_next(data);
      if (c == import_suffix[data->import_index]) {
        data->import_index++;
        if (import_suffix[data->import_index] == '\0') {
          lexer_accept(data, SYMBOL_IMPORT_IFJ26, NULL);
        }
      } else {
        data->buffer->index = data->import_start_index;
        data->current_column = data->import_state_column;
        lexeme_init(data, 16);
        lexeme_append(data, 'i');
        data->state = IDENTIFIER;
      }
      break;
    }

    case MAIN: {
      static const char word[] = "main";
      int c = lexer_next(data);
      if (c != word[data->main_index]) {
        fprintf(stderr, "Chyba: ocakavane @main na riadku %d!\n",
                data->token_line);
        error_exit(LEX_ERR);
      }
      data->main_index++;
      if (word[data->main_index] == '\0') {
        lexer_accept(data, TOKEN_MAIN, NULL);
      }
      break;
    }

    case END_OF_FILE:
      if (data->indents.top > 0 || data->pending_dedents > 0) {
        if (data->pending_dedents > 0) {
          data->pending_dedents--;
        } else {
          indent_decrease(&data->indents);
        }
        lexer_accept_at(data, DEDENT, NULL, data->current_line, 0);
      } else {
        lexer_accept_at(data, TOKEN_EOF, NULL, data->current_line,
                        data->current_column);
      }
      break;

    case ACCEPT:
      return;
    }
  }
}

static void free_tokens_internal(void *data) {
  Tokens *tokens = (Tokens *)data;
  for (uint32_t i = 0; i < tokens->length; i++) {
    free(tokens->arrayPtr[i].attribute);
  }
  free(tokens->arrayPtr);
  tokens->arrayPtr = NULL;
  tokens->length = 0;
}

void free_tokens(Tokens *tokens) { free_tokens_internal(tokens); }

// Read the input and return all tokens
Tokens get_tokens(String *input_string) {
  Buffer buffer_stream = init_lexer_buffer(input_string);
  LexicalData lexical_data = {0};
  lexical_data.buffer = &buffer_stream;
  lexical_data.current_line = 1;
  lexical_data.current_column = 1;
  lexical_data.found_indent = true;
  lexical_data.line_has_token = false;
  lexical_data.state = START;
  indent_stack_init(&lexical_data.indents);

  Tokens tokens;
  tokens.capacity = 256;
  tokens.length = 0;
  tokens.arrayPtr = malloc(tokens.capacity * sizeof(Token));
  if (tokens.arrayPtr == NULL) {
    fprintf(stderr, "Chyba: nepodarilo sa alokovat pamat!\n");
    error_exit(INTERNAL_ERR);
  };

  while (true) {
    Token t;
    get_token(&lexical_data, &t);
    if (t.type != INDENT && t.type != DEDENT && t.type != TOKEN_EOF) {
      lexical_data.line_has_token = true;
    }
    tokens.arrayPtr[tokens.length] = t;
    tokens.length++;
    if (tokens.length + 1 >= tokens.capacity) {
      tokens.capacity = tokens.capacity * 2;
      Token *new_buffer =
          realloc(tokens.arrayPtr, tokens.capacity * sizeof(Token));
      if (new_buffer == NULL) {
        fprintf(stderr, "Chyba pri realokacii pamate!\n");
        error_exit(INTERNAL_ERR);
      }
      tokens.arrayPtr = new_buffer;
    }

    if (t.type == TOKEN_EOF) {
      break;
    }
  }
  return tokens;
}

char *stringify_token(TokenType type) {
  switch (type) {
  case KEYWORD_DEF:
    return "`def`";
  case KEYWORD_DO:
    return "`do`";
  case KEYWORD_ELSE:
    return "`else`";
  case KEYWORD_IF:
    return "`if`";
  case KEYWORD_IMPORT:
    return "`import`";
  case KEYWORD_RETURN:
    return "`return`";
  case KEYWORD_THEN:
    return "`then`";
  case KEYWORD_UNIT:
    return "`Unit`";
  case KEYWORD_VAL:
    return "`val`";
  case KEYWORD_VAR:
    return "`var`";
  case KEYWORD_WHILE:
    return "`while`";
  case KEYWORD_BOOLEAN:
    return "`Boolean`";
  case KEYWORD_CASE:
    return "`case`";
  case KEYWORD_CLASS:
    return "`class`";
  case KEYWORD_EXTENSION:
    return "`extension`";
  case KEYWORD_FOR:
    return "`for`";
  case KEYWORD_LIST:
    return "`List`";
  case KEYWORD_MATCH:
    return "`match`";
  case KEYWORD_TYPE:
    return "`type`";
  case KEYWORD_INT:
    return "`Int`";
  case KEYWORD_DOUBLE:
    return "`Double`";
  case KEYWORD_STRING:
    return "`String`";
  case KEYWORD_TRUE:
    return "`true`";
  case KEYWORD_FALSE:
    return "`false`";

  case SYMBOL_MINUS:
    return "`-`";
  case SYMBOL_MULTIPLY:
    return "`*`";
  case SYMBOL_PLUS:
    return "`+`";
  case SYMBOL_DIVIDE:
    return "`/`";
  case SYMBOL_EQUALS:
    return "`==`";
  case SYMBOL_NOT_EQUALS:
    return "`!=`";
  case SYMBOL_NOT:
    return "`!`";
  case SYMBOL_AND:
    return "`&&`";
  case SYMBOL_OR:
    return "`||`";
  case SYMBOL_GREATER:
    return "`>`";
  case SYMBOL_LESS:
    return "`<`";
  case SYMBOL_GREATER_OR_EQUAL:
    return "`>=`";
  case SYMBOL_LESS_OR_EQUAL:
    return "`<=`";
  case SYMBOL_ASSIGN:
    return "`=`";
  case SYMBOL_OPENING_ROUND_BRACKET:
    return "`(`";
  case SYMBOL_CLOSING_ROUND_BRACKET:
    return "`)`";
  case SYMBOL_OPENING_COMPLEX_BRACKET:
    return "`{`";
  case SYMBOL_CLOSING_COMPLEX_BRACKET:
    return "`}`";
  case SYMBOL_DOUBLE_DOTS:
    return "`:`";
  case SYMBOL_SEMICOLON:
    return "`;`";
  case SYMBOL_DOT:
    return "`.`";
  case SYMBOL_COMMA:
    return "`,`";
  case SYMBOL_IMPORT_IFJ26:
    return "`import ifj26.*`";

  case LITERAL_STRING:
    return "string";
  case LITERAL_INT:
    return "int";
  case LITERAL_BOOLEAN:
    return "boolean";
  case LITERAL_DOUBLE:
    return "double";
  case LITERAL_UNIT:
    return "unit";

  case TOKEN_IDENTIFIER:
    return "identifier";
  case TOKEN_MAIN:
    return "`@main`";
  case TOKEN_EOF:
    return "EOF";
  case INDENT:
    return "indent";
  case DEDENT:
    return "dedent";
  }

  return "unknown";
}
