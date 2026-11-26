/*
 * IFJ Implementace překladače imperativního jazyka IFJ26
 * Varianta - vv-BVS
 *
 * Autoři:  xhankod00 - Dávid Hanko
 *          xsedmim00 - Matyáš Sedmidubský
 */

#include "error.h"
#include "input.h"
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  const char *start;
  size_t length;
  bool ends_with_newline;
} LineSlice;

int digit_count(uint32_t n) {
  int digits = 1;
  while (n >= 10) {
    n /= 10;
    digits++;
  }
  return digits;
}

void find_context_lines(uint32_t target_line, LineSlice *prev, bool *has_prev,
                        LineSlice *curr, bool *has_curr, LineSlice *next,
                        bool *has_next) {
  *has_prev = false;
  *has_curr = false;
  *has_next = false;

  if (input_string.data == NULL || target_line == 0) {
    return;
  }

  const char *data = input_string.data;
  size_t len = input_string.length;
  uint32_t cur_line = 1;
  size_t line_start = 0;

  for (size_t i = 0; i <= len; i++) {
    bool is_nl = (i < len && data[i] == '\n');
    bool is_eof = (i == len);

    if (is_nl || is_eof) {
      size_t line_len = i - line_start;
      if (line_len > 0 && data[line_start + line_len - 1] == '\r') {
        line_len--;
      }

      LineSlice slice = {
          .start = data + line_start,
          .length = line_len,
          .ends_with_newline = is_nl,
      };

      if (target_line > 1 && cur_line == target_line - 1) {
        *prev = slice;
        *has_prev = true;
      } else if (cur_line == target_line) {
        *curr = slice;
        *has_curr = true;
      } else if (cur_line == target_line + 1) {
        if (slice.length > 0 || slice.ends_with_newline) {
          *next = slice;
          *has_next = true;
        }
        break;
      }

      if (is_eof) {
        break;
      }

      cur_line++;
      line_start = i + 1;
    }
  }
}

void print_source_line(const char *prefix, int width, uint32_t line_num,
                       LineSlice slice) {
  fprintf(stderr, "%s%*u | ", prefix, width, line_num);
  if (slice.length > 0) {
    fwrite(slice.start, 1, slice.length, stderr);
  }
  fputc('\n', stderr);
}

void print_error_context(uint32_t line, bool has_column, uint32_t column,
                         const char *msg, va_list args) {
  char msg_buf[1024];
  if (msg != NULL) {
    vsnprintf(msg_buf, sizeof(msg_buf), msg, args);
    size_t msg_len = strlen(msg_buf);
    while (msg_len > 0 &&
           (msg_buf[msg_len - 1] == '\n' || msg_buf[msg_len - 1] == '\r')) {
      msg_buf[--msg_len] = '\0';
    }
  } else {
    msg_buf[0] = '\0';
  }

  LineSlice prev = {0}, curr = {0}, next = {0};
  bool has_prev = false, has_curr = false, has_next = false;
  find_context_lines(line, &prev, &has_prev, &curr, &has_curr, &next,
                     &has_next);

  if (!has_curr) {
    if (has_column) {
      fprintf(stderr, "%u:%u: error: %s\n", line, column, msg_buf);
    } else {
      fprintf(stderr, "%u: error: %s\n", line, msg_buf);
    }
    return;
  }

  if (has_column) {
    fprintf(stderr, "%u:%u: error:\n", line, column);
  } else {
    fprintf(stderr, "%u: error: %s\n", line, msg_buf);
  }

  uint32_t max_line = has_next ? line + 1 : line;
  int width = digit_count(max_line);

  if (has_prev) {
    print_source_line("  ", width, line - 1, prev);
  }

  print_source_line("> ", width, line, curr);

  if (has_column) {
    fprintf(stderr, "  %*s | ", width, "");
    size_t col_offset = (column > 0) ? (size_t)(column - 1) : 0;
    size_t max_offset = curr.length + 1;
    if (col_offset > max_offset) {
      col_offset = max_offset;
    }
    for (size_t i = 0; i < col_offset; i++) {
      fputc((i < curr.length && curr.start[i] == '\t') ? '\t' : ' ', stderr);
    }
    if (msg_buf[0] != '\0') {
      fprintf(stderr, "^-- %s\n", msg_buf);
    } else {
      fprintf(stderr, "^\n");
    }
  }

  if (has_next) {
    print_source_line("  ", width, line + 1, next);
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
  exit(exit_code);
}

void _error_at(int exit_code, uint32_t line, uint32_t column, const char *msg,
               ...) {
  va_list args;
  va_start(args, msg);
  print_error_context(line, true, column, msg, args);
  va_end(args);

  _error_exit(exit_code);
}

void _error_line(int exit_code, uint32_t line, const char *msg, ...) {
  va_list args;
  va_start(args, msg);
  print_error_context(line, false, 0, msg, args);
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
