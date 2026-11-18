// Autor: xhankod00
#include <stdio.h>

#include "src/callers.h"
#include "src/parser.h"
#include "src/scanner.h"
#include "src/semantic.h"
#include "src/symtable.h"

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

  init_symtable();
  init_callers();
  analyze_program(program_tree);

  free_callers();
  free_symtable();
  free_program(program_tree);
  string_free(&input_string);
  return 0;
}
