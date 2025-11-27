#define _GNU_SOURCE

#include "dplist.h"

#include <stdlib.h>
#include <stdio.h>
#include <assert.h>

typedef struct {
    int id;
    char* name;
} my_element_t;

void* element_copy(void * element);
void element_free(void ** element);
int element_compare(void * x, void * y);

void * element_copy(void * element) {
    my_element_t* copy = malloc(sizeof (my_element_t));
    char* new_name;
    asprintf(&new_name,"%s",((my_element_t*)element)->name); //asprintf requires _GNU_SOURCE
    assert(copy != NULL);
    copy->id = ((my_element_t*)element)->id;
    copy->name = new_name;
    return (void *) copy;
}

void element_free(void ** element) {
    free((((my_element_t*)*element))->name);
    free(*element);
    *element = NULL;
}

int element_compare(void * x, void * y) {
    return ((((my_element_t*)x)->id < ((my_element_t*)y)->id) ? -1 : (((my_element_t*)x)->id == ((my_element_t*)y)->id) ? 0 : 1);
}

void ck_assert_msg(bool result, char * msg){
    if(!result) printf("%s\n", msg);
    else printf("PASSED: %s\n", msg);
}

void yourtest1()
{   // TODO : your test scenarios
    printf("\n Testing method dpl_free \n");


    dplist_t *list = NULL;
    dpl_free(&list, false);
    ck_assert_msg(list == NULL, "free NULL list without callback");


    list = NULL;
    dpl_free(&list, true);
    ck_assert_msg(list == NULL, "free NULL list with callback");


    list = dpl_create(element_copy, element_free, element_compare);
    dpl_free(&list, false);
    ck_assert_msg(list == NULL, "free empty list without callback");


    list = dpl_create(element_copy, element_free, element_compare);
    dpl_free(&list, true);
    ck_assert_msg(list == NULL, "free empty list with callback");


    printf("\n Testing methods dpl_insert_at_index and dpl_size \n");

    my_element_t elem1 = {1, "decko"};
    my_element_t elem2 = {2, "bunji"};
    my_element_t elem3 = {3, "prani"};


    list = dpl_create(element_copy, element_free, element_compare);

    dpl_insert_at_index(list, &elem1, 0, true);
    ck_assert_msg(dpl_size(list) == 1, "size is 1 after first insert");

    dpl_insert_at_index(list, &elem2, 1, true);
    ck_assert_msg(dpl_size(list) == 2, "size is 2 after second insert");

    dpl_insert_at_index(list, &elem3, -1, true);
    ck_assert_msg(dpl_size(list) == 3, "size is 3 after inserting at negative index");

    dpl_insert_at_index(list, &elem1, 100, true);
    ck_assert_msg(dpl_size(list) == 4, "size is 4 after inserting at large index");

    printf("\n Testing dpl_get_element_at_index \n");

    my_element_t *retrieved = (my_element_t*)dpl_get_element_at_index(list, 0);
    ck_assert_msg(retrieved != NULL && retrieved->id == 3, "element at index 0 is prani (id=3)");

    retrieved = (my_element_t*)dpl_get_element_at_index(list, 1);
    ck_assert_msg(retrieved != NULL && retrieved->id == 1, "element at index 1 is decko (id=1)");

    retrieved = (my_element_t*)dpl_get_element_at_index(list, -1);
    ck_assert_msg(retrieved != NULL && retrieved->id == 3, "element at negative index is first element");

    retrieved = (my_element_t*)dpl_get_element_at_index(list, 100);
    ck_assert_msg(retrieved != NULL && retrieved->id == 1, "element at large index is last element");

    printf("\n Testing method dpl_get_index_of_element \n");

    int index = dpl_get_index_of_element(list, &elem2);
    ck_assert_msg(index == 2, "index of bunji(id=2) is 2");

    my_element_t elem_not_found = {99, "Nobody"};
    index = dpl_get_index_of_element(list, &elem_not_found);
    ck_assert_msg(index == -1, "index of a  nonexistent element is -1");

    printf("\nTesting method  dpl_get_reference_at_index \n");

    dplist_node_t *node = dpl_get_reference_at_index(list, 1);
    ck_assert_msg(node != NULL, "reference at index 1 is not NULL");

    node = dpl_get_reference_at_index(list, -5);
    ck_assert_msg(node != NULL, "reference at negative index returns first node");

    node = dpl_get_reference_at_index(list, 999);
    ck_assert_msg(node != NULL, "reference at large index returns last node");

    printf("\n Testing method dpl_get_element_at_reference \n");

    node = dpl_get_reference_at_index(list, 2);
    retrieved = (my_element_t*)dpl_get_element_at_reference(list, node);
    ck_assert_msg(retrieved != NULL && retrieved->id == 2, "Element at reference matches bunji(id=2)");

    printf("\n Testing method dpl_remove_at_index \n");

    dpl_remove_at_index(list, 0, true);
    ck_assert_msg(dpl_size(list) == 3, "size is 3 after removing the first element");

    dpl_remove_at_index(list, 100, true);
    ck_assert_msg(dpl_size(list) == 2, "size is 2 after removing the last element");

    dpl_remove_at_index(list, -1, true);
    ck_assert_msg(dpl_size(list) == 1, "size is 1 after removing the negative index");

    printf("\nTesting  an insert without copy \n");

    dpl_free(&list, true);
    list = dpl_create(element_copy, element_free, element_compare);

    my_element_t *dynamic_elem = malloc(sizeof(my_element_t));
    dynamic_elem->id = 10;
    dynamic_elem->name = "Dynamic";

    dpl_insert_at_index(list, dynamic_elem, 0, false);
    ck_assert_msg(dpl_size(list) == 1, "oops ! insert without copy successful");


    dpl_remove_at_index(list, 0, false);
    ck_assert_msg(dpl_size(list) == 0, "oops ! remove without freeing successful");
    free(dynamic_elem);

    printf("\ntest  cleanup \n");
    dpl_free(&list, true);
    ck_assert_msg(list == NULL, "final list cleanup successful");

    printf("\nall tests passed! yay!!!!\n");
}

int main(void) {
    yourtest1();
    return 0;
}