// Autor: xhankod00
#include <stdio.h>

#include "src/parser.h"
#include "src/scanner.h"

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

  Program *program_tree = parse_program(tokens.arrayPtr, tokens.length);
  free_tokens(&tokens);

  free_program(program_tree);
  string_free(&input_string);
  return 0;
}
