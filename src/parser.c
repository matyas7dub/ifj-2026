/*
 * IFJ Implementace překladače imperativního jazyka IFJ26
 * Varianta - vv-BVS
 *
 * Autoři:  xsedmim00 - Matyáš Sedmidubský
 *          xohnut01 - Martin Ohnút
 */

#include "error.h"
#include "expression.h"
#include "parser.h"
#include "scanner.h"
#include <stdlib.h>

static Token *token_ptr;
static uint32_t tokens_count;
static uint32_t tokens_remaining;

enum ELineCmp { Equal, Greater, GreaterEqual, Any };
static enum ELineCmp line_cmp = Any;
static uint32_t anchored_line = 0;

void set_tokens(Token *tokens, uint32_t count) {
  token_ptr = tokens;
  tokens_count = count;
  tokens_remaining = count;
}

void assert_line(Token *token) {
  switch (line_cmp) {
  case Equal:
    if (token->line != anchored_line) {
      // I don't think it can be anything else
      error_line(SYNTAX_ERR, anchored_line, "Unexpected newline on line %i\n",
                 anchored_line);
    }
    break;
  case Greater:
    if (token->line <= anchored_line) {
      error_at(SYNTAX_ERR, token->line, token->column,
               "Expected newline, got %s\n", stringify_token(token->type));
    }
    __attribute__((fallthrough));
  case GreaterEqual:
    anchored_line = token->line;
    line_cmp = Equal;
    break;
  case Any:
    anchored_line = token->line;
    break;
  }
}

Token *next_token() {
  if (tokens_remaining == 0) {
    fprintf(stderr, "Unexpectedly ran out of tokens\n");
#ifdef DEBUG
    token_ptr--;
    fprintf(stderr, "Last token was %s (%i:%i)\n",
            stringify_token(token_ptr->type), token_ptr->line,
            token_ptr->column);
#endif
    error_exit(SYNTAX_ERR);
  }

  if (token_ptr->type != DEDENT) {
    assert_line(token_ptr);
  }

  tokens_remaining--;
  return token_ptr++;
}

bool token_breaks_line(Token *token) {
  switch (line_cmp) {
  case Greater:
  case GreaterEqual:
    // a later line is expected or already allowed
    return false;

  case Equal:
  case Any:
    return token->line != anchored_line;
  }

  return false;
}

