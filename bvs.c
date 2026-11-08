/* 
* Projekt: IFJ26
* Autor: xlapkam00
* 
*/  

#include "bvs.h"

static int get_height(BVSNodePtr node) {
    if (node == NULL) {
        return 0;
    }
    return node->height;
}

static int get_height_diff(BVSNodePtr node) {
    if (node == NULL) {
        return 0;
    }
    return get_height(node->left) - get_height(node->right);
}

static int bvs_max(int a, int b) {
    return (a > b) ? a : b;
}

static BVSNodePtr create_node(const char *key, void *value) {
    BVSNodePtr node = (BVSNodePtr)malloc(sizeof(struct bvs_node));
    if (node == NULL) {
        return NULL; 
    }
    node->key = strdup(key);
    if (node->key == NULL) {
        free(node);
        return NULL; 
    }
    node->value = value;
    node->height = 1; // Nový uzol je pridaný ako list, urobil som height listu 1
    node->left = NULL;
    node->right = NULL;
    return node;
}

static BVSNodePtr rotate_right(BVSNodePtr y) {
    BVSNodePtr x = y->left;
    BVSNodePtr T2 = x->right;
    
    x->right = y;
    y->left = T2;

    y->height = bvs_max(get_height(y->left), get_height(y->right)) + 1;
    x->height = bvs_max(get_height(x->left), get_height(x->right)) + 1;

    return x;
}

static BVSNodePtr rotate_left(BVSNodePtr x) {
    BVSNodePtr y = x->right;
    BVSNodePtr T2 = y->left;

    y->left = x;
    x->right = T2;

    x->height = bvs_max(get_height(x->left), get_height(x->right)) + 1;
    y->height = bvs_max(get_height(y->left), get_height(y->right)) + 1;

    return y;
}

void bvs_init(BVSNodePtr *tree) {
    if (tree == NULL) {
        return;
    }
    *tree = NULL;
}

BVSNodePtr bvs_search(BVSNodePtr tree, const char *key) {
    if (key == NULL) {
        return NULL;
    }

    BVSNodePtr current_node = tree;

    while (current_node != NULL) {
        int cmp = strcmp(key, current_node->key);

        if (cmp < 0) {
            current_node = current_node->left;   
        } else if (cmp > 0) {
            current_node = current_node->right;  
        } else {
            return current_node;            
        }
    }

    return NULL; 
}

int bvs_insert(BVSNodePtr *tree, const char *key, void *value) {
    if (*tree == NULL) {
        *tree = create_node(key, value);
        if (*tree == NULL) {
            return 0; 
        }
        return 1; 
    }

    int cmp = strcmp(key, (*tree)->key);

    if (cmp < 0) {
        if (!bvs_insert(&((*tree)->left), key, value)) {
            return 0;
        }
    } else if (cmp > 0) {
        if (!bvs_insert(&((*tree)->right), key, value)) {
            return 0;
        }
    } else {
        (*tree)->value = value;
        return 1;
    }

    (*tree)->height = 1 + bvs_max(get_height((*tree)->left), get_height((*tree)->right));

    int balance = get_height_diff(*tree);


    // Left-Left
    if (balance > 1 && strcmp(key, (*tree)->left->key) < 0) {
        *tree = rotate_right(*tree);
        return 1;
    }

    // Right-Right
    if (balance < -1 && strcmp(key, (*tree)->right->key) > 0) {
        *tree = rotate_left(*tree);
        return 1;
    }

    // Left-Right
    if (balance > 1 && strcmp(key, (*tree)->left->key) > 0) {
        (*tree)->left = rotate_left((*tree)->left);
        *tree = rotate_right(*tree);
        return 1;
    }

    // Right-Left
    if (balance < -1 && strcmp(key, (*tree)->right->key) < 0) {
        (*tree)->right = rotate_right((*tree)->right);
        *tree = rotate_left(*tree);
        return 1;
    }

    return 1; 
}


void bvs_dispose(BVSNodePtr *tree) {
    if (tree == NULL || *tree == NULL) {
        return;
    }

    bvs_dispose(&((*tree)->left));
    bvs_dispose(&((*tree)->right));

    free((*tree)->key);
    free(*tree);
    *tree = NULL;
}

