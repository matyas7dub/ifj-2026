#include "expression.h"
#include "error.h"
#include "parser.h"
#include "scanner.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STACK_CAPACITY 20

typedef enum {
  PREC_PLUS = 0,
  PREC_MINUS = 1,
  PREC_MULTIPLY = 2,
  PREC_DIVIDE = 3,
  PREC_LESS = 4,
  PREC_LESS_EQUAL = 5,
  PREC_GREATER = 6,
  PREC_GREATER_EQUAL = 7,
  PREC_EQUALS = 8,
  PREC_NOT_EQUALS = 9,

  PREC_OPEN_BRACKET = 10,
  PREC_CLOSE_BRACKET = 11,
  PREC_OPERAND = 12, // 'i' (identifikátory, literály)
  PREC_EOF = 13,     // '$'

  PREC_UNARY_PLUS = 14,  // 'u+'
  PREC_UNARY_MINUS = 15, // 'u-'

  PREC_AND = 16,
  PREC_OR = 17,
  PREC_NOT = 18,

  PREC_TABLE_SIZE = 19
} PrecIndex;

/* Precedence table with priorites */
// clang-format off
char prec_table[PREC_TABLE_SIZE][PREC_TABLE_SIZE] = {
    /* +  */ {'>', '>', '<', '<', '>', '>', '>', '>', '>', '>', '<', '>', '<', '>', '<', '<', '>', '>', '<'},
    /* -  */ {'>', '>', '<', '<', '>', '>', '>', '>', '>', '>', '<', '>', '<', '>', '<', '<', '>', '>', '<'},
    /* *  */ {'>', '>', '>', '>', '>', '>', '>', '>', '>', '>', '<', '>', '<', '>', '<', '<', '>', '>', '<'},
    /* /  */ {'>', '>', '>', '>', '>', '>', '>', '>', '>', '>', '<', '>', '<', '>', '<', '<', '>', '>', '<'},

    /* <  */ {'<', '<', '<', '<', 'E', 'E', 'E', 'E', 'E', 'E', '<', '>', '<', '>', '<', '<', '>', '>', '<'},
    /* <= */ {'<', '<', '<', '<', 'E', 'E', 'E', 'E', 'E', 'E', '<', '>', '<', '>', '<', '<', '>', '>', '<'},
    /* >  */ {'<', '<', '<', '<', 'E', 'E', 'E', 'E', 'E', 'E', '<', '>', '<', '>', '<', '<', '>', '>', '<'},
    /* >= */ {'<', '<', '<', '<', 'E', 'E', 'E', 'E', 'E', 'E', '<', '>', '<', '>', '<', '<', '>', '>', '<'},
    /* == */ {'<', '<', '<', '<', 'E', 'E', 'E', 'E', 'E', 'E', '<', '>', '<', '>', '<', '<', '>', '>', '<'},
    /* != */ {'<', '<', '<', '<', 'E', 'E', 'E', 'E', 'E', 'E', '<', '>', '<', '>', '<', '<', '>', '>', '<'},

    /* (  */ {'<', '<', '<', '<', '<', '<', '<', '<', '<', '<', '<', '=', '<', 'E', '<', '<', '<', '<', '<'},
    /* )  */ {'>', '>', '>', '>', '>', '>', '>', '>', '>', '>', 'E', '>', 'E', '>', '>', '>', '>', '>', 'E'},
    /* i  */ {'>', '>', '>', '>', '>', '>', '>', '>', '>', '>', 'E', '>', 'E', '>', '>', '>', '>', '>', 'E'},
    /* $  */ {'<', '<', '<', '<', '<', '<', '<', '<', '<', '<', '<', 'E', '<', 'E', '<', '<', '<', '<', '<'},

    /* u+ */ {'>', '>', '>', '>', '>', '>', '>', '>', '>', '>', '<', '>', '<', '>', '<', '<', '>', '>', '<'},
    /* u- */ {'>', '>', '>', '>', '>', '>', '>', '>', '>', '>', '<', '>', '<', '>', '<', '<', '>', '>', '<'},

    /* && */ {'<', '<', '<', '<', '<', '<', '<', '<', '<', '<', '<', '>', '<', '>', '<', '<', '>', '<', '<'},
    /* || */ {'<', '<', '<', '<', '<', '<', '<', '<', '<', '<', '<', '>', '<', '>', '<', '<', '<', '>', '<'},
    /* !  */ {'>', '>', '>', '>', '>', '>', '>', '>', '>', '>', '<', '>', '<', '>', '<', '<', '>', '>', '<'}
};
// clang-format on

