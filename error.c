/*
 * Bezpecne ukoncenie programu - pred exit() uvolni vsetku pouzivanu pamat
 * Authors: xhankod00, xsedmim00
 */

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#include "error.h"

void _error_header(char *file, int line) {
#ifdef DEBUG
  fprintf(stderr, "%s:%i crashed:\n", file, line);
#else
  (void)file;
  (void)line;
#endif
}

void _error_exit(int exit_code) {
#ifdef DEBUG
  fprintf(stderr, "exiting with code %i\n", exit_code);
#endif
  exit(exit_code);
}

void _error_at(int exit_code, uint32_t line, uint32_t column, char *msg, ...) {
  // TODO: prettier format
  fprintf(stderr, "%u:%u : ", line, column);

  va_list args;
  va_start(args, msg);
  vfprintf(stderr, msg, args);
  va_end(args);

  _error_exit(exit_code);
}
