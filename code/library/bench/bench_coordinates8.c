#define _GNU_SOURCE
#include "../tests/jacobian8_oracle.h"
#include <errno.h>
#include <inttypes.h>
#include <linux/perf_event.h>
#include <sched.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>
#include <x86intrin.h>

static volatile uint64_t sink;
static uint64_t state=UINT64_C(0x706f696e74387779);
static uint64_t random64(void)
{ state^=state<<13;state^=state>>7;state^=state<<17;return state; }
static uint64_t ns(void)
{
    struct timespec t;clock_gettime(CLOCK_MONOTONIC_RAW,&t);
    return (uint64_t)t.tv_sec*UINT64_C(1000000000)+(uint64_t)t.tv_nsec;
}
static int open_cycles(void)
{
    struct perf_event_attr attr;memset(&attr,0,sizeof(attr));
    attr.type=PERF_TYPE_HARDWARE;attr.size=sizeof(attr);attr.config=PERF_COUNT_HW_CPU_CYCLES;
    attr.disabled=1;attr.exclude_kernel=1;attr.exclude_hv=1;attr.pinned=1;
    attr.read_format=PERF_FORMAT_TOTAL_TIME_ENABLED|PERF_FORMAT_TOTAL_TIME_RUNNING;
    return (int)syscall(__NR_perf_event_open,&attr,0,-1,-1,0);
}
typedef struct {
    const char *name,*operation,*formula,*sop;
    unsigned radix,group,words,jacobian,selected;
    avxpos4_fn run;
} coordinate_kernel;
static uint64_t inputs[2][2][2][5][384];
static coordinate_kernel *kernels;
static size_t total;
#define HOM_WRAPPERS(g,w) \
static void hom_g##g##_r##w##_add(uint64_t *out,const uint64_t *a,const uint64_t *b) \
{ (void)avxpos4_g##g##_8_add((avxpos4_g##g##_8 *)out,(const avxpos4_g##g##_8 *)a,(const avxpos4_g##g##_8 *)b,w); } \
static void hom_g##g##_r##w##_double(uint64_t *out,const uint64_t *a,const uint64_t *b) \
{ (void)b;(void)avxpos4_g##g##_8_double((avxpos4_g##g##_8 *)out,(const avxpos4_g##g##_8 *)a,w); }
HOM_WRAPPERS(1,51)
HOM_WRAPPERS(1,52)
HOM_WRAPPERS(2,51)
HOM_WRAPPERS(2,52)
#define JAC_WRAPPERS(g,w) \
static void jac_g##g##_r##w##_add(uint64_t *out,const uint64_t *a,const uint64_t *b) \
{ (void)avxpos4_g##g##_jac8_add((avxpos4_g##g##_jac8 *)out,(const avxpos4_g##g##_jac8 *)a,(const avxpos4_g##g##_jac8 *)b,w); } \
static void jac_g##g##_r##w##_double(uint64_t *out,const uint64_t *a,const uint64_t *b) \
{ (void)b;(void)avxpos4_g##g##_jac8_double((avxpos4_g##g##_jac8 *)out,(const avxpos4_g##g##_jac8 *)a,w); }
JAC_WRAPPERS(1,51)
JAC_WRAPPERS(1,52)
JAC_WRAPPERS(2,51)
JAC_WRAPPERS(2,52)
static void initialize_kernels(void)
{
    total=avxpos4_jacobian8_kernel_count+16;
    kernels=calloc(total,sizeof(*kernels));if (!kernels) abort();
    for (size_t i=0;i<avxpos4_jacobian8_kernel_count;++i) {
        const avxpos4_jacobian8_kernel *k=&avxpos4_jacobian8_kernels[i];
        kernels[i]=(coordinate_kernel){k->name,k->operation,k->formula,k->sop,k->radix,k->group,k->words,1,0,k->run};
    }
    const char *names[]={"r51_g1_hom8_add_selected","r51_g1_hom8_double_selected", "r52_g1_hom8_add_selected","r52_g1_hom8_double_selected",
                        "r51_g2_hom8_add_selected","r51_g2_hom8_double_selected", "r52_g2_hom8_add_selected","r52_g2_hom8_double_selected"};
    avxpos4_fn functions[]={hom_g1_r51_add,hom_g1_r51_double,hom_g1_r52_add,hom_g1_r52_double,
                           hom_g2_r51_add,hom_g2_r51_double,hom_g2_r52_add,hom_g2_r52_double};
    for (unsigned i=0;i<8;++i) {
        const avxpos4_point8_kernel *k=avxpos4_point8_select(1+i/4,51+(i%4)/2,i%2?"double":"add");
        kernels[avxpos4_jacobian8_kernel_count+i]=(coordinate_kernel){names[i],k->operation,"rcb_sop",k->sop,k->radix,k->group,k->words,0,1,functions[i]};
    }
    const char *jac_names[]={"r51_g1_jac8_add_selected","r51_g1_jac8_double_selected", "r52_g1_jac8_add_selected","r52_g1_jac8_double_selected",
                            "r51_g2_jac8_add_selected","r51_g2_jac8_double_selected", "r52_g2_jac8_add_selected","r52_g2_jac8_double_selected"};
    avxpos4_fn jac_functions[]={jac_g1_r51_add,jac_g1_r51_double,jac_g1_r52_add,jac_g1_r52_double,
                               jac_g2_r51_add,jac_g2_r51_double,jac_g2_r52_add,jac_g2_r52_double};
    for (unsigned i=0;i<8;++i) {
        const avxpos4_jacobian8_kernel *k=avxpos4_jacobian8_select(1+i/4,51+(i%4)/2,i%2?"double":"add");
        kernels[avxpos4_jacobian8_kernel_count+8+i]=(coordinate_kernel){jac_names[i],k->operation,k->formula,k->sop,k->radix,k->group,k->words,1,1,jac_functions[i]};
    }
}
static int matches(const char *name,const char *filter)
{
    if (!filter) return 1;
    /* A | separated set of substrings enables bounded tie checks. */
    while (*filter) {
        const char *end=strchr(filter,'|');
        size_t n=end?(size_t)(end-filter):strlen(filter);
        for (const char *p=name;*p;++p) if (!strncmp(p,filter,n)) return 1;
        if (!end) break;
        filter=end+1;
    }
    return 0;
}
static void initialize(void)
{
    for (unsigned group=1;group<=2;++group) for (unsigned s=0;s<5;++s) {
        p8_oracle p[8];
        for (unsigned lane=0;lane<8;++lane) p8_seed(&p[lane],group,UINT64_C(0x10262026)+s*37+lane,0);
        for (unsigned w=51;w<=52;++w) {
            p8_pack(inputs[0][group-1][w-51][s],p,group,w,11+s*31);
            j8_pack(inputs[1][group-1][w-51][s],p,group,w,11+s*31);
        }
    }
}
static avxpos4_fn paired_double(const coordinate_kernel *k)
{
    for (size_t i=0;i<total;++i) {
        const coordinate_kernel *d=&kernels[i];
        if (d->selected&&d->jacobian==k->jacobian&&d->group==k->group&&d->radix==k->radix&&!strcmp(d->operation,"double")) return d->run;
    }
    abort();
}
static void measure(const coordinate_kernel *k,unsigned iterations,unsigned streams,unsigned round,int fd,unsigned doubles)
{
    _Alignas(64) uint64_t a[4][384],b[384];
    for (unsigned s=0;s<4;++s) memcpy(a[s],inputs[k->jacobian][k->group-1][k->radix-51][s],k->words*sizeof(uint64_t));
    memcpy(b,inputs[k->jacobian][k->group-1][k->radix-51][4],k->words*sizeof(uint64_t));
    avxpos4_fn run=k->run,dbl=doubles?paired_double(k):NULL;
    for (unsigned n=0;n<256;++n) {
        run(a[n%streams],a[n%streams],b);
        for (unsigned d=0;d<doubles;++d) dbl(a[n%streams],a[n%streams],NULL);
    }
    uint64_t wall=ns();
    if (fd>=0&&(ioctl(fd,PERF_EVENT_IOC_RESET,0)||ioctl(fd,PERF_EVENT_IOC_ENABLE,0))) { perror("enable PMU");exit(1); }
    _mm_lfence();uint64_t start=__rdtsc();
    if (doubles) {
        for (unsigned n=0;n<iterations;++n) {
            run(a[0],a[0],b);
            for (unsigned d=0;d<doubles;++d) dbl(a[0],a[0],NULL);
        }
    } else if (streams==1) {
        for (unsigned n=0;n<iterations;++n) run(a[0],a[0],b);
    } else {
        for (unsigned n=0;n<iterations;++n) {
            run(a[0],a[0],b);run(a[1],a[1],b);run(a[2],a[2],b);run(a[3],a[3],b);
        }
    }
    unsigned aux;uint64_t stop=__rdtscp(&aux);_mm_lfence();
    if (fd>=0&&ioctl(fd,PERF_EVENT_IOC_DISABLE,0)) { perror("disable PMU");exit(1); }
    uint64_t elapsed=ns()-wall;
    struct {uint64_t value,enabled,running;} counter={0,0,0};
    if (fd>=0&&read(fd,&counter,sizeof(counter))!=sizeof(counter)) { perror("read PMU");exit(1); }
    sink^=a[0][0]^a[streams-1][k->words-1];
    uint64_t calls=(uint64_t)iterations*streams*(doubles+1);
    char mode[64],operation[64];
    if (doubles) {
        snprintf(mode,sizeof(mode),"chain_add_%udouble",doubles);
        snprintf(operation,sizeof(operation),"add_%udouble",doubles);
    } else {
        snprintf(mode,sizeof(mode),"%s",streams==1?"dependent":"independent4");
        snprintf(operation,sizeof(operation),"%s",k->operation);
    }
    printf("%u,%s,%s,%u,512,8,g%u_%s8,%s,%s,%s,%u,%" PRIu64 ",%" PRIu64 ",",
        round,k->name,mode,k->radix,k->group,k->jacobian?"jac":"hom",
        operation,k->formula,k->sop,streams,calls,stop-start);
    if (fd>=0&&counter.enabled==counter.running&&counter.running) printf("%" PRIu64,counter.value);
    printf(",%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",point_chain,native\n",elapsed,counter.enabled,counter.running);
}
int main(int argc,char **argv)
{
    unsigned iterations=argc>1?(unsigned)strtoul(argv[1],NULL,10):1024;
    unsigned rounds=argc>2?(unsigned)strtoul(argv[2],NULL,10):9;
    unsigned cpu=argc>3?(unsigned)strtoul(argv[3],NULL,10):1;
    const char *filter=argc>4?argv[4]:NULL;
    if (!iterations||!rounds||cpu>=CPU_SETSIZE) return 2;
    if (!avxpos4_cpu_supports_ifma()) return 77;
    cpu_set_t cpus;CPU_ZERO(&cpus);CPU_SET(cpu,&cpus);
    if (sched_setaffinity(0,sizeof(cpus),&cpus)) { perror("sched_setaffinity");return 1; }
    int fd=open_cycles();
    fprintf(stderr,"cpu=%u iterations=%u rounds=%u counter=%s compiler=%s; valid subgroup inputs; boundaries outside timing\n",
            cpu,iterations,rounds,fd>=0?"PMU cycles + TSC ticks":"TSC ticks only",__VERSION__);
    if (fd<0) fprintf(stderr,"perf_event_open: %s\n",strerror(errno));
    initialize();
    initialize_kernels();
    size_t *order=calloc(total,sizeof(*order));if (!order) return 1;
    size_t count=0;
    for (size_t i=0;i<total;++i) if (matches(kernels[i].name,filter)) order[count++]=i;
    if (!count) { free(order);free(kernels);if (fd>=0) close(fd);return 2; }
    puts("round,kernel,mode,radix,vector_bits,instances,layout,operation,organization,inner,streams,calls,tsc_ticks,pmu_cycles,wall_ns,pmu_enabled_ns,pmu_running_ns,placement,implementation_kind");
    for (unsigned r=0;r<rounds;++r) {
        for (size_t i=count-1;i>0;--i) { size_t j=random64()%(i+1),t=order[i];order[i]=order[j];order[j]=t; }
        for (size_t i=0;i<count;++i) {
            const coordinate_kernel *k=&kernels[order[i]];
            measure(k,iterations,r%2?4:1,r,fd,0);measure(k,iterations,r%2?1:4,r,fd,0);
            if (k->selected&&!strcmp(k->operation,"add")) {
                measure(k,iterations,1,r,fd,1);
                measure(k,iterations,1,r,fd,4);
                measure(k,iterations,1,r,fd,16);
            }
        }
    }
    fprintf(stderr,"completed=%zu kernels checksum=%016" PRIx64 "\n",count,sink);
    free(order);free(kernels);if (fd>=0) close(fd);return 0;
}
