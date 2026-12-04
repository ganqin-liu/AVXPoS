#define _GNU_SOURCE
#include "avxpos4_vms8.h"
#include "../src/decompress8_internal.h"
#include "point8_oracle.h"
#include <gmp.h>
#include <sys/mman.h>
#include <unistd.h>

extern uint64_t blst_p2s_uncompress_batch8_v8x(blst_p2_affine *,const uint8_t *,size_t);
static const uint64_t modulus[6]={UINT64_C(0xb9feffffffffaaab),UINT64_C(0x1eabfffeb153ffff),
    UINT64_C(0x6730d2a0f6b0f624),UINT64_C(0x64774b84f38512bf),
    UINT64_C(0x4b1ba7b6434bacd7),UINT64_C(0x1a0111ea397fe69a)};
static unsigned long field_checks,encoding_checks,batches,full_curve;
static uint64_t rng=UINT64_C(0x9bc7236efad98135);

#define REQUIRE(condition) do { if (!(condition)) { fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#condition);exit(1); } } while (0)
static uint64_t random64(void)
{ rng^=rng<<13;rng^=rng>>7;rng^=rng<<17;return rng; }
static void random_fp(blst_fp *out,unsigned choice)
{
    uint64_t words[6];for (unsigned i=0;i<6;++i) words[i]=random64();
    words[5]&=UINT64_C(0x0fffffffffffffff);
    if (choice<4) { memset(words,0,sizeof(words));words[0]=choice; }
    if (choice==4) { memcpy(words,modulus,sizeof(words));--words[0]; }
    blst_fp_from_uint64(out,words);
}

static void test_fields(void)
{
    mpz_t p,a,b,norm;mpz_inits(p,a,b,norm,NULL);mpz_import(p,6,-1,8,0,0,modulus);
    for (unsigned components=1;components<=2;++components) for (unsigned round=0;round<96;++round) {
        uint64_t packed[128]={0},root[128],alias[128],mont[8][6];
        blst_fp2 input[8],result[8];memset(input,0,sizeof(input));memset(result,0,sizeof(result));
        for (unsigned lane=0;lane<8;++lane) {
            for (unsigned c=0;c<components;++c) random_fp(&input[lane].fp[c],round?8:lane);
            if (components==2 && round%4==0) p8_small(&input[lane].fp[1],0);
            if (components==2 && round%4==1) p8_small(&input[lane].fp[0],0);
            if (round%4==2) {
                if (components==1) blst_fp_sqr(&input[lane].fp[0],&input[lane].fp[0]);
                else blst_fp2_sqr(&input[lane],&input[lane]);
            }
        }
        for (unsigned c=0;c<components;++c) {
            for (unsigned lane=0;lane<8;++lane) memcpy(mont[lane],input[lane].fp[c].l,sizeof(mont[lane]));
            REQUIRE(avxpos4_from_mont384(packed+64*c,mont,52)==0);
        }
        p8_representative(packed,52,64*components,round);
        uint8_t mask=components==1?avxpos4_r52_fp8_sqrt(root,packed):avxpos4_r52_fp2_8_sqrt(root,packed);
        REQUIRE(p8_range(root,52,64*components));
        memcpy(alias,packed,64*components*sizeof(uint64_t));
        uint8_t alias_mask=components==1?avxpos4_r52_fp8_sqrt(alias,alias):avxpos4_r52_fp2_8_sqrt(alias,alias);
        REQUIRE(mask==alias_mask && memcmp(alias,root,64*components*sizeof(uint64_t))==0);
        for (unsigned c=0;c<components;++c) {
            REQUIRE(avxpos4_to_mont384(mont,root+64*c,52)==0);
            for (unsigned lane=0;lane<8;++lane) memcpy(result[lane].fp[c].l,mont[lane],sizeof(mont[lane]));
        }
        for (unsigned lane=0;lane<8;++lane) {
            uint64_t words[6];blst_uint64_from_fp(words,&input[lane].fp[0]);mpz_import(a,6,-1,8,0,0,words);
            if (components==1) mpz_set(norm,a);
            else {
                blst_uint64_from_fp(words,&input[lane].fp[1]);mpz_import(b,6,-1,8,0,0,words);
                mpz_mul(norm,a,a);mpz_addmul(norm,b,b);mpz_mod(norm,norm,p);
            }
            int square=mpz_legendre(norm,p)>=0;
            REQUIRE(!!(mask&(1u<<lane))==square);
            if (square) {
                blst_fp2 check;
                if (components==1) { blst_fp_sqr(&check.fp[0],&result[lane].fp[0]);REQUIRE(!memcmp(&check.fp[0],&input[lane].fp[0],sizeof(blst_fp))); }
                else { blst_fp2_sqr(&check,&result[lane]);REQUIRE(!memcmp(&check,&input[lane],sizeof(check))); }
            } else {
                for (unsigned c=0;c<components;++c) for (unsigned j=0;j<8;++j) REQUIRE(root[c*64+j*8+lane]==0);
            }
            field_checks+=2;
        }
    }
    mpz_clears(p,a,b,norm,NULL);
}

