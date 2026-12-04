#define _GNU_SOURCE
#include "../tests/point2_oracle.h"
#include "../tests/point4_oracle.h"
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

/* Typed adapters to the read-only original two-point functions.
 * The timed subgroup scalar trajectory is independently checked to avoid
 * finite equality/cancellation throughout every measured ADD sequence;
 * these controls do not claim the new full-curve correctness contract.
 */
#define DECLARE_OLD(g) \
extern void avxpos4_bench_p2_r48_g##g##_add(uint64_t *,const uint64_t *,const uint64_t *); \
extern void avxpos4_bench_p2_r48_g##g##_add_unequal(uint64_t *,const uint64_t *,const uint64_t *); \
extern void avxpos4_bench_p2_r48_g##g##_double(uint64_t *,const uint64_t *,const uint64_t *); \
extern void avxpos4_bench_p2_r48_g##g##_from(uint64_t *,const uint64_t *); \
extern void avxpos4_bench_p2_r48_g##g##_to(uint64_t *,const uint64_t *);
DECLARE_OLD(1)
DECLARE_OLD(2)
#define OLD(g,op,layout,words) {"r48_g" #g "_2_" #op,"jacobian",#op,"original","r48",g,layout,words,avxpos4_bench_p2_r48_g##g##_##op}
static const avxpos4_point2_kernel old_kernels[]={
    OLD(1,add,AVXPOS4_P2_FUSED,64),OLD(1,double,AVXPOS4_P2_FUSED,64),OLD(1,add_unequal,AVXPOS4_P2_FUSED,64),
    OLD(2,add,AVXPOS4_P2_FUSED,128),OLD(2,double,AVXPOS4_P2_FUSED,128),OLD(2,add_unequal,AVXPOS4_P2_FUSED,128)};

static avxpos4_point2_kernel padded[10];
static const avxpos4_point4_kernel *padded_source[10];
static void setup_padded(void)
{
    static char names[10][96];unsigned n=0;
    const char *coords[]={"homogeneous","jacobian"};
    const char *ops[]={"add","double","add_unequal"};
    for (unsigned g=1;g<=2;++g) for (unsigned c=0;c<2;++c) for (unsigned op=0;op<(c?3u:2u);++op) {
        const avxpos4_point4_kernel *k=avxpos4_point4_select(g,coords[c],ops[op]);if (!k) abort();
        snprintf(names[n],sizeof(names[n]),"r52_g%u_pad4_%s_%s",g,coords[c],ops[op]);
        padded[n]=(avxpos4_point2_kernel){names[n],k->coordinates,k->operation,k->formula,"pad4",g,3,k->words,k->run};
        padded_source[n++]=k;
    }
    if (n!=10) abort();
}
static const avxpos4_point4_kernel *pad_source(const avxpos4_point2_kernel *k)
{
    for (unsigned i=0;i<10;++i) if (k==padded+i) return padded_source[i];
    abort();
}

