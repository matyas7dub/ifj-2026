#include <stdlib.h>
#include <string.h>

#include "error.h"
#include "parser.h"
#include "scanner.h"
#include "parser.h"
#include "stack.h"

// Prototypy funkcí pro parser výrazů
Expression *parse_expression();
static void parse_reduce(Stack *expression_stack);
Expression *create_leaf_expression(StackItem item);
Expression *create_unary_expression(TokenType op, Expression *operand);
Expression *create_binary_expression(TokenType op, Expression *left, Expression *right);
void free_expression(Expression *data); // Místo neexistujícího free_ast


char prec_table[16][16] = {
    /*       +   -   *   /   <   <=  >   >=  ==  !=  (   )   i   $   u+  u- */

    /* +  */ {'>', '>', '<', '<', '>', '>', '>', '>', '>', '>', '<', '>', '<', '>', '<', '<'},
    /* -  */ {'>', '>', '<', '<', '>', '>', '>', '>', '>', '>', '<', '>', '<', '>', '<', '<'},
    /* *  */ {'>', '>', '>', '>', '>', '>', '>', '>', '>', '>', '<', '>', '<', '>', '<', '<'},
    /* /  */ {'>', '>', '>', '>', '>', '>', '>', '>', '>', '>', '<', '>', '<', '>', '<', '<'},

    /* <  */ {'<', '<', '<', '<', 'E', 'E', 'E', 'E', 'E', 'E', '<', '>', '<', '>', '<', '<'},
    /* <= */ {'<', '<', '<', '<', 'E', 'E', 'E', 'E', 'E', 'E', '<', '>', '<', '>', '<', '<'},
    /* >  */ {'<', '<', '<', '<', 'E', 'E', 'E', 'E', 'E', 'E', '<', '>', '<', '>', '<', '<'},
    /* >= */ {'<', '<', '<', '<', 'E', 'E', 'E', 'E', 'E', 'E', '<', '>', '<', '>', '<', '<'},
    /* == */ {'<', '<', '<', '<', 'E', 'E', 'E', 'E', 'E', 'E', '<', '>', '<', '>', '<', '<'},
    /* != */ {'<', '<', '<', '<', 'E', 'E', 'E', 'E', 'E', 'E', '<', '>', '<', '>', '<', '<'},

    /* (  */ {'<', '<', '<', '<', '<', '<', '<', '<', '<', '<', '<', '=', '<', 'E', '<', '<'},
    /* )  */ {'>', '>', '>', '>', '>', '>', '>', '>', '>', '>', 'E', '>', 'E', '>', '>', '>'},
    /* i  */ {'>', '>', '>', '>', '>', '>', '>', '>', '>', '>', 'E', '>', 'E', '>', '>', '>'},
    /* $  */ {'<', '<', '<', '<', '<', '<', '<', '<', '<', '<', '<', 'E', '<', 'E', '<', '<'},

    /* u+ */ {'>', '>', '>', '>', '>', '>', '>', '>', '>', '>', '<', '>', '<', '>', '<', '<'},
    /* u- */ {'>', '>', '>', '>', '>', '>', '>', '>', '>', '>', '<', '>', '<', '>', '<', '<'}
};

static Token *token_ptr;
static uint32_t tokens_count;
static uint32_t tokens_remaining;

void set_tokens(Token *tokens, uint32_t count) {
  token_ptr = tokens;
  tokens_count = count;
  tokens_remaining = count;
}

Token *next_token() {
  if (tokens_remaining == 0) {
    fprintf(stderr, "Unexpectedly ran out of tokens\n");
    error_exit(SYNTAX_ERR);
  }

  tokens_remaining--;
  return token_ptr++;
}

void unget_token() {
  token_ptr--;
  tokens_remaining++;

  if (tokens_remaining > tokens_count) {
    fprintf(stderr, "Tried to unget a nonexistent token\n");
    error_exit(SYNTAX_ERR);
  }
}

Token *peek_token() {
  if (tokens_remaining == 0) {
    next_token(); // reuse error message
  }

  return token_ptr;
}

Token *peek_nth_token(uint32_t n) {
  if (n > tokens_remaining) {
    return NULL;
  }

  token_ptr += n;
  Token *t = token_ptr;
  token_ptr -= n;

  return t;
}