/* Converts token type to precedence table index */
int map_token_to_index(TokenType type) {
  switch (type) {
  case SYMBOL_PLUS:
    return PREC_PLUS;
  case SYMBOL_MINUS:
    return PREC_MINUS;
  case SYMBOL_MULTIPLY:
    return PREC_MULTIPLY;
  case SYMBOL_DIVIDE:
    return PREC_DIVIDE;

  case SYMBOL_LESS:
    return PREC_LESS;
  case SYMBOL_LESS_OR_EQUAL:
    return PREC_LESS_EQUAL;
  case SYMBOL_GREATER:
    return PREC_GREATER;
  case SYMBOL_GREATER_OR_EQUAL:
    return PREC_GREATER_EQUAL;
  case SYMBOL_EQUALS:
    return PREC_EQUALS;
  case SYMBOL_NOT_EQUALS:
    return PREC_NOT_EQUALS;

  case SYMBOL_OPENING_ROUND_BRACKET:
    return PREC_OPEN_BRACKET;
  case SYMBOL_CLOSING_ROUND_BRACKET:
    return PREC_CLOSE_BRACKET;

  case TOKEN_IDENTIFIER:
  case LITERAL_INT:
  case LITERAL_DOUBLE:
  case LITERAL_STRING:
  case LITERAL_BOOLEAN:
  case KEYWORD_TRUE:
  case KEYWORD_FALSE:
  case KEYWORD_NULL:
    return PREC_OPERAND;

  case TOKEN_EOF:
    return PREC_EOF;

  case SYMBOL_AND:
    return PREC_AND;
  case SYMBOL_OR:
    return PREC_OR;
  case SYMBOL_NOT:
    return PREC_NOT;

  default:
    return -1;
  }
}

/* Converts an expression type to a string, used for debugging */
const char *expression_kind_to_string(ExpressionKind kind) {
  switch (kind) {
  case IntegerLiteral:
    return "IntegerLiteral";
  case DoubleLiteral:
    return "DoubleLiteral";
  case StringLiteral:
    return "StringLiteral";
  case BoolLiteral:
    return "BoolLiteral";
  case UnitLiteral:
    return "UnitLiteral";
  case IdentifierExpression:
    return "IdentifierExpression";
  case FunctionCallExpression:
    return "FunctionCallExpression";

  case UnaryPos:
    return "UnaryPos (+)";
  case UnaryNeg:
    return "UnaryNeg (-)";

  case BinaryMul:
    return "BinaryMul (*)";
  case BinaryDiv:
    return "BinaryDiv (/)";
  case BinaryAdd:
    return "BinaryAdd (+)";
  case BinarySub:
    return "BinarySub (-)";

  case OpLt:
    return "OpLt (<)";
  case OpLte:
    return "OpLte (<=)";
  case OpGt:
    return "OpGt (>)";
  case OpGte:
    return "OpGte (>=)";
  case OpEq:
    return "OpEq (==)";
  case OpNeq:
    return "OpNeq (!=)";

  case UnaryNot:
    return "UnaryNot (!)";
  case LogicalAnd:
    return "LogicalAnd (&&)";
  case LogicalOr:
    return "LogicalOr (||)";

  default:
    return "UNKNOWN_EXPRESSION_KIND";
  }
}

