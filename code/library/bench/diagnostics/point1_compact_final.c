/* Confirm actual selected library functions with the retained old controls. */
#define main point1_historical_main
#include "../bench_point1.c"
#undef main
extern const avxpos4_point1_kernel avxpos4_trial_point1_kernels[];
extern const size_t avxpos4_trial_point1_kernel_count;
static avxpos4_point1_kernel aliases[16];
static char names[16][96];

static const avxpos4_point1_kernel *prior(const char *op)
{
    for (size_t i=0;i<avxpos4_point1_kernel_count;++i) {
        const avxpos4_point1_kernel *k=avxpos4_point1_kernels+i;
        if (k->group==1&&!strcmp(k->schedule,"g1quad_comba")&&!strcmp(k->operation,op)&&
            (strcmp(op,"double")||!strcmp(k->formula,"quad_double_direct"))) return k;
    }
    abort();
}
static const avxpos4_point1_kernel *private_candidate(const char *op)
{
    if (!strcmp(op,"add_unequal")) return prior(op);
    for (size_t i=0;i<avxpos4_trial_point1_kernel_count;++i) {
        const avxpos4_point1_kernel *k=avxpos4_trial_point1_kernels+i;
        if (!strcmp(k->schedule,"combined")&&!strcmp(k->operation,op)) return k;
    }
    abort();
}
static void append(const char *kind,const char *op,const avxpos4_point1_kernel *k,
                   const avxpos4_point1_kernel *dbl,unsigned mode)
{
    unsigned n=job_count;aliases[n]=*k;
    snprintf(names[n],sizeof(names[n]),"final_g1_%s_%s",kind,op);aliases[n].name=names[n];
    jobs[job_count++]=(Job){aliases+n,dbl,mode};
}
int main(int argc,char **argv)
{
    unsigned calls=argc>1?(unsigned)strtoul(argv[1],NULL,10):4096;
    if (!calls||calls>65536) return 2;
    if (!avxpos4_cpu_supports_ifma()) return 77;
    cpu_set_t cpus;CPU_ZERO(&cpus);CPU_SET(1,&cpus);
    if (sched_setaffinity(0,sizeof(cpus),&cpus)) { perror("affinity");return 1; }
    const char *ops[]={"add","double","add","add_unequal"};
    for (unsigned group=0;group<4;++group) {
        const char *op=ops[group];unsigned mode=group<2?DEPENDENT:CHAIN;
        unsigned oi=!strcmp(op,"add")?0:!strcmp(op,"double")?1:2;
        append("old",op,old_kernels+oi,mode==CHAIN?old_kernels+1:NULL,mode);
        append("prior",op,prior(op),mode==CHAIN?prior("double"):NULL,mode);
        append("selected",op,avxpos4_point1_select(1,"jacobian",op),
               mode==CHAIN?avxpos4_point1_select(1,"jacobian","double"):NULL,mode);
        append("private",op,private_candidate(op),mode==CHAIN?private_candidate("double"):NULL,mode);
    }
    static Fixture fixtures[16];
    for (unsigned j=0;j<job_count;++j) fixture(fixtures+j,jobs+j,calls);
    int fd=open_cycles();if (fd<0) { perror("perf_event_open");return 1; }
    puts("round,kernel,mode,group,coordinates,operation,schedule,layout,words,calls,point_operations_per_call,tsc_ticks,pmu_cycles,wall_ns,pmu_enabled_ns,pmu_running_ns,double_kernel");
    for (unsigned round=0;round<8;++round) {
        unsigned order[]={0,1,2,3};
        for (unsigned n=4;n>1;--n) {
            unsigned j=(unsigned)(random64()%n),tmp=order[n-1];
            order[n-1]=order[j];order[j]=tmp;
        }
        for (unsigned g=0;g<4;++g) for (unsigned p=0;p<4;++p) {
            unsigned j=4*order[g]+(p+round)%4;
            measure(jobs+j,fixtures+j,calls,round,fd);
        }
    }
    close(fd);fprintf(stderr,"PASS compact final 16 jobs; 8 rounds; each position twice; sink=%" PRIu64 "\n",sink);
    return 0;
}
