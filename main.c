/*
Kompilacia: gcc main.c scanner.c error.c -std=c99 -Wall -Werror -o run
Spustenie: ./run code
*/

#include <stdio.h>
#include "scanner.h"
#include <stdlib.h>

int main(int argc, char *argv[]) {
    FILE *file = stdin;

    // Skontrolujeme ci nam clovek zadal subor ako argument
    if (argc > 1) {
        file = fopen(argv[1], "r");
        if (file == NULL) {
            printf("Chyba: Nepodarilo sa otvorit subor %s\n", argv[1]);
            return 1;
        }
    } else {
        printf("Pouzi to prosim takto: %s <nazov_suboru>\n", argv[0]);
        return 1;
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
