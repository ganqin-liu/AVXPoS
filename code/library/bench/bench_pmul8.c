#define _GNU_SOURCE
#include "../tests/pmul8_oracle.h"
#include "../tests/vms8_fixtures.h"
#include "vms8_prepmul.h"
#include "vms8_premiller.h"
#include <errno.h>
#include <inttypes.h>
#include <linux/perf_event.h>
#include <sched.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>
#include <x86intrin.h>


enum { NATIVE, BOUNDARY, VMS };
typedef struct { const char *name;unsigned kind,group,radix,window,mode,pk_check; } entry;
static const entry entries[]={
    {"pmul8_g1_native_r48_w5",NATIVE,1,48,5,0,0},
    {"pmul8_g1_native_r52_w3",NATIVE,1,52,3,0,0},
    {"pmul8_g1_native_r52_w4",NATIVE,1,52,4,0,0},
    {"pmul8_g1_native_r52_w5",NATIVE,1,52,5,0,0},
    {"pmul8_g1_native_r52_w6",NATIVE,1,52,6,0,0},
    {"pmul8_g1_native_r52_selected",NATIVE,1,52,0,0,0},
    {"pmul8_g1_boundary_r48",BOUNDARY,1,48,0,0,0},
    {"pmul8_g1_boundary_r52",BOUNDARY,1,52,0,0,0},
    {"pmul8_g2_native_r48_w4",NATIVE,2,48,5,0,0},
    {"pmul8_g2_native_r52_w3",NATIVE,2,52,3,0,0},
    {"pmul8_g2_native_r52_w4",NATIVE,2,52,4,0,0},
    {"pmul8_g2_native_r52_w5",NATIVE,2,52,5,0,0},
    {"pmul8_g2_native_r52_w6",NATIVE,2,52,6,0,0},
    {"pmul8_g2_native_r52_selected",NATIVE,2,52,0,0,0},
    {"pmul8_g2_boundary_r48",BOUNDARY,2,48,0,0,0},
    {"pmul8_g2_boundary_r52",BOUNDARY,2,52,0,0,0},
    {"vms8_pmul_reference_pk0",VMS,0,0,0,0,0},
    {"vms8_pmul_prepmul_pk0",VMS,0,0,0,1,0},
    {"vms8_pmul_new_pk0",VMS,0,0,0,2,0},
    {"vms8_pmul_reference_pk1",VMS,0,0,0,0,1},
    {"vms8_pmul_prepmul_pk1",VMS,0,0,0,1,1},
    {"vms8_pmul_new_pk1",VMS,0,0,0,2,1},
};
static vms8_fixtures fixtures;
static blst_p2_affine signatures[VMS8_FIXTURE_COUNT];
static const uint8_t *scalars[8][8];
static uint64_t in52[2][8][384],out52[384];
static uint64_t in48[2][8][384] __attribute__((aligned(64)));
static uint64_t out48[384] __attribute__((aligned(64)));
static p8_oracle expected[2][8][8];
static blst_p1 boundary1[8];static blst_p2 boundary2[8];
static volatile uint64_t sink;
static uint64_t random_state=UINT64_C(0x725ac429184bc567);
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

