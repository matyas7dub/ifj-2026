/*
 * IFJ Implementace překladače imperativního jazyka IFJ26
 * Varianta - vv-BVS
 *
 * Autoři:  xlapkam00 - Matej Lapka
 */

#ifndef BVS_H
#define BVS_H

typedef struct bvs_node {
  void *value;
  char *key;
  int height;
  struct bvs_node *left;
  struct bvs_node *right;
} *BVSNodePtr;

void bvs_init(BVSNodePtr *tree);
BVSNodePtr bvs_search(BVSNodePtr tree, const char *key);
int bvs_insert(BVSNodePtr *tree, const char *key, void *value);
void bvs_dispose(BVSNodePtr *tree, void (*DisposeFunction)(void *data));

#endif // BVS_H
