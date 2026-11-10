
#include "ir.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define IR_INITIAL_CAPACITY 16

// Copies string
static char *ir_strdup(const char *str) {
  if (str == NULL) {
    return NULL;
  }

  size_t length = strlen(str) + 1;
  char *copy = malloc(length);

  if (copy == NULL) {
    return NULL;
  }

  memcpy(copy, str, length);
  return copy;
}

// Frees operand
static void ir_operand_free(IROperand *operand) {
  if (operand == NULL) {
    return;
  }

  switch (operand->kind) {
  case IR_OPERAND_VARIABLE:
  case IR_OPERAND_FUNCTION:
    free(operand->value.name);
    break;

  case IR_OPERAND_STRING:
    free(operand->value.string_value);
    break;

  default:
    break;
  }

  operand->kind = IR_OPERAND_NONE;
}

// Copies operand
static bool ir_operand_copy(IROperand *dest, const IROperand *src) {
  if (dest == NULL || src == NULL) {
    return false;
  }

  *dest = *src;

  switch (src->kind) {
  case IR_OPERAND_VARIABLE:
  case IR_OPERAND_FUNCTION:
    dest->value.name = ir_strdup(src->value.name);

    if (src->value.name != NULL && dest->value.name == NULL) {
      return false;
    }
    break;

  case IR_OPERAND_STRING:
    dest->value.string_value = ir_strdup(src->value.string_value);

    if (src->value.string_value != NULL && dest->value.string_value == NULL) {
      return false;
    }
    break;

  default:
    break;
  }

  return true;
}

// Reallocs IR size
static bool ir_realloc(IRProgram *program) {
  if (program == NULL) {
    return false;
  }

  uint32_t new_capacity =
      program->capacity == 0 ? IR_INITIAL_CAPACITY : program->capacity * 2;

  if (new_capacity < program->capacity ||
      (size_t)new_capacity > SIZE_MAX / sizeof(IRInstruction)) {
    return false;
  }

  IRInstruction *new_instructions = realloc(
      program->instructions, (size_t)new_capacity * sizeof(IRInstruction));

  if (new_instructions == NULL) {
    return false;
  }

  program->instructions = new_instructions;
  program->capacity = new_capacity;

  return true;
}

// Creates IR of the program
IRProgram *ir_create(void) {
  IRProgram *program = calloc(1, sizeof(IRProgram));

  if (program == NULL) {
    return NULL;
  }

  program->capacity = IR_INITIAL_CAPACITY;
  program->instructions =
      malloc((size_t)program->capacity * sizeof(IRInstruction));

  if (program->instructions == NULL) {
    free(program);
    return NULL;
  }

  program->count = 0;
  program->next_temp = 1;
  program->next_label = 1;

  return program;
}

// Frees memory
void ir_free(IRProgram *program) {
  if (program == NULL) {
    return;
  }

  for (uint32_t i = 0; i < program->count; i++) {
    IRInstruction *instruction = &program->instructions[i];

    ir_operand_free(&instruction->result);
    ir_operand_free(&instruction->arg1);
    ir_operand_free(&instruction->arg2);
  }

  free(program->instructions);
  free(program);
}

// Generate ids for labels and variables
uint32_t ir_new_temp(IRProgram *program) {
  if (program == NULL || program->next_temp == UINT32_MAX) {
    return UINT32_MAX;
  }

  return program->next_temp++;
}

uint32_t ir_new_label(IRProgram *program) {
  if (program == NULL || program->next_label == UINT32_MAX) {
    return UINT32_MAX;
  }

  return program->next_label++;
}

// Create operands
IROperand ir_operand_none(void) { return (IROperand){.kind = IR_OPERAND_NONE}; }

IROperand ir_operand_temp(uint32_t id) {
  return (IROperand){.kind = IR_OPERAND_TEMP, .value.temp_id = id};
}

IROperand ir_operand_variable(const char *name) {
  return (IROperand){.kind = IR_OPERAND_VARIABLE, .value.name = (char *)name};
}

IROperand ir_operand_int(int64_t value) {
  return (IROperand){.kind = IR_OPERAND_INT, .value.int_value = value};
}

IROperand ir_operand_float(double value) {
  return (IROperand){.kind = IR_OPERAND_FLOAT, .value.float_value = value};
}

IROperand ir_operand_string(const char *value) {
  return (IROperand){.kind = IR_OPERAND_STRING,
                     .value.string_value = (char *)value};
}

IROperand ir_operand_bool(bool value) {
  return (IROperand){.kind = IR_OPERAND_BOOL, .value.bool_value = value};
}

IROperand ir_operand_nil(void) { return (IROperand){.kind = IR_OPERAND_NIL}; }

IROperand ir_operand_label(uint32_t id) {
  return (IROperand){.kind = IR_OPERAND_LABEL, .value.label_id = id};
}

IROperand ir_operand_function(const char *name) {
  return (IROperand){.kind = IR_OPERAND_FUNCTION, .value.name = (char *)name};
}

