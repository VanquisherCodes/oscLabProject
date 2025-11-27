/**
 * Edited by Kanishk on 27/11/2025
 */

#include <stdio.h>
#include <stdlib.h>
#include <inttypes.h>
#include <pthread.h>
#include <stdbool.h>
#include "config.h"
#include "lib/tcpsock.h"

// dynamic thread management
typedef struct thread_node {
    pthread_t thread_id;
    struct thread_node *next;
} thread_node_t;

// thread argument structure
typedef struct {
    tcpsock_t *client;
    int client_number;
} thread_args_t;

// global shared state
typedef struct {
    pthread_mutex_t counter_mutex;
    pthread_cond_t counter_cond;
    pthread_mutex_t list_mutex;
    int conn_counter;
    int max_conn;
    thread_node_t *thread_list_head;
    bool shutdown_flag;
} server_state_t;

server_state_t server_state = {
    .counter_mutex = PTHREAD_MUTEX_INITIALIZER,
    .counter_cond = PTHREAD_COND_INITIALIZER,
    .list_mutex = PTHREAD_MUTEX_INITIALIZER,
    .conn_counter = 0,
    .max_conn = 0,
    .thread_list_head = NULL,
    .shutdown_flag = false
};


void* client_handler(void* arg);
void* accept_thread(void* arg);
void add_thread_to_list(pthread_t thread_id);
void join_all_threads();


void* client_handler(void* arg) {
    thread_args_t *args = (thread_args_t*)arg;
    tcpsock_t *client = args->client;
    int client_num = args->client_number;
    free(args); // Free the argument structure immediately

    sensor_data_t data;
    int bytes, result;

    printf("Client %d: Connection established\n", client_num);


    do {

        bytes = sizeof(data.id);
        result = tcp_receive(client, (void*)&data.id, &bytes);
        if (result != TCP_NO_ERROR) break;


        bytes = sizeof(data.value);
        result = tcp_receive(client, (void*)&data.value, &bytes);
        if (result != TCP_NO_ERROR) break;


        bytes = sizeof(data.ts);
        result = tcp_receive(client, (void*)&data.ts, &bytes);

        if ((result == TCP_NO_ERROR) && bytes) {
            printf("Client %d: sensor id = %" PRIu16 " - temperature = %g - timestamp = %ld\n",
                   client_num, data.id, data.value, (long int)data.ts);
        }
    } while (result == TCP_NO_ERROR);


    if (result == TCP_CONNECTION_CLOSED) {
        printf("Client %d: Peer has closed connection\n", client_num);
    } else {
        printf("Client %d: Error occurred on connection to peer\n", client_num);
    }


    tcp_close(&client);


    pthread_mutex_lock(&server_state.counter_mutex);
    server_state.conn_counter++;
    printf("Client %d: Disconnected (Total served: %d/%d)\n",
           client_num, server_state.conn_counter, server_state.max_conn);


    pthread_cond_signal(&server_state.counter_cond);
    pthread_mutex_unlock(&server_state.counter_mutex);

    return NULL;
}


void* accept_thread(void* arg) {
    tcpsock_t *server = (tcpsock_t*)arg;
    tcpsock_t *client;
    int client_counter = 0;

    while (true) {
        // checking if we should stop accepting
        pthread_mutex_lock(&server_state.counter_mutex);
        bool should_shutdown = server_state.shutdown_flag;
        pthread_mutex_unlock(&server_state.counter_mutex);

        if (should_shutdown) {
            printf("Accept thread: Shutdown signal received\n");
            break;
        }


        printf("Accept thread: Waiting for incoming connections...\n");
        if (tcp_wait_for_connection(server, &client) != TCP_NO_ERROR) {
            fprintf(stderr, "Accept thread: Error accepting connection\n");
            continue;
        }

        client_counter++;
        printf("Accept thread: Incoming client connection #%d\n", client_counter);


        pthread_mutex_lock(&server_state.counter_mutex);
        int current_count = server_state.conn_counter;
        pthread_mutex_unlock(&server_state.counter_mutex);

        if (current_count >= server_state.max_conn) {
            printf("Accept thread: Max connections reached, rejecting client\n");
            tcp_close(&client);
            break;
        }


        thread_args_t *args = malloc(sizeof(thread_args_t));
        if (args == NULL) {
            fprintf(stderr, "Accept thread: Failed to allocate memory for thread args\n");
            tcp_close(&client);
            continue;
        }
        args->client = client;
        args->client_number = client_counter;


        pthread_t client_thread;
        if (pthread_create(&client_thread, NULL, client_handler, (void*)args) != 0) {
            fprintf(stderr, "Accept thread: Failed to create client handler thread\n");
            free(args);
            tcp_close(&client);
            continue;
        }


        add_thread_to_list(client_thread);
    }

    return NULL;
}


