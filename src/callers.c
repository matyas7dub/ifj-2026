/*
 * IFJ Implementace překladače imperativního jazyka IFJ26
 * Varianta - vv-BVS
 *
 * Autoři:  xsedmim00 - Matyáš Sedmidubský
 */

#include "bst.h"
#include "callers.h"
#include "error.h"
#include <stdlib.h>
#include <string.h>

static BVSNodePtr callers = NULL;

void init_callers() {
  if (callers != NULL) {
    error_exit(ASSERTION_ERR);
  }

  bvs_init(&callers);
}

void nop(void *data) { (void)data; }
void bvs_dispose_wrapped(void *data) {
  BVSNodePtr *tree = data;
  bvs_dispose(tree, nop);

  // tree is NULLed
  free(data);
}
void free_callers() { bvs_dispose(&callers, bvs_dispose_wrapped); }

BVSNodePtr get_caller_tree(char *caller) {
  BVSNodePtr tree = bvs_search(callers, caller);
  if (tree == NULL) {
    // yes, this allocates a bvs_node**
    BVSNodePtr *caller_tree = checked_malloc(sizeof(BVSNodePtr));

    bvs_init(caller_tree);

    if (bvs_insert(&callers, caller, caller_tree) == 0) {
      error_exit(ASSERTION_ERR);
    }
    tree = bvs_search(callers, caller);

    if (tree == NULL) {
      error_exit(ASSERTION_ERR);
    }
  }
  return tree;
}

void add_reachable(char *caller, char *callee) {
  if (caller == NULL || callee == NULL) {
    error_exit(ASSERTION_ERR);
  }

  BVSNodePtr *tree = get_caller_tree(caller)->value;
  if (bvs_search(*tree, callee) == NULL) {
    bvs_insert(tree, callee, "dummy");
  }
}

bool recurses_internal(char *fn, BVSNodePtr subtree) {
  if (subtree == NULL) {
    return false;
  }

  if (strcmp(subtree->key, fn) == 0) {
    // direct recursion
    return true;
  }

  // fn called a function ...
  BVSNodePtr caller_tree = bvs_search(callers, subtree->key);
  if (caller_tree != NULL) {
    BVSNodePtr *caller_subtree = caller_tree->value;
    if (bvs_search(*caller_subtree, fn) != NULL) {
      // ... which calls fn
      return true;
    }
  }

  return recurses_internal(fn, subtree->left) ||
         recurses_internal(fn, subtree->right);
}

bool recurses(char *fn) {
  if (fn == NULL) {
    error_exit(ASSERTION_ERR);
  }

  BVSNodePtr tree = bvs_search(callers, fn);
  if (tree == NULL) {
    // didn't call anyone
    return false;
  }

  BVSNodePtr *subtree = tree->value;
  return recurses_internal(fn, *subtree);
}
