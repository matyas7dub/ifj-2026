/*
 * IFJ Implementace překladače imperativního jazyka IFJ26
 * Varianta - vv-BVS
 *
 * Autoři:  xlapkam00 - Matej Lapka
 */

#ifndef CODEGEN_H
#define CODEGEN_H

#include "ir.h"
#include <stdbool.h>
#include <stdio.h>

void generate_target_code(IRProgram *ir, FILE *output);
#endif // CODEGEN_H
