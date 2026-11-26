/*
 * IFJ Implementace překladače imperativního jazyka IFJ26
 * Varianta - vv-BVS
 *
 * Autoři:  xohnut01 - Martin Ohnút
 */

#include "error.h"
#include "expression.h"
#include "ir_generator.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

/* Helper function for creating and inserting an instruction. */
static void emit_instruction(IRProgram *ir, IROpcode opcode, IROperand result,
                             IROperand arg1, IROperand arg2) {
  IRInstruction instruction = {
      .opcode = opcode, .result = result, .arg1 = arg1, .arg2 = arg2};

  ir_emit(ir, instruction);
}

/* Convert an AST binary operator to an IR opcode. */
static void get_binary_opcode(ExpressionKind kind, IROpcode *opcode) {
  switch (kind) {
  case BinaryMul:
    *opcode = IR_MUL;
    return;

  case BinaryDiv:
    *opcode = IR_DIV;
    return;

  case BinaryAdd:
    *opcode = IR_ADD;
    return;

  case BinarySub:
    *opcode = IR_SUB;
    return;

  case OpLt:
    *opcode = IR_LT;
    return;

  case OpLte:
    *opcode = IR_LTE;
    return;

  case OpGt:
    *opcode = IR_GT;
    return;

  case OpGte:
    *opcode = IR_GTE;
    return;

  case OpEq:
    *opcode = IR_EQ;
    return;

  case OpNeq:
    *opcode = IR_NEQ;
    return;

  case LogicalAnd:
    *opcode = IR_AND;
    return;

  case LogicalOr:
    *opcode = IR_OR;
    return;

  default:
    error_exit(ASSERTION_ERR);
  }
}

/* Convert a text integer literal. */
static void parse_integer(const char *text, int64_t *out) {
  if (text == NULL || out == NULL) {
    error_exit(ASSERTION_ERR);
  }

  errno = 0;
  char *end = NULL;

  long long value = strtoll(text, &end, 10);

  if (errno != 0 || end == text || *end != '\0') {
    error_exit(ASSERTION_ERR);
  }

  *out = (int64_t)value;
}

/* Convert a text floating-point literal. */
static void parse_double(const char *text, double *out) {
  if (text == NULL || out == NULL) {
    error_exit(ASSERTION_ERR);
  }

  errno = 0;
  char *end = NULL;

  double value = strtod(text, &end);

  if (errno != 0 || end == text || *end != '\0') {
    error_exit(ASSERTION_ERR);
  }

  *out = value;
}

/* Generate a function call. */
static void generate_function_call(IRProgram *ir, FnCall *call,
                                   IROperand *out) {
  if (ir == NULL || call == NULL || out == NULL || call->fn == NULL) {
    error_exit(ASSERTION_ERR);
  }

  /* Evaluate all arguments */
  IROperand *arguments = NULL;
  uint32_t arg_count = 0;
  for (FnArg *arg = call->args; arg != NULL; arg = arg->next) {
    arg_count++;
  }

  if (arg_count > 0) {
    arguments = checked_calloc(arg_count, sizeof(IROperand));
  }

  arg_count = 0;
  for (FnArg *arg = call->args; arg != NULL; arg = arg->next) {
    ir_generate_expression(ir, arg->arg, &arguments[arg_count++]);
  }

  /* Passing arguments -> ARG _, value, index */
  for (uint32_t i = 0; i < arg_count; i++) {
    emit_instruction(ir, IR_ARG, ir_operand_none(), arguments[i],
                     ir_operand_int(i));
  }

  free(arguments);

  /* Create a temporary variable for the return value. */
  uint32_t temp_id = ir_new_temp(ir);

  IROperand result = ir_operand_temp(temp_id);

  /* CALL result, function, argument_count */
  emit_instruction(ir, IR_CALL, result, ir_operand_function(call->fn),
                   ir_operand_int(arg_count));

  *out = result;
}