void *checked_malloc(long size) {
  void *allocation = malloc(size);
  if (allocation == NULL) {
    error_exit(INTERNAL_ERR);
  }
  return allocation;
}

void cmp_token_type(Token *token, TokenType expected) {
  if (token->type != expected) {
    error_at(SYNTAX_ERR, token->line, token->column, "Expected %s got %s\n",
             stringify_token(expected), stringify_token(token->type));
  }
}

ExpressionType parse_type() {
  Token *token = next_token();
  switch (token->type) {
  case KEYWORD_INT:
    return IntExpr;
  case KEYWORD_DOUBLE:
    return DoubleExpr;
  case KEYWORD_STRING:
    return StringExpr;
  case KEYWORD_UNIT:
    return UnitExpr;
  default:
    error_at(SYNTAX_ERR, token->line, token->column,
             "Expected one of `Int`, `Double`, `String`, `Unit` got %s\n",
             stringify_token(token->type));
  }

  // unreachable
  return UnitExpr;
}

ExpressionType parse_maybe_type() {
  if (next_token()->type == SYMBOL_DOUBLE_DOTS) {
    return parse_type();
  } else {
    unget_token();
    return UnknownExpr;
  }
}

/*

************************************EXPRESSION PARSER*************************************************

*/

const char *expression_kind_to_string(ExpressionKind kind) {
    switch (kind) {
        case IntegerLiteral:       return "IntegerLiteral";
        case DoubleLiteral:        return "DoubleLiteral";
        case StringLiteral:        return "StringLiteral";
        case BoolLiteral:          return "BoolLiteral";
        case UnitLiteral:          return "UnitLiteral";
        case IdentifierExpression: return "IdentifierExpression";

        case UnaryPos:             return "UnaryPos (+)";
        case UnaryNeg:             return "UnaryNeg (-)";

        case BinaryMul:            return "BinaryMul (*)";
        case BinaryDiv:            return "BinaryDiv (/)";
        case BinaryAdd:            return "BinaryAdd (+)";
        case BinarySub:            return "BinarySub (-)";

        case OpLt:                 return "OpLt (<)";
        case OpLte:                return "OpLte (<=)";
        case OpGt:                 return "OpGt (>)";
        case OpGte:                return "OpGte (>=)";
        case OpEq:                 return "OpEq (==)";
        case OpNeq:                return "OpNeq (!=)";

        default:                   return "UNKNOWN_EXPRESSION_KIND";
    }
}

// Rekurzivní funkce pro výpis AST stromu
void print_ast(Expression *node, int depth) {
    if (node == NULL) {
        for (int i = 0; i < depth; i++) fprintf(stderr, "  ");
        fprintf(stderr, "[NULL]\n");
        return;
    }

    // Vykreslíme odsazení podle hloubky ve stromu
    for (int i = 0; i < depth; i++) {
        fprintf(stderr, "  ");
    }

    // Vypíšeme typ aktuálního uzlu
    fprintf(stderr, "KIND: %s\n", expression_kind_to_string(node->kind));

    // Podle toho, co uzel obsahuje za data, rekurzivně zavoláme print_ast pro potomky
    switch (node->kind) {
        case UnaryPos:
        case UnaryNeg:
            // Unární výraz má jednoho potomka (operand)
            if (node->data.unary) {
                for (int i = 0; i < depth + 1; i++) fprintf(stderr, "  ");
                fprintf(stderr, "└── operand:\n");
                print_ast(node->data.unary->operand, depth + 2);
            }
            break;

        case BinaryMul:
        case BinaryDiv:
        case BinaryAdd:
        case BinarySub:
        case OpLt:
        case OpLte:
        case OpGt:
        case OpGte:
        case OpEq:
        case OpNeq:
            // Binární výraz má dva potomky (a, b)
            if (node->data.binary) {
                for (int i = 0; i < depth + 1; i++) fprintf(stderr, "  ");
                fprintf(stderr, "├── left (a):\n");
                print_ast(node->data.binary->a, depth + 2);

                for (int i = 0; i < depth + 1; i++) fprintf(stderr, "  ");
                fprintf(stderr, "└── right (b):\n");
                print_ast(node->data.binary->b, depth + 2);
            }
            break;

        case IntegerLiteral:
        case DoubleLiteral:
        case StringLiteral:
        case BoolLiteral:
        case UnitLiteral:
        case IdentifierExpression:
            // Listy stromu nemají další rekurzivní potomky
            break;

        default:
            break;
    }
}

