// Autor: xhankod00
#include <stdio.h>
#include <stdlib.h>

#include "scanner.h"

#define STRING_DEFAULT_MALLOC 1024

struct String string_malloc(void);
void string_realloc(struct String *str);
int string_input(struct String *str);

int main() {
  int c = getc(stdin);
  if (c == EOF) {
    fprintf(stderr, "Nebol dany program na analyzu.\n");
    return 1; // nie som si isty aka chyba to je, ale nakolko entry point je scanner, tak for now je to jeho vec
  }
  ungetc(c, stdin);

  struct String input_string = string_malloc();
  string_input(&input_string);

  Tokens tokens = get_tokens(&input_string);

  free_tokens(&tokens);
  free(input_string.data);

  return 0;
}

struct String string_malloc(void) {
  size_t size = STRING_DEFAULT_MALLOC;
  char *str = malloc(sizeof(char) * size);
  if (str == NULL) {
    fprintf(stderr, "Chyba pri alokacii stringu.\n");
    exit(99);
  }
  struct String result = {str, 0, size};
  return result;
}

void string_realloc(struct String *str) {
  size_t new_capacity = str->capacity * 2;
  char *new_str = realloc(str->data, sizeof(char) * new_capacity);
  if (new_str == NULL) {
    fprintf(stderr, "Chyba pri realokacii stringu.\n");
    exit(99);
  }
  str->data = new_str;
  str->capacity = new_capacity;
}

int string_input(struct String *str) {
  int c;
  while ((c = getc(stdin)) != EOF) {
    if (str->length + 1 >= str->capacity) {
      string_realloc(str);
    }
    str->data[str->length++] = (char)c;
  }

  str->data[str->length] = '\0';
  return c;
}