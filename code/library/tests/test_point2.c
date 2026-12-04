#define _GNU_SOURCE
#include "point2_oracle.h"
#include "subgroup8_fixtures.h"
#include <inttypes.h>
#include <sys/mman.h>
#include <unistd.h>

static uint64_t checks;
static p8_oracle pool[2][24][2][2];
static void check(const avxpos4_point2_kernel *k,const uint64_t *out,
                  const p8_oracle want[2],unsigned trial,const char *label)
{
    p8_oracle actual[2];
    if (!p2_range(out,k)||!p2_unpack(actual,out,k)) {
        fprintf(stderr,"FAIL range/infinity %s %s trial=%u\n",k->name,label,trial);exit(1);
    }
    for (unsigned lane=0;lane<2;++lane) {
        if (!p8_on_curve(actual+lane,k->group)||!p8_equal(actual+lane,want+lane,k->group)) {
            fprintf(stderr,"FAIL point %s %s trial=%u lane=%u\n",k->name,label,trial,lane);exit(1);
        }
        ++checks;
    }
}
static void avoid_equal(p8_oracle *p,p8_oracle *q,unsigned g)
{
    if (!p8_inf(p,g)&&!p8_inf(q,g)&&p8_equal(p,q,g)) p8_negate(q,g);
    if (!p8_inf(p,g)&&!p8_inf(q,g)&&p8_equal(p,q,g)) abort();
}
static void fixtures(void)
{
    p8_oracle torsion[4];sg8_torsion(torsion,1,3);sg8_torsion(torsion+1,1,11);
    sg8_torsion(torsion+2,2,13);sg8_torsion(torsion+3,2,23);
    for (unsigned g=1;g<=2;++g) for (unsigned t=0;t<24;++t) for (unsigned lane=0;lane<2;++lane) {
        p8_oracle *p=&pool[g-1][t][0][lane],*q=&pool[g-1][t][1][lane];
        p8_seed(p,g,UINT64_C(0x716052)+37*t+lane,t%4==0);
        p8_seed(q,g,UINT64_C(0x397405)+41*t+lane,t%4==0);
        if (t<4) { *p=torsion[2*(g-1)+t%2];*q=*p;p8_double(q,q,g); }
        switch ((lane+t)%8) {
        case 1:*q=*p;break;
        case 2:*q=*p;p8_negate(q,g);break;
        case 3:memset(p,0,sizeof(*p));break;
        case 4:memset(q,0,sizeof(*q));break;
        case 5:memset(p,0,sizeof(*p));memset(q,0,sizeof(*q));break;
        default:break;
        }
    }
}
static uint64_t *guarded(void **base,size_t words,int at_end)
{
    size_t pg=(size_t)sysconf(_SC_PAGESIZE);*base=mmap(NULL,3*pg,PROT_NONE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    if (*base==MAP_FAILED||mprotect((char *)*base+pg,pg,PROT_READ|PROT_WRITE)) abort();
    return (uint64_t *)((char *)*base+pg+(at_end?pg-words*sizeof(uint64_t):0));
}
static void release(void *base)
{ if (munmap(base,3*(size_t)sysconf(_SC_PAGESIZE))) abort(); }
/* Check public word order and Montgomery factor without using the export
 * path. A round trip alone could conceal a shared permutation error. */
static void boundary_mapping(const uint64_t *native,const uint64_t *raw,
                             const avxpos4_point2_kernel *k)
{
    mpz_t p,x,want;mpz_inits(p,x,want,NULL);
    mpz_set_str(p,"1a0111ea397fe69a4b1ba7b6434bacd764774b84f38512bf6730d2a0f6b0f6241eabfffeb153ffffb9feffffffffaaab",16);
    unsigned g=k->group,lanes=k->layout==AVXPOS4_P2_FUSED?4*g:2*g;
    unsigned blocks=k->layout==AVXPOS4_P2_FUSED?2:3;
    for (unsigned block=0;block<blocks;++block) for (unsigned slot=0;slot<lanes;++slot) {
        unsigned point=(slot/g)%2,c=slot%g,xyz=block;
        if (k->layout==AVXPOS4_P2_FUSED) xyz=block?2:slot<2*g?1:0;
        mpz_import(want,6,-1,sizeof(uint64_t),0,0,raw+((point*3+xyz)*g+c)*6);
        mpz_mul_2exp(want,want,32);mpz_mod(want,want,p);
        mpz_set_ui(x,0);
        for (int limb=7;limb>=0;--limb) {
            uint64_t d=native[(block*8+(unsigned)limb)*lanes+slot];
            if (d>>52) abort();
            mpz_mul_2exp(x,x,52);mpz_add_ui(x,x,d);
        }
        mpz_mod(x,x,p);if (mpz_cmp(x,want)) abort();++checks;
    }
    mpz_clears(p,x,want,NULL);
}
static void boundaries(const avxpos4_point2_kernel *k)
{
    uint64_t raw[72],back[72],native[128],alias[128];
    size_t bytes=2*3*k->group*6*sizeof(uint64_t);
    p2_raw(raw,pool[k->group-1][20][0],k,17);
    if (avxpos4_point2_from_mont384(native,raw,k)||avxpos4_point2_to_mont384(back,native,k)||memcmp(raw,back,bytes)) abort();
    boundary_mapping(native,raw,k);
    memcpy(alias,raw,bytes);if (avxpos4_point2_from_mont384(alias,alias,k)||memcmp(alias,native,k->words*sizeof(uint64_t))) abort();
    if (avxpos4_point2_to_mont384(alias,alias,k)||memcmp(alias,raw,bytes)) abort();
    for (int end=0;end<2;++end) {
        void *rb,*nb,*ob;uint64_t *r=guarded(&rb,bytes/8,end),*n=guarded(&nb,k->words,end),*o=guarded(&ob,bytes/8,end);
        memcpy(r,raw,bytes);
        if (avxpos4_point2_from_mont384(n,r,k)||avxpos4_point2_to_mont384(o,n,k)||memcmp(raw,o,bytes)) abort();
        release(rb);release(nb);release(ob);
    }
    checks+=5;
}
int main(void)
{
    if (!avxpos4_cpu_supports_ifma()) return 77;
    fixtures();
    for (size_t ki=0;ki<avxpos4_point2_kernel_count;++ki) {
        const avxpos4_point2_kernel *k=avxpos4_point2_kernels+ki;
        int dbl=!strcmp(k->operation,"double"),unequal=!strcmp(k->operation,"add_unequal");
        _Alignas(64) uint64_t a[130],b[130],out[130],alias[130];
        p8_oracle p[2],q[2],want[2],doubled[2];
        boundaries(k);
        for (unsigned t=0;t<24;++t) {
            memcpy(p,pool[k->group-1][t][0],sizeof(p));memcpy(q,pool[k->group-1][t][1],sizeof(q));
            if (unequal) for (unsigned lane=0;lane<2;++lane) avoid_equal(p+lane,q+lane,k->group);
            p2_pack(a+1,p,k,(t+1)|(t==6?0x10000:0));
            p2_pack(b+1,q,k,(t+73)|(t==6?0x10000:0));
            for (unsigned lane=0;lane<2;++lane) {
                p8_double(doubled+lane,p+lane,k->group);
                if (dbl) want[lane]=doubled[lane];else p8_add(want+lane,p+lane,q+lane,k->group);
            }
            out[0]=out[k->words+1]=UINT64_C(0x123456789abcdef0);
            k->run(out+1,a+1,dbl?NULL:b+1);check(k,out+1,want,t,"unaligned");
            if (out[0]!=UINT64_C(0x123456789abcdef0)||out[k->words+1]!=out[0]) abort();
            memcpy(alias,a,sizeof(alias));k->run(alias+1,alias+1,b+1);check(k,alias+1,want,t,"out=a");
            memcpy(alias,b,sizeof(alias));k->run(alias+1,a+1,alias+1);check(k,alias+1,want,t,"out=b");
            if (!unequal) { memcpy(alias,a,sizeof(alias));k->run(alias+1,alias+1,alias+1);check(k,alias+1,doubled,t,"all aliases"); }
        }
        memset(p,0,sizeof(p));p2_pack(a+1,p,k,11);
        k->run(a+1,a+1,a+1);check(k,a+1,p,0,"all-infinity aliases");
        memcpy(p,pool[k->group-1][20][0],sizeof(p));memcpy(q,pool[k->group-1][20][1],sizeof(q));
        p2_pack(a+1,p,k,91);
        for (unsigned step=0;step<64;++step) {
            if (unequal) for (unsigned lane=0;lane<2;++lane) avoid_equal(p+lane,q+lane,k->group);
            p2_pack(b+1,q,k,97+step);k->run(a+1,a+1,dbl?NULL:b+1);
            for (unsigned lane=0;lane<2;++lane) {
                if (dbl) p8_double(p+lane,p+lane,k->group);else p8_add(p+lane,p+lane,q+lane,k->group);
            }
            check(k,a+1,p,step,"dependent full-curve chain");
        }
        for (int end=0;end<2;++end) {
            void *ab,*bb,*ob;uint64_t *ga=guarded(&ab,k->words,end),*gb=guarded(&bb,k->words,end),*go=guarded(&ob,k->words,end);
            memcpy(ga,a+1,k->words*8);memcpy(gb,b+1,k->words*8);
            /* Re-establish unequal domain at this new chain step. */
            if (unequal) for (unsigned lane=0;lane<2;++lane) avoid_equal(p+lane,q+lane,k->group);
            p2_pack(gb,q,k,73);
            k->run(go,ga,dbl?NULL:gb);
            for (unsigned lane=0;lane<2;++lane) {
                if (dbl) p8_double(want+lane,p+lane,k->group);else p8_add(want+lane,p+lane,q+lane,k->group);
            }
            check(k,go,want,0,"guard pages");release(ab);release(bb);release(ob);
        }
        printf("PASS %s\n",k->name);
    }
    uint64_t sentinel[128],copy[128];memset(sentinel,0xa5,sizeof(sentinel));memcpy(copy,sentinel,sizeof(copy));
    avxpos4_point2_kernel bad=avxpos4_point2_kernels[0];bad.layout=99;
    if (avxpos4_point2_from_mont384(sentinel,copy,&bad)!=-1||avxpos4_point2_to_mont384(sentinel,copy,&bad)!=-1||
        avxpos4_point2_from_mont384(sentinel,copy,NULL)!=-1||avxpos4_point2_to_mont384(sentinel,NULL,&bad)!=-1||memcmp(sentinel,copy,sizeof(copy))) abort();
    checks+=4;
    printf("PASS point2 BLST: %zu kernels; %" PRIu64 " checks; full curve/torsion/zero-p masks/scales/exact aliases/guards/chains\n",avxpos4_point2_kernel_count,checks);
    return 0;
}
