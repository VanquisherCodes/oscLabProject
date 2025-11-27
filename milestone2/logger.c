//
// Created by kanishk-k on 11/14/25.
//

#include "logger.h"
#include <stdio.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <string.h>
#include <errno.h>
#include <stdbool.h>

typedef struct
{
    char msg[128];
} log_record_t;

static int pipefd[2]={-1, -1};
static pid_t logger_pid=-1;

int create_log_process()
{
    if(logger_pid>0)
    {
        return 0;
    }

    if(pipe(pipefd)==-1)
    {
        perror("pipe");
        return -1;
    }

    pid_t pid=fork();
    if(pid==-1)
    {
        perror("fork");
        close(pipefd[0]);
        close(pipefd[1]);
        pipefd[0]=pipefd[1]=-1;
        return -1;
    }

    if(pid==0)
    {
        close(pipefd[1]);
        int fd=pipefd[0];

        FILE *f=fopen("gateway.log", "a");
        if(f==NULL)
        {
            perror("fopen gateway.log");
            close(fd);
            _exit(1);
        }

        unsigned long seq=0;
        log_record_t rec;

        while(true)
        {
            ssize_t n=read(fd, &rec, sizeof(rec));

            if(n==0)
            {
                break;
            }
            if(n<0)
            {
                perror("read");
                break;
            }
            if(n!=sizeof(rec))
            {
                fprintf(stderr, "partial read: %zd bytes\n", n);
                break;
            }

            rec.msg[sizeof(rec.msg)-1]='\0';

            time_t now=time(NULL);
            struct tm *lt=localtime(&now);
            char timebuf[64];

            if(lt!=NULL && strftime(timebuf, sizeof(timebuf), "%a %b %d %H:%M:%S %Y", lt)>0)
            {
            }
            else
            {
                strncpy(timebuf, "unknown time", sizeof(timebuf)-1);
                timebuf[sizeof(timebuf)-1]='\0';
            }

            fprintf(f, "%lu - %s - %s\n", seq, timebuf, rec.msg);
            fflush(f);

            seq++;
        }

        fclose(f);
        close(fd);
        _exit(0);
    }

    logger_pid=pid;
    close(pipefd[0]);
    pipefd[0]=-1;

    return 0;
}

int write_to_log_process(char *msg)
{
    log_record_t rec;

    if(msg==NULL)
        return -1;
    if(logger_pid<=0 || pipefd[1]==-1)
        return -1;

    memset(&rec, 0, sizeof(rec));
    strncpy(rec.msg, msg, sizeof(rec.msg)-1);

    ssize_t n=write(pipefd[1], &rec, sizeof(rec));
    if(n!=sizeof(rec))
    {
        perror("write");
        return -1;
    }

    return 0;
}

int end_log_process()
{
    int status;

    if(pipefd[1]!=-1)
    {
        close(pipefd[1]);
        pipefd[1]=-1;
    }

    if(logger_pid>0)
    {
        waitpid(logger_pid, &status, 0);
        logger_pid=-1;
    }

    return 0;
}