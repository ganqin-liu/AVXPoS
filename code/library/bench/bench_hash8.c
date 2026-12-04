#define _GNU_SOURCE
#include "../tests/hash8_oracle.h"
#include "../tests/vms8_fixtures.h"
#include "vms8_prehash.h"
#include "vms8_prepmul.h"
#include <errno.h>
#include <inttypes.h>
#include <linux/perf_event.h>
#include <sched.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>
#include <x86intrin.h>

enum { SWU, ISO, COFACTOR, MAP, FIELD, HASH, VMS };
typedef struct { const char *name;unsigned kind,radix,mode,pk_check; } entry;
static const entry entries[]={
    {"hash8_swu_r48",SWU,48,0,0},
    {"hash8_swu_r52_plain",SWU,52,0,0},
    {"hash8_swu_r52_sop1",SWU,52,1,0},
    {"hash8_swu_r52_sop2",SWU,52,2,0},
    {"hash8_isogeny_r48",ISO,48,0,0},
    {"hash8_isogeny_r52_plain",ISO,52,0,0},
    {"hash8_isogeny_r52_sop",ISO,52,1,0},
    {"hash8_cofactor_r48",COFACTOR,48,0,0},
    {"hash8_cofactor_r52",COFACTOR,52,0,0},
    {"hash8_map_r48",MAP,48,0,0},
    {"hash8_map_r52_plain",MAP,52,0,0},
    {"hash8_map_r52_sop1",MAP,52,1,0},
    {"hash8_map_r52_sop2",MAP,52,2,0},
    {"hash8_field_r48_scalar_xmd",FIELD,48,0,0},
    {"hash8_field_r52_scalar_xmd",FIELD,52,0,0},
    {"hash8_field_r52_vector_xmd",FIELD,52,1,0},
    {"hash8_full_r48",HASH,48,0,0},
    {"hash8_full_r52",HASH,52,0,0},
    {"hash8_full_r52_vector_xmd",HASH,52,1,0},
    {"vms8_hash_reference_pk0",VMS,48,0,0},
    {"vms8_hash_prehash_pk0",VMS,0,1,0},
    {"vms8_hash_new_pk0",VMS,0,2,0},
    {"vms8_hash_reference_pk1",VMS,48,0,1},
    {"vms8_hash_prehash_pk1",VMS,0,1,1},
    {"vms8_hash_new_pk1",VMS,0,2,1},
};
static vms8_fixtures fixtures;
static const unsigned char *messages[8][8];static size_t lengths[8][8];
static uint64_t u52[8][2][128];static fp2_8x1x1w u48[8][2],aprime48;
static avxpos4_g2_jac8 iso52[8],cof52[8],new_out;
static pointe2_8x iso48[8],cof48[8],old_out;
static p8_oracle expected[8][4][8];
static uint64_t field52[2][128];static vec384x field384[2][8];static blst_p2 hash_out[8];
static volatile uint64_t sink;
static uint64_t random_state=UINT64_C(0x92715bead6314f8c);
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
static void pack_old_field(fp2_8x1x1w out,const blst_fp2 in[8])
{
    p8_oracle points[8]={0};pointe2_8x packed;
    for (unsigned lane=0;lane<8;++lane) points[lane].p2.x=in[lane];
    a48_pack((uint64_t *)&packed,points,2);memcpy(out,packed.x,sizeof(packed.x));
}
static void make_inputs(void)
{
    vms8_make_fixtures(&fixtures);blst_fp2 a[8]={0};
    for (unsigned i=0;i<8;++i) p8_small(&a[i].fp[1],240);
    pack_old_field(aprime48,a);
    for (unsigned i=0;i<VMS8_FIXTURE_COUNT;++i) {
        blst_p2_affine sig;
        if (blst_p2_uncompress(&sig,fixtures.sig[i])!=BLST_SUCCESS ||
            blst_core_verify_pk_in_g1(fixtures.pk+i,&sig,1,fixtures.msg[i],32,vms8_dst,sizeof(vms8_dst)-1,NULL,0)!=BLST_SUCCESS) abort();
    }
    for (unsigned batch=0;batch<8;++batch) {
        blst_fp2 u[2][8];vec384x old0[8],old1[8];p8_oracle sum[8],roundtrip[8];
        for (unsigned lane=0;lane<8;++lane) { messages[batch][lane]=fixtures.msg[8*batch+lane];lengths[batch][lane]=32; }
        /* Scalar hash-to-field independently prepares every timing fixture. */
        bench_hash_to_field4_8x(old0,old1,messages[batch],lengths[batch],vms8_dst,sizeof(vms8_dst)-1,NULL,NULL);
        memcpy(u[0],old0,sizeof(old0));memcpy(u[1],old1,sizeof(old1));
        for (unsigned k=0;k<2;++k) { h8_pack_field(u52[batch][k],u[k]);pack_old_field(u48[batch][k],u[k]); }
        for (unsigned lane=0;lane<8;++lane) {
            blst_p2 p,q;h8_swu(&p,&u[0][lane]);h8_swu(&q,&u[1][lane]);expected[batch][SWU][lane].p2=p;
            h8_add_a(&sum[lane].p2,&p,&q);h8_iso(&expected[batch][ISO][lane].p2,&sum[lane].p2);
            h8_clear(&expected[batch][COFACTOR][lane].p2,&expected[batch][ISO][lane].p2);
            blst_map_to_g2(&expected[batch][MAP][lane].p2,&u[0][lane],&u[1][lane]);
            if (!p8_equal(&expected[batch][COFACTOR][lane],&expected[batch][MAP][lane],2)) abort();
        }
        j8_pack((uint64_t *)&iso52[batch],sum,2,52,11+batch);
        j8_unpack(roundtrip,(uint64_t *)&iso52[batch],2,52);a48_pack((uint64_t *)&iso48[batch],roundtrip,2);
        for (unsigned lane=0;lane<8;++lane) if (!p8_equal(sum+lane,roundtrip+lane,2)) abort();
        j8_pack((uint64_t *)&cof52[batch],expected[batch][ISO],2,52,31+batch);
        j8_unpack(roundtrip,(uint64_t *)&cof52[batch],2,52);a48_pack((uint64_t *)&cof48[batch],roundtrip,2);
        for (unsigned lane=0;lane<8;++lane) if (!p8_equal(&expected[batch][ISO][lane],roundtrip+lane,2)) abort();
    }
}
static void run_stage(const entry *e,unsigned batch)
{
    switch (e->kind) {
    case SWU:
        if (e->radix==48) map_to_isogenous_e2_pointe2_v8x_fp2(&old_out,u48[batch][0]);
        else avxpos4_r52_g2_swu8(&new_out,u52[batch][0],e->mode);
        break;
    case ISO:
        if (e->radix==48) isogeny_map_to_e2_pointe2_v8x(&old_out,&iso48[batch]);
        else avxpos4_r52_g2_isogeny8(&new_out,&iso52[batch],e->mode);
        break;
    case COFACTOR:
        if (e->radix==48) clear_cofactor_g2_pointe2_v8x(&old_out,&cof48[batch]);
        else avxpos4_r52_g2_clear_cofactor8(&new_out,&cof52[batch]);
        break;
    case MAP:
        if (e->radix==48) {
            pointe2_8x p,q;map_to_isogenous_e2_pair_pointe2_v8x_fp2(&p,&q,u48[batch][0],u48[batch][1]);
            pointe2_v8x_dadd_a4(&p,&p,&q,aprime48);isogeny_map_to_e2_pointe2_v8x(&q,&p);clear_cofactor_g2_pointe2_v8x(&old_out,&q);
        } else avxpos4_r52_g2_map8_mode(&new_out,u52[batch][0],u52[batch][1],e->mode,e->mode!=0);
        break;
    case FIELD:
        if (e->radix==48) bench_hash_to_field4_8x(field384[0],field384[1],messages[batch],lengths[batch],vms8_dst,sizeof(vms8_dst)-1,NULL,NULL);
        else avxpos4_r52_g2_hash_to_field8_mode(field52[0],field52[1],messages[batch],lengths[batch],vms8_dst,sizeof(vms8_dst)-1,NULL,NULL,e->mode);
        break;
    case HASH:
        if (e->radix==48) hash_to_g2_8x(hash_out,messages[batch],lengths[batch],vms8_dst,sizeof(vms8_dst)-1,NULL,NULL);
        else if (e->mode) avxpos4_hash_to_g2_8x_mode(hash_out,messages[batch],lengths[batch],vms8_dst,sizeof(vms8_dst)-1,NULL,NULL,1);
        else avxpos4_hash_to_g2_8x(hash_out,messages[batch],lengths[batch],vms8_dst,sizeof(vms8_dst)-1,NULL,NULL);
        break;
    default:abort();
    }
}
static int check_stage(const entry *e,unsigned batch)
{
    if (e->kind==FIELD) {
        blst_fp2 actual[2][8],want[8];
        if (e->radix==48) memcpy(actual,field384,sizeof(actual));
        else { h8_unpack_field(actual[0],field52[0]);h8_unpack_field(actual[1],field52[1]); }
        for (unsigned k=0;k<2;++k) { h8_unpack_field(want,u52[batch][k]);if (memcmp(want,actual[k],sizeof(want))) return 0; }
        return 1;
    }
    p8_oracle actual[8];
    if (e->kind==HASH) { for (unsigned lane=0;lane<8;++lane) actual[lane].p2=hash_out[lane]; }
    else if (e->radix==48) a48_unpack(actual,(const uint64_t *)&old_out,2);
    else { if (!p8_range((const uint64_t *)&new_out,52,384)) return 0;j8_unpack(actual,(const uint64_t *)&new_out,2,52); }
    unsigned stage=e->kind==HASH?MAP:e->kind;
    for (unsigned lane=0;lane<8;++lane) if (!p8_equal(actual+lane,&expected[batch][stage][lane],2)) return 0;
    return 1;
}
static int run_vms(const entry *e,blst_pairing *ctx,unsigned batch)
{
    unsigned offset=8*batch;BLST_ERROR error;blst_pairing_init(ctx,1,vms8_dst,sizeof(vms8_dst)-1);
    if (e->mode==0) error=pairing_chk_n_mul_n_aggr_compressed_sig_pk_in_g1_mloop_n_msg32_scalar64_vec(
        ctx,fixtures.pk+offset,e->pk_check,fixtures.sig[offset],1,fixtures.msg[offset],fixtures.scalar[offset],8);
    else if (e->mode==1) error=avxpos4_vms8_prehash_accumulate(
        ctx,fixtures.pk+offset,e->pk_check,fixtures.sig[offset],1,fixtures.msg[offset],fixtures.scalar[offset],8);
    else error=avxpos4_vms8_prepmul_accumulate(
        ctx,fixtures.pk+offset,e->pk_check,fixtures.sig[offset],1,fixtures.msg[offset],fixtures.scalar[offset],8);
    if (error!=BLST_SUCCESS) return 0;
    blst_pairing_commit(ctx);
    if (e->mode==0) return pairing_finalverify_vec(ctx,NULL);
    return e->mode==1?avxpos4_vms8_prehash_finalverify(ctx):avxpos4_vms8_prepmul_finalverify(ctx);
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
    const char *op[]={"swu","isogeny","cofactor","map_from_two_fields","hash_to_field","hash_to_curve","fused_verify"};
    const char *organization=e->kind==VMS?(e->mode==0?"reference":e->mode==1?"new_decode_subgroup":"new_decode_subgroup_hash"):
        e->radix==48?"artifact_r48":e->kind==FIELD?(e->mode?"r52_vector_xmd":"r52_scalar_xmd"):e->kind==COFACTOR?"r52_selected_point_sop":
        e->kind==HASH?(e->mode?"r52_selected_maps_vector_xmd":"r52_selected_maps_scalar_xmd"):e->mode?"r52_sop":"r52_plain";
    const char *placement=e->kind==VMS?"context_init_through_finalverify":e->kind==HASH?"messages_to_r384_jacobian":
        e->kind==FIELD?(e->radix==48?"messages_to_r384_fields":"messages_to_r52_fields"):"native_no_conversion";
    printf("%u,%s,batch,%u,512,8,g2_8,%s,%s,selected,1,%u,%" PRIu64 ",",round,e->name,e->radix,op[e->kind],organization,iterations,stop-start);
    if (fd>=0&&counter.enabled==counter.running&&counter.running) printf("%" PRIu64,counter.value);
    printf(",%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%s,%s\n",elapsed,counter.enabled,counter.running,placement,e->kind<=MAP?"native":"pipeline");
}
int main(int argc,char **argv)
{
    unsigned iterations=argc>1?(unsigned)strtoul(argv[1],NULL,10):256,rounds=argc>2?(unsigned)strtoul(argv[2],NULL,10):13;
    unsigned cpu=argc>3?(unsigned)strtoul(argv[3],NULL,10):1;const char *filter=argc>4?argv[4]:"hash8_";
    if (!iterations||iterations>1000000||!rounds||cpu>=CPU_SETSIZE) return 2;
    if (!avxpos4_cpu_supports_ifma()) return 77;
    cpu_set_t cpus;CPU_ZERO(&cpus);CPU_SET(cpu,&cpus);if (sched_setaffinity(0,sizeof(cpus),&cpus)) { perror("affinity");return 1; }
    make_inputs();int fd=open_cycles();
    fprintf(stderr,"cpu=%u iterations=%u rounds=%u compiler=%s counter=%s; SWU/isogeny/cofactor/map native, same coordinates; hash 32-byte messages to R384 Jacobian; field includes scalar-vs-vector XMD; VMS ctx init through finalverify\n",cpu,iterations,rounds,__VERSION__,fd>=0?"PMU cycles + TSC ticks":"TSC only");
    if (fd<0) fprintf(stderr,"perf_event_open: %s\n",strerror(errno));
    unsigned indices[sizeof(entries)/sizeof(entries[0])],count=0;
    for (unsigned i=0;i<sizeof(entries)/sizeof(entries[0]);++i) if (strstr(entries[i].name,filter)) indices[count++]=i;
    if (!count) return 2;
    puts("round,kernel,mode,radix,vector_bits,instances,layout,operation,organization,inner,streams,calls,tsc_ticks,pmu_cycles,wall_ns,pmu_enabled_ns,pmu_running_ns,placement,implementation_kind");
    for (unsigned round=0;round<rounds;++round) {
        for (unsigned i=count-1;i>0;--i) { unsigned j=(unsigned)(random64()%(i+1)),tmp=indices[i];indices[i]=indices[j];indices[j]=tmp; }
        for (unsigned i=0;i<count;++i) measure(entries+indices[i],iterations,round,fd);
    }
    fprintf(stderr,"PASS 65 scalar BLST signatures; 64 scalar field/map fixtures; all stages checked on all inputs before timing and final timed output afterward; all timed VMS final verifies; completed=%u kernels checksum=%016" PRIx64 "\n",count,sink);
    if (fd>=0) close(fd);
    return 0;
}
