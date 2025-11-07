//
// Created by kanishk-k on 11/7/25.
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "datamgr.h"
#include "lib/dplist.h"


typedef enum {
    TEMP_NORMAL,
    TEMP_TOO_COLD,
    TEMP_TOO_HOT
} temp_state_t;


typedef struct {
    sensor_id_t sensor_id;
    uint16_t room_id;
    sensor_value_t running_sum;
    sensor_value_t temperatures[RUN_AVG_LENGTH];
    int count;
    int write_index;
    sensor_ts_t last_modified;
    temp_state_t previous_state;
} sensor_element_t;


static dplist_t *sensor_list = NULL;
static sensor_element_t *find_sensor_by_id(sensor_id_t sensor_id);
static void update_sensor_data(sensor_element_t *sensor, sensor_value_t temperature, sensor_ts_t timestamp);
static void check_temperature_thresholds(sensor_element_t *sensor);
static sensor_value_t calculate_running_avg(sensor_element_t *sensor);
static void *element_copy(void *element);
static void element_free(void **element);
static int element_compare(void *x, void *y);


void datamgr_parse_sensor_files(FILE *fp_sensor_map, FILE *fp_sensor_data) {
    ERROR_HANDLER(fp_sensor_map == NULL, "sensor map file pointer is NULL");
    ERROR_HANDLER(fp_sensor_data == NULL, "sensor data file pointer is NULL");


    sensor_list = dpl_create(element_copy, element_free, element_compare);
    ERROR_HANDLER(sensor_list == NULL, "failed to create sensor list");


    char line[256];
    int line_number = 0;

    while (fgets(line, sizeof(line), fp_sensor_map) != NULL) {
        line_number++;

        uint16_t room_id, sensor_id;
        int parsed = sscanf(line, "%hu %hu", &room_id, &sensor_id);

        if (parsed != 2) {
            fprintf(stderr, " invalid format in room_sensor.map at line %d\n", line_number);
            continue;
        }


        sensor_element_t *new_sensor = malloc(sizeof(sensor_element_t));
        ERROR_HANDLER(new_sensor == NULL, "memory allocation has failed for sensor element");

        new_sensor->sensor_id = sensor_id;
        new_sensor->room_id = room_id;
        new_sensor->running_sum = 0.0;
        new_sensor->count = 0;
        new_sensor->write_index = 0;
        new_sensor->last_modified = 0;
        new_sensor->previous_state = TEMP_NORMAL;


        for (int i = 0; i < RUN_AVG_LENGTH; i++) {
            new_sensor->temperatures[i] = 0.0;
        }


        sensor_list = dpl_insert_at_index(sensor_list, new_sensor, dpl_size(sensor_list), true);


        free(new_sensor);
    }

    fprintf(stderr, "data manager initialized with %d sensors\n", dpl_size(sensor_list));


    sensor_id_t sensor_id;
    sensor_value_t temperature;
    sensor_ts_t timestamp;

    int readings_processed = 0;
    int readings_ignored = 0;

    while (fread(&sensor_id, sizeof(sensor_id_t), 1, fp_sensor_data) == 1) {

        if (fread(&temperature, sizeof(sensor_value_t), 1, fp_sensor_data) != 1) {
            fprintf(stderr, "temperature missing in sensor data\n");
            break;
        }


        if (fread(&timestamp, sizeof(sensor_ts_t), 1, fp_sensor_data) != 1) {
            fprintf(stderr, "timestamp missing in sensor data\n");
            break;
        }


        sensor_element_t *sensor = find_sensor_by_id(sensor_id);

        if (sensor == NULL) {

            fprintf(stderr, "received sensor data with the invalid sensor node ID %u\n", sensor_id);
            readings_ignored++;
            continue;
        }


        update_sensor_data(sensor, temperature, timestamp);
        readings_processed++;


        check_temperature_thresholds(sensor);
    }

    fprintf(stderr, "data manager has processed %d sensor readings\n", readings_processed);
    if (readings_ignored > 0) {
        fprintf(stderr, "data manager has ignored %d readings from invalid sensors\n", readings_ignored);
    }
}

void datamgr_free() {
    if (sensor_list != NULL) {
        dpl_free(&sensor_list, true);
        sensor_list = NULL;
    }
}