int map_token_to_index(TokenType type) {
    switch (type) {
        case SYMBOL_PLUS:                  return 0;
        case SYMBOL_MINUS:                 return 1;
        case SYMBOL_MULTIPLY:              return 2;
        case SYMBOL_DIVIDE:                return 3;

        case SYMBOL_LESS:                  return 4;
        case SYMBOL_LESS_OR_EQUAL:         return 5;
        case SYMBOL_GREATER:               return 6;
        case SYMBOL_GREATER_OR_EQUAL:      return 7;
        case SYMBOL_EQUALS:                return 8;
        case SYMBOL_NOT_EQUALS:            return 9;

        case SYMBOL_OPENING_ROUND_BRACKET: return 10;
        case SYMBOL_CLOSING_ROUND_BRACKET: return 11;

        case TOKEN_IDENTIFIER:
        case LITERAL_INT:
        case LITERAL_DOUBLE:
        case LITERAL_STRING:
        case LITERAL_BOOLEAN:
        case KEYWORD_TRUE:
        case KEYWORD_FALSE:
        case KEYWORD_NULL:
            return 12;

        case TOKEN_EOF:
            return 13;

        default:
            return -1;
    }
}

static char *copy_text(const char *source) {
    if (source == NULL) {
        return NULL;
    }

    size_t length = strlen(source) + 1;
    char *copy = malloc(length);

    if (copy == NULL) {
        error_exit(INTERNAL_ERR);
    }

    memcpy(copy, source, length);
    return copy;
}

/* Vrátí index aktuálního vstupního tokenu. */
static int input_token_index(Token *token, bool expect_operand) {
    int index = map_token_to_index(token->type);

    if (expect_operand && token->type == SYMBOL_PLUS) {
        return 14;
    }

    if (expect_operand && token->type == SYMBOL_MINUS) {
        return 15;
    }

    /*
     * Token nepatří do výrazu.
     * Pro precedenční analýzu představuje konec výrazu.
     */
    if (index == -1) {
        return 13;
    }

    return index;
}


/* Vloží AST jako neterminál E. */
static void push_nonterminal(Stack *stack, Expression *ast) {
    stack_push(stack, (StackItem) {
        .type = STACK_NONTERMINAL,
        .token_type = TOKEN_EOF,
        .ast_node = ast,
        .attribute = NULL,
        .is_unary = false
    });
}

Expression *parse_expression(void) {
    Stack *stack = stack_init(20);

    if (stack == NULL) {
        error_exit(INTERNAL_ERR);
    }

    bool expect_operand = true;

    /*
     * Spodní značka zásobníku.
     * Reprezentuje konec výrazu ($).
     */
    stack_push(stack, (StackItem) {
        .type = STACK_TERMINAL,
        .token_type = TOKEN_EOF,
        .ast_node = NULL,
        .attribute = NULL,
        .is_unary = false
    });

    while (true) {
        Token *token = peek_token();

        if (token == NULL) {
            error_exit(INTERNAL_ERR);
        }

        int input_index = input_token_index(token, expect_operand);

        /*
         * Přijetí výrazu:
         *
         * $ E
         *
         * a současně konec výrazu na vstupu.
         */
        if (input_index == 13 &&
            stack->top == 1 &&
            stack->items[0].type == STACK_TERMINAL &&
            stack->items[0].token_type == TOKEN_EOF &&
            stack->items[1].type == STACK_NONTERMINAL &&
            stack->items[1].ast_node != NULL) {

            Expression *result = stack->items[1].ast_node;

            /* Výpis vytvořeného AST */
#ifdef DEBUG
            printf("\n========== AST ==========\n");
            print_ast(result, 0);
            printf("=========================\n\n");
#endif

            stack_free(stack);
            return result;
        }

        /*
         * Najdeme nejbližší terminál na zásobníku.
         * Neterminály E a značky STOP přeskakujeme.
         */
        StackItem *top_terminal = stack_top_terminal(stack);

        if (top_terminal == NULL) {
            error_exit(SYNTAX_ERR);
        }

        int stack_index = stack_item_index(*top_terminal);

        if (stack_index < 0 || stack_index >= 16 ||
            input_index < 0 || input_index >= 16) {
            error_exit(SYNTAX_ERR);
        }

        char relation = prec_table[stack_index][input_index];

        /* -------------------------------------------------
           SHIFT
           ------------------------------------------------- */

        if (relation == '<' || relation == '=') {

            /*
             * Při '<' vložíme hranici handle.
             * Při '=' ji nevkládáme (typicky závorky).
             */
            if (relation == '<') {
                stack_insert_stop(stack);
            }

            /*
             * Konec výrazu nikdy neposouváme na zásobník.
             */
            if (input_index == 13) {
                error_exit(SYNTAX_ERR);
            }

            token = next_token();

            bool unary = (input_index == 14 || input_index == 15);

            stack_push(stack, (StackItem) {
                .type = STACK_TERMINAL,
                .token_type = token->type,
                .ast_node = NULL,
                .attribute = token->attribute,
                .is_unary = unary
            });

            /*
             * Aktualizace očekávání dalšího tokenu.
             */
            if (input_index == 12 || input_index == 11) {
                expect_operand = false;
            } else {
                expect_operand = true;
            }

            continue;
        }
        if (relation == '>') {
            parse_reduce(stack);
            continue;
        }

        if (relation == 'E') {
            error_exit(SYNTAX_ERR);
        }

        error_exit(INTERNAL_ERR);
      }
}

