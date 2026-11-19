/*
- Projekt: IFJ26
- Autor: xlapkam00
 */

#include "codegen.h"
#include "error.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Translating a normal string into IFJcode26 format, the output must be at
// least 8 bytes long.
static void translate_string_operand(const char *str, size_t size,
                                     char *output) {
  size_t i = 0;
  char *prefix = "string@";
  while (prefix[i] != '\0' && i < size - 1) {
    output[i] = prefix[i];
    i++;
  }
  output[i] = '\0';

  if (str == NULL) {
    return;
  }

  while (*str != '\0' && i < size - 4) {
    unsigned char a = *str;
    if (a <= 32 || a == 35 || a == 92) {
      int written = snprintf(output + i, size - i, "\\%03d", a);
      if (written > 0) {
        i += written;
      }
    } else {
      output[i] = a;
      i++;
      output[i] = '\0';
    }
    str++;
  }
}

// Translating an IROperand into IFJcode26 format
static void translate_operand(const IROperand *operand, size_t size,
                              char *output) {
  switch (operand->kind) {
  case IR_OPERAND_NONE:
    snprintf(output, size, "_");
    break;
  case IR_OPERAND_TEMP:
    snprintf(output, size, "LF@%%t%u", operand->value.temp_id);
    break;
  case IR_OPERAND_VARIABLE: {
    const char *var_name = operand->value.name;
    if (var_name == NULL) {
      var_name = "unnamed";
    }
    snprintf(output, size, "LF@%s", var_name);
    break;
  }
  case IR_OPERAND_INT:
    snprintf(output, size, "int@%" PRId64, operand->value.int_value);
    break;
  case IR_OPERAND_FLOAT:
    snprintf(output, size, "float@%g", operand->value.float_value);
    break;
  case IR_OPERAND_STRING:
    translate_string_operand(operand->value.string_value, size, output);
    break;
  case IR_OPERAND_BOOL: {
    const char *bool_str = "false";
    if (operand->value.bool_value == true) {
      bool_str = "true";
    }
    snprintf(output, size, "bool@%s", bool_str);
    break;
  }
  case IR_OPERAND_UNIT:
    snprintf(output, size, "nil@nil");
    break;
  case IR_OPERAND_LABEL:
    snprintf(output, size, "$L%u", operand->value.label_id);
    break;
  case IR_OPERAND_FUNCTION: {
    const char *func_name = operand->value.name;
    if (func_name == NULL) {
      func_name = "";
    }
    snprintf(output, size, "%s", func_name);
    break;
  }
  default:
    snprintf(output, size, "nil@nil");
    break;
  }
}

// Translating an IRInstruction into IFJcode26 format, the output is written to
// the provided FILE stream.
static void translate_instruction(const IRInstruction *instruction,
                                  const IRInstruction *prev_instruction,
                                  FILE *output) {
  char res[256], arg1[256], arg2[256];

  translate_operand(&instruction->result, sizeof(res), res);
  translate_operand(&instruction->arg1, sizeof(arg1), arg1);
  translate_operand(&instruction->arg2, sizeof(arg2), arg2);

  switch (instruction->opcode) {
  case IR_NOP:
    break;
  case IR_MOVE:
    fprintf(output, "MOVE %s %s\n", res, arg1);
    break;
  case IR_DECLARE:
    fprintf(output, "DEFVAR %s\n", res);
    break;
  case IR_ADD:
    fprintf(output, "ADD %s %s %s\n", res, arg1, arg2);
    break;
  case IR_SUB:
    fprintf(output, "SUB %s %s %s\n", res, arg1, arg2);
    break;
  case IR_MUL:
    fprintf(output, "MUL %s %s %s\n", res, arg1, arg2);
    break;
  case IR_DIV:
    fprintf(output, "DIV %s %s %s\n", res, arg1, arg2);
    break;
  case IR_LT:
    fprintf(output, "LT %s %s %s\n", res, arg1, arg2);
    break;
  case IR_LTE:
    fprintf(output, "GT %s %s %s\n", res, arg1, arg2);
    fprintf(output, "NOT %s %s\n", res, res);
    break;
  case IR_GT:
    fprintf(output, "GT %s %s %s\n", res, arg1, arg2);
    break;
  case IR_GTE:
    fprintf(output, "LT %s %s %s\n", res, arg1, arg2);
    fprintf(output, "NOT %s %s\n", res, res);
    break;
  case IR_EQ:
    fprintf(output, "EQ %s %s %s\n", res, arg1, arg2);
    break;
  case IR_NEQ:
    fprintf(output, "EQ %s %s %s\n", res, arg1, arg2);
    fprintf(output, "NOT %s %s\n", res, res);
    break;
  case IR_AND:
    fprintf(output, "AND %s %s %s\n", res, arg1, arg2);
    break;
  case IR_OR:
    fprintf(output, "OR %s %s %s\n", res, arg1, arg2);
    break;
  case IR_NOT:
    fprintf(output, "NOT %s %s\n", res, arg1);
    break;
  case IR_NEG:
    if (instruction->arg1.kind == IR_OPERAND_FLOAT) {
      fprintf(output, "SUB %s float@0x0p+0 %s\n", res, arg1);
    } else {
      fprintf(output, "SUB %s int@0 %s\n", res, arg1);
    }
    break;
  case IR_LABEL:
    fprintf(output, "LABEL %s\n", res);
    break;
  case IR_JUMP:
    fprintf(output, "JUMP %s\n", res);
    break;
  case IR_JUMP_IF:
    fprintf(output, "JUMPIFEQ %s %s bool@true\n", arg1, res);
    fprintf(output, "JUMP %s\n", arg2);
    break;
  case IR_FUNCTION:
    fprintf(output, "\nLABEL %s\n", res);
    fprintf(output, "PUSHFRAME\n");
    break;
  case IR_FUNCTION_END:
    fprintf(output, "POPFRAME\n");
    fprintf(output, "RETURN\n");
    break;
  case IR_PARAM:
    fprintf(output, "DEFVAR %s\n", res);
    fprintf(output, "MOVE %s LF@%%arg%" PRId64 "\n", res,
            instruction->arg1.value.int_value);
    break;
  case IR_ARG:
    if (prev_instruction == NULL || prev_instruction->opcode != IR_ARG) {
      fprintf(output, "CREATEFRAME\n");
    }
    fprintf(output, "DEFVAR TF@%%arg%s\n", arg2);
    fprintf(output, "MOVE TF@%%arg%s %s\n", arg2, arg1);
    break;
  case IR_CALL:
    if (prev_instruction == NULL || prev_instruction->opcode != IR_ARG) {
      fprintf(output, "CREATEFRAME\n");
    }
    fprintf(output, "CALL %s\n", arg1);
    fprintf(output, "MOVE %s TF@%%retval\n", res);
    break;
  case IR_RETURN:
    fprintf(output, "MOVE LF@%%retval %s\n", arg1);
    fprintf(output, "POPFRAME\n");
    fprintf(output, "RETURN\n");
    break;
  default:
    break;
  }
}

// Starts the output file and then stranslates all instructions one by one
bool generate_target_code(IRProgram *ir, FILE *out_str) {
  if (ir == NULL || out_str == NULL) {
    return false;
  }

  fprintf(out_str, ".IFJcode26\n");

  for (uint32_t i = 0; i < ir->count; i++) {
    const IRInstruction *prev = NULL;
    if (i > 0) {
      prev = &ir->instructions[i - 1];
    }
    translate_instruction(&ir->instructions[i], prev, out_str);
  }

  return true;
}