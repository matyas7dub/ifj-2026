/*
 * Projekt: IFJ26
 * Autor: xlapkam00
 */

#ifndef CODEGEN_H
#define CODEGEN_H

#include "ir.h"
#include <stdbool.h>
#include <stdio.h>

void generate_target_code(IRProgram *ir, FILE *output);
#endif // CODEGEN_H