/* Recursive expression generation. */
void ir_generate_expression(IRProgram *ir, Expression *expression,
                            IROperand *out) {
  if (ir == NULL || expression == NULL || out == NULL) {
    error_exit(ASSERTION_ERR);
  }

  IROperand left;
  IROperand right;
  IROperand result;

  switch (expression->kind) {

  /* Integer literal */
  case IntegerLiteral: {
    int64_t value;

    parse_integer(expression->data.text, &value);

    *out = ir_operand_int(value);
    return;
  }

  /* Double literal */
  case DoubleLiteral: {
    double value;

    parse_double(expression->data.text, &value);

    *out = ir_operand_float(value);
    return;
  }

  /* String literal */
  case StringLiteral:
    *out = ir_operand_string(expression->data.text);
    return;

  /* Boolean literal */
  case BoolLiteral:
    if (expression->data.text != NULL &&
        strcmp(expression->data.text, "true") == 0) {
      *out = ir_operand_bool(true);
      return;
    }

    if (expression->data.text != NULL &&
        strcmp(expression->data.text, "false") == 0) {
      *out = ir_operand_bool(false);
      return;
    }

    error_exit(ASSERTION_ERR);

  /* Unit literal */
  case UnitLiteral:
    *out = ir_operand_unit();
    return;

  /* Identifier */
  case IdentifierExpression:
    if (expression->data.text == NULL) {
      error_exit(ASSERTION_ERR);
    }

    *out = ir_operand_variable(expression->data.text);
    return;

  /* Unary expressions */
  case UnaryPos:
  case UnaryNeg:
  case UnaryNot: {
    if (expression->data.unary == NULL) {
      error_exit(ASSERTION_ERR);
    }

    ir_generate_expression(ir, expression->data.unary->operand, &left);

    /* Unary plus nemění hodnotu. */
    if (expression->kind == UnaryPos) {
      *out = left;
      return;
    }

    uint32_t temp_id = ir_new_temp(ir);

    result = ir_operand_temp(temp_id);

    IROpcode opcode = expression->kind == UnaryNeg ? IR_NEG : IR_NOT;

    emit_instruction(ir, opcode, result, left, ir_operand_none());

    *out = result;
    return;
  }

  /* Binary expressions */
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
  case LogicalAnd:
  case LogicalOr: {
    if (expression->data.binary == NULL) {
      error_exit(ASSERTION_ERR);
    }

    ir_generate_expression(ir, expression->data.binary->a, &left);

    ir_generate_expression(ir, expression->data.binary->b, &right);

    IROpcode opcode;

    get_binary_opcode(expression->kind, &opcode);

    uint32_t temp_id = ir_new_temp(ir);

    result = ir_operand_temp(temp_id);

    emit_instruction(ir, opcode, result, left, right);

    *out = result;
    return;
  }

  case FunctionCallExpression:
    generate_function_call(ir, expression->data.call, out);
    return;

  default:
    error_exit(ASSERTION_ERR);
  }
}

/* Generate a variable declaration. */
static void generate_declaration(IRProgram *ir, Declaration *declaration) {
  if (declaration == NULL || declaration->symbol == NULL) {
    error_exit(ASSERTION_ERR);
  }

  /* IR_DECLARE -> DECLARE dst, arg1, arg2 */
  emit_instruction(ir, IR_DECLARE, ir_operand_variable(declaration->symbol),
                   ir_operand_bool(declaration->constant),
                   ir_operand_int((int64_t)declaration->type));

  /* If the declaration has an initialization expression, generate it. */
  if (declaration->value != NULL) {
    IROperand value;

    ir_generate_expression(ir, declaration->value, &value);

    emit_instruction(ir, IR_MOVE, ir_operand_variable(declaration->symbol),
                     value, ir_operand_none());
  }
}

/* Generate an assignment. */
static void generate_assignment(IRProgram *ir, Assignment *assignment) {
  if (assignment == NULL || assignment->symbol == NULL) {
    error_exit(ASSERTION_ERR);
  }

  IROperand value;

  ir_generate_expression(ir, assignment->value, &value);

  emit_instruction(ir, IR_MOVE, ir_operand_variable(assignment->symbol), value,
                   ir_operand_none());
}

/* Generate a LABEL instruction. */
static void generate_label(IRProgram *ir, uint32_t label) {
  emit_instruction(ir, IR_LABEL, ir_operand_label(label), ir_operand_none(),
                   ir_operand_none());
}

/* Generate an unconditional jump. */
static void generate_jump(IRProgram *ir, uint32_t label) {
  emit_instruction(ir, IR_JUMP, ir_operand_label(label), ir_operand_none(),
                   ir_operand_none());
}

/* Generate a conditional jump. */
static void generate_jump_if(IRProgram *ir, IROperand condition,
                             uint32_t true_label, uint32_t false_label) {
  emit_instruction(ir, IR_JUMP_IF, condition, ir_operand_label(true_label),
                   ir_operand_label(false_label));
}

static void generate_conditional(IRProgram *ir, Conditional *conditional,
                                 bool *terminated) {
  if (ir == NULL || conditional == NULL || terminated == NULL) {
    error_exit(ASSERTION_ERR);
  }

  *terminated = false;

  IROperand condition;

  ir_generate_expression(ir, conditional->condition, &condition);

  uint32_t true_label = ir_new_label(ir);
  uint32_t false_label = ir_new_label(ir);
  uint32_t end_label = ir_new_label(ir);

  generate_jump_if(ir, condition, true_label, false_label);

  generate_label(ir, true_label);

  IROperand true_result;
  bool true_terminated = false;

  ir_generate_statements(ir, conditional->true_branch->statements, &true_result,
                         &true_terminated);

  if (!true_terminated) {
    generate_jump(ir, end_label);
  }

  generate_label(ir, false_label);

  IROperand false_result;
  bool false_terminated = false;

  if (conditional->false_branch != NULL) {
    ir_generate_statements(ir, conditional->false_branch->statements,
                           &false_result, &false_terminated);
  }

  *terminated = true_terminated && false_terminated;

  if (!*terminated) {
    generate_label(ir, end_label);
  }
}

