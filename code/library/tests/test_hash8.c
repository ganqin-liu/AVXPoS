#define _GNU_SOURCE
#include "hash8_oracle.h"
#include "subgroup8_fixtures.h"
#include "../src/decompress8_internal.h"
#include "hash8_vectors.h"
#include <sys/mman.h>
#include <unistd.h>

#define REQUIRE(c) do { if (!(c)) { fprintf(stderr,"FAIL %s:%d: %s\n",__FILE__,__LINE__,#c);exit(1); } } while (0)
static uint64_t random_state=UINT64_C(0x94eaf59765013b2d);
static unsigned roots,stage_lanes,map_lanes,hash_lanes,field_lanes;
static uint64_t random64(void)
{ random_state^=random_state<<13;random_state^=random_state>>7;random_state^=random_state<<17;return random_state; }
static void random_fp(blst_fp *out)
{ uint64_t w[6];for (unsigned i=0;i<6;++i) w[i]=random64();w[5]&=UINT64_C(0x0fffffffffffffff);blst_fp_from_uint64(out,w); }
static void random_fp2(blst_fp2 *out)
{ random_fp(&out->fp[0]);random_fp(&out->fp[1]); }
static void fp_hex(blst_fp *out,const char *hex)
{
    unsigned char raw[48];REQUIRE(strlen(hex)==96);
    for (unsigned i=0;i<48;++i) { unsigned byte;REQUIRE(sscanf(hex+2*i,"%2x",&byte)==1);raw[i]=(unsigned char)byte; }
    blst_fp_from_bendian(out,raw);
}
static void fp_power(blst_fp *out,const blst_fp *in,const mpz_t e)
{
    blst_fp a;p8_small(&a,1);
    for (size_t j=mpz_sizeinbase(e,2);j--;) { blst_fp_sqr(&a,&a);if (mpz_tstbit(e,j)) blst_fp_mul(&a,&a,in); }
    *out=a;
}
static void check_point(const avxpos4_g2_jac8 *packed,const p8_oracle expected[8],int isogenous)
{
    REQUIRE(p8_range((const uint64_t *)packed,52,384));
    p8_oracle actual[8];j8_unpack(actual,(const uint64_t *)packed,2,52);
    for (unsigned lane=0;lane<8;++lane) {
        REQUIRE(blst_p2_is_equal(&actual[lane].p2,&expected[lane].p2));
        REQUIRE(isogenous?h8_isogenous_on_curve(&actual[lane].p2):blst_p2_on_curve(&actual[lane].p2));
        ++stage_lanes;
    }
}

static void test_roots(void)
{
    blst_fp2 c,n={0},power={0},lanes[8],out[8],z;
    p8_small(&z.fp[0],2);p8_small(&z.fp[1],1);blst_fp2_cneg(&z,&z,1);
    blst_fp2_sqr(&c,&z);blst_fp2_mul(&c,&c,&z);blst_fp2_inverse(&c,&c);
    blst_fp t;blst_fp_sqr(&n.fp[0],&c.fp[0]);blst_fp_sqr(&t,&c.fp[1]);blst_fp_add(&n.fp[0],&n.fp[0],&t);
    mpz_t exponent;mpz_init_set_str(exponent,"1a0111ea397fe69a4b1ba7b6434bacd764774b84f38512bf6730d2a0f6b0f6241eabfffeb153ffffb9feffffffffaaab",16);
    mpz_sub_ui(exponent,exponent,3);mpz_fdiv_q_2exp(exponent,exponent,2);fp_power(&power.fp[0],&n.fp[0],exponent);mpz_clear(exponent);
    uint64_t pc[128],pn[128],pp[128],input[128],result[128];
    for (unsigned i=0;i<8;++i) lanes[i]=c;
    h8_pack_field(pc,lanes);
    for (unsigned i=0;i<8;++i) lanes[i]=n;
    h8_pack_field(pn,lanes);
    for (unsigned i=0;i<8;++i) lanes[i]=power;
    h8_pack_field(pp,lanes);
    for (unsigned trial=0;trial<96;++trial) {
        unsigned expected=0;
        for (unsigned lane=0;lane<8;++lane) {
            random_fp2(&lanes[lane]);
            if (trial%4==0) memset(&lanes[lane].fp[(trial/4)%2],0,sizeof(blst_fp));
            if (trial==0 && lane==0) memset(lanes+lane,0,sizeof(*lanes));
            blst_fp2 root;if (blst_fp2_sqrt(&root,lanes+lane)) expected|=1u<<lane;
        }
        h8_pack_field(input,lanes);p8_representative(input,52,128,trial);
        memcpy(result,input,sizeof(input));
        unsigned mask=avxpos4_r52_fp2_8_recip_sqrt_fallback(result,result,pc,pn,pp);
        REQUIRE(mask==expected && p8_range(result,52,128));h8_unpack_field(out,result);
        for (unsigned lane=0;lane<8;++lane) {
            blst_fp2 product,one={0};p8_small(&one.fp[0],1);
            blst_fp2_sqr(&product,out+lane);blst_fp2_mul(&product,&product,lanes+lane);
            if (!(mask&(1u<<lane))) blst_fp2_mul(&product,&product,&c);
            if (p8_fp2_zero(lanes+lane)) REQUIRE(p8_fp2_zero(out+lane));
            else REQUIRE(!memcmp(&product,&one,sizeof(one)));
            ++roots;
        }
    }
}