enum { DEPENDENT, BOUNDARY, CHAIN, CHAIN_BOUNDARY };
enum { ROTATIONS=8, MAX_JOBS=160 };
typedef struct { const avxpos4_point2_kernel *k,*dbl;unsigned mode; } Job;
typedef struct {
    _Alignas(64) uint64_t a[ROTATIONS][192],b[ROTATIONS][192];
    uint64_t ra[ROTATIONS][72],rb[ROTATIONS][72];
    p8_oracle single[ROTATIONS][2],short_chain[ROTATIONS][2],last[2];
} Fixture;
static Job jobs[MAX_JOBS];static unsigned job_count;
static volatile uint64_t sink;
static uint64_t rng=UINT64_C(0x724539b8106fcd2a);
static uint64_t random64(void) { rng^=rng<<13;rng^=rng>>7;rng^=rng<<17;return rng; }
static int is_old(const avxpos4_point2_kernel *k) { return !strcmp(k->schedule,"r48"); }
static unsigned doubles(const Job *j) { return j->mode==CHAIN||j->mode==CHAIN_BOUNDARY?(j->k->group==1?5:4):0; }
static void from_raw(uint64_t *out,const uint64_t *in,const avxpos4_point2_kernel *k)
{
    if (!strcmp(k->schedule,"pad4")) {
        uint64_t raw[144]={0};memcpy(raw,in,2*3*k->group*6*sizeof(uint64_t));
        if (!strcmp(k->coordinates,"homogeneous")) {
            blst_fp one;p8_small(&one,1);
            for (unsigned lane=2;lane<4;++lane) memcpy(raw+(lane*3+1)*k->group*6,one.l,sizeof(one));
        }
        if (avxpos4_point4_from_mont384(out,raw,pad_source(k))) abort();
    }
    else if (!is_old(k)) { if (avxpos4_point2_from_mont384(out,in,k)) abort(); }
    else if (k->group==1) avxpos4_bench_p2_r48_g1_from(out,in);
    else avxpos4_bench_p2_r48_g2_from(out,in);
}
static void to_raw(uint64_t *out,const uint64_t *in,const avxpos4_point2_kernel *k)
{
    if (!strcmp(k->schedule,"pad4")) {
        uint64_t raw[144];if (avxpos4_point4_to_mont384(raw,in,pad_source(k))) abort();
        memcpy(out,raw,2*3*k->group*6*sizeof(uint64_t));
    }
    else if (!is_old(k)) { if (avxpos4_point2_to_mont384(out,in,k)) abort(); }
    else if (k->group==1) avxpos4_bench_p2_r48_g1_to(out,in);
    else avxpos4_bench_p2_r48_g2_to(out,in);
}
static int check_raw(const uint64_t *raw,const p8_oracle want[2],const avxpos4_point2_kernel *k)
{
    p8_oracle actual[2];if (!p2_from_raw(actual,raw,k)) return 0;
    for (unsigned lane=0;lane<2;++lane)
        if (!p8_on_curve(actual+lane,k->group)||!p8_equal(actual+lane,want+lane,k->group)) return 0;
    return 1;
}
static void check_native(const uint64_t *out,const p8_oracle want[2],const avxpos4_point2_kernel *k)
{
    uint64_t raw[72];to_raw(raw,out,k);
    if ((!is_old(k)&&(!strcmp(k->schedule,"pad4")?!p4_range(out,pad_source(k)):!p2_range(out,k)))||!check_raw(raw,want,k)) {
        fprintf(stderr,"FAIL benchmark result %s\n",k->name);exit(1);
    }
}
static void scalar_point(p8_oracle *out,const mpz_t scalar,unsigned group)
{
    unsigned char bytes[32]={0};size_t n=0;mpz_export(bytes,&n,-1,1,0,0,scalar);
    memset(out,0,sizeof(*out));
    if (group==1) blst_p1_mult(&out->p1,blst_p1_generator(),bytes,255);
    else blst_p2_mult(&out->p2,blst_p2_generator(),bytes,255);
}
static void fixture(Fixture *f,const Job *j,unsigned calls)
{
    const avxpos4_point2_kernel *k=j->k;int dbl=!strcmp(k->operation,"double");
    mpz_t a,b,s,order;mpz_inits(a,b,s,order,NULL);
    mpz_set_str(order,"73eda753299d7d483339d80809a1d80553bda402fffe5bfeffffffff00000001",16);
    for (unsigned rot=0;rot<ROTATIONS;++rot) {
        p8_oracle p[2],q[2];
        for (unsigned lane=0;lane<2;++lane) {
            mpz_set_ui(a,1000+rot*31+lane*17);mpz_set_ui(b,17+rot*5+lane*4);
            scalar_point(p+lane,a,k->group);scalar_point(q+lane,b,k->group);
            if (dbl) mpz_mul_2exp(s,a,1);else mpz_add(s,a,b);
            scalar_point(f->single[rot]+lane,s,k->group);
            mpz_mul_2exp(s,s,doubles(j));mpz_mod(s,s,order);
            scalar_point(f->short_chain[rot]+lane,s,k->group);
            if (!rot && (j->mode==DEPENDENT||j->mode==CHAIN)) {
                mpz_set(s,a);
                for (unsigned i=0;i<calls;++i) {
                    if (dbl) mpz_mul_2exp(s,s,1);
                    else {
                        /* Full proof for every timed unequal/legacy ADD input. */
                        if (mpz_cmp(s,b)==0||mpz_sgn(s)==0) abort();
                        mpz_add(s,s,b);mpz_mod(s,s,order);
                        if (!mpz_sgn(s)) abort();
                        mpz_mul_2exp(s,s,doubles(j));
                    }
                    mpz_mod(s,s,order);
                }
                scalar_point(f->last+lane,s,k->group);
            }
        }
        p2_raw(f->ra[rot],p,k,11+rot);p2_raw(f->rb[rot],q,k,79+rot);
        from_raw(f->a[rot],f->ra[rot],k);from_raw(f->b[rot],f->rb[rot],k);
    }
    mpz_clears(a,b,s,order,NULL);
}
static uint64_t ns(void)
{ struct timespec t;clock_gettime(CLOCK_MONOTONIC_RAW,&t);return (uint64_t)t.tv_sec*1000000000+t.tv_nsec; }
static int open_cycles(void)
{
    struct perf_event_attr a;memset(&a,0,sizeof(a));a.type=PERF_TYPE_HARDWARE;a.size=sizeof(a);a.config=PERF_COUNT_HW_CPU_CYCLES;
    a.disabled=1;a.exclude_kernel=1;a.exclude_hv=1;a.pinned=1;a.read_format=PERF_FORMAT_TOTAL_TIME_ENABLED|PERF_FORMAT_TOTAL_TIME_RUNNING;
    return (int)syscall(__NR_perf_event_open,&a,0,-1,-1,0);
}
static void measure(const Job *j,const Fixture *f,unsigned calls,unsigned round,int fd)
{
    const avxpos4_point2_kernel *k=j->k;int dbl=!strcmp(k->operation,"double");
    _Alignas(64) uint64_t state[192],b[192],out[72];
    for (unsigned rot=0;rot<ROTATIONS;++rot) {
        k->run(state,f->a[rot],dbl?NULL:f->b[rot]);check_native(state,f->single[rot],k);
    }
    memcpy(state,f->a[0],k->words*sizeof(uint64_t));
    struct { uint64_t value,enabled,running; } counter={0,0,0},prior={0,0,0};
    if (read(fd,&prior,sizeof(prior))!=sizeof(prior)) { perror("PMU prior");exit(1); }
    uint64_t wall=ns();
    if (ioctl(fd,PERF_EVENT_IOC_RESET,0)||ioctl(fd,PERF_EVENT_IOC_ENABLE,0)) { perror("PMU enable");exit(1); }
    _mm_lfence();uint64_t start=__rdtsc();
    if (j->mode==BOUNDARY||j->mode==CHAIN_BOUNDARY) {
        for (unsigned i=0;i<calls;++i) {
            unsigned rot=i%ROTATIONS;from_raw(state,f->ra[rot],k);
            if (!dbl) from_raw(b,f->rb[rot],k);
            k->run(state,state,dbl?NULL:b);
            if (j->mode==CHAIN_BOUNDARY)
                for (unsigned d=0;d<doubles(j);++d) j->dbl->run(state,state,NULL);
            to_raw(out,state,k);
        }
    } else if (j->mode==CHAIN) {
        unsigned nd=doubles(j);
        for (unsigned i=0;i<calls;++i) {
            k->run(state,state,f->b[0]);
            for (unsigned d=0;d<nd;++d) j->dbl->run(state,state,NULL);
        }
    } else for (unsigned i=0;i<calls;++i) k->run(state,state,dbl?NULL:f->b[0]);
    unsigned aux;uint64_t stop=__rdtscp(&aux);_mm_lfence();
    if (ioctl(fd,PERF_EVENT_IOC_DISABLE,0)) { perror("PMU disable");exit(1); }
    uint64_t elapsed=ns()-wall;
    if (read(fd,&counter,sizeof(counter))!=sizeof(counter)) { perror("PMU read");exit(1); }
    counter.enabled-=prior.enabled;counter.running-=prior.running;
    if (!counter.running||counter.running!=counter.enabled) { fprintf(stderr,"FAIL multiplexed PMU\n");exit(1); }
    if (j->mode==BOUNDARY||j->mode==CHAIN_BOUNDARY) {
        const p8_oracle *want=j->mode==CHAIN_BOUNDARY?f->short_chain[(calls-1)%ROTATIONS]:f->single[(calls-1)%ROTATIONS];
        if (!check_raw(out,want,k)) { fprintf(stderr,"FAIL boundary %s\n",k->name);exit(1); }
    } else check_native(state,f->last,k);
    sink^=state[0];
    for (unsigned rot=0;rot<ROTATIONS;++rot) {
        k->run(state,f->a[rot],dbl?NULL:f->b[rot]);check_native(state,f->single[rot],k);
    }
    printf("%u,%s,%s,%u,%s,%s,%s,%u,%u,%u,%u,%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%s\n",
        round,k->name,j->mode==BOUNDARY?"boundary":j->mode==CHAIN?"chain":j->mode==CHAIN_BOUNDARY?"chain_boundary":"dependent",k->group,k->coordinates,k->operation,k->schedule,
        k->layout,k->words,calls,1+doubles(j),stop-start,counter.value,elapsed,counter.enabled,counter.running,j->dbl?j->dbl->name:"");
}
static const avxpos4_point2_kernel *lookup(const char *name)
{
    for (size_t i=0;i<avxpos4_point2_kernel_count;++i) if (!strcmp(name,avxpos4_point2_kernels[i].name)) return avxpos4_point2_kernels+i;
    for (unsigned i=0;i<6;++i) if (!strcmp(name,old_kernels[i].name)) return old_kernels+i;
    for (unsigned i=0;i<10;++i) if (!strcmp(name,padded[i].name)) return padded+i;
    fprintf(stderr,"Unknown kernel %s\n",name);exit(2);
}
static int same_group(const Job *a,const Job *b)
{ return a->mode==b->mode&&a->k->group==b->k->group&&!strcmp(a->k->coordinates,b->k->coordinates)&&!strcmp(a->k->operation,b->k->operation); }
int main(int argc,char **argv)
{
    unsigned calls=argc>1?(unsigned)strtoul(argv[1],NULL,10):2048,rounds=argc>2?(unsigned)strtoul(argv[2],NULL,10):7;
    unsigned cpu=argc>3?(unsigned)strtoul(argv[3],NULL,10):1;
    if (!calls||calls>65536||!rounds||rounds>100||cpu>=CPU_SETSIZE) return 2;
    if (!avxpos4_cpu_supports_ifma()) return 77;
    cpu_set_t cpus;CPU_ZERO(&cpus);CPU_SET(cpu,&cpus);if (sched_setaffinity(0,sizeof(cpus),&cpus)) { perror("affinity");return 1; }
    setup_padded();
    if (argc>4) {
        FILE *file=fopen(argv[4],"r");if (!file) { perror(argv[4]);return 2; }
        char name[200],dbl[200];
        while (fscanf(file,"%199s %199s",name,dbl)==2) {
            const avxpos4_point2_kernel *k=lookup(name),*d=lookup(dbl);
            if (job_count==MAX_JOBS||k->layout!=d->layout||k->group!=d->group||k->words!=d->words||
                strcmp(k->coordinates,d->coordinates)||strcmp(d->operation,"double")||!strcmp(k->operation,"double")||is_old(k)!=is_old(d)||(!strcmp(k->schedule,"pad4"))!=(!strcmp(d->schedule,"pad4"))) abort();
            if (argc>5&&strcmp(argv[5],"boundary")) abort();
            jobs[job_count++]=(Job){k,d,argc>5?CHAIN_BOUNDARY:CHAIN};
        }
        fclose(file);
    } else {
        for (size_t i=0;i<avxpos4_point2_kernel_count+16;++i) {
            const avxpos4_point2_kernel *k=i<avxpos4_point2_kernel_count?avxpos4_point2_kernels+i:
                i<avxpos4_point2_kernel_count+6?old_kernels+i-avxpos4_point2_kernel_count:padded+i-avxpos4_point2_kernel_count-6;
            jobs[job_count++]=(Job){k,NULL,DEPENDENT};jobs[job_count++]=(Job){k,NULL,BOUNDARY};
        }
    }
    if (!job_count||job_count>MAX_JOBS) abort();
    Fixture *fixtures=aligned_alloc(64,job_count*sizeof(*fixtures));if (!fixtures) abort();
    memset(fixtures,0,job_count*sizeof(*fixtures));
    for (unsigned i=0;i<job_count;++i) fixture(fixtures+i,jobs+i,calls);
    int fd=open_cycles();if (fd<0) { perror("perf_event_open");return 1; }
    fprintf(stderr,"cpu=%u calls=%u rounds=%u compiler=%s jobs=%u; two useful points; native dependent or full R384 coordinate boundary; subgroup scalar trajectories checked independently, legacy exceptional defects excluded from its timing domain\n",cpu,calls,rounds,__VERSION__,job_count);
    unsigned groups[MAX_JOBS],ng=0,which[MAX_JOBS],counts[MAX_JOBS]={0},members[MAX_JOBS][MAX_JOBS];
    for (unsigned i=0;i<job_count;++i) {
        unsigned g=0;while (g<ng&&!same_group(jobs+i,jobs+groups[g])) ++g;
        if (g==ng) groups[ng++]=i;
        members[g][counts[g]++]=i;which[g]=g;
    }
    puts("round,kernel,mode,group,coordinates,operation,schedule,layout,words,calls,point_operations_per_call,tsc_ticks,pmu_cycles,wall_ns,pmu_enabled_ns,pmu_running_ns,double_kernel");
    for (unsigned round=0;round<rounds;++round) {
        for (unsigned i=ng-1;i>0;--i) { unsigned p=(unsigned)(random64()%(i+1)),t=which[i];which[i]=which[p];which[p]=t; }
        for (unsigned gi=0;gi<ng;++gi) {
            unsigned g=which[gi],n=counts[g];
            /* Rotate candidates, reverse each round, keep each comparison
             * group adjacent. No interleaved measurements by another process. */
            unsigned start=(unsigned)(random64()%n);
            for (unsigned i=0;i<n;++i) {
                unsigned p=(start+(round%2?n-1-i:i))%n,id=members[g][p];
                measure(jobs+id,fixtures+id,calls,round,fd);
            }
        }
        fflush(stdout);fprintf(stderr,"round %u/%u complete\n",round+1,rounds);
    }
    fprintf(stderr,"PASS %u jobs; eight BLST scalar fixtures checked before/after every sample, final timed results checked; checksum=%016" PRIx64 "\n",job_count,sink);
    close(fd);free(fixtures);return 0;
}
