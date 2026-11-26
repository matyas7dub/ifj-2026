/*
 * IFJ Implementace překladače imperativního jazyka IFJ26
 * Varianta - vv-BVS
 *
 * Autoři:  xhankod00 - Dávid Hanko
 */

#ifndef IFJ_2026_INPUT_H
#define IFJ_2026_INPUT_H

#include <stddef.h>

#define STRING_DEFAULT_MALLOC 1024

typedef struct {
  char *data;
  size_t length;
  size_t capacity;
} String;

extern String input_string;

String string_malloc(void);
void string_realloc(String *str);
int string_input(String *str);
void string_free(String *str);

#endif // IFJ_2026_INPUT_H