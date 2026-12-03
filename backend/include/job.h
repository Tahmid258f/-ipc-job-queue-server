#ifndef JOB_H
#define JOB_H

struct JobMessage
{
    long messageType;

    int jobId;
    int priority;
    int value;

    char jobName[100];
    char jobType[30];
};

#endif