uint16_t datamgr_get_room_id(sensor_id_t sensor_id) {
    sensor_element_t *sensor = find_sensor_by_id(sensor_id);
    ERROR_HANDLER(sensor == NULL, "invalid sensor ID in datamgr_get_room_id");
    return sensor->room_id;
}

sensor_value_t datamgr_get_avg(sensor_id_t sensor_id) {
    sensor_element_t *sensor = find_sensor_by_id(sensor_id);
    ERROR_HANDLER(sensor == NULL, "invalid sensor ID in datamgr_get_avg");


    return calculate_running_avg(sensor);
}

time_t datamgr_get_last_modified(sensor_id_t sensor_id) {
    sensor_element_t *sensor = find_sensor_by_id(sensor_id);
    ERROR_HANDLER(sensor == NULL, "invalid sensor ID in datamgr_get_last_modified");
    return sensor->last_modified;
}

int datamgr_get_total_sensors() {
    if (sensor_list == NULL) return 0;
    return dpl_size(sensor_list);
}

static sensor_element_t *find_sensor_by_id(sensor_id_t sensor_id) {
    if (sensor_list == NULL) return NULL;

    int size = dpl_size(sensor_list);
    for (int i = 0; i < size; i++) {
        sensor_element_t *sensor = (sensor_element_t *)dpl_get_element_at_index(sensor_list, i);
        if (sensor != NULL && sensor->sensor_id == sensor_id) {
            return sensor;
        }
    }

    return NULL;
}


static void update_sensor_data(sensor_element_t *sensor, sensor_value_t temperature, sensor_ts_t timestamp) {
    assert(sensor != NULL);


    sensor->last_modified = timestamp;

    if (sensor->count < RUN_AVG_LENGTH) {

        sensor->temperatures[sensor->count] = temperature;
        sensor->running_sum += temperature;
        sensor->count++;
    } else {

        sensor->running_sum -= sensor->temperatures[sensor->write_index];


        sensor->temperatures[sensor->write_index] = temperature;
        sensor->running_sum += temperature;


        sensor->write_index = (sensor->write_index + 1) % RUN_AVG_LENGTH;
    }
}


static sensor_value_t calculate_running_avg(sensor_element_t *sensor) {
    assert(sensor != NULL);


    if (sensor->count < RUN_AVG_LENGTH) {
        return 0.0;
    }


    return sensor->running_sum / RUN_AVG_LENGTH;
}


static void check_temperature_thresholds(sensor_element_t *sensor) {
    assert(sensor != NULL);


    if (sensor->count < RUN_AVG_LENGTH) {
        return;
    }


    sensor_value_t avg = calculate_running_avg(sensor);


    temp_state_t current_state = TEMP_NORMAL;
    if (avg < SET_MIN_TEMP) {
        current_state = TEMP_TOO_COLD;
    } else if (avg > SET_MAX_TEMP) {
        current_state = TEMP_TOO_HOT;
    }

    //avoiding duplicates by checking previous logs
    if (current_state != sensor->previous_state) {
        if (current_state == TEMP_TOO_COLD) {

            fprintf(stderr, "sensor node %u reports it's too cold (avg temp: %.2f)\n",
                    sensor->sensor_id, avg);
        } else if (current_state == TEMP_TOO_HOT) {

            fprintf(stderr, "sensor node %u reports it's too hot (avg temp: %.2f)\n",
                    sensor->sensor_id, avg);
        } else if (sensor->previous_state != TEMP_NORMAL) {

            fprintf(stderr, "sensor node %u temperature normalized (avg temp: %.2f)\n",
                    sensor->sensor_id, avg);
        }

        sensor->previous_state = current_state;
    }
}



static void *element_copy(void *element) {
    if (element == NULL) return NULL;

    sensor_element_t *original = (sensor_element_t *)element;
    sensor_element_t *copy = malloc(sizeof(sensor_element_t));
    assert(copy != NULL);


    *copy = *original;



    return (void *)copy;
}


static void element_free(void **element) {
    if (element == NULL || *element == NULL) return;

    free(*element);
    *element = NULL;
}


static int element_compare(void *x, void *y) {
    if (x == NULL || y == NULL) return 0;

    sensor_element_t *a = (sensor_element_t *)x;
    sensor_element_t *b = (sensor_element_t *)y;

    if (a->sensor_id < b->sensor_id) return -1;
    if (a->sensor_id > b->sensor_id) return 1;
    return 0;
}