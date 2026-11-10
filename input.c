/*
 * Vstup pre IFJ26
 * Autor: xhankod00
 */

#include "input.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

String input_string = {0};

String string_malloc(void) {
  size_t size = STRING_DEFAULT_MALLOC;
  char *str = malloc(sizeof(char) * size);
  if (str == NULL) {
    fprintf(stderr, "Chyba pri alokacii stringu.\n");
    exit(99);
  }
  String result = {str, 0, size};
  return result;
}

void string_realloc(String *str) {
  size_t new_capacity = str->capacity * 2;
  char *new_str = realloc(str->data, sizeof(char) * new_capacity);
  if (new_str == NULL) {
    fprintf(stderr, "Chyba pri realokacii stringu.\n");
    exit(99);
  }
  str->data = new_str;
  str->capacity = new_capacity;
}

int string_input(String *str) {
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

void string_free(String *str) {
  free(str->data);
  str->data = NULL;
  str->length = 0;
  str->capacity = 0;
}