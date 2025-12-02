//
// Created by kanishk-k on 5/12/25.
//


#define _GNU_SOURCE

#include "config.h"
#include "sbuffer.h"

#include <stdlib.h>
#include <stdio.h>
#include <stdbool.h>
#include <pthread.h>
#include <unistd.h>


void ck_assert_msg(bool result, char *msg) {
    if (!result) {
        printf("FAIL  : %s\n", msg);
    } else {
        printf("PASSED: %s\n", msg);
    }
}


typedef struct {
    sbuffer_t *buffer;
    int count;
} producer_args_t;

typedef struct {
    sbuffer_t *buffer;
    int received;
} consumer_args_t;

void *simple_producer(void *arg) {
    producer_args_t *p = (producer_args_t *)arg;
    sbuffer_t *buffer = p->buffer;
    int n = p->count;

    for (int i = 0; i < n; i++) {
        sensor_data_t data;
        data.id = i + 1;
        data.value = 20.0 + i;
        data.ts = (sensor_ts_t)(1000 + i);

        int rc = sbuffer_insert(buffer, &data);
        if (rc != SBUFFER_SUCCESS) {
            printf("Producer: insert failed at i=%d\n", i);
            break;
        }
        usleep(1000);
    }


    sbuffer_set_eos(buffer);
    return NULL;
}

void *simple_consumer(void *arg) {
    consumer_args_t *c = (consumer_args_t *)arg;
    sbuffer_t *buffer = c->buffer;

    sensor_data_t data;
    int received = 0;

    while (1) {
        int rc = sbuffer_remove(buffer, &data);
        if (rc == SBUFFER_NO_DATA) {
            // EOS reached and no more data
            break;
        }
        if (rc != SBUFFER_SUCCESS) {
            printf("Consumer: remove error\n");
            break;
        }
        received++;
    }

    c->received = received;
    return NULL;
}



void yourtest1(void) {
    printf("\n=============================\n");
    printf(" Testing coding logic in sbuffer source file\n");
    printf("=============================\n");

    sbuffer_t *buffer = NULL;
    int rc;


    printf("\nTest 1: sbuffer_init and sbuffer_free\n");

    rc = sbuffer_init(&buffer);
    ck_assert_msg(rc == SBUFFER_SUCCESS, "sbuffer_init returns SBUFFER_SUCCESS");
    ck_assert_msg(buffer != NULL, "buffer pointer is not NULL after init");

    rc = sbuffer_free(&buffer);
    ck_assert_msg(rc == SBUFFER_SUCCESS, "sbuffer_free returns SBUFFER_SUCCESS");
    ck_assert_msg(buffer == NULL, "buffer pointer is NULL after free");


    printf("\nTest 2: Single insert and remove\n");

    rc = sbuffer_init(&buffer);
    ck_assert_msg(rc == SBUFFER_SUCCESS, "sbuffer_init for single insert/remove test");

    sensor_data_t in, out;
    in.id = 42;
    in.value = 25.5;
    in.ts = (sensor_ts_t)123456789;

    rc = sbuffer_insert(buffer, &in);
    ck_assert_msg(rc == SBUFFER_SUCCESS, "insert of one element succeeds");

    rc = sbuffer_remove(buffer, &out);
    ck_assert_msg(rc == SBUFFER_SUCCESS, "remove of one element succeeds");
    ck_assert_msg(out.id == in.id, "ID is preserved");
    ck_assert_msg(out.value == in.value, "value is preserved");
    ck_assert_msg(out.ts == in.ts, "timestamp is preserved");

    sbuffer_free(&buffer);


    printf("\nTest 3: FIFO behaviour (multiple elements)\n");

    rc = sbuffer_init(&buffer);
    ck_assert_msg(rc == SBUFFER_SUCCESS, "sbuffer_init for FIFO test");

    sensor_data_t d1, d2, d3, dout;
    d1.id = 1; d1.value = 10.0; d1.ts = (sensor_ts_t)1;
    d2.id = 2; d2.value = 20.0; d2.ts = (sensor_ts_t)2;
    d3.id = 3; d3.value = 30.0; d3.ts = (sensor_ts_t)3;

    sbuffer_insert(buffer, &d1);
    sbuffer_insert(buffer, &d2);
    sbuffer_insert(buffer, &d3);

    rc = sbuffer_remove(buffer, &dout);
    ck_assert_msg(rc == SBUFFER_SUCCESS && dout.id == 1, "first remove returns first inserted element (id=1)");

    rc = sbuffer_remove(buffer, &dout);
    ck_assert_msg(rc == SBUFFER_SUCCESS && dout.id == 2, "second remove returns second inserted element (id=2)");

    rc = sbuffer_remove(buffer, &dout);
    ck_assert_msg(rc == SBUFFER_SUCCESS && dout.id == 3, "third remove returns third inserted element (id=3)");

    sbuffer_free(&buffer);


    printf("\nTest 4: End of stream behaviour\n");

    rc = sbuffer_init(&buffer);
    ck_assert_msg(rc == SBUFFER_SUCCESS, "sbuffer_init for EOS test");

    // Insert some data first
    d1.id = 10; d1.value = 100.0; d1.ts = (sensor_ts_t)10;
    d2.id = 20; d2.value = 200.0; d2.ts = (sensor_ts_t)20;

    sbuffer_insert(buffer, &d1);
    sbuffer_insert(buffer, &d2);

    // Now set EOS
    rc = sbuffer_set_eos(buffer);
    ck_assert_msg(rc == SBUFFER_SUCCESS, "sbuffer_set_eos returns SBUFFER_SUCCESS");

    // Existing data must still be removable
    rc = sbuffer_remove(buffer, &dout);
    ck_assert_msg(rc == SBUFFER_SUCCESS && dout.id == 10, "data before EOS can still be removed (id=10)");

    rc = sbuffer_remove(buffer, &dout);
    ck_assert_msg(rc == SBUFFER_SUCCESS && dout.id == 20, "data before EOS can still be removed (id=20)");

    // After buffer empty and EOS set, remove must return SBUFFER_NO_DATA
    rc = sbuffer_remove(buffer, &dout);
    ck_assert_msg(rc == SBUFFER_NO_DATA, "remove from empty buffer with EOS returns SBUFFER_NO_DATA");

    sbuffer_free(&buffer);


    printf("\nTest 5: Simple threaded producer and consumer\n");

    rc = sbuffer_init(&buffer);
    ck_assert_msg(rc == SBUFFER_SUCCESS, "sbuffer_init for threaded test");

    pthread_t prod_tid, cons_tid;
    producer_args_t pargs;
    consumer_args_t cargs;

    pargs.buffer = buffer;
    pargs.count = 20;   // produce 20 items

    cargs.buffer = buffer;
    cargs.received = 0;

    printf("  starting producer and consumer threads...\n");

    pthread_create(&prod_tid, NULL, simple_producer, &pargs);
    pthread_create(&cons_tid, NULL, simple_consumer, &cargs);

    pthread_join(prod_tid, NULL);
    pthread_join(cons_tid, NULL);

    ck_assert_msg(cargs.received == pargs.count,
                  "consumer received exactly the number of produced items in threaded test");

    sbuffer_free(&buffer);

    printf("\nyipeee!!!! all possible cases passed\n");
}

int main(void) {
    yourtest1();
    return 0;
}
