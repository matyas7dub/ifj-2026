/*
 * IFJ Implementace překladače imperativního jazyka IFJ26
 * Varianta - vv-BVS
 *
 * Autoři:  xohnut01 - Martin Ohnút
 */

#ifndef IR_GENERATOR_H
#define IR_GENERATOR_H

#include "ir.h"
#include "parser.h"
#include <stdbool.h>

void ir_generate_expression(IRProgram *ir, Expression *expression,
                            IROperand *out);

void ir_generate_statement(IRProgram *ir, Statement *statement, IROperand *out,
                           bool *terminated);

void ir_generate_statements(IRProgram *ir, Statement *statements,
                            IROperand *out, bool *terminated);

void ir_generate_function(IRProgram *ir, FnDef *function);

void ir_generate_program(IRProgram *ir, Program *program);

#endif