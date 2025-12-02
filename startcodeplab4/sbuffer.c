/**
 * \author Kanishk-K Edited on 3/12/2025
 */

#include <stdlib.h>
#include <stdio.h>
#include <pthread.h>
#include "sbuffer.h"

/**
 * basic node for the buffer,these nodes are linked together to create the buffer
 */
typedef struct sbuffer_node {
    struct sbuffer_node *next;
    sensor_data_t data;
} sbuffer_node_t;

/**
 * a structure to keep track of the buffer
 */
struct sbuffer {
    sbuffer_node_t *head;
    sbuffer_node_t *tail;
    pthread_mutex_t mutex;
    pthread_cond_t data_available;
    bool eos_consumed;
};

int sbuffer_init(sbuffer_t **buffer) {
    if (buffer == NULL) return SBUFFER_FAILURE;

    *buffer = malloc(sizeof(sbuffer_t));
    if (*buffer == NULL) return SBUFFER_FAILURE;

    (*buffer)->head = NULL;
    (*buffer)->tail = NULL;
    (*buffer)->eos_consumed = false;

    if (pthread_mutex_init(&(*buffer)->mutex, NULL) != 0) {
        free(*buffer);
        *buffer = NULL;
        return SBUFFER_FAILURE;
    }

    if (pthread_cond_init(&(*buffer)->data_available, NULL) != 0) {
        pthread_mutex_destroy(&(*buffer)->mutex);
        free(*buffer);
        *buffer = NULL;
        return SBUFFER_FAILURE;
    }

    return SBUFFER_SUCCESS;
}

int sbuffer_free(sbuffer_t **buffer) {
    if (buffer == NULL || *buffer == NULL) {
        return SBUFFER_FAILURE;
    }

    sbuffer_t *buf = *buffer;


    pthread_mutex_lock(&buf->mutex);

    sbuffer_node_t *current = buf->head;
    while (current != NULL) {
        sbuffer_node_t *tmp = current;
        current = current->next;
        free(tmp);
    }
    buf->head = buf->tail = NULL;

    pthread_mutex_unlock(&buf->mutex);

    pthread_mutex_destroy(&buf->mutex);
    pthread_cond_destroy(&buf->data_available);

    free(buf);
    *buffer = NULL;

    return SBUFFER_SUCCESS;
}


int sbuffer_remove(sbuffer_t *buffer, sensor_data_t *data) {
    if (buffer == NULL || data == NULL) return SBUFFER_FAILURE;

    pthread_mutex_lock(&buffer->mutex);


    while (buffer->head == NULL && !buffer->eos_consumed) {
        pthread_cond_wait(&buffer->data_available, &buffer->mutex);
    }


    if (buffer->head == NULL && buffer->eos_consumed) {
        pthread_mutex_unlock(&buffer->mutex);
        return SBUFFER_NO_DATA;
    }


    sbuffer_node_t *node = buffer->head;


    if (node->data.id == 0) {

        buffer->head = node->next;
        if (buffer->head == NULL) {
            buffer->tail = NULL;
        }

        buffer->eos_consumed = true;
        free(node);


        pthread_cond_broadcast(&buffer->data_available);

        pthread_mutex_unlock(&buffer->mutex);
        return SBUFFER_NO_DATA;
    }


    *data = node->data;
    buffer->head = node->next;
    if (buffer->head == NULL) {
        buffer->tail = NULL;
    }
    free(node);

    pthread_mutex_unlock(&buffer->mutex);
    return SBUFFER_SUCCESS;
}


int sbuffer_insert(sbuffer_t *buffer, sensor_data_t *data) {
    if (buffer == NULL || data == NULL) return SBUFFER_FAILURE;

    sbuffer_node_t *node = malloc(sizeof(sbuffer_node_t));
    if (node == NULL) return SBUFFER_FAILURE;

    node->data = *data;
    node->next = NULL;

    pthread_mutex_lock(&buffer->mutex);

    if (buffer->tail == NULL) {

        buffer->head = buffer->tail = node;
    } else {
        buffer->tail->next = node;
        buffer->tail = node;
    }


    pthread_cond_broadcast(&buffer->data_available);

    pthread_mutex_unlock(&buffer->mutex);
    return SBUFFER_SUCCESS;
}


int sbuffer_set_eos(sbuffer_t *buffer) {
    if (buffer == NULL) return SBUFFER_FAILURE;

    sensor_data_t eos;
    eos.id = 0;
    eos.value = 0.0;
    eos.ts = (sensor_ts_t)0;

    return sbuffer_insert(buffer, &eos);
}
