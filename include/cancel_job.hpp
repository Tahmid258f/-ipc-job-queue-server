#ifndef CANCEL_JOB_HPP
#define CANCEL_JOB_HPP

#define CANCEL_SENT 1
#define CANCEL_NOT_RUNNING 0
#define CANCEL_NO_SERVER -1

int cancelRunningJob(int jobId);

#endif
