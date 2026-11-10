// Autor: xhankod00
#include <stdio.h>
#include <stdlib.h>

#include "input.h"
#include "scanner.h"


int main() {
  int c = getc(stdin);
  if (c == EOF) {
    fprintf(stderr, "Nebol dany program na analyzu.\n");
    return 1;
  }
  ungetc(c, stdin);

  input_string = string_malloc();
  string_input(&input_string);

  Tokens tokens = get_tokens(&input_string);

  free_tokens(&tokens);
  string_free(&input_string);

  return 0;
}