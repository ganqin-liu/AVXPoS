#define _GNU_SOURCE
#include "avxpos4.h"
#include "avxpos4_vms8.h"
#include "vms8_decode_only.h"
#include "fp12_avx.h"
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

extern uint64_t blst_p2s_uncompress_batch8_v8x(blst_p2_affine *,const uint8_t *,size_t);
typedef uint64_t (*decode_fn)(blst_p2_affine *,const uint8_t *,size_t);
typedef BLST_ERROR (*vms_fn)(blst_pairing *,const blst_p1_affine *,size_t,const uint8_t *,size_t,const uint8_t *,const uint8_t *,size_t);
typedef int (*final_fn)(const blst_pairing *);
typedef struct { const char *name;unsigned radix,n;decode_fn decode;vms_fn vms;final_fn final; } entry;
static volatile uint64_t sink;
static vms8_fixtures fixtures;
static blst_p2_affine oracle[VMS8_FIXTURE_COUNT];
static uint64_t random_state=UINT64_C(0x78c21939038eaf71);

static int reference_final(const blst_pairing *ctx) { return pairing_finalverify_vec(ctx,NULL); }
static const entry entries[]={
    {"r48_g2_decompress8_n8",48,8,blst_p2s_uncompress_batch8_v8x,NULL,NULL},
    {"r52_g2_decompress8_n8",52,8,avxpos4_p2s_uncompress_batch8_v8x,NULL,NULL},
    {"r48_g2_decompress8_n5",48,5,blst_p2s_uncompress_batch8_v8x,NULL,NULL},
    {"r52_g2_decompress8_n5",52,5,avxpos4_p2s_uncompress_batch8_v8x,NULL,NULL},
    {"vms8_reference",48,8,NULL,pairing_chk_n_mul_n_aggr_compressed_sig_pk_in_g1_mloop_n_msg32_scalar64_vec,reference_final},
    {"vms8_new_decode",0,8,NULL,avxpos4_vms8_decode_only_accumulate,avxpos4_vms8_decode_only_finalverify},
};

static uint64_t random64(void)
{ random_state^=random_state<<13;random_state^=random_state>>7;random_state^=random_state<<17;return random_state; }
static uint64_t ns(void)
{ struct timespec t;clock_gettime(CLOCK_MONOTONIC_RAW,&t);return (uint64_t)t.tv_sec*1000000000+t.tv_nsec; }
static int open_cycles(void)
{
    struct perf_event_attr attr;memset(&attr,0,sizeof(attr));
    attr.type=PERF_TYPE_HARDWARE;attr.size=sizeof(attr);attr.config=PERF_COUNT_HW_CPU_CYCLES;
    attr.disabled=1;attr.exclude_kernel=1;attr.exclude_hv=1;attr.pinned=1;
    attr.read_format=PERF_FORMAT_TOTAL_TIME_ENABLED|PERF_FORMAT_TOTAL_TIME_RUNNING;
    return (int)syscall(__NR_perf_event_open,&attr,0,-1,-1,0);
}
static int matches(const char *name,const char *filter)
{
    if (!filter) return 1;
    while (*filter) {
        const char *end=strchr(filter,'|');size_t n=end?(size_t)(end-filter):strlen(filter);
        for (const char *p=name;*p;++p) if (!strncmp(p,filter,n)) return 1;
        if (!end) break;
        filter=end+1;
    }
    return 0;
}
static int run_vms(const entry *e,blst_pairing *ctx,unsigned offset)
{
    blst_pairing_init(ctx,1,vms8_dst,sizeof(vms8_dst)-1);
    BLST_ERROR error=e->vms(ctx,fixtures.pk+offset,0,fixtures.sig[offset],1,
                          fixtures.msg[offset],fixtures.scalar[offset],e->n);
    if (error!=BLST_SUCCESS) return 0;
    blst_pairing_commit(ctx);return e->final(ctx);
}