void unget_token() {
  token_ptr--;
  tokens_remaining++;

  if (tokens_remaining > tokens_count) {
    fprintf(stderr, "Tried to unget a nonexistent token\n");
    error_exit(SYNTAX_ERR);
  }

  anchored_line = token_ptr->line;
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

void assert_token_type(Token *token, TokenType expected) {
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
  case KEYWORD_BOOLEAN:
    return BooleanExpr;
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

void free_statement_block(StatementBlock *data);

void free_statements(Statement *data) {
  if (data == NULL) {
    return;
  }

  Statement *next = data->next;

  switch (data->kind) {
  case ExpressionStmt:
    free_expression(data->value.expression);
    break;
  case DeclarationStmt:
    free(data->value.declaration->symbol);
    free_expression(data->value.declaration->value);
    free(data->value.declaration);
    break;
  case AssignmentStmt:
    free(data->value.assignment->symbol);
    free_expression(data->value.assignment->value);
    free(data->value.assignment);
    break;
  case ConditionalStmt:
    free_expression(data->value.conditional->condition);
    free_statement_block(data->value.conditional->true_branch);
    if (data->value.conditional->false_branch != NULL) {
      free_statement_block(data->value.conditional->false_branch);
    }
    free(data->value.conditional);
    break;
  case WhileStmt:
    free_expression(data->value.whileStmt->condition);
    free_statement_block(data->value.whileStmt->body);
    free(data->value.whileStmt);
    break;
  case ReturnStmt:
    free_expression(data->value.returnStmt->value);
    free(data->value.returnStmt);
    break;
  }

  free(data);
  free_statements(next);
}

void free_statement_block(StatementBlock *data) {
  if (data == NULL) {
    return;
  }

  free_statements(data->statements);
  free(data);
}

StatementBlock *parse_statement_block();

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
  assert_token_type(token, TOKEN_IDENTIFIER);
  char *id = checked_strdup(token->attribute);
  ExpressionType type = parse_maybe_type();

  assert_token_type(next_token(), SYMBOL_ASSIGN);

  Expression *val = parse_expression();

  Statement *stmt;
  Declaration *dec;
  alloc_statement(&stmt, (void **)&dec, DeclarationStmt);
  *dec = (Declaration){constant, id, type, val};

  return stmt;
}

Statement *parse_assignment() {
  Token *id_token = next_token();
  assert_token_type(id_token, TOKEN_IDENTIFIER);
  char *id = checked_strdup(id_token->attribute);

  assert_token_type(next_token(), SYMBOL_ASSIGN);

  Expression *val = parse_expression();

  Statement *stmt;
  Assignment *assign;
  alloc_statement(&stmt, (void **)&assign, AssignmentStmt);
  *assign = (Assignment){id, val};

  return stmt;
}

Statement *parse_if() {
  assert_token_type(next_token(), KEYWORD_IF);
  Expression *condition = parse_expression();
  assert_token_type(next_token(), KEYWORD_THEN);
  line_cmp = Greater;
  StatementBlock *true_body = parse_statement_block();
  StatementBlock *false_body = NULL;
  if (peek_token()->type == KEYWORD_ELSE) {
    next_token();
    if (peek_token()->type == KEYWORD_IF) {
      StatementBlock *block = checked_malloc(sizeof(StatementBlock));
      block->scope_id = 0;
      block->eval_type = UnknownExpr;
      block->statements = parse_if();
      false_body = block;
    } else {
      false_body = parse_statement_block();
    }
  }

  Statement *stmt;
  Conditional *ifStmt;
  alloc_statement(&stmt, (void **)&ifStmt, ConditionalStmt);
  *ifStmt = (Conditional){condition, true_body, false_body};

  return stmt;
}

Statement *parse_while() {
  assert_token_type(next_token(), KEYWORD_WHILE);
  Expression *condition = parse_expression();
  assert_token_type(next_token(), KEYWORD_DO);
  line_cmp = Greater;
  StatementBlock *body = parse_statement_block();

  Statement *stmt;
  While *whileStmt;
  alloc_statement(&stmt, (void **)&whileStmt, WhileStmt);
  *whileStmt = (While){condition, body};

  return stmt;
}

Statement *parse_return() {
  assert_token_type(next_token(), KEYWORD_RETURN);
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
  Token *token = peek_token();
  Statement *stmt;
  switch (token->type) {
  case KEYWORD_VAR:
  case KEYWORD_VAL:
    stmt = parse_declaration();
    break;
  case TOKEN_IDENTIFIER:
    if (peek_nth_token(1) != NULL && peek_nth_token(1)->type == SYMBOL_ASSIGN) {
      stmt = parse_assignment();
    } else {
      stmt = parse_expression_stmt();
    }
    break;
  case KEYWORD_IF:
    stmt = parse_if();
    break;
  case KEYWORD_WHILE:
    stmt = parse_while();
    break;
  case KEYWORD_RETURN:
    stmt = parse_return();
    break;
  default:
    stmt = parse_expression_stmt();
    break;
  }

  stmt->line = token->line;
  return stmt;
}

StatementBlock *parse_statement_block() {
  assert_token_type(next_token(), INDENT);

  Statement dummy;
  Statement *tail = &dummy;

  line_cmp = Equal;
  do {
    tail->next = parse_statement();
    tail = tail->next;

    if (peek_token()->type == SYMBOL_SEMICOLON) {
      next_token();
      line_cmp = GreaterEqual;
    } else {
      line_cmp = Greater;
    }
  } while (peek_token()->type != DEDENT);
  line_cmp = Any;
  next_token(); // consume dedent

  StatementBlock *block = checked_malloc(sizeof(StatementBlock));
  block->scope_id = 0;
  block->eval_type = UnknownExpr;
  block->statements = dummy.next;

  return block;
}

void free_params(FnParam *data) {
  if (data == NULL) {
    return;
  }

  FnParam *next = data->next;
  free(data->dec.symbol);
  free(data);
  free_params(next);
}

FnParam *parse_params() {
  Token *token = next_token();
  assert_token_type(token, SYMBOL_OPENING_ROUND_BRACKET);

  token = next_token();
  if (token->type == SYMBOL_CLOSING_ROUND_BRACKET) {
    return NULL;
  }

  bool multiline_params = false;
  if (token->type == INDENT) {
    multiline_params = true;
    token = next_token();
  }

  FnParam *dummy_head = checked_malloc(sizeof(FnParam));
  FnParam *tail = dummy_head;

  do {
    if (multiline_params && token->type == DEDENT) {
      break;
    }
    FnParam *param = checked_malloc(sizeof(FnParam));
    param->dec.constant = true;
    param->dec.value = NULL;
    tail->next = param;
    tail = param;
    tail->next = NULL;

    assert_token_type(token, TOKEN_IDENTIFIER);
    param->dec.symbol = checked_strdup(token->attribute);

    token = next_token();
    assert_token_type(token, SYMBOL_DOUBLE_DOTS);

    param->dec.type = parse_type();
  } while ((token = next_token())->type == SYMBOL_COMMA &&
           (token = next_token()));

  if (multiline_params) {
    assert_token_type(token, DEDENT);
    token = next_token();
  }
  assert_token_type(token, SYMBOL_CLOSING_ROUND_BRACKET);

  FnParam *out = dummy_head->next;
  free(dummy_head);
  return out;
}

void free_fn_defs(FnDef *data) {
  if (data == NULL) {
    return;
  }

  FnDef *next = data->next;
  free(data->id);
  if (data->params != NULL) {
    free_params(data->params);
  }

  free_statement_block(data->body);
  free(data);
  free_fn_defs(next);
}

FnDef *parse_fn_def() {
  Token *token = next_token();
  line_cmp = Any;
  uint8_t attrs = 0;
  if (token->type == TOKEN_MAIN) {
    attrs |= FN_ATTR_MAIN;
    token = next_token();
  }

  assert_token_type(token, KEYWORD_DEF);
  token = next_token();
  assert_token_type(token, TOKEN_IDENTIFIER);
  char *id = checked_strdup(token->attribute);

  FnParam *params = parse_params();
  ExpressionType return_type = parse_maybe_type();

  token = next_token();
  assert_token_type(token, SYMBOL_ASSIGN);

  FnDef *def = checked_malloc(sizeof(FnDef));
  def->next = NULL;
  def->id = id;
  def->params = params;
  def->return_type = return_type;
  def->attributes = attrs;

  if (peek_token()->type == INDENT) {
    def->body = parse_statement_block();
  } else {
    StatementBlock *block = checked_malloc(sizeof(StatementBlock));
    block->scope_id = 0;
    block->eval_type = UnknownExpr;
    block->statements = parse_expression_stmt();
    def->body = block;
  }

  return def;
}

FnDef *parse_fn_defs() {
  FnDef dummy;
  FnDef *tail = &dummy;

  Token *token;
  do {
    line_cmp = Greater; // always starts on a newline
    tail->next = parse_fn_def();
    tail = tail->next;
    token = peek_token();
  } while (token->type == KEYWORD_DEF || token->type == TOKEN_MAIN);

  return dummy.next;
}

void free_program(Program *data) {
  free_fn_defs(data->functions);
  free(data);
}

Program *parse_program(Token *tokens, uint32_t token_count) {
  set_tokens(tokens, token_count);

  assert_token_type(next_token(), SYMBOL_IMPORT_IFJ26);

  FnDef *fns = parse_fn_defs();

  assert_token_type(next_token(), TOKEN_EOF);

  Program *program = checked_malloc(sizeof(Program));
  program->functions = fns;

  return program;
}

// Vložit do parser.c nebo vhodného souboru s debug funkcemi

void debug_print_program(Program *program);
void debug_print_statements(Statement *stmt, int depth);

static void print_indent(int depth) {
  for (int i = 0; i < depth; i++) {
    fprintf(stderr, "  ");
  }
}

const char *statement_kind_str(StatementKind kind) {
  switch (kind) {
  case ExpressionStmt:
    return "ExpressionStmt";
  case DeclarationStmt:
    return "DeclarationStmt";
  case AssignmentStmt:
    return "AssignmentStmt";
  case ConditionalStmt:
    return "ConditionalStmt";
  case WhileStmt:
    return "WhileStmt";
  case ReturnStmt:
    return "ReturnStmt";
  }
  return "Unknown";
}

const char *expr_type_str(ExpressionType t) {
  switch (t) {
  case IntExpr:
    return "Int";
  case DoubleExpr:
    return "Double";
  case StringExpr:
    return "String";
  case UnitExpr:
    return "Unit";
  case BooleanExpr:
    return "Boolean";
  case UnknownExpr:
    return "Inferred/Unknown";
  }
  return "Unknown";
}

void debug_print_statements(Statement *stmt, int depth) {
  while (stmt != NULL) {
    print_indent(depth);
    fprintf(stderr, "├── Statement [%s]\n", statement_kind_str(stmt->kind));

    switch (stmt->kind) {
    case ExpressionStmt:
      if (stmt->value.expression) {
        debug_print_ast(stmt->value.expression, depth + 2);
      }
      break;
    case DeclarationStmt: {
      Declaration *d = stmt->value.declaration;
      print_indent(depth + 1);
      fprintf(stderr, "│   ├── Var/Val: %s (Type: %s, Const: %s)\n",
              d->symbol ? d->symbol : "?", expr_type_str(d->type),
              d->constant ? "true" : "false");
      if (d->value) {
        print_indent(depth + 1);
        fprintf(stderr, "│   └── Value:\n");
        debug_print_ast(d->value, depth + 3);
      }
      break;
    }
    case AssignmentStmt: {
      Assignment *a = stmt->value.assignment;
      print_indent(depth + 1);
      fprintf(stderr, "│   ├── Target: %s\n", a->symbol ? a->symbol : "?");
      if (a->value) {
        print_indent(depth + 1);
        fprintf(stderr, "│   └── Assigned Expression:\n");
        debug_print_ast(a->value, depth + 3);
      }
      break;
    }
    case ConditionalStmt: {
      Conditional *c = stmt->value.conditional;
      print_indent(depth + 1);
      fprintf(stderr, "│   ├── IF Condition:\n");
      if (c->condition)
        debug_print_ast(c->condition, depth + 3);
      print_indent(depth + 1);
      fprintf(stderr, "│   ├── THEN Branch:\n");
      debug_print_statements(c->true_branch->statements, depth + 3);
      print_indent(depth + 1);
      fprintf(stderr, "│   └── ELSE Branch:\n");
      debug_print_statements(c->false_branch->statements, depth + 3);
      break;
    }
    case WhileStmt: {
      While *w = stmt->value.whileStmt;
      print_indent(depth + 1);
      fprintf(stderr, "│   ├── WHILE Condition:\n");
      if (w->condition)
        debug_print_ast(w->condition, depth + 3);
      print_indent(depth + 1);
      fprintf(stderr, "│   └── WHILE Body:\n");
      debug_print_statements(w->body->statements, depth + 3);
      break;
    }
    case ReturnStmt: {
      Return *r = stmt->value.returnStmt;
      if (r && r->value) {
        print_indent(depth + 1);
        fprintf(stderr, "│   └── Return Value:\n");
        debug_print_ast(r->value, depth + 3);
      }
      break;
    }
    }
    stmt = stmt->next;
  }
}

void debug_print_program(Program *program) {
  if (!program) {
    fprintf(stderr, "Program is NULL\n");
    return;
  }

  fprintf(stderr, "\n========== ABSTRACT SYNTAX TREE (PROGRAM) ==========\n");
  FnDef *fn = program->functions;
  while (fn != NULL) {
    fprintf(stderr, "Function: %s (Returns: %s)\n", fn->id ? fn->id : "?",
            expr_type_str(fn->return_type));

    // Parametry
    FnParam *p = fn->params;
    if (p) {
      fprintf(stderr, "  Parameters:\n");
      while (p) {
        fprintf(stderr, "    - %s : %s\n", p->dec.symbol ? p->dec.symbol : "?",
                expr_type_str(p->dec.type));
        p = p->next;
      }
    }

    // Tělo funkce
    fprintf(stderr, "  Body:\n");
    if (fn->body) {
      debug_print_statements(fn->body->statements, 2);
    } else {
      fprintf(stderr, "    (empty)\n");
    }

    fprintf(stderr, "----------------------------------------------------\n");
    fn = fn->next;
  }
  fprintf(stderr, "====================================================\n\n");
}

char *stringify_type(ExpressionType type) {
  switch (type) {
  case IntExpr:
    return "integer";
  case DoubleExpr:
    return "double";
  case StringExpr:
    return "string";
  case UnitExpr:
    return "unit";
  case BooleanExpr:
    return "boolean";
  case UnknownExpr:
    return "unknown";
  }

  return stringify_type(UnknownExpr);
}