static void test_stages(void)
{
    for (unsigned trial=0;trial<32;++trial) {
        blst_fp2 u[8],v[8];p8_oracle p[8],q[8],expected[8];uint64_t up[128],vp[128];
        avxpos4_g2_jac8 a,b,result;
        for (unsigned lane=0;lane<8;++lane) {
            random_fp2(u+lane);random_fp2(v+lane);
            if (trial<2) memset(u+lane,0,sizeof(*u));
            if (trial<4) v[lane]=u[lane];
            h8_swu(&p[lane].p2,u+lane);h8_swu(&q[lane].p2,v+lane);
        }
        h8_pack_field(up,u);h8_pack_field(vp,v);p8_representative(up,52,128,trial);
        for (unsigned mode=0;mode<3;++mode) {
            avxpos4_r52_g2_swu8(&result,up,mode);check_point(&result,p,1);
            memcpy(result.x,up,sizeof(up));avxpos4_r52_g2_swu8(&result,result.x,mode);check_point(&result,p,1);
        }
        j8_pack((uint64_t *)&a,p,2,52,trial+2);j8_pack((uint64_t *)&b,q,2,52,trial+7);
        /* Mix equal, opposite, one/both infinity lanes; projective scales differ. */
        if (trial%2==0) {
            q[0]=p[0];q[1]=p[1];blst_p2_cneg(&q[1].p2,1);
            memset(&p[2],0,sizeof(p[2]));memset(&q[3],0,sizeof(q[3]));
            memset(&p[4],0,sizeof(p[4]));memset(&q[4],0,sizeof(q[4]));
            j8_pack((uint64_t *)&a,p,2,52,trial+2);j8_pack((uint64_t *)&b,q,2,52,trial+7);
        }
        for (unsigned lane=0;lane<8;++lane) h8_add_a(&expected[lane].p2,&p[lane].p2,&q[lane].p2);
        avxpos4_r52_g2_isogenous_add8(&result,&a,&b);check_point(&result,expected,1);
        result=a;avxpos4_r52_g2_isogenous_add8(&result,&result,&b);check_point(&result,expected,1);
        result=b;avxpos4_r52_g2_isogenous_add8(&result,&a,&result);check_point(&result,expected,1);
        p8_oracle iso[8];for (unsigned lane=0;lane<8;++lane) h8_iso(&iso[lane].p2,&expected[lane].p2);
        for (unsigned mode=0;mode<2;++mode) {
            a=result;avxpos4_r52_g2_isogeny8(&a,&a,mode);check_point(&a,iso,0);
        }
        for (unsigned lane=0;lane<8;++lane) blst_map_to_g2(&expected[lane].p2,u+lane,v+lane);
        for (unsigned mode=0;mode<3;++mode) {
            avxpos4_r52_g2_map8_mode(&result,up,vp,mode,mode!=0);check_point(&result,expected,0);map_lanes+=8;
        }
        memcpy(a.x,up,sizeof(up));memcpy(a.y,vp,sizeof(vp));
        avxpos4_r52_g2_map8(&a,a.x,a.y);check_point(&a,expected,0);map_lanes+=8;
    }
    /* A forced pole tests rational-map zero denominators; it is not on E'(Fp2). */
    p8_oracle pole[8],actual[8];
    for (unsigned lane=0;lane<8;++lane) {
        memset(pole+lane,0,sizeof(*pole));p8_small(&pole[lane].p2.x.fp[0],6);
        blst_fp_cneg(&pole[lane].p2.x.fp[0],&pole[lane].p2.x.fp[0],1);
        p8_small(&pole[lane].p2.x.fp[1],6);p8_small(&pole[lane].p2.y.fp[0],lane+1);p8_small(&pole[lane].p2.z.fp[0],1);
    }
    avxpos4_g2_jac8 a; j8_pack((uint64_t *)&a,pole,2,52,91);
    for (unsigned mode=0;mode<2;++mode) {
        avxpos4_g2_jac8 result;avxpos4_r52_g2_isogeny8(&result,&a,mode);j8_unpack(actual,(uint64_t *)&result,2,52);
        for (unsigned lane=0;lane<8;++lane) REQUIRE(blst_p2_is_inf(&actual[lane].p2));
    }
}

