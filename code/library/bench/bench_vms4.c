#define _GNU_SOURCE
#include "avxpos4_vms4.h"
#include "avxpos4_pairing.h"
#include "vms8_prefrontend4.h"
#include "../tests/vms8_fixtures.h"
#include <errno.h>
#include <inttypes.h>
#include <linux/perf_event.h>
#include <sched.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>
#include <x86intrin.h>
static const unsigned sizes[]={3,4,5,6,8,11,12,16,19,20,64};
static vms8_fixtures fixtures;
static volatile uint64_t sink;
static uint64_t random_state=UINT64_C(0x4729451054e8731f);
static uint64_t random64(void) { random_state^=random_state<<13;random_state^=random_state>>7;random_state^=random_state<<17;return random_state; }
static uint64_t ns(void)
{ struct timespec t;clock_gettime(CLOCK_MONOTONIC_RAW,&t);return (uint64_t)t.tv_sec*1000000000+t.tv_nsec; }
static int open_cycles(void)
{
    struct perf_event_attr a;memset(&a,0,sizeof(a));a.type=PERF_TYPE_HARDWARE;a.size=sizeof(a);a.config=PERF_COUNT_HW_CPU_CYCLES;
    a.disabled=1;a.exclude_kernel=1;a.exclude_hv=1;a.pinned=1;a.read_format=PERF_FORMAT_TOTAL_TIME_ENABLED|PERF_FORMAT_TOTAL_TIME_RUNNING;
    return (int)syscall(__NR_perf_event_open,&a,0,-1,-1,0);
}

static int run(unsigned route,unsigned n,unsigned pk_check)
{
    blst_pairing *ctx=vms8_context();BLST_ERROR ret;int valid;
    if (route==0) {
        ret=avxpos4_vms8_prefrontend4_accumulate(ctx,fixtures.pk,pk_check,fixtures.sig[0],1,fixtures.msg[0],fixtures.scalar[0],n);
        avxpos4_vms8_prefrontend4_commit(ctx);valid=avxpos4_vms8_prefrontend4_finalverify(ctx);
    } else if (route==1) {
        ret=avxpos4_vms8_accumulate(ctx,fixtures.pk,pk_check,fixtures.sig[0],1,fixtures.msg[0],fixtures.scalar[0],n);
        avxpos4_vms8_commit(ctx);valid=avxpos4_vms8_finalverify(ctx);
    } else {
        ret=avxpos4_vms4_accumulate(ctx,fixtures.pk,pk_check,fixtures.sig[0],1,fixtures.msg[0],fixtures.scalar[0],n);
        avxpos4_vms4_commit(ctx);valid=avxpos4_vms4_finalverify(ctx);
    }
    free(ctx);return ret==BLST_SUCCESS&&valid;
}
static void measure(unsigned route,unsigned n,unsigned pk_check,unsigned calls,unsigned round,int fd)
{
    unsigned ok=1;for (unsigned j=0;j<3;++j) ok&=run(route,n,pk_check);
    if (!ok) abort();
    struct { uint64_t value,enabled,running; } counter={0,0,0},prior={0,0,0};
    if (read(fd,&prior,sizeof(prior))!=sizeof(prior)) abort();
    uint64_t wall=ns();if (ioctl(fd,PERF_EVENT_IOC_RESET,0)||ioctl(fd,PERF_EVENT_IOC_ENABLE,0)) abort();
    _mm_lfence();uint64_t start=__rdtsc();
    for (unsigned j=0;j<calls;++j) ok&=run(route,n,pk_check);
    unsigned aux;uint64_t stop=__rdtscp(&aux);_mm_lfence();
    if (ioctl(fd,PERF_EVENT_IOC_DISABLE,0)) abort();
    uint64_t elapsed=ns()-wall;
    if (read(fd,&counter,sizeof(counter))!=sizeof(counter)) abort();
    counter.enabled-=prior.enabled;counter.running-=prior.running;sink^=ok;
    for (unsigned j=0;j<3;++j) ok&=run(route,n,pk_check);
    if (!ok||counter.enabled!=counter.running||!counter.running) { fprintf(stderr,"FAIL route=%u n=%u pk=%u\n",route,n,pk_check);exit(1); }
    const char *name=route==0?"prior_mixed":route==1?"new_mixed":"new_vms4";
    printf("%u,%s_n%u_pk%u,%s,%u,%u,1,%u,%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 "\n",round,name,n,pk_check,name,n,pk_check,calls,stop-start,counter.value,elapsed,counter.enabled,counter.running);
}
int main(int argc,char **argv)
{
    unsigned budget=argc>1?(unsigned)strtoul(argv[1],NULL,10):1024,rounds=argc>2?(unsigned)strtoul(argv[2],NULL,10):7;
    if (!budget||!rounds) return 2;
    __builtin_cpu_init();if (!__builtin_cpu_supports("avx512ifma")) return 77;
    cpu_set_t cpus;CPU_ZERO(&cpus);CPU_SET(1,&cpus);if (sched_setaffinity(0,sizeof(cpus),&cpus)) return 1;
    vms8_make_fixtures(&fixtures);
    for (unsigned i=0;i<VMS8_FIXTURE_COUNT;++i) {
        blst_p2_affine sig;if (blst_p2_uncompress(&sig,fixtures.sig[i])) abort();
        if (blst_core_verify_pk_in_g1(fixtures.pk+i,&sig,1,fixtures.msg[i],32,vms8_dst,sizeof(vms8_dst)-1,NULL,0)) abort();
    }
    int fd=open_cycles();if (fd<0) { perror("PMU");return 1; }
    fprintf(stderr,"cpu=1 budget=%u useful messages/sample rounds=%u GCC=%s; prior mixed vs new mixed vs fixed4 frontend, same inherited R48 pairing; full C context allocation/decode/check/hash/pmul/sum/commit/finalverify included; cached input, no pairing initialization\n",budget,rounds,__VERSION__);
    puts("round,kernel,route,n,pk_groupcheck,sig_groupcheck,calls,tsc_ticks,pmu_cycles,wall_ns,pmu_enabled_ns,pmu_running_ns");
    unsigned groups[2*sizeof(sizes)/sizeof(sizes[0])],count=sizeof(groups)/sizeof(groups[0]);
    for (unsigned i=0;i<count;++i) groups[i]=i;
    for (unsigned round=0;round<rounds;++round) {
        for (unsigned i=count-1;i>0;--i) { unsigned j=(unsigned)(random64()%(i+1)),t=groups[i];groups[i]=groups[j];groups[j]=t; }
        for (unsigned i=0;i<count;++i) {
            unsigned n=sizes[groups[i]/2],pk=groups[i]%2,calls=(budget+n-1)/n;
            unsigned order[3]={0,1,2};for (unsigned j=2;j>0;--j) { unsigned q=(unsigned)(random64()%(j+1)),t=order[j];order[j]=order[q];order[q]=t; }
            for (unsigned j=0;j<3;++j) measure(order[j],n,pk,calls,round,fd);
        }
        fflush(stdout);fprintf(stderr,"round %u/%u complete\n",round+1,rounds);
    }
    fprintf(stderr,"PASS all %u scalar BLST signatures and all timed verification results; checksum=%016" PRIx64 "\n",VMS8_FIXTURE_COUNT,sink);close(fd);return 0;
}
