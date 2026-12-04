#define _GNU_SOURCE
#include "../src/pairing_r52_internal.h"
#include "../src/pairing_r52_layout_field.h"
#include <gmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#define REQUIRE(x) do { if (!(x)) { fprintf(stderr,"FAIL %s:%d: %s (case %u, check %u)\n",__FILE__,__LINE__,#x,case_id,checks);exit(1); } } while (0)
static unsigned checks,case_id;
static uint64_t rng=UINT64_C(0xd3e4a9b70185529c);
static mpz_t prime,twop,rinv;
static uint64_t random64(void) { rng^=rng<<13;rng^=rng>>7;rng^=rng<<17;return rng; }

/* Independent GMP polynomial oracle: Fp2[w]/(w^6-(1+u)), u^2=-1.
 * It uses schoolbook products, not the production Fp6/Fp12 formulas. */
typedef struct { mpz_t c[6][2]; } poly;
static void init(poly *a) { for (unsigned i=0;i<6;++i) for (unsigned j=0;j<2;++j) mpz_init(a->c[i][j]); }
static void clear(poly *a) { for (unsigned i=0;i<6;++i) for (unsigned j=0;j<2;++j) mpz_clear(a->c[i][j]); }
static void copy(poly *o,const poly *a) { for (unsigned i=0;i<6;++i) for (unsigned j=0;j<2;++j) mpz_set(o->c[i][j],a->c[i][j]); }
static void load(poly *o,const blst_fp12 *a)
{
    for (unsigned h=0;h<2;++h) for (unsigned j=0;j<3;++j) for (unsigned c=0;c<2;++c) {
        uint64_t words[6];blst_uint64_from_fp(words,&a->fp6[h].fp2[j].fp[c]);
        mpz_import(o->c[2*j+h][c],6,-1,8,0,0,words);
    }
}
static void store(blst_fp12 *o,const poly *a)
{
    for (unsigned h=0;h<2;++h) for (unsigned j=0;j<3;++j) for (unsigned c=0;c<2;++c) {
        uint64_t words[6]={0};size_t count;
        mpz_export(words,&count,-1,8,0,0,a->c[2*j+h][c]);REQUIRE(count<=6);
        blst_fp_from_uint64(&o->fp6[h].fp2[j].fp[c],words);
    }
}
static void multiply(poly *o,const poly *a,const poly *b)
{
    poly out;init(&out);mpz_t re,im,scratch;mpz_inits(re,im,scratch,NULL);
    for (unsigned i=0;i<6;++i) for (unsigned j=0;j<6;++j) {
        mpz_mul(re,a->c[i][0],b->c[j][0]);mpz_submul(re,a->c[i][1],b->c[j][1]);
        mpz_mul(im,a->c[i][0],b->c[j][1]);mpz_addmul(im,a->c[i][1],b->c[j][0]);
        if (i+j>=6) { mpz_sub(scratch,re,im);mpz_add(im,re,im);mpz_set(re,scratch); }
        mpz_add(out.c[(i+j)%6][0],out.c[(i+j)%6][0],re);
        mpz_add(out.c[(i+j)%6][1],out.c[(i+j)%6][1],im);
    }
    for (unsigned i=0;i<6;++i) for (unsigned j=0;j<2;++j) mpz_mod(out.c[i][j],out.c[i][j],prime);
    copy(o,&out);clear(&out);mpz_clears(re,im,scratch,NULL);
}
static void power(poly *o,const poly *a,const mpz_t exponent)
{
    poly acc,base;init(&acc);init(&base);copy(&base,a);mpz_set_ui(acc.c[0][0],1);
    size_t bits=mpz_sizeinbase(exponent,2);
    for (size_t i=0;i<bits;++i) {
        if (mpz_tstbit(exponent,i)) multiply(&acc,&acc,&base);
        if (i+1<bits) multiply(&base,&base,&base);
    }
    copy(o,&acc);clear(&acc);clear(&base);
}
static void bounds2(const r52_fp2 *a)
{
    mpz_t x;mpz_init(x);
    for (unsigned c=0;c<2;++c) {
        mpz_set_ui(x,0);
        for (unsigned i=8;i--;) {
            REQUIRE(a->v[2*i+c]<(UINT64_C(1)<<52));mpz_mul_2exp(x,x,52);mpz_add_ui(x,x,a->v[2*i+c]);
        }
        REQUIRE(mpz_cmp(x,twop)<0);
    }
    mpz_clear(x);
}
static void same(const r52_fp12 *a,const blst_fp12 *b)
{
    for (unsigned h=0;h<2;++h) for (unsigned j=0;j<3;++j) bounds2(&a->c[h].c[j]);
    blst_fp12 got;r52_fp12_export(&got,a);
    mpz_t x;mpz_init(x);
    for (unsigned h=0;h<2;++h) for (unsigned j=0;j<3;++j) for (unsigned c=0;c<2;++c) {
        mpz_import(x,6,-1,8,0,0,got.fp6[h].fp2[j].fp[c].l);REQUIRE(mpz_cmp(x,prime)<0);
    }
    mpz_clear(x);REQUIRE(blst_fp12_is_equal(&got,b));++checks;
}
static void same2(const r52_fp2 *a,const blst_fp2 *b)
{
    bounds2(a);blst_fp2 got;r52_fp2_export(&got,a);REQUIRE(!memcmp(&got,b,sizeof(got)));++checks;
}
static void same6(const r52_fp6 *a,const blst_fp6 *b)
{ for (unsigned j=0;j<3;++j) same2(&a->c[j],&b->fp2[j]); }
static void make_input(r52_fp12 *o,blst_fp12 *external,unsigned pattern)
{
    mpz_t raw,tmp;mpz_inits(raw,tmp,NULL);
    for (unsigned h=0;h<2;++h) for (unsigned j=0;j<3;++j) for (unsigned c=0;c<2;++c) {
        uint64_t words[6];for (unsigned i=0;i<6;++i) words[i]=random64();
        mpz_import(raw,6,-1,8,0,0,words);mpz_mod(raw,raw,twop);
        if (pattern==0) mpz_set_ui(raw,0);
        if (pattern==1) mpz_set(raw,prime); /* lazy zero */
        if (pattern==2) mpz_sub_ui(raw,twop,1);
        if (pattern==3) mpz_sub_ui(raw,prime,1);
        if (pattern==4) { mpz_set(raw,(h+j+c)%2?prime:twop);mpz_sub_ui(raw,raw,1); }
        mpz_set(tmp,raw);
        for (unsigned i=0;i<8;++i) { o->c[h].c[j].v[2*i+c]=mpz_get_ui(tmp)&((UINT64_C(1)<<52)-1);mpz_fdiv_q_2exp(tmp,tmp,52); }
        mpz_mul(tmp,raw,rinv);mpz_mod(tmp,tmp,prime);
        memset(words,0,sizeof(words));size_t count;mpz_export(words,&count,-1,8,0,0,tmp);
        blst_fp_from_uint64(&external->fp6[h].fp2[j].fp[c],words);
    }
    mpz_clears(raw,tmp,NULL);
}
/* Pinned original split-lane adapters (test reference only). */
typedef __m512i fp2_2x2x2w[4];
#define VWORDS 4
#include "pairing_r52_split_reference.h"
#undef VWORDS
static void ref_split_pack(fp2_2x2x2w o,const r52_fp2 *a,const r52_fp2 *b)
{
    for(unsigned j=0;j<4;++j) for(unsigned h=0;h<2;++h) for(unsigned c=0;c<2;++c) {
        U(o)[8*j+2*c+h]=a->v[2*(j+4*h)+c];U(o)[8*j+4+2*c+h]=b->v[2*(j+4*h)+c];
    }
}
static void ref_split_get(r52_fp2 *o,const fp2_2x2x2w a,unsigned slot)
{
    for(unsigned j=0;j<4;++j) for(unsigned h=0;h<2;++h) for(unsigned c=0;c<2;++c)
        o->v[2*(j+4*h)+c]=C(a)[8*j+4*slot+2*c+h];
}
static void y_test_pack(fp2_2x2x1w o,const r52_fp2 *a,const r52_fp2 *b)
{
    for(unsigned j=0;j<8;++j) for(unsigned c=0;c<2;++c) { U(o)[4*j+c]=a->v[2*j+c];U(o)[4*j+2+c]=b->v[2*j+c]; }
}
static void y_test_get(r52_fp2 *o,const fp2_2x2x1w a,unsigned slot)
{ for(unsigned j=0;j<8;++j) for(unsigned c=0;c<2;++c) o->v[2*j+c]=C(a)[4*j+2*slot+c]; }
static void random_fp2(r52_fp2 *o)
{ r52_fp12 a;blst_fp12 e;make_input(&a,&e,5);*o=a.c[random64()%2].c[random64()%3]; }
static void y_field_contracts(void)
{
    mpz_t x[4],y[4],tmp,want,got;mpz_inits(tmp,want,got,NULL);
    for(unsigned k=0;k<4;++k) { mpz_init(x[k]);mpz_init(y[k]); }
    /* All add/sub lane masks, including the graph's as/sa/xi masks. */
    for(case_id=0;case_id<512;++case_id) {
        fp2_2x2x1w a,b,out,alias;
        for(unsigned side=0;side<2;++side) for(unsigned k=0;k<4;++k) {
            mpz_ptr z=side?y[k]:x[k];uint64_t words[6];
            for(unsigned j=0;j<6;++j) words[j]=random64();
            mpz_import(z,6,-1,8,0,0,words);mpz_mod(z,z,twop);
            unsigned pattern=(case_id+3*k+side)%16;
            if(pattern<5) {
                if(pattern==0) mpz_set_ui(z,0);
                if(pattern==1) mpz_set_ui(z,1);
                if(pattern==2) mpz_sub_ui(z,prime,1);
                if(pattern==3) mpz_set(z,prime);
                if(pattern==4) mpz_sub_ui(z,twop,1);
            }
            if(pattern==5 || pattern==6) {
                mpz_set_ui(z,1);mpz_mul_2exp(z,z,208);
                if(pattern==5) mpz_sub_ui(z,z,1);
            }
            mpz_set(tmp,z);
            for(unsigned j=0;j<8;++j) {
                U(side?b:a)[4*j+k]=mpz_get_ui(tmp)&((UINT64_C(1)<<52)-1);
                mpz_fdiv_q_2exp(tmp,tmp,52);
            }
        }
        for(unsigned mask=0;mask<16;++mask) {
            y_linear(out,a,b,mask);
            memcpy(alias,a,sizeof(alias));y_linear(alias,alias,b,mask);REQUIRE(!memcmp(out,alias,sizeof(out)));
            memcpy(alias,b,sizeof(alias));y_linear(alias,a,alias,mask);REQUIRE(!memcmp(out,alias,sizeof(out)));
            for(unsigned k=0;k<4;++k) {
                if(mask&(1u<<k)) mpz_add(want,x[k],y[k]);else mpz_sub(want,x[k],y[k]);
                mpz_mod(want,want,twop);mpz_set_ui(got,0);
                for(unsigned j=8;j--;) {
                    uint64_t digit=C(out)[4*j+k];REQUIRE(digit<(UINT64_C(1)<<52));
                    mpz_mul_2exp(got,got,52);mpz_add_ui(got,got,digit);
                }
                REQUIRE(mpz_cmp(got,want)==0);++checks;
            }
        }
    }
    for(unsigned k=0;k<4;++k) { mpz_clear(x[k]);mpz_clear(y[k]); }
    mpz_clears(tmp,want,got,NULL);
    /* Sparse Fp4 cross-products consume only the original upper Fp2 slots.
     * Poison unused inputs, including non-normalized digits; outputs in
     * unused slots must be zero. Compare useful outputs against BLST. The
     * Y two-Fp2 multiply/square/xi/conversions are checked here too. */
    for(case_id=0;case_id<64;++case_id) {
        r52_fp12 a,b;blst_fp12 ea,eb;make_input(&a,&ea,case_id<5?case_id:5);make_input(&b,&eb,5);
        fp2_4x2x1w da,db,dout;fp2_2x2x1w sa,sb,sout;
        memset(da,0xff,sizeof(da));memset(db,0xa5,sizeof(db));
        memset(sa,0xff,sizeof(sa));memset(sb,0xa5,sizeof(sb));
        for(unsigned k=0;k<2;++k) for(unsigned j=0;j<8;++j) for(unsigned c=0;c<2;++c) {
            U(da)[8*j+4*k+2+c]=a.c[0].c[k].v[2*j+c];
            U(db)[8*j+4*k+2+c]=b.c[0].c[k].v[2*j+c];
            if(!k) {
                U(sa)[4*j+2+c]=a.c[0].c[0].v[2*j+c];
                U(sb)[4*j+2+c]=b.c[0].c[0].v[2*j+c];
            }
        }
        mul_fp2x2_2x4x1w(dout,da,db);mul_fp2x2_1x4x1w(sout,sa,sb);
        for(unsigned k=0;k<2;++k) {
            blst_fp2 want2;r52_fp2 got2;blst_fp2_mul(&want2,&ea.fp6[0].fp2[k],&eb.fp6[0].fp2[k]);
            for(unsigned j=0;j<8;++j) for(unsigned c=0;c<2;++c) {
                got2.v[2*j+c]=C(dout)[8*j+4*k+2+c];REQUIRE(C(dout)[8*j+4*k+c]==0);
            }
            same2(&got2,&want2);
            if(!k) {
                for(unsigned j=0;j<8;++j) for(unsigned c=0;c<2;++c) {
                    got2.v[2*j+c]=C(sout)[4*j+2+c];REQUIRE(C(sout)[4*j+c]==0);
                }
                same2(&got2,&want2);
            }
        }
        fp2_2x2x1w ya,yb,yo,yalias;
        y_test_pack(ya,&a.c[0].c[0],&a.c[1].c[2]);y_test_pack(yb,&b.c[0].c[0],&b.c[1].c[2]);
        const blst_fp2 *xa[2]={&ea.fp6[0].fp2[0],&ea.fp6[1].fp2[2]},*xb[2]={&eb.fp6[0].fp2[0],&eb.fp6[1].fp2[2]};
        blst_fp2 xi={{*blst_fp12_one()->fp6[0].fp2[0].fp,*blst_fp12_one()->fp6[0].fp2[0].fp}},w2;r52_fp2 g2;
        mul_fp2_2x2x1w(yo,ya,yb);memcpy(yalias,ya,sizeof(ya));mul_fp2_2x2x1w(yalias,yalias,yb);
        REQUIRE(!memcmp(yo,yalias,sizeof(yo)));
        for(unsigned k=0;k<2;++k) { blst_fp2_mul(&w2,xa[k],xb[k]);y_test_get(&g2,yo,k);same2(&g2,&w2); }
        sqr_fp2_2x2x1w(yo,ya);
        for(unsigned k=0;k<2;++k) { blst_fp2_sqr(&w2,xa[k]);y_test_get(&g2,yo,k);same2(&g2,&w2); }
        mul_by_u_plus_1_fp2x2_2x2x1w(yo,ya);
        for(unsigned k=0;k<2;++k) { blst_fp2_mul(&w2,xa[k],&xi);y_test_get(&g2,yo,k);same2(&g2,&w2); }
        /* conv_dtoy reads one copy of duplicated D components. */
        fp2_4x2x1w dup;
        for(unsigned j=0;j<8;++j) for(unsigned c=0;c<2;++c) for(unsigned d=0;d<2;++d) {
            U(dup)[8*j+2*c+d]=a.c[0].c[0].v[2*j+c];U(dup)[8*j+4+2*c+d]=a.c[1].c[2].v[2*j+c];
        }
        conv_dtoy(yo,dup);REQUIRE(!memcmp(yo,ya,sizeof(yo)));++checks;
    }
}
/* Single-pass mixed add/sub (R48 assa/asx4 structure) on eight lanes, all
 * 256 lane masks, against GMP; plus the shared 2p constant. */
