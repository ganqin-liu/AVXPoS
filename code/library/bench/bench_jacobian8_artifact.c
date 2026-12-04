#define _GNU_SOURCE
#include "../tests/artifact_point8_oracle.h"
#include <errno.h>
#include <gmp.h>
#include <inttypes.h>
#include <linux/perf_event.h>
#include <sched.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>
#include <x86intrin.h>
#include "jacobian8_artifact_entries.h"

typedef struct { avxpos4_jacobian8_kernel k;unsigned selected; } kernel;
static volatile uint64_t sink;
static uint64_t state=UINT64_C(0x18325be07196aacf);
static _Alignas(64) uint64_t inputs[2][3][5][384];
static kernel *kernels;
static size_t total;
static mpz_t order;

static uint64_t random64(void)
{ state^=state<<13;state^=state>>7;state^=state<<17;return state; }
static uint64_t ns(void)
{ struct timespec t;clock_gettime(CLOCK_MONOTONIC_RAW,&t);return (uint64_t)t.tv_sec*1000000000+t.tv_nsec; }
static unsigned slot(unsigned radix) { return radix==48?0:radix-50; }
static unsigned scalar_seed(unsigned stream,unsigned lane) { return 1000003+293*stream+17*lane; }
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
static void multiply_generator(p8_oracle *p,unsigned group,const mpz_t scalar)
{
    unsigned char bytes[32]={0};size_t count;
    if (mpz_sgn(scalar)<0||mpz_sizeinbase(scalar,2)>256) abort();
    mpz_export(bytes,&count,-1,1,0,0,scalar);
    if (count>sizeof(bytes)) abort();
    memset(p,0,sizeof(*p));
    if (group==1) blst_p1_mult(&p->p1,blst_p1_generator(),bytes,255);
    else blst_p2_mult(&p->p2,blst_p2_generator(),bytes,255);
}
static void initialize(unsigned iterations)
{
    mpz_init_set_str(order,"73eda753299d7d483339d80809a1d80553bda402fffe5bfeffffffff00000001",16);
    mpz_t scalar,b;mpz_inits(scalar,b,NULL);
    for (unsigned g=1;g<=2;++g) for (unsigned stream=0;stream<5;++stream) {
        p8_oracle p[8],scaled[8];
        for (unsigned lane=0;lane<8;++lane) {
            mpz_set_ui(scalar,scalar_seed(stream,lane));multiply_generator(&p[lane],g,scalar);
        }
        j8_pack(inputs[g-1][2][stream],p,g,52,11+31*stream);
        j8_pack(inputs[g-1][1][stream],p,g,51,11+31*stream);
        j8_unpack(scaled,inputs[g-1][2][stream],g,52);
        a48_pack(inputs[g-1][0][stream],scaled,g);
    }
    /* Prove every actual timed mixed-chain ADD stays in the unequal domain.
     * Pure ADD has small positive coefficients below r; doubles stay finite.
     * This integer check is outside all timers and shared by all candidates. */
    for (unsigned doubles=4;doubles<=5;++doubles) for (unsigned lane=0;lane<8;++lane) {
        mpz_set_ui(scalar,scalar_seed(0,lane));mpz_set_ui(b,scalar_seed(4,lane));
        for (uint64_t i=0;i<(uint64_t)iterations+256;++i) {
            if (!mpz_cmp(scalar,b)) { fputs("invalid equal-point benchmark input\n",stderr);abort(); }
            mpz_add(scalar,scalar,b);mpz_mul_2exp(scalar,scalar,doubles);mpz_mod(scalar,scalar,order);
        }
    }
    mpz_clears(scalar,b,NULL);
    total=avxpos4_jacobian8_add_kernel_count+8+6;
    kernels=calloc(total,sizeof(*kernels));if (!kernels) abort();
    size_t pos=0;
    for (size_t i=0;i<avxpos4_jacobian8_add_kernel_count;++i) {
        kernels[pos]=(kernel){avxpos4_jacobian8_add_kernels[i],0};
        kernels[pos++].k.run=compare_entry(avxpos4_jacobian8_add_kernels[i].run);
    }
    static const char *names[2][2][2]={
        {{"r51_g1_jac8_unequal_selected","r51_g1_jac8_double_selected"},{"r52_g1_jac8_unequal_selected","r52_g1_jac8_double_selected"}},
        {{"r51_g2_jac8_unequal_selected","r51_g2_jac8_double_selected"},{"r52_g2_jac8_unequal_selected","r52_g2_jac8_double_selected"}}};
    for (unsigned g=1;g<=2;++g) for (unsigned w=51;w<=52;++w) for (unsigned op=0;op<2;++op) {
        const avxpos4_jacobian8_kernel *k=op?avxpos4_jacobian8_select(g,w,"double"):avxpos4_jacobian8_add_select(g,w);
        kernels[pos]=(kernel){*k,1};kernels[pos].k.run=compare_entry(k->run);kernels[pos++].k.name=names[g-1][w-51][op];
    }
    avxpos4_fn baseline[2][3]={{artifact_g1_add,artifact_g1_double,artifact_g1_dadd},{artifact_g2_add,artifact_g2_double,artifact_g2_dadd}};
    static const char *base_names[2][3]={{"r48_g1_artifact_add","r48_g1_artifact_double","r48_g1_artifact_dadd"},
                                       {"r48_g2_artifact_add","r48_g2_artifact_double","r48_g2_artifact_dadd"}};
    const char *operations[]={"add_unequal","double","add"};
    for (unsigned g=1;g<=2;++g) for (unsigned op=0;op<3;++op)
        kernels[pos++]=(kernel){{base_names[g-1][op],operations[op],"artifact_r48","none",48,g,192*g,baseline[g-1][op]},1};
    if (pos!=total) abort();
}
static avxpos4_fn paired_double(const avxpos4_jacobian8_kernel *k)
{
    for (size_t i=0;i<total;++i) if (kernels[i].selected&&kernels[i].k.group==k->group&&kernels[i].k.radix==k->radix&&!strcmp(kernels[i].k.operation,"double")) return kernels[i].k.run;
    abort();
}
static void verify_result(const avxpos4_jacobian8_kernel *k,const uint64_t *out,unsigned stream,unsigned steps,unsigned doubles)
{
    p8_oracle actual[8],want;
    if (k->radix==48) a48_unpack(actual,out,k->group);
    else if (!p8_range(out,k->radix,k->words)||!j8_unpack(actual,out,k->group,k->radix)) abort();
    mpz_t a,b,factor,t,denom;mpz_inits(a,b,factor,t,denom,NULL);
    if (!strcmp(k->operation,"double")||doubles) {
        mpz_set_ui(t,2);mpz_powm_ui(factor,t,(unsigned long)steps*(doubles?doubles:1),order);
    }
    for (unsigned lane=0;lane<8;++lane) {
        mpz_set_ui(a,scalar_seed(stream,lane));mpz_set_ui(b,scalar_seed(4,lane));
        if (doubles) {
            mpz_mul(a,a,factor);mpz_sub_ui(t,factor,1);mpz_mul(t,t,b);mpz_mul_2exp(t,t,doubles);
            mpz_set_ui(denom,(1u<<doubles)-1);if (!mpz_invert(denom,denom,order)) abort();
            mpz_mul(t,t,denom);mpz_add(a,a,t);
        } else if (!strcmp(k->operation,"double")) mpz_mul(a,a,factor);
        else mpz_addmul_ui(a,b,steps);
        mpz_mod(a,a,order);multiply_generator(&want,k->group,a);
        if (!p8_on_curve(&actual[lane],k->group)||!p8_equal(&actual[lane],&want,k->group)) {
            fprintf(stderr,"FAIL timed result %s stream=%u lane=%u steps=%u doubles=%u\n",k->name,stream,lane,steps,doubles);exit(1);
        }
    }
    mpz_clears(a,b,factor,t,denom,NULL);
}
static void measure(const avxpos4_jacobian8_kernel *k,unsigned iterations,unsigned streams,unsigned round,int fd,unsigned doubles)
{
    _Alignas(64) uint64_t a[4][384],b[384];
    for (unsigned s=0;s<4;++s) memcpy(a[s],inputs[k->group-1][slot(k->radix)][s],k->words*sizeof(uint64_t));
    memcpy(b,inputs[k->group-1][slot(k->radix)][4],k->words*sizeof(uint64_t));
    avxpos4_fn run=k->run,dbl=doubles?paired_double(k):NULL;
    for (unsigned n=0;n<256;++n) {
        run(a[n%streams],a[n%streams],b);
        for (unsigned d=0;d<doubles;++d) dbl(a[n%streams],a[n%streams],NULL);
    }
    uint64_t wall=ns();
    if (fd>=0&&(ioctl(fd,PERF_EVENT_IOC_RESET,0)||ioctl(fd,PERF_EVENT_IOC_ENABLE,0))) { perror("PMU enable");exit(1); }
    _mm_lfence();uint64_t start=__rdtsc();
    if (doubles) {
        for (unsigned n=0;n<iterations;++n) { run(a[0],a[0],b);for (unsigned d=0;d<doubles;++d) dbl(a[0],a[0],NULL); }
    } else if (streams==1) {
        for (unsigned n=0;n<iterations;++n) run(a[0],a[0],b);
    } else {
        for (unsigned n=0;n<iterations;++n) {
            run(a[0],a[0],b);run(a[1],a[1],b);run(a[2],a[2],b);run(a[3],a[3],b);
        }
    }
    unsigned aux;uint64_t stop=__rdtscp(&aux);_mm_lfence();
    if (fd>=0&&ioctl(fd,PERF_EVENT_IOC_DISABLE,0)) { perror("PMU disable");exit(1); }
    uint64_t elapsed=ns()-wall;
    struct {uint64_t value,enabled,running;} counter={0,0,0};
    if (fd>=0&&read(fd,&counter,sizeof(counter))!=sizeof(counter)) { perror("PMU read");exit(1); }
    sink^=a[0][0]^a[streams-1][k->words-1];
    for (unsigned s=0;s<streams;++s) verify_result(k,a[s],s,iterations+256/streams,doubles);
    uint64_t calls=(uint64_t)iterations*streams*(doubles+1);
    char mode[64],operation[64];
    if (doubles) { snprintf(mode,sizeof(mode),"chain_add_%udouble",doubles);snprintf(operation,sizeof(operation),"add_%udouble",doubles); }
    else { snprintf(mode,sizeof(mode),"%s",streams==1?"dependent":"independent4");snprintf(operation,sizeof(operation),"%s",k->operation); }
    printf("%u,%s,%s,%u,512,8,g%u_jac8,%s,%s,%s,%u,%" PRIu64 ",%" PRIu64 ",",round,k->name,mode,k->radix,k->group,operation,k->formula,k->sop,streams,calls,stop-start);
    if (fd>=0&&counter.enabled==counter.running&&counter.running) printf("%" PRIu64,counter.value);
    printf(",%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",native_point_chain,native\n",elapsed,counter.enabled,counter.running);
}
int main(int argc,char **argv)
{
    unsigned iterations=argc>1?(unsigned)strtoul(argv[1],NULL,10):2048;
    unsigned rounds=argc>2?(unsigned)strtoul(argv[2],NULL,10):9;
    unsigned cpu=argc>3?(unsigned)strtoul(argv[3],NULL,10):1;
    const char *filter=argc>4?argv[4]:NULL;
    if (!iterations||iterations>1000000||!rounds||cpu>=CPU_SETSIZE) return 2;
    if (!avxpos4_cpu_supports_ifma()) return 77;
    cpu_set_t cpus;CPU_ZERO(&cpus);CPU_SET(cpu,&cpus);
    if (sched_setaffinity(0,sizeof(cpus),&cpus)) { perror("affinity");return 1; }
    int fd=open_cycles();
    fprintf(stderr,"cpu=%u iterations=%u rounds=%u compiler=%s counter=%s; 8 useful lanes; conversions and GMP/BLST verification outside timers\n",cpu,iterations,rounds,__VERSION__,fd>=0?"PMU cycles + TSC ticks":"TSC only");
    if (fd<0) fprintf(stderr,"perf_event_open: %s\n",strerror(errno));
    initialize(iterations);
    size_t *indices=calloc(total,sizeof(*indices));if (!indices) abort();
    size_t count=0;
    for (size_t i=0;i<total;++i) if (matches(kernels[i].k.name,filter)) indices[count++]=i;
    if (!count) return 2;
    puts("round,kernel,mode,radix,vector_bits,instances,layout,operation,organization,inner,streams,calls,tsc_ticks,pmu_cycles,wall_ns,pmu_enabled_ns,pmu_running_ns,placement,implementation_kind");
    for (unsigned r=0;r<rounds;++r) {
        for (size_t i=count-1;i>0;--i) { size_t j=random64()%(i+1),t=indices[i];indices[i]=indices[j];indices[j]=t; }
        for (size_t i=0;i<count;++i) {
            const kernel *k=&kernels[indices[i]];
            measure(&k->k,iterations,r%2?4:1,r,fd,0);measure(&k->k,iterations,r%2?1:4,r,fd,0);
            if (!strcmp(k->k.operation,"add_unequal")) {
                measure(&k->k,iterations,1,r,fd,4);measure(&k->k,iterations,1,r,fd,5);
            }
        }
    }
    fprintf(stderr,"PASS all timed outputs against GMP scalar model + BLST; completed=%zu kernels checksum=%016" PRIx64 "\n",count,sink);
    free(indices);free(kernels);mpz_clear(order);if (fd>=0) close(fd);return 0;
}