static void parse_reduce(Stack *stack) {
    StackItem handle[4];
    int count = 0;
    bool found_stop = false;

    while (stack->top >= 0) {
        StackItem item = stack_pop(stack);

        if (item.type == STACK_STOP) {
            found_stop = true;
            break;
        }

        if (count >= 4) {
            error_exit(SYNTAX_ERR);
        }

        handle[count++] = item;
    }

    if (!found_stop || count == 0) {
        error_exit(SYNTAX_ERR);
    }

    for (int i = 0; i < count / 2; i++) {
        StackItem temp = handle[i];
        handle[i] = handle[count - 1 - i];
        handle[count - 1 - i] = temp;
    }

    /* E -> i */
    if (count == 1 &&
        handle[0].type == STACK_TERMINAL &&
        map_token_to_index(handle[0].token_type) == 12) {

        Expression *leaf = create_leaf_expression(handle[0]);
        push_nonterminal(stack, leaf);
        return;
    }

    /* E -> u+ E nebo E -> u- E */
    if (count == 2 &&
        handle[0].type == STACK_TERMINAL &&
        handle[0].is_unary &&
        handle[1].type == STACK_NONTERMINAL &&
        handle[1].ast_node != NULL) {

        Expression *node = create_unary_expression(
            handle[0].token_type,
            handle[1].ast_node
        );

        push_nonterminal(stack, node);
        return;
    }

    /* E -> ( E ) */
    if (count == 3 &&
        handle[0].type == STACK_TERMINAL &&
        handle[0].token_type == SYMBOL_OPENING_ROUND_BRACKET &&
        handle[1].type == STACK_NONTERMINAL &&
        handle[1].ast_node != NULL &&
        handle[2].type == STACK_TERMINAL &&
        handle[2].token_type == SYMBOL_CLOSING_ROUND_BRACKET) {

        /* Závorky pouze odstraníme, AST zůstává stejné. */
        push_nonterminal(stack, handle[1].ast_node);
        return;
    }

    /* E -> E op E */
    if (count == 3 &&
        handle[0].type == STACK_NONTERMINAL &&
        handle[0].ast_node != NULL &&
        handle[1].type == STACK_TERMINAL &&
        !handle[1].is_unary &&
        handle[2].type == STACK_NONTERMINAL &&
        handle[2].ast_node != NULL) {

        int operator_index = map_token_to_index(handle[1].token_type);

        if (operator_index < 0 || operator_index > 9) {
            error_exit(SYNTAX_ERR);
        }

        Expression *node = create_binary_expression(
            handle[1].token_type,
            handle[0].ast_node,
            handle[2].ast_node
        );

        push_nonterminal(stack, node);
        return;
    }

    error_exit(SYNTAX_ERR);
}


