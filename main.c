/*
 * IFJ Implementace překladače imperativního jazyka IFJ26
 * Varianta - vv-BVS
 *
 * Autoři:  xhankod00 - Dávid Hanko
 *          xohnut01 - Martin Ohnút
 *          xlapkam00 - Matej Lapka
 *          xsedmim00 - Matyáš Sedmidubský
 */

#include "src/callers.h"
#include "src/codegen.h"
#include "src/input.h"
#include "src/ir.h"
#include "src/ir_generator.h"
#include "src/parser.h"
#include "src/scanner.h"
#include "src/semantic.h"
#include "src/symtable.h"

int main() {
  input_string = string_malloc();
  string_input(&input_string);

  Tokens tokens = get_tokens(&input_string);

  Program *program_tree = parse_program(tokens.arrayPtr, tokens.length);
  free_tokens(&tokens);

  init_symtable();
  init_callers();
  analyze_program(program_tree);

  IRProgram *ir = ir_create();
  ir_generate_program(ir, program_tree);
  generate_target_code(ir, stdout);

  ir_free(ir);
  free_callers();
  free_symtable();
  free_program(program_tree);
  string_free(&input_string);
  return 0;
}
