/*
 * Bezpecne ukoncenie programu - pred exit() uvolni vsetku pouzivanu pamat
 * Autor: xhankod00
 */

#include "error.h"

#include <stdio.h>
#include <stdlib.h>

#define MAX_CLEANUPS 32

// Struktura pre jednu registrovanu alokaciu
typedef struct {
    CleanupFunc function;
    void *data;
} Cleanup;

// Register vsetkych zatial pouzivanych alokacii
static Cleanup cleanups[MAX_CLEANUPS];
static int cleanup_count = 0;

void register_cleanup(CleanupFunc function, void *data) {
    if (cleanup_count >= MAX_CLEANUPS) {
        fprintf(stderr, "Chyba: pretecenie cleanup registra!\n");
        exit(99);
    }
    cleanups[cleanup_count].function = function;
    cleanups[cleanup_count].data = data;
    cleanup_count++;
}

void unregister_cleanup(void *data) {
    for (int i = 0; i < cleanup_count; i++) {
        if (cleanups[i].data == data) {
            cleanups[i] = cleanups[cleanup_count - 1];
            cleanup_count--;
            return;
        }
    }
}

void error_exit(int exit_code) {
    // Uvolnujeme od konca, aby sme zachovali poradie uvolnovania (napr. ak sa jedna o zasobnik)
    for (int i = cleanup_count - 1; i >= 0; i--) {
        cleanups[i].function(cleanups[i].data);
    }
    exit(exit_code);
}
