#define _GNU_SOURCE
#include "avxpos4.h"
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

static volatile uint64_t sink;
static uint64_t random_state = UINT64_C(0x7261646978353132);

static uint64_t random64(void)
{
    random_state ^= random_state << 13;
    random_state ^= random_state >> 7;
    random_state ^= random_state << 17;
    return random_state;
}

static uint64_t ns(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC_RAW, &t);
    return (uint64_t)t.tv_sec * UINT64_C(1000000000) + (uint64_t)t.tv_nsec;
}

static int open_cycles(void)
{
    struct perf_event_attr attr;
    memset(&attr, 0, sizeof(attr));
    attr.type = PERF_TYPE_HARDWARE;
    attr.size = sizeof(attr);
    attr.config = PERF_COUNT_HW_CPU_CYCLES;
    attr.disabled = 1;
    attr.exclude_kernel = 1;
    attr.exclude_hv = 1;
    attr.pinned = 1;
    attr.read_format = PERF_FORMAT_TOTAL_TIME_ENABLED | PERF_FORMAT_TOTAL_TIME_RUNNING;
    return (int)syscall(__NR_perf_event_open, &attr, 0, -1, -1, 0);
}

static void initialize(uint64_t a[4][128], uint64_t b[128], const avxpos4_kernel *k)
{
    for (unsigned stream = 0; stream < 4; ++stream) {
        for (unsigned i = 0; i < k->words; ++i)
            a[stream][i] = random64() & ((UINT64_C(1) << k->radix)-1);
        for (unsigned lane = 0; lane < k->instances; ++lane)
            for (unsigned c = 0; c < k->components; ++c)
                a[stream][avxpos4_word(k, lane, c, 7)] = 0; /* <p */
    }
    memcpy(b, a[3], k->words*sizeof(*b));
}

static void measure(const avxpos4_kernel *k, unsigned iterations, unsigned streams,
                    unsigned round, int cycles_fd)
{
    _Alignas(64) uint64_t a[4][128], b[128];
    initialize(a, b, k);
    avxpos4_fn run = k->run;
    for (unsigned n = 0; n < 256; ++n)
        run(a[n%streams], a[n%streams], b);
    uint64_t wall_start = ns();
    if (cycles_fd >= 0 && (ioctl(cycles_fd, PERF_EVENT_IOC_RESET, 0) ||
                          ioctl(cycles_fd, PERF_EVENT_IOC_ENABLE, 0))) {
        perror("enable perf counter");
        exit(1);
    }
    _mm_lfence();
    uint64_t start = __rdtsc();
    if (streams == 1) {
        for (unsigned n = 0; n < iterations; ++n)
            run(a[0], a[0], b);
    } else {
        for (unsigned n = 0; n < iterations; ++n) {
            run(a[0], a[0], b);
            run(a[1], a[1], b);
            run(a[2], a[2], b);
            run(a[3], a[3], b);
        }
    }
    unsigned aux;
    uint64_t stop = __rdtscp(&aux);
    _mm_lfence();
    if (cycles_fd >= 0 && ioctl(cycles_fd, PERF_EVENT_IOC_DISABLE, 0)) {
        perror("disable perf counter");
        exit(1);
    }
    uint64_t elapsed = ns()-wall_start;
    struct { uint64_t value, enabled, running; } counter = {0,0,0};
    if (cycles_fd >= 0 && read(cycles_fd, &counter, sizeof(counter)) != sizeof(counter)) {
        perror("read perf counter");
        exit(1);
    }
    sink ^= a[0][0] ^ a[streams-1][k->words-1];
    uint64_t calls = (uint64_t)iterations * streams;
    printf("%u,%s,%s,%u,%u,%u,%s,%s,%s,%s,%u,%" PRIu64 ",%" PRIu64 ",",
           round, k->name, streams == 1 ? "dependent" : "independent4", k->radix,
           k->vector_bits, k->instances, k->layout, k->operation, k->organization,
           k->inner, streams, calls, stop-start);
    if (cycles_fd >= 0 && counter.running == counter.enabled && counter.running != 0)
        printf("%" PRIu64, counter.value);
    printf(",%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%s,%s\n",
           elapsed, counter.enabled, counter.running, k->placement, k->implementation_kind);
}

int main(int argc, char **argv)
{
    unsigned iterations = argc > 1 ? (unsigned)strtoul(argv[1], NULL, 10) : 4096;
    unsigned rounds = argc > 2 ? (unsigned)strtoul(argv[2], NULL, 10) : 9;
    unsigned cpu = argc > 3 ? (unsigned)strtoul(argv[3], NULL, 10) : 1;
    const char *filter = argc > 4 ? argv[4] : NULL;
    if (!iterations || !rounds || cpu >= CPU_SETSIZE) return 2;
    if (!avxpos4_cpu_supports_ifma()) {
        fprintf(stderr, "SKIP: AVX-512IFMA/F/DQ/VL required\n");
        return 77;
    }
    cpu_set_t cpus;
    CPU_ZERO(&cpus);
    CPU_SET(cpu, &cpus);
    if (sched_setaffinity(0, sizeof(cpus), &cpus)) {
        perror("sched_setaffinity");
        return 1;
    }
    int fd = open_cycles();
    fprintf(stderr, "cpu=%u iterations=%u rounds=%u counter=%s compiler=%s\n", cpu,
            iterations, rounds, fd >= 0 ? "PMU cycles + TSC ticks" : "TSC ticks only", __VERSION__);
    if (fd < 0) fprintf(stderr, "perf_event_open: %s\n", strerror(errno));
    size_t *order = calloc(avxpos4_kernel_count, sizeof(*order));
    if (!order) return 1;
    size_t count = 0;
    for (size_t i = 0; i < avxpos4_kernel_count; ++i)
        if (!filter || strstr(avxpos4_kernels[i].name, filter)) order[count++] = i;
    if (!count) { free(order); if (fd >= 0) close(fd); return 2; }
    puts("round,kernel,mode,radix,vector_bits,instances,layout,operation,organization,inner,streams,calls,tsc_ticks,pmu_cycles,wall_ns,pmu_enabled_ns,pmu_running_ns,placement,implementation_kind");
    for (unsigned r = 0; r < rounds; ++r) {
        for (size_t i = count-1; i > 0; --i) {
            size_t j = random64() % (i+1), t = order[i];
            order[i] = order[j]; order[j] = t;
        }
        for (size_t i = 0; i < count; ++i) {
            const avxpos4_kernel *k = &avxpos4_kernels[order[i]];
            measure(k, iterations, r%2 ? 4 : 1, r, fd);
            measure(k, iterations, r%2 ? 1 : 4, r, fd);
        }
    }
    fprintf(stderr, "completed=%zu kernels checksum=%016" PRIx64 "\n", count, sink);
    free(order);
    if (fd >= 0) close(fd);
    return 0;
}
