#define _GNU_SOURCE
#include "../tests/point1_oracle.h"
#include "../tests/point2_oracle.h"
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

/* Typed adapters to the read-only original single-point functions.
 * The timed subgroup scalar trajectory is independently checked to avoid
 * finite equality/cancellation throughout every measured ADD sequence;
 * these controls do not claim the new full-curve correctness contract.
 */
#define DECLARE_OLD(g) \
extern void avxpos4_bench_p1_r48_g##g##_add(uint64_t *,const uint64_t *,const uint64_t *); \
extern void avxpos4_bench_p1_r48_g##g##_add_unequal(uint64_t *,const uint64_t *,const uint64_t *); \
extern void avxpos4_bench_p1_r48_g##g##_double(uint64_t *,const uint64_t *,const uint64_t *); \
extern void avxpos4_bench_p1_r48_g##g##_from(uint64_t *,const uint64_t *); \
extern void avxpos4_bench_p1_r48_g##g##_to(uint64_t *,const uint64_t *);
DECLARE_OLD(1)
DECLARE_OLD(2)
#define OLD(g,op,layout,words) {"r48_g" #g "_1_" #op,"jacobian",#op,"original","r48",g,layout,words,avxpos4_bench_p1_r48_g##g##_##op}
static const avxpos4_point1_kernel old_kernels[]={
    OLD(1,add,AVXPOS4_P1_FUSED,32),OLD(1,double,AVXPOS4_P1_FUSED,32),OLD(1,add_unequal,AVXPOS4_P1_FUSED,32),
    OLD(2,add,AVXPOS4_P1_FUSED,64),OLD(2,double,AVXPOS4_P1_FUSED,64),OLD(2,add_unequal,AVXPOS4_P1_FUSED,64)};

