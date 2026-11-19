/*
- Projekt: IFJ26
- Autor: xlapkam00
 */

#include "codegen.h"
#include "error.h"
#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned helper_id = 0;

static const char *builtins = "\nLABEL $printInt\n"
                              "LABEL $printDouble\n"
                              "LABEL $printString\n"
                              "LABEL $printUnit\n"
                              "LABEL $printBoolean\n"
                              "LABEL print\n"
                              "PUSHFRAME\n"
                              "DEFVAR LF@%retval\n"
                              "DEFVAR LF@%type\n"
                              "TYPE LF@%type LF@%arg0\n"
                              "JUMPIFEQ $print_nil LF@%type string@nil\n"
                              "WRITE LF@%arg0\n"
                              "JUMP $print_end\n"
                              "LABEL $print_nil\n"
                              "WRITE string@\\040\\041\n"
                              "LABEL $print_end\n"
                              "MOVE LF@%retval nil@nil\n"
                              "POPFRAME\n"
                              "RETURN\n"

                              "\nLABEL readLine\n"
                              "PUSHFRAME\n"
                              "DEFVAR LF@%retval\n"
                              "READ LF@%retval string\n"
                              "JUMPIFNEQ $readLine_end LF@%retval nil@nil\n"
                              "MOVE LF@%retval string@\\040\\041\n"
                              "LABEL $readLine_end\n"
                              "POPFRAME\n"
                              "RETURN\n"

                              "\nLABEL readInt\n"
                              "PUSHFRAME\n"
                              "DEFVAR LF@%retval\n"
                              "READ LF@%retval int\n"
                              "JUMPIFNEQ $readInt_end LF@%retval nil@nil\n"
                              "MOVE LF@%retval int@0\n"
                              "LABEL $readInt_end\n"
                              "POPFRAME\n"
                              "RETURN\n"

                              "\nLABEL readDouble\n"
                              "PUSHFRAME\n"
                              "DEFVAR LF@%retval\n"
                              "READ LF@%retval float\n"
                              "JUMPIFNEQ $readDouble_end LF@%retval nil@nil\n"
                              "MOVE LF@%retval float@0x0p+0\n"
                              "LABEL $readDouble_end\n"
                              "POPFRAME\n"
                              "RETURN\n"

                              "\nLABEL readBoolean\n"
                              "PUSHFRAME\n"
                              "DEFVAR LF@%retval\n"
                              "READ LF@%retval bool\n"
                              "JUMPIFNEQ $readBoolean_end LF@%retval nil@nil\n"
                              "MOVE LF@%retval bool@false\n"
                              "LABEL $readBoolean_end\n"
                              "POPFRAME\n"
                              "RETURN\n"

                              "\nLABEL $toStrInt\n"
                              "LABEL $toStrDouble\n"
                              "LABEL $toStrString\n"
                              "LABEL $toStrUnit\n"
                              "LABEL $toStrBoolean\n"
                              "LABEL toStr\n"
                              "PUSHFRAME\n"
                              "DEFVAR LF@%retval\n"
                              "DEFVAR LF@%type\n"
                              "TYPE LF@%type LF@%arg0\n"
                              "JUMPIFEQ $toStr_int LF@%type string@int\n"
                              "JUMPIFEQ $toStr_flt LF@%type string@float\n"
                              "JUMPIFEQ $toStr_str LF@%type string@string\n"
                              "JUMPIFEQ $toStr_bol LF@%type string@bool\n"
                              "MOVE LF@%retval string@()\n"
                              "JUMP $toStr_end\n"
                              "LABEL $toStr_int\n"
                              "INT2STR LF@%retval LF@%arg0\n"
                              "JUMP $toStr_end\n"
                              "LABEL $toStr_flt\n"
                              "FLOAT2STR LF@%retval LF@%arg0\n"
                              "JUMP $toStr_end\n"
                              "LABEL $toStr_str\n"
                              "MOVE LF@%retval LF@%arg0\n"
                              "JUMP $toStr_end\n"
                              "LABEL $toStr_bol\n"
                              "MOVE LF@%retval string@false\n"
                              "JUMPIFNEQ $toStr_end LF@%arg0 bool@true\n"
                              "MOVE LF@%retval string@true\n"
                              "LABEL $toStr_end\n"
                              "POPFRAME\n"
                              "RETURN\n"

                              "\nLABEL $toDouble\n"
                              "PUSHFRAME\n"
                              "DEFVAR LF@%retval\n"
                              "DEFVAR LF@%type\n"
                              "TYPE LF@%type LF@%arg0\n"
                              "JUMPIFEQ $toDouble_already LF@%type string@float\n"
                              "INT2FLOAT LF@%retval LF@%arg0\n"
                              "JUMP $toDouble_end\n"
                              "LABEL $toDouble_already\n"
                              "MOVE LF@%retval LF@%arg0\n"
                              "LABEL $toDouble_end\n"
                              "POPFRAME\n"
                              "RETURN\n"

                              "\nLABEL toInt\n"
                              "PUSHFRAME\n"
                              "DEFVAR LF@%retval\n"
                              "DEFVAR LF@%type\n"
                              "TYPE LF@%type LF@%arg0\n"
                              "JUMPIFEQ $toInt_already LF@%type string@int\n"
                              "FLOAT2INT LF@%retval LF@%arg0\n"
                              "JUMP $toInt_end\n"
                              "LABEL $toInt_already\n"
                              "MOVE LF@%retval LF@%arg0\n"
                              "LABEL $toInt_end\n"
                              "POPFRAME\n"
                              "RETURN\n"

                              "\nLABEL strLength\n"
                              "PUSHFRAME\n"
                              "DEFVAR LF@%retval\n"
                              "STRLEN LF@%retval LF@%arg0\n"
                              "POPFRAME\n"
                              "RETURN\n"

                              "\nLABEL subStr\n"
                              "PUSHFRAME\n"
                              "DEFVAR LF@%retval\n"
                              "DEFVAR LF@%len\n"
                              "DEFVAR LF@%cond\n"
                              "DEFVAR LF@%i\n"
                              "DEFVAR LF@%ch\n"
                              "STRLEN LF@%len LF@%arg0\n"
                              "LT LF@%cond LF@%arg1 int@0\n"
                              "JUMPIFEQ $subStr_err LF@%cond bool@true\n"
                              "LT LF@%cond LF@%arg2 int@0\n"
                              "JUMPIFEQ $subStr_err LF@%cond bool@true\n"
                              "GT LF@%cond LF@%arg1 LF@%arg2\n"
                              "JUMPIFEQ $subStr_err LF@%cond bool@true\n"
                              "LT LF@%cond LF@%arg1 LF@%len\n"
                              "JUMPIFEQ $subStr_err LF@%cond bool@false\n"
                              "GT LF@%cond LF@%arg2 LF@%len\n"
                              "JUMPIFEQ $subStr_err LF@%cond bool@true\n"
                              "MOVE LF@%retval string@\n"
                              "MOVE LF@%i LF@%arg1\n"
                              "LABEL $subStr_loop\n"
                              "LT LF@%cond LF@%i LF@%arg2\n"
                              "JUMPIFEQ $subStr_end LF@%cond bool@false\n"
                              "GETCHAR LF@%ch LF@%arg0 LF@%i\n"
                              "CONCAT LF@%retval LF@%retval LF@%ch\n"
                              "ADD LF@%i LF@%i int@1\n"
                              "JUMP $subStr_loop\n"
                              "LABEL $subStr_end\n"
                              "POPFRAME\n"
                              "RETURN\n"
                              "LABEL $subStr_err\n"
                              "EXIT int@40\n"

                              "\nLABEL ord\n"
                              "PUSHFRAME\n"
                              "DEFVAR LF@%retval\n"
                              "DEFVAR LF@%len\n"
                              "DEFVAR LF@%cond\n"
                              "STRLEN LF@%len LF@%arg0\n"
                              "LT LF@%cond LF@%arg1 int@0\n"
                              "JUMPIFEQ $ord_bad LF@%cond bool@true\n"
                              "LT LF@%cond LF@%arg1 LF@%len\n"
                              "JUMPIFEQ $ord_bad LF@%cond bool@false\n"
                              "STRI2INT LF@%retval LF@%arg0 LF@%arg1\n"
                              "JUMP $ord_end\n"
                              "LABEL $ord_bad\n"
                              "MOVE LF@%retval int@-1\n"
                              "LABEL $ord_end\n"
                              "POPFRAME\n"
                              "RETURN\n"

                              "\nLABEL chr\n"
                              "PUSHFRAME\n"
                              "DEFVAR LF@%retval\n"
                              "INT2CHAR LF@%retval LF@%arg0\n"
                              "POPFRAME\n"
                              "RETURN\n";