static void check_batch(const uint8_t *input,size_t n)
{
    blst_p2_affine expected[8],actual[9],before[9],old[8];int valid=1;
    for (unsigned lane=0;lane<n;++lane) {
        BLST_ERROR result=blst_p2_uncompress(&expected[lane],input+96*lane);
        valid&=result==BLST_SUCCESS;++encoding_checks;
    }
    memset(actual,0xa5,sizeof(actual));memcpy(before,actual,sizeof(actual));
    uint64_t result=avxpos4_p2s_uncompress_batch8_v8x(actual,input,n);
    REQUIRE(result==(uint64_t)valid);
    uint64_t old_result=blst_p2s_uncompress_batch8_v8x(old,input,n);
    REQUIRE(old_result==(uint64_t)valid);
    if (valid) {
        REQUIRE(!memcmp(actual,expected,n*sizeof(*actual)));
        REQUIRE(!memcmp(actual,old,n*sizeof(*actual)));
    } else REQUIRE(!memcmp(actual,before,sizeof(actual)));
    REQUIRE(!memcmp(actual+n,before+n,(9-n)*sizeof(*actual)));++batches;
}

static void encode_integer(uint8_t out[48],const uint64_t in[6])
{
    for (unsigned i=0;i<48;++i) out[47-i]=(uint8_t)(in[i/8]>>(8*(i%8)));
}

