// scanner_driver.c -- filter driver for the scanner.

#include "scanner.h"

#include <stdio.h>

int main(void) {
  input_string = string_malloc();
  string_input(&input_string);

  Tokens tokens = get_tokens(&input_string);
  for (uint32_t i = 0; i < tokens.length; i++) {
    Token *token = tokens.arrayPtr + i;
    if (token->attribute != NULL) {
      printf("%s %s\n", stringify_token(token->type), token->attribute);
    } else {
      printf("%s\n", stringify_token(token->type));
    }
  }

  free_tokens(&tokens);
  string_free(&input_string);

  return 0;
}
