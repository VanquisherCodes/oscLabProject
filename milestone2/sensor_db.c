//
// Created by kanishk-k on 11/16/25.
//

#include "sensor_db.h"
#include "logger.h"
#include <stdbool.h>
#include <stdio.h>
#include <sys/stat.h>
#include <errno.h>

static int db_open_count=0;

FILE * open_db(char * filename, bool append)
{
    struct stat st;
    int exists;
    FILE *f;

    if(filename==NULL)
        return NULL;

    if(db_open_count==0)
    {
        if(create_log_process()!=0)
        {
            fprintf(stderr, "failed to create log process\n");
            return NULL;
        }
    }

    exists=(stat(filename, &st)==0);

    f=fopen(filename, append ? "a" : "w");
    if(f==NULL)
    {
        write_to_log_process("failed to open CSV file");
        return NULL;
    }

    db_open_count++;

    if(!append || !exists)
    {
        write_to_log_process("new CSV file created");
    }
    else
    {
        write_to_log_process("existing CSV file opened");
    }

    return f;
}

int insert_sensor(FILE * f, sensor_id_t id, sensor_value_t value, sensor_ts_t ts)
{
    int result;

    if(f==NULL)
    {
        write_to_log_process("insert failed due to NULL file pointer");
        return -1;
    }

    result=fprintf(f, "%u, %lf, %ld\n", id, value, ts);

    if(result<0)
    {
        write_to_log_process("could not write sensor data to CSV");
        return -1;
    }

    fflush(f);
    write_to_log_process("data insertion successful");
    return 0;
}

int close_db(FILE * f)
{
    int res;

    if(f==NULL)
    {
        write_to_log_process("close failed due to NULL file pointer");
        return -1;
    }

    res=fclose(f);
    if(res!=0)
    {
        write_to_log_process("error while closing CSV file");
    }
    else
    {
        write_to_log_process("CSV file closed");
    }

    db_open_count--;
    if(db_open_count<0)
    {
        db_open_count=0;
    }

    if(db_open_count==0)
    {
        end_log_process();
    }

    return res;
}