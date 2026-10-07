/*
 * Bezpecne ukoncenie programu - pred exit() uvolni vsetku pouzivanu pamat
 * Authors: xhankod00, xsedmim00
 */

#ifndef IFJ_2026_ERROR_H
#define IFJ_2026_ERROR_H

#include <stdint.h>
#include <stdio.h>

// from the assignment
#define LEX_ERR 1
#define SYNTAX_ERR 2
#define MISSING_FN_ERR 3
#define DECLARATION_ERR 4
#define CARDINALITY_ERR 5
#define TYPE_ERR 6
#define ASSIGN_ERR 7
#define SEMANTIC_ERR 10
#define INTERNAL_ERR 99

// user defined
#define UNIMPLEMENTED_ERR 50
#define ASSERTION_ERR 51

// Funkcia, ktora vie uvolnit dany kusok pamate (napr. free)
typedef void (*CleanupFunc)(void *data);

// Zaregistruje cleanup funkciu pre data - cleanup sa potom zavola automaticky
// pri error_exit
void register_cleanup(CleanupFunc function, void *data);

// Odregistruje cleanup funkciu pre data (napr. ked uz boli uvolnene alebo su v
// bezpeci)
void unregister_cleanup(void *data);

// Bezpecne uvolni vsetku registrovanu pamat a ukonci program s danym exit kodom
// Exit kody podla IFJ26: 1 = lexikalna chyba, 2 = syntakticka chyba, 99 =
// interna chyba (napr. alokacia)
void error_exit(int exit_code) __attribute__((noreturn));

// error_exit with pretty error messages
void error_at(int exit_code, uint32_t line, uint32_t column, char *msg, ...);

// Bezpecne uvolni vsetku registrovanu pamat a ukonci program s danym exit kodom
// Exit kody podla IFJ26: 1 = lexikalna chyba, 2 = syntakticka chyba, 99 =
// interna chyba (napr. alokacia)
void _error_exit(int exit_code) __attribute__((noreturn));

void _error_header(char *file, int line);

// error_exit with pretty error messages
void _error_at(int exit_code, uint32_t line, uint32_t column, char *msg, ...);

#define error_exit(code)                                                       \
  do {                                                                         \
    _error_header((char *)__FILE__, __LINE__);                                 \
    _error_exit(code);                                                         \
  } while (0)

#define error_header() _error_header((char *)__FILE__, __LINE__);

#define error_at(exit_code, line, column, msg, ...)                            \
  do {                                                                         \
    _error_header((char *)__FILE__, __LINE__);                                 \
    _error_at(exit_code, line, column, msg __VA_OPT__(, ) __VA_ARGS__);        \
  } while (0)

#define unimplemented()                                                        \
  do {                                                                         \
    fprintf(stderr, "%s is unimplemented\n", __func__);                        \
    _error_exit(UNIMPLEMENTED_ERR);                                            \
  } while (0)

#endif // IFJ_2026_ERROR_H
