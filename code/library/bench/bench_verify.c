#define _GNU_SOURCE
#include "avxpos4_verify.h"
#include "avxpos4_pairing.h"
#include "../tests/verify_fixtures.h"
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

extern int avx_p1s_add_affine(const blst_p1_affine *,size_t,blst_p1_affine *);
extern int avx_verify_pk_in_g1_affine(const blst_p1_affine *,const blst_p2_affine *,const uint8_t *,size_t,const uint8_t *,size_t);
enum { SINGLE, FAV, AGGREGATE };
static const unsigned widths[]={1,2,4,8,16,32,64,128,256,512,1024};
#define WIDTH_COUNT (sizeof(widths)/sizeof(widths[0]))
typedef struct { unsigned kind,width; } Group;
static Group groups[1+2*WIDTH_COUNT];static unsigned group_count;
static verify_fixtures fixtures;
static blst_p2_affine signatures[WIDTH_COUNT][VERIFY_ROTATIONS];
static blst_p1_affine expected_pk[WIDTH_COUNT][VERIFY_ROTATIONS],output;
static volatile uint64_t sink;
static uint64_t random_state=UINT64_C(0x9051ef47ac372b6d);
static uint64_t random64(void)
{ random_state^=random_state<<13;random_state^=random_state>>7;random_state^=random_state<<17;return random_state; }
static uint64_t ns(void)
{ struct timespec t;clock_gettime(CLOCK_MONOTONIC_RAW,&t);return (uint64_t)t.tv_sec*1000000000+t.tv_nsec; }
static int open_cycles(void)
{
    struct perf_event_attr a;memset(&a,0,sizeof(a));a.type=PERF_TYPE_HARDWARE;a.size=sizeof(a);a.config=PERF_COUNT_HW_CPU_CYCLES;
    a.disabled=1;a.exclude_kernel=1;a.exclude_hv=1;a.pinned=1;a.read_format=PERF_FORMAT_TOTAL_TIME_ENABLED|PERF_FORMAT_TOTAL_TIME_RUNNING;
    return (int)syscall(__NR_perf_event_open,&a,0,-1,-1,0);
}
static int run(const Group *g,unsigned backend,unsigned batch)
{
    const blst_p1_affine *pk=fixtures.pk+batch;
    const blst_p2_affine *sig=&signatures[g->width][batch];const uint8_t *msg=fixtures.msg[batch];
    const unsigned n=widths[g->width];const size_t dl=sizeof(verify_dst)-1;
    if (g->kind==AGGREGATE) return backend?
        avxpos4_p1s_add_affine_r52(&output,pk,n):avx_p1s_add_affine(pk,n,&output);
    if (backend) {
        if (g->kind==SINGLE) return avxpos4_single_verify_pk_in_g1(pk,sig,msg,32,verify_dst,dl,NULL,0)==BLST_SUCCESS;
        return avxpos4_fast_aggregate_verify_pk_in_g1(pk,n,sig,msg,32,verify_dst,dl,NULL,0)==BLST_SUCCESS;
    }
    if (g->kind==FAV) {
        if (!avx_p1s_add_affine(pk,n,&output)) return 0;
        pk=&output;
    }
    return avx_verify_pk_in_g1_affine(pk,sig,msg,32,verify_dst,dl);
}
static int check(const Group *g,unsigned batch)
{ return g->kind!=AGGREGATE||!memcmp(&output,&expected_pk[g->width][batch],sizeof(output)); }
static void make_inputs(void)
{
    verify_make_fixtures(&fixtures);
    groups[group_count++]=(Group){SINGLE,0};
    for (unsigned w=0;w<WIDTH_COUNT;++w) {
        groups[group_count++]=(Group){FAV,w};groups[group_count++]=(Group){AGGREGATE,w};
        for (unsigned b=0;b<VERIFY_ROTATIONS;++b) {
            verify_sign(&signatures[w][b],&fixtures,b,widths[w],fixtures.msg[b],32,verify_dst,sizeof(verify_dst)-1,NULL,0);
            verify_blst_sum(&expected_pk[w][b],fixtures.pk+b,widths[w]);
            if (blst_core_verify_pk_in_g1(&expected_pk[w][b],&signatures[w][b],1,fixtures.msg[b],32,verify_dst,sizeof(verify_dst)-1,NULL,0)!=BLST_SUCCESS) abort();
        }
    }
}
static void measure(const Group *g,unsigned backend,unsigned calls,unsigned round,int fd)
{
    const unsigned n=widths[g->width];
    /* Fixed full-verification call budget, regardless of signer count: FAV
     * always has two pairing terms. Aggregation amortizes the timer separately. */
    const unsigned iterations=g->kind==AGGREGATE?(n<64?calls*64/n:calls):calls;
    unsigned ok=1;
    for (unsigned b=0;b<VERIFY_ROTATIONS;++b) { ok&=run(g,backend,b);ok&=check(g,b); }
    if (!ok) { fprintf(stderr,"FAIL precheck kind=%u n=%u backend=%u\n",g->kind,n,backend);exit(1); }
    struct { uint64_t value,enabled,running; } counter={0,0,0},prior={0,0,0};
    if (fd>=0&&read(fd,&prior,sizeof(prior))!=sizeof(prior)) { perror("PMU prior read");exit(1); }
    uint64_t wall=ns();
    if (fd>=0&&(ioctl(fd,PERF_EVENT_IOC_RESET,0)||ioctl(fd,PERF_EVENT_IOC_ENABLE,0))) { perror("PMU enable");exit(1); }
    _mm_lfence();uint64_t start=__rdtsc();
    for (unsigned i=0;i<iterations;++i) ok&=run(g,backend,i%VERIFY_ROTATIONS);
    unsigned aux;uint64_t stop=__rdtscp(&aux);_mm_lfence();
    if (fd>=0&&ioctl(fd,PERF_EVENT_IOC_DISABLE,0)) { perror("PMU disable");exit(1); }
    uint64_t elapsed=ns()-wall;
    if (fd>=0&&read(fd,&counter,sizeof(counter))!=sizeof(counter)) { perror("PMU read");exit(1); }
    /* RESET clears the count, not the cumulative enabled/running times. */
    counter.enabled-=prior.enabled;counter.running-=prior.running;
    ok&=check(g,(iterations-1)%VERIFY_ROTATIONS);sink^=ok^output.x.l[0];
    for (unsigned b=0;b<VERIFY_ROTATIONS;++b) { ok&=run(g,backend,b);ok&=check(g,b); }
    if (!ok) { fprintf(stderr,"FAIL timed/postcheck kind=%u n=%u backend=%u\n",g->kind,n,backend);exit(1); }
    const char *kind=g->kind==SINGLE?"single":g->kind==FAV?"fav":"aggregate";
    const char *organization=backend?(g->kind==AGGREGATE?"r52_complete_homogeneous":g->kind==SINGLE?"r52_hash_r48_pairing":"r52_sum_r52_hash_r48_pairing"):
        (g->kind==AGGREGATE?"r48_original_bridge":"r48_original_bridge_and_core_v2");
    printf("%u,%s_%s_n%u,%s,%u,%u,%u,%u,%" PRIu64 ",",round,kind,backend?"new":"r48",n,kind,n,backend,g->kind==AGGREGATE?0:2,iterations,stop-start);
    if (fd>=0&&counter.enabled==counter.running&&counter.running) printf("%" PRIu64,counter.value);
    printf(",%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",r384_affine,%s\n",elapsed,counter.enabled,counter.running,organization);
}
int main(int argc,char **argv)
{
    unsigned calls=argc>1?(unsigned)strtoul(argv[1],NULL,10):128,rounds=argc>2?(unsigned)strtoul(argv[2],NULL,10):7;
    unsigned cpu=argc>3?(unsigned)strtoul(argv[3],NULL,10):1;
    if (!calls||calls>100000||!rounds||rounds>1000||cpu>=CPU_SETSIZE) return 2;
    __builtin_cpu_init();if (!__builtin_cpu_supports("avx512ifma")) return 77;
    cpu_set_t cpus;CPU_ZERO(&cpus);CPU_SET(cpu,&cpus);if (sched_setaffinity(0,sizeof(cpus),&cpus)) { perror("affinity");return 1; }
    make_inputs();int fd=open_cycles();
    fprintf(stderr,"cpu=%u calls=%u rounds=%u compiler=%s counter=%s; canonical affine cached-input boundary, 32-byte messages; no extra groupchecks; original bridge/core-v2 versus R52 frontend + inherited R48 pairing\n",cpu,calls,rounds,__VERSION__,fd>=0?"PMU cycles + TSC":"TSC only");
    if (fd<0) fprintf(stderr,"perf_event_open: %s\n",strerror(errno));
    puts("round,kernel,operation,public_keys,backend,pairing_terms,calls,tsc_ticks,pmu_cycles,wall_ns,pmu_enabled_ns,pmu_running_ns,boundary,organization");
    unsigned order[1+2*WIDTH_COUNT];for (unsigned i=0;i<group_count;++i) order[i]=i;
    for (unsigned round=0;round<rounds;++round) {
        for (unsigned i=group_count-1;i>0;--i) { unsigned j=(unsigned)(random64()%(i+1)),tmp=order[i];order[i]=order[j];order[j]=tmp; }
        for (unsigned i=0;i<group_count;++i) {
            unsigned first=(round+order[i])%2;
            measure(groups+order[i],first,calls,round,fd);measure(groups+order[i],1-first,calls,round,fd);
        }
        fflush(stdout);fprintf(stderr,"round %u/%u complete\n",round+1,rounds);
    }
    fprintf(stderr,"PASS %u independently signed and BLST-verified fixtures; every backend/rotation checked before and after timing; all timed verify results checked; %u kernels checksum=%016" PRIx64 "\n",(unsigned)WIDTH_COUNT*VERIFY_ROTATIONS,2*group_count,sink);
    if (fd>=0) close(fd);
    return 0;
}
