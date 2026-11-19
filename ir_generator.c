#include "expression.h"
#include "ir_generator.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Helper function for creating and inserting an instruction. */
static bool emit_instruction(IRProgram *ir, IROpcode opcode, IROperand result,
                             IROperand arg1, IROperand arg2) {
  IRInstruction instruction = {
      .opcode = opcode, .result = result, .arg1 = arg1, .arg2 = arg2};

  return ir_emit(ir, instruction);
}

/* Convert an AST binary operator to an IR opcode. */
static bool get_binary_opcode(ExpressionKind kind, IROpcode *opcode) {
  switch (kind) {
  case BinaryMul:
    *opcode = IR_MUL;
    return true;

  case BinaryDiv:
    *opcode = IR_DIV;
    return true;

  case BinaryAdd:
    *opcode = IR_ADD;
    return true;

  case BinarySub:
    *opcode = IR_SUB;
    return true;

  case OpLt:
    *opcode = IR_LT;
    return true;

  case OpLte:
    *opcode = IR_LTE;
    return true;

  case OpGt:
    *opcode = IR_GT;
    return true;

  case OpGte:
    *opcode = IR_GTE;
    return true;

  case OpEq:
    *opcode = IR_EQ;
    return true;

  case OpNeq:
    *opcode = IR_NEQ;
    return true;

  default:
    return false;
  }
}

/* Convert a text integer literal. */
static bool parse_integer(const char *text, int64_t *out) {
  if (text == NULL || out == NULL) {
    return false;
  }

  errno = 0;
  char *end = NULL;

  long long value = strtoll(text, &end, 10);

  if (errno != 0 || end == text || *end != '\0') {
    return false;
  }

  *out = (int64_t)value;
  return true;
}

/* Convert a text floating-point literal. */
static bool parse_double(const char *text, double *out) {
  if (text == NULL || out == NULL) {
    return false;
  }

  errno = 0;
  char *end = NULL;

  double value = strtod(text, &end);

  if (errno != 0 || end == text || *end != '\0') {
    return false;
  }

  *out = value;
  return true;
}

/* Generate a function call. */
static bool generate_function_call(IRProgram *ir, FnCall *call,
                                   IROperand *out) {
  if (ir == NULL || call == NULL || out == NULL || call->fn == NULL) {
    return false;
  }

  /* Evaluate all arguments */
  IROperand *arguments = NULL;
  uint32_t arg_count = 0;
  for (FnArg *arg = call->args; arg != NULL; arg = arg->next) {
    arg_count++;
  }

  if (arg_count > 0) {
    arguments = calloc(arg_count, sizeof(IROperand));

    if (arguments == NULL) {
      return false;
    }
  }

  arg_count = 0;
  for (FnArg *arg = call->args; arg != NULL; arg = arg->next) {
    if (!ir_generate_expression(ir, arg->arg, &arguments[arg_count++])) {
      free(arguments);
      return false;
    }
  }

  /* Passing arguments -> ARG _, value, index */
  for (uint32_t i = 0; i < arg_count; i++) {
    if (!emit_instruction(ir, IR_ARG, ir_operand_none(), arguments[i],
                          ir_operand_int(i))) {
      free(arguments);
      return false;
    }
  }

  free(arguments);

  /* Create a temporary variable for the return value. */
  uint32_t temp_id = ir_new_temp(ir);

  if (temp_id == UINT32_MAX) {
    return false;
  }

  IROperand result = ir_operand_temp(temp_id);

  /* CALL result, function, argument_count */
  if (!emit_instruction(ir, IR_CALL, result, ir_operand_function(call->fn),
                        ir_operand_int(arg_count))) {
    return false;
  }

  *out = result;
  return true;
}