static void make_inputs(void)
{
    vms8_make_fixtures(&fixtures);
    for (unsigned i=0;i<VMS8_FIXTURE_COUNT;++i) {
        if (blst_p2_uncompress(signatures+i,fixtures.sig[i])!=BLST_SUCCESS ||
            blst_core_verify_pk_in_g1(fixtures.pk+i,signatures+i,1,fixtures.msg[i],32,vms8_dst,sizeof(vms8_dst)-1,NULL,0)!=BLST_SUCCESS) abort();
    }
    for (unsigned batch=0;batch<8;++batch) for (unsigned group=1;group<=2;++group) {
        p8_oracle p[8],roundtrip[8];
        for (unsigned lane=0;lane<8;++lane) {
            unsigned k=8*batch+lane;scalars[batch][lane]=fixtures.scalar[k];
            if (group==1) blst_p1_from_affine(&p[lane].p1,fixtures.pk+k);
            else blst_p2_from_affine(&p[lane].p2,signatures+k);
            pm8_slow(&expected[group-1][batch][lane],p+lane,group,scalars[batch][lane],64);
        }
        j8_pack(in52[group-1][batch],p,group,52,19+batch);
        j8_unpack(roundtrip,in52[group-1][batch],group,52);
        a48_pack(in48[group-1][batch],roundtrip,group);
        for (unsigned lane=0;lane<8;++lane) if (!p8_equal(p+lane,roundtrip+lane,group)) abort();
    }
}
static void run_stage(const entry *e,unsigned batch)
{
    if (e->kind==NATIVE) {
        if (e->radix==48) pm8_old_native(out48,in48[e->group-1][batch],e->group,scalars[batch],64);
        else if (pm8_native(out52,in52[e->group-1][batch],e->group,scalars[batch],64,e->window)) abort();
    } else if (e->group==1) {
        if (e->radix==48) avxpos4_p1_affine_pmul8_reference(boundary1,fixtures.pk+8*batch,scalars[batch],64);
        else if (avxpos4_p1_affine_pmul8(boundary1,fixtures.pk+8*batch,scalars[batch],64)) abort();
    } else {
        if (e->radix==48) avxpos4_p2_affine_pmul8_reference(boundary2,signatures+8*batch,scalars[batch],64);
        else if (avxpos4_p2_affine_pmul8(boundary2,signatures+8*batch,scalars[batch],64)) abort();
    }
}
static int check_stage(const entry *e,unsigned batch)
{
    p8_oracle got[8];
    if (e->kind==NATIVE) {
        if (e->radix==48) a48_unpack(got,out48,e->group);
        else { if (!p8_range(out52,52,192*e->group)) return 0;j8_unpack(got,out52,e->group,52); }
    } else for (unsigned lane=0;lane<8;++lane) {
        if (e->group==1) got[lane].p1=boundary1[lane];else got[lane].p2=boundary2[lane];
    }
    for (unsigned lane=0;lane<8;++lane) if (!p8_equal(got+lane,&expected[e->group-1][batch][lane],e->group)) return 0;
    return 1;
}
static int run_vms(const entry *e,blst_pairing *ctx,unsigned batch)
{
    unsigned offset=8*batch;BLST_ERROR error;blst_pairing_init(ctx,1,vms8_dst,sizeof(vms8_dst)-1);
    if (e->mode==0) error=pairing_chk_n_mul_n_aggr_compressed_sig_pk_in_g1_mloop_n_msg32_scalar64_vec(
        ctx,fixtures.pk+offset,e->pk_check,fixtures.sig[offset],1,fixtures.msg[offset],fixtures.scalar[offset],8);
    else if (e->mode==1) error=avxpos4_vms8_prepmul_accumulate(
        ctx,fixtures.pk+offset,e->pk_check,fixtures.sig[offset],1,fixtures.msg[offset],fixtures.scalar[offset],8);
    else error=avxpos4_vms8_premiller_accumulate(
        ctx,fixtures.pk+offset,e->pk_check,fixtures.sig[offset],1,fixtures.msg[offset],fixtures.scalar[offset],8);
    if (error!=BLST_SUCCESS) return 0;
    blst_pairing_commit(ctx);
    if (e->mode==0) return pairing_finalverify_vec(ctx,NULL);
    return e->mode==1?avxpos4_vms8_prepmul_finalverify(ctx):avxpos4_vms8_premiller_finalverify(ctx);
}
static void measure(const entry *e,unsigned iterations,unsigned round,int fd)
{
    blst_pairing *ctx=e->kind==VMS?vms8_context():NULL;unsigned ok=1;
    for (unsigned b=0;b<8;++b) {
        if (e->kind==VMS) ok&=run_vms(e,ctx,b);
        else { run_stage(e,b);ok&=check_stage(e,b); }
    }
    if (!ok) { fprintf(stderr,"FAIL precheck %s\n",e->name);exit(1); }
    for (unsigned i=0;i<(e->kind==VMS?2u:16u);++i) {
        if (e->kind==VMS) ok&=run_vms(e,ctx,i%8);else run_stage(e,i%8);
    }
    uint64_t wall=ns();
    if (fd>=0&&(ioctl(fd,PERF_EVENT_IOC_RESET,0)||ioctl(fd,PERF_EVENT_IOC_ENABLE,0))) { perror("PMU enable");exit(1); }
    _mm_lfence();uint64_t start=__rdtsc();
    for (unsigned i=0;i<iterations;++i) {
        if (e->kind==VMS) ok&=run_vms(e,ctx,i%8);else run_stage(e,i%8);
    }
    unsigned aux;uint64_t stop=__rdtscp(&aux);_mm_lfence();
    if (fd>=0&&ioctl(fd,PERF_EVENT_IOC_DISABLE,0)) { perror("PMU disable");exit(1); }
    uint64_t elapsed=ns()-wall;
    struct {uint64_t value,enabled,running;} counter={0,0,0};
    if (fd>=0&&read(fd,&counter,sizeof(counter))!=sizeof(counter)) { perror("PMU read");exit(1); }
    if (e->kind!=VMS) ok&=check_stage(e,(iterations-1)%8);
    if (!ok) { fprintf(stderr,"FAIL timed output %s\n",e->name);exit(1); }
    sink^=ok;free(ctx);

    const char *organization=e->kind==VMS?(e->mode==0?"reference":e->mode==1?"new_decode_subgroup_hash":"new_decode_subgroup_hash_pmul"):
        e->radix==48?(e->group==1?"artifact_fixed_w5":"artifact_fixed_w4"):"r52_fixed_window_scan";
    const char *placement=e->kind==VMS?"context_init_through_finalverify":e->kind==BOUNDARY?"r384_affine_to_r384_jacobian":"native_no_conversion";
    printf("%u,%s,batch,%u,512,8,g%u_8,%s,%s,selected,1,%u,%" PRIu64 ",",round,e->name,e->radix,e->group,
        e->kind==VMS?"fused_verify":"pmul64",organization,iterations,stop-start);
    if (fd>=0&&counter.enabled==counter.running&&counter.running) printf("%" PRIu64,counter.value);
    printf(",%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%s,%s\n",elapsed,counter.enabled,counter.running,placement,e->kind==NATIVE?"native":"pipeline");
}
int main(int argc,char **argv)
{
    unsigned iterations=argc>1?(unsigned)strtoul(argv[1],NULL,10):256,rounds=argc>2?(unsigned)strtoul(argv[2],NULL,10):13;
    unsigned cpu=argc>3?(unsigned)strtoul(argv[3],NULL,10):1;const char *filter=argc>4?argv[4]:"pmul8_";
    if (!iterations||iterations>1000000||!rounds||cpu>=CPU_SETSIZE) return 2;
    if (!avxpos4_cpu_supports_ifma()) return 77;
    cpu_set_t cpus;CPU_ZERO(&cpus);CPU_SET(cpu,&cpus);if (sched_setaffinity(0,sizeof(cpus),&cpus)) { perror("affinity");return 1; }
    make_inputs();int fd=open_cycles();
    fprintf(stderr,"cpu=%u iterations=%u rounds=%u compiler=%s counter=%s; 64-bit pmul native and affine R384 boundary; same points/scalars/scales; VMS ctx init through finalverify\n",cpu,iterations,rounds,__VERSION__,fd>=0?"PMU cycles + TSC ticks":"TSC only");
    if (fd<0) fprintf(stderr,"perf_event_open: %s\n",strerror(errno));
    unsigned indices[sizeof(entries)/sizeof(entries[0])],count=0;
    for (unsigned i=0;i<sizeof(entries)/sizeof(entries[0]);++i) if (strstr(entries[i].name,filter)) indices[count++]=i;
    if (!count) return 2;
    puts("round,kernel,mode,radix,vector_bits,instances,layout,operation,organization,inner,streams,calls,tsc_ticks,pmu_cycles,wall_ns,pmu_enabled_ns,pmu_running_ns,placement,implementation_kind");
    for (unsigned round=0;round<rounds;++round) {
        for (unsigned i=count-1;i>0;--i) { unsigned j=(unsigned)(random64()%(i+1)),tmp=indices[i];indices[i]=indices[j];indices[j]=tmp; }
        for (unsigned i=0;i<count;++i) measure(entries+indices[i],iterations,round,fd);
    }
    fprintf(stderr,"PASS 65 scalar BLST signatures; 128 generic-binary multiplication fixtures; all pmul outputs checked before timing and last output afterward; all timed VMS final verifies; completed=%u kernels checksum=%016" PRIx64 "\n",count,sink);
    if (fd>=0) close(fd);
    return 0;
}