/* Recursive function for printing the AST, used for debugging */
void debug_print_ast(Expression *node, int depth) {
  if (node == NULL) {
    for (int i = 0; i < depth; i++)
      fprintf(stderr, "  ");
    fprintf(stderr, "[NULL]\n");
    return;
  }

  for (int i = 0; i < depth; i++) {
    fprintf(stderr, "  ");
  }

  fprintf(stderr, "KIND: %s\n", expression_kind_to_string(node->kind));

  switch (node->kind) {
  case UnaryPos:
  case UnaryNeg:
  case UnaryNot:

    if (node->data.unary) {
      for (int i = 0; i < depth + 1; i++)
        fprintf(stderr, "  ");
      fprintf(stderr, "└── operand:\n");
      debug_print_ast(node->data.unary->operand, depth + 2);
    }
    break;

  case LogicalAnd:
  case LogicalOr:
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
    if (node->data.binary) {
      for (int i = 0; i < depth + 1; i++)
        fprintf(stderr, "  ");
      fprintf(stderr, "├── left (a):\n");
      debug_print_ast(node->data.binary->a, depth + 2);

      for (int i = 0; i < depth + 1; i++)
        fprintf(stderr, "  ");
      fprintf(stderr, "└── right (b):\n");
      debug_print_ast(node->data.binary->b, depth + 2);
    }
    break;

  case IntegerLiteral:
  case DoubleLiteral:
  case StringLiteral:
  case BoolLiteral:
  case UnitLiteral:
  case IdentifierExpression:
    for (int i = 0; i < depth + 1; i++)
      fprintf(stderr, "  ");

    fprintf(stderr, "Value: %s\n",
            node->data.text != NULL ? node->data.text : "(null)");
    break;

  case FunctionCallExpression:
    if (node->data.call != NULL) {
      for (int i = 0; i < depth + 1; i++)
        fprintf(stderr, "  ");

      fprintf(stderr, "Function: %s\n",
              node->data.call->fn != NULL ? node->data.call->fn : "(null)");

      for (uint32_t i = 0; i < node->data.call->arg_count; i++) {
        for (int j = 0; j < depth + 1; j++)
          fprintf(stderr, "  ");

        fprintf(stderr, "Argument %u:\n", i + 1);
        debug_print_ast(node->data.call->args[i], depth + 2);
      }
    }
    break;

  default:
    break;
  }
}

/* Creates a copy of the string */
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

static Expression *parse_function_call(void);

/* Returns the current token index in the precedence table */
static int input_token_index(Token *token, bool expect_operand) {

  if (token->type == DEDENT) {
    return PREC_EOF;
  }

  int index = map_token_to_index(token->type);

  if (expect_operand && token->type == SYMBOL_PLUS) {
    return PREC_UNARY_PLUS;
  }

  if (expect_operand && token->type == SYMBOL_MINUS) {
    return PREC_UNARY_MINUS;
  }

  if (expect_operand && token->type == SYMBOL_NOT) {
    return PREC_NOT;
  }
  if (index == -1) {
    return -1;
  }

  return index;
}

/* Returns precendence table index of stack item */
int stack_item_index(StackItem item) {
  if (item.type != STACK_TERMINAL) {
    return -1;
  }

  if (item.is_unary) {
    if (item.token_type == SYMBOL_PLUS)
      return PREC_UNARY_PLUS;
    if (item.token_type == SYMBOL_MINUS)
      return PREC_UNARY_MINUS;
    if (item.token_type == SYMBOL_NOT)
      return PREC_NOT;
    return -1;
  }

  return map_token_to_index(item.token_type);
}

/* Pushes a non-terminal onto the stack */
static void push_nonterminal(Stack *stack, Expression *ast) {
  stack_push(stack, (StackItem){.type = STACK_NONTERMINAL,
                                .token_type = TOKEN_EOF,
                                .ast_node = ast,
                                .attribute = NULL,
                                .is_unary = false});
}

