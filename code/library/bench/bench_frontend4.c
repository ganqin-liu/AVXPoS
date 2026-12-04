#define _GNU_SOURCE
#include "../tests/pmul4_oracle.h"
#include "../tests/vms8_fixtures.h"
#include "avxpos4_hash4.h"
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
extern uint64_t blst_p2s_uncompress_batch4_v4x(blst_p2_affine *,const uint8_t *,size_t);
extern uint64_t p1_affines_groupcheck_batch8_vec(const blst_p1_affine *,size_t);
extern uint64_t p2_affines_groupcheck_batch8_vec(const blst_p2_affine *,size_t);
/* All timings count four useful inputs, including explicitly padded 8x controls. */
enum {DECODE,SG1,SG2,HASH,PM1,PM2,SUM};
typedef struct { char name[64];unsigned op,backend,phase,window,scan; } Kernel;
static Kernel kernels[80];static unsigned count;
static vms8_fixtures fixtures;
static blst_p1_affine a1[8][8];static blst_p2_affine a2[8][8];
static const unsigned char *msg[8][8],*scalar[8][8];static size_t lengths[8];
static p8_oracle expected[2][8][4];static blst_p2 expected_hash[8][4],expected_sum[8];
static uint64_t native[2][8][192],native_out[192];static blst_p1 out1[8];static blst_p2 out2[8];static blst_p2_affine decoded[8];
static volatile uint64_t sink;
static uint64_t random_state=UINT64_C(0xf09538af19270213);
static uint64_t random64(void) { random_state^=random_state<<13;random_state^=random_state>>7;random_state^=random_state<<17;return random_state; }
static uint64_t ns(void)
{ struct timespec t;clock_gettime(CLOCK_MONOTONIC_RAW,&t);return (uint64_t)t.tv_sec*1000000000+t.tv_nsec; }
static int open_cycles(void)
{
    struct perf_event_attr a;memset(&a,0,sizeof(a));a.type=PERF_TYPE_HARDWARE;a.size=sizeof(a);a.config=PERF_COUNT_HW_CPU_CYCLES;
    a.disabled=1;a.exclude_kernel=1;a.exclude_hv=1;a.pinned=1;a.read_format=PERF_FORMAT_TOTAL_TIME_ENABLED|PERF_FORMAT_TOTAL_TIME_RUNNING;
    return (int)syscall(__NR_perf_event_open,&a,0,-1,-1,0);
}

