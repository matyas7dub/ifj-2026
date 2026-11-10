
#include <stdio.h>
#include <stdlib.h>
#include "stack.h"
#include "error.h"
#include "parser.h"

Stack *stack_init(int capacity) {
    if (capacity <= 0) {
        capacity = 20;
    }

    Stack *s = malloc(sizeof(Stack));
    if (s == NULL) {
        return NULL;
    }

    s->items = malloc(sizeof(StackItem) * capacity);

    if (s->items == NULL) {
        free(s);
        return NULL;
    }

    s->top = -1;
    s->capacity = capacity;

    return s;
}

void stack_free(Stack *s) {
    if (s == NULL) {
        return;
    }

    free(s->items);
    free(s);
}

void stack_push(Stack *s, StackItem item) {
    if (s == NULL) {
        error_exit(INTERNAL_ERR);
    }

    if (s->top + 1 >= s->capacity) {
        int new_capacity = s->capacity * 2;

        StackItem *new_items =
            realloc(s->items, sizeof(StackItem) * new_capacity);

        if (new_items == NULL) {
            error_exit(INTERNAL_ERR);
        }

        s->items = new_items;
        s->capacity = new_capacity;
    }

    s->items[++s->top] = item;
}

StackItem stack_pop(Stack *s) {
    if (s == NULL || s->top < 0) {
        error_exit(INTERNAL_ERR);
    }

    return s->items[s->top--];
}

StackItem *stack_top(Stack *s) {
    if (s == NULL || s->top < 0) {
        return NULL;
    }

    return &s->items[s->top];
}

StackItem *stack_top_terminal(Stack *s) {
    if (s == NULL) {
        return NULL;
    }

    for (int i = s->top; i >= 0; i--) {
        if (s->items[i].type == STACK_TERMINAL) {
            return &s->items[i];
        }
    }

    return NULL;
}

void stack_insert_stop(Stack *s) {
    if (s == NULL) {
        error_exit(INTERNAL_ERR);
    }

    /* Najdeme nejbližší terminál od vrcholu. */
    int terminal_index = -1;

    for (int i = s->top; i >= 0; i--) {
        if (s->items[i].type == STACK_TERMINAL) {
            terminal_index = i;
            break;
        }
    }

    if (terminal_index == -1) {
        error_exit(INTERNAL_ERR);
    }

    /* Zvětšíme zásobník, pokud je potřeba. */
    if (s->top + 1 >= s->capacity) {
        int new_capacity = s->capacity * 2;

        StackItem *new_items =
            realloc(s->items, sizeof(StackItem) * new_capacity);

        if (new_items == NULL) {
            error_exit(INTERNAL_ERR);
        }

        s->items = new_items;
        s->capacity = new_capacity;
    }

    /*
     * STOP vložíme hned za nejbližší terminál.
     * Ostatní položky posuneme o jednu pozici doprava.
     */
    for (int i = s->top + 1; i > terminal_index + 1; i--) {
        s->items[i] = s->items[i - 1];
    }

    s->items[terminal_index + 1] = (StackItem) {
        .type = STACK_STOP,
        .token_type = TOKEN_EOF,
        .ast_node = NULL,
        .attribute = NULL,
        .is_unary = false
    };

    s->top++;
}

void print_stack(Stack *expression_stack) {
    fprintf(stderr, "\n--- STAV ZÁSOBNÍKU (top=%d) ---\n", expression_stack->top);
    for (int i = 0; i <= expression_stack->top; i++) {
        StackItem item = expression_stack->items[i];
        fprintf(stderr, "[%d] Typ: %s", i, (item.type == STACK_TERMINAL) ? "TERMINAL" : 
                                          (item.type == STACK_NONTERMINAL) ? "NONTERMINAL" : "STOP");
        
        if (item.type == STACK_TERMINAL) {
            fprintf(stderr, ", TokenType: %d", item.token_type);
        } else if (item.type == STACK_NONTERMINAL) {
            fprintf(stderr, ", AST Node (kind): %s", item.ast_node ? expression_kind_to_string(item.ast_node->kind) : "NULL");
        }
        fprintf(stderr, "\n");
    }
    fprintf(stderr, "-------------------------------\n");
}


int stack_item_index(StackItem item) {
    if (item.type != STACK_TERMINAL) {
        return -1;
    }

    if (item.is_unary) {
        if (item.token_type == SYMBOL_PLUS) {
            return 14;
        }

        if (item.token_type == SYMBOL_MINUS) {
            return 15;
        }

        return -1;
    }

    return map_token_to_index(item.token_type);
}