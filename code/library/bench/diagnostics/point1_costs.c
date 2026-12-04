/* Attribution-only experiment. Reuses frozen-library entry points and fixtures;
 * no production code changes. Only old all-vector and selected R52 paths. */
#define main point1_historical_main
#include "../bench_point1.c"
#undef main

enum { COST_IMPORT, COST_EXPORT, COST_TRANSPORT, COST_MATH, COST_BOUNDARY };
static const char *cost_modes[]={"import","export","transport","math_reset","boundary_reset"};
typedef struct {
    const avxpos4_point1_kernel *k,*d;
    unsigned mode,nd,fixture_index;
} CostJob;
static CostJob cost_jobs[64];
static unsigned cost_count;
static Fixture cost_fixtures[2][4];

/* Both arithmetic modes reset to the same eight projective inputs on every
 * invocation. The native mode copies preconverted a/b; boundary mode imports
 * those exact a/b values and exports the result. No dependent-vs-reset mismatch.
 * Reset-copy and normal harness overhead remain in the measured native mode. */
__attribute__((noinline))
static void cost_run(const CostJob *j,unsigned calls,uint64_t *state,
                     uint64_t *b,uint64_t *out)
{
    const avxpos4_point1_kernel *k=j->k;
    const Fixture *f=&cost_fixtures[is_old(k)?0:1][j->fixture_index];
    if (j->mode==COST_IMPORT) {
        for (unsigned i=0;i<calls;++i) from_raw(state,f->ra[i%ROTATIONS],k);
    } else if (j->mode==COST_EXPORT) {
        for (unsigned i=0;i<calls;++i) to_raw(out,f->a[i%ROTATIONS],k);
    } else if (j->mode==COST_TRANSPORT) {
        for (unsigned i=0;i<calls;++i) {
            unsigned rot=i%ROTATIONS;
            from_raw(state,f->ra[rot],k);from_raw(b,f->rb[rot],k);
            to_raw(out,state,k);
        }
    } else if (j->mode==COST_MATH) {
        for (unsigned i=0;i<calls;++i) {
            unsigned rot=i%ROTATIONS;
            memcpy(state,f->a[rot],k->words*sizeof(uint64_t));
            memcpy(b,f->b[rot],k->words*sizeof(uint64_t));
            k->run(state,state,b);
            for (unsigned d=0;d<j->nd;++d) j->d->run(state,state,NULL);
        }
    } else {
        for (unsigned i=0;i<calls;++i) {
            unsigned rot=i%ROTATIONS;
            from_raw(state,f->ra[rot],k);from_raw(b,f->rb[rot],k);
            k->run(state,state,b);
            for (unsigned d=0;d<j->nd;++d) j->d->run(state,state,NULL);
            to_raw(out,state,k);
        }
    }
}

static void cost_check(const CostJob *j,unsigned calls,const uint64_t *state,
                       const uint64_t *out)
{
    const avxpos4_point1_kernel *k=j->k;
    unsigned rot=(calls-1)%ROTATIONS;
    const Fixture *f=&cost_fixtures[is_old(k)?0:1][j->fixture_index];
    uint64_t raw[72];
    if (j->mode==COST_IMPORT||j->mode==COST_MATH) to_raw(raw,state,k);
    else memcpy(raw,out,18*k->group*sizeof(uint64_t));
    if (j->mode<=COST_TRANSPORT) {
        if (memcmp(raw,f->ra[rot],18*k->group*sizeof(uint64_t))) {
            fprintf(stderr,"FAIL transport %s %s\n",k->name,cost_modes[j->mode]);exit(1);
        }
    } else {
        mpz_t scalar;mpz_init_set_ui(scalar,1000+rot*31+17+rot*5);
        mpz_mul_2exp(scalar,scalar,j->nd);
        p8_oracle want[1];scalar_point(want,scalar,k->group);mpz_clear(scalar);
        if (!check_raw(raw,want,k)) {
            fprintf(stderr,"FAIL arithmetic %s %s %u\n",k->name,cost_modes[j->mode],j->nd);exit(1);
        }
    }
    if (!is_old(k)&&(j->mode==COST_IMPORT||j->mode>=COST_MATH)&&!p1_range(state,k)) abort();
}

static void cost_measure(const CostJob *j,unsigned calls,unsigned round,int fd)
{
    _Alignas(64) uint64_t state[192]={0},b[192]={0},out[72]={0};
    cost_run(j,64,state,b,out);
    struct { uint64_t value,enabled,running; } prior={0},counter={0};
    if (read(fd,&prior,sizeof(prior))!=sizeof(prior)) { perror("PMU prior");exit(1); }
    uint64_t wall=ns();
    if (ioctl(fd,PERF_EVENT_IOC_RESET,0)||ioctl(fd,PERF_EVENT_IOC_ENABLE,0)) { perror("PMU enable");exit(1); }
    _mm_lfence();uint64_t start=__rdtsc();
    cost_run(j,calls,state,b,out);
    unsigned aux;uint64_t stop=__rdtscp(&aux);_mm_lfence();
    if (ioctl(fd,PERF_EVENT_IOC_DISABLE,0)) { perror("PMU disable");exit(1); }
    uint64_t elapsed=ns()-wall;
    if (read(fd,&counter,sizeof(counter))!=sizeof(counter)) { perror("PMU read");exit(1); }
    counter.enabled-=prior.enabled;counter.running-=prior.running;
    if (!counter.running||counter.running!=counter.enabled) { fprintf(stderr,"FAIL PMU multiplexing\n");exit(1); }
    cost_check(j,calls,state,out);sink^=state[0]^b[0]^out[0];
    printf("%u,%s,%u,%s,%s,%u,%u,%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 "\n",
        round,is_old(j->k)?"r48_vector":"r52_selected",j->k->group,
        j->k->operation,cost_modes[j->mode],j->nd,calls,stop-start,counter.value,
        elapsed,counter.enabled,counter.running);
}

