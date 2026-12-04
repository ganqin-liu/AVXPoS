#define _GNU_SOURCE
#include "backend_timer.h"
#include "backend_controls.h"
#include "avxpos4_pairing.h"
#include "../src/hash1_internal.h"
#define VMS8_FIXTURE_COUNT 136
#include "../tests/vms8_fixtures.h"
static vms8_fixtures f;
static blst_p2 hashes[136],hash_out;
static blst_p2_affine affines[64],expected[136];
static volatile uint64_t sink;
static const backend_accumulate acc[]={avxpos4_control00_avxpos4_vms8_accumulate,avxpos4_control01_avxpos4_vms8_accumulate};
static const backend_commit commit[]={avxpos4_control00_avxpos4_vms8_commit,avxpos4_control01_avxpos4_vms8_commit};
static const backend_finalverify final[]={avxpos4_control00_avxpos4_vms8_finalverify,avxpos4_control01_avxpos4_vms8_finalverify};
static int run(unsigned phase,unsigned mode,unsigned n,unsigned pk,unsigned b)
{
    if (!phase) {
        avxpos4_hash_to_g2_1x_mode(&hash_out,f.msg[b],32,vms8_dst,sizeof(vms8_dst)-1,NULL,0,mode);
        return 1;
    }
    if (phase==1) {
        const blst_p2 *p[64];for (unsigned i=0;i<n;++i) p[i]=hashes+b+i;
        if (mode) blst_p2s_to_affine(affines,p,n);
        else for (unsigned i=0;i<n;i+=8) blst_p2s_to_affine(affines+i,p+i,n-i<8?n-i:8);
        return 1;
    }
    blst_pairing *ctx=vms8_context();
    BLST_ERROR e=acc[mode](ctx,f.pk+b,pk,f.sig[b],1,f.msg[b],f.scalar[b],n);
    commit[mode](ctx);int valid=final[mode](ctx);free(ctx);
    return !e && valid;
}
static int check(unsigned phase,unsigned n,unsigned b)
{
    if (!phase) return blst_p2_is_equal(&hash_out,hashes+b);
    if (phase==1) return !memcmp(affines,expected+b,n*sizeof(*affines));
    return 1;
}
static void measure(unsigned phase,unsigned mode,unsigned n,unsigned pk,unsigned calls,unsigned round,int fd)
{
    unsigned ok=1;for (unsigned b=0;b<8;++b) ok&=run(phase,mode,n,pk,b)&&check(phase,n,b);
    if (!ok) abort();
    backend_timer t=backend_start(fd);
    for (unsigned i=0;i<calls;++i) ok&=run(phase,mode,n,pk,i%8);
    unsigned aux;uint64_t stop=__rdtscp(&aux);_mm_lfence();if (ioctl(fd,PERF_EVENT_IOC_DISABLE,0)) abort();
    uint64_t wall=backend_ns()-t.wall;backend_counter c;if (read(fd,&c,sizeof(c))!=sizeof(c)) abort();
    c.enabled-=t.before.enabled;c.running-=t.before.running;
    if (!ok || !c.running || c.running!=c.enabled || !check(phase,n,(calls-1)%8)) abort();
    for (unsigned b=0;b<8;++b) if (!run(phase,mode,n,pk,b)||!check(phase,n,b)) abort();
    sink^=ok^hash_out.x.fp[0].l[0]^affines[0].x.fp[0].l[0];
    printf("%u,%u,%u,%u,%u,%u,%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 "\n",round,phase,mode,n,pk,calls,stop-t.tsc,c.cycles,wall,c.enabled,c.running);
}
int main(int argc,char **argv)
{
    unsigned phase=argc>1?(unsigned)strtoul(argv[1],NULL,10):0,budget=argc>2?(unsigned)strtoul(argv[2],NULL,10):512,rounds=argc>3?(unsigned)strtoul(argv[3],NULL,10):7;
    if (phase>2 || !budget || !rounds) return 2;
    __builtin_cpu_init();if (!__builtin_cpu_supports("avx512ifma")) return 77;
    backend_pin();vms8_make_fixtures(&f);
    for (unsigned i=0;i<136;++i) {
        blst_hash_to_g2(hashes+i,f.msg[i],32,vms8_dst,sizeof(vms8_dst)-1,NULL,0);
        blst_p2_to_affine(expected+i,hashes+i);
    }
    const unsigned sizes[]={1,5,8,9,16,32,63,64,65,128},norm[]={8,16,32,63,64};
    unsigned groups=phase==2?20:phase==1?5:1;
    int fd=backend_open_cycles();puts("round,phase,mode,n,pkcheck,calls,tsc_ticks,pmu_cycles,wall_ns,pmu_enabled_ns,pmu_running_ns");
    for (unsigned r=0;r<rounds;++r) {
        for (unsigned gi=0;gi<groups;++gi) {
            unsigned g=(gi*3+r)%groups,n=phase==2?sizes[g/2]:phase==1?norm[g]:1,pk=phase==2?g%2:0;
            unsigned modes=phase?2:3,calls=phase==2?(budget+n-1)/n:budget;
            for (unsigned j=0;j<modes;++j) {
                unsigned mode=modes==2?(r+g+j)%2:(r+g+(r%2?modes-1-j:j))%modes;
                measure(phase,mode,n,pk,calls,r,fd);
            }
        }
        fflush(stdout);fprintf(stderr,"PASS phase %u round %u/%u\n",phase,r+1,rounds);
    }
    close(fd);fprintf(stderr,"PASS all arithmetic/verification prechecks/postchecks, no PMU multiplexing; sink=%" PRIu64 "\n",sink);return 0;
}
