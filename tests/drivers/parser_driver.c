// parser_driver.c -- filter driver for the parser.
//
// Reads IFJ source on stdin, parses it and dumps the resulting AST on
// stdout. On a syntax error the parser calls error_exit(), so the process
// dies with the proper exit code before anything is printed.

#include "ast_dump.h"
#include "parser.h"

int main(void) {
  input_string = string_malloc();
  string_input(&input_string);
  Tokens tokens = get_tokens(&input_string);

  Program *program = parse_program(tokens.arrayPtr, tokens.length);
  free_tokens(&tokens);
  string_free(&input_string);

  dump_program(program);

  free_program(program);
  return 0;
}
