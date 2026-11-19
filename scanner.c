/*
 * Lexikalna analyza pre IFJ26
 * Autor: xhankod00
 */

#include "scanner.h"
#include "error.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Struktura pre mapovanie klucovych slov
typedef struct {
  const char *keyword;
  TokenType type;
} KeywordMap;

// Tieto keywords musime kontrolovat ci to nie je len obycajny identifikator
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

#define MAX_INDENT_LEVEL 255

typedef struct {
  const char *data; // const char*, aby sme negarantovali, že sa string zmení
  size_t lenght;
  size_t index;
} Buffer;

// funkcia na inicializaciu bufferu zo String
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

// struktura pre uchovananie level indentovania (pocet medzier na danom leveli)
typedef struct {
  int levels[MAX_INDENT_LEVEL];
  int top;
} Indents;

// inicializacia indentovania
void indent_stack_init(Indents *indents) {
  indents->top = 0;
  indents->levels[0] = 0;
}

// zvetsenie indentu na dany pocet medzier
void indent_increase(Indents *indents, int level) {
  if (indents->top + 1 < MAX_INDENT_LEVEL) {
    indents->top++;
    indents->levels[indents->top] = level;
  } else {
    fprintf(stderr, "Chyba: prekroceny maximalny level indentu!\n");
    error_exit(INTERNAL_ERR);
  }
}

// zmensenie indentu
void indent_decrease(Indents *indents) {
  if (indents->top > 0) {
    indents->top--;
  } else {
    fprintf(stderr, "Chyba: pokus o zmensenie indentu pod 0!\n");
    error_exit(INTERNAL_ERR);
  }
}

// ziskanie aktualneho indentu (pocet medzier)
int indent_current_level(Indents *indents) {
  return indents->levels[indents->top];
}

// Globalny zasobnik indentov pre prave skenovany vstup
static Indents g_indents;
static bool g_indents_initialized = false;
static int g_pending_dedents = 0;
static bool g_foundIndent = true;
static int g_spaceCount = 0;
static TokenType g_previous_token = TOKEN_EOF;

// Pozrieme sa, ci precitane slovo nie je nahodou klucove slovo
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

