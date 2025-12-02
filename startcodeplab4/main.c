//
// Created by kanishk-k on 2/12/25.
//

#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <unistd.h>
#include <stdbool.h>
#include "config.h"
#include "sbuffer.h"


sbuffer_t *shared_buffer = NULL;
FILE *output_file = NULL;
pthread_mutex_t file_mutex = PTHREAD_MUTEX_INITIALIZER;


typedef struct {
    int thread_id;
} thread_args_t;


void* writer_thread(void* arg) {
    (void)arg;

    printf("Writer thread started\n");

    FILE *fp = fopen("sensor_data", "rb");
    if (!fp) {
        fprintf(stderr, "Writer: Cannot open sensor_data file\n");
        sbuffer_set_eos(shared_buffer);  // Signal EOS even on error
        return NULL;
    }

    int count = 0;
    while (1) {
        sensor_id_t id;
        sensor_value_t value;
        sensor_ts_t ts;


        size_t r1 = fread(&id, sizeof(sensor_id_t), 1, fp);
        size_t r2 = fread(&value, sizeof(sensor_value_t), 1, fp);
        size_t r3 = fread(&ts, sizeof(sensor_ts_t), 1, fp);

        if (r1 != 1 || r2 != 1 || r3 != 1) {

            break;
        }

        sensor_data_t data;
        data.id = id;
        data.value = value;
        data.ts = ts;

        if (sbuffer_insert(shared_buffer, &data) != SBUFFER_SUCCESS) {
            fprintf(stderr, "Writer: Failed to insert data\n");
            break;
        }
        count++;
        usleep(10000);
    }

    fclose(fp);

    printf("Writer thread finished: inserted %d measurements\n", count);


    sbuffer_set_eos(shared_buffer);

    return NULL;
}


void* reader_thread(void* arg) {
    thread_args_t *args = (thread_args_t*)arg;
    int thread_id = args->thread_id;
    free(args);

    printf("Reader thread %d started\n", thread_id);

    sensor_data_t data;
    int count = 0;
    int result;

    while (1) {
        result = sbuffer_remove(shared_buffer, &data);

        if (result == SBUFFER_NO_DATA) {

            printf("Reader %d: End of stream detected\n", thread_id);
            break;
        }

        if (result != SBUFFER_SUCCESS) {
            fprintf(stderr, "Reader %d: Error removing data\n", thread_id);
            break;
        }

        // writing to csv file with mutex protection
        pthread_mutex_lock(&file_mutex);
        fprintf(output_file, "%d,%g,%ld\n", data.id, data.value, (long int)data.ts);
        fflush(output_file);
        pthread_mutex_unlock(&file_mutex);

        count++;
        usleep(25000);
    }

    printf("Reader thread %d finished: processed %d measurements\n", thread_id, count);
    return NULL;
}

int main(int argc, char *argv[]) {
    (void)argc;
    (void)argv;

    printf("=================================================\n");
    printf("Multi-threaded Shared Buffer Program\n");
    printf("=================================================\n");


    if (sbuffer_init(&shared_buffer) != SBUFFER_SUCCESS) {
        fprintf(stderr, "Failed to initialize shared buffer\n");
        return EXIT_FAILURE;
    }
    printf("Shared buffer initialized\n");


    output_file = fopen("sensor_data_out.csv", "w");
    if (!output_file) {
        fprintf(stderr, "Failed to create output file sensor_data_out.csv\n");
        sbuffer_free(&shared_buffer);
        return EXIT_FAILURE;
    }
    printf("Output file sensor_data_out.csv created\n");


    fprintf(output_file, "sensor_id,temperature,timestamp\n");
    fflush(output_file);


    pthread_t writer_tid, reader1_tid, reader2_tid;

    printf("\nCreating writer thread...\n");
    if (pthread_create(&writer_tid, NULL, writer_thread, NULL) != 0) {
        fprintf(stderr, "Failed to create writer thread\n");
        fclose(output_file);
        sbuffer_free(&shared_buffer);
        return EXIT_FAILURE;
    }

    // setting up thread 1
    printf("Creating reader thread 1...\n");
    thread_args_t *args1 = malloc(sizeof(thread_args_t));
    if (!args1) {
        fprintf(stderr, "Failed to allocate memory for reader 1 args\n");
        pthread_join(writer_tid, NULL);
        fclose(output_file);
        sbuffer_free(&shared_buffer);
        return EXIT_FAILURE;
    }
    args1->thread_id = 1;

    if (pthread_create(&reader1_tid, NULL, reader_thread, args1) != 0) {
        fprintf(stderr, "Failed to create reader thread 1\n");
        free(args1);
        pthread_join(writer_tid, NULL);
        fclose(output_file);
        sbuffer_free(&shared_buffer);
        return EXIT_FAILURE;
    }

    // setting up thread 2
    printf("Creating reader thread 2...\n");
    thread_args_t *args2 = malloc(sizeof(thread_args_t));
    if (!args2) {
        fprintf(stderr, "Failed to allocate memory for reader 2 args\n");
        pthread_join(writer_tid, NULL);
        pthread_join(reader1_tid, NULL);
        fclose(output_file);
        sbuffer_free(&shared_buffer);
        return EXIT_FAILURE;
    }
    args2->thread_id = 2;

    if (pthread_create(&reader2_tid, NULL, reader_thread, args2) != 0) {
        fprintf(stderr, "Failed to create reader thread 2\n");
        free(args2);
        pthread_join(writer_tid, NULL);
        pthread_join(reader1_tid, NULL);
        fclose(output_file);
        sbuffer_free(&shared_buffer);
        return EXIT_FAILURE;
    }

    printf("\nAll threads created successfully\n");
    printf("=================================================\n\n");


    printf("Main thread: Waiting for writer to complete...\n");
    pthread_join(writer_tid, NULL);
    printf("Main thread: Writer completed\n");

    printf("Main thread: Waiting for reader 1 to complete...\n");
    pthread_join(reader1_tid, NULL);
    printf("Main thread: Reader 1 completed\n");

    printf("Main thread: Waiting for reader 2 to complete...\n");
    pthread_join(reader2_tid, NULL);
    printf("Main thread: Reader 2 completed\n");

   //cleaning :))
    printf("\n=================================================\n");
    printf("Cleaning up resources...\n");

    fclose(output_file);
    printf("Output file closed\n");

    if (sbuffer_free(&shared_buffer) == SBUFFER_SUCCESS) {
        printf("Buffer freed successfully\n");
    }

    pthread_mutex_destroy(&file_mutex);
    printf("Mutex destroyed\n");

    printf("=================================================\n");
    printf("Program completed successfully\n");
    printf("=================================================\n");

    return EXIT_SUCCESS;
}
