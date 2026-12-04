#define _GNU_SOURCE
#include "../tests/point8_oracle.h"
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
static uint64_t inputs[2][2][5][384];
#define PUBLIC_WRAPPERS(g,w) \
static void public_g##g##_r##w##_add(uint64_t *out,const uint64_t *a,const uint64_t *b) \
{ (void)avxpos4_g##g##_8_add((avxpos4_g##g##_8 *)out,(const avxpos4_g##g##_8 *)a,(const avxpos4_g##g##_8 *)b,w); } \
static void public_g##g##_r##w##_double(uint64_t *out,const uint64_t *a,const uint64_t *b) \
{ (void)b;(void)avxpos4_g##g##_8_double((avxpos4_g##g##_8 *)out,(const avxpos4_g##g##_8 *)a,w); }
PUBLIC_WRAPPERS(1,51)
PUBLIC_WRAPPERS(1,52)
PUBLIC_WRAPPERS(2,51)
PUBLIC_WRAPPERS(2,52)
static avxpos4_point8_kernel selected[8];
static void initialize_selected(void)
{
    const char *names[]={"r51_g1_8_add_selected","r51_g1_8_double_selected", "r52_g1_8_add_selected","r52_g1_8_double_selected",
                        "r51_g2_8_add_selected","r51_g2_8_double_selected", "r52_g2_8_add_selected","r52_g2_8_double_selected"};
    avxpos4_fn functions[]={public_g1_r51_add,public_g1_r51_double,public_g1_r52_add,public_g1_r52_double,
                           public_g2_r51_add,public_g2_r51_double,public_g2_r52_add,public_g2_r52_double};
    for (unsigned i=0;i<8;++i) {
        selected[i]=*avxpos4_point8_select(1+i/4,51+(i%4)/2,i%2?"double":"add");
        selected[i].name=names[i];selected[i].run=functions[i];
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
        for (unsigned w=51;w<=52;++w) p8_pack(inputs[group-1][w-51][s],p,group,w,11+s*31);
    }
}
static const avxpos4_point8_kernel *paired_double(const avxpos4_point8_kernel *k)
{
    if (strstr(k->name,"selected")) return &selected[(k->group-1)*4+(k->radix-51)*2+1];
    for (size_t i=0;i<avxpos4_point8_kernel_count;++i) {
        const avxpos4_point8_kernel *d=&avxpos4_point8_kernels[i];
        if (d->group==k->group&&d->radix==k->radix&&!strcmp(d->sop,k->sop)&&!strcmp(d->operation,"double")) return d;
    }
    abort();
}
static void measure(const avxpos4_point8_kernel *k,unsigned iterations,unsigned streams,unsigned round,int fd,int mixed)
{
    _Alignas(64) uint64_t a[4][384],b[384];
    for (unsigned s=0;s<4;++s) memcpy(a[s],inputs[k->group-1][k->radix-51][s],k->words*sizeof(uint64_t));
    memcpy(b,inputs[k->group-1][k->radix-51][4],k->words*sizeof(uint64_t));
    avxpos4_fn run=k->run,dbl=mixed?paired_double(k)->run:NULL;
    for (unsigned n=0;n<256;++n) {
        run(a[n%streams],a[n%streams],b);
        if (mixed) dbl(a[n%streams],a[n%streams],NULL);
    }
    uint64_t wall=ns();
    if (fd>=0&&(ioctl(fd,PERF_EVENT_IOC_RESET,0)||ioctl(fd,PERF_EVENT_IOC_ENABLE,0))) { perror("enable PMU");exit(1); }
    _mm_lfence();uint64_t start=__rdtsc();
    if (mixed) {
        for (unsigned n=0;n<iterations;++n) { run(a[0],a[0],b);dbl(a[0],a[0],NULL); }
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
    uint64_t calls=(uint64_t)iterations*streams*(mixed?2:1);
    printf("%u,%s,%s,%u,512,8,g%u_8,%s,%s,%s,%u,%" PRIu64 ",%" PRIu64 ",",
        round,k->name,mixed?"mixed_add_double":streams==1?"dependent":"independent4",k->radix,k->group,
        mixed?"add_double":k->operation,!strcmp(k->sop,"none")?"baseline":"sop",k->sop,streams,calls,stop-start);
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
    initialize_selected();
    size_t total=avxpos4_point8_kernel_count+8;
    const avxpos4_point8_kernel **kernels=calloc(total,sizeof(*kernels));
    size_t *order=calloc(total,sizeof(*order));if (!order||!kernels) return 1;
    for (size_t i=0;i<total;++i) kernels[i]=i<avxpos4_point8_kernel_count?&avxpos4_point8_kernels[i]:&selected[i-avxpos4_point8_kernel_count];
    size_t count=0;
    for (size_t i=0;i<total;++i) if (matches(kernels[i]->name,filter)) order[count++]=i;
    if (!count) { free(order);free(kernels);if (fd>=0) close(fd);return 2; }
    puts("round,kernel,mode,radix,vector_bits,instances,layout,operation,organization,inner,streams,calls,tsc_ticks,pmu_cycles,wall_ns,pmu_enabled_ns,pmu_running_ns,placement,implementation_kind");
    for (unsigned r=0;r<rounds;++r) {
        for (size_t i=count-1;i>0;--i) { size_t j=random64()%(i+1),t=order[i];order[i]=order[j];order[j]=t; }
        for (size_t i=0;i<count;++i) {
            const avxpos4_point8_kernel *k=kernels[order[i]];
            measure(k,iterations,r%2?4:1,r,fd,0);measure(k,iterations,r%2?1:4,r,fd,0);
            if (!strcmp(k->operation,"add")) measure(k,iterations,1,r,fd,1);
        }
    }
    fprintf(stderr,"completed=%zu kernels checksum=%016" PRIx64 "\n",count,sink);
    free(order);free(kernels);if (fd>=0) close(fd);return 0;
}