Expression *create_leaf_expression(StackItem item) {
    Expression *node = calloc(1, sizeof(Expression));

    if (node == NULL) {
        error_exit(INTERNAL_ERR);
    }

    switch (item.token_type) {
        case TOKEN_IDENTIFIER:
            node->kind = IdentifierExpression;
            break;

        case LITERAL_INT:
            node->kind = IntegerLiteral;
            break;

        case LITERAL_DOUBLE:
            node->kind = DoubleLiteral;
            break;

        case LITERAL_STRING:
            node->kind = StringLiteral;
            break;

        case KEYWORD_TRUE:
        case KEYWORD_FALSE:
        case LITERAL_BOOLEAN:
            node->kind = BoolLiteral;
            break;

        case KEYWORD_NULL:
            node->kind = UnitLiteral;
            break;

        default:
            free(node);
            error_exit(SYNTAX_ERR);
    }

    const char *text = item.attribute;

    if (text == NULL) {
        if (item.token_type == KEYWORD_TRUE) {
            text = "true";
        } else if (item.token_type == KEYWORD_FALSE) {
            text = "false";
        } else if (item.token_type == KEYWORD_NULL) {
            text = "null";
        }
    }

    node->data.text = copy_text(text);

    return node;
}


Expression *create_unary_expression(
    TokenType op,
    Expression *operand
) {
    if (op != SYMBOL_MINUS && op != SYMBOL_PLUS) {
        error_exit(SYNTAX_ERR);
    }

    Expression *node = calloc(1, sizeof(Expression));

    if (node == NULL) {
        error_exit(INTERNAL_ERR);
    }

    node->kind = (op == SYMBOL_MINUS) ? UnaryNeg : UnaryPos;

    node->data.unary = malloc(sizeof(UnaryExpression));

    if (node->data.unary == NULL) {
        free(node);
        error_exit(INTERNAL_ERR);
    }

    node->data.unary->operand = operand;

    return node;
}


Expression *create_binary_expression(
    TokenType op,
    Expression *left,
    Expression *right
) {
    Expression *node = calloc(1, sizeof(Expression));

    if (node == NULL) {
        error_exit(INTERNAL_ERR);
    }

    switch (op) {
        case SYMBOL_MULTIPLY:
            node->kind = BinaryMul;
            break;

        case SYMBOL_DIVIDE:
            node->kind = BinaryDiv;
            break;

        case SYMBOL_PLUS:
            node->kind = BinaryAdd;
            break;

        case SYMBOL_MINUS:
            node->kind = BinarySub;
            break;

        case SYMBOL_LESS:
            node->kind = OpLt;
            break;

        case SYMBOL_LESS_OR_EQUAL:
            node->kind = OpLte;
            break;

        case SYMBOL_GREATER:
            node->kind = OpGt;
            break;

        case SYMBOL_GREATER_OR_EQUAL:
            node->kind = OpGte;
            break;

        case SYMBOL_EQUALS:
            node->kind = OpEq;
            break;

        case SYMBOL_NOT_EQUALS:
            node->kind = OpNeq;
            break;

        default:
            free(node);
            error_exit(SYNTAX_ERR);
    }

    node->data.binary = malloc(sizeof(BinaryExpression));

    if (node->data.binary == NULL) {
        free(node);
        error_exit(INTERNAL_ERR);
    }

    node->data.binary->a = left;
    node->data.binary->b = right;

    return node;
}


Expression *parse_expression_maybe(void) {
    TokenType type = peek_token()->type;

    if (type == DEDENT ||
        type == TOKEN_EOF ||
        type == KEYWORD_ELSE) {
        return NULL;
    }

    return parse_expression();
}


void free_expression(Expression *node) {
    if (node == NULL) {
        return;
    }

    switch (node->kind) {
        // Binární operátory
        case BinaryMul:
        case BinaryDiv:
        case BinaryAdd:
        case BinarySub:
        case OpLt:
        case OpLte:
        case OpGt:
        case OpGte:
        case OpEq:
        case OpNeq:
            if (node->data.binary != NULL) {
                free_expression(node->data.binary->a);
                free_expression(node->data.binary->b);
                free(node->data.binary);
            }
            break;

        // Unární operátory
        case UnaryPos:
        case UnaryNeg:
            if (node->data.unary != NULL) {
                free_expression(node->data.unary->operand);
                free(node->data.unary);
            }
            break;

        // Listy / termy

        case IntegerLiteral:
        case DoubleLiteral:
        case StringLiteral:
        case BoolLiteral:
        case UnitLiteral:
        case IdentifierExpression:
            free(node->data.text);
            break;

            break;
    }

    free(node);
}


