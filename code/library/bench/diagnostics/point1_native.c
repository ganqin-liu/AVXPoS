/* Resident-native experiment; no conversions inside any timed loop. */
#define main point1_historical_main
#include "../bench_point1.c"
#undef main

extern const avxpos4_point1_kernel avxpos4_trial_point1_kernels[];
extern const size_t avxpos4_trial_point1_kernel_count;

static const avxpos4_point1_kernel *trial(const char *policy,const char *formula)
{
    for (size_t i=0;i<avxpos4_trial_point1_kernel_count;++i) {
        const avxpos4_point1_kernel *k=avxpos4_trial_point1_kernels+i;
        if (!strcmp(k->schedule,policy)&&!strcmp(k->formula,formula)) return k;
    }
    abort();
}

int main(int argc,char **argv)
{
    unsigned calls=argc>1?(unsigned)strtoul(argv[1],NULL,10):4096;
    unsigned rounds=argc>2?(unsigned)strtoul(argv[2],NULL,10):7;
    if (!calls||calls>65536||!rounds||rounds>100) return 2;
    if (!avxpos4_cpu_supports_ifma()) return 77;
    cpu_set_t cpus;CPU_ZERO(&cpus);CPU_SET(1,&cpus);
    if (sched_setaffinity(0,sizeof(cpus),&cpus)) { perror("affinity");return 1; }
    const char *policies[]={"noinline","inline"};
    const char *formula[]={"quad_unified","quad_unequal","quad_double_direct","quad_double_zsum"};
    const char *ops[]={"add","add_unequal","double"};
    for (unsigned op=0;op<3;++op) {
        const avxpos4_point1_kernel *k=avxpos4_point1_select(1,"jacobian",ops[op]);
        const avxpos4_point1_kernel *old=old_kernels+(op==0?0:op==1?2:1);
        jobs[job_count++]=(Job){old,NULL,DEPENDENT};
        jobs[job_count++]=(Job){k,NULL,DEPENDENT};
        for (unsigned p=0;p<2;++p) jobs[job_count++]=(Job){trial(policies[p],formula[op]),NULL,DEPENDENT};
        if (op==2) for (unsigned p=0;p<2;++p) jobs[job_count++]=(Job){trial(policies[p],formula[3]),NULL,DEPENDENT};
    }
    for (unsigned op=0;op<2;++op) {
        jobs[job_count++]=(Job){old_kernels+(op?2:0),old_kernels+1,CHAIN};
        jobs[job_count++]=(Job){avxpos4_point1_select(1,"jacobian",ops[op]),avxpos4_point1_select(1,"jacobian","double"),CHAIN};
        for (unsigned p=0;p<2;++p)
            jobs[job_count++]=(Job){trial(policies[p],formula[op]),trial(policies[p],formula[2]),CHAIN};
    }
    /* G2 selected vs old all-vector controls provide native context only. */
    for (unsigned op=0;op<3;++op) {
        jobs[job_count++]=(Job){old_kernels+3+(op==0?0:op==1?2:1),NULL,DEPENDENT};
        jobs[job_count++]=(Job){avxpos4_point1_select(2,"jacobian",ops[op]),NULL,DEPENDENT};
    }
    for (unsigned op=0;op<2;++op) {
        jobs[job_count++]=(Job){old_kernels+3+(op?2:0),old_kernels+4,CHAIN};
        jobs[job_count++]=(Job){avxpos4_point1_select(2,"jacobian",ops[op]),avxpos4_point1_select(2,"jacobian","double"),CHAIN};
    }
    static Fixture fixtures[MAX_JOBS];
    for (unsigned j=0;j<job_count;++j) fixture(fixtures+j,jobs+j,calls);
    int fd=open_cycles();if (fd<0) { perror("perf_event_open");return 1; }
    puts("round,kernel,mode,group,coordinates,operation,schedule,layout,words,calls,point_operations_per_call,tsc_ticks,pmu_cycles,wall_ns,pmu_enabled_ns,pmu_running_ns,double_kernel");
    /* Ten operation groups; candidates stay adjacent and rotate each round. */
    unsigned begins[MAX_JOBS],counts[MAX_JOBS],groups=0;
    for (unsigned j=0;j<job_count;) {
        unsigned end=j+1;while (end<job_count&&same_group(jobs+j,jobs+end)) ++end;
        begins[groups]=j;counts[groups++]=end-j;j=end;
    }
    for (unsigned round=0;round<rounds;++round) {
        unsigned order[MAX_JOBS];for (unsigned i=0;i<groups;++i) order[i]=i;
        for (unsigned i=groups;i>1;--i) {
            unsigned j=(unsigned)(random64()%i),t=order[i-1];order[i-1]=order[j];order[j]=t;
        }
        for (unsigned i=0;i<groups;++i) {
            unsigned g=order[i],n=counts[g];
            for (unsigned step=0;step<n;++step) {
                unsigned offset=(step+round)%n;
                if (round&1) offset=n-1-offset;
                unsigned j=begins[g]+offset;measure(jobs+j,fixtures+j,calls,round,fd);
            }
        }
    }
    close(fd);fprintf(stderr,"PASS native probe %u jobs; %u rounds; 8 pre/post BLST checks per sample; sink=%" PRIu64 "\n",job_count,rounds,sink);
    return 0;
}