/* Performs a stack reduction and pushes a non-terminal*/
static void parse_reduce(Stack *stack) {

  StackItem handle[4];
  int count = 0;
  bool found_stop = false;

  /* Gradually popping elements from the stack until encountering the stop
   * marker (STACK_STOP) */
  while (stack->top >= 0) {
    StackItem item = stack_pop(stack);

    /* Stop found */
    if (item.type == STACK_STOP) {
      found_stop = true;
      break;
    }

    /* Too long handle -> syntax error */
    if (count >= 4) {
      error_exit(SYNTAX_ERR);
    }

    handle[count++] = item;
  }

  /* Stop not found -> syntax error */
  if (!found_stop || count == 0) {
    fprintf(stderr, "REDUCE ERROR: found_stop=%d, count=%d, top=%d\n",
            found_stop, count, stack->top);

    for (int i = 0; i <= stack->top; i++) {
      fprintf(stderr, "stack[%d].type=%d\n", i, stack->items[i].type);
    }

    error_exit(SYNTAX_ERR);
  }

  /* Reversing the extracted elements (popping from the stack stores them
   * backwards in handle) */
  for (int i = 0; i < count / 2; i++) {
    StackItem temp = handle[i];
    handle[i] = handle[count - 1 - i];
    handle[count - 1 - i] = temp;
  }

  /* E -> i */
  if (count == 1 && handle[0].type == STACK_TERMINAL &&
      map_token_to_index(handle[0].token_type) == 12) {

    Expression *leaf = handle[0].ast_node != NULL
                           ? handle[0].ast_node
                           : create_leaf_expression(handle[0]);
    push_nonterminal(stack, leaf);
    return;
  }

  /* E -> u+ E nebo E -> u- E */
  if (count == 2 && handle[0].type == STACK_TERMINAL && handle[0].is_unary &&
      handle[1].type == STACK_NONTERMINAL && handle[1].ast_node != NULL) {

    Expression *node =
        create_unary_expression(handle[0].token_type, handle[1].ast_node);

    push_nonterminal(stack, node);
    return;
  }

  /* E -> ( E ) */
  if (count == 3 && handle[0].type == STACK_TERMINAL &&
      handle[0].token_type == SYMBOL_OPENING_ROUND_BRACKET &&
      handle[1].type == STACK_NONTERMINAL && handle[1].ast_node != NULL &&
      handle[2].type == STACK_TERMINAL &&
      handle[2].token_type == SYMBOL_CLOSING_ROUND_BRACKET) {

    /* Závorky pouze odstraníme, AST zůstává stejné. */
    push_nonterminal(stack, handle[1].ast_node);
    return;
  }

  /* E -> E op E */
  if (count == 3 && handle[0].type == STACK_NONTERMINAL &&
      handle[0].ast_node != NULL && handle[1].type == STACK_TERMINAL &&
      !handle[1].is_unary && handle[2].type == STACK_NONTERMINAL &&
      handle[2].ast_node != NULL) {

    int operator_index = map_token_to_index(handle[1].token_type);

    if (operator_index < 0 || operator_index > PREC_OR) {
      error_exit(SYNTAX_ERR);
    }

    /* Creates a binary AST node with left and right operands */
    Expression *node = create_binary_expression(
        handle[1].token_type, handle[0].ast_node, handle[2].ast_node);

    push_nonterminal(stack, node);
    return;
  }

  error_exit(SYNTAX_ERR);
}

static Expression *parse_function_call(void) {
  Token *name = next_token();

  if (name == NULL || name->type != TOKEN_IDENTIFIER) {
    error_exit(SYNTAX_ERR);
  }

  Expression *node = calloc(1, sizeof(Expression));
  FnCall *call = calloc(1, sizeof(FnCall));

  if (node == NULL || call == NULL) {
    free(node);
    free(call);
    error_exit(INTERNAL_ERR);
  }

  node->kind = FunctionCallExpression;
  node->data.call = call;
  call->fn = copy_text(name->attribute);

  Token *token = next_token();

  if (token == NULL || token->type != SYMBOL_OPENING_ROUND_BRACKET) {
    error_exit(SYNTAX_ERR);
  }

  token = peek_token();

  /* Volání bez argumentů: foo() */
  if (token != NULL && token->type == SYMBOL_CLOSING_ROUND_BRACKET) {
    next_token();
    return node;
  }

  while (true) {
    Expression *arg = parse_expression();

    Expression **new_args =
        realloc(call->args, sizeof(Expression *) * (call->arg_count + 1));

    if (new_args == NULL) {
      error_exit(INTERNAL_ERR);
    }

    call->args = new_args;
    call->args[call->arg_count++] = arg;

    token = peek_token();

    if (token == NULL) {
      error_exit(SYNTAX_ERR);
    }

    if (token->type == SYMBOL_CLOSING_ROUND_BRACKET) {
      next_token();
      break;
    }

    if (token->type != SYMBOL_COMMA) {
      error_exit(SYNTAX_ERR);
    }

    next_token();

    /* Za čárkou musí následovat další argument. */
    token = peek_token();

    if (token == NULL || token->type == SYMBOL_CLOSING_ROUND_BRACKET) {
      error_exit(SYNTAX_ERR);
    }
  }

  return node;
}