extern void avxpos4_bench_p1_r48_g1_scalar_double(uint64_t *,const uint64_t *,const uint64_t *);
extern void avxpos4_bench_p1_r48_g1_scalar_chain(uint64_t *,const uint64_t *,unsigned,int);
#define BLST(g) \
static void scalar_g##g##_add(uint64_t *o,const uint64_t *a,const uint64_t *b) \
{ blst_p##g##_add_or_double((blst_p##g *)o,(const blst_p##g *)a,(const blst_p##g *)b,NULL); } \
static void scalar_g##g##_add_unequal(uint64_t *o,const uint64_t *a,const uint64_t *b) \
{ blst_p##g##_add((blst_p##g *)o,(const blst_p##g *)a,(const blst_p##g *)b); } \
static void scalar_g##g##_double(uint64_t *o,const uint64_t *a,const uint64_t *b) \
{ (void)b;blst_p##g##_double((blst_p##g *)o,(const blst_p##g *)a); }
BLST(1)
BLST(2)
#define SCALAR(g,op) {"blst_g" #g "_1_" #op,"jacobian",#op,"blst","blst",g,4,18*g,scalar_g##g##_##op}
static const avxpos4_point1_kernel scalars[]={
    SCALAR(1,add),SCALAR(1,double),SCALAR(1,add_unequal),
    SCALAR(2,add),SCALAR(2,double),SCALAR(2,add_unequal)};
static const avxpos4_point1_kernel hybrids[]={
    {"r48scalar_g1_1_add","jacobian","add","original","r48_scalar",1,2,32,avxpos4_bench_p1_r48_g1_add},
    {"r48scalar_g1_1_double","jacobian","double","original","r48_scalar",1,2,32,avxpos4_bench_p1_r48_g1_scalar_double},
    {"r48scalar_g1_1_add_unequal","jacobian","add_unequal","original","r48_scalar",1,2,32,avxpos4_bench_p1_r48_g1_add_unequal}};
static avxpos4_point1_kernel padded[6];
static const avxpos4_point2_kernel *padded_source[6];
static void setup_padded(void)
{
    static char names[6][96];unsigned n=0;
    const char *ops[]={"add","double","add_unequal"};
    for (unsigned g=1;g<=2;++g) for (unsigned op=0;op<3;++op) {
        const avxpos4_point2_kernel *k=avxpos4_point2_select(g,"jacobian",ops[op]);if (!k) abort();
        snprintf(names[n],sizeof(names[n]),"r52_g%u_pad2_jacobian_%s",g,ops[op]);
        padded[n]=(avxpos4_point1_kernel){names[n],k->coordinates,k->operation,k->formula,"pad2",g,3,k->words,k->run};
        padded_source[n++]=k;
    }
}
static const avxpos4_point2_kernel *pad_source(const avxpos4_point1_kernel *k)
{
    for (unsigned i=0;i<6;++i) if (k==padded+i) return padded_source[i];
    abort();
}

enum { DEPENDENT, BOUNDARY, CHAIN, CHAIN_BOUNDARY };
enum { ROTATIONS=8, MAX_JOBS=160 };
typedef struct { const avxpos4_point1_kernel *k,*dbl;unsigned mode; } Job;
typedef struct {
    _Alignas(64) uint64_t a[ROTATIONS][192],b[ROTATIONS][192];
    uint64_t ra[ROTATIONS][72],rb[ROTATIONS][72];
    p8_oracle single[ROTATIONS][1],short_chain[ROTATIONS][1],last[1];
} Fixture;
static Job jobs[MAX_JOBS];static unsigned job_count;
static volatile uint64_t sink;
static uint64_t rng=UINT64_C(0x724539b8106fcd2a);
static uint64_t random64(void) { rng^=rng<<13;rng^=rng>>7;rng^=rng<<17;return rng; }
static int is_old(const avxpos4_point1_kernel *k) { return !strncmp(k->schedule,"r48",3); }
static unsigned doubles(const Job *j) { return j->mode==CHAIN||j->mode==CHAIN_BOUNDARY?(j->k->group==1?5:4):0; }
static void from_raw(uint64_t *out,const uint64_t *in,const avxpos4_point1_kernel *k)
{
    if (!strcmp(k->schedule,"blst")) { memcpy(out,in,18*k->group*sizeof(uint64_t));return; }
    if (!strcmp(k->schedule,"pad2")) {
        uint64_t raw[72]={0};memcpy(raw,in,3*k->group*6*sizeof(uint64_t));
        if (avxpos4_point2_from_mont384(out,raw,pad_source(k))) abort();
    }
    else if (!is_old(k)) { if (avxpos4_point1_from_mont384(out,in,k)) abort(); }
    else if (k->group==1) avxpos4_bench_p1_r48_g1_from(out,in);
    else avxpos4_bench_p1_r48_g2_from(out,in);
}
static void to_raw(uint64_t *out,const uint64_t *in,const avxpos4_point1_kernel *k)
{
    if (!strcmp(k->schedule,"blst")) { memcpy(out,in,18*k->group*sizeof(uint64_t));return; }
    if (!strcmp(k->schedule,"pad2")) {
        uint64_t raw[72];if (avxpos4_point2_to_mont384(raw,in,pad_source(k))) abort();
        memcpy(out,raw,3*k->group*6*sizeof(uint64_t));
    }
    else if (!is_old(k)) { if (avxpos4_point1_to_mont384(out,in,k)) abort(); }
    else if (k->group==1) avxpos4_bench_p1_r48_g1_to(out,in);
    else avxpos4_bench_p1_r48_g2_to(out,in);
}
static int check_raw(const uint64_t *raw,const p8_oracle want[1],const avxpos4_point1_kernel *k)
{
    p8_oracle actual[1];if (!p1_from_raw(actual,raw,k)) return 0;
    for (unsigned lane=0;lane<1;++lane)
        if (!p8_on_curve(actual+lane,k->group)||!p8_equal(actual+lane,want+lane,k->group)) return 0;
    return 1;
}
static void check_native(const uint64_t *out,const p8_oracle want[1],const avxpos4_point1_kernel *k)
{
    uint64_t raw[72];to_raw(raw,out,k);
    if ((!is_old(k)&&strcmp(k->schedule,"blst")&&(!strcmp(k->schedule,"pad2")?!p2_range(out,pad_source(k)):!p1_range(out,k)))||!check_raw(raw,want,k)) {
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
    const avxpos4_point1_kernel *k=j->k;int dbl=!strcmp(k->operation,"double");
    mpz_t a,b,s,order;mpz_inits(a,b,s,order,NULL);
    mpz_set_str(order,"73eda753299d7d483339d80809a1d80553bda402fffe5bfeffffffff00000001",16);
    for (unsigned rot=0;rot<ROTATIONS;++rot) {
        p8_oracle p[1],q[1];
        for (unsigned lane=0;lane<1;++lane) {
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
        p1_raw(f->ra[rot],p,k,11+rot);p1_raw(f->rb[rot],q,k,79+rot);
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
    const avxpos4_point1_kernel *k=j->k;int dbl=!strcmp(k->operation,"double");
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
            if (j->mode==CHAIN_BOUNDARY && !strcmp(k->schedule,"r48_scalar"))
                avxpos4_bench_p1_r48_g1_scalar_chain(state,b,doubles(j),!strcmp(k->operation,"add_unequal"));
            else {
                k->run(state,state,dbl?NULL:b);
                if (j->mode==CHAIN_BOUNDARY)
                    for (unsigned d=0;d<doubles(j);++d) j->dbl->run(state,state,NULL);
            }
            to_raw(out,state,k);
        }
    } else if (j->mode==CHAIN) {
        unsigned nd=doubles(j);
        for (unsigned i=0;i<calls;++i) {
            if (!strcmp(k->schedule,"r48_scalar"))
                avxpos4_bench_p1_r48_g1_scalar_chain(state,f->b[0],nd,!strcmp(k->operation,"add_unequal"));
            else {
                k->run(state,state,f->b[0]);
                for (unsigned d=0;d<nd;++d) j->dbl->run(state,state,NULL);
            }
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
static const avxpos4_point1_kernel *lookup(const char *name)
{
    for (size_t i=0;i<avxpos4_point1_kernel_count;++i) if (!strcmp(name,avxpos4_point1_kernels[i].name)) return avxpos4_point1_kernels+i;
    for (unsigned i=0;i<6;++i) if (!strcmp(name,old_kernels[i].name)) return old_kernels+i;
    for (unsigned i=0;i<6;++i) if (!strcmp(name,padded[i].name)) return padded+i;
    for (unsigned i=0;i<6;++i) if (!strcmp(name,scalars[i].name)) return scalars+i;
    for (unsigned i=0;i<3;++i) if (!strcmp(name,hybrids[i].name)) return hybrids+i;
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
            const avxpos4_point1_kernel *k=lookup(name),*d=lookup(dbl);
            if (job_count==MAX_JOBS||k->layout!=d->layout||k->group!=d->group||k->words!=d->words||
                strcmp(k->coordinates,d->coordinates)||strcmp(d->operation,"double")||!strcmp(k->operation,"double")||is_old(k)!=is_old(d)||(!strcmp(k->schedule,"pad2"))!=(!strcmp(d->schedule,"pad2"))) abort();
            if (argc>5&&strcmp(argv[5],"boundary")) abort();
            jobs[job_count++]=(Job){k,d,argc>5?CHAIN_BOUNDARY:CHAIN};
        }
        fclose(file);
    } else {
        const avxpos4_point1_kernel *sets[]={avxpos4_point1_kernels,old_kernels,scalars,hybrids,padded};
        size_t counts[]={avxpos4_point1_kernel_count,6,6,3,6};
        for (unsigned set=0;set<5;++set) for (size_t i=0;i<counts[set];++i) {
            jobs[job_count++]=(Job){sets[set]+i,NULL,DEPENDENT};
            jobs[job_count++]=(Job){sets[set]+i,NULL,BOUNDARY};
        }
    }
    if (!job_count||job_count>MAX_JOBS) abort();
    Fixture *fixtures=aligned_alloc(64,job_count*sizeof(*fixtures));if (!fixtures) abort();
    memset(fixtures,0,job_count*sizeof(*fixtures));
    for (unsigned i=0;i<job_count;++i) fixture(fixtures+i,jobs+i,calls);
    int fd=open_cycles();if (fd<0) { perror("perf_event_open");return 1; }
    fprintf(stderr,"cpu=%u calls=%u rounds=%u compiler=%s jobs=%u; one useful point; native dependent or full R384 coordinate boundary; subgroup scalar trajectories checked independently, legacy exceptional defects excluded from its timing domain\n",cpu,calls,rounds,__VERSION__,job_count);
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