static void translate_string_operand(const char *str, size_t size,
                                     char *output) {
  if (output == NULL || size == 0) {
    return;
  }

  int prefix_written = snprintf(output, size, "string@");
  if (prefix_written < 0) {
    output[0] = '\0';
    return;
  }

  size_t i = (size_t)prefix_written;
  if (i >= size) {
    output[size - 1] = '\0';
    return;
  }

  if (str == NULL) {
    return;
  }

  while (*str != '\0' && i < size - 1) {
    unsigned char a = (unsigned char)*str;
    if (a <= 32 || a == 35 || a == 40 || a == 41 || a == 92) {
      if (size - i <= 4) {
        break;
      }
      int written = snprintf(output + i, size - i, "\\%03d", a);
      if (written > 0 && (size_t)written < size - i) {
        i += (size_t)written;
      } else {
        break;
      }
    } else {
      output[i] = (char)a;
      i++;
      output[i] = '\0';
    }
    str++;
  }
}

static void translate_operand(const IROperand *operand, size_t size,
                              char *output) {
  if (output == NULL || size == 0) {
    return;
  }
  if (operand == NULL) {
    snprintf(output, size, "nil@nil");
    return;
  }

  switch (operand->kind) {
  case IR_OPERAND_NONE:
    snprintf(output, size, "_");
    break;
  case IR_OPERAND_TEMP:
    snprintf(output, size, "LF@%%t%u", operand->value.temp_id);
    break;
  case IR_OPERAND_VARIABLE: {
    const char *var_name =
        (operand->value.name != NULL) ? operand->value.name : "unnamed";
    snprintf(output, size, "LF@%s", var_name);
    break;
  }
  case IR_OPERAND_INT:
    snprintf(output, size, "int@%" PRId64, operand->value.int_value);
    break;
  case IR_OPERAND_FLOAT:
    snprintf(output, size, "float@%a", operand->value.float_value);
    break;
  case IR_OPERAND_STRING:
    translate_string_operand(operand->value.string_value, size, output);
    break;
  case IR_OPERAND_BOOL:
    snprintf(output, size, "bool@%s",
             operand->value.bool_value ? "true" : "false");
    break;
  case IR_OPERAND_UNIT:
    snprintf(output, size, "nil@nil");
    break;
  case IR_OPERAND_LABEL:
    snprintf(output, size, "$L%u", operand->value.label_id);
    break;
  case IR_OPERAND_FUNCTION: {
    const char *func_name = operand->value.name;
    if (func_name == NULL || func_name[0] == '\0') {
      func_name = "noname_fn";
    }
    snprintf(output, size, "%s", func_name);
    break;
  }
  default:
    snprintf(output, size, "nil@nil");
    break;
  }
}