static void generate_while(IRProgram *ir, While *while_stmt) {
  if (while_stmt == NULL || while_stmt->condition == NULL) {
    error_exit(ASSERTION_ERR);
  }

  uint32_t condition_label = ir_new_label(ir);
  uint32_t body_label = ir_new_label(ir);
  uint32_t end_label = ir_new_label(ir);

  /* Start of the loop. */
  generate_label(ir, condition_label);

  IROperand condition;

  ir_generate_expression(ir, while_stmt->condition, &condition);

  generate_jump_if(ir, condition, body_label, end_label);

  /* Body of the loop. */
  generate_label(ir, body_label);

  IROperand body_result;
  bool body_terminated = false;

  ir_generate_statements(ir, while_stmt->body->statements, &body_result,
                         &body_terminated);

  /* Return to condition check. */
  generate_jump(ir, condition_label);

  generate_label(ir, end_label);
}

static void generate_return(IRProgram *ir, Return *return_stmt) {
  if (return_stmt == NULL) {
    error_exit(ASSERTION_ERR);
  }

  IROperand value = ir_operand_none();

  /* Return can also be used without a return value. */
  if (return_stmt->value != NULL) {
    ir_generate_expression(ir, return_stmt->value, &value);
  }

  emit_instruction(ir, IR_RETURN, ir_operand_none(), value, ir_operand_none());
}

/* Generate a single statement. */
void ir_generate_statement(IRProgram *ir, Statement *statement, IROperand *out,
                           bool *terminated) {
  if (ir == NULL || statement == NULL || out == NULL || terminated == NULL) {
    error_exit(ASSERTION_ERR);
  }

  *out = ir_operand_unit();
  *terminated = false;

  switch (statement->kind) {
  case DeclarationStmt:
    generate_declaration(ir, statement->value.declaration);
    break;

  case AssignmentStmt:
    generate_assignment(ir, statement->value.assignment);
    break;

  case WhileStmt:
    generate_while(ir, statement->value.whileStmt);
    break;

  case ConditionalStmt:
    generate_conditional(ir, statement->value.conditional, terminated);
    break;

  case ReturnStmt:
    *terminated = true;
    generate_return(ir, statement->value.returnStmt);
    break;

  case ExpressionStmt:
    ir_generate_expression(ir, statement->value.expression, out);
    break;

  default:
    error_exit(ASSERTION_ERR);
  }
}

/* Generate the entire list of statements. */
void ir_generate_statements(IRProgram *ir, Statement *statements,
                            IROperand *out, bool *terminated) {
  if (ir == NULL || out == NULL || terminated == NULL) {
    error_exit(ASSERTION_ERR);
  }

  IROperand result = ir_operand_unit();
  *terminated = false;

  Statement *current = statements;

  while (current != NULL) {
    bool statement_terminated = false;

    ir_generate_statement(ir, current, &result, &statement_terminated);

    if (statement_terminated) {
      *terminated = true;
      break;
    }

    current = current->next;
  }

  *out = result;
}

/* Generate a function definition and body */
void ir_generate_function(IRProgram *ir, FnDef *function) {
  if (ir == NULL || function == NULL || function->id == NULL) {
    error_exit(ASSERTION_ERR);
  }

  emit_instruction(ir, IR_FUNCTION, ir_operand_function(function->id),
                   ir_operand_none(), ir_operand_none());

  FnParam *param = function->params;

  uint32_t param_index = 0;

  while (param != NULL) {
    emit_instruction(ir, IR_PARAM, ir_operand_variable(param->dec.symbol),
                     ir_operand_int(param_index), ir_operand_none());

    param_index++;
    param = param->next;
  }

  IROperand result = ir_operand_unit();
  bool terminated = false;

  ir_generate_statements(ir, function->body->statements, &result, &terminated);

  if (!terminated) {
    if (function->return_type == UnitExpr) {
      result = ir_operand_unit();
    }

    emit_instruction(ir, IR_RETURN, ir_operand_none(), result,
                     ir_operand_none());
  }

  emit_instruction(ir, IR_FUNCTION_END, ir_operand_none(), ir_operand_none(),
                   ir_operand_none());
}

/* Generate program */
void ir_generate_program(IRProgram *ir, Program *program) {
  if (ir == NULL || program == NULL) {
    error_exit(ASSERTION_ERR);
  }

  FnDef *function = program->functions;

  while (function != NULL) {
    ir_generate_function(ir, function);

    function = function->next;
  }
}