static void test_cofactor(void)
{
    mpz_t h;mpz_init_set_str(h,"bc69f08f2ee75b3584c6a0ea91b352888e2a8e9145ad7689986ff031508ffe1329c2f178731db956d82bf015d1212b02ec0ec69d7477c1ae954cbc06689f6a359894c0adebbf6b4e8020005aaa95551",16);
    p8_oracle torsion;sg8_torsion(&torsion,2,13);
    for (unsigned trial=0;trial<4;++trial) {
        p8_oracle in[8],expected[8],old[8];avxpos4_g2_jac8 packed;
        for (unsigned lane=0;lane<8;++lane) p8_seed(in+lane,2,13801+97*trial+lane,1);
        in[0]=torsion;memset(in+1,0,sizeof(*in));
        for (unsigned lane=0;lane<8;++lane) {
            sg8_slow_mul(expected+lane,in+lane,2,h);h8_clear(&old[lane].p2,&in[lane].p2);
            REQUIRE(p8_equal(expected+lane,old+lane,2));REQUIRE(blst_p2_in_g2(&expected[lane].p2));
        }
        j8_pack((uint64_t *)&packed,in,2,52,trial+4);
        avxpos4_r52_g2_clear_cofactor8(&packed,&packed);check_point(&packed,expected,0);
    }
    mpz_clear(h);
}

static void test_reduction(void)
{
    unsigned char bytes[8][256];uint64_t u0[128],u1[128];blst_fp2 u[2][8];mpz_t p,n;
    mpz_init_set_str(p,"1a0111ea397fe69a4b1ba7b6434bacd764774b84f38512bf6730d2a0f6b0f6241eabfffeb153ffffb9feffffffffaaab",16);mpz_init(n);
    for (unsigned trial=0;trial<48;++trial) {
        for (unsigned i=0;i<sizeof(bytes);++i) ((unsigned char *)bytes)[i]=(unsigned char)random64();
        if (trial<2) memset(bytes,trial?255:0,sizeof(bytes));
        avxpos4_r52_g2_reduce_uniform8(u0,u1,bytes);REQUIRE(p8_range(u0,52,128)&&p8_range(u1,52,128));
        h8_unpack_field(u[0],u0);h8_unpack_field(u[1],u1);
        for (unsigned lane=0;lane<8;++lane) for (unsigned c=0;c<4;++c) {
            mpz_import(n,64,1,1,1,0,bytes[lane]+64*c);mpz_mod(n,n,p);
            uint64_t words[6]={0},actual[6];size_t count;mpz_export(words,&count,-1,8,0,0,n);
            blst_uint64_from_fp(actual,&u[c/2][lane].fp[c%2]);REQUIRE(!memcmp(words,actual,sizeof(words)));++field_lanes;
        }
    }
    mpz_clears(p,n,NULL);
}

