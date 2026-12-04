#define _GNU_SOURCE
#include "pmul2_oracle.h"
#include <sys/mman.h>
#include <unistd.h>

#define REQUIRE(x) do { if (!(x)) { fprintf(stderr,"FAIL pmul line %d: %s\n",__LINE__,#x);exit(1); } } while (0)
static unsigned native_checks,boundary_checks,legacy_checks;
static uint64_t state=UINT64_C(0xce3198ed12a14765);
static uint64_t rng(void) { state^=state<<13;state^=state>>7;state^=state<<17;return state; }
static unsigned input_set;
static void inputs(p8_oracle p[2],unsigned group)
{
    for (unsigned lane=0;lane<2;++lane) p8_seed(p+lane,group,rng(),lane==1);
    if (input_set==1) { sg8_torsion(p,group,group==1?3:13);sg8_torsion(p+1,group,group==1?11:23); }
    if (input_set==2) { memset(p,0,sizeof(*p));p8_negate(p+1,group); }
    if (input_set==3) { p8_oracle t;sg8_torsion(&t,group,group==1?11:23);p8_add(p,p,&t,group); }
}
static const avxpos4_point2_kernel *shape(unsigned group)
{ return avxpos4_point2_select(group,"jacobian","add"); }
static void verify(const uint64_t *out,const p8_oracle want[2],unsigned group,unsigned bits,unsigned width)
{
    p8_oracle got[2];REQUIRE(p2_range(out,shape(group)));p2_unpack(got,out,shape(group));
    for (unsigned lane=0;lane<2;++lane) {
        if (!p8_equal(got+lane,want+lane,group)) {
            fprintf(stderr,"G%u bits=%u width=%u lane=%u\n",group,bits,width,lane);REQUIRE(0);
        }
        ++native_checks;
    }
}
static void all_bits(unsigned group)
{
    p8_oracle p[2],want[2];inputs(p,group);
    uint64_t in[192],out[192];uint8_t s[2][64];const uint8_t *ptrs[2];
    p2_pack(in,p,shape(group),31);
    for (unsigned bits=0;bits<=512;++bits) {
        for (unsigned lane=0;lane<2;++lane) { for (unsigned j=0;j<64;++j) s[lane][j]=(uint8_t)rng();ptrs[lane]=s[lane]; }
        if (input_set==0) { memset(s[0],0,64);memset(s[1],255,64); }
        if (input_set==1) { memset(s[0],0xaa,64);memset(s[1],0x55,64); }
        if (input_set==2) { memset(s[1],0,64);if (bits) s[1][(bits-1)/8]=(uint8_t)(1u<<((bits-1)%8)); }
        for (unsigned lane=0;lane<2;++lane) pm8_slow(want+lane,p+lane,group,ptrs[lane],bits);
        REQUIRE(!pm2_native(out,in,group,ptrs,bits,0,0));verify(out,want,group,bits,0);
        for (unsigned width=3;width<=6;++width) for (unsigned scan=0;scan<2;++scan) {
            REQUIRE(!pm2_native(out,in,group,ptrs,bits,width,scan));verify(out,want,group,bits,width);
            if (bits==0||bits==1||bits==64||bits==256||bits==512) {
                memcpy(out,in,64*group*sizeof(uint64_t));
                REQUIRE(!pm2_native(out,out,group,ptrs,bits,width,scan));verify(out,want,group,bits,width);
            }
        }
    }
    memset(want,0,sizeof(want));REQUIRE(!pm2_native(out,in,group,NULL,64,0,0));verify(out,want,group,64,0);
    for (unsigned i=0;i<2;++i) ptrs[i]=NULL;
    REQUIRE(!pm2_native(out,in,group,ptrs,256,0,0));verify(out,want,group,256,0);
    uint64_t before[192];memcpy(before,out,sizeof(out));
    REQUIRE(pm2_native(out,in,group,ptrs,513,0,0)==-1 && !memcmp(before,out,sizeof(out)));
    REQUIRE(pm2_native(out,NULL,group,ptrs,64,0,0)==-1 && !memcmp(before,out,sizeof(out)));
    REQUIRE(pm2_native(NULL,in,group,ptrs,64,0,0)==-1);
    REQUIRE(pm2_native(out,in,group,ptrs,64,2,0)==-1 && !memcmp(before,out,sizeof(out)));
    REQUIRE(pm2_native(out,in,group,ptrs,64,7,0)==-1 && !memcmp(before,out,sizeof(out)));
}
static void boundaries(unsigned group)
{
    p8_oracle p[2],want[2];inputs(p,group);
    blst_p1_affine a1[2];blst_p2_affine a2[2];blst_p1 r1[2];blst_p2 r2[2];
    uint8_t s[2][64];const uint8_t *ptrs[2];
    for (unsigned lane=0;lane<2;++lane) {
        if (group==1) blst_p1_to_affine(a1+lane,&p[lane].p1);else blst_p2_to_affine(a2+lane,&p[lane].p2);
        for (unsigned j=0;j<64;++j) s[lane][j]=(uint8_t)rng();
        ptrs[lane]=s[lane];
    }
    if (input_set&1) ptrs[1]=NULL;
    const unsigned widths[]={0,1,3,4,5,6,7,8,15,16,31,32,63,64,65,127,128,129,254,255,256,257,383,384,511,512};
    for (unsigned k=0;k<sizeof(widths)/sizeof(widths[0]);++k) for (unsigned nulls=0;nulls<2;++nulls) {
        unsigned bits=widths[k];const uint8_t *const *scalars=nulls?NULL:ptrs;
        int ret=group==1?avxpos4_p1_affine_pmul2(r1,a1,scalars,bits):avxpos4_p2_affine_pmul2(r2,a2,scalars,bits);
        REQUIRE(!ret);
        for (unsigned lane=0;lane<2;++lane) {
            if (bits) pm8_slow(want+lane,p+lane,group,scalars?scalars[lane]:NULL,bits);else want[lane]=p[lane];
            p8_oracle actual;if (group==1) actual.p1=r1[lane];else actual.p2=r2[lane];
            REQUIRE(p8_equal(&actual,want+lane,group));++boundary_checks;
        }
    }
    #ifdef AVXPOS4_TEST_FRONTEND2_OLD
    /* Baseline equivalence is checked on subgroup points. Its unequal table
     * construction is not used as the oracle for arbitrary full-curve input. */
    for (unsigned batch=0;batch<16;++batch) {
        for (unsigned lane=0;lane<2;++lane) {
            p8_seed(p+lane,group,rng(),0);ptrs[lane]=s[lane];
            for (unsigned j=0;j<64;++j) s[lane][j]=(uint8_t)rng();
            if (group==1) blst_p1_to_affine(a1+lane,&p[lane].p1);else blst_p2_to_affine(a2+lane,&p[lane].p2);
        }
        blst_p1 old1[2];blst_p2 old2[2];
        void *out=group==1?(void *)r1:(void *)r2,*old=group==1?(void *)old1:(void *)old2;
        const void *in=group==1?(const void *)a1:(const void *)a2;
        REQUIRE(!pm2_boundary(out,in,group,ptrs,64,0,0));pm2_old_boundary(old,in,group,ptrs,64);
        for (unsigned lane=0;lane<2;++lane) {
            REQUIRE(group==1?blst_p1_is_equal(r1+lane,old1+lane):blst_p2_is_equal(r2+lane,old2+lane));++legacy_checks;
        }
    }
    #endif
    void *out=group==1?(void *)r1:(void *)r2;
    const void *in=group==1?(const void *)a1:(const void *)a2;
    unsigned char before[sizeof(r2)];size_t size=group==1?sizeof(r1):sizeof(r2);memcpy(before,out,size);
    REQUIRE(pm2_boundary(out,in,group,ptrs,513,0,0)==-1 && !memcmp(before,out,size));
    REQUIRE(pm2_boundary(out,NULL,group,ptrs,64,0,0)==-1 && !memcmp(before,out,size));
    REQUIRE(pm2_boundary(NULL,in,group,ptrs,64,0,0)==-1);
    REQUIRE(pm2_boundary(out,in,group,ptrs,64,2,0)==-1 && !memcmp(before,out,size));
    REQUIRE(pm2_boundary(out,in,group,ptrs,64,4,2)==-1 && !memcmp(before,out,size));

}
static void guarded(unsigned group)
{
    long page=sysconf(_SC_PAGESIZE);REQUIRE(page>0);
    uint8_t *regions[2];const uint8_t *ptrs[2];
    for (unsigned lane=0;lane<2;++lane) {
        regions[lane]=mmap(NULL,(size_t)page*2,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
        REQUIRE(regions[lane]!=MAP_FAILED);REQUIRE(!mprotect(regions[lane]+page,(size_t)page,PROT_NONE));
    }
    p8_oracle p[2],want[2];inputs(p,group);
    unsigned words=64*group;uint8_t *buf=malloc((2*words+16)*sizeof(uint64_t));REQUIRE(buf);
    uint64_t *in=(uint64_t *)(buf+8),*out=in+words+8;p2_pack(in,p,shape(group),77);
    const unsigned bits_cases[]={1,2,3,4,5,6,7,8,9,31,32,63,64,65,127,128,255,256,257,383,384,511,512};
    for (unsigned k=0;k<sizeof(bits_cases)/sizeof(bits_cases[0]);++k) {
        unsigned bits=bits_cases[k],bytes=(bits+7)/8;
        for (unsigned lane=0;lane<2;++lane) {
            uint8_t *dst=regions[lane]+page-bytes;ptrs[lane]=dst;
            for (unsigned j=0;j<bytes;++j) dst[j]=(uint8_t)rng();
            pm8_slow(want+lane,p+lane,group,ptrs[lane],bits);
        }
        for (unsigned width=3;width<=6;++width) for (unsigned scan=0;scan<2;++scan) {
            REQUIRE(!pm2_native(out,in,group,ptrs,bits,width,scan));verify(out,want,group,bits,width);
        }
    }
    for (unsigned lane=0;lane<2;++lane) REQUIRE(!munmap(regions[lane],(size_t)page*2));
    free(buf);
}
int main(void)
{
    if (!avxpos4_cpu_supports_ifma()) return 77;
    for (unsigned group=1;group<=2;++group) for (input_set=0;input_set<4;++input_set) { all_bits(group);boundaries(group);guarded(group); }
    printf("PASS pmul2: %u native lane checks; %u R384 boundary lanes; %u R48 subgroup comparisons; every bit length 0..512, windows 3..6 and both scans, full curve and order-3/11/13/23 points, zero/null scalars, infinity, aliases, redundant coordinates, natural alignment and guarded scalar buffers\n",native_checks,boundary_checks,legacy_checks);
    return 0;
}
