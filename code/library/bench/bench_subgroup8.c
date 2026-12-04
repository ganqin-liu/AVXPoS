#define _GNU_SOURCE
#include "avxpos4_subgroup8.h"
#include "avxpos4_vms8.h"
#include "vms8_decode_only.h"
#include "vms8_prehash.h"
#include "batch_avx.h"
#include "../tests/vms8_fixtures.h"
#include "../tests/artifact_point8_oracle.h"
#include <errno.h>
#include <inttypes.h>
#include <linux/perf_event.h>
#include <sched.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>
#include <x86intrin.h>

extern uint64_t p1_affines_groupcheck_batch8_vec(const blst_p1_affine *,size_t);
extern uint64_t p2_affines_groupcheck_batch8_vec(const blst_p2_affine *,size_t);
enum { NATIVE, AFFINE, VMS };
typedef struct { const char *name;unsigned kind,group,radix,n,backend,pk_check; } entry;
static const entry entries[]={
    {"r48_g1_subgroup8_native",NATIVE,1,48,8,0,0},
    {"r52_g1_subgroup8_native",NATIVE,1,52,8,2,0},
    {"r48_g2_subgroup8_native",NATIVE,2,48,8,0,0},
    {"r52_g2_subgroup8_native",NATIVE,2,52,8,2,0},
    {"r48_g1_subgroup8_affine_n8",AFFINE,1,48,8,0,0},
    {"r52_g1_subgroup8_affine_n8",AFFINE,1,52,8,2,0},
    {"r48_g2_subgroup8_affine_n8",AFFINE,2,48,8,0,0},
    {"r52_g2_subgroup8_affine_n8",AFFINE,2,52,8,2,0},
    {"r48_g1_subgroup8_affine_n5",AFFINE,1,48,5,0,0},
    {"r52_g1_subgroup8_affine_n5",AFFINE,1,52,5,2,0},
    {"r48_g2_subgroup8_affine_n5",AFFINE,2,48,5,0,0},
    {"r52_g2_subgroup8_affine_n5",AFFINE,2,52,5,2,0},
    {"vms8_reference_pk0",VMS,0,48,8,0,0},
    {"vms8_decode_only_pk0",VMS,0,0,8,1,0},
    {"vms8_new_subgroup_pk0",VMS,0,0,8,2,0},
    {"vms8_reference_pk1",VMS,0,48,8,0,1},
    {"vms8_decode_only_pk1",VMS,0,0,8,1,1},
    {"vms8_new_subgroup_pk1",VMS,0,0,8,2,1},
};
static vms8_fixtures fixtures;
static blst_p2_affine signatures[VMS8_FIXTURE_COUNT];
static avxpos4_g1_jac8 g1_52[8];static avxpos4_g2_jac8 g2_52[8];
static pointe1_8x g1_48[8];static pointe2_8x g2_48[8];
static volatile uint64_t sink;
static uint64_t random_state=UINT64_C(0xa5318039b62871cd);

static uint64_t random64(void)
{ random_state^=random_state<<13;random_state^=random_state>>7;random_state^=random_state<<17;return random_state; }
static uint64_t ns(void)
{ struct timespec t;clock_gettime(CLOCK_MONOTONIC_RAW,&t);return (uint64_t)t.tv_sec*1000000000+t.tv_nsec; }
static int open_cycles(void)
{
    struct perf_event_attr a;memset(&a,0,sizeof(a));
    a.type=PERF_TYPE_HARDWARE;a.size=sizeof(a);a.config=PERF_COUNT_HW_CPU_CYCLES;
    a.disabled=1;a.exclude_kernel=1;a.exclude_hv=1;a.pinned=1;
    a.read_format=PERF_FORMAT_TOTAL_TIME_ENABLED|PERF_FORMAT_TOTAL_TIME_RUNNING;
    return (int)syscall(__NR_perf_event_open,&a,0,-1,-1,0);
}