static void emit_promote(const char *arg1, const char *arg2, FILE *output) {
  unsigned id = helper_id++;
  fprintf(output, "MOVE LF@%%op1 %s\n", arg1);
  fprintf(output, "MOVE LF@%%op2 %s\n", arg2);
  fprintf(output, "TYPE LF@%%ty LF@%%op1\n");
  fprintf(output, "TYPE LF@%%ty2 LF@%%op2\n");
  fprintf(output, "JUMPIFEQ $prom_end_%u LF@%%ty LF@%%ty2\n", id);
  fprintf(output, "JUMPIFNEQ $prom_b_%u LF@%%ty string@int\n", id);
  fprintf(output, "JUMPIFNEQ $prom_end_%u LF@%%ty2 string@float\n", id);
  fprintf(output, "INT2FLOAT LF@%%op1 LF@%%op1\n");
  fprintf(output, "JUMP $prom_end_%u\n", id);
  fprintf(output, "LABEL $prom_b_%u\n", id);
  fprintf(output, "JUMPIFNEQ $prom_end_%u LF@%%ty2 string@int\n", id);
  fprintf(output, "JUMPIFNEQ $prom_end_%u LF@%%ty string@float\n", id);
  fprintf(output, "INT2FLOAT LF@%%op2 LF@%%op2\n");
  fprintf(output, "LABEL $prom_end_%u\n", id);
}