/*

*************************************************************************************

*/

void alloc_statement(Statement **stmt, void **inner, StatementKind kind) {
  *stmt = checked_malloc(sizeof(Statement));

  unsigned long inner_size = 0;
  switch (kind) {
  case ExpressionStmt:
    // allocated in `parse_expression`
    inner_size = 0;
    break;
  case DeclarationStmt:
    inner_size = sizeof(Declaration);
    break;
  case AssignmentStmt:
    inner_size = sizeof(Assignment);
    break;
  case ConditionalStmt:
    inner_size = sizeof(Conditional);
    break;
  case WhileStmt:
    inner_size = sizeof(While);
    break;
  case ReturnStmt:
    inner_size = sizeof(Return);
    break;
  }

  **stmt = (Statement){0};
  if (inner_size != 0) {
    *inner = checked_malloc(inner_size);
    (*stmt)->value.ptr = *inner;
  }

  (*stmt)->kind = kind;
}




void free_statements(Statement *data) {
  switch (data->kind) {
  case ExpressionStmt:
    free_expression(data->value.expression);
    break;
  case DeclarationStmt:
    free_expression(data->value.declaration->value);
    break;
  case AssignmentStmt:
    free_expression(data->value.assignment->value);
    break;
  case ConditionalStmt:
    free_expression(data->value.conditional->condition);
    free_statements(data->value.conditional->true_branch);
    free_statements(data->value.conditional->false_branch);
    break;
  case WhileStmt:
    free_expression(data->value.whileStmt->condition);
    free_statements(data->value.whileStmt->body);
    break;
  case ReturnStmt:
    free_expression(data->value.returnStmt->value);
    break;
  }

  free(data);
}

Statement *parse_statements();

Statement *parse_declaration() {
  Token *token = next_token();
  bool constant = false;
  if (token->type == KEYWORD_VAL) {
    constant = true;
  } else if (token->type != KEYWORD_VAR) {
    error_exit(ASSERTION_ERR);
  }

  // FIXME: tady mi nejak nesedi LL gramatika

  token = next_token();
  cmp_token_type(token, TOKEN_IDENTIFIER);
  char *id = token->attribute;
  ExpressionType type = parse_maybe_type();

  cmp_token_type(next_token(), SYMBOL_ASSIGN);

  Expression *val = parse_expression();

  Statement *stmt;
  Declaration *dec;
  alloc_statement(&stmt, (void **)&dec, DeclarationStmt);
  *dec = (Declaration){constant, id, type, val};

  return stmt;
}

Statement *parse_assignment() {
  Token *id_token = next_token();
  cmp_token_type(id_token, TOKEN_IDENTIFIER);
  char *id = id_token->attribute;

  cmp_token_type(next_token(), SYMBOL_ASSIGN);

  Expression *val = parse_expression();

  Statement *stmt;
  Assignment *assign;
  alloc_statement(&stmt, (void **)&assign, AssignmentStmt);
  *assign = (Assignment){id, val};

  return stmt;
}

Statement *parse_if() {
  cmp_token_type(next_token(), KEYWORD_IF);
  Expression *condition = parse_expression();
  cmp_token_type(next_token(), KEYWORD_THEN);
  Statement *true_body = parse_statements();
  cmp_token_type(next_token(), KEYWORD_ELSE);
  Statement *false_body = parse_statements();

  Statement *stmt;
  Conditional *ifStmt;
  alloc_statement(&stmt, (void **)&ifStmt, ConditionalStmt);
  *ifStmt = (Conditional){condition, true_body, false_body};

  return stmt;
}

Statement *parse_while() {
  cmp_token_type(next_token(), KEYWORD_WHILE);
  Expression *condition = parse_expression();
  cmp_token_type(next_token(), KEYWORD_DO);
  Statement *body = parse_statements();

  Statement *stmt;
  While *whileStmt;
  alloc_statement(&stmt, (void **)&whileStmt, WhileStmt);
  *whileStmt = (While){condition, body};

  return stmt;
}

Statement *parse_return() {
  cmp_token_type(next_token(), KEYWORD_RETURN);
  Expression *val = parse_expression_maybe();

  Statement *stmt;
  Return *retStmt;
  alloc_statement(&stmt, (void **)&retStmt, ReturnStmt);
  *retStmt = (Return){val};
  return stmt;
}

