/*
 * IFJ Implementace překladače imperativního jazyka IFJ26
 * Varianta - vv-BVS
 *
 * Autoři:  xhankod00 - Dávid Hanko
 */

#include "error.h"
#include "input.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

String input_string = {0};

String string_malloc(void) {
  size_t size = STRING_DEFAULT_MALLOC;
  char *str = checked_malloc(sizeof(char) * size);
  String result = {str, 0, size};
  return result;
}

void string_realloc(String *str) {
  size_t new_capacity = str->capacity * 2;
  str->data = checked_realloc(str->data, sizeof(char) * new_capacity);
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