/* Analyzes the expression using precedence parsing */
/* Analyzes the expression using precedence parsing */
Expression *parse_expression(void) {

  /* Initializes the stack for precedence analysis */
  Stack *stack = stack_init(STACK_CAPACITY);

  if (stack == NULL) {
    error_exit(INTERNAL_ERR);
  }

  bool expect_operand = true;
  uint32_t line = 0;
  bool previous_was_unary = false;

  /* Pushes the EOF sentinel onto the bottom of the stack as the initial symbol
   */
  stack_push(stack, (StackItem){.type = STACK_TERMINAL,
                                .token_type = TOKEN_EOF,
                                .ast_node = NULL,
                                .attribute = NULL,
                                .is_unary = false});

  while (true) {
    Token *token = peek_token();

    if (token == NULL) {
      stack_free(stack);
      error_exit(INTERNAL_ERR);
    }

    /* Line check */
    if (line == 0) {
      line = token->line;
    }

    if (token->line != line) {
      StackItem *top_terminal = stack_top_terminal(stack);

      if (top_terminal == NULL) {
        stack_free(stack);
        error_exit(SYNTAX_ERR);
      }

      int stack_index = stack_item_index(*top_terminal);

      if (stack_index < 0 || stack_index >= PREC_TABLE_SIZE) {
        stack_free(stack);
        error_exit(SYNTAX_ERR);
      }

      char relation = prec_table[stack_index][PREC_EOF];

      if (relation == '>') {
        parse_reduce(stack);
        continue;
      }

      if (stack->top == 1 && stack->items[0].type == STACK_TERMINAL &&
          stack->items[0].token_type == TOKEN_EOF &&
          stack->items[1].type == STACK_NONTERMINAL &&
          stack->items[1].ast_node != NULL) {

        Expression *result = stack->items[1].ast_node;
        stack_free(stack);
        return result;
      }

      stack_free(stack);
      error_at(SYNTAX_ERR, token->line, token->column, "%s",
               "Incomplete expression\n");
    }

    int input_index = input_token_index(token, expect_operand);

    if (input_index == PREC_OPERAND && token->type == TOKEN_IDENTIFIER &&
        peek_nth_token(1) != NULL &&
        peek_nth_token(1)->type == SYMBOL_OPENING_ROUND_BRACKET) {

      Expression *call = parse_function_call();

      stack_insert_stop(stack);

      stack_push(stack, (StackItem){.type = STACK_TERMINAL,
                                    .token_type = TOKEN_IDENTIFIER,
                                    .ast_node = call,
                                    .attribute = NULL,
                                    .is_unary = false});

      expect_operand = false;
      previous_was_unary = false;
      continue;
    }

    bool is_comma = token->type == SYMBOL_COMMA;
    bool is_closing_bracket = token->type == SYMBOL_CLOSING_ROUND_BRACKET;

    bool is_expression_end =
        input_index == PREC_EOF || token->type == KEYWORD_THEN ||
        token->type == KEYWORD_DO || token->type == SYMBOL_SEMICOLON;

    if (is_expression_end || is_comma ||
        (is_closing_bracket && stack->top == 1 &&
         stack->items[1].type == STACK_NONTERMINAL)) {

      if (stack->top == 1 && stack->items[0].type == STACK_TERMINAL &&
          stack->items[0].token_type == TOKEN_EOF &&
          stack->items[1].type == STACK_NONTERMINAL &&
          stack->items[1].ast_node != NULL) {

        Expression *result = stack->items[1].ast_node;
        stack_free(stack);
        return result;
      }

      StackItem *top_terminal = stack_top_terminal(stack);

      if (top_terminal == NULL) {
        stack_free(stack);
        error_exit(SYNTAX_ERR);
      }

      int stack_index = stack_item_index(*top_terminal);

      if (stack_index < 0 || stack_index >= PREC_TABLE_SIZE) {
        stack_free(stack);
        error_exit(SYNTAX_ERR);
      }

      char relation = prec_table[stack_index][PREC_EOF];

      if (relation == '>') {
        parse_reduce(stack);
        continue;
      }

      stack_free(stack);
      error_at(SYNTAX_ERR, token->line, token->column, "%s",
               "Incomplete expression\n");
    }

    if (input_index < 0 || input_index >= PREC_TABLE_SIZE) {
      stack_free(stack);
      error_at(SYNTAX_ERR, token->line, token->column, "%s",
               "Unexpected token in expression\n");
    }

    /* Finds the topmost terminal on the stack (ignoring non-terminals) */
    StackItem *top_terminal = stack_top_terminal(stack);

    if (top_terminal == NULL) {
      stack_free(stack);
      error_exit(SYNTAX_ERR);
    }

    int stack_index = stack_item_index(*top_terminal);

    if (stack_index < 0 || stack_index >= PREC_TABLE_SIZE) {
      stack_free(stack);
      error_exit(SYNTAX_ERR);
    }

    /* Determines the relation between the top of the stack and the input
     * token from the table */
    char relation = prec_table[stack_index][input_index];

    if (relation == '<' || relation == '=') {
      if (relation == '<') {
        stack_insert_stop(stack);
      }

      token = next_token();

      if (token == NULL) {
        stack_free(stack);
        error_exit(INTERNAL_ERR);
      }

      bool unary = (input_index == PREC_UNARY_PLUS ||
                    input_index == PREC_UNARY_MINUS || input_index == PREC_NOT);

      if (unary && previous_was_unary) {
        stack_free(stack);
        error_at(SYNTAX_ERR, token->line, token->column, "%s",
                 "Multiple unary operators cannot be consecutive\n");
      }

      previous_was_unary = unary;

      /* Push new terminal onto the stack. */
      stack_push(stack, (StackItem){.type = STACK_TERMINAL,
                                    .token_type = token->type,
                                    .ast_node = NULL,
                                    .attribute = token->attribute,
                                    .is_unary = unary});

      /*
       * Updates the context to track whether
       * an operand or an operator is expected.
       */
      if (input_index == PREC_OPERAND || input_index == PREC_CLOSE_BRACKET) {
        expect_operand = false;
      } else {
        expect_operand = true;
      }

      continue;
    }

    /* If relation is '>', reduction happens. */
    if (relation == '>') {
      parse_reduce(stack);
      continue;
    }

    /* Error relation. */
    if (relation == 'E') {
      stack_free(stack);
      error_at(SYNTAX_ERR, token->line, token->column,
               "Undefined %s relation for %iX%i\n",
               stringify_token(token->type), stack_index, input_index);
    }

    stack_free(stack);
    error_exit(INTERNAL_ERR);
  }
}