static void cost_pair(unsigned g,unsigned unequal,unsigned mode,unsigned nd)
{
    for (unsigned backend=0;backend<2;++backend) {
        const char *op=unequal?"add_unequal":"add";
        const avxpos4_point1_kernel *k,*d;
        if (backend) { k=avxpos4_point1_select(g,"jacobian",op);d=avxpos4_point1_select(g,"jacobian","double"); }
        else { k=old_kernels+3*(g-1)+(unequal?2:0);d=old_kernels+3*(g-1)+1; }
        if (!k||!d||cost_count>=64) abort();
        cost_jobs[cost_count++]=(CostJob){k,d,mode,nd,2*(g-1)+unequal};
    }
}

int main(int argc,char **argv)
{
    unsigned calls=argc>1?(unsigned)strtoul(argv[1],NULL,10):4096;
    unsigned rounds=argc>2?(unsigned)strtoul(argv[2],NULL,10):7;
    if (!calls||calls>65536||!rounds||rounds>100) return 2;
    if (!avxpos4_cpu_supports_ifma()) return 77;
    cpu_set_t cpus;CPU_ZERO(&cpus);CPU_SET(1,&cpus);
    if (sched_setaffinity(0,sizeof(cpus),&cpus)) { perror("affinity");return 1; }
    for (unsigned backend=0;backend<2;++backend) for (unsigned g=1;g<=2;++g)
        for (unsigned unequal=0;unequal<2;++unequal) {
            const avxpos4_point1_kernel *k=backend?avxpos4_point1_select(g,"jacobian",unequal?"add_unequal":"add"):
                old_kernels+3*(g-1)+(unequal?2:0);
            Job j={k,NULL,BOUNDARY};
            fixture(&cost_fixtures[backend][2*(g-1)+unequal],&j,calls);
        }
    for (unsigned g=1;g<=2;++g) {
        /* Ensure both backends use bit-identical R384 projective fixtures. */
        for (unsigned unequal=0;unequal<2;++unequal) {
            unsigned f=2*(g-1)+unequal;
            if (memcmp(cost_fixtures[0][f].ra,cost_fixtures[1][f].ra,sizeof(cost_fixtures[0][f].ra))||
                memcmp(cost_fixtures[0][f].rb,cost_fixtures[1][f].rb,sizeof(cost_fixtures[0][f].rb))) abort();
        }
        for (unsigned mode=COST_IMPORT;mode<=COST_TRANSPORT;++mode) cost_pair(g,0,mode,0);
    }
    const unsigned g1_lengths[]={0,1,5,8,12,16};
    for (unsigned n=0;n<sizeof(g1_lengths)/sizeof(g1_lengths[0]);++n)
        for (unsigned mode=COST_MATH;mode<=COST_BOUNDARY;++mode) cost_pair(1,0,mode,g1_lengths[n]);
    for (unsigned mode=COST_MATH;mode<=COST_BOUNDARY;++mode) {
        cost_pair(1,1,mode,5);cost_pair(2,0,mode,4);cost_pair(2,1,mode,4);
    }
    unsigned checks=0;
    for (unsigned n=0;n<cost_count;++n) for (unsigned rot=0;rot<ROTATIONS;++rot) {
        _Alignas(64) uint64_t state[192]={0},b[192]={0},out[72]={0};
        cost_run(cost_jobs+n,rot+1,state,b,out);
        cost_check(cost_jobs+n,rot+1,state,out);++checks;
    }
    fprintf(stderr,"PASS %u jobs, %u input/result checks; no finite equality/cancellation: A=1000+31r, B=17+5r, r=0..7\n",cost_count,checks);
    int fd=open_cycles();if (fd<0) { perror("perf_event_open");return 1; }
    puts("round,backend,group,operation,mode,doubles,calls,tsc_ticks,pmu_cycles,wall_ns,pmu_enabled_ns,pmu_running_ns");
    unsigned pairs=cost_count/2,order[32];
    for (unsigned round=0;round<rounds;++round) {
        for (unsigned i=0;i<pairs;++i) order[i]=i;
        for (unsigned i=pairs;i>1;--i) {
            unsigned j=(unsigned)(random64()%i),tmp=order[i-1];order[i-1]=order[j];order[j]=tmp;
        }
        for (unsigned i=0;i<pairs;++i) {
            unsigned first=(round+i)&1;
            cost_measure(cost_jobs+2*order[i]+first,calls,round,fd);
            cost_measure(cost_jobs+2*order[i]+(first^1),calls,round,fd);
        }
    }
    close(fd);fprintf(stderr,"PASS measured %u jobs, %u rounds; sink=%" PRIu64 "\n",cost_count,rounds,sink);
    return 0;
}