void add_thread_to_list(pthread_t thread_id) {
    thread_node_t *new_node = malloc(sizeof(thread_node_t));
    if (new_node == NULL) {
        fprintf(stderr, "Failed to allocate thread list node\n");
        return;
    }

    new_node->thread_id = thread_id;

    pthread_mutex_lock(&server_state.list_mutex);
    new_node->next = server_state.thread_list_head;
    server_state.thread_list_head = new_node;
    pthread_mutex_unlock(&server_state.list_mutex);
}


void join_all_threads() {
    pthread_mutex_lock(&server_state.list_mutex);

    thread_node_t *current = server_state.thread_list_head;
    int thread_count = 0;

    while (current != NULL) {
        thread_count++;
        current = current->next;
    }

    printf("Main: Waiting for %d remaining client thread(s) to finish...\n", thread_count);

    current = server_state.thread_list_head;
    while (current != NULL) {
        pthread_join(current->thread_id, NULL);
        thread_node_t *temp = current;
        current = current->next;
        free(temp);
    }

    server_state.thread_list_head = NULL;
    pthread_mutex_unlock(&server_state.list_mutex);
}


int main(int argc, char *argv[]) {
    tcpsock_t *server;
    pthread_t accept_tid;


    if (argc < 3) {
        printf("please provide the right arguments: first the port, then the max number of clients\n");
        return -1;
    }

    int PORT = atoi(argv[1]);
    server_state.max_conn = atoi(argv[2]);


    if (PORT < MIN_PORT || PORT > MAX_PORT) {
        fprintf(stderr, "Error: Port must be between %d and %d\n", MIN_PORT, MAX_PORT);
        return -1;
    }
    if (server_state.max_conn <= 0) {
        fprintf(stderr, "Error: Max connections must be positive\n");
        return -1;
    }

    printf("=================================================\n");
    printf("Multi-threaded Test Server Starting\n");
    printf("Port: %d\n", PORT);
    printf("Max Connections: %d\n", server_state.max_conn);
    printf("=================================================\n");


    if (tcp_passive_open(&server, PORT) != TCP_NO_ERROR) {
        fprintf(stderr, "Failed to open server socket\n");
        exit(EXIT_FAILURE);
    }


    if (pthread_create(&accept_tid, NULL, accept_thread, (void*)server) != 0) {
        fprintf(stderr, "Failed to create accept thread\n");
        tcp_close(&server);
        exit(EXIT_FAILURE);
    }


    pthread_mutex_lock(&server_state.counter_mutex);
    while (server_state.conn_counter < server_state.max_conn) {
        printf("Main: Waiting for clients to disconnect (%d/%d served)...\n",
               server_state.conn_counter, server_state.max_conn);
        pthread_cond_wait(&server_state.counter_cond, &server_state.counter_mutex);
    }


    server_state.shutdown_flag = true;
    pthread_mutex_unlock(&server_state.counter_mutex);

    printf("\n=================================================\n");
    printf("Main: Maximum connections reached (%d/%d)\n",
           server_state.conn_counter, server_state.max_conn);
    printf("Main: Initiating shutdown sequence...\n");
    printf("=================================================\n");


    pthread_join(accept_tid, NULL);
    printf("Main: Accept thread has terminated\n");


    join_all_threads();
    printf("Main: All client threads have terminated\n");


    if (tcp_close(&server) != TCP_NO_ERROR) {
        fprintf(stderr, "Error closing server socket\n");
    }


    pthread_mutex_destroy(&server_state.counter_mutex);
    pthread_cond_destroy(&server_state.counter_cond);
    pthread_mutex_destroy(&server_state.list_mutex);

    printf("\n=================================================\n");
    printf("Test server has shut down successfully\n");
    printf("=================================================\n");

    return 0;
}