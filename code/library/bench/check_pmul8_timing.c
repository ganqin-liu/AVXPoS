#define _GNU_SOURCE
#include "../tests/pmul8_oracle.h"
#include <inttypes.h>
#include <sched.h>
#include <x86intrin.h>

/* A diagnostic fixed-zero versus random scalar test, not a CT proof.
 * All samples are retained; scalar preparation and output folding are not
 * timed. Both classes use the same scalar buffers and public points. */
static uint64_t state=UINT64_C(0x724f29ab914293e5),sink;
static uint64_t rng(void) { state^=state<<13;state^=state>>7;state^=state<<17;return state; }
int main(int argc,char **argv)
{
    unsigned samples=argc>1?(unsigned)strtoul(argv[1],NULL,10):12000;
    unsigned cpu=argc>2?(unsigned)strtoul(argv[2],NULL,10):1;
    if (!samples||samples>1000000||cpu>=CPU_SETSIZE) return 2;
    if (!avxpos4_cpu_supports_ifma()) return 77;
    cpu_set_t cpus;CPU_ZERO(&cpus);CPU_SET(cpu,&cpus);if (sched_setaffinity(0,sizeof(cpus),&cpus)) return 1;
    uint8_t *classes=malloc(samples);if (!classes) return 1;
    puts("group,sample,class,tsc_ticks");
    for (unsigned group=1;group<=2;++group) {
        p8_oracle p[8];uint64_t in[384],out[384];uint8_t scalar[8][8];const uint8_t *ptrs[8];
        for (unsigned lane=0;lane<8;++lane) { p8_seed(p+lane,group,rng(),0);ptrs[lane]=scalar[lane]; }
        j8_pack(in,p,group,52,61);
        for (unsigned i=0;i<samples;++i) classes[i]=(uint8_t)(i&1);
        for (unsigned i=samples-1;i>0;--i) { unsigned j=(unsigned)(rng()%(i+1));uint8_t t=classes[i];classes[i]=classes[j];classes[j]=t; }
        memset(scalar,0,sizeof(scalar));
        for (unsigned i=0;i<128;++i) if (pm8_native(out,in,group,ptrs,64,0)) abort();
        for (unsigned i=0;i<samples;++i) {
            for (unsigned lane=0;lane<8;++lane) { uint64_t v=rng()&(0-UINT64_C(1)*classes[i]);memcpy(scalar[lane],&v,8); }
            _mm_lfence();uint64_t start=__rdtsc();
            if (pm8_native(out,in,group,ptrs,64,0)) abort();
            unsigned aux;uint64_t stop=__rdtscp(&aux);_mm_lfence();
            sink^=out[(i%(192*group))];
            printf("%u,%u,%u,%" PRIu64 "\n",group,i,classes[i],stop-start);
        }
    }
    fprintf(stderr,"Completed fixed-zero/random timing diagnostic: %u samples per group; TSC ticks; no outlier removal; checksum=%016" PRIx64 "\n",samples,sink);
    free(classes);return 0;
}
