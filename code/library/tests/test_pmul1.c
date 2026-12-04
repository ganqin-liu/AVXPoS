#define _GNU_SOURCE
#include "pmul1_oracle.h"
#include <sys/mman.h>
#include <unistd.h>
#define REQUIRE(x) do { if (!(x)) { fprintf(stderr,"FAIL pmul1 line %d: %s\n",__LINE__,#x);exit(1); } } while (0)
static unsigned native_checks,boundary_checks;
static uint64_t state=UINT64_C(0xce3198ed12a14765);
static uint64_t rng(void) { state^=state<<13;state^=state>>7;state^=state<<17;return state; }
static const avxpos4_point1_kernel *shape(unsigned group)
{ return avxpos4_point1_select(group,"jacobian","add"); }
static void verify(const uint64_t *out,const p8_oracle *want,unsigned group,unsigned bits,unsigned width)
{
    p8_oracle got;REQUIRE(p1_range(out,shape(group)));REQUIRE(p1_unpack(&got,out,shape(group)));
    if (!p8_equal(&got,want,group)) { fprintf(stderr,"G%u bits=%u width=%u\n",group,bits,width);REQUIRE(0); }
    ++native_checks;
}
static void check_set(unsigned group,unsigned set)
{
    p8_oracle p,want;p8_seed(&p,group,rng(),set==5);
    if (set==2||set==3) sg8_torsion(&p,group,group==1?(set==2?3:11):(set==2?13:23));
    if (set==4) memset(&p,0,sizeof(p));
    if (set==6) { p8_oracle t;sg8_torsion(&t,group,group==1?11:23);p8_add(&p,&p,&t,group); }
    _Alignas(64) uint64_t mem[66],out[64];uint64_t *in=mem+1;p1_pack(in,&p,shape(group),0x1001f+set);
    uint8_t s[64];
    for (unsigned bits=0;bits<=512;++bits) {
        for (unsigned j=0;j<64;++j) s[j]=set==0?0:set==1?255:set==2?0xaa:set==3?0x55:(uint8_t)rng();
        if (set==4) { memset(s,0,64);if (bits) s[(bits-1)/8]=(uint8_t)(1u<<((bits-1)%8)); }
        pm8_slow(&want,&p,group,s,bits);
        REQUIRE(!pm1_native(out,in,group,s,bits,0,0));verify(out,&want,group,bits,0);
        for (unsigned width=3;width<=6;++width) for (unsigned scan=0;scan<2;++scan) {
            REQUIRE(!pm1_native(out,in,group,s,bits,width,scan));verify(out,&want,group,bits,width);
            if (bits==0||bits==1||bits==64||bits==256||bits==512) {
                memcpy(out,in,shape(group)->words*8);REQUIRE(!pm1_native(out,out,group,s,bits,width,scan));verify(out,&want,group,bits,width);
            }
        }
    }
    memset(&want,0,sizeof(want));REQUIRE(!pm1_native(out,in,group,NULL,64,0,0));verify(out,&want,group,64,0);
    uint64_t before[64];memcpy(before,out,sizeof(out));
    REQUIRE(pm1_native(out,in,group,s,513,0,0)==-1 && !memcmp(before,out,sizeof(out)));
    REQUIRE(pm1_native(out,NULL,group,s,64,0,0)==-1 && !memcmp(before,out,sizeof(out)));
    REQUIRE(pm1_native(NULL,in,group,s,64,0,0)==-1);
    REQUIRE(pm1_native(out,in,group,s,64,2,0)==-1 && !memcmp(before,out,sizeof(out)));
    REQUIRE(pm1_native(out,in,group,s,64,7,0)==-1 && !memcmp(before,out,sizeof(out)));
    REQUIRE(pm1_native(out,in,group,s,64,4,2)==-1 && !memcmp(before,out,sizeof(out)));
    union { blst_p1_affine a1;blst_p2_affine a2; } affine;
    if (group==1) blst_p1_to_affine(&affine.a1,&p.p1);else blst_p2_to_affine(&affine.a2,&p.p2);
    const unsigned bits_cases[]={0,1,3,4,5,6,7,8,15,16,31,32,63,64,65,127,128,129,254,255,256,257,383,384,511,512};
    for (unsigned j=0;j<sizeof(bits_cases)/sizeof(*bits_cases);++j) for (unsigned nulls=0;nulls<2;++nulls) {
        unsigned bits=bits_cases[j];const uint8_t *scalar=nulls?NULL:s;
        if (bits) pm8_slow(&want,&p,group,scalar,bits);else want=p;
        for (unsigned mode=0;mode<9;++mode) {
            unsigned w=mode?3+(mode-1)/2:0,scan=mode?(mode-1)%2:0;p8_oracle got;
            void *dst=group==1?(void *)&got.p1:(void *)&got.p2;
            REQUIRE(!pm1_boundary(dst,&affine,group,scalar,bits,w,scan));
            REQUIRE(p8_equal(&got,&want,group));++boundary_checks;
        }
    }
    p8_oracle result,copy;memset(&result,0xa5,sizeof(result));copy=result;
    REQUIRE(pm1_boundary(&result,&affine,group,s,513,0,0)==-1&&!memcmp(&copy,&result,sizeof(copy)));
    REQUIRE(pm1_boundary(&result,NULL,group,s,64,0,0)==-1&&!memcmp(&copy,&result,sizeof(copy)));
    REQUIRE(pm1_boundary(NULL,&affine,group,s,64,0,0)==-1);
    REQUIRE(pm1_boundary(&result,&affine,group,s,64,2,0)==-1&&!memcmp(&copy,&result,sizeof(copy)));
    REQUIRE(pm1_boundary(&result,&affine,group,s,64,4,2)==-1&&!memcmp(&copy,&result,sizeof(copy)));
}
static void guarded(unsigned group)
{
    size_t page=(size_t)sysconf(_SC_PAGESIZE);
    uint8_t *memory=mmap(NULL,page*6,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    REQUIRE(memory!=MAP_FAILED);
    for (unsigned i=1;i<6;i+=2) REQUIRE(!mprotect(memory+i*page,page,PROT_NONE));
    p8_oracle p,want;p8_seed(&p,group,81723,1);unsigned words=shape(group)->words;
    uint64_t *in=(uint64_t *)(void *)(memory+3*page-words*8),*out=(uint64_t *)(void *)(memory+5*page-words*8);
    p1_pack(in,&p,shape(group),77);
    const unsigned cases[]={0,1,2,3,4,5,6,7,8,9,31,32,63,64,65,127,128,255,256,257,383,384,511,512};
    for (unsigned k=0;k<sizeof(cases)/sizeof(*cases);++k) {
        unsigned bits=cases[k],bytes=(bits+7)/8;uint8_t *scalar=memory+page-bytes;
        for (unsigned j=0;j<bytes;++j) scalar[j]=(uint8_t)rng();
        pm8_slow(&want,&p,group,scalar,bits);
        for (unsigned width=3;width<=6;++width) for (unsigned scan=0;scan<2;++scan) {
            REQUIRE(!pm1_native(out,in,group,scalar,bits,width,scan));verify(out,&want,group,bits,width);
        }
    }
    REQUIRE(!munmap(memory,6*page));
}
int main(void)
{
    if (!avxpos4_cpu_supports_ifma()) return 77;
    for (unsigned group=1;group<=2;++group) { for (unsigned set=0;set<7;++set) check_set(group,set);guarded(group); }
    printf("PASS pmul1: %u native checks, %u affine boundaries; every bit length 0..512, windows3..6/both scans, full curve/torsion/infinity, zero/null/max/random scalars, exact alias, lazy coordinates and guards\n",native_checks,boundary_checks);
    return 0;
}