static uint64_t run_group(const entry *e,unsigned batch)
{
    unsigned offset=8*batch;
    if (e->kind==NATIVE) {
        if (e->group==1) return e->radix==52?avxpos4_r52_g1_jac8_subgroup(&g1_52[batch]):subgroup_test_g1_pointe1_v8x(&g1_48[batch]);
        return e->radix==52?avxpos4_r52_g2_jac8_subgroup(&g2_52[batch]):subgroup_test_g2_pointe2_v8x(&g2_48[batch]);
    }
    /* Mirror VMS n=5..7 padding on BOTH sides; n=8 reads the original
     * affine array directly. Padding/conversion/mask reduction are timed. */
    if (e->group==1) {
        blst_p1_affine padded[8];const blst_p1_affine *in=fixtures.pk+offset;
        if (e->n<8) { memcpy(padded,in,e->n*sizeof(*in));for (unsigned j=e->n;j<8;++j) padded[j]=in[0];in=padded; }
        return e->radix==52?avxpos4_p1_affines_groupcheck_batch8(in,8):p1_affines_groupcheck_batch8_vec(in,8);
    }
    blst_p2_affine padded[8];const blst_p2_affine *in=signatures+offset;
    if (e->n<8) { memcpy(padded,in,e->n*sizeof(*in));for (unsigned j=e->n;j<8;++j) padded[j]=in[0];in=padded; }
    return e->radix==52?avxpos4_p2_affines_groupcheck_batch8(in,8):p2_affines_groupcheck_batch8_vec(in,8);
}
static int run_vms(const entry *e,blst_pairing *ctx,unsigned batch)
{
    unsigned offset=8*batch;BLST_ERROR error;
    blst_pairing_init(ctx,1,vms8_dst,sizeof(vms8_dst)-1);
    if (e->backend==0) error=pairing_chk_n_mul_n_aggr_compressed_sig_pk_in_g1_mloop_n_msg32_scalar64_vec(
        ctx,fixtures.pk+offset,e->pk_check,fixtures.sig[offset],1,fixtures.msg[offset],fixtures.scalar[offset],8);
    else if (e->backend==1) error=avxpos4_vms8_decode_only_accumulate(
        ctx,fixtures.pk+offset,e->pk_check,fixtures.sig[offset],1,fixtures.msg[offset],fixtures.scalar[offset],8);
    else error=avxpos4_vms8_prehash_accumulate(
        ctx,fixtures.pk+offset,e->pk_check,fixtures.sig[offset],1,fixtures.msg[offset],fixtures.scalar[offset],8);
    if (error!=BLST_SUCCESS) return 0;
    blst_pairing_commit(ctx);
    if (e->backend==0) return pairing_finalverify_vec(ctx,NULL);
    return e->backend==1?avxpos4_vms8_decode_only_finalverify(ctx):avxpos4_vms8_prehash_finalverify(ctx);
}
static void make_inputs(void)
{
    vms8_make_fixtures(&fixtures);
    for (unsigned i=0;i<VMS8_FIXTURE_COUNT;++i) {
        if (blst_p2_uncompress(signatures+i,fixtures.sig[i])!=BLST_SUCCESS ||
            !blst_p1_affine_in_g1(fixtures.pk+i) || !blst_p2_affine_in_g2(signatures+i) ||
            blst_core_verify_pk_in_g1(fixtures.pk+i,signatures+i,1,fixtures.msg[i],32,vms8_dst,sizeof(vms8_dst)-1,NULL,0)!=BLST_SUCCESS) abort();
    }
    for (unsigned batch=0;batch<8;++batch) for (unsigned group=1;group<=2;++group) {
        p8_oracle points[8],roundtrip[8];
        for (unsigned i=0;i<8;++i) {
            if (group==1) blst_p1_from_affine(&points[i].p1,fixtures.pk+8*batch+i);
            else blst_p2_from_affine(&points[i].p2,signatures+8*batch+i);
        }
        uint64_t *new_p=group==1?(uint64_t *)&g1_52[batch]:(uint64_t *)&g2_52[batch];
        uint64_t *old_p=group==1?(uint64_t *)&g1_48[batch]:(uint64_t *)&g2_48[batch];
        j8_pack(new_p,points,group,52,31+batch);
        j8_unpack(roundtrip,new_p,group,52);
        for (unsigned i=0;i<8;++i) if (!p8_equal(points+i,roundtrip+i,group)) abort();
        a48_pack(old_p,roundtrip,group); /* Identical projective scales. */
        a48_unpack(roundtrip,old_p,group);
        for (unsigned i=0;i<8;++i) if (!p8_equal(points+i,roundtrip+i,group)) abort();
    }
}
static void measure(const entry *e,unsigned iterations,unsigned round,int fd)
{
    blst_pairing *ctx=e->kind==VMS?vms8_context():NULL;
    unsigned expected=e->kind==NATIVE?255:1,ok=1,warm=e->kind==VMS?2:32;
    for (unsigned b=0;b<8;++b) {
        uint64_t value=e->kind==VMS?(uint64_t)run_vms(e,ctx,b):run_group(e,b);
        if (value!=expected) { fprintf(stderr,"FAIL fixture %s batch=%u\n",e->name,b);exit(1); }
    }
    for (unsigned i=0;i<warm;++i) ok&=(e->kind==VMS?(uint64_t)run_vms(e,ctx,i%8):run_group(e,i%8))==expected;
    if (!ok) abort();
    uint64_t wall=ns();
    if (fd>=0&&(ioctl(fd,PERF_EVENT_IOC_RESET,0)||ioctl(fd,PERF_EVENT_IOC_ENABLE,0))) { perror("PMU enable");exit(1); }
    _mm_lfence();uint64_t start=__rdtsc();
    for (unsigned i=0;i<iterations;++i) ok&=(e->kind==VMS?(uint64_t)run_vms(e,ctx,i%8):run_group(e,i%8))==expected;
    unsigned aux;uint64_t stop=__rdtscp(&aux);_mm_lfence();
    if (fd>=0&&ioctl(fd,PERF_EVENT_IOC_DISABLE,0)) { perror("PMU disable");exit(1); }
    uint64_t elapsed=ns()-wall;
    struct {uint64_t value,enabled,running;} counter={0,0,0};
    if (fd>=0&&read(fd,&counter,sizeof(counter))!=sizeof(counter)) { perror("PMU read");exit(1); }
    if (!ok) { fprintf(stderr,"FAIL timed result %s\n",e->name);exit(1); }
    sink^=ok;free(ctx);
    const char *layout=e->kind==VMS?"vms8":e->kind==AFFINE?
        (e->group==1?"g1_affine8":"g2_affine8"):(e->group==1?"g1_jac8":"g2_jac8");
    const char *operation=e->kind==VMS?"fused_verify":"subgroup";
    const char *organization=e->backend==0?"artifact_r48":e->kind!=VMS?"r52_sop_jacobian":
        e->backend==1?"r52_decode_r48_subgroup":"r52_decode_subgroup";
    const char *placement=e->kind==NATIVE?"native_no_conversion":e->kind==AFFINE?"r384_affine_with_padding":"context_init_through_finalverify";
    printf("%u,%s,batch,%u,512,%u,%s,%s,%s,selected,1,%u,%" PRIu64 ",",round,e->name,e->radix,e->n,layout,operation,organization,iterations,stop-start);
    if (fd>=0&&counter.enabled==counter.running&&counter.running) printf("%" PRIu64,counter.value);
    printf(",%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%s,%s\n",elapsed,counter.enabled,counter.running,placement,
           e->kind==NATIVE?"native":e->kind==AFFINE?"native_with_boundaries":"pipeline");
}
int main(int argc,char **argv)
{
    unsigned iterations=argc>1?(unsigned)strtoul(argv[1],NULL,10):256;
    unsigned rounds=argc>2?(unsigned)strtoul(argv[2],NULL,10):13;
    unsigned cpu=argc>3?(unsigned)strtoul(argv[3],NULL,10):1;
    const char *filter=argc>4?argv[4]:"subgroup8";
    if (!iterations||iterations>1000000||!rounds||cpu>=CPU_SETSIZE) return 2;
    if (!avxpos4_cpu_supports_ifma()) return 77;
    cpu_set_t cpus;CPU_ZERO(&cpus);CPU_SET(cpu,&cpus);
    if (sched_setaffinity(0,sizeof(cpus),&cpus)) { perror("affinity");return 1; }
    make_inputs();int fd=open_cycles();
    fprintf(stderr,"cpu=%u iterations=%u rounds=%u compiler=%s counter=%s; native excludes conversion; affine includes R384 conversion and matching n<8 padding; VMS ctx init through finalverify, pk-check flag in entry name\n",cpu,iterations,rounds,__VERSION__,fd>=0?"PMU cycles + TSC ticks":"TSC only");
    if (fd<0) fprintf(stderr,"perf_event_open: %s\n",strerror(errno));
    unsigned indices[sizeof(entries)/sizeof(entries[0])],count=0;
    for (unsigned i=0;i<sizeof(entries)/sizeof(entries[0]);++i) if (strstr(entries[i].name,filter)) indices[count++]=i;
    if (!count) return 2;
    puts("round,kernel,mode,radix,vector_bits,instances,layout,operation,organization,inner,streams,calls,tsc_ticks,pmu_cycles,wall_ns,pmu_enabled_ns,pmu_running_ns,placement,implementation_kind");
    for (unsigned round=0;round<rounds;++round) {
        for (unsigned i=count-1;i>0;--i) { unsigned j=(unsigned)(random64()%(i+1)),tmp=indices[i];indices[i]=indices[j];indices[j]=tmp; }
        for (unsigned i=0;i<count;++i) measure(entries+indices[i],iterations,round,fd);
    }
    fprintf(stderr,"PASS all 65 scalar BLST signature/subgroup fixtures and packed round trips; all timed masks/booleans and VMS final verifies checked; completed=%u kernels checksum=%016" PRIx64 "\n",count,sink);
    if (fd>=0) close(fd);
    return 0;
}