static void add(const char *name,unsigned op,unsigned backend,unsigned phase,unsigned window,unsigned scan)
{ Kernel *k=kernels+count++;snprintf(k->name,sizeof(k->name),"%s",name);k->op=op;k->backend=backend;k->phase=phase;k->window=window;k->scan=scan; }
static int run(const Kernel *k,unsigned b)
{
    unsigned op=k->op,v=k->backend;
    if (op==DECODE) return v==0?blst_p2s_uncompress_batch4_v4x(decoded,fixtures.sig[b],4):v==1?
        avxpos4_p2s_uncompress_batch4_v4x(decoded,fixtures.sig[b],4):avxpos4_p2s_uncompress_batch8_v8x(decoded,fixtures.sig[b],4);
    if (op==SG1) return v==0?p1_affines_groupcheck_batch8_vec(a1[b],4):v==1?
        avxpos4_p1_affines_groupcheck_batch4(a1[b],4):avxpos4_p1_affines_groupcheck_batch8(a1[b],4);
    if (op==SG2) return v==0?p2_affines_groupcheck_batch8_vec(a2[b],4):v==1?
        avxpos4_p2_affines_groupcheck_batch4(a2[b],4):avxpos4_p2_affines_groupcheck_batch8(a2[b],4);
    if (op==HASH) {
        if (!v) hash_to_g2_4x(out2,msg[b],lengths,vms8_dst,sizeof(vms8_dst)-1,NULL,NULL);
        else if (v==1) avxpos4_hash_to_g2_4x(out2,msg[b],lengths,vms8_dst,sizeof(vms8_dst)-1,NULL,NULL);
        else avxpos4_hash_to_g2_8x(out2,msg[b],lengths,vms8_dst,sizeof(vms8_dst)-1,NULL,NULL);
        return 1;
    }
    unsigned group=op==PM1?1:2;
    void *out=group==1?(void *)out1:(void *)out2;
    const void *in=group==1?(const void *)a1[b]:(const void *)a2[b];
    if (op==SUM) {
        if (v==1) return !avxpos4_p2_affine_pmul_sum4_mode(out2,a2[b],scalar[b],64,k->window,k->scan);
        if (pm4_boundary(out2,in,2,scalar[b],64,k->window,k->scan)) return 0;
        for (unsigned i=1;i<4;++i) blst_p2_add_or_double(out2,out2,out2+i,NULL);
        return 1;
    }
    if (k->phase==0) return !pm4_native(native_out,native[group-1][b],group,scalar[b],64,k->window,k->scan);
    if (v==0) { pm4_old_boundary(out,in,group,scalar[b],64);return 1; }
    if (v==2) return group==1?!avxpos4_p1_affine_pmul8(out1,a1[b],scalar[b],64):!avxpos4_p2_affine_pmul8(out2,a2[b],scalar[b],64);
    return !pm4_boundary(out,in,group,scalar[b],64,k->window,k->scan);
}
static int check(const Kernel *k,unsigned b)
{
    if (k->op==DECODE) return !memcmp(decoded,a2[b],4*sizeof(decoded[0]));
    if (k->op==SG1||k->op==SG2) return 1;
    if (k->op==SUM) return blst_p2_is_equal(out2,expected_sum+b);
    if (k->op==HASH) { for (unsigned lane=0;lane<4;++lane) if (!blst_p2_is_equal(out2+lane,expected_hash[b]+lane)) return 0;return 1; }
    unsigned group=k->op==PM1?1:2;p8_oracle got[4];
    if (k->phase==0) p4_unpack(got,native_out,avxpos4_point4_select(group,"jacobian","add"));
    else for (unsigned lane=0;lane<4;++lane) { if (group==1) got[lane].p1=out1[lane];else got[lane].p2=out2[lane]; }
    for (unsigned lane=0;lane<4;++lane) if (!p8_equal(got+lane,&expected[group-1][b][lane],group)) return 0;
    return 1;
}
static void setup(void)
{
    (void)vms8_context;vms8_make_fixtures(&fixtures);for (unsigned i=0;i<8;++i) lengths[i]=32;
    for (unsigned b=0;b<8;++b) {
        p8_oracle point[2][4];
        for (unsigned lane=0;lane<8;++lane) {
            unsigned ix=b+lane%4;a1[b][lane]=fixtures.pk[ix];
            if (blst_p2_uncompress(&a2[b][lane],fixtures.sig[ix])) abort();
            msg[b][lane]=fixtures.msg[ix];scalar[b][lane]=fixtures.scalar[ix];
            if (lane>=4) continue;
            blst_p1_from_affine(&point[0][lane].p1,&a1[b][lane]);blst_p2_from_affine(&point[1][lane].p2,&a2[b][lane]);
            for (unsigned g=0;g<2;++g) pm8_slow(&expected[g][b][lane],&point[g][lane],g+1,scalar[b][lane],64);
            blst_hash_to_g2(&expected_hash[b][lane],msg[b][lane],32,vms8_dst,sizeof(vms8_dst)-1,NULL,0);
            blst_p2_add_or_double(expected_sum+b,expected_sum+b,&expected[1][b][lane].p2,NULL);
        }
        for (unsigned g=0;g<2;++g) p4_pack(native[g][b],point[g],avxpos4_point4_select(g+1,"jacobian","add"),31+b);
    }
    const char *names[]={"decode","subgroup_g1","subgroup_g2","hash"};const char *backends[]={"r48_4","r52_4","r52_8pad"};
    for (unsigned op=0;op<4;++op) for (unsigned v=0;v<3;++v) { char name[64];snprintf(name,sizeof(name),"%s_%s",names[op],backends[v]);add(name,op,v,1,0,0); }
    for (unsigned g=1;g<=2;++g) for (unsigned phase=0;phase<2;++phase) for (unsigned w=4;w<=5;++w) for (unsigned scan=0;scan<2;++scan) {
        char name[64];snprintf(name,sizeof(name),"pmul_g%u_%s_w%u_s%u",g,phase?"boundary":"native",w,scan);add(name,g==1?PM1:PM2,1,phase,w,scan);
    }
    for (unsigned g=1;g<=2;++g) for (unsigned v=0;v<3;v+=2) { char name[64];snprintf(name,sizeof(name),"pmul_g%u_%s",g,backends[v]);add(name,g==1?PM1:PM2,v,1,0,0); }
    for (unsigned w=4;w<=5;++w) for (unsigned scan=0;scan<2;++scan) for (unsigned v=0;v<2;++v) {
        char name[64];snprintf(name,sizeof(name),"sum_%s_w%u_s%u",v?"fused":"materialized",w,scan);add(name,SUM,v,1,w,scan);
    }
}
static void measure(const Kernel *k,unsigned calls,unsigned round,int fd)
{
    unsigned ok=1;for (unsigned b=0;b<8;++b) { ok&=run(k,b);ok&=check(k,b); }
    if (!ok) { fprintf(stderr,"FAIL precheck %s\n",k->name);exit(1); }
    struct { uint64_t value,enabled,running; } counter={0,0,0},prior={0,0,0};
    if (read(fd,&prior,sizeof(prior))!=sizeof(prior)) abort();
    uint64_t wall=ns();if (ioctl(fd,PERF_EVENT_IOC_RESET,0)||ioctl(fd,PERF_EVENT_IOC_ENABLE,0)) abort();
    _mm_lfence();uint64_t start=__rdtsc();
    for (unsigned i=0;i<calls;++i) ok&=run(k,i%8);
    unsigned aux;uint64_t stop=__rdtscp(&aux);_mm_lfence();
    if (ioctl(fd,PERF_EVENT_IOC_DISABLE,0)) abort();
    uint64_t elapsed=ns()-wall;
    if (read(fd,&counter,sizeof(counter))!=sizeof(counter)) abort();
    counter.enabled-=prior.enabled;counter.running-=prior.running;
    ok&=check(k,(calls-1)%8);sink^=ok^out2[0].x.fp[0].l[0]^native_out[0];
    for (unsigned b=0;b<8;++b) { ok&=run(k,b);ok&=check(k,b); }
    if (!ok||counter.enabled!=counter.running||!counter.running) { fprintf(stderr,"FAIL timed/PMU %s\n",k->name);exit(1); }
    printf("%u,%s,%u,%u,%u,%u,%u,%u,4,%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 "\n",round,k->name,k->op,k->backend,k->phase,k->window,k->scan,calls,stop-start,counter.value,elapsed,counter.enabled,counter.running);
}
int main(int argc,char **argv)
{
    unsigned calls=argc>1?(unsigned)strtoul(argv[1],NULL,10):1024,rounds=argc>2?(unsigned)strtoul(argv[2],NULL,10):7;
    if (!calls||!rounds) return 2;
    if (!avxpos4_cpu_supports_ifma()) return 77;
    cpu_set_t cpus;CPU_ZERO(&cpus);CPU_SET(1,&cpus);if (sched_setaffinity(0,sizeof(cpus),&cpus)) return 1;
    setup();int fd=open_cycles();if (fd<0) { perror("PMU");return 1; }
    fprintf(stderr,"cpu=1 calls=%u rounds=%u GCC=%s; four useful inputs, 8 cached rotations, scalar XMD, pmul64; PMU enabled/running deltas required\n",calls,rounds,__VERSION__);
    puts("round,kernel,operation,backend,boundary,window,scan,calls,useful_inputs,tsc_ticks,pmu_cycles,wall_ns,pmu_enabled_ns,pmu_running_ns");
    /* Each operation group is measured together; rotate/reverse its controls per round. */
    for (unsigned round=0;round<rounds;++round) {
        for (unsigned op=0;op<=SUM;++op) {
            unsigned order[80],n=0;for (unsigned j=0;j<count;++j) if (kernels[j].op==op) order[n++]=j;
            for (unsigned i=n-1;i>0;--i) { unsigned j=(unsigned)(random64()%(i+1)),t=order[i];order[i]=order[j];order[j]=t; }
            for (unsigned i=0;i<n;++i) measure(kernels+order[i],calls,round,fd);
        }
        fflush(stdout);fprintf(stderr,"round %u/%u complete\n",round+1,rounds);
    }
    fprintf(stderr,"PASS %u kernels, all 8 rotations compared before/after every sample; checksum=%016" PRIx64 "\n",count,sink);close(fd);return 0;
}
