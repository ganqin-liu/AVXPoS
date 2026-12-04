#include "avxpos4_point8.h"
#include <gmp.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static mpz_t prime, twice, inv;
static uint64_t checks;
static void decode(mpz_t x, const uint64_t *a, unsigned radix, unsigned c, unsigned lane)
{
    mpz_set_ui(x,0);
    for (int j=7;j>=0;--j) {
        uint64_t d=a[c*64+(unsigned)j*8+lane];
        if (d >> radix) { fprintf(stderr,"FAIL non-normalized digit\n"); exit(1); }
        mpz_mul_2exp(x,x,radix); mpz_add_ui(x,x,d);
    }
}
static void encode(uint64_t *a, const mpz_t x, unsigned radix, unsigned c, unsigned lane)
{
    mpz_t t; mpz_init_set(t,x);
    for (unsigned j=0;j<8;++j) {
        a[c*64+j*8+lane]=mpz_get_ui(t)&((UINT64_C(1)<<radix)-1);
        mpz_fdiv_q_2exp(t,t,radix);
    }
    if (mpz_sgn(t)) abort();
    mpz_clear(t);
}
static void expected(mpz_t re,mpz_t im,uint64_t a[4][128],unsigned w,unsigned n,unsigned lane,int sop)
{
    mpz_t v[4][2],t;
    mpz_init(t);
    for (unsigned j=0;j<4;++j) for (unsigned c=0;c<2;++c) {
        mpz_init(v[j][c]);
        if (c<n) decode(v[j][c],a[j],w,c,lane);
    }
    mpz_set_ui(re,0);mpz_set_ui(im,0);
    for (unsigned j=0;j<(sop?4u:2u);j+=2) {
        mpz_mul(t,v[j][0],v[j+1][0]);mpz_add(re,re,t);
        if (n==2) {
            mpz_mul(t,v[j][1],v[j+1][1]);mpz_sub(re,re,t);
            mpz_mul(t,v[j][0],v[j+1][1]);mpz_add(im,im,t);
            mpz_mul(t,v[j][1],v[j+1][0]);mpz_add(im,im,t);
        }
    }
    mpz_mul(re,re,inv);mpz_mod(re,re,prime);
    mpz_mul(im,im,inv);mpz_mod(im,im,prime);
    for (unsigned j=0;j<4;++j) for (unsigned c=0;c<2;++c) mpz_clear(v[j][c]);
    mpz_clear(t);
}
static void check(const char *name,const uint64_t *out,uint64_t a[4][128],unsigned w,unsigned n,unsigned trial,int sop)
{
    mpz_t re,im,x;mpz_inits(re,im,x,NULL);
    for (unsigned lane=0;lane<8;++lane) {
        expected(re,im,a,w,n,lane,sop);
        for (unsigned c=0;c<n;++c) {
            decode(x,out,w,c,lane);
            if (mpz_cmp(x,twice)>=0) { fprintf(stderr,"FAIL range %s\n",name);exit(1); }
            mpz_mod(x,x,prime);
            if (mpz_cmp(x,c?im:re)) {
                fprintf(stderr,"FAIL %s trial=%u lane=%u component=%u\n",name,trial,lane,c);
                gmp_fprintf(stderr,"actual=%Zx expected=%Zx\n",x,c?im:re);exit(1);
            }
            ++checks;
        }
    }
    mpz_clears(re,im,x,NULL);
}
static void test(const char *name,unsigned w,unsigned n,avxpos4_fn mul,avxpos4_sop_fn sop,gmp_randstate_t rng)
{
    uint64_t a[4][128],copy[4][128],guard[130];
    mpz_t v,bound;mpz_inits(v,bound,NULL);
    mpz_set_ui(inv,1);mpz_mul_2exp(inv,inv,8*w);mpz_invert(inv,inv,prime);
    unsigned tiers[]={2,16,256};
    for (unsigned tier=0;tier<3;++tier) for (unsigned trial=0;trial<128;++trial) {
        mpz_mul_ui(bound,prime,tiers[tier]);
        for (unsigned j=0;j<4;++j) for (unsigned c=0;c<n;++c) for (unsigned lane=0;lane<8;++lane) {
            unsigned edge=(trial+j*3+c+lane)%12;
            if (trial>=32) mpz_urandomm(v,rng,bound);
            else switch (edge) {
            case 0: mpz_set_ui(v,0);break;
            case 1: mpz_set_ui(v,1);break;
            case 2: mpz_sub_ui(v,prime,1);break;
            case 3: mpz_set(v,prime);break;
            case 4: mpz_sub_ui(v,bound,1);break;
            case 5: mpz_sub_ui(v,bound,2);break;
            default:
                mpz_set_ui(v,1);mpz_mul_2exp(v,v,(edge-5)*w);mpz_sub_ui(v,v,1);break;
            }
            if (trial==0) mpz_set_ui(v,0);
            if (trial==1) mpz_sub_ui(v,bound,1);
            encode(a[j],v,w,c,lane);
        }
        guard[0]=UINT64_C(0xd00df00dbeefcafe);guard[n*64+1]=guard[0];
        if (sop) sop(guard+1,a[0],a[1],a[2],a[3]); else mul(guard+1,a[0],a[1]);
        if (guard[0]!=UINT64_C(0xd00df00dbeefcafe)||guard[n*64+1]!=guard[0]) abort();
        check(name,guard+1,a,w,n,trial,sop!=NULL);
        if (trial<16) {
            for (unsigned alias=0;alias<(sop?4u:2u);++alias) {
                memcpy(copy,a,sizeof(copy));
                if (sop) sop(copy[alias],copy[0],copy[1],copy[2],copy[3]);
                else mul(copy[alias],copy[0],copy[1]);
                check(name,copy[alias],a,w,n,trial,sop!=NULL);
            }
            for (unsigned j=1;j<4;++j) memcpy(a[j],a[0],n*64*sizeof(uint64_t));
            memcpy(copy,a,sizeof(copy));
            if (sop) sop(copy[0],copy[0],copy[0],copy[0],copy[0]);
            else mul(copy[0],copy[0],copy[0]);
            check(name,copy[0],a,w,n,trial,sop!=NULL);
        }
    }
    /* A genuinely dependent SOP chain stays within its output contract. */
    for (unsigned j=0;j<48;++j) {
        memcpy(copy,a,sizeof(copy));
        if (sop) sop(a[0],a[0],a[1],a[2],a[3]);else mul(a[0],a[0],a[1]);
        check(name,a[0],copy,w,n,j,sop!=NULL);
    }
    mpz_clears(v,bound,NULL);
    printf("PASS %s\n",name);
}
int main(void)
{
    if (!avxpos4_cpu_supports_ifma()) return 77;
    mpz_inits(prime,twice,inv,NULL);
    mpz_set_str(prime,"1a0111ea397fe69a4b1ba7b6434bacd764774b84f38512bf6730d2a0f6b0f6241eabfffeb153ffffb9feffffffffaaab",16);
    mpz_mul_ui(twice,prime,2);
    gmp_randstate_t rng;gmp_randinit_mt(rng);gmp_randseed_ui(rng,0x20261003);
    for (unsigned i=0;i<4;++i) {
        const avxpos4_point8_field *k=&avxpos4_point8_fields[i];
        test(k->name,k->radix,k->components,k->mul,NULL,rng);
    }
    for (size_t i=0;i<avxpos4_sop_kernel_count;++i) {
        const avxpos4_sop_kernel *k=&avxpos4_sop_kernels[i];
        test(k->name,k->radix,k->components,NULL,k->run,rng);
    }
    printf("PASS point8 fields: 4 wide-range M + %zu SOP; %" PRIu64 " GMP component checks\n",avxpos4_sop_kernel_count,checks);
    gmp_randclear(rng);mpz_clears(prime,twice,inv,NULL);return 0;
}
