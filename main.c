// Autor: xhankod00
#include <stdio.h>
#include "scanner.h"
#include <stdlib.h>

int main(int argc, char *argv[]) {
    FILE *file = stdin; // abstrakcia pre funkcnost v pripade subora/konzoloveho vstupu

    // Skontrolujeme ci nam clovek zadal subor ako argument
    if (argc > 1) {
        file = fopen(argv[1], "r");
        if (file == NULL) {
            fprintf(stderr, "Chyba: Nepodarilo sa otvorit subor %s\n", argv[1]);
            return 99;
        }
    }

    Tokens tokens = get_tokens(file);

    // Na konci nezabudneme zatvorit subor
    if (file != stdin) {
        fclose(file);
    }

    // Bezpecne uvolnime vsetky tokeny aj ich atributy
    free_tokens(&tokens);

    return 0;
}
