#define _GNU_SOURCE
#include "backend_controls.h"
#include "backend_timer.h"
#include "avxpos4_pairing.h"
#include "../src/weighted_sum8_internal.h"
#include "../src/pmul8_internal.h"
#define VMS8_FIXTURE_COUNT 72
#include "../tests/vms8_fixtures.h"
static vms8_fixtures fixtures;
static blst_p2_affine affine[8][8];static avxpos4_g2_jac8 native[8];static blst_p2 expected[8],out;
static avxpos4_g2_jac1 native_out;static const uint8_t *scalars[8][8];
static volatile uint64_t sink;
static const unsigned sizes[]={1,2,3,4,5,6,7,8,9,16,64,65};
static const backend_accumulate acc[]={avxpos4_control00_avxpos4_vms8_accumulate,avxpos4_control01_avxpos4_vms8_accumulate,avxpos4_control10_avxpos4_vms8_accumulate,avxpos4_control11_avxpos4_vms8_accumulate};
static const backend_commit commit[]={avxpos4_control00_avxpos4_vms8_commit,avxpos4_control01_avxpos4_vms8_commit,avxpos4_control10_avxpos4_vms8_commit,avxpos4_control11_avxpos4_vms8_commit};
static const backend_finalverify final[]={avxpos4_control00_avxpos4_vms8_finalverify,avxpos4_control01_avxpos4_vms8_finalverify,avxpos4_control10_avxpos4_vms8_finalverify,avxpos4_control11_avxpos4_vms8_finalverify};
static int run(unsigned phase,unsigned variant,unsigned n,unsigned pk,unsigned batch)
{
    if (phase==0) {
        if (variant==2) avxpos4_r52_g2_sum8(&native_out,native+batch);
        else avxpos4_r52_g2_sum8_mode(&native_out,native+batch,variant);
        return 1;
    }
    if (phase==1) {
        if (variant==3) return !avxpos4_p2_affine_pmul_sum8(&out,affine[batch],scalars[batch],64);
        if (variant<2) return !avxpos4_p2_affine_pmul_sum8_mode(&out,affine[batch],scalars[batch],64,variant);
        blst_p2 p[8];if (avxpos4_p2_affine_pmul8(p,affine[batch],scalars[batch],64)) return 0;
        out=p[0];for (unsigned i=1;i<8;++i) blst_p2_add_or_double(&out,&out,p+i,NULL);return 1;
    }
    blst_pairing *ctx=vms8_context();
    BLST_ERROR e=acc[variant](ctx,fixtures.pk+batch,pk,fixtures.sig[batch],1,fixtures.msg[batch],fixtures.scalar[batch],n);
    commit[variant](ctx);int valid=final[variant](ctx);free(ctx);return !e && valid;
}
static int check(unsigned phase,unsigned batch)
{
    if (phase==2) return 1;
    if (!phase) avxpos4_point1_to_mont384((uint64_t *)&out,(const uint64_t *)&native_out,avxpos4_point1_select(2,"jacobian","add"));
    return blst_p2_is_equal(&out,expected+batch);
}
static void setup(void)
{
    vms8_make_fixtures(&fixtures);
    for (unsigned b=0;b<8;++b) {
        memset(expected+b,0,sizeof(*expected));
        for (unsigned l=0;l<8;++l) {
            if (blst_p2_uncompress(affine[b]+l,fixtures.sig[b+l])) abort();
            scalars[b][l]=fixtures.scalar[b+l];blst_p2 p;
            blst_p2_from_affine(&p,affine[b]+l);blst_p2_mult(&p,&p,scalars[b][l],64);
            blst_p2_add_or_double(expected+b,expected+b,&p,NULL);
        }
        avxpos4_pmul8_pack((uint64_t *)(native+b),affine[b],2);avxpos4_r52_g2_pmul8(native+b,native+b,scalars[b],64);
    }
}
static void measure(unsigned phase,unsigned variant,unsigned n,unsigned pk,unsigned calls,unsigned round,int fd)
{
    unsigned ok=1;for (unsigned b=0;b<8;++b) ok&=run(phase,variant,n,pk,b)&&check(phase,b);if (!ok) abort();
    backend_timer t=backend_start(fd);
    for (unsigned i=0;i<calls;++i) ok&=run(phase,variant,n,pk,i%8);
    const char *name=phase==0?"sum8_native":phase==1?"sum8_weighted":"fusion_vms";
    /* Formatting and semantic output checks stay outside the timed interval. */
    unsigned aux;uint64_t stop=__rdtscp(&aux);_mm_lfence();if (ioctl(fd,PERF_EVENT_IOC_DISABLE,0)) abort();
    uint64_t wall=backend_ns()-t.wall;backend_counter c;if (read(fd,&c,sizeof(c))!=sizeof(c)) abort();
    c.enabled-=t.before.enabled;c.running-=t.before.running;
    if (!ok || !c.running || c.enabled!=c.running || !check(phase,(calls-1)%8)) abort();
    sink^=ok;for (unsigned b=0;b<8;++b) if (!run(phase,variant,n,pk,b)||!check(phase,b)) abort();
    printf("%u,%s_v%u_n%u_pk%u,%s,%u,%u,%u,%u,%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 "\n",round,name,variant,n,pk,name,n,pk,variant,calls,stop-t.tsc,c.cycles,wall,c.enabled,c.running);
}
int main(int argc,char **argv)
{
    unsigned fusion=argc>1 && !strcmp(argv[1],"fusion"),budget=argc>2?(unsigned)strtoul(argv[2],NULL,10):1024,rounds=argc>3?(unsigned)strtoul(argv[3],NULL,10):7;
    if (!budget || !rounds) return 2;
    __builtin_cpu_init();if (!__builtin_cpu_supports("avx512ifma")) return 77;
    backend_pin();setup();int fd=backend_open_cycles();
    puts("round,kernel,phase,n,pkcheck,variant,calls,tsc_ticks,pmu_cycles,wall_ns,pmu_enabled_ns,pmu_running_ns");
    unsigned groups=fusion?2*sizeof(sizes)/sizeof(*sizes):2;
    for (unsigned r=0;r<rounds;++r) {
        for (unsigned g=0;g<groups;++g) {
            unsigned group=(g*5+r)%groups,phase=fusion?2:group,n=fusion?sizes[group/2]:8,pk=fusion?group%2:0;
            unsigned variants=phase?4:3,calls=fusion?(budget+n-1)/n:phase?budget:budget*4;
            for (unsigned j=0;j<variants;++j) { unsigned v=(r+group+(r%2?variants-j:j))%variants;measure(phase,v,n,pk,calls,r,fd); }
        }
        fflush(stdout);fprintf(stderr,"round %u/%u complete\n",r+1,rounds);
    }
    fprintf(stderr,"PASS candidates: %s, %u rounds; eight rotating fixtures, every timed verify and pre/post arithmetic result checked; checksum=%" PRIu64 "\n",fusion?"four actual route combinations":"sum native/weighted modes and defaults",rounds,sink);
    close(fd);return 0;
}
