/* G1 point-layer candidates; only resident-native calls are timed. */
#define main point1_historical_main
#include "../bench_point1.c"
#undef main
extern const avxpos4_point1_kernel avxpos4_trial_point1_kernels[];
extern const size_t avxpos4_trial_point1_kernel_count;

static const avxpos4_point1_kernel *compact(const char *policy,const char *op)
{
    for (size_t i=0;i<avxpos4_trial_point1_kernel_count;++i) {
        const avxpos4_point1_kernel *k=avxpos4_trial_point1_kernels+i;
        if (!strcmp(k->schedule,policy)&&!strcmp(k->operation,op)) return k;
    }
    abort();
}

int main(int argc,char **argv)
{
    unsigned calls=argc>1?(unsigned)strtoul(argv[1],NULL,10):4096;
    if (!calls||calls>65536) return 2;
    if (!avxpos4_cpu_supports_ifma()) return 77;
    cpu_set_t cpus;CPU_ZERO(&cpus);CPU_SET(1,&cpus);
    if (sched_setaffinity(0,sizeof(cpus),&cpus)) { perror("affinity");return 1; }
    const char *policies[]={"control","shuffle","reduce","combined"};
    const char *ops[]={"add","add_unequal","double"};
    for (unsigned group=0;group<5;++group) {
        unsigned op=group<3?group:group-3;
        unsigned mode=group<3?DEPENDENT:CHAIN;
        jobs[job_count++]=(Job){old_kernels+(op==0?0:op==1?2:1),
            mode==CHAIN?old_kernels+1:NULL,mode};
        jobs[job_count++]=(Job){avxpos4_point1_select(1,"jacobian",ops[op]),
            mode==CHAIN?avxpos4_point1_select(1,"jacobian","double"):NULL,mode};
        for (unsigned p=0;p<4;++p)
            jobs[job_count++]=(Job){compact(policies[p],ops[op]),
                mode==CHAIN?compact(policies[p],"double"):NULL,mode};
    }
    static Fixture fixtures[30];
    for (unsigned j=0;j<job_count;++j) fixture(fixtures+j,jobs+j,calls);
    int fd=open_cycles();if (fd<0) { perror("perf_event_open");return 1; }
    puts("round,kernel,mode,group,coordinates,operation,schedule,layout,words,calls,point_operations_per_call,tsc_ticks,pmu_cycles,wall_ns,pmu_enabled_ns,pmu_running_ns,double_kernel");
    /* Twelve rounds: six candidates each occupy every position twice.
     * Group order shuffles; candidate rotation keeps pairings adjacent. */
    for (unsigned round=0;round<12;++round) {
        unsigned order[]={0,1,2,3,4};
        for (unsigned n=5;n>1;--n) {
            unsigned j=(unsigned)(random64()%n),tmp=order[n-1];
            order[n-1]=order[j];order[j]=tmp;
        }
        for (unsigned g=0;g<5;++g) for (unsigned p=0;p<6;++p) {
            unsigned j=6*order[g]+(p+round)%6;
            measure(jobs+j,fixtures+j,calls,round,fd);
        }
    }
    close(fd);fprintf(stderr,"PASS compact native 30 jobs; 12 rounds; each position twice; sink=%" PRIu64 "\n",sink);
    return 0;
}
