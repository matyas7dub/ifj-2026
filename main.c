// Autor: xhankod00
#include <stdio.h>

#include "codegen.h"
#include "input.h"
#include "ir.h"
#include "ir_generator.h"
#include "parser.h"
#include "scanner.h"
#include "semantic.h"
#include "symtable.h"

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

  analyze_program(program_tree);

  IRProgram *ir = ir_create();
  if (ir == NULL) {
    fprintf(stderr, "Nepodarilo se vytvorit IR.\n");
    return 99;
  }

  if (!ir_generate_program(ir, program_tree)) {
    fprintf(stderr, "IR generation failed.\n");
    ir_free(ir);
    return 99;
  }

  if (!generate_target_code(ir, stdout)) {
    return 99;
  }

  ir_free(ir);
  free_symtable();
  free_program(program_tree);
  string_free(&input_string);
  return 0;
}
