/*
 * IFJ Implementace překladače imperativního jazyka IFJ26
 * Varianta - vv-BVS
 *
 * Autoři:  xsedmim00 - Matyáš Sedmidubský
 */

#ifndef AST_DUMP_H
#define AST_DUMP_H

#include "parser.h"

/* Human readable name of an expression/type, as used by the AST dump. */
const char *dump_type_name(ExpressionType type);

/* Prints the AST to stdout in the stable format shared by the drivers. */
void dump_program(const Program *program);

#endif
