#ifndef AVXPOS4_BACKEND_TIMER_H
#define AVXPOS4_BACKEND_TIMER_H
#include <errno.h>
#include <inttypes.h>
#include <linux/perf_event.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>
#include <x86intrin.h>
typedef struct { uint64_t cycles,enabled,running; } backend_counter;
typedef struct { uint64_t wall,tsc;backend_counter before; } backend_timer;
static uint64_t backend_ns(void)
{ struct timespec t;clock_gettime(CLOCK_MONOTONIC_RAW,&t);return (uint64_t)t.tv_sec*1000000000+t.tv_nsec; }
static int backend_open_cycles(void)
{
    struct perf_event_attr a;memset(&a,0,sizeof(a));a.type=PERF_TYPE_HARDWARE;a.size=sizeof(a);a.config=PERF_COUNT_HW_CPU_CYCLES;
    a.disabled=1;a.exclude_kernel=1;a.exclude_hv=1;a.pinned=1;a.read_format=PERF_FORMAT_TOTAL_TIME_ENABLED|PERF_FORMAT_TOTAL_TIME_RUNNING;
    int fd=(int)syscall(__NR_perf_event_open,&a,0,-1,-1,0);if (fd<0) {perror("PMU");exit(1);}return fd;
}
static void backend_pin(void)
{ cpu_set_t cpus;CPU_ZERO(&cpus);CPU_SET(1,&cpus);if (sched_setaffinity(0,sizeof(cpus),&cpus)) {perror("affinity");exit(1);} }
static backend_timer backend_start(int fd)
{
    backend_timer t;if (read(fd,&t.before,sizeof(t.before))!=sizeof(t.before)) abort();t.wall=backend_ns();
    if (ioctl(fd,PERF_EVENT_IOC_RESET,0)||ioctl(fd,PERF_EVENT_IOC_ENABLE,0)) abort();
    _mm_lfence();t.tsc=__rdtsc();return t;
}
static inline void backend_stop(int fd,const backend_timer *t)
{
    unsigned aux;uint64_t ticks=__rdtscp(&aux)-t->tsc;_mm_lfence();if (ioctl(fd,PERF_EVENT_IOC_DISABLE,0)) abort();
    uint64_t wall=backend_ns()-t->wall;backend_counter c;if (read(fd,&c,sizeof(c))!=sizeof(c)) abort();
    c.enabled-=t->before.enabled;c.running-=t->before.running;
    if (!c.running || c.running!=c.enabled) {fprintf(stderr,"FAIL PMU scheduling\n");exit(1);}
    printf("%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 "\n",ticks,c.cycles,wall,c.enabled,c.running);
}
#endif
