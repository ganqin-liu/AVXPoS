/* Focused resident chain: preserve current ADD, vary only the DBL entry. */
#define main point1_historical_main
#include "../bench_point1.c"
#undef main
extern const avxpos4_point1_kernel avxpos4_trial_point1_kernels[];
extern const size_t avxpos4_trial_point1_kernel_count;

int main(int argc,char **argv)
{
    unsigned calls=argc>1?(unsigned)strtoul(argv[1],NULL,10):4096;
    if (!calls||calls>65536) return 2;
    if (!avxpos4_cpu_supports_ifma()) return 77;
    cpu_set_t cpus;CPU_ZERO(&cpus);CPU_SET(1,&cpus);
    if (sched_setaffinity(0,sizeof(cpus),&cpus)) { perror("affinity");return 1; }
    static avxpos4_point1_kernel aliases[4];
    static char names[4][96];
    const char *ops[]={"add","add_unequal"},*policies[]={"noinline","inline"};
    for (unsigned op=0;op<2;++op) {
        const avxpos4_point1_kernel *add=avxpos4_point1_select(1,"jacobian",ops[op]);
        jobs[job_count++]=(Job){old_kernels+(op?2:0),old_kernels+1,CHAIN};
        jobs[job_count++]=(Job){add,avxpos4_point1_select(1,"jacobian","double"),CHAIN};
        for (unsigned p=0;p<2;++p) {
            const avxpos4_point1_kernel *dbl=NULL;
            for (size_t n=0;n<avxpos4_trial_point1_kernel_count;++n) {
                const avxpos4_point1_kernel *k=avxpos4_trial_point1_kernels+n;
                if (!strcmp(k->schedule,policies[p])&&!strcmp(k->formula,"quad_double_direct")) dbl=k;
            }
            if (!dbl) abort();
            unsigned n=2*op+p;aliases[n]=*add;
            snprintf(names[n],sizeof(names[n]),"trial_g1_%sdbl_%s",policies[p],ops[op]);
            aliases[n].name=names[n];aliases[n].schedule=policies[p];
            jobs[job_count++]=(Job){aliases+n,dbl,CHAIN};
        }
    }
    static Fixture fixtures[8];
    for (unsigned j=0;j<8;++j) fixture(fixtures+j,jobs+j,calls);
    int fd=open_cycles();if (fd<0) { perror("perf_event_open");return 1; }
    puts("round,kernel,mode,group,coordinates,operation,schedule,layout,words,calls,point_operations_per_call,tsc_ticks,pmu_cycles,wall_ns,pmu_enabled_ns,pmu_running_ns,double_kernel");
    /* Eight fixed rounds: each of four candidates occupies each position twice.
     * The two ADD families reverse group order on alternating rounds. */
    for (unsigned round=0;round<8;++round) for (unsigned g=0;g<2;++g) {
        unsigned family=g^(round&1);
        for (unsigned position=0;position<4;++position) {
            unsigned j=4*family+(position+round)%4;
            measure(jobs+j,fixtures+j,calls,round,fd);
        }
    }
    close(fd);fprintf(stderr,"PASS native mixed 8 jobs; 8 rounds; each candidate position twice; sink=%" PRIu64 "\n",sink);
    return 0;
}