static const char *find_entry_function(const IRProgram *ir) {
  const char *last_unit_zero_param_fn = NULL;
  const char *last_zero_param_fn = NULL;
  const char *last_fn = NULL;
  bool has_zero_param_main = false;

  for (uint32_t i = 0; i < ir->count; i++) {
    const IRInstruction *instr = &ir->instructions[i];
    if (instr->opcode != IR_FUNCTION ||
        instr->result.kind != IR_OPERAND_FUNCTION ||
        instr->result.value.name == NULL) {
      continue;
    }

    const char *fn_name = instr->result.value.name;
    last_fn = fn_name;

    bool has_params = false;
    bool returns_unit = false;
    for (uint32_t j = i + 1; j < ir->count; j++) {
      if (ir->instructions[j].opcode == IR_FUNCTION) {
        break;
      }
      if (ir->instructions[j].opcode == IR_PARAM) {
        has_params = true;
      }
      if (ir->instructions[j].opcode == IR_RETURN &&
          (ir->instructions[j].arg1.kind == IR_OPERAND_UNIT ||
           ir->instructions[j].arg1.kind == IR_OPERAND_NONE)) {
        returns_unit = true;
      }
    }

    if (!has_params) {
      last_zero_param_fn = fn_name;
      if (returns_unit) {
        last_unit_zero_param_fn = fn_name;
      }
      if (strcmp(fn_name, "main") == 0) {
        has_zero_param_main = true;
      }
    }
  }

  if (has_zero_param_main) {
    return "main";
  }
  if (last_unit_zero_param_fn != NULL) {
    return last_unit_zero_param_fn;
  }
  if (last_zero_param_fn != NULL) {
    return last_zero_param_fn;
  }
  if (last_fn != NULL) {
    return last_fn;
  }
  return "main";
}

static void hoist_function_variables(const IRProgram *ir, uint32_t func_idx,
                                     FILE *output) {
  for (uint32_t t = 0; t < ir->next_temp; t++) {
    fprintf(output, "DEFVAR LF@%%t%u\n", t);
  }

  for (uint32_t j = func_idx + 1; j < ir->count; j++) {
    const IRInstruction *cur = &ir->instructions[j];
    if (cur->opcode == IR_FUNCTION) {
      break;
    }
    if (cur->opcode != IR_DECLARE && cur->opcode != IR_PARAM) {
      continue;
    }

    char name[1024];
    translate_operand(&cur->result, sizeof(name), name);

    bool already_declared = false;
    for (uint32_t k = func_idx + 1; k < j; k++) {
      const IRInstruction *prev = &ir->instructions[k];
      if (prev->opcode != IR_DECLARE && prev->opcode != IR_PARAM) {
        continue;
      }

      char prev_name[1024];
      translate_operand(&prev->result, sizeof(prev_name), prev_name);
      if (strcmp(name, prev_name) == 0) {
        already_declared = true;
        break;
      }
    }

    if (!already_declared) {
      fprintf(output, "DEFVAR %s\n", name);
    }
  }
}

