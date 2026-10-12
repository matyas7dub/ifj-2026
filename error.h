// Author: xhankod00

#ifndef IFJ_2026_ERROR_H
#define IFJ_2026_ERROR_H

// Funkcia, ktora vie uvolnit dany kusok pamate (napr. free)
typedef void (*CleanupFunc)(void *data);

// Zaregistruje cleanup funkciu pre data - cleanup sa potom zavola automaticky pri error_exit
void register_cleanup(CleanupFunc function, void *data);

// Odregistruje cleanup funkciu pre data (napr. ked uz boli uvolnene alebo su v bezpeci)
void unregister_cleanup(void *data);

// Bezpecne uvolni vsetku registrovanu pamat a ukonci program s danym exit kodom
// Exit kody podla IFJ26: 1 = lexikalna chyba, 2 = syntakticka chyba, 99 = interna chyba (napr. alokacia)
void error_exit(int exit_code) __attribute__((noreturn));

#endif //IFJ_2026_ERROR_H