static void d_field_contracts(void)
{
    REQUIRE(!memcmp(r52_lin_2p,f4_2p,sizeof(r52_lin_2p)));
    mpz_t x[8],y[8],tmp,want,got;mpz_inits(tmp,want,got,NULL);
    for(unsigned k=0;k<8;++k) { mpz_init(x[k]);mpz_init(y[k]); }
    for(case_id=0;case_id<96;++case_id) {
        fp2_4x2x1w a,b,out,alias;
        for(unsigned side=0;side<2;++side) for(unsigned k=0;k<8;++k) {
            mpz_ptr z=side?y[k]:x[k];uint64_t words[6];
            for(unsigned j=0;j<6;++j) words[j]=random64();
            mpz_import(z,6,-1,8,0,0,words);mpz_mod(z,z,twop);
            unsigned pattern=(case_id+5*k+side)%14;
            if(pattern==0) mpz_set_ui(z,0);
            if(pattern==1) mpz_set_ui(z,1);
            if(pattern==2) mpz_sub_ui(z,prime,1);
            if(pattern==3) mpz_set(z,prime);
            if(pattern==4) mpz_sub_ui(z,twop,1);
            if(pattern==5) { mpz_set_ui(z,1);mpz_mul_2exp(z,z,208);mpz_sub_ui(z,z,1); }
            mpz_set(tmp,z);
            for(unsigned j=0;j<8;++j) { U(side?b:a)[8*j+k]=mpz_get_ui(tmp)&((UINT64_C(1)<<52)-1);mpz_fdiv_q_2exp(tmp,tmp,52); }
        }
        for(unsigned mask=0;mask<256;++mask) {
            d_linear(out,a,b,mask);
            if(!(mask&15)) {
                memcpy(alias,a,sizeof(alias));d_linear(alias,alias,b,mask);REQUIRE(!memcmp(out,alias,sizeof(out)));
                memcpy(alias,b,sizeof(alias));d_linear(alias,a,alias,mask);REQUIRE(!memcmp(out,alias,sizeof(out)));
            }
            for(unsigned k=0;k<8;++k) {
                if(mask&(1u<<k)) mpz_add(want,x[k],y[k]);else mpz_sub(want,x[k],y[k]);
                mpz_mod(want,want,twop);mpz_set_ui(got,0);
                for(unsigned j=8;j--;) {
                    uint64_t digit=C(out)[8*j+k];REQUIRE(digit<(UINT64_C(1)<<52));
                    mpz_mul_2exp(got,got,52);mpz_add_ui(got,got,digit);
                }
                REQUIRE(mpz_cmp(got,want)==0);++checks;
            }
        }
    }
    for(unsigned k=0;k<8;++k) { mpz_clear(x[k]);mpz_clear(y[k]); }
    mpz_clears(tmp,want,got,NULL);
}
/* The Y adapters must reproduce the pinned split adapters bitwise in every D
 * output lane, from the same Fp2 coefficients; line r1 is compared per Fp2. */