// Funkcia na precitanie celeho slova/identifikatora zo vstupu
char *read_identifier(int first_char, int *current_column,
                      Buffer *buffer_stream) {
  int capacity = 16;
  int length = 0;

  char *buffer = malloc(capacity * sizeof(char));
  if (buffer == NULL) {
    fprintf(stderr, "Chyba: nepodarilo sa alokovat pamat!\n");
    error_exit(INTERNAL_ERR);
  }

  buffer[length++] = (char)first_char;
  bool isNumber = (first_char >= '0' && first_char <= '9');
  int c;
  while ((c = lexer_getc(buffer_stream)) != EOF) {
    (*current_column)++;

    bool isExpSign = isNumber && (c == '+' || c == '-') &&
                     (buffer[length - 1] == 'e' || buffer[length - 1] == 'E');

    if (!(isalnum(c) || c == '_' || (isNumber && c == '.') || isExpSign)) {
      lexer_ungetc(buffer_stream, c);
      (*current_column)--;
      break;
    }

    if (isNumber && isalpha(c) && c != 'e' && c != 'E') {
      isNumber = false;
    }

    if (length + 1 >= capacity) {
      capacity = capacity * 2;
      char *new_buffer = realloc(buffer, capacity * sizeof(char));
      if (new_buffer == NULL) {
        fprintf(stderr, "Chyba pri realokacii pamate!\n");
        error_exit(INTERNAL_ERR);
      }
      buffer = new_buffer;
    }
    buffer[length++] = (char)c;
  }

  buffer[length] = '\0';
  return buffer;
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

// Funkcia na citanie textoveho retazca v úvodzovkách
char *read_string(int *current_line, int *current_column,
                  Buffer *buffer_stream) {
  int capacity = 32;
  int length = 0;
  bool foundEnd = false;

  char *buffer = malloc(capacity * sizeof(char));
  if (buffer == NULL) {
    fprintf(stderr, "Chyba pamate pri stringu!\n");
    error_exit(INTERNAL_ERR);
  }

  int c;
  while ((c = lexer_getc(buffer_stream)) != EOF) {
    (*current_column)++;

    if (c == '\n') {
      error_exit(LEX_ERR);
    }

    if (c == '"') {
      foundEnd = true;
      break;
    }

    if (c == '\\') {
      int next = lexer_getc(buffer_stream);
      (*current_column)++;
      switch (next) {
      case 'n':
        c = '\n';
        break;
      case '"':
        c = '\"';
        break;
      case '\\':
        c = '\\';
        break;
      case 'r':
        c = '\r';
        break;
      case 't':
        c = '\t';
        break;
      case 'x': {
        int h1 = lexer_getc(buffer_stream);
        (*current_column)++;
        int h2 = lexer_getc(buffer_stream);
        (*current_column)++;
        int v1 = hex_value(h1);
        int v2 = hex_value(h2);
        if (v1 < 0 || v2 < 0) {
          fprintf(stderr,
                  "Chyba: nespravna hexa escape sekvencia na riadku %d!\n",
                  *current_line);
          error_exit(LEX_ERR);
        }
        c = (char)(v1 * 16 + v2);
        break;
      }
      default:
        error_exit(LEX_ERR);
      }
    }

    if (length + 1 >= capacity) {
      capacity = capacity * 2;
      char *new_buffer = realloc(buffer, capacity * sizeof(char));
      if (new_buffer == NULL) {
        error_exit(INTERNAL_ERR);
      }
      buffer = new_buffer;
    }
    buffer[length++] = (char)c;
  }

  if (!foundEnd) {
    error_exit(LEX_ERR);
  }

  buffer[length] = '\0';
  return buffer;
}

// Funkcia na citanie viacriadkoveho textoveho retazca """  """
char *read_multiline_string(int *current_line, int *current_column,
                            Buffer *buffer_stream) {
  int capacity = 32;
  int length = 0;
  int quote_run = 0;

  char *buffer = malloc(capacity * sizeof(char));
  if (buffer == NULL) {
    fprintf(stderr, "Chyba pamate pri stringu!\n");
    error_exit(INTERNAL_ERR);
  }

  int c;
  while ((c = lexer_getc(buffer_stream)) != EOF) {
    (*current_column)++;

    if (c == '\n') {
      (*current_line)++;
      *current_column = 1;
    }

    if (c == '"') {
      quote_run++;
      if (quote_run == 3) {
        buffer[length] = '\0';
        return buffer;
      }
      continue;
    }

    while (quote_run > 0) {
      if (length + 1 >= capacity) {
        capacity = capacity * 2;
        char *new_buffer = realloc(buffer, capacity * sizeof(char));
        if (new_buffer == NULL) {
          fprintf(stderr, "Chyba pri realokacii pamate!\n");
          error_exit(INTERNAL_ERR);
        }
        buffer = new_buffer;
      }
      buffer[length++] = '"';
      quote_run--;
    }
    if (length + 1 >= capacity) {
      capacity = capacity * 2;
      char *new_buffer = realloc(buffer, capacity * sizeof(char));
      if (new_buffer == NULL) {
        fprintf(stderr, "Chyba pri realokacii pamate!\n");
        error_exit(INTERNAL_ERR);
      }
      buffer = new_buffer;
    }
    buffer[length++] = (char)c;
  }

  fprintf(stderr, "Chyba: neukonceny viacriadkovy string!\n");
  error_exit(LEX_ERR);
}

// Hlavna funkcia ktora vracia jeden token po druhom
void get_token(Token *token, int *current_line, int *current_column,
               Buffer *buffer_stream) {
  int c;

  if (!g_indents_initialized) {
    indent_stack_init(&g_indents);
    g_indents_initialized = true;
  }

  if (g_pending_dedents > 0) {
    g_pending_dedents--;
    token->type = DEDENT;
    token->attribute = NULL;
    token->line = *current_line;
    token->column = 0;
    return;
  }

  while ((c = lexer_getc(buffer_stream)) != EOF) {
    (*current_column)++;

    if (c == '\n') {
      *current_column = 1;
      (*current_line)++;
      g_foundIndent = true;
      g_spaceCount = 0;
      continue;
    }

    if (c == '\t') {
      error_exit(LEX_ERR);
    }

    if (g_foundIndent && c == ' ') {
      g_spaceCount++;
      continue;
    }

    if (g_foundIndent) {
      if (c == '/') {
        int next = lexer_getc(buffer_stream);
        (*current_column)++;
        if (next == '/') {
          int comment_c;
          while ((comment_c = lexer_getc(buffer_stream)) != '\n' &&
                 comment_c != EOF) {
            (*current_column)++;
          }
          if (comment_c == '\n') {
            (*current_line)++;
            *current_column = 1;
            g_spaceCount = 0;
          }
          continue;
        }
        lexer_ungetc(buffer_stream, next);
        (*current_column)--;
      }

      g_foundIndent = false;
      lexer_ungetc(buffer_stream, c);
      (*current_column)--;

      int current_level = indent_current_level(&g_indents);
      if (g_spaceCount > current_level) {
        indent_increase(&g_indents, g_spaceCount);
        token->type = INDENT;
        token->attribute = NULL;
        token->line = *current_line;
        token->column = g_spaceCount;
        return;
      } else if (g_spaceCount < current_level) {
        int needed = 0;
        while (g_indents.top - needed > 0 &&
               g_indents.levels[g_indents.top - needed] > g_spaceCount) {
          needed++;
        }
        for (int i = 0; i < needed; i++) {
          indent_decrease(&g_indents);
        }
        if (indent_current_level(&g_indents) != g_spaceCount) {
          fprintf(stderr, "Chyba: nespravny dedent na riadku %d!\n",
                  *current_line);
          error_exit(LEX_ERR);
        }
        g_pending_dedents = needed - 1;
        token->type = DEDENT;
        token->attribute = NULL;
        token->line = *current_line;
        token->column = g_spaceCount;
        return;
      }
      continue;
    }

    if (isspace(c)) {
      continue;
    }

    int token_line = *current_line;
    int token_indent = *current_column - 1;

    if (c == '"') {
      bool multiline = false;
      int next1 = lexer_getc(buffer_stream);
      (*current_column)++;
      if (next1 == '"') {
        int next2 = lexer_getc(buffer_stream);
        (*current_column)++;
        if (next2 == '"') {
          multiline = true;
        } else {
          lexer_ungetc(buffer_stream, next2);
          (*current_column)--;
        }
      }

      char *lexeme;
      if (multiline) {
        lexeme =
            read_multiline_string(current_line, current_column, buffer_stream);
      } else {
        lexer_ungetc(buffer_stream, next1);
        (*current_column)--;
        lexeme = read_string(current_line, current_column, buffer_stream);
      }
      token->type = LITERAL_STRING;
      token->line = token_line;
      token->column = token_indent;
      token->attribute = lexeme;
      return;
    }

    if (c == '/') {
      int next = lexer_getc(buffer_stream);
      (*current_column)++;

      if (next == '/') {
        int comment_c;
        while ((comment_c = lexer_getc(buffer_stream)) != '\n' &&
               comment_c != EOF) {
          (*current_column)++;
        }
        if (comment_c == '\n') {
          (*current_line)++;
          *current_column = 1;
          g_foundIndent = true;
          g_spaceCount = 0;
        }
        continue;
      }

      if (next == '*') {
        int depth = 1;
        bool hasNewline = false;
        int prev = 0;
        int cc;
        while (depth > 0 && (cc = lexer_getc(buffer_stream)) != EOF) {
          (*current_column)++;
          if (cc == '\n') {
            hasNewline = true;
            (*current_line)++;
            *current_column = 1;
          }
          if (prev == '*' && cc == '/') {
            depth--;
            cc = 0;
          } else if (prev == '/' && cc == '*') {
            depth++;
            cc = 0;
          }
          prev = cc;
        }
        if (depth > 0) {
          fprintf(stderr, "Chyba: neukonceny blokovy komentar na riadku %d!\n",
                  token_line);
          error_exit(LEX_ERR);
        }
        if (hasNewline) {
          int rest;
          while ((rest = lexer_getc(buffer_stream)) != '\n' && rest != EOF) {
            (*current_column)++;
            if (rest == '\t' || !isspace(rest)) {
              fprintf(stderr, "Chyba po komentari na riadku %d!\n",
                      *current_line);
              error_exit(LEX_ERR);
            }
          }
          if (rest == '\n') {
            (*current_line)++;
            *current_column = 1;
            g_foundIndent = true;
            g_spaceCount = 0;
          }
          continue;
        }
        continue;
      }

      lexer_ungetc(buffer_stream, next);
      (*current_column)--;
      token->type = SYMBOL_DIVIDE;
      token->attribute = NULL;
      token->line = token_line;
      token->column = token_indent;
      return;
    }

    if (c == 'i') {
      static const char import_suffix[] = "mport ifj26.*";
      size_t start_index = buffer_stream->index;
      int start_column = *current_column;
      size_t i = 0;

      while (import_suffix[i] != '\0') {
        int next = lexer_getc(buffer_stream);
        (*current_column)++;
        if (next != import_suffix[i]) {
          break;
        }
        i++;
      }

      if (import_suffix[i] == '\0') {
        token->type = SYMBOL_IMPORT_IFJ26;
        token->attribute = NULL;
        token->line = token_line;
        token->column = token_indent;
        return;
      }

      buffer_stream->index = start_index;
      *current_column = start_column;
    }

    if (isalpha(c) || c == '_') {
      char *lexeme = read_identifier(c, current_column, buffer_stream);
      token->type = resolve_keyword(lexeme);
      token->line = token_line;
      token->column = token_indent;

      if (token->type == TOKEN_IDENTIFIER) {
        token->attribute = lexeme;
      } else {
        free(lexeme);
        token->attribute = NULL;
      }
      return;
    }

    if (c >= '0' && c <= '9') {
      char *lexeme = read_identifier(c, current_column, buffer_stream);
      bool isDouble =
          strchr(lexeme, '.') != NULL || strchr(lexeme, 'e') != NULL ||
          strchr(lexeme, 'E') != NULL || strchr(lexeme, 'd') != NULL ||
          strchr(lexeme, 'D') != NULL;
      token->type = isDouble ? LITERAL_DOUBLE : LITERAL_INT;
      token->line = token_line;
      token->column = token_indent;
      token->attribute = lexeme;

      size_t length = strlen(lexeme);
      char *normalized = malloc(length + 1);
      if (normalized == NULL) {
        error_exit(INTERNAL_ERR);
      }
      size_t normalized_length = 0;
      for (size_t i = 0; i < length; i++) {
        if (lexeme[i] == '_') {
          if (i == 0 || i + 1 == length ||
              !isdigit((unsigned char)lexeme[i - 1]) ||
              !isdigit((unsigned char)lexeme[i + 1])) {
            free(normalized);
            error_exit(LEX_ERR);
          }
          continue;
        }
        normalized[normalized_length++] = lexeme[i];
      }
      normalized[normalized_length] = '\0';

      if (!isDouble) {
        char *end = NULL;
        errno = 0;
        long value = strtol(normalized, &end, 10);
        if (end == normalized || *end != '\0' || errno == ERANGE ||
            value > INT_MAX ||
            (normalized_length > 1 && normalized[0] == '0')) {
          free(normalized);
          fprintf(stderr, "Chyba: nespravny integer na riadku %d!\n",
                  token_line);
          error_exit(LEX_ERR);
        }
        strcpy(lexeme, normalized);
      } else {
        if (normalized_length > 0 &&
            (normalized[normalized_length - 1] == 'd' ||
             normalized[normalized_length - 1] == 'D')) {
          normalized[--normalized_length] = '\0';
        }
        char *end = NULL;
        errno = 0;
        strtod(normalized, &end);
        if (end == normalized || *end != '\0' || errno == ERANGE) {
          free(normalized);
          fprintf(stderr, "Chyba: nespravne desatinne cislo na riadku %d!\n",
                  token_line);
          error_exit(LEX_ERR);
        }
      }
      free(normalized);
      return;
    }

    switch (c) {
    case '>': {
      int next = lexer_getc(buffer_stream);
      (*current_column)++;
      if (next == '=') {
        token->type = SYMBOL_GREATER_OR_EQUAL;
      } else {
        lexer_ungetc(buffer_stream, next);
        (*current_column)--;
        token->type = SYMBOL_GREATER;
      }
      token->attribute = NULL;
      token->line = token_line;
      token->column = token_indent;
      return;
    }
    case '<': {
      int next = lexer_getc(buffer_stream);
      (*current_column)++;
      if (next == '=') {
        token->type = SYMBOL_LESS_OR_EQUAL;
      } else {
        lexer_ungetc(buffer_stream, next);
        (*current_column)--;
        token->type = SYMBOL_LESS;
      }
      token->attribute = NULL;
      token->line = token_line;
      token->column = token_indent;
      return;
    }
    case '=': {
      int next = lexer_getc(buffer_stream);
      (*current_column)++;
      if (next == '=') {
        token->type = SYMBOL_EQUALS;
      } else {
        lexer_ungetc(buffer_stream, next);
        (*current_column)--;
        token->type = SYMBOL_ASSIGN;
      }
      token->attribute = NULL;
      token->line = token_line;
      token->column = token_indent;
      return;
    }
    case '(': {
      int next = lexer_getc(buffer_stream);
      (*current_column)++;
      if (next == ')' && g_previous_token != TOKEN_IDENTIFIER) {
        token->type = LITERAL_UNIT;
      } else {
        lexer_ungetc(buffer_stream, next);
        (*current_column)--;
        token->type = SYMBOL_OPENING_ROUND_BRACKET;
      }
      token->attribute = NULL;
      token->line = token_line;
      token->column = token_indent;
      return;
    }
    case ')':
      token->type = SYMBOL_CLOSING_ROUND_BRACKET;
      token->attribute = NULL;
      token->line = token_line;
      token->column = token_indent;
      return;
    case '{':
      token->type = SYMBOL_OPENING_COMPLEX_BRACKET;
      token->attribute = NULL;
      token->line = token_line;
      token->column = token_indent;
      return;
    case '}':
      token->type = SYMBOL_CLOSING_COMPLEX_BRACKET;
      token->attribute = NULL;
      token->line = token_line;
      token->column = token_indent;
      return;
    case ':':
      token->type = SYMBOL_DOUBLE_DOTS;
      token->attribute = NULL;
      token->line = token_line;
      token->column = token_indent;
      return;
    case ';':
      token->type = SYMBOL_SEMICOLON;
      token->attribute = NULL;
      token->line = token_line;
      token->column = token_indent;
      return;
    case '*':
      token->type = SYMBOL_MULTIPLY;
      token->attribute = NULL;
      token->line = token_line;
      token->column = token_indent;
      return;
    case '+':
      token->type = SYMBOL_PLUS;
      token->attribute = NULL;
      token->line = token_line;
      token->column = token_indent;
      return;
    case '-':
      token->type = SYMBOL_MINUS;
      token->attribute = NULL;
      token->line = token_line;
      token->column = token_indent;
      return;
    case '.':
      token->type = SYMBOL_DOT;
      token->attribute = NULL;
      token->line = token_line;
      token->column = token_indent;
      return;
    case ',':
      token->type = SYMBOL_COMMA;
      token->attribute = NULL;
      token->line = token_line;
      token->column = token_indent;
      return;
    case '@': {
      const char *word = "main";
      for (int w = 0; word[w] != '\0'; w++) {
        int ch = lexer_getc(buffer_stream);
        (*current_column)++;
        if (ch != word[w]) {
          fprintf(stderr, "Chyba: ocakavane @main na riadku %d!\n", token_line);
          error_exit(LEX_ERR);
        }
      }
      token->type = TOKEN_MAIN;
      token->attribute = NULL;
      token->line = token_line;
      token->column = token_indent;
      return;
    }
    case '!': {
      int next = lexer_getc(buffer_stream);
      (*current_column)++;
      if (next == '=') {
        token->type = SYMBOL_NOT_EQUALS;
      } else {
        lexer_ungetc(buffer_stream, next);
        (*current_column)--;
        token->type = SYMBOL_NOT;
      }
      token->attribute = NULL;
      token->line = token_line;
      token->column = token_indent;
      return;
    }
    case '&': {
      int next = lexer_getc(buffer_stream);
      (*current_column)++;
      if (next != '&') {
        fprintf(stderr, "Chyba: ocakavane && na riadku %d!\n", token_line);
        error_exit(LEX_ERR);
      }
      token->type = SYMBOL_AND;
      token->attribute = NULL;
      token->line = token_line;
      token->column = token_indent;
      return;
    }
    case '|': {
      int next = lexer_getc(buffer_stream);
      (*current_column)++;
      if (next != '|') {
        fprintf(stderr, "Chyba: ocakavane || na riadku %d!\n", token_line);
        error_exit(LEX_ERR);
      }
      token->type = SYMBOL_OR;
      token->attribute = NULL;
      token->line = token_line;
      token->column = token_indent;
      return;
    }
    default:
      error_exit(LEX_ERR);
    }
  }

  if (g_indents.top > 0 || g_pending_dedents > 0) {
    if (g_pending_dedents > 0) {
      g_pending_dedents--;
    } else {
      indent_decrease(&g_indents);
    }
    token->type = DEDENT;
    token->attribute = NULL;
    token->line = *current_line;
    token->column = 0;
    return;
  }

  token->type = TOKEN_EOF;
  token->attribute = NULL;
  token->line = *current_line;
  token->column = *current_column;
  return;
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

// Funkcia get_tokens teraz prijima napr. nacitany buffer/string
Tokens get_tokens(String *input_string) {
  int current_line = 1;
  int current_column = 1;
  Token t;
  g_previous_token = TOKEN_EOF;

  Buffer buffer_stream = init_lexer_buffer(input_string);

  Tokens tokens;
  tokens.capacity = 256;
  tokens.length = 0;
  tokens.arrayPtr = malloc(tokens.capacity * sizeof(Token));
  if (tokens.arrayPtr == NULL) {
    fprintf(stderr, "Chyba: nepodarilo sa alokovat pamat!\n");
    error_exit(INTERNAL_ERR);
  };

  while (true) {
    get_token(&t, &current_line, &current_column, &buffer_stream);
    g_previous_token = t.type;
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
  case KEYWORD_NULL:
    return "`null`";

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

