/*
 * Bezpecne ukoncenie programu - pred exit() uvolni vsetku pouzivanu pamat
 * Authors: xhankod00, xsedmim00
 */

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#include "error.h"

#define CLEANUP_BUCKETS 128

typedef struct SCleanup Cleanup;
struct SCleanup {
  CleanupFunc function;
  void *data;
  Cleanup *next;
};
static Cleanup *buckets[CLEANUP_BUCKETS] = {0};
// hashtable of linked lists of cleanups

Cleanup **get_bucket(void *data) {
  return buckets + (((long)data / sizeof(void *)) % CLEANUP_BUCKETS);
}

void register_cleanup(CleanupFunc function, void *data) {
  Cleanup **bucket = get_bucket(data);

  if (*bucket == NULL) {
    *bucket = malloc(sizeof(Cleanup));
    if (*bucket == NULL) {
      function(data);
      error_exit(INTERNAL_ERR);
    }
    **bucket = (Cleanup){function, data, NULL};
  } else {
    Cleanup *tail = *bucket;
    while (tail->next != NULL) {
      tail = tail->next;
    }
    tail->next = malloc(sizeof(Cleanup));
    *tail->next = (Cleanup){function, data, NULL};
  }
}

void unregister_fail() {
  fprintf(stderr, "Tried to unregister non-existent cleanup\n");
  error_exit(INTERNAL_ERR);
}

void unregister_cleanup_recurse(Cleanup *prev, Cleanup *current, void *data) {
  if (current == NULL) {
    unregister_fail();
  }

  if (current->data == data) {
    prev->next = current->next;
    free(current);
  } else {
    unregister_cleanup_recurse(current, current->next, data);
  }
}

void unregister_cleanup(void *data) {
  Cleanup *cleanup = *get_bucket(data);
  if (cleanup == NULL) {
    unregister_fail();
  }

  if (cleanup->data != data) {
    unregister_cleanup_recurse(cleanup, cleanup->next, data);
  } else {
    *get_bucket(data) = cleanup->next;
    free(cleanup);
  }
}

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
  for (int i = 0; i < CLEANUP_BUCKETS; i++) {
    Cleanup *next = buckets[i];
    while (next != NULL) {
      Cleanup *current = next;
      next = current->next;

      current->function(current->data);
      free(current);
    }
  }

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