static void y_adapter_differential(void)
{
    for(case_id=0;case_id<256;++case_id) {
        fp2_4x2x1w r0,want0,want1,got0,got1;r52_fp2 a00,a12;fp2_2x2x2w rs;fp2_2x2x1w ry;
        for(unsigned j=0;j<8;++j) for(unsigned k=0;k<4;++k) {
            r52_fp2 v;random_fp2(&v);U(r0)[8*j+2*k]=v.v[2*j];U(r0)[8*j+2*k+1]=v.v[2*j+1];
        }
        random_fp2(&a00);random_fp2(&a12);
        ref_split_pack(rs,&a00,&a12);y_test_pack(ry,&a00,&a12);
        s_ref_sparse_acc_to_sqr_inputs_local(want0,want1,r0,rs);
        sparse_acc_to_sqr_inputs_local(got0,got1,r0,ry);
        REQUIRE(!memcmp(want0,got0,sizeof(got0))&&!memcmp(want1,got1,sizeof(got1)));++checks;
        s_ref_sparse_acc_to_mul_inputs_local(want0,want1,r0,rs);
        sparse_acc_to_mul_inputs_local(got0,got1,r0,ry);
        REQUIRE(!memcmp(want0,got0,sizeof(got0))&&!memcmp(want1,got1,sizeof(got1)));++checks;
        linefp6_2x_packed_local line;fp2_4x2x1w w0[2],g0[2];fp2_2x2x2w ws[2];fp2_2x2x1w gy[2];
        for(unsigned j=0;j<8;++j) for(unsigned k=0;k<8;++k) {
            ((uint64_t *)&line.l0[j])[k]=random64()&((UINT64_C(1)<<52)-1);
            ((uint64_t *)&line.l1[j])[k]=random64()&((UINT64_C(1)<<52)-1);
            ((uint64_t *)&line.l2[j])[k]=random64()&((UINT64_C(1)<<52)-1);
        }
        memset(ws,0x5a,sizeof(ws));memset(gy,0x5a,sizeof(gy));
        s_ref_line_sparse_to_sparse_acc_2x_local(w0,ws,&line);
        line_sparse_to_sparse_acc_2x_local(g0,gy,&line);
        REQUIRE(!memcmp(w0,g0,sizeof(g0)));
        for(unsigned i=0;i<2;++i) for(unsigned slot=0;slot<2;++slot) {
            r52_fp2 s,y;ref_split_get(&s,ws[i],slot);y_test_get(&y,gy[i],slot);
            REQUIRE(!memcmp(&s,&y,sizeof(s)));
        }
        ++checks;
    }
}
static void arithmetic(void)
{
    poly pa,pb,pc;init(&pa);init(&pb);init(&pc);mpz_t exponent,r;mpz_inits(exponent,r,NULL);
    mpz_set_str(r,"73eda753299d7d483339d80809a1d80553bda402fffe5bfeffffffff00000001",16);
    for (case_id=0;case_id<64;++case_id) {
        r52_fp12 a,b,out,alias;blst_fp12 ea,eb,want;
        make_input(&a,&ea,case_id<5?case_id:5);make_input(&b,&eb,case_id<5?4-case_id:5);
        same(&a,&ea);r52_fp12_import(&out,&ea);same(&out,&ea);
        load(&pa,&ea);load(&pb,&eb);multiply(&pc,&pa,&pb);store(&want,&pc);
        r52_fp12_mul(&out,&a,&b);same(&out,&want);
        alias=a;r52_fp12_mul(&alias,&alias,&b);same(&alias,&want);
        alias=b;r52_fp12_mul(&alias,&a,&alias);same(&alias,&want);
        r52_fp12_mul_layout(&out,&a,&b);same(&out,&want);
        alias=a;r52_fp12_mul_layout(&alias,&alias,&b);same(&alias,&want);
        alias=b;r52_fp12_mul_layout(&alias,&a,&alias);same(&alias,&want);
        multiply(&pc,&pa,&pa);store(&want,&pc);r52_fp12_sqr(&out,&a);same(&out,&want);
        alias=a;r52_fp12_sqr(&alias,&alias);same(&alias,&want);
        r52_fp12_mul(&out,&a,&a);same(&out,&want);
        r52_fp12_sqr_layout(&out,&a);same(&out,&want);
        alias=a;r52_fp12_sqr_layout(&alias,&alias);same(&alias,&want);
        alias=a;r52_fp12_mul_layout(&alias,&alias,&alias);same(&alias,&want);
        blst_fp12 sparse={0};sparse.fp6[0].fp2[0]=eb.fp6[0].fp2[0];
        sparse.fp6[0].fp2[1]=eb.fp6[0].fp2[1];sparse.fp6[1].fp2[1]=eb.fp6[0].fp2[2];
        load(&pb,&sparse);multiply(&pc,&pa,&pb);store(&want,&pc);
        r52_fp12_sparse(&out,&a,&b.c[0]);same(&out,&want);
        alias=a;r52_fp12_sparse(&alias,&alias,&b.c[0]);same(&alias,&want);
        r52_fp12_sparse_layout(&out,&a,&b.c[0]);same(&out,&want);
        alias=a;r52_fp12_sparse_layout(&alias,&alias,&b.c[0]);same(&alias,&want);
        /* Line may itself be one Fp6 of the aliased accumulator. */
        sparse.fp6[0].fp2[0]=ea.fp6[0].fp2[0];sparse.fp6[0].fp2[1]=ea.fp6[0].fp2[1];
        sparse.fp6[1].fp2[1]=ea.fp6[0].fp2[2];load(&pb,&sparse);multiply(&pc,&pa,&pb);store(&want,&pc);
        alias=a;r52_fp12_sparse(&alias,&alias,&alias.c[0]);same(&alias,&want);
        alias=a;r52_fp12_sparse_layout(&alias,&alias,&alias.c[0]);same(&alias,&want);
        want=ea;blst_fp12_conjugate(&want);r52_fp12_conj(&out,&a);same(&out,&want);
        alias=a;r52_fp12_conj(&alias,&alias);same(&alias,&want);
        for (unsigned n=1;n<=3;++n) {
            blst_fp12_frobenius_map(&want,&ea,n);r52_fp12_frob(&out,&a,n);same(&out,&want);
            alias=a;r52_fp12_frob(&alias,&alias,n);same(&alias,&want);
            if (case_id==5) { mpz_pow_ui(exponent,prime,n);power(&pc,&pa,exponent);store(&want,&pc);same(&out,&want); }
        }
        blst_fp12_inverse(&want,&ea);r52_fp12_inv(&out,&a);same(&out,&want);
        alias=a;r52_fp12_inv(&alias,&alias);same(&alias,&want);
        if (case_id>=2) { r52_fp12_mul(&out,&out,&a);same(&out,blst_fp12_one()); }
        r52_fp2 inv2;blst_fp2 ref2;blst_fp2_inverse(&ref2,&ea.fp6[0].fp2[0]);
        r52_fp2_inv(&inv2,&a.c[0].c[0]);same2(&inv2,&ref2);
        inv2=a.c[0].c[0];r52_fp2_inv(&inv2,&inv2);same2(&inv2,&ref2);
        r52_fp2_inv_control(&inv2,&a.c[0].c[0]);same2(&inv2,&ref2);
        /* Fp6 subfield operations independently embedded in the full oracle. */
        blst_fp12 ea6={0},eb6={0};ea6.fp6[0]=ea.fp6[0];eb6.fp6[0]=eb.fp6[0];
        load(&pb,&ea6);load(&pc,&eb6);multiply(&pc,&pb,&pc);store(&want,&pc);
        r52_fp6 out6;r52_fp6_mul(&out6,&a.c[0],&b.c[0]);same6(&out6,&want.fp6[0]);
        out6=a.c[0];r52_fp6_mul(&out6,&out6,&b.c[0]);same6(&out6,&want.fp6[0]);
        out6=b.c[0];r52_fp6_mul(&out6,&a.c[0],&out6);same6(&out6,&want.fp6[0]);
        multiply(&pc,&pb,&pb);store(&want,&pc);r52_fp6_sqr(&out6,&a.c[0]);same6(&out6,&want.fp6[0]);
        out6=a.c[0];r52_fp6_sqr(&out6,&out6);same6(&out6,&want.fp6[0]);
        blst_fp12_inverse(&want,&ea6);r52_fp6_inv(&out6,&a.c[0]);same6(&out6,&want.fp6[0]);
        out6=a.c[0];r52_fp6_inv(&out6,&out6);same6(&out6,&want.fp6[0]);
        /* Sample the whole cyclotomic subgroup via the easy exponent, not
         * just r-torsion outputs from a complete final exponent. */
        blst_fp12 z=ea,inv,frob;blst_fp12_conjugate(&z);blst_fp12_inverse(&inv,&ea);
        blst_fp12_mul(&z,&z,&inv);blst_fp12_frobenius_map(&frob,&z,2);blst_fp12_mul(&z,&z,&frob);
        r52_fp12_import(&alias,&z);blst_fp12_sqr(&want,&z);
        r52_fp12_cyclo_sqr(&out,&alias);same(&out,&want);
        r52_fp12_cyclo_sqr(&alias,&alias);same(&alias,&want);
        const unsigned repeat[]={0,1,2,3,9,15,32};
        for (unsigned k=0;k<sizeof(repeat)/sizeof(repeat[0]);++k) {
            r52_fp12 input,control;r52_fp12_import(&input,&z);control=input;want=z;
            for (unsigned j=0;j<repeat[k];++j) {
                r52_fp12_cyclo_sqr(&control,&control);blst_fp12_sqr(&want,&want);
            }
            r52_fp12_cyclo_sqr_n(&out,&input,repeat[k]);same(&out,&want);same(&control,&want);
            alias=input;r52_fp12_cyclo_sqr_n(&alias,&alias,repeat[k]);same(&alias,&want);
            if (!repeat[k]) REQUIRE(!memcmp(&out,&input,sizeof(out)));
            r52_fp12 one;r52_fp12_one(&one);
            r52_fp12_mul_n_sqr_layout(&out,&input,&one,repeat[k]);same(&out,&want);
            alias=input;r52_fp12_mul_n_sqr_layout(&alias,&alias,&one,repeat[k]);same(&alias,&want);
            blst_fp12_sqr(&want,&want);alias=input;
            r52_fp12_mul_n_sqr_layout(&alias,&alias,&alias,repeat[k]);same(&alias,&want);
        }
        /* Layout diagnostic on unrelated/lazy coefficients: compare the
         * polynomial formula with the old coefficient schedule, NOT with
         * ordinary squaring outside the cyclotomic subgroup. */
        r52_fp12 control=a;r52_fp12_cyclo_sqr(&control,&control);r52_fp12_cyclo_sqr(&control,&control);
        r52_fp12_export(&want,&control);r52_fp12_cyclo_sqr_n(&out,&a,2);same(&out,&want);
        r52_fp12_cyclo_sqr_n(&out,&a,0);REQUIRE(!memcmp(&out,&a,sizeof(out)));
        if (case_id<16) {
            blst_final_exp(&want,&ea);r52_fp12_final_exp(&out,&a);same(&out,&want);
            alias=a;r52_fp12_final_exp(&alias,&alias);same(&alias,&want);
            if (case_id==5 || case_id==6) {
                mpz_pow_ui(exponent,prime,12);mpz_sub_ui(exponent,exponent,1);
                REQUIRE(mpz_divisible_p(exponent,r));mpz_divexact(exponent,exponent,r);mpz_mul_ui(exponent,exponent,3);
                power(&pc,&pa,exponent);store(&want,&pc);same(&out,&want);
            }
        }
    }
    mpz_clears(exponent,r,NULL);clear(&pa);clear(&pb);clear(&pc);
}
static void identity_representations(void)
{
    /* Each of twelve components independently chooses its canonical value
     * or that value+p. The oracle constructs residues with GMP, without
     * using the implementation's zero/equality helpers. */
    r52_fp12 one;r52_fp12_one(&one);mpz_t value;mpz_init(value);
    for (unsigned choices=0;choices<(1u<<12);++choices) {
        r52_fp12 a=one;
        for (unsigned k=0;k<12;++k) {
            uint64_t *v=a.c[k/6].c[(k%6)/2].v;unsigned c=k%2;
            mpz_set_ui(value,0);
            for (unsigned i=8;i--;) { mpz_mul_2exp(value,value,52);mpz_add_ui(value,value,v[2*i+c]); }
            if (choices&(1u<<k)) mpz_add(value,value,prime);
            for (unsigned i=0;i<8;++i) { v[2*i+c]=mpz_get_ui(value)&((UINT64_C(1)<<52)-1);mpz_fdiv_q_2exp(value,value,52); }
        }
        REQUIRE(r52_fp12_is_one(&a));same(&a,blst_fp12_one());
        if (choices==0 || choices==4095) for (unsigned k=0;k<12;++k) {
            r52_fp12 wrong=a;wrong.c[k/6].c[(k%6)/2].v[k%2]^=1;
            REQUIRE(!r52_fp12_is_one(&wrong));++checks;
        }
    }
    r52_fp12 zero={0};REQUIRE(!r52_fp12_is_one(&zero));
    r52_fp12_final_exp(&zero,&zero);REQUIRE(!r52_fp12_is_one(&zero));++checks;
    mpz_clear(value);
}
static void line_compare(const r52_fp6 *line,const r52_g2 *t,const blst_fp6 *want,const blst_p2 *point)
{
    same6(line,want);bounds2(&t->x);bounds2(&t->y);bounds2(&t->z);
    blst_p2 got;blst_p2_affine a,b;
    r52_fp2_export(&got.x,&t->x);r52_fp2_export(&got.y,&t->y);r52_fp2_export(&got.z,&t->z);
    blst_p2_to_affine(&a,&got);blst_p2_to_affine(&b,point);REQUIRE(!memcmp(&a,&b,sizeof(a)));++checks;
}
static void lines_and_miller(void)
{
    static const unsigned counts[]={2,3,9,32,16};
    for (case_id=0;case_id<24;++case_id) {
        blst_p1_affine p[3];blst_p2_affine q[3];
        for (unsigned k=0;k<3;++k) {
            byte scalar[32];for (unsigned j=0;j<32;++j) scalar[j]=(byte)random64();scalar[31]&=0x3f;
            blst_p1 pp;blst_p2 qq;blst_p1_mult(&pp,blst_p1_generator(),scalar,254);
            scalar[0]^=0x76;blst_p2_mult(&qq,blst_p2_generator(),scalar,254);
            blst_p1_to_affine(&p[k],&pp);blst_p2_to_affine(&q[k],&qq);
        }
        blst_fp6 ref[68];blst_precompute_lines(ref,q);r52_fp2 aq[2];r52_g2 t;r52_fp6 line;
        r52_fp2_import(&aq[0],&q[0].x);r52_fp2_import(&aq[1],&q[0].y);
        t.x=aq[0];t.y=aq[1];r52_fp2_import(&t.z,&blst_fp12_one()->fp6[0].fp2[0]);
        blst_p2 expected;blst_p2_from_affine(&expected,q);
        r52_line_double_layout(&line,&t,&t);blst_p2_double(&expected,&expected);line_compare(&line,&t,&ref[0],&expected);
        unsigned pos=1;
        for (unsigned i=0;i<5;++i) {
            r52_g2 next;r52_line_add_layout(&line,&next,&t,aq);t=next;
            blst_p2_add_or_double_affine(&expected,&expected,q);line_compare(&line,&t,&ref[pos++],&expected);
            for (unsigned j=0;j<counts[i];++j) {
                r52_line_double_layout(&line,&next,&t);t=next;blst_p2_double(&expected,&expected);
                line_compare(&line,&t,&ref[pos++],&expected);
            }
        }
        REQUIRE(pos==68);
        /* Exercise aliased addition, and equivalent output from separate T. */
        r52_g2 alias=t,next;r52_fp6 alias_line;
        r52_line_add_layout(&line,&next,&t,aq);r52_line_add_layout(&alias_line,&alias,&alias,aq);
        REQUIRE(!memcmp(&line,&alias_line,sizeof(line))&&!memcmp(&next,&alias,sizeof(next)));++checks;
        /* R48 fused n=1 loop and two-way unmerged lanes compute the same raw
         * Miller values as the narrow loop (identical line scaling). */
        {
            r52_fp12 narrow1,fused,lanes[2];blst_fp12 ref;
            REQUIRE(!r52_miller_narrow(&narrow1,q,p,1));r52_fp12_export(&ref,&narrow1);
            REQUIRE(!r52_miller_1_fused(&fused,q,p));same(&fused,&ref);
            REQUIRE(!r52_miller_2_unmerged(lanes,q,p));
            for (unsigned k=0;k<2;++k) {
                REQUIRE(!r52_miller_narrow(&narrow1,q+k,p+k,1));r52_fp12_conj(&narrow1,&narrow1);
                r52_fp12_export(&ref,&narrow1);same(&lanes[k],&ref);
            }
            blst_p2_affine qinf={0};blst_p1_affine pinf={0};
            REQUIRE(!r52_miller_1_fused(&fused,&qinf,p));same(&fused,blst_fp12_one());
            REQUIRE(!r52_miller_1_fused(&fused,q,&pinf));same(&fused,blst_fp12_one());
            REQUIRE(r52_miller_1_fused(NULL,q,p)==-1);
        }
        blst_fp12 reference=*blst_fp12_one(),term,want;
        for (size_t n=0;n<=3;++n) {
            if (n) { blst_miller_loop(&term,&q[n-1],&p[n-1]);blst_fp12_mul(&reference,&reference,&term); }
            r52_fp12 got;REQUIRE(!r52_miller_narrow(&got,q,p,n));
            r52_fp12_final_exp(&got,&got);blst_final_exp(&want,&reference);same(&got,&want);
        }
    }
}
static void guards(void)
{
    case_id=1000;size_t page=(size_t)sysconf(_SC_PAGESIZE);
    void *mem=mmap(NULL,2*page,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    REQUIRE(mem!=MAP_FAILED&&mprotect((char*)mem+page,page,PROT_NONE)==0);
    r52_fp12 *a=(r52_fp12*)((char*)mem+page-sizeof(*a)),out,before;blst_fp12 want;
    make_input(a,&want,5);same(a,&want);out=*a;before=out;
    REQUIRE(r52_miller_narrow(&out,NULL,NULL,4)==-1&&!memcmp(&out,&before,sizeof(out)));
    REQUIRE(r52_miller_narrow(&out,NULL,NULL,1)==-1&&!memcmp(&out,&before,sizeof(out)));
    REQUIRE(r52_miller_narrow(NULL,NULL,NULL,0)==-1);
    blst_fp12_inverse(&want,&want);r52_fp12_inv(a,a);same(a,&want);
    blst_final_exp(&want,&want);r52_fp12_final_exp(a,a);same(a,&want);
    REQUIRE(!munmap(mem,2*page));
}
int main(void)
{
    __builtin_cpu_init();if (!__builtin_cpu_supports("avx512ifma")) return 77;
    mpz_init_set_str(prime,"1a0111ea397fe69a4b1ba7b6434bacd764774b84f38512bf6730d2a0f6b0f6241eabfffeb153ffffb9feffffffffaaab",16);
    mpz_inits(twop,rinv,NULL);mpz_mul_ui(twop,prime,2);mpz_set_ui(rinv,1);mpz_mul_2exp(rinv,rinv,416);REQUIRE(mpz_invert(rinv,rinv,prime));
    y_field_contracts();d_field_contracts();y_adapter_differential();arithmetic();identity_representations();lines_and_miller();guards();mpz_clears(prime,twop,rinv,NULL);
    printf("PASS R52 tower: %u comparisons; original R48 coefficient graphs in non-split two-Fp2 (2x2x1) form, 512x16-mask Y-field and 96x256-mask D-field single-pass GMP cases, 256 bitwise Y-vs-pinned-split adapter cases, sparse ignored-lane poison, 64 random/lazy-bound tower cases, GMP polynomial oracle, full 3E powers, Frobenius, inverses, exact aliases, 24x68 BLST line/point checks, n=0..3 Miller, raw fused-n1/unmerged-2x vs narrow equality and infinity, guard page\n",checks);
    return 0;
}
