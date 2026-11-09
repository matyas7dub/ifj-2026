// Autor: xhankod00
#include <stdio.h>
#include <stdlib.h>

#include "scanner.h"

int main() {

  int c = getc(stdin);
  if (c == EOF) {
    fprintf(stderr, "Nebol dany program na analyzu.\n");
    return 1; // nie som si isty aka chyba to je, ale nakolko entry point je scanner, tak for now je to jeho vec
  }
  ungetc(c, stdin);

  Tokens tokens = get_tokens();

  // Bezpecne uvolnime vsetky tokeny aj ich atributy
  free_tokens(&tokens);

  return 0;
}