static void translate_instruction(const IRInstruction *instruction,
                                  FILE *output) {
  size_t res_sz = (instruction->result.kind == IR_OPERAND_STRING &&
                   instruction->result.value.string_value)
                      ? strlen(instruction->result.value.string_value) * 4 + 16
                      : 256;
  size_t a1_sz = (instruction->arg1.kind == IR_OPERAND_STRING &&
                  instruction->arg1.value.string_value)
                     ? strlen(instruction->arg1.value.string_value) * 4 + 16
                     : 256;
  size_t a2_sz = (instruction->arg2.kind == IR_OPERAND_STRING &&
                  instruction->arg2.value.string_value)
                     ? strlen(instruction->arg2.value.string_value) * 4 + 16
                     : 256;

  char *res = malloc(res_sz);
  char *arg1 = malloc(a1_sz);
  char *arg2 = malloc(a2_sz);
  if (!res || !arg1 || !arg2) {
    free(res);
    free(arg1);
    free(arg2);
    return;
  }

  translate_operand(&instruction->result, res_sz, res);
  translate_operand(&instruction->arg1, a1_sz, arg1);
  translate_operand(&instruction->arg2, a2_sz, arg2);

  switch (instruction->opcode) {
  case IR_NOP:
  case IR_DECLARE:
    break;
  case IR_MOVE:
    fprintf(output, "MOVE %s %s\n", res, arg1);
    break;
  case IR_ADD: {
    unsigned id = helper_id++;
    fprintf(output, "TYPE LF@%%ty %s\n", arg1);
    fprintf(output, "JUMPIFEQ $add_str_%u LF@%%ty string@string\n", id);
    emit_promote(arg1, arg2, output);
    fprintf(output, "ADD %s LF@%%op1 LF@%%op2\n", res);
    fprintf(output, "JUMP $add_end_%u\n", id);
    fprintf(output, "LABEL $add_str_%u\n", id);
    fprintf(output, "CONCAT %s %s %s\n", res, arg1, arg2);
    fprintf(output, "LABEL $add_end_%u\n", id);
    break;
  }
  case IR_SUB:
    emit_promote(arg1, arg2, output);
    fprintf(output, "SUB %s LF@%%op1 LF@%%op2\n", res);
    break;
  case IR_MUL:
    emit_promote(arg1, arg2, output);
    fprintf(output, "MUL %s LF@%%op1 LF@%%op2\n", res);
    break;
  case IR_DIV: {
    unsigned id = helper_id++;
    emit_promote(arg1, arg2, output);
    fprintf(output, "TYPE LF@%%ty LF@%%op1\n");
    fprintf(output, "JUMPIFEQ $div_int_%u LF@%%ty string@int\n", id);
    fprintf(output, "DIV %s LF@%%op1 LF@%%op2\n", res);
    fprintf(output, "JUMP $div_end_%u\n", id);
    fprintf(output, "LABEL $div_int_%u\n", id);
    fprintf(output, "IDIV %s LF@%%op1 LF@%%op2\n", res);
    fprintf(output, "LABEL $div_end_%u\n", id);
    break;
  }
  case IR_LT:
    emit_promote(arg1, arg2, output);
    fprintf(output, "LT %s LF@%%op1 LF@%%op2\n", res);
    break;
  case IR_LTE:
    emit_promote(arg1, arg2, output);
    fprintf(output, "GT %s LF@%%op1 LF@%%op2\n", res);
    fprintf(output, "NOT %s %s\n", res, res);
    break;
  case IR_GT:
    emit_promote(arg1, arg2, output);
    fprintf(output, "GT %s LF@%%op1 LF@%%op2\n", res);
    break;
  case IR_GTE:
    emit_promote(arg1, arg2, output);
    fprintf(output, "LT %s LF@%%op1 LF@%%op2\n", res);
    fprintf(output, "NOT %s %s\n", res, res);
    break;
  case IR_EQ:
    emit_promote(arg1, arg2, output);
    fprintf(output, "EQ %s LF@%%op1 LF@%%op2\n", res);
    break;
  case IR_NEQ:
    emit_promote(arg1, arg2, output);
    fprintf(output, "EQ %s LF@%%op1 LF@%%op2\n", res);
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
  case IR_NEG: {
    unsigned id = helper_id++;
    fprintf(output, "TYPE LF@%%ty %s\n", arg1);
    fprintf(output, "JUMPIFEQ $neg_int_%u LF@%%ty string@int\n", id);
    fprintf(output, "SUB %s float@0x0p+0 %s\n", res, arg1);
    fprintf(output, "JUMP $neg_end_%u\n", id);
    fprintf(output, "LABEL $neg_int_%u\n", id);
    fprintf(output, "SUB %s int@0 %s\n", res, arg1);
    fprintf(output, "LABEL $neg_end_%u\n", id);
    break;
  }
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
    fprintf(output, "DEFVAR LF@%%retval\n");
    fprintf(output, "MOVE LF@%%retval nil@nil\n");
    fprintf(output, "DEFVAR LF@%%ty\n");
    fprintf(output, "DEFVAR LF@%%ty2\n");
    fprintf(output, "DEFVAR LF@%%op1\n");
    fprintf(output, "DEFVAR LF@%%op2\n");
    break;
  case IR_FUNCTION_END:
    fprintf(output, "POPFRAME\n");
    fprintf(output, "RETURN\n");
    break;
  case IR_PARAM: {
    int64_t param_idx = (instruction->arg1.kind == IR_OPERAND_INT)
                            ? instruction->arg1.value.int_value
                            : 0;
    fprintf(output, "MOVE %s LF@%%arg%" PRId64 "\n", res, param_idx);
    break;
  }
  case IR_ARG:
    fprintf(output, "PUSHS %s\n", arg1);
    break;
  case IR_CALL: {
    int64_t argc = (instruction->arg2.kind == IR_OPERAND_INT)
                       ? instruction->arg2.value.int_value
                       : 0;
    fprintf(output, "CREATEFRAME\n");
    for (int64_t a = argc - 1; a >= 0; a--) {
      fprintf(output, "DEFVAR TF@%%arg%" PRId64 "\n", a);
      fprintf(output, "POPS TF@%%arg%" PRId64 "\n", a);
    }
    fprintf(output, "CALL %s\n", arg1);
    if (instruction->result.kind != IR_OPERAND_NONE) {
      fprintf(output, "MOVE %s TF@%%retval\n", res);
    }
    break;
  }
  case IR_RETURN:
    if (instruction->arg1.kind == IR_OPERAND_NONE) {
      fprintf(output, "MOVE LF@%%retval nil@nil\n");
    } else {
      fprintf(output, "MOVE LF@%%retval %s\n", arg1);
    }
    fprintf(output, "POPFRAME\n");
    fprintf(output, "RETURN\n");
    break;
  default:
    break;
  }

  free(res);
  free(arg1);
  free(arg2);
}

bool generate_target_code(IRProgram *ir, FILE *out_str) {
  if (ir == NULL || out_str == NULL) {
    return false;
  }

  helper_id = 0;
  const char *entry_fn = find_entry_function(ir);

  fprintf(out_str, ".IFJcode26\n");
  fprintf(out_str, "CREATEFRAME\n");
  fprintf(out_str, "CALL %s\n", entry_fn);
  fprintf(out_str, "EXIT int@0\n");
  fputs(builtins, out_str);

  for (uint32_t i = 0; i < ir->count; i++) {
    translate_instruction(&ir->instructions[i], out_str);
    if (ir->instructions[i].opcode == IR_FUNCTION) {
      hoist_function_variables(ir, i, out_str);
    }
  }

  return true;
}
