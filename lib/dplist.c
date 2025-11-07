

#include <stdlib.h>
#include <stdio.h>
#include <assert.h>
#include "dplist.h"




/*
 * The real definition of struct list / struct node
 */

struct dplist_node {
    dplist_node_t *prev, *next;
    void *element;
};

struct dplist {
    dplist_node_t *head;

    void *(*element_copy)(void *src_element);

    void (*element_free)(void **element);

    int (*element_compare)(void *x, void *y);
};


dplist_t *dpl_create(// callback functions
        void *(*element_copy)(void *src_element),
        void (*element_free)(void **element),
        int (*element_compare)(void *x, void *y)
) {
    dplist_t *list;
    list = malloc(sizeof(struct dplist));
    list->head = NULL;
    list->element_copy = element_copy;
    list->element_free = element_free;
    list->element_compare = element_compare;
    return list;
}

void dpl_free(dplist_t **list, bool free_element) {

    //TODO: add your code here
    if (list == NULL || *list == NULL) {
        return;
    }

    dplist_node_t *current = (*list)->head;

    while (current != NULL) {
        dplist_node_t *temp = current;
        current = current->next;
        if (free_element && (*list)->element_free != NULL) {
            (*list)->element_free(&(temp->element));
        }

        free(temp);
    }

    free(*list);
    *list = NULL;
}

dplist_t *dpl_insert_at_index(dplist_t *list, void *element, int index, bool insert_copy) {

    //TODO: add your code here

    if (list == NULL) return NULL;


    dplist_node_t *list_node = (dplist_node_t *)malloc(sizeof(dplist_node_t));
    if (list_node == NULL) return list;


    if (insert_copy && list->element_copy != NULL) {
        list_node->element = list->element_copy(element);
    } else {
        list_node->element = element;
    }


    if (list->head == NULL) {
        list_node->prev = NULL;
        list_node->next = NULL;
        list->head = list_node;
        return list;
    }


    if (index <= 0) {
        list_node->prev = NULL;
        list_node->next = list->head;
        list->head->prev = list_node;
        list->head = list_node;
        return list;
    }


    int size_now = dpl_size(list);
    if (index > size_now) index = size_now;


    dplist_node_t *ref_at_index = dpl_get_reference_at_index(list, index);
    if (ref_at_index == NULL) {
        dplist_node_t *tail = list->head;
        while (tail->next != NULL) tail = tail->next;
        list_node->next = NULL;
        list_node->prev = tail;
        tail->next = list_node;
        return list;
    }


    if (index == size_now) {

        while (ref_at_index->next != NULL) ref_at_index = ref_at_index->next;
        list_node->next = NULL;
        list_node->prev = ref_at_index;
        ref_at_index->next = list_node;
        return list;
    }


    list_node->prev = ref_at_index->prev;
    list_node->next = ref_at_index;

    if (ref_at_index->prev != NULL) {
        ref_at_index->prev->next = list_node;
    }
    ref_at_index->prev = list_node;

    if (list->head == ref_at_index) {
        list->head = list_node;
    }

    return list;
}

dplist_t *dpl_remove_at_index(dplist_t *list, int index, bool free_element) {

    //TODO: add your code here

    if (list == NULL || list->head == NULL) return list;


    int size_now = dpl_size(list);
    if (size_now <= 0) return list;
    if (index < 0) index = 0;
    if (index >= size_now) index = size_now - 1;


    dplist_node_t *to_remove = dpl_get_reference_at_index(list, index);
    if (to_remove == NULL) return list;


    if (to_remove->prev == NULL && to_remove->next == NULL) {

        list->head = NULL;
    } else if (to_remove->prev == NULL) {

        list->head = to_remove->next;
        if (list->head != NULL) list->head->prev = NULL;
    } else if (to_remove->next == NULL) {

        to_remove->prev->next = NULL;
    } else {

        to_remove->prev->next = to_remove->next;
        to_remove->next->prev = to_remove->prev;
    }


    if (free_element && list->element_free != NULL) {
        list->element_free(&(to_remove->element));
    }


    free(to_remove);

    return list;

}

int dpl_size(dplist_t *list) {

    //TODO: add your code here
    if (list == NULL) {
        return -1;
    }

    int count = 0;
    dplist_node_t *current = list->head;

    while (current != NULL) {
        count++;
        current = current->next;
    }

    return count;
}

void *dpl_get_element_at_index(dplist_t *list, int index) {

    //TODO: add your code here
    dplist_node_t *node = dpl_get_reference_at_index(list, index);

    if (node == NULL) {
        return NULL;
    }

    return node->element;

}

int dpl_get_index_of_element(dplist_t *list, void *element) {

    //TODO: add your code here
    if (list == NULL || list->element_compare == NULL) {
        return -1;
    }

    dplist_node_t *current = list->head;
    int index = 0;

    while (current != NULL) {

        if (list->element_compare(current->element, element) == 0) {
            return index;
        }
        current = current->next;
        index++;
    }

    return -1;

}

dplist_node_t *dpl_get_reference_at_index(dplist_t *list, int index) {

    //TODO: add your code here
    if (list == NULL || list->head == NULL) {
        return NULL;
    }

    dplist_node_t *current = list->head;
    int current_index = 0;


    if (index <= 0) {
        return current;
    }


    while (current->next != NULL && current_index < index) {
        current = current->next;
        current_index++;
    }

    return current;
}

void *dpl_get_element_at_reference(dplist_t *list, dplist_node_t *reference) {

    //TODO: add your code here
    if (list == NULL || reference == NULL || list->head == NULL) {
        return NULL;
    }


    dplist_node_t *current = list->head;
    while (current != NULL) {
        if (current == reference) {
            return current->element;
        }
        current = current->next;
    }


    return NULL;
}