IROperand ir_operand_unit(void) { return (IROperand){.kind = IR_OPERAND_UNIT}; }

// Add instructions
bool ir_emit(IRProgram *program, IRInstruction instruction) {
  if (program == NULL) {
    return false;
  }

  if (program->count >= program->capacity) {
    if (!ir_realloc(program)) {
      return false;
    }
  }

  IRInstruction copy = {.opcode = instruction.opcode,
                        .result = ir_operand_none(),
                        .arg1 = ir_operand_none(),
                        .arg2 = ir_operand_none()};

  if (!ir_operand_copy(&copy.result, &instruction.result)) {
    goto error;
  }

  if (!ir_operand_copy(&copy.arg1, &instruction.arg1)) {
    goto error;
  }

  if (!ir_operand_copy(&copy.arg2, &instruction.arg2)) {
    goto error;
  }

  program->instructions[program->count++] = copy;

  return true;

error:
  ir_operand_free(&copy.result);
  ir_operand_free(&copy.arg1);
  ir_operand_free(&copy.arg2);

  return false;
}

// Opcode to string
const char *ir_opcode_to_string(IROpcode opcode) {
  switch (opcode) {
  case IR_NOP:
    return "NOP";
  case IR_MOVE:
    return "MOVE";

  case IR_ADD:
    return "ADD";
  case IR_SUB:
    return "SUB";
  case IR_MUL:
    return "MUL";
  case IR_DIV:
    return "DIV";

  case IR_LT:
    return "LT";
  case IR_LTE:
    return "LTE";
  case IR_GT:
    return "GT";
  case IR_GTE:
    return "GTE";
  case IR_EQ:
    return "EQ";
  case IR_NEQ:
    return "NEQ";

  case IR_AND:
    return "AND";
  case IR_OR:
    return "OR";
  case IR_NOT:
    return "NOT";
  case IR_NEG:
    return "NEG";

  case IR_LABEL:
    return "LABEL";
  case IR_JUMP:
    return "JUMP";
  case IR_JUMP_IF:
    return "JUMP_IF";

  case IR_DECLARE:
    return "DECLARE";

  case IR_CALL:
    return "CALL";
  case IR_RETURN:
    return "RETURN";
  case IR_FUNCTION:
    return "FUNCTION";
  case IR_FUNCTION_END:
    return "FUNCTION_END";
  case IR_PARAM:
    return "PARAM";
  case IR_ARG:
    return "ARG";

  default:
    return "UNKNOWN";
  }
}

// Prints operand
static void ir_print_operand(const IROperand *operand) {
  if (operand == NULL) {
    printf("_");
    return;
  }

  switch (operand->kind) {
  case IR_OPERAND_NONE:
    printf("_");
    break;

  case IR_OPERAND_TEMP:
    printf("t%" PRIu32, operand->value.temp_id);
    break;

  case IR_OPERAND_VARIABLE:
    printf("%s", operand->value.name != NULL ? operand->value.name : "(null)");
    break;

  case IR_OPERAND_INT:
    printf("%" PRId64, operand->value.int_value);
    break;

  case IR_OPERAND_FLOAT:
    printf("%g", operand->value.float_value);
    break;

  case IR_OPERAND_STRING: {
    const char *str = operand->value.string_value;

    printf("\"");

    if (str != NULL) {
      while (*str != '\0') {
        switch (*str) {
        case '\n':
          printf("\\n");
          break;
        case '\t':
          printf("\\t");
          break;
        case '\r':
          printf("\\r");
          break;
        case '\"':
          printf("\\\"");
          break;
        case '\\':
          printf("\\\\");
          break;
        default:
          putchar(*str);
          break;
        }

        str++;
      }
    } else {
      printf("(null)");
    }

    printf("\"");
    break;
  }

  case IR_OPERAND_BOOL:
    printf("%s", operand->value.bool_value ? "true" : "false");
    break;

  case IR_OPERAND_NIL:
    printf("nil");
    break;

  case IR_OPERAND_UNIT:
    printf("()");
    break;

  case IR_OPERAND_LABEL:
    printf("L%" PRIu32, operand->value.label_id);
    break;

  case IR_OPERAND_FUNCTION:
    printf("%s", operand->value.name != NULL ? operand->value.name : "(null)");
    break;

  default:
    printf("UNKNOWN");
    break;
  }
}

/* Print IR */
void ir_print(const IRProgram *program) {
  if (program == NULL) {
    return;
  }

  printf("===== IR PROGRAM =====\n");

  for (uint32_t i = 0; i < program->count; i++) {
    const IRInstruction *instruction = &program->instructions[i];

    printf("%" PRIu32 ": ", i);

    printf("%s ", ir_opcode_to_string(instruction->opcode));

    ir_print_operand(&instruction->result);
    printf(", ");

    ir_print_operand(&instruction->arg1);
    printf(", ");

    ir_print_operand(&instruction->arg2);
    printf("\n");
  }

  printf("======================\n");
}
