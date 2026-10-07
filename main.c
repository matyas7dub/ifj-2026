#include <stdio.h>
#include <scanner.h>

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



    // Na konci nezabudneme zatvorit subor
    if (file != stdin) {
        fclose(file);
    }

    return 0;
}