static void measure(const entry *e,unsigned iterations,unsigned round,int fd)
{
    blst_p2_affine out[8];blst_pairing *ctx=e->decode?NULL:vms8_context();
    uint64_t ok=1;unsigned warm=e->decode?32:2;
    if (e->decode) for (unsigned i=0;i<8;++i) {
        unsigned off=8*i;
        if (!e->decode(out,fixtures.sig[off],e->n) || memcmp(out,oracle+off,e->n*sizeof(*out))) {
            fprintf(stderr,"FAIL decode fixture %s offset=%u\n",e->name,off);exit(1);
        }
    }
    for (unsigned i=0;i<warm;++i) {
        unsigned off=8*(i%8);
        ok&=e->decode?e->decode(out,fixtures.sig[off],e->n):(uint64_t)run_vms(e,ctx,off);
    }
    if (!ok) { fprintf(stderr,"FAIL warmup %s\n",e->name);exit(1); }
    uint64_t wall=ns();
    if (fd>=0&&(ioctl(fd,PERF_EVENT_IOC_RESET,0)||ioctl(fd,PERF_EVENT_IOC_ENABLE,0))) { perror("PMU enable");exit(1); }
    _mm_lfence();uint64_t start=__rdtsc();
    if (e->decode) {
        for (unsigned i=0;i<iterations;++i) ok&=e->decode(out,fixtures.sig[8*(i%8)],e->n);
    } else {
        for (unsigned i=0;i<iterations;++i) ok&=(uint64_t)run_vms(e,ctx,8*(i%8));
    }
    unsigned aux;uint64_t stop=__rdtscp(&aux);_mm_lfence();
    if (fd>=0&&ioctl(fd,PERF_EVENT_IOC_DISABLE,0)) { perror("PMU disable");exit(1); }
    uint64_t elapsed=ns()-wall;
    struct {uint64_t value,enabled,running;} counter={0,0,0};
    if (fd>=0&&read(fd,&counter,sizeof(counter))!=sizeof(counter)) { perror("PMU read");exit(1); }
    if (!ok) { fprintf(stderr,"FAIL timed call %s\n",e->name);exit(1); }
    if (e->decode) {
        unsigned off=8*((iterations-1)%8);
        if (memcmp(out,oracle+off,e->n*sizeof(*out))) { fprintf(stderr,"FAIL timed result %s\n",e->name);exit(1); }
        sink^=out[0].x.fp[0].l[0]^out[e->n-1].y.fp[1].l[5];
    } else sink^=ok;
    free(ctx);
    const char *layout=e->decode?"g2_compressed_to_affine":"vms8";
    const char *operation=e->decode?"uncompress":"fused_verify";
    const char *organization=e->decode?(e->radix==52?"r52_native_arithmetic":"artifact_r48"):
        (e->radix==0?"r52_decode_r48_remaining_stages":"artifact_r48");
    printf("%u,%s,batch,%u,512,%u,%s,%s,%s,selected,1,%u,%" PRIu64 ",",round,e->name,e->radix,e->n,layout,operation,organization,iterations,stop-start);
    if (fd>=0&&counter.enabled==counter.running&&counter.running) printf("%" PRIu64,counter.value);
    printf(",%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%s,%s\n",elapsed,counter.enabled,counter.running,
           e->decode?"with_input_output_conversion":"context_init_through_finalverify",e->decode?"native_with_boundaries":"pipeline");
}

int main(int argc,char **argv)
{
    unsigned iterations=argc>1?(unsigned)strtoul(argv[1],NULL,10):256;
    unsigned rounds=argc>2?(unsigned)strtoul(argv[2],NULL,10):9;
    unsigned cpu=argc>3?(unsigned)strtoul(argv[3],NULL,10):1;
    const char *filter=argc>4?argv[4]:"decompress8";
    if (!iterations||iterations>1000000||!rounds||cpu>=CPU_SETSIZE) return 2;
    if (!avxpos4_cpu_supports_ifma()) return 77;
    cpu_set_t cpus;CPU_ZERO(&cpus);CPU_SET(cpu,&cpus);
    if (sched_setaffinity(0,sizeof(cpus),&cpus)) { perror("affinity");return 1; }
    vms8_make_fixtures(&fixtures);
    for (unsigned i=0;i<VMS8_FIXTURE_COUNT;++i) if (blst_p2_uncompress(&oracle[i],fixtures.sig[i])!=BLST_SUCCESS) return 1;
    int fd=open_cycles();
    fprintf(stderr,"cpu=%u iterations=%u rounds=%u compiler=%s counter=%s; decompression includes parse/conversion/sign/R384 output; VMS includes ctx init/commit/finalverify\n",cpu,iterations,rounds,__VERSION__,fd>=0?"PMU cycles + TSC ticks":"TSC only");
    if (fd<0) fprintf(stderr,"perf_event_open: %s\n",strerror(errno));
    unsigned indices[sizeof(entries)/sizeof(entries[0])],count=0;
    for (unsigned i=0;i<sizeof(entries)/sizeof(entries[0]);++i) if (matches(entries[i].name,filter)) indices[count++]=i;
    if (!count) return 2;
    puts("round,kernel,mode,radix,vector_bits,instances,layout,operation,organization,inner,streams,calls,tsc_ticks,pmu_cycles,wall_ns,pmu_enabled_ns,pmu_running_ns,placement,implementation_kind");
    for (unsigned r=0;r<rounds;++r) {
        for (unsigned i=count-1;i>0;--i) { unsigned j=(unsigned)(random64()%(i+1)),temp=indices[i];indices[i]=indices[j];indices[j]=temp; }
        for (unsigned i=0;i<count;++i) measure(entries+indices[i],iterations,r,fd);
    }
    fprintf(stderr,"PASS all decode fixtures and final timed outputs match scalar BLST; all timed return codes and VMS verifies succeed; completed=%u kernels checksum=%016" PRIx64 "\n",count,sink);
    if (fd>=0) close(fd);
    return 0;
}
