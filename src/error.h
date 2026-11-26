/*
 * IFJ Implementace překladače imperativního jazyka IFJ26
 * Varianta - vv-BVS
 *
 * Autoři:  xhankod00 - Dávid Hanko
 *          xsedmim00 - Matyáš Sedmidubský
 */

#ifndef IFJ_2026_ERROR_H
#define IFJ_2026_ERROR_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

// from the assignment
#define LEX_ERR 1
#define SYNTAX_ERR 2
#define MISSING_ERR 3
#define DECLARATION_ERR 4
#define ARITY_ERR 5
#define TYPE_ERR 6
#define ASSIGN_ERR 7
#define SEMANTIC_ERR 10
#define INTERNAL_ERR 99

// user defined
#define UNIMPLEMENTED_ERR 40
#define ASSERTION_ERR 41

// Bezpecne uvolni vsetku registrovanu pamat a ukonci program s danym exit kodom
// Exit kody podla IFJ26: 1 = lexikalna chyba, 2 = syntakticka chyba, 99 =
// interna chyba (napr. alokacia)
void error_exit(int exit_code) __attribute__((noreturn));

// error_exit with pretty error messages
void error_at(int exit_code, uint32_t line, uint32_t column, const char *msg,
              ...) __attribute__((noreturn));

// error_exit with pretty error messages (without column pointer)
void error_line(int exit_code, uint32_t line, const char *msg, ...)
    __attribute__((noreturn));

// Bezpecne uvolni vsetku registrovanu pamat a ukonci program s danym exit kodom
// Exit kody podla IFJ26: 1 = lexikalna chyba, 2 = syntakticka chyba, 99 =
// interna chyba (napr. alokacia)
void _error_exit(int exit_code) __attribute__((noreturn));

void _error_header(char *file, int line);

// error_exit with pretty error messages
void _error_at(int exit_code, uint32_t line, uint32_t column, const char *msg,
               ...) __attribute__((noreturn));

// error_exit with pretty error messages (without column pointer)
void _error_line(int exit_code, uint32_t line, const char *msg, ...)
    __attribute__((noreturn));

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

#define error_line(exit_code, line, msg, ...)                                  \
  do {                                                                         \
    _error_header((char *)__FILE__, __LINE__);                                 \
    _error_line(exit_code, line, msg __VA_OPT__(, ) __VA_ARGS__);              \
  } while (0)

#define unimplemented()                                                        \
  do {                                                                         \
    fprintf(stderr, "%s is unimplemented\n", __func__);                        \
    _error_exit(UNIMPLEMENTED_ERR);                                            \
  } while (0)

// Always return a heap allocation, exit with INTERNAL_ERR otherwise
void *checked_malloc(size_t size);
void *checked_calloc(size_t count, size_t size);
void *checked_realloc(void *ptr, size_t size);
char *checked_strdup(const char *str);

#endif // IFJ_2026_ERROR_H
