#define _GNU_SOURCE
#include "avxpos4_frontend4.h"
#include "../src/decompress4_internal.h"
#include "point4_oracle.h"
#include <gmp.h>
#include <sys/mman.h>
#include <unistd.h>

extern uint64_t blst_p2s_uncompress_batch4_v4x(blst_p2_affine *,const uint8_t *,size_t);
static const uint64_t modulus[6]={UINT64_C(0xb9feffffffffaaab),UINT64_C(0x1eabfffeb153ffff),
    UINT64_C(0x6730d2a0f6b0f624),UINT64_C(0x64774b84f38512bf),
    UINT64_C(0x4b1ba7b6434bacd7),UINT64_C(0x1a0111ea397fe69a)};
static unsigned field_checks,reciprocal_checks,encoding_checks,batches,full_curve;
static uint64_t rng=UINT64_C(0x473caed90b582fa1);
#define REQUIRE(c) do { if (!(c)) { fprintf(stderr,"FAIL %s:%d: %s\n",__FILE__,__LINE__,#c);exit(1); } } while (0)
static uint64_t random64(void)
{ rng^=rng<<13;rng^=rng>>7;rng^=rng<<17;return rng; }
static void random_fp(blst_fp *out,unsigned choice)
{
    uint64_t w[6];for (unsigned i=0;i<6;++i) w[i]=random64();w[5]&=UINT64_C(0x0fffffffffffffff);
    if (choice<4) { memset(w,0,sizeof(w));w[0]=choice; }
    if (choice==4) { memcpy(w,modulus,sizeof(w));--w[0]; }
    blst_fp_from_uint64(out,w);
}
static void pack(uint64_t *out,const blst_fp2 in[4],unsigned components)
{
    uint64_t mont[8][6];
    for (unsigned i=0;i<4;++i) for (unsigned c=0;c<components;++c)
        memcpy(mont[components*i+c],in[i].fp[c].l,sizeof(mont[0]));
    if (components==1) avxpos4_fp4_from_mont384(out,(const uint64_t (*)[6])mont);
    else REQUIRE(avxpos4_from_mont384(out,(const uint64_t (*)[6])mont,52)==0);
}
static void unpack(blst_fp2 out[4],const uint64_t *in,unsigned components)
{
    uint64_t mont[8][6];memset(out,0,4*sizeof(*out));
    if (components==1) avxpos4_fp4_to_mont384(mont,in);
    else REQUIRE(avxpos4_to_mont384(mont,in,52)==0);
    for (unsigned i=0;i<4;++i) for (unsigned c=0;c<components;++c)
        memcpy(out[i].fp[c].l,mont[components*i+c],sizeof(mont[0]));
}
static avxpos4_point4_kernel shape(unsigned components)
{
    avxpos4_point4_kernel k={0};k.group=components;k.layout=components==1?AVXPOS4_P4_VL:AVXPOS4_P4_PACKED;
    k.words=32*components;return k;
}
static void test_roots(void)
{
    mpz_t p,a,b,n;mpz_inits(p,a,b,n,NULL);mpz_import(p,6,-1,8,0,0,modulus);
    for (unsigned components=1;components<=2;++components) for (unsigned round=0;round<128;++round) {
        _Alignas(64) uint64_t memory[66],output[66],alias[66];uint64_t *in=memory+1,*root=output+1;
        blst_fp2 input[4]={0},result[4];avxpos4_point4_kernel k=shape(components);
        for (unsigned lane=0;lane<4;++lane) {
            for (unsigned c=0;c<components;++c) random_fp(&input[lane].fp[c],round<2?lane+round:9);
            if (components==2 && round%4==0) p8_small(&input[lane].fp[1],0);
            if (components==2 && round%4==1) p8_small(&input[lane].fp[0],0);
            if (round%4==2) {
                if (components==1) blst_fp_sqr(&input[lane].fp[0],&input[lane].fp[0]);
                else blst_fp2_sqr(&input[lane],&input[lane]);
            }
        }
        pack(in,input,components);p4_representative(in,&k,round);
        uint8_t mask=components==1?avxpos4_r52_fp4_sqrt(root,in):avxpos4_r52_fp2_4_sqrt(root,in);
        REQUIRE(!(mask&0xf0) && p4_range(root,&k));
        memcpy(alias+1,in,k.words*sizeof(uint64_t));
        uint8_t same=components==1?avxpos4_r52_fp4_sqrt(alias+1,alias+1):avxpos4_r52_fp2_4_sqrt(alias+1,alias+1);
        REQUIRE(mask==same && !memcmp(alias+1,root,k.words*sizeof(uint64_t)));unpack(result,root,components);
        for (unsigned lane=0;lane<4;++lane) {
            uint64_t w[6];blst_uint64_from_fp(w,&input[lane].fp[0]);mpz_import(a,6,-1,8,0,0,w);
            if (components==1) mpz_set(n,a);
            else { blst_uint64_from_fp(w,&input[lane].fp[1]);mpz_import(b,6,-1,8,0,0,w);mpz_mul(n,a,a);mpz_addmul(n,b,b);mpz_mod(n,n,p); }
            int square=mpz_legendre(n,p)>=0;REQUIRE(!!(mask&(1u<<lane))==square);
            blst_fp2 check={0};
            if (square) {
                if (components==1) blst_fp_sqr(&check.fp[0],&result[lane].fp[0]);else blst_fp2_sqr(&check,&result[lane]);
                REQUIRE(!memcmp(&check,&input[lane],sizeof(check)));
            } else {
                REQUIRE(p8_fp2_zero(&result[lane]));
                for (unsigned j=0;j<8;++j) for (unsigned c=0;c<components;++c)
                    REQUIRE(root[(4*j+lane)*components+c]==0);
            }
            field_checks+=2;
        }
    }
    mpz_clears(p,a,b,n,NULL);
}
static void power(blst_fp *out,const blst_fp *in,const mpz_t e)
{
    blst_fp x;p8_small(&x,1);
    for (size_t bit=mpz_sizeinbase(e,2);bit--;) { blst_fp_sqr(&x,&x);if (mpz_tstbit(e,bit)) blst_fp_mul(&x,&x,in); }
    *out=x;
}
static void test_reciprocal(void)
{
    blst_fp2 c,n={0},p={0},z,lanes[4],output[4],root;
    p8_small(&z.fp[0],2);p8_small(&z.fp[1],1);blst_fp2_cneg(&z,&z,1);
    blst_fp2_sqr(&c,&z);blst_fp2_mul(&c,&c,&z);blst_fp2_inverse(&c,&c);
    REQUIRE(!blst_fp2_sqrt(&root,&c));
    blst_fp t;blst_fp_sqr(&n.fp[0],&c.fp[0]);blst_fp_sqr(&t,&c.fp[1]);blst_fp_add(&n.fp[0],&n.fp[0],&t);
    mpz_t e;mpz_init(e);mpz_import(e,6,-1,8,0,0,modulus);mpz_sub_ui(e,e,3);mpz_fdiv_q_2exp(e,e,2);
    power(&p.fp[0],&n.fp[0],e);mpz_clear(e);
    uint64_t pc[64],pn[32],pp[32],input[64],actual[64],alias[64];
    for (unsigned i=0;i<4;++i) lanes[i]=c;
    pack(pc,lanes,2);
    for (unsigned i=0;i<4;++i) lanes[i]=n;
    pack(pn,lanes,1);
    for (unsigned i=0;i<4;++i) lanes[i]=p;
    pack(pp,lanes,1);
    avxpos4_point4_kernel k=shape(2);
    for (unsigned trial=0;trial<64;++trial) {
        uint8_t expected=0;
        for (unsigned lane=0;lane<4;++lane) {
            random_fp(&lanes[lane].fp[0],9);random_fp(&lanes[lane].fp[1],9);
            if (trial%4==0) p8_small(&lanes[lane].fp[0],0);
            if (trial%4==1) p8_small(&lanes[lane].fp[1],0);
            if (trial==0 && lane==0) memset(lanes+lane,0,sizeof(*lanes));
            if (blst_fp2_sqrt(&root,lanes+lane)) expected|=(uint8_t)(1u<<lane);
        }
        pack(input,lanes,2);p4_representative(input,&k,trial);memcpy(alias,input,sizeof(alias));
        uint8_t mask=avxpos4_r52_fp2_4_recip_sqrt_fallback(actual,input,pc,pn,pp);
        REQUIRE(mask==expected && p4_range(actual,&k));
        REQUIRE(avxpos4_r52_fp2_4_recip_sqrt_fallback(alias,alias,pc,pn,pp)==mask && !memcmp(alias,actual,sizeof(alias)));
        unpack(output,actual,2);
        for (unsigned lane=0;lane<4;++lane) {
            blst_fp2 product,one={0};p8_small(&one.fp[0],1);
            blst_fp2_sqr(&product,output+lane);blst_fp2_mul(&product,&product,lanes+lane);
            if (!(mask&(1u<<lane))) blst_fp2_mul(&product,&product,&c);
            if (p8_fp2_zero(lanes+lane)) REQUIRE(p8_fp2_zero(output+lane));else REQUIRE(!memcmp(&product,&one,sizeof(one)));
            ++reciprocal_checks;
        }
    }
}
static void check_batch(const uint8_t *input,size_t n)
{
    blst_p2_affine expected[4],out[5],saved[5],old[4];int valid=1;
    for (unsigned lane=0;lane<n;++lane) { valid&=blst_p2_uncompress(expected+lane,input+96*lane)==BLST_SUCCESS;++encoding_checks; }
    memset(out,0xa5,sizeof(out));memcpy(saved,out,sizeof(saved));
    REQUIRE(avxpos4_p2s_uncompress_batch4_v4x(out,input,n)==(uint64_t)valid);
    REQUIRE(blst_p2s_uncompress_batch4_v4x(old,input,n)==(uint64_t)valid);
    if (valid) { REQUIRE(!memcmp(out,expected,n*sizeof(*out)));REQUIRE(!memcmp(out,old,n*sizeof(*out))); }
    else REQUIRE(!memcmp(out,saved,sizeof(out)));
    REQUIRE(!memcmp(out+n,saved+n,(5-n)*sizeof(*out)));++batches;
}
static void encode_integer(uint8_t out[48],const uint64_t in[6])
{ for (unsigned i=0;i<48;++i) out[47-i]=(uint8_t)(in[i/8]>>(8*(i%8))); }
static void test_encodings(void)
{
    uint8_t good[4][96],work[4][96];blst_p2_affine affine[4];
    for (unsigned trial=0;trial<32;++trial) {
        for (unsigned lane=0;lane<4;++lane) {
            p8_oracle p;p8_seed(&p,2,1337+trial*79+lane,trial&1);blst_p2_to_affine(affine+lane,&p.p2);
            if (!blst_p2_affine_in_g2(affine+lane)) ++full_curve;
            blst_p2_affine_compress(good[lane],affine+lane);
            if ((trial+lane)%7==0) { memset(good[lane],0,96);good[lane][0]=0xc0; }
        }
        for (size_t n=1;n<=4;++n) check_batch(good[0],n);
        for (unsigned lane=0;lane<4;++lane) if (!(good[lane][0]&0x40)) {
            memcpy(work,good,sizeof(work));work[lane][0]^=0x20;check_batch(work[0],4);
        }
    }
    REQUIRE(full_curve>0);
    for (unsigned lane=0;lane<4;++lane) blst_p2_affine_compress(good[lane],affine+lane);
    for (unsigned lane=0;lane<4;++lane) {
        for (unsigned flags=0;flags<8;++flags) {
            memcpy(work,good,sizeof(work));work[lane][0]=(work[lane][0]&0x1f)|(uint8_t)(flags<<5);check_batch(work[0],4);
        }
        for (unsigned c=0;c<2;++c) for (unsigned choice=0;choice<5;++choice) {
            uint64_t words[6];memcpy(words,modulus,sizeof(words));
            if (choice==1) ++words[0];
            if (choice==2) --words[0];
            if (choice==3) memset(words,0,sizeof(words));
            if (choice==4) memset(words,0xff,sizeof(words));
            memcpy(work,good,sizeof(work));encode_integer(work[lane]+48*c,words);
            work[lane][0]=(work[lane][0]&0x1f)|0x80;check_batch(work[0],4);
        }
        for (unsigned variant=0;variant<5;++variant) {
            memcpy(work,good,sizeof(work));memset(work[lane],0,96);work[lane][0]=0xc0;
            if (variant==1) work[lane][0]=0xe0;
            if (variant==2) work[lane][0]=0x40;
            if (variant==3) work[lane][1]=1;
            if (variant==4) work[lane][95]=1;
            check_batch(work[0],4);
        }
    }
    memset(work,0,sizeof(work));for (unsigned i=0;i<4;++i) work[i][0]=0xc0;
    for (size_t n=1;n<=4;++n) check_batch(work[0],n);
    /* Legacy may write the first infinity before detecting a later error.
     * The new API must leave the ENTIRE output unchanged on this input. */
    work[1][0]=0;check_batch(work[0],2);
    for (unsigned trial=0;trial<128;++trial) {
        for (unsigned lane=0;lane<4;++lane) {
            for (unsigned i=0;i<96;++i) work[lane][i]=(uint8_t)random64();
            work[lane][0]=(work[lane][0]&0x0f)|0x80;work[lane][48]&=0x0f;
            if (trial&1) work[lane][0]|=0x20;
            check_batch(work[lane],1);
        }
        check_batch(work[0],4);
    }
    blst_p2_affine out[4],saved[4];memset(out,0x69,sizeof(out));memcpy(saved,out,sizeof(out));
    REQUIRE(!avxpos4_p2s_uncompress_batch4_v4x(NULL,good[0],4));
    REQUIRE(!avxpos4_p2s_uncompress_batch4_v4x(out,NULL,4));
    REQUIRE(!avxpos4_p2s_uncompress_batch4_v4x(out,good[0],0));
    REQUIRE(!avxpos4_p2s_uncompress_batch4_v4x(out,good[0],5));REQUIRE(!memcmp(out,saved,sizeof(out)));
    size_t page=(size_t)sysconf(_SC_PAGESIZE);
    uint8_t *im=mmap(NULL,2*page,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    uint8_t *om=mmap(NULL,2*page,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    REQUIRE(im!=MAP_FAILED && om!=MAP_FAILED);REQUIRE(!mprotect(im+page,page,PROT_NONE) && !mprotect(om+page,page,PROT_NONE));
    for (size_t n=1;n<=4;++n) {
        uint8_t *input=im+page-96*n;blst_p2_affine *output=(blst_p2_affine *)(void *)(om+page-n*sizeof(*output));
        memcpy(input,good,96*n);REQUIRE(avxpos4_p2s_uncompress_batch4_v4x(output,input,n));
        for (unsigned lane=0;lane<n;++lane) { blst_p2_affine ref;REQUIRE(blst_p2_uncompress(&ref,input+96*lane)==BLST_SUCCESS);REQUIRE(!memcmp(&ref,output+lane,sizeof(ref))); }
    }
    REQUIRE(!munmap(im,2*page) && !munmap(om,2*page));
    uint8_t unaligned[385];memcpy(unaligned+1,good,sizeof(good));check_batch(unaligned+1,4);
}
int main(void)
{
    if (!avxpos4_cpu_supports_ifma()) return 77;
    test_roots();test_reciprocal();test_encodings();
    printf("PASS frontend4 roots: %u GMP/BLST root lane checks, %u reciprocal fallback lanes; zero/p, pure real/imaginary, nonsquares, exact aliases, low-four-bit masks\n",field_checks,reciprocal_checks);
    printf("PASS G2 decompress4: %u batches, %u scalar BLST encoding checks, %u full-curve fixtures; R48 bool/valid-output agreement, failure preservation, n=1..4, flags/sign/range/infinity, guards\n",batches,encoding_checks,full_curve);
    return 0;
}
