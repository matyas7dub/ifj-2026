/*
 * IFJ Implementace překladače imperativního jazyka IFJ26
 * Varianta - vv-BVS
 *
 * Autoři:  xsedmim00 - Matyáš Sedmidubský
 */

#ifndef CALLERS_H
#define CALLERS_H

/*
  This entire file exists only because we aren't allowed to have functions
  without a declared return type recurse, ever, even though it would literally
  be easier to infer the type instead of keeping track of every caller, so we
  can know if a function can reach itself through several fully annotated
  functions, which would already give it a defined type.
*/

#include <stdbool.h>

void init_callers();
void free_callers();

void add_reachable(char *caller, char *callee);
bool recurses(char *fn);

#endif