/* Creates leaf expression (literals) */
Expression *create_leaf_expression(StackItem item) {
  Expression *node = calloc(1, sizeof(Expression));

  if (node == NULL) {
    error_exit(INTERNAL_ERR);
  }

  /* Assign literal type */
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

/* Creates an expression with a unary operator */
Expression *create_unary_expression(TokenType op, Expression *operand) {
  if (op != SYMBOL_MINUS && op != SYMBOL_PLUS && op != SYMBOL_NOT) {
    error_exit(SYNTAX_ERR);
  }

  Expression *node = calloc(1, sizeof(Expression));

  if (node == NULL) {
    error_exit(INTERNAL_ERR);
  }

  /* Assign operator */
  node->kind = (op == SYMBOL_MINUS)  ? UnaryNeg
               : (op == SYMBOL_PLUS) ? UnaryPos
                                     : UnaryNot;

  node->data.unary = malloc(sizeof(UnaryExpression));

  if (node->data.unary == NULL) {
    free(node);
    error_exit(INTERNAL_ERR);
  }

  node->data.unary->operand = operand;

  return node;
}

/* Creates an expression with a binary operator */
Expression *create_binary_expression(TokenType op, Expression *left,
                                     Expression *right) {
  Expression *node = calloc(1, sizeof(Expression));

  if (node == NULL) {
    error_exit(INTERNAL_ERR);
  }

  /* Assign operator */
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

  case SYMBOL_AND:
    node->kind = LogicalAnd;
    break;

  case SYMBOL_OR:
    node->kind = LogicalOr;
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

/* Parses the expression, which may be empty */
Expression *parse_expression_maybe(void) {
  TokenType type = peek_token()->type;

  if (type == DEDENT || type == TOKEN_EOF || type == KEYWORD_ELSE) {
    return NULL;
  }

  return parse_expression();
}

/* Recursively Deallocates expression memory */
void free_expression(Expression *node) {
  if (node == NULL) {
    return;
  }

  switch (node->kind) {
    /* Binary expressions */

  case LogicalAnd:
  case LogicalOr:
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

  /* Unary expressions */
  case UnaryPos:
  case UnaryNeg:
  case UnaryNot:

    if (node->data.unary != NULL) {
      free_expression(node->data.unary->operand);
      free(node->data.unary);
    }
    break;

    /* Literals */
  case IntegerLiteral:
  case DoubleLiteral:
  case StringLiteral:
  case BoolLiteral:
  case UnitLiteral:
  case IdentifierExpression:
    free(node->data.text);
    break;

  case FunctionCallExpression:
    if (node->data.call != NULL) {
      for (uint32_t i = 0; i < node->data.call->arg_count; i++) {
        free_expression(node->data.call->args[i]);
      }
      free(node->data.call->args);
      free(node->data.call->fn);
      free(node->data.call);
    }
    break;
  }

  free(node);
}