static void test_hashes(void)
{
    unsigned char msgbytes[8][1100],augbytes[8][300],dst[1024];
    const unsigned char *msg[8],*aug[8];size_t lens[8],alens[8];
    for (unsigned i=0;i<sizeof(msgbytes);++i) ((unsigned char *)msgbytes)[i]=(unsigned char)random64();
    for (unsigned i=0;i<sizeof(augbytes);++i) ((unsigned char *)augbytes)[i]=(unsigned char)random64();
    for (unsigned i=0;i<sizeof(dst);++i) dst[i]=(unsigned char)random64();
    const size_t lengths[]={0,1,31,32,33,63,64,65,127,128,129,255,256,257,1024};
    const size_t dsts[]={0,1,48,255,256,300,1024};
    for (unsigned trial=0;trial<21;++trial) {
        size_t dlen=dsts[trial%7];blst_p2 now[8],old[8],vector[8];uint64_t u0[128],u1[128];blst_fp2 u[2][8];
        for (unsigned lane=0;lane<8;++lane) {
            lens[lane]=lengths[(trial+lane)%15];msg[lane]=lens[lane]?msgbytes[lane]:NULL;
            alens[lane]=trial%3==0?0:(23*lane+trial)%300;aug[lane]=augbytes[lane];
        }
        const unsigned char *const *ap=trial%3==0?NULL:aug;
        const size_t *alp=trial%3==0?NULL:alens;
        avxpos4_r52_g2_hash_to_field8(u0,u1,msg,lens,dst,dlen,ap,alp);h8_unpack_field(u[0],u0);h8_unpack_field(u[1],u1);
        avxpos4_hash_to_g2_8x(now,msg,lens,dst,dlen,ap,alp);hash_to_g2_8x(old,msg,lens,dst,dlen,ap,alp);
        avxpos4_hash_to_g2_8x_mode(vector,msg,lens,dst,dlen,ap,alp,1);
        vec384x old0[8],old1[8];bench_hash_to_field4_8x(old0,old1,msg,lens,dst,dlen,ap,alp);
        for (unsigned lane=0;lane<8;++lane) {
            blst_p2 scalar;blst_hash_to_g2(&scalar,msg[lane],lens[lane],dst,dlen,ap?ap[lane]:NULL,alp?alp[lane]:0);
            REQUIRE(blst_p2_is_equal(now+lane,&scalar)&&blst_p2_is_equal(now+lane,old+lane));
            REQUIRE(blst_p2_is_equal(now+lane,vector+lane));
            REQUIRE(blst_p2_on_curve(now+lane)&&blst_p2_in_g2(now+lane));
            REQUIRE(!memcmp(&u[0][lane],old0[lane],sizeof(blst_fp2))&&!memcmp(&u[1][lane],old1[lane],sizeof(blst_fp2)));
            ++hash_lanes;
        }
    }
    /* Null augmentation arrays independently, and an absent DST. */
    for (unsigned trial=0;trial<3;++trial) {
        blst_p2 now[8];const unsigned char *const *ap=trial==0?NULL:aug;const size_t *alp=trial==1?NULL:alens;
        avxpos4_hash_to_g2_8x(now,msg,lens,NULL,17,ap,alp);
        for (unsigned lane=0;lane<8;++lane) {
            blst_p2 scalar;blst_hash_to_g2(&scalar,msg[lane],lens[lane],NULL,0,ap&&alp?ap[lane]:NULL,ap&&alp?alp[lane]:0);
            REQUIRE(blst_p2_is_equal(now+lane,&scalar));++hash_lanes;
        }
    }
}

