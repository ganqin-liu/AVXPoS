#define _GNU_SOURCE
#include "avxpos4_point4.h"
#include <gmp.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

static mpz_t prime,twice,inv;static uint64_t checks;
static unsigned instances(const avxpos4_point4_field *k) { return k->words/(8*k->group); }
static unsigned index4(const avxpos4_point4_field *k,unsigned c,unsigned lane,unsigned limb)
{
    if (k->layout==AVXPOS4_P4_PACKED) return limb*8+lane*2+c;
    unsigned n=instances(k);return c*n*8+limb*n+lane;
}
static void decode(mpz_t x,const uint64_t *a,const avxpos4_point4_field *k,unsigned c,unsigned lane)
{
    mpz_set_ui(x,0);
    for (int j=7;j>=0;--j) {
        uint64_t d=a[index4(k,c,lane,(unsigned)j)];
        if (d>>52) { fprintf(stderr,"FAIL digit %s\n",k->name);exit(1); }
        mpz_mul_2exp(x,x,52);mpz_add_ui(x,x,d);
    }
}
static void encode(uint64_t *a,const mpz_t x,const avxpos4_point4_field *k,unsigned c,unsigned lane)
{
    mpz_t t;mpz_init_set(t,x);
    for (unsigned j=0;j<8;++j) {
        a[index4(k,c,lane,j)]=mpz_get_ui(t)&((UINT64_C(1)<<52)-1);mpz_fdiv_q_2exp(t,t,52);
    }
    if (mpz_sgn(t)) abort();
    mpz_clear(t);
}
static void expected(mpz_t re,mpz_t im,uint64_t a[4][64],const avxpos4_point4_field *k,unsigned lane,unsigned op)
{
    mpz_t v[4][2],t;mpz_init(t);
    for (unsigned j=0;j<4;++j) for (unsigned c=0;c<2;++c) {
        mpz_init(v[j][c]);if (c<k->group) decode(v[j][c],a[j],k,c,lane);
    }
    if (op==1) for (unsigned c=0;c<k->group;++c) mpz_set(v[1][c],v[0][c]);
    mpz_set_ui(re,0);mpz_set_ui(im,0);
    for (unsigned j=0;j<(op==2?4u:2u);j+=2) {
        mpz_mul(t,v[j][0],v[j+1][0]);mpz_add(re,re,t);
        if (k->group==2) {
            mpz_mul(t,v[j][1],v[j+1][1]);mpz_sub(re,re,t);
            mpz_mul(t,v[j][0],v[j+1][1]);mpz_add(im,im,t);
            mpz_mul(t,v[j][1],v[j+1][0]);mpz_add(im,im,t);
        }
    }
    mpz_mul(re,re,inv);mpz_mod(re,re,prime);mpz_mul(im,im,inv);mpz_mod(im,im,prime);
    for (unsigned j=0;j<4;++j) for (unsigned c=0;c<2;++c) mpz_clear(v[j][c]);
    mpz_clear(t);
}
static void check(const avxpos4_point4_field *k,const uint64_t *out,uint64_t a[4][64],unsigned trial,unsigned op)
{
    mpz_t re,im,x;mpz_inits(re,im,x,NULL);
    for (unsigned lane=0;lane<instances(k);++lane) {
        expected(re,im,a,k,lane,op);
        for (unsigned c=0;c<k->group;++c) {
            decode(x,out,k,c,lane);
            if (mpz_cmp(x,twice)>=0) { fprintf(stderr,"FAIL range %s op=%u trial=%u\n",k->name,op,trial);exit(1); }
            mpz_mod(x,x,prime);
            if (mpz_cmp(x,c?im:re)) {
                fprintf(stderr,"FAIL %s op=%u trial=%u lane=%u component=%u\n",k->name,op,trial,lane,c);
                gmp_fprintf(stderr,"actual=%Zx expected=%Zx\n",x,c?im:re);exit(1);
            }
            ++checks;
        }
    }
    mpz_clears(re,im,x,NULL);
}
static void run(const avxpos4_point4_field *k,uint64_t *out,uint64_t a[4][64],unsigned op)
{
    if (op==2) k->sop(out,a[0],a[1],a[2],a[3]);
    else if (op==1) k->sqr(out,a[0],a[0]);else k->mul(out,a[0],a[1]);
}
static void test(const avxpos4_point4_field *k,gmp_randstate_t rng,unsigned op)
{
    uint64_t a[4][64],copy[4][64],guard[66];mpz_t v,bound;mpz_inits(v,bound,NULL);
    unsigned tiers[]={2,16,256};
    for (unsigned tier=0;tier<(op==1?2u:3u);++tier) for (unsigned trial=0;trial<128;++trial) {
        mpz_mul_ui(bound,prime,tiers[tier]);
        for (unsigned j=0;j<4;++j) for (unsigned c=0;c<k->group;++c) for (unsigned lane=0;lane<instances(k);++lane) {
            unsigned edge=(trial+j*3+c+lane)%12;
            if (trial>=32) mpz_urandomm(v,rng,bound);
            else switch(edge) {
            case 0:mpz_set_ui(v,0);break;
            case 1:mpz_set_ui(v,1);break;
            case 2:mpz_sub_ui(v,prime,1);break;
            case 3:mpz_set(v,prime);break;
            case 4:mpz_sub_ui(v,bound,1);break;
            case 5:mpz_sub_ui(v,bound,2);break;
            default:mpz_set_ui(v,1);mpz_mul_2exp(v,v,(edge-5)*52);mpz_sub_ui(v,v,1);break;
            }
            if (trial==0) mpz_set_ui(v,0);
            if (trial==1) mpz_sub_ui(v,bound,1);
            encode(a[j],v,k,c,lane);
        }
        guard[0]=guard[k->words+1]=UINT64_C(0xabcd0123fedc4567);
        run(k,guard+1,a,op);check(k,guard+1,a,trial,op);
        if (guard[0]!=UINT64_C(0xabcd0123fedc4567)||guard[k->words+1]!=guard[0]) abort();
        if (trial<16) {
            for (unsigned alias=0;alias<(op==2?4u:op==1?1u:2u);++alias) {
                memcpy(copy,a,sizeof(copy));run(k,copy[alias],copy,op);check(k,copy[alias],a,trial,op);
            }
            for (unsigned j=1;j<4;++j) memcpy(a[j],a[0],k->words*sizeof(uint64_t));
            memcpy(copy,a,sizeof(copy));
            if (op==2) k->sop(copy[0],copy[0],copy[0],copy[0],copy[0]);
            else if (op==1) k->sqr(copy[0],copy[0],copy[0]);else k->mul(copy[0],copy[0],copy[0]);
            check(k,copy[0],a,trial,op);
        }
    }
    for (unsigned step=0;step<48;++step) {
        memcpy(copy,a,sizeof(copy));run(k,a[0],a,op);check(k,a[0],copy,step,op);
    }
    mpz_clears(v,bound,NULL);printf("PASS field %s %s\n",k->name,op==0?"mul":op==1?"sqr":"sop");
}
static void boundary(gmp_randstate_t rng)
{
    uint64_t in[4][6],out[4][6],native[32];mpz_t x,y,scale;mpz_inits(x,y,scale,NULL);
    mpz_set_ui(scale,1);mpz_mul_2exp(scale,scale,32); /* R416 / R384. */
    for (unsigned trial=0;trial<128;++trial) {
        for (unsigned lane=0;lane<4;++lane) {
            mpz_urandomm(x,rng,prime);if (!trial) mpz_sub_ui(x,prime,lane+1);
            if (trial==1) mpz_set_ui(x,lane);
            memset(in[lane],0,sizeof(in[lane]));size_t n=0;mpz_export(in[lane],&n,-1,8,0,0,x);
        }
        avxpos4_fp4_from_mont384(native,in);avxpos4_fp4_to_mont384(out,native);
        if (memcmp(in,out,sizeof(in))) abort();
        const avxpos4_point4_field *k=avxpos4_point4_fields;
        for (unsigned lane=0;lane<4;++lane) {
            mpz_import(x,6,-1,8,0,0,in[lane]);mpz_mul(x,x,scale);mpz_mod(x,x,prime);
            decode(y,native,k,0,lane);if (mpz_cmp(y,twice)>=0) abort();mpz_mod(y,y,prime);
            if (mpz_cmp(x,y)) abort();
            ++checks;
        }
    }
    size_t pg=(size_t)sysconf(_SC_PAGESIZE);
    void *a=mmap(NULL,2*pg,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    void *b=mmap(NULL,2*pg,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    if (a==MAP_FAILED||b==MAP_FAILED||mprotect((char *)a+pg,pg,PROT_NONE)||mprotect((char *)b+pg,pg,PROT_NONE)) abort();
    uint64_t (*ma)[6]=(uint64_t (*)[6])((char *)a+pg-sizeof(in));uint64_t *nb=(uint64_t *)((char *)b+pg-sizeof(native));
    memcpy(ma,in,sizeof(in));avxpos4_fp4_from_mont384(nb,ma);avxpos4_fp4_to_mont384(ma,nb);
    if (memcmp(ma,in,sizeof(in))) abort();
    ++checks;
    munmap(a,2*pg);munmap(b,2*pg);mpz_clears(x,y,scale,NULL);
}
extern void avxpos4_p4_fused_comba_mul8(uint64_t *,const uint64_t *,const uint64_t *);
extern void avxpos4_p4_fused_os_mul8(uint64_t *,const uint64_t *,const uint64_t *);
int main(void)
{
    if (!avxpos4_cpu_supports_ifma()) return 77;
    mpz_inits(prime,twice,inv,NULL);
    mpz_set_str(prime,"1a0111ea397fe69a4b1ba7b6434bacd764774b84f38512bf6730d2a0f6b0f6241eabfffeb153ffffb9feffffffffaaab",16);
    mpz_mul_ui(twice,prime,2);mpz_set_ui(inv,1);mpz_mul_2exp(inv,inv,416);mpz_invert(inv,inv,prime);
    gmp_randstate_t rng;gmp_randinit_mt(rng);gmp_randseed_ui(rng,0x20261004);
    for (size_t i=0;i<avxpos4_point4_field_count;++i) for (unsigned op=0;op<3;++op) test(avxpos4_point4_fields+i,rng,op);
    const avxpos4_point4_field extra[]={
        {"fused_comba_mul8",1,AVXPOS4_P4_FUSED,64,avxpos4_p4_fused_comba_mul8,NULL,NULL},
        {"fused_os_mul8",1,AVXPOS4_P4_FUSED,64,avxpos4_p4_fused_os_mul8,NULL,NULL}};
    for (unsigned i=0;i<2;++i) test(extra+i,rng,0);
    boundary(rng);
    printf("PASS point4 fields: %zu profiles + 2 paired-product multipliers; %" PRIu64 " GMP component/boundary checks\n",avxpos4_point4_field_count,checks);
    gmp_randclear(rng);mpz_clears(prime,twice,inv,NULL);return 0;
}