/* Recursive expression generation. */
bool ir_generate_expression(IRProgram *ir, Expression *expression,
                            IROperand *out) {
  if (ir == NULL || expression == NULL || out == NULL) {
    return false;
  }

  IROperand left;
  IROperand right;
  IROperand result;

  if (expression->kind == LogicalAnd || expression->kind == LogicalOr) {
    if (expression->data.binary == NULL) {
      return false;
    }

    if (!ir_generate_expression(ir, expression->data.binary->a, &left)) {
      return false;
    }

    uint32_t temp_id = ir_new_temp(ir);
    uint32_t right_label = ir_new_label(ir);
    uint32_t end_label = ir_new_label(ir);
    if (temp_id == UINT32_MAX || right_label == UINT32_MAX ||
        end_label == UINT32_MAX) {
      return false;
    }

    result = ir_operand_temp(temp_id);

    if (expression->kind == LogicalAnd) {
      if (!emit_instruction(ir, IR_MOVE, result, ir_operand_bool(false),
                            ir_operand_none())) {
        return false;
      }

      if (!emit_instruction(ir, IR_JUMP_IF, left, ir_operand_label(right_label),
                            ir_operand_label(end_label))) {
        return false;
      }
    } else {
      if (!emit_instruction(ir, IR_MOVE, result, ir_operand_bool(true),
                            ir_operand_none())) {
        return false;
      }

      if (!emit_instruction(ir, IR_JUMP_IF, left, ir_operand_label(end_label),
                            ir_operand_label(right_label))) {
        return false;
      }
    }

    if (!emit_instruction(ir, IR_LABEL, ir_operand_label(right_label),
                          ir_operand_none(), ir_operand_none())) {
      return false;
    }

    if (!ir_generate_expression(ir, expression->data.binary->b, &right)) {
      return false;
    }

    if (!emit_instruction(ir, IR_MOVE, result, right, ir_operand_none())) {
      return false;
    }

    if (!emit_instruction(ir, IR_LABEL, ir_operand_label(end_label),
                          ir_operand_none(), ir_operand_none())) {
      return false;
    }

    *out = result;
    return true;
  }

  switch (expression->kind) {

  /* Integer literal */
  case IntegerLiteral: {
    int64_t value;

    if (!parse_integer(expression->data.text, &value)) {
      return false;
    }

    *out = ir_operand_int(value);
    return true;
  }

  /* Double literal */
  case DoubleLiteral: {
    double value;

    if (!parse_double(expression->data.text, &value)) {
      return false;
    }

    *out = ir_operand_float(value);
    return true;
  }

  /* String literal */
  case StringLiteral:
    *out = ir_operand_string(expression->data.text);
    return true;

  /* Boolean literal */
  case BoolLiteral:
    if (strcmp(expression->data.text, "true") == 0) {
      *out = ir_operand_bool(true);
      return true;
    }

    if (strcmp(expression->data.text, "false") == 0) {
      *out = ir_operand_bool(false);
      return true;
    }

    return false;

  /* Unit literal */
  case UnitLiteral:
    *out = ir_operand_unit();
    return true;

  /* Identifier */
  case IdentifierExpression:
    if (expression->data.text == NULL) {
      return false;
    }

    *out = ir_operand_variable(expression->data.text);
    return true;

  /* Unary expressions */
  case UnaryPos:
  case UnaryNeg:
  case UnaryNot: {
    if (expression->data.unary == NULL) {
      return false;
    }

    if (!ir_generate_expression(ir, expression->data.unary->operand, &left)) {
      return false;
    }

    /* Unary plus nemění hodnotu. */
    if (expression->kind == UnaryPos) {
      *out = left;
      return true;
    }

    uint32_t temp_id = ir_new_temp(ir);
    if (temp_id == UINT32_MAX) {
      return false;
    }

    result = ir_operand_temp(temp_id);

    IROpcode opcode = expression->kind == UnaryNeg ? IR_NEG : IR_NOT;

    if (!emit_instruction(ir, opcode, result, left, ir_operand_none())) {
      return false;
    }

    *out = result;
    return true;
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
  case OpNeq: {
    if (expression->data.binary == NULL) {
      return false;
    }

    if (!ir_generate_expression(ir, expression->data.binary->a, &left)) {
      return false;
    }

    if (!ir_generate_expression(ir, expression->data.binary->b, &right)) {
      return false;
    }

    IROpcode opcode;

    if (!get_binary_opcode(expression->kind, &opcode)) {
      return false;
    }

    uint32_t temp_id = ir_new_temp(ir);
    if (temp_id == UINT32_MAX) {
      return false;
    }

    result = ir_operand_temp(temp_id);

    if (!emit_instruction(ir, opcode, result, left, right)) {
      return false;
    }

    *out = result;
    return true;
  }

  case FunctionCallExpression:
    return generate_function_call(ir, expression->data.call, out);

  default:
    return false;
  }
}

/* Generate a variable declaration. */
static bool generate_declaration(IRProgram *ir, Declaration *declaration) {
  if (declaration == NULL || declaration->symbol == NULL) {
    return false;
  }

  /* IR_DECLARE -> DECLARE dst, arg1, arg2 */
  if (!emit_instruction(ir, IR_DECLARE,
                        ir_operand_variable(declaration->symbol),
                        ir_operand_bool(declaration->constant),
                        ir_operand_int((int64_t)declaration->type))) {
    return false;
  }

  /* If the declaration has an initialization expression, generate it. */
  if (declaration->value != NULL) {
    IROperand value;

    if (!ir_generate_expression(ir, declaration->value, &value)) {
      return false;
    }

    return emit_instruction(ir, IR_MOVE,
                            ir_operand_variable(declaration->symbol), value,
                            ir_operand_none());
  }

  return true;
}

/* Generate an assignment. */
static bool generate_assignment(IRProgram *ir, Assignment *assignment) {
  if (assignment == NULL || assignment->symbol == NULL) {
    return false;
  }

  IROperand value;

  if (!ir_generate_expression(ir, assignment->value, &value)) {
    return false;
  }

  return emit_instruction(ir, IR_MOVE, ir_operand_variable(assignment->symbol),
                          value, ir_operand_none());
}

/* Generate a LABEL instruction. */
static bool generate_label(IRProgram *ir, uint32_t label) {
  return emit_instruction(ir, IR_LABEL, ir_operand_label(label),
                          ir_operand_none(), ir_operand_none());
}

/* Generate an unconditional jump. */
static bool generate_jump(IRProgram *ir, uint32_t label) {
  return emit_instruction(ir, IR_JUMP, ir_operand_label(label),
                          ir_operand_none(), ir_operand_none());
}

/* Generate a conditional jump. */
static bool generate_jump_if(IRProgram *ir, IROperand condition,
                             uint32_t true_label, uint32_t false_label) {
  return emit_instruction(ir, IR_JUMP_IF, condition,
                          ir_operand_label(true_label),
                          ir_operand_label(false_label));
}

static bool generate_conditional(IRProgram *ir, Conditional *conditional,
                                 bool *terminated) {
  if (ir == NULL || conditional == NULL || terminated == NULL) {
    return false;
  }

  *terminated = false;

  IROperand condition;

  if (!ir_generate_expression(ir, conditional->condition, &condition)) {
    return false;
  }

  uint32_t true_label = ir_new_label(ir);
  uint32_t false_label = ir_new_label(ir);
  uint32_t end_label = ir_new_label(ir);

  if (true_label == UINT32_MAX || false_label == UINT32_MAX ||
      end_label == UINT32_MAX) {
    return false;
  }

  if (!generate_jump_if(ir, condition, true_label, false_label)) {
    return false;
  }

  if (!generate_label(ir, true_label)) {
    return false;
  }

  IROperand true_result;
  bool true_terminated = false;

  if (!ir_generate_statements(ir, conditional->true_branch->statements,
                              &true_result, &true_terminated)) {
    return false;
  }

  if (!true_terminated && !generate_jump(ir, end_label)) {
    return false;
  }

  if (!generate_label(ir, false_label)) {
    return false;
  }

  IROperand false_result;
  bool false_terminated = false;

  if (conditional->false_branch != NULL &&
      !ir_generate_statements(ir, conditional->false_branch->statements,
                              &false_result, &false_terminated)) {
    return false;
  }

  *terminated = true_terminated && false_terminated;

  if (!*terminated && !generate_label(ir, end_label)) {
    return false;
  }

  return true;
}

static bool generate_while(IRProgram *ir, While *while_stmt) {
  if (while_stmt == NULL || while_stmt->condition == NULL) {
    return false;
  }

  uint32_t condition_label = ir_new_label(ir);
  uint32_t body_label = ir_new_label(ir);
  uint32_t end_label = ir_new_label(ir);

  if (condition_label == UINT32_MAX || body_label == UINT32_MAX ||
      end_label == UINT32_MAX) {
    return false;
  }

  /* Start of the loop. */
  if (!generate_label(ir, condition_label)) {
    return false;
  }

  IROperand condition;

  if (!ir_generate_expression(ir, while_stmt->condition, &condition)) {
    return false;
  }

  if (!generate_jump_if(ir, condition, body_label, end_label)) {
    return false;
  }

  /* Body of the loop. */
  if (!generate_label(ir, body_label)) {
    return false;
  }

  IROperand body_result;
  bool body_terminated = false;

  if (!ir_generate_statements(ir, while_stmt->body->statements, &body_result,
                              &body_terminated)) {
    return false;
  }

  /* Return to condition check. */
  if (!generate_jump(ir, condition_label)) {
    return false;
  }

  return generate_label(ir, end_label);
}

static bool generate_return(IRProgram *ir, Return *return_stmt) {
  if (return_stmt == NULL) {
    return false;
  }

  IROperand value = ir_operand_none();

  /* Return can also be used without a return value. */
  if (return_stmt->value != NULL) {
    if (!ir_generate_expression(ir, return_stmt->value, &value)) {
      return false;
    }
  }

  return emit_instruction(ir, IR_RETURN, ir_operand_none(), value,
                          ir_operand_none());
}

/* Generate a single statement. */
bool ir_generate_statement(IRProgram *ir, Statement *statement, IROperand *out,
                           bool *terminated) {
  if (ir == NULL || statement == NULL || out == NULL || terminated == NULL) {
    return false;
  }

  *out = ir_operand_unit();
  *terminated = false;

  switch (statement->kind) {
  case DeclarationStmt:
    return generate_declaration(ir, statement->value.declaration);

  case AssignmentStmt:
    return generate_assignment(ir, statement->value.assignment);

  case WhileStmt:
    return generate_while(ir, statement->value.whileStmt);

  case ConditionalStmt:
    return generate_conditional(ir, statement->value.conditional, terminated);

  case ReturnStmt:
    *terminated = true;
    return generate_return(ir, statement->value.returnStmt);

  case ExpressionStmt:
    return ir_generate_expression(ir, statement->value.expression, out);

  default:
    return false;
  }
}

/* Generate the entire list of statements. */
bool ir_generate_statements(IRProgram *ir, Statement *statements,
                            IROperand *out, bool *terminated) {
  if (ir == NULL || out == NULL || terminated == NULL) {
    return false;
  }

  IROperand result = ir_operand_unit();
  *terminated = false;

  Statement *current = statements;

  while (current != NULL) {
    bool statement_terminated = false;

    if (!ir_generate_statement(ir, current, &result, &statement_terminated)) {
      return false;
    }

    if (statement_terminated) {
      *terminated = true;
      break;
    }

    current = current->next;
  }

  *out = result;
  return true;
}

/* Generate a function definition and body */
bool ir_generate_function(IRProgram *ir, FnDef *function) {
  if (ir == NULL || function == NULL || function->id == NULL) {
    return false;
  }

  if (!emit_instruction(ir, IR_FUNCTION, ir_operand_function(function->id),
                        ir_operand_none(), ir_operand_none())) {
    return false;
  }

  FnParam *param = function->params;

  uint32_t param_index = 0;

  while (param != NULL) {
    if (!emit_instruction(ir, IR_PARAM, ir_operand_variable(param->dec.symbol),
                          ir_operand_int(param_index), ir_operand_none())) {
      return false;
    }

    param_index++;
    param = param->next;
  }

  IROperand result = ir_operand_unit();
  bool terminated = false;

  if (!ir_generate_statements(ir, function->body->statements, &result,
                              &terminated)) {
    return false;
  }

  if (!terminated) {
    if (function->return_type == UnitExpr) {
      result = ir_operand_unit();
    }

    if (!emit_instruction(ir, IR_RETURN, ir_operand_none(), result,
                          ir_operand_none())) {
      return false;
    }
  }

  if (!emit_instruction(ir, IR_FUNCTION_END, ir_operand_none(),
                        ir_operand_none(), ir_operand_none())) {
    return false;
  }

  return true;
}

/* Generate program */
bool ir_generate_program(IRProgram *ir, Program *program) {
  if (ir == NULL || program == NULL) {
    return false;
  }

  FnDef *function = program->functions;

  while (function != NULL) {
    if (!ir_generate_function(ir, function)) {
      return false;
    }

    function = function->next;
  }

  return true;
}
