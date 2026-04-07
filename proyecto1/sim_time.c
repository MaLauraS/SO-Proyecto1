#include "sim_time.h"
#include <pthread.h>
#include <stdio.h>
#include <stdarg.h>
#include <time.h>

static pthread_once_t  g_once = PTHREAD_ONCE_INIT;
static pthread_mutex_t g_log_mutex = PTHREAD_MUTEX_INITIALIZER;
static struct timespec g_t0;

static void sim_time_init_once(void) {
    clock_gettime(CLOCK_MONOTONIC, &g_t0);
}

void SimTime_Init(void) {
    pthread_once(&g_once, sim_time_init_once);
}

double SimTime_Seconds(void) {
    SimTime_Init();
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    double s = (double)(now.tv_sec - g_t0.tv_sec);
    s += (double)(now.tv_nsec - g_t0.tv_nsec) / 1e9;
    return s;
}

int SimLog_Printf(const char *fmt, ...) {
    SimTime_Init();
    pthread_mutex_lock(&g_log_mutex);

    int written = fprintf(stdout, "[t=%7.3fs] ", SimTime_Seconds());

    va_list args;
    va_start(args, fmt);
    written += vfprintf(stdout, fmt, args);
    va_end(args);

    pthread_mutex_unlock(&g_log_mutex);
    return written;
}
