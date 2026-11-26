/*
 * Error handling helpers
 * Authors: xhankod00, xsedmim00
 */

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

void *checked_malloc(size_t size) {
  void *allocation = malloc(size);
  if (allocation == NULL) {
    error_exit(INTERNAL_ERR);
  }
  return allocation;
}

void *checked_calloc(size_t count, size_t size) {
  void *allocation = calloc(count, size);
  if (allocation == NULL) {
    error_exit(INTERNAL_ERR);
  }
  return allocation;
}

void *checked_realloc(void *ptr, size_t size) {
  void *allocation = realloc(ptr, size);
  if (allocation == NULL) {
    error_exit(INTERNAL_ERR);
  }
  return allocation;
}

char *checked_strdup(const char *str) {
  char *copy = strdup(str);
  if (copy == NULL) {
    error_exit(INTERNAL_ERR);
  }
  return copy;
}
