#define _GNU_SOURCE
#include "../tests/pmul1_oracle.h"
#include "../tests/vms8_fixtures.h"
#include "../tests/hash8_oracle.h"
#include "avxpos4_hash1.h"
#include "avxpos4_frontend1.h"
#include "avxpos4_frontend2.h"
#include "avxpos4_pmul2.h"
#include "avxpos4_subgroup1.h"
#include "../src/hash1_internal.h"
#include "../src/frontend1_compat.h"
#include "vms8_prefrontend1.h"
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
/* All variants count ONE useful input, including padded two-point controls. */
enum {SG1,SG2,HASH,BACKEND,PM1,PM2};
enum {LEGACY,NEW,SCALAR,PAD2,STRICT};
typedef struct { char name[64];unsigned op,backend,phase,window,scan; } Kernel;
static Kernel kernels[80];static unsigned count;
static vms8_fixtures fixtures;
static blst_p1_affine a1[8][2];static blst_p2_affine a2[8][2];
static const unsigned char *scalar[8][2];
static p8_oracle expected[2][8];static blst_p2 expected_hash[8],eprime[8];
static uint64_t native[2][8][64],hash_native[8][64],native_out[64];
static blst_p1 out1[2];static blst_p2 out2[2];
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
    if (op==SG1) {
        if (!k->phase) return avxpos4_r52_g1_jac1_subgroup((const void *)native[0][b]);
        if (v==LEGACY) return avxpos4_p1_affine_groupcheck1_reference(a1[b]);
        if (v==NEW) return avxpos4_p1_affine_groupcheck1_compat(a1[b]);
        if (v==STRICT) return avxpos4_p1_affine_groupcheck1(a1[b]);
        if (v==PAD2) return avxpos4_p1_affines_groupcheck_batch2(a1[b],1);
        blst_p1 p;blst_p1_from_affine(&p,a1[b]);return blst_p1_in_g1(&p);
    }
    if (op==SG2) {
        if (!k->phase) return avxpos4_r52_g2_jac1_subgroup((const void *)native[1][b]);
        if (v==LEGACY) return avxpos4_p2_affine_groupcheck1_reference(a2[b]);
        if (v==NEW) return avxpos4_p2_affine_groupcheck1_compat(a2[b]);
        if (v==STRICT) return avxpos4_p2_affine_groupcheck1(a2[b]);
        if (v==PAD2) return avxpos4_p2_affines_groupcheck_batch2(a2[b],1);
        blst_p2 p;blst_p2_from_affine(&p,a2[b]);return blst_p2_in_g2(&p);
    }
    if (op==HASH) {
        if (v==LEGACY) hash_to_g2_vec(out2,fixtures.msg[b],32,vms8_dst,sizeof(vms8_dst)-1,NULL,0);
        else if (v==NEW) avxpos4_hash_to_g2_1x(out2,fixtures.msg[b],32,vms8_dst,sizeof(vms8_dst)-1,NULL,0);
        else blst_hash_to_g2(out2,fixtures.msg[b],32,vms8_dst,sizeof(vms8_dst)-1,NULL,0);
        return 1;
    }
    if (op==BACKEND) {
        if (!k->phase) {
            avxpos4_r52_g2_isogeny1((void *)native_out,(const void *)hash_native[b],1);
            avxpos4_r52_g2_clear_cofactor1((void *)native_out,(const void *)native_out);
        } else if (v==NEW) avxpos4_g2_hash_backend1(out2,eprime+b);
        else if (v==LEGACY) {
            pointe2_2x2x2w p;isogeny_map_to_e2_vec_v1(&p,eprime+b);clear_cofactor_vec(&p,&p);vec2x2x2_to_p2(out2,p.xy,p.zz);
        } else { h8_iso(out2,eprime+b);h8_clear(out2,out2); }
        return 1;
    }
    unsigned group=op==PM1?1:2;
    void *out=group==1?(void *)out1:(void *)out2;
    const void *in=group==1?(const void *)a1[b]:(const void *)a2[b];
    if (k->phase==0) return !pm1_native(native_out,native[group-1][b],group,scalar[b][0],64,k->window,k->scan);
    if (v==LEGACY) {
        if (group==1) avxpos4_p1_affine_pmul1_reference(out,in,scalar[b][0],64);
        else avxpos4_p2_affine_pmul1_reference(out,in,scalar[b][0],64);
        return 1;
    }
    if (v==PAD2) return group==1?!avxpos4_p1_affine_pmul2(out1,a1[b],scalar[b],64):!avxpos4_p2_affine_pmul2(out2,a2[b],scalar[b],64);
    if (v==NEW && k->phase==2) {
        if (group==1) avxpos4_p1_affine_pmul1_compat(out,in,scalar[b][0],64);
        else avxpos4_p2_affine_pmul1_compat(out,in,scalar[b][0],64);
        return 1;
    }
    return !pm1_boundary(out,in,group,scalar[b][0],64,k->window,k->scan);
}
static int check(const Kernel *k,unsigned b)
{
    if (k->op==SG1||k->op==SG2) return 1;
    if (k->op==HASH||k->op==BACKEND) {
        if (!k->phase) {
            p8_oracle got;p1_unpack(&got,native_out,avxpos4_point1_select(2,"jacobian","add"));
            return blst_p2_is_equal(&got.p2,expected_hash+b);
        }
        return blst_p2_is_equal(out2,expected_hash+b);
    }
    unsigned group=k->op==PM1?1:2;p8_oracle got;
    if (!k->phase) p1_unpack(&got,native_out,avxpos4_point1_select(group,"jacobian","add"));
    else if (group==1) got.p1=out1[0];else got.p2=out2[0];
    return p8_equal(&got,&expected[group-1][b],group);
}
static void setup(void)
{
    (void)vms8_context;vms8_make_fixtures(&fixtures);
    for (unsigned b=0;b<8;++b) {
        p8_oracle point[2];a1[b][0]=fixtures.pk[b];
        if (blst_p2_uncompress(&a2[b][0],fixtures.sig[b])) abort();
        scalar[b][0]=fixtures.scalar[b];scalar[b][1]=NULL;
        blst_p1_from_affine(&point[0].p1,a1[b]);blst_p2_from_affine(&point[1].p2,a2[b]);
        for (unsigned g=0;g<2;++g) {
            pm8_slow(&expected[g][b],&point[g],g+1,scalar[b][0],64);
            p1_pack(native[g][b],point+g,avxpos4_point1_select(g+1,"jacobian","add"),31+b);
        }
        blst_hash_to_g2(expected_hash+b,fixtures.msg[b],32,vms8_dst,sizeof(vms8_dst)-1,NULL,0);
        avxpos4_g2_hash_to_eprime1(eprime+b,fixtures.msg[b],32,vms8_dst,sizeof(vms8_dst)-1,NULL,0);
        p8_oracle p;p.p2=eprime[b];p1_pack(hash_native[b],&p,avxpos4_point1_select(2,"jacobian","add"),31+b);
    }
    const char *backends[]={"legacy","r52_compat","blst","r52_2pad","r52_strict"};
    for (unsigned g=1;g<=2;++g) {
        char name[64];
        for (unsigned v=0;v<5;++v) { snprintf(name,sizeof(name),"subgroup_g%u_%s",g,backends[v]);add(name,g==1?SG1:SG2,v,1,0,0); }
        snprintf(name,sizeof(name),"subgroup_g%u_native",g);add(name,g==1?SG1:SG2,NEW,0,0,0);
    }
    for (unsigned v=0;v<3;++v) {
        char name[64];snprintf(name,sizeof(name),"hash_%s",backends[v]);add(name,HASH,v,1,0,0);
        snprintf(name,sizeof(name),"hash_backend_%s",backends[v]);add(name,BACKEND,v,1,0,0);
    }
    add("hash_backend_native",BACKEND,NEW,0,0,0);
    for (unsigned g=1;g<=2;++g) {
        unsigned op=g==1?PM1:PM2;char name[64];
        for (unsigned phase=0;phase<2;++phase) {
            for (unsigned w=3;w<=5;++w) for (unsigned scan=0;scan<2;++scan) {
                snprintf(name,sizeof(name),"pmul_g%u_%s_w%u_s%u",g,phase?"boundary":"native",w,scan);add(name,op,NEW,phase,w,scan);
            }
            snprintf(name,sizeof(name),"pmul_g%u_%s_default",g,phase?"boundary":"native");add(name,op,NEW,phase,0,0);
        }
        for (unsigned v=0;v<4;++v) if (v!=SCALAR) {
            snprintf(name,sizeof(name),"pmul_g%u_%s",g,backends[v]);add(name,op,v,2,0,0);
        }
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
    printf("%u,%s,%u,%u,%u,%u,%u,%u,1,%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 "\n",round,k->name,k->op,k->backend,k->phase,k->window,k->scan,calls,stop-start,counter.value,elapsed,counter.enabled,counter.running);
}
int main(int argc,char **argv)
{
    unsigned calls=argc>1?(unsigned)strtoul(argv[1],NULL,10):1024,rounds=argc>2?(unsigned)strtoul(argv[2],NULL,10):7;
    if (!calls||!rounds) return 2;
    if (!avxpos4_cpu_supports_ifma()) return 77;
    cpu_set_t cpus;CPU_ZERO(&cpus);CPU_SET(1,&cpus);if (sched_setaffinity(0,sizeof(cpus),&cpus)) return 1;
    setup();int fd=open_cycles();if (fd<0) { perror("PMU");return 1; }
    fprintf(stderr,"cpu=1 calls=%u rounds=%u GCC=%s; one useful input, 8 cached rotations, scalar XMD, pmul64; PMU enabled/running deltas required\n",calls,rounds,__VERSION__);
    puts("round,kernel,operation,backend,boundary,window,scan,calls,useful_inputs,tsc_ticks,pmu_cycles,wall_ns,pmu_enabled_ns,pmu_running_ns");
    /* Each operation group is measured together; rotate/reverse its controls per round. */
    for (unsigned round=0;round<rounds;++round) {
        for (unsigned op=0;op<=PM2;++op) {
            unsigned order[80],n=0;for (unsigned j=0;j<count;++j) if (kernels[j].op==op) order[n++]=j;
            for (unsigned i=n-1;i>0;--i) { unsigned j=(unsigned)(random64()%(i+1)),t=order[i];order[i]=order[j];order[j]=t; }
            for (unsigned i=0;i<n;++i) measure(kernels+order[i],calls,round,fd);
        }
        fflush(stdout);fprintf(stderr,"round %u/%u complete\n",round+1,rounds);
    }
    fprintf(stderr,"PASS %u kernels, all 8 rotations compared before/after every sample; checksum=%016" PRIx64 "\n",count,sink);close(fd);return 0;
}
