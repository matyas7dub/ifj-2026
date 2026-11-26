/*
 * IFJ Implementace překladače imperativního jazyka IFJ26
 * Varianta - vv-BVS
 *
 * Autoři:  xohnut01 - Martin Ohnút
 */

#ifndef STACK_H
#define STACK_H

#include "scanner.h"
#include <stdbool.h>

struct SExpression;
typedef struct SExpression Expression;

typedef enum { STACK_TERMINAL, STACK_NONTERMINAL, STACK_STOP } StackItemType;

typedef struct SStackItem {
  StackItemType type;
  TokenType token_type;
  Expression *ast_node;
  Token *token;
  bool is_unary;
} StackItem;

typedef struct {
  StackItem *items;
  int top;
  int capacity;
} Stack;

/* Creates stack */
Stack *stack_init(int capacity);

/* Frees stack memory */
void stack_free(Stack *s);

/* Pushes item onto stack */
void stack_push(Stack *s, StackItem item);

/* Pops stack item */
StackItem stack_pop(Stack *s);

/* Returns stack item on top of the stack */
StackItem *stack_top(Stack *s);

/* Returns topest terminal on the stack */
StackItem *stack_top_terminal(Stack *s);

/* Inserts stop onto stack */
void stack_insert_stop(Stack *s);

/* Prints stack, used for debug */
void print_stack(Stack *expression_stack);

#endif