Statement *parse_expression_stmt() {
  Statement *stmt;
  alloc_statement(&stmt, NULL, ExpressionStmt);
  stmt->value.expression = parse_expression();

  return stmt;
}

Statement *parse_statement() {
  switch (peek_token()->type) {
  case KEYWORD_VAR:
  case KEYWORD_VAL:
    return parse_declaration();
  case TOKEN_IDENTIFIER:
    if (peek_nth_token(1) != NULL && peek_nth_token(1)->type == SYMBOL_ASSIGN) {
      return parse_assignment();
    } else {
      return parse_expression_stmt();
    }
  case KEYWORD_IF:
    return parse_if();
  case KEYWORD_WHILE:
    return parse_while();
  case KEYWORD_RETURN:
    return parse_return();
  default:
    return parse_expression_stmt();
  }

  // unreachable
  error_exit(INTERNAL_ERR);
}

Statement *parse_statements() {
  cmp_token_type(next_token(), INDENT);
  Statement *head = parse_statement();
  Statement *tail = head;

  while (peek_token()->type != DEDENT) {
    tail->next = parse_statement();
    tail = tail->next;
  }
  next_token(); // consume dedent

  return head;
}

void free_params(FnParam *data) {
  if (data == NULL) {
    return;
  }

  FnParam *next = data->next;
  free(data);
  free_params(next);
}

FnParam *parse_params() {
  Token *token = next_token();
  cmp_token_type(token, SYMBOL_OPENING_ROUND_BRACKET);

  token = next_token();
  if (token->type == SYMBOL_CLOSING_ROUND_BRACKET) {
    return NULL;
  }

  FnParam *dummy_head = checked_malloc(sizeof(FnParam));
  FnParam *tail = dummy_head;

  do {
    FnParam *param = checked_malloc(sizeof(FnParam));
    tail->next = param;
    tail = param;

    cmp_token_type(token, TOKEN_IDENTIFIER);
    param->id = token->attribute;

    token = next_token();
    cmp_token_type(token, SYMBOL_DOUBLE_DOTS);

    param->type = parse_type();
  } while ((token = next_token())->type == SYMBOL_COMMA &&
           (token = next_token()));

  cmp_token_type(token, SYMBOL_CLOSING_ROUND_BRACKET);

  FnParam *out = dummy_head->next;
  free(dummy_head);
  return out;
}

void free_fn_defs(FnDef *data) {
  if (data == NULL) {
    return;
  }

  FnDef *next = data->next;
  if (data->params != NULL) {
    free_params(data->params);
  }

  free_statements(data->body);
  free(data);
  free_fn_defs(next);
}

FnDef *parse_fn_def() {
  Token *token = next_token();
  bool is_main = false;
  if (token->type == TOKEN_MAIN) {
    is_main = true;
    token = next_token();
  }

  cmp_token_type(token, KEYWORD_DEF);
  token = next_token();
  cmp_token_type(token, TOKEN_IDENTIFIER);
  char *id = token->attribute;

  FnParam *params = parse_params();
  ExpressionType return_type = parse_maybe_type();

  token = next_token();
  cmp_token_type(token, SYMBOL_ASSIGN);

  Statement *body = NULL;
  if (peek_token()->type == INDENT) {
    body = parse_statements();
  } else {
    body = parse_expression_stmt();
  }

  FnDef *def = checked_malloc(sizeof(FnDef));
  *def = (FnDef){NULL, id, params, return_type, body};
  return def;
}

FnDef *parse_fn_defs() {
  FnDef *head = parse_fn_def();
  FnDef *tail = head;

  while (true) {
    Token *token = peek_token();
    if (token->type != KEYWORD_DEF && token->type != TOKEN_MAIN) {
      break;
    }
    tail->next = parse_fn_def();
    tail = tail->next;
  }

  return head;
}

Program parse_program(Token *tokens, uint32_t token_count) {
  set_tokens(tokens, token_count);

  cmp_token_type(next_token(), SYMBOL_IMPORT_IFJ26);

  FnDef *fns = parse_fn_defs();

  cmp_token_type(next_token(), TOKEN_EOF);

  return (Program){
      fns,
  };
}
