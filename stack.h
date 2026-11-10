
#ifndef STACK_H
#define STACK_H

#include <stdbool.h>
#include "scanner.h"

struct SExpression;
typedef struct SExpression Expression;

typedef enum {
    STACK_TERMINAL,
    STACK_NONTERMINAL,
    STACK_STOP
} StackItemType;

typedef struct SStackItem {
    StackItemType type;
    TokenType token_type;
    Expression *ast_node;
    char *attribute;
    bool is_unary;
} StackItem;

typedef struct {
    StackItem *items;
    int top;
    int capacity;
} Stack;

Stack *stack_init(int capacity);
void stack_free(Stack *s);
void stack_push(Stack *s, StackItem item);
StackItem stack_pop(Stack *s);
StackItem *stack_top(Stack *s);
StackItem *stack_top_terminal(Stack *s);
void stack_insert_stop(Stack *s);
void print_stack(Stack *expression_stack);
int stack_item_index(StackItem item);

#endif
