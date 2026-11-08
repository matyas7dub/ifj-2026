// Autor: xlapkam00
#ifndef BVS_H
#define BVS_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Štruktúra uzla pre AVL strom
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
void bvs_dispose(BVSNodePtr *tree);

#endif // BVS_H