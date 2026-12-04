#define _GNU_SOURCE
#include "pmul8_oracle.h"
#include "point1_oracle.h"
#include "../src/native_frontend.h"
#include "../src/native_transport.h"
#include "../src/weighted_sum8_internal.h"
#include "../src/decompress8_internal.h"
#include "../src/decompress4_internal.h"
#include "../src/decompress2_internal.h"
#include <sys/mman.h>
#include <unistd.h>
#define REQUIRE(c) do { if (!(c)) { fprintf(stderr,"FAIL backend native %d: %s\n",__LINE__,#c);exit(1); } } while (0)
static unsigned reductions,transports,weighted,pipelines,decodes;
static uint64_t state=UINT64_C(0x67e18fce95a8204b);
static uint64_t rng(void) { state^=state<<13;state^=state>>7;state^=state<<17;return state; }
static const avxpos4_point1_kernel *shape(void) { return avxpos4_point1_select(2,"jacobian","add"); }
static void check1(const avxpos4_g2_jac1 *p,const blst_p2 *want)
{
    p8_oracle got;REQUIRE(p1_range((const uint64_t *)p,shape()));
    REQUIRE(p1_unpack(&got,(const uint64_t *)p,shape()));
    REQUIRE(blst_p2_is_equal(&got.p2,want) && blst_p2_on_curve(&got.p2));
}
static void sum_oracle(blst_p2 *sum,const p8_oracle p[8])
{
    memset(sum,0,sizeof(*sum));
    for (unsigned l=0;l<8;++l) blst_p2_add_or_double(sum,sum,&p[l].p2,NULL);
}
static void points(p8_oracle p[8],unsigned trial)
{
    for (unsigned l=0;l<8;++l) p8_seed(p+l,2,rng(),trial%3==0);
    switch (trial%9) {
    case 0:sg8_torsion(p,2,13);sg8_torsion(p+1,2,23);memset(p+2,0,sizeof(*p));break;
    case 1:for (unsigned l=1;l<8;++l) p[l]=p[0];break;
    case 2:for (unsigned l=0;l<4;++l) { p[l+4]=p[l];p8_negate(p+l+4,2); }break;
    case 3:for (unsigned l=0;l<8;l+=2) { p[l+1]=p[l];p8_negate(p+l+1,2); }break;
    case 4:memset(p,0,8*sizeof(*p));break;
    case 5:for (unsigned l=0;l<8;++l) if (l!=trial/8%8) memset(p+l,0,sizeof(*p));break;
    case 6:for (unsigned l=0;l<8;++l) sg8_torsion(p+l,2,l%2?13:23);break;
    case 8:
        p[2]=p[0];p[3]=p[1];p8_negate(p+2,2);p8_negate(p+3,2);
        for (unsigned l=0;l<4;++l) p[l+4]=p[l];
        break; /* first ADD gives 2P,2Q,-2P,-2Q: cancellation at width2 */
    default:break;
    }
}
static void test_reduction(void)
{
    for (unsigned trial=0;trial<96;++trial) {
        p8_oracle p[8];points(p,trial);avxpos4_g2_jac8 in;
        j8_pack((uint64_t *)&in,p,2,52,trial+31);
        blst_p2 sum;sum_oracle(&sum,p);
        avxpos4_g2_jac1 out;
        for (unsigned mode=0;mode<2;++mode) {
            avxpos4_r52_g2_sum8_mode(&out,&in,mode);check1(&out,&sum);++reductions;
        }
        avxpos4_r52_g2_sum8(&out,&in);check1(&out,&sum);++reductions;
        for (unsigned l=0;l<8;++l) {
            avxpos4_g2_8_to_1(&out,&in,l);check1(&out,&p[l].p2);++transports;
        }
        for (unsigned half=0;half<2;++half) {
            avxpos4_g2_jac4 q;avxpos4_g2_8_to_4(&q,&in,4*half);
            for (unsigned l=0;l<4;++l) { avxpos4_g2_4_to_1(&out,&q,l);check1(&out,&p[4*half+l].p2);++transports; }
            for (unsigned pair=0;pair<2;++pair) {
                avxpos4_g2_jac2 r;avxpos4_g2_4_to_2(&r,&q,2*pair);
                for (unsigned l=0;l<2;++l) { avxpos4_g2_2_to_1(&out,&r,l);check1(&out,&p[4*half+2*pair+l].p2);++transports; }
            }
        }
    }
}
static void test_weighted(void)
{
    const unsigned widths[]={0,1,2,3,4,5,7,8,9,15,16,31,32,63,64,65,127,128,129,255,256,257,383,384,511,512};
    for (unsigned trial=0;trial<8;++trial) {
        p8_oracle p[8];points(p,trial);blst_p2_affine a[8];
        uint8_t s[8][64];const uint8_t *ptrs[8];
        for (unsigned l=0;l<8;++l) {
            blst_p2_to_affine(a+l,&p[l].p2);ptrs[l]=s[l];
            for (unsigned j=0;j<64;++j) s[l][j]=(uint8_t)rng();
        }
        memset(s[0],0,64);memset(s[1],255,64);ptrs[7]=NULL;
        for (unsigned b=0;b<sizeof(widths)/sizeof(widths[0]);++b) {
            unsigned bits=widths[b];p8_oracle want[8];
            const uint8_t *const *sp=trial==6?NULL:ptrs;
            for (unsigned l=0;l<8;++l) { if (bits) pm8_slow(want+l,p+l,2,sp?sp[l]:NULL,bits);else want[l]=p[l]; }
            blst_p2 sum;sum_oracle(&sum,want);
            for (unsigned mode=0;mode<2;++mode) {
                blst_p2 out;REQUIRE(!avxpos4_p2_affine_pmul_sum8_mode(&out,a,sp,bits,mode));
                REQUIRE(blst_p2_is_equal(&out,&sum) && blst_p2_on_curve(&out));++weighted;
            }
        }
        blst_p2 out,before;memset(&out,0xa5,sizeof(out));before=out;
        REQUIRE(avxpos4_p2_affine_pmul_sum8(&out,a,ptrs,513)==-1 && !memcmp(&out,&before,sizeof(out)));
        REQUIRE(avxpos4_p2_affine_pmul_sum8(&out,NULL,ptrs,64)==-1 && !memcmp(&out,&before,sizeof(out)));
        REQUIRE(avxpos4_p2_affine_pmul_sum8(NULL,a,ptrs,64)==-1);
        REQUIRE(avxpos4_p2_affine_pmul_sum8_mode(&out,a,ptrs,64,2)==-1 && !memcmp(&out,&before,sizeof(out)));
    }
}
static unsigned nonzero(const uint64_t *p,unsigned n)
{ uint64_t v=0;for (unsigned j=0;j<n;++j) v|=p[j];return v!=0; }
static BLST_ERROR reference(blst_p1 out[8],blst_p2 *sum,const blst_p1_affine *pk,
    const uint8_t *sig,const uint8_t *s,size_t n,unsigned flags)
{
    blst_p2_affine a[8];
    for (unsigned l=0;l<n;++l) if (blst_p2_uncompress(a+l,sig+96*l)!=BLST_SUCCESS) return BLST_BAD_ENCODING;
    if (flags&2) for (unsigned l=0;l<n;++l)
        if (blst_p2_affine_is_inf(a+l) || !blst_p2_affine_in_g2(a+l)) return BLST_POINT_NOT_IN_GROUP;
    if (flags&1) for (unsigned l=0;l<n;++l) {
        if (n==1 && !nonzero(pk[l].x.l,6)) continue;
        if (blst_p1_affine_is_inf(pk+l) || !blst_p1_affine_in_g1(pk+l)) return BLST_POINT_NOT_IN_GROUP;
    }
    memset(sum,0,sizeof(*sum));
    for (unsigned l=0;l<n;++l) {
        p8_oracle p,r;blst_p1_from_affine(&p.p1,pk+l);
        if (n==1 && !nonzero(pk[l].x.l,6)) memset(&p.p1.z,0,sizeof(p.p1.z));
        pm8_slow(&r,&p,1,s+8*l,64);out[l]=r.p1;
        blst_p2_from_affine(&p.p2,a+l);
        if (n==1 && !nonzero((const uint64_t *)&a[l].x,12)) memset(&p.p2.z,0,sizeof(p.p2.z));
        pm8_slow(&r,&p,2,s+8*l,64);blst_p2_add_or_double(sum,sum,&r.p2,NULL);
    }
    return BLST_SUCCESS;
}
static void pipeline_check(const blst_p1_affine *pk,const uint8_t *sig,const uint8_t *s,size_t n,unsigned flags)
{
    blst_p1 want[8],out[8],before[8];blst_p2 sum,actual,saved;
    BLST_ERROR expected=reference(want,&sum,pk,sig,s,n,flags);
    for (unsigned mode=0;mode<2;++mode) {
        memset(out,0x5a,sizeof(out));memcpy(before,out,sizeof(out));memset(&actual,0xa5,sizeof(actual));saved=actual;
        BLST_ERROR got=avxpos4_vms_native_frontend(out,&actual,pk,flags&1,sig,flags&2,s,n,mode);
        if (got!=expected) { fprintf(stderr,"n=%zu flags=%u expected=%d got=%d\n",n,flags,expected,got);REQUIRE(0); }
        if (got==BLST_SUCCESS) {
            REQUIRE(blst_p2_is_equal(&actual,&sum));
            for (unsigned l=0;l<n;++l) REQUIRE(blst_p1_is_equal(out+l,want+l));
            REQUIRE(!memcmp(out+n,before+n,(8-n)*sizeof(*out)));
        } else REQUIRE(!memcmp(out,before,sizeof(out)) && !memcmp(&actual,&saved,sizeof(actual)));
        ++pipelines;
    }
}
static void test_pipeline(void)
{
    for (unsigned trial=0;trial<14;++trial) for (unsigned n=1;n<=8;++n) {
        blst_p1_affine pk[8];uint8_t sig[8][96],scalars[8][8];p8_oracle p[8],q[8];
        for (unsigned l=0;l<n;++l) {
            p8_seed(p+l,1,rng(),trial==10);p8_seed(q+l,2,rng(),trial==10);
            for (unsigned j=0;j<8;++j) scalars[l][j]=(uint8_t)rng();
        }
        if (trial==1 || trial==11) sg8_torsion(q,2,trial==1?13:23);
        if (trial==2 || trial==6 || trial==11) sg8_torsion(p,1,trial==11?11:3);
        if (trial==3) memset(q+n-1,0,sizeof(*q));
        if (trial==4) memset(p+n-1,0,sizeof(*p));
        if (trial==7) { memset(p,0,n*sizeof(*p));memset(q,0,n*sizeof(*q)); }
        if (trial==8) memset(scalars,0,sizeof(scalars));
        if (trial==9) for (unsigned l=1;l<n;l+=2) {
            p[l]=p[l-1];p8_negate(p+l,1);q[l]=q[l-1];p8_negate(q+l,2);memcpy(scalars[l],scalars[l-1],8);
        }
        if (trial>=12) {
            for (unsigned l=0;l<n;++l) { q[l]=q[0];memset(scalars[l],0,8);scalars[l][0]=1; }
            for (unsigned l=4;l<n;++l) {
                p8_double(q+l,q+l,2);if (trial==12) p8_double(q+l,q+l,2);
                p8_negate(q+l,2);
            }
            /* n=5: 4P+(-4P); n=6: 4P+(-2P)+(-2P), both nonzero partials. */
        }
        for (unsigned l=0;l<n;++l) { blst_p1_to_affine(pk+l,&p[l].p1);blst_p2_compress(sig[l],&q[l].p2); }
        if (trial==5 || trial==6) sig[n-1][0]=0;
        for (unsigned flags=0;flags<4;++flags) pipeline_check(pk,&sig[0][0],&scalars[0][0],n,flags);
    }
    blst_p1 out[8],saved[8];blst_p2 sum,before;blst_p1_affine pk[8];uint8_t sig[768]={0},s[64]={0};
    memset(out,0xaa,sizeof(out));memcpy(saved,out,sizeof(out));memset(&sum,0x55,sizeof(sum));before=sum;
    for (unsigned n=0;n<=9;n+=9) REQUIRE(avxpos4_vms_native_frontend(out,&sum,pk,1,sig,1,s,n,1)==BLST_BAD_ENCODING);
    REQUIRE(avxpos4_vms_native_frontend(out,&sum,NULL,1,sig,1,s,1,1)==BLST_BAD_ENCODING);
    REQUIRE(!memcmp(out,saved,sizeof(out)) && !memcmp(&sum,&before,sizeof(sum)));
}
static void test_decode(void)
{
    for (unsigned width=2;width<=8;width*=2) for (unsigned n=1;n<=width;++n) for (unsigned trial=0;trial<4;++trial) {
        uint8_t sig[768],finite=0;blst_p2_affine a[8];p8_oracle p[8];
        for (unsigned l=0;l<n;++l) {
            p8_seed(p+l,2,rng(),trial==2);if (trial==1 || (trial==3 && l%2)) memset(p+l,0,sizeof(*p));
            blst_p2_compress(sig+96*l,&p[l].p2);blst_p2_to_affine(a+l,&p[l].p2);
            finite|=(uint8_t)((!blst_p2_is_inf(&p[l].p2))<<l);
        }
        uint8_t mask=0xff;avxpos4_g2_jac8 d8;avxpos4_g2_jac4 d4;avxpos4_g2_jac2 d2;blst_p2 out[8];uint64_t ok;
        if (width==8) { ok=avxpos4_r52_g2_uncompress8(&d8,&mask,sig,n);avxpos4_pmul8_unpack(out,(const uint64_t *)&d8,2); }
        else if (width==4) { ok=avxpos4_r52_g2_uncompress4(&d4,&mask,sig,n);avxpos4_point4_to_mont384((uint64_t *)out,(const uint64_t *)&d4,avxpos4_point4_select(2,"jacobian","add")); }
        else { ok=avxpos4_r52_g2_uncompress2(&d2,&mask,sig,n);avxpos4_point2_to_mont384((uint64_t *)out,(const uint64_t *)&d2,avxpos4_point2_select(2,"jacobian","add")); }
        REQUIRE(ok && mask==finite);
        const uint64_t *raw=width==8?(const uint64_t *)&d8:width==4?(const uint64_t *)&d4:(const uint64_t *)&d2;
        REQUIRE(p8_range(raw,52,width==8?384:width==4?192:128));
        for (unsigned l=n;l<width;++l) {
            avxpos4_g2_jac1 pad;
            if (width==8) avxpos4_g2_8_to_1(&pad,&d8,l);
            else if (width==4) avxpos4_g2_4_to_1(&pad,&d4,l);
            else avxpos4_g2_2_to_1(&pad,&d2,l);
            const uint64_t *words=(const uint64_t *)&pad;
            REQUIRE(!nonzero(words,sizeof(pad)/sizeof(*words)));
        }
        for (unsigned l=0;l<width;++l) { if (l<n) REQUIRE(blst_p2_is_equal(out+l,&p[l].p2));else REQUIRE(blst_p2_is_inf(out+l)); }
        sig[0]=0;mask=0xa5;uint8_t saved[sizeof(d8)];void *dst=width==8?(void *)&d8:width==4?(void *)&d4:(void *)&d2;
        size_t bytes=width==8?sizeof(d8):width==4?sizeof(d4):sizeof(d2);memset(dst,0x5a,bytes);memcpy(saved,dst,bytes);
        ok=width==8?avxpos4_r52_g2_uncompress8(dst,&mask,sig,n):width==4?avxpos4_r52_g2_uncompress4(dst,&mask,sig,n):avxpos4_r52_g2_uncompress2(dst,&mask,sig,n);
        REQUIRE(!ok && mask==0xa5 && !memcmp(dst,saved,bytes));++decodes;
    }
}
static void test_guards(void)
{
    size_t page=(size_t)sysconf(_SC_PAGESIZE);uint8_t *regions[5];
    for (unsigned i=0;i<5;++i) { regions[i]=mmap(NULL,2*page,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);REQUIRE(regions[i]!=MAP_FAILED);REQUIRE(!mprotect(regions[i]+page,page,PROT_NONE)); }
    for (unsigned n=1;n<=8;++n) {
        blst_p1_affine *pk=(void *)(regions[0]+page-n*sizeof(*pk));uint8_t *sig=regions[1]+page-96*n,*s=regions[2]+page-8*n;
        blst_p1 *out=(void *)(regions[3]+page-n*sizeof(*out));blst_p2 *sum=(void *)(regions[4]+page-sizeof(*sum));
        for (unsigned l=0;l<n;++l) { p8_oracle p,q;p8_seed(&p,1,rng(),0);p8_seed(&q,2,rng(),0);blst_p1_to_affine(pk+l,&p.p1);blst_p2_compress(sig+96*l,&q.p2);memset(s+8*l,255,8); }
        REQUIRE(avxpos4_vms_native_frontend(out,sum,pk,1,sig,1,s,n,1)==BLST_SUCCESS);
        blst_p1 want[8];blst_p2 total;REQUIRE(reference(want,&total,pk,sig,s,n,3)==BLST_SUCCESS);
        for (unsigned l=0;l<n;++l) REQUIRE(blst_p1_is_equal(out+l,want+l));
        REQUIRE(blst_p2_is_equal(sum,&total));++pipelines;
    }
    for (unsigned i=0;i<5;++i) REQUIRE(!munmap(regions[i],2*page));
}
int main(void)
{
    if (!avxpos4_cpu_supports_ifma()) return 77;
    test_reduction();test_weighted();test_decode();test_pipeline();test_guards();
    printf("PASS backend native: %u reductions, %u R52 transports, %u weighted sums, %u native decodes, %u pipelines; full curve/torsion, cancellation, all widths/flags, errors, padding and guards\n",reductions,transports,weighted,decodes,pipelines);return 0;
}
