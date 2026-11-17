/*
* Binary Search Tree (BVS)
* Projekt: IFJ26
* Autor: xlapkam00
*/

#include "bvs.h"

// Function to return the height of a node
static int get_height(BVSNodePtr node) {
    if (node == NULL) {
        return 0;
    }
    return node->height;
}

// Function to return the difference in height between left and right subtrees of a node
static int get_height_diff(BVSNodePtr node) {
    if (node == NULL) {
        return 0;
    }
    return get_height(node->left) - get_height(node->right);
}

static int bvs_max(int a, int b) {
    return (a > b) ? a : b;
}

// Function to create a new node, with given key and value.
static BVSNodePtr create_node(const char *key, void *value) {
    BVSNodePtr node = (BVSNodePtr)malloc(sizeof(struct bvs_node));
    if (node == NULL) {
        return NULL;
    }
    node->key = malloc(strlen(key) + 1);
    if (node->key == NULL) {
        free(node);
        return NULL;
    }
    strcpy(node->key, key);
    
    node->value = value;
    node->height = 1; // New node is added as a leaf, height of a leaf == 1
    node->left = NULL;
    node->right = NULL;
    return node;
}

// Right rotation
static BVSNodePtr rotate_right(BVSNodePtr y) {
    BVSNodePtr x = y->left;
    BVSNodePtr temp = x->right;
    
    x->right = y;
    y->left = temp;

    y->height = bvs_max(get_height(y->left), get_height(y->right)) + 1;
    x->height = bvs_max(get_height(x->left), get_height(x->right)) + 1;

    return x;
}

// Left rotation
static BVSNodePtr rotate_left(BVSNodePtr x) {
    BVSNodePtr y = x->right;
    BVSNodePtr temp = y->left;

    y->left = x;
    x->right = temp;
    x->height = bvs_max(get_height(x->left), get_height(x->right)) + 1;
    y->height = bvs_max(get_height(y->left), get_height(y->right)) + 1;

    return y;
}

// Initialization of the BVS tree
void bvs_init(BVSNodePtr *tree) {
    if (tree == NULL) {
        return;
    }
    *tree = NULL;
}

// Lookup function for a node by key. If the node is not found or the key == NULL, it returns NULL.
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

// Balancing function for the tree. it selects the type of rotation based on height_diff.
void bvs_balance(BVSNodePtr *tree) {
    if (tree == NULL || *tree == NULL) {
        return;
    }

    (*tree)->height = 1 + bvs_max(get_height((*tree)->left), get_height((*tree)->right));

    int height_diff = get_height_diff(*tree);

    // Left-Left
    if (height_diff > 1 && get_height_diff((*tree)->left) >= 0) {
        *tree = rotate_right(*tree);
        return;
    }

    // Right-Right
    if (height_diff < -1 && get_height_diff((*tree)->right) <= 0) {
        *tree = rotate_left(*tree);
        return;
    }

    // Left-Right
    if (height_diff > 1 && get_height_diff((*tree)->left) < 0) {
        (*tree)->left = rotate_left((*tree)->left);
        *tree = rotate_right(*tree);
        return;
    }

    // Right-Left
    if (height_diff < -1 && get_height_diff((*tree)->right) > 0) {
        (*tree)->right = rotate_right((*tree)->right);
        *tree = rotate_left(*tree);
        return;
    }
}

// Function to insert a new node into the tree. If a node with the given key already exists, its value is overwritten.
// It calls itself recursively and then also calls bvs_balance to balance the tree after inserting a new node.
int bvs_insert(BVSNodePtr *tree, const char *key, void *value) {

    if(key == NULL) {
        return 0; 
    }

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

    bvs_balance(tree);

    return 1;
}

// Function to dispose of the tree and free allocated memory. It calls itself recursively to free all nodes in the tree.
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