static void test_vectors(void)
{
    const unsigned char *msg[8];size_t lens[8];
    for (unsigned trial=0;trial<5;++trial) {
        uint64_t u0[128],u1[128];blst_fp2 u[2][8];blst_p2 points[8];
        for (unsigned lane=0;lane<8;++lane) { msg[lane]=(const unsigned char *)rfc_vectors[(trial+lane)%5].msg;lens[lane]=strlen((const char *)msg[lane]); }
        avxpos4_r52_g2_hash_to_field8(u0,u1,msg,lens,(const unsigned char *)rfc_dst,strlen(rfc_dst),NULL,NULL);
        h8_unpack_field(u[0],u0);h8_unpack_field(u[1],u1);
        avxpos4_hash_to_g2_8x(points,msg,lens,(const unsigned char *)rfc_dst,strlen(rfc_dst),NULL,NULL);
        for (unsigned lane=0;lane<8;++lane) {
            blst_p2_affine affine;blst_p2_to_affine(&affine,points+lane);
            for (unsigned c=0;c<4;++c) {
                blst_fp want;fp_hex(&want,rfc_vectors[(trial+lane)%5].fp[c]);
                REQUIRE(!memcmp(&want,&u[c/2][lane].fp[c%2],sizeof(want)));
                fp_hex(&want,rfc_vectors[(trial+lane)%5].fp[12+c]);
                REQUIRE(!memcmp(&want,c<2?&affine.x.fp[c]:&affine.y.fp[c-2],sizeof(want)));
            }
            ++hash_lanes;
        }
        for (unsigned k=0;k<2;++k) {
            avxpos4_g2_jac8 q;avxpos4_r52_g2_swu8(&q,k?u1:u0,1);avxpos4_r52_g2_isogeny8(&q,&q,1);
            p8_oracle actual[8];j8_unpack(actual,(uint64_t *)&q,2,52);
            for (unsigned lane=0;lane<8;++lane) {
                blst_p2_affine affine;blst_p2_to_affine(&affine,&actual[lane].p2);
                for (unsigned c=0;c<4;++c) {
                    blst_fp want;fp_hex(&want,rfc_vectors[(trial+lane)%5].fp[4+4*k+c]);
                    REQUIRE(!memcmp(&want,c<2?&affine.x.fp[c]:&affine.y.fp[c-2],sizeof(want)));
                }
            }
        }
    }
}

static void test_memory(void)
{
    size_t page=(size_t)sysconf(_SC_PAGESIZE);
    unsigned char *memory=mmap(NULL,6*page,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    REQUIRE(memory!=MAP_FAILED);
    REQUIRE(mprotect(memory+page, page,PROT_NONE)==0 && mprotect(memory+3*page,page,PROT_NONE)==0 && mprotect(memory+5*page,page,PROT_NONE)==0);
    uint64_t *u0=(uint64_t *)(memory+page-128*8),*u1=(uint64_t *)(memory+3*page-128*8);
    avxpos4_g2_jac8 *out=(avxpos4_g2_jac8 *)(memory+5*page-sizeof(*out));memset(u0,0,128*8);memset(u1,0,128*8);
    avxpos4_r52_g2_map8(out,u0,u1);REQUIRE(p8_range((uint64_t *)out,52,384));
    /* Natural uint64_t alignment without 64-byte alignment. */
    uint64_t *a=aligned_alloc(64,128*8+64),*b=aligned_alloc(64,128*8+64),*r=aligned_alloc(64,sizeof(*out)+64);
    REQUIRE(a&&b&&r);memset(a,0,128*8+64);memset(b,0,128*8+64);
    avxpos4_r52_g2_map8((avxpos4_g2_jac8 *)(r+1),a+1,b+1);
    p8_oracle expected[8];j8_unpack(expected,(uint64_t *)out,2,52);check_point((avxpos4_g2_jac8 *)(r+1),expected,0);
    free(a);free(b);free(r);REQUIRE(munmap(memory,6*page)==0);
}

int main(void)
{
    if (!avxpos4_cpu_supports_ifma()) return 77;
    test_roots();test_reduction();test_stages();test_cofactor();test_hashes();test_vectors();test_memory();
    printf("PASS hash8: %u reciprocal-sqrt lanes; %u GMP 512-bit reductions; %u stage lane checks; %u full native maps; %u hashes vs BLST/R48/RFC; equal/opposite/infinity, forced pole, order-13/full-curve cofactor, aliases, guard pages, mixed message/augmentation and oversize DST\n",roots,field_lanes,stage_lanes,map_lanes,hash_lanes);
    return 0;
}