static void test_encodings(void)
{
    uint8_t good[8][96],work[8][96];blst_p2_affine affine[8];
    for (unsigned round=0;round<32;++round) {
        for (unsigned lane=0;lane<8;++lane) {
            p8_oracle p;p8_seed(&p,2,UINT64_C(1337)+round*79+lane,round&1);
            blst_p2_to_affine(&affine[lane],&p.p2);
            if (!blst_p2_affine_in_g2(&affine[lane])) ++full_curve;
            blst_p2_affine_compress(good[lane],&affine[lane]);
            if ((round+lane)%7==0) { memset(good[lane],0,96);good[lane][0]=0xc0; }
        }
        for (size_t n=1;n<=8;++n) check_batch(&good[0][0],n);
        for (unsigned lane=0;lane<8;++lane) if (!(good[lane][0]&0x40)) {
            memcpy(work,good,sizeof(work));work[lane][0]^=0x20;check_batch(&work[0][0],8);
        }
    }
    REQUIRE(full_curve>0);
    for (unsigned lane=0;lane<8;++lane) {
        blst_p2_affine_compress(good[lane],&affine[lane]);
        for (unsigned flags=0;flags<8;++flags) {
            memcpy(work,good,sizeof(work));work[lane][0]=(work[lane][0]&0x1f)|(uint8_t)(flags<<5);
            check_batch(&work[0][0],8);
        }
        for (unsigned component=0;component<2;++component) for (unsigned which=0;which<5;++which) {
            uint64_t words[6];memcpy(words,modulus,sizeof(words));
            if (which==1) ++words[0];
            if (which==2) --words[0];
            if (which==3) memset(words,0,sizeof(words));
            if (which==4) for (unsigned j=0;j<6;++j) words[j]=UINT64_MAX;
            memcpy(work,good,sizeof(work));encode_integer(work[lane]+48*component,words);
            work[lane][0]=(work[lane][0]&0x1f)|0x80;check_batch(&work[0][0],8);
        }
        for (unsigned variant=0;variant<5;++variant) {
            memcpy(work,good,sizeof(work));memset(work[lane],0,96);work[lane][0]=0xc0;
            if (variant==1) work[lane][0]=0xe0;
            if (variant==2) work[lane][0]=0x40;
            if (variant==3) work[lane][1]=1;
            if (variant==4) work[lane][95]=1;
            check_batch(&work[0][0],8);
        }
    }
    memset(work,0,sizeof(work));for (unsigned lane=0;lane<8;++lane) work[lane][0]=0xc0;
    for (size_t n=1;n<=8;++n) check_batch(&work[0][0],n);
    for (unsigned round=0;round<128;++round) {
        for (unsigned lane=0;lane<8;++lane) {
            for (unsigned i=0;i<96;++i) work[lane][i]=(uint8_t)random64();
            work[lane][0]=(work[lane][0]&0x0f)|0x80;work[lane][48]&=0x0f;
            if (round&1) work[lane][0]|=0x20;
            check_batch(work[lane],1);
        }
        check_batch(&work[0][0],8);
    }
    blst_p2_affine out[8],before[8];memset(out,0x69,sizeof(out));memcpy(before,out,sizeof(out));
    REQUIRE(!avxpos4_p2s_uncompress_batch8_v8x(NULL,&good[0][0],8));
    REQUIRE(!avxpos4_p2s_uncompress_batch8_v8x(out,NULL,8));
    REQUIRE(!avxpos4_p2s_uncompress_batch8_v8x(out,&good[0][0],0));
    REQUIRE(!avxpos4_p2s_uncompress_batch8_v8x(out,&good[0][0],9));
    REQUIRE(!memcmp(out,before,sizeof(out)));

    /* Guard pages check exact-length reads/writes for every supported tail. */
    size_t page=(size_t)sysconf(_SC_PAGESIZE);
    uint8_t *im=mmap(NULL,page*2,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    uint8_t *om=mmap(NULL,page*2,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    REQUIRE(im!=MAP_FAILED && om!=MAP_FAILED);
    REQUIRE(!mprotect(im+page,page,PROT_NONE) && !mprotect(om+page,page,PROT_NONE));
    for (size_t n=1;n<=8;++n) {
        uint8_t *input=im+page-96*n;blst_p2_affine *output=(blst_p2_affine *)(void *)(om+page-sizeof(*output)*n);
        memcpy(input,good,96*n);REQUIRE(avxpos4_p2s_uncompress_batch8_v8x(output,input,n));
        for (size_t i=0;i<n;++i) { blst_p2_affine ref;REQUIRE(blst_p2_uncompress(&ref,input+96*i)==BLST_SUCCESS);REQUIRE(!memcmp(&ref,output+i,sizeof(ref))); }
    }
    REQUIRE(!munmap(im,page*2) && !munmap(om,page*2));
    uint8_t unaligned[8*96+1];memcpy(unaligned+1,good,sizeof(good));check_batch(unaligned+1,8);
}

int main(void)
{
    if (!avxpos4_cpu_supports_ifma()) return 77;
    test_fields();test_encodings();
    printf("PASS R52 sqrt: %lu GMP/BLST lane checks incl aliases, zero/p, real/imaginary and nonsquares\n",field_checks);
    printf("PASS G2 decompression: %lu batches, %lu scalar BLST encoding checks, %lu non-subgroup curve fixtures; R48 comparison, flags/range/sign/infinity/n=1..8/guard pages\n",batches,encoding_checks,full_curve);
    return 0;
}
