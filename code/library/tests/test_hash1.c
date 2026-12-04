#define _GNU_SOURCE
#include "hash8_oracle.h"
#include "point1_oracle.h"
#include "subgroup8_fixtures.h"
#include "hash8_vectors.h"
#include "../src/hash1_internal.h"
#include "../src/eprime_internal.h"
#include <sys/mman.h>
#include <unistd.h>
#define REQUIRE(c) do { if (!(c)) { fprintf(stderr,"FAIL %s:%d: %s\n",__FILE__,__LINE__,#c);exit(1); } } while (0)
static uint64_t state=UINT64_C(0x94eaf59765013b2d);
static unsigned stages,hashes;
static uint64_t rng(void) { state^=state<<13;state^=state>>7;state^=state<<17;return state; }
static void random_fp(blst_fp *out)
{ uint64_t w[6];for (unsigned i=0;i<6;++i) w[i]=rng();w[5]&=UINT64_C(0x0fffffffffffffff);blst_fp_from_uint64(out,w); }
static const avxpos4_point1_kernel *shape(void) { return avxpos4_point1_select(2,"jacobian","add"); }
static void check(const avxpos4_g2_jac1 *out,const blst_p2 *want)
{
    p8_oracle got;REQUIRE(p1_range((const uint64_t *)out,shape()) && p1_unpack(&got,(const uint64_t *)out,shape()));
    REQUIRE(blst_p2_is_equal(&got.p2,want) && blst_p2_on_curve(&got.p2));++stages;
}
static void test_stages(void)
{
    for (unsigned trial=0;trial<48;++trial) {
        blst_fp2 u,v;random_fp(&u.fp[0]);random_fp(&u.fp[1]);random_fp(&v.fp[0]);random_fp(&v.fp[1]);
        if (trial<2) memset(&u,0,sizeof(u));
        if (trial<4) v=u;
        p8_oracle a,b,sum;h8_swu(&a.p2,&u);h8_swu(&b.p2,&v);
        REQUIRE(h8_isogenous_on_curve(&a.p2) && h8_isogenous_on_curve(&b.p2));
        switch (trial%8) {
        case 0:b=a;break;
        case 1:b=a;blst_p2_cneg(&b.p2,1);break;
        case 2:memset(&a,0,sizeof(a));break;
        case 3:memset(&b,0,sizeof(b));break;
        case 4:memset(&a,0,sizeof(a));memset(&b,0,sizeof(b));break;
        case 5: {
            b=a;blst_fp2 z,z2,z3;random_fp(&z.fp[0]);random_fp(&z.fp[1]);
            blst_fp2_sqr(&z2,&z);blst_fp2_mul(&z3,&z2,&z);
            blst_fp2_mul(&b.p2.x,&b.p2.x,&z2);blst_fp2_mul(&b.p2.y,&b.p2.y,&z3);
            blst_fp2_mul(&b.p2.z,&b.p2.z,&z);break;
        }
        default:break;
        }
        h8_add_a(&sum.p2,&a.p2,&b.p2);REQUIRE(h8_isogenous_on_curve(&sum.p2));
        blst_p2 joined;
        avxpos4_eprime_add_mont384((uint64_t *)&joined,(const uint64_t *)&a.p2,(const uint64_t *)&b.p2);
        REQUIRE(h8_isogenous_on_curve(&joined) && blst_p2_is_equal(&joined,&sum.p2));
        joined=a.p2;avxpos4_eprime_add_mont384((uint64_t *)&joined,(const uint64_t *)&joined,(const uint64_t *)&b.p2);
        REQUIRE(blst_p2_is_equal(&joined,&sum.p2));
        joined=b.p2;avxpos4_eprime_add_mont384((uint64_t *)&joined,(const uint64_t *)&a.p2,(const uint64_t *)&joined);
        REQUIRE(blst_p2_is_equal(&joined,&sum.p2));
        blst_p2 iso,full;h8_iso(&iso,&sum.p2);h8_clear(&full,&iso);
        _Alignas(64) uint64_t mem[66];avxpos4_g2_jac1 *in=(void *)(mem+1),out;
        p1_pack((uint64_t *)in,&sum,shape(),(trial&1?0x10000:0)+91+trial);
        for (unsigned mode=0;mode<2;++mode) {
            avxpos4_r52_g2_isogeny1(&out,in,mode);check(&out,&iso);
            out=*in;avxpos4_r52_g2_isogeny1(&out,&out,mode);check(&out,&iso);
            avxpos4_r52_g2_clear_cofactor1(&out,&out);check(&out,&full);
        }
        blst_p2 boundary;avxpos4_g2_hash_backend1(&boundary,&sum.p2);REQUIRE(blst_p2_is_equal(&boundary,&full));++stages;
        boundary=sum.p2;avxpos4_g2_hash_backend1(&boundary,&boundary);REQUIRE(blst_p2_is_equal(&boundary,&full));++stages;
    }
    /* The rational-map pole is not an E'(Fp2) point; only check Z=0. */
    p8_oracle pole={0};p8_small(&pole.p2.x.fp[0],6);blst_fp_cneg(&pole.p2.x.fp[0],&pole.p2.x.fp[0],1);
    p8_small(&pole.p2.x.fp[1],6);p8_small(&pole.p2.y.fp[0],1);p8_small(&pole.p2.z.fp[0],1);
    avxpos4_g2_jac1 packed; p1_pack((uint64_t *)&packed,&pole,shape(),91);
    for (unsigned mode=0;mode<2;++mode) {
        avxpos4_g2_jac1 out;avxpos4_r52_g2_isogeny1(&out,&packed,mode);
        p8_oracle got;REQUIRE(p1_range((uint64_t *)&out,shape()) && p1_unpack(&got,(uint64_t *)&out,shape()) && blst_p2_is_inf(&got.p2));++stages;
    }
}
static void test_cofactor(void)
{
    mpz_t h;mpz_init_set_str(h,"bc69f08f2ee75b3584c6a0ea91b352888e2a8e9145ad7689986ff031508ffe1329c2f178731db956d82bf015d1212b02ec0ec69d7477c1ae954cbc06689f6a359894c0adebbf6b4e8020005aaa95551",16);
    for (unsigned trial=0;trial<12;++trial) {
        p8_oracle in,want;p8_seed(&in,2,13801+97*trial,1);
        if (trial%4==0) sg8_torsion(&in,2,13);
        if (trial%4==1) sg8_torsion(&in,2,23);
        if (trial%4==2) memset(&in,0,sizeof(in));
        sg8_slow_mul(&want,&in,2,h);blst_p2 old;h8_clear(&old,&in.p2);
        REQUIRE(blst_p2_is_equal(&want.p2,&old) && blst_p2_in_g2(&want.p2));
        avxpos4_g2_jac1 a,b;p1_pack((uint64_t *)&a,&in,shape(),0x10001+trial);
        avxpos4_r52_g2_clear_cofactor1(&b,&a);check(&b,&want.p2);
        avxpos4_r52_g2_clear_cofactor1(&a,&a);check(&a,&want.p2);
    }
    mpz_clear(h);
}
static void test_hashes(void)
{
    unsigned char msg[1100],aug[300],dst[1024];
    for (unsigned i=0;i<sizeof(msg);++i) msg[i]=(unsigned char)rng();
    for (unsigned i=0;i<sizeof(aug);++i) aug[i]=(unsigned char)rng();
    for (unsigned i=0;i<sizeof(dst);++i) dst[i]=(unsigned char)rng();
    const size_t lengths[]={0,1,31,32,33,63,64,65,127,128,129,255,256,257,1024};
    const size_t dsts[]={0,1,48,255,256,300,1024};
    for (unsigned trial=0;trial<105;++trial) {
        size_t len=lengths[trial%15],dlen=dsts[(trial/15)%7],alen=trial%3?trial:0;
        const unsigned char *mp=len?msg:NULL,*ap=alen?aug:NULL;
        blst_p2 now,old,scalar,eprime;
        avxpos4_g2_hash_to_eprime1(&eprime,mp,len,dst,dlen,ap,alen);REQUIRE(h8_isogenous_on_curve(&eprime));
        avxpos4_hash_to_g2_1x(&now,mp,len,dst,dlen,ap,alen);
        hash_to_g2_vec(&old,mp,len,dst,dlen,ap,alen);blst_hash_to_g2(&scalar,mp,len,dst,dlen,ap,alen);
        REQUIRE(blst_p2_is_equal(&now,&scalar) && blst_p2_is_equal(&now,&old) && blst_p2_in_g2(&now) && blst_p2_on_curve(&now));++hashes;
        for (unsigned mode=0;mode<3;++mode) {
            avxpos4_hash_to_g2_1x_mode(&now,mp,len,dst,dlen,ap,alen,mode);
            REQUIRE(blst_p2_is_equal(&now,&scalar) && blst_p2_in_g2(&now));++hashes;
        }
    }
    for (unsigned mask=0;mask<8;++mask) {
        const unsigned char *m=mask&1?NULL:msg,*a=mask&2?NULL:aug,*d=mask&4?NULL:dst;
        blst_p2 now,want;avxpos4_hash_to_g2_1x(&now,m,32,d,48,a,9);
        blst_hash_to_g2(&want,m,m?32:0,d,d?48:0,a,a?9:0);REQUIRE(blst_p2_is_equal(&now,&want));++hashes;
        for (unsigned mode=0;mode<3;++mode) {
            avxpos4_hash_to_g2_1x_mode(&now,m,32,d,48,a,9,mode);
            REQUIRE(blst_p2_is_equal(&now,&want));++hashes;
        }
    }
}
static void fp_hex(blst_fp *out,const char *hex)
{
    unsigned char raw[48];REQUIRE(strlen(hex)==96);
    for (unsigned i=0;i<48;++i) { unsigned byte;REQUIRE(sscanf(hex+2*i,"%2x",&byte)==1);raw[i]=(unsigned char)byte; }
    blst_fp_from_bendian(out,raw);
}
static void test_vectors(void)
{
    for (unsigned trial=0;trial<5;++trial) {
        const unsigned char *msg=(const unsigned char *)rfc_vectors[trial].msg;size_t len=strlen((const char *)msg);
        blst_p2 out;avxpos4_hash_to_g2_1x(&out,msg,len,(const unsigned char *)rfc_dst,strlen(rfc_dst),NULL,0);
        blst_p2_affine affine;blst_p2_to_affine(&affine,&out);
        for (unsigned c=0;c<4;++c) {
            blst_fp want;fp_hex(&want,rfc_vectors[trial].fp[12+c]);
            REQUIRE(!memcmp(&want,c<2?&affine.x.fp[c]:&affine.y.fp[c-2],sizeof(want)));
        }
        ++hashes;
        for (unsigned mode=0;mode<3;++mode) {
            blst_p2 candidate;avxpos4_hash_to_g2_1x_mode(&candidate,msg,len,(const unsigned char *)rfc_dst,strlen(rfc_dst),NULL,0,mode);
            REQUIRE(blst_p2_is_equal(&candidate,&out));++hashes;
        }
        for (unsigned input=0;input<2;++input) {
            blst_fp2 u;for (unsigned c=0;c<2;++c) fp_hex(&u.fp[c],rfc_vectors[trial].fp[input*2+c]);
            p8_oracle p;h8_swu(&p.p2,&u);avxpos4_g2_jac1 n;p1_pack((uint64_t *)&n,&p,shape(),3);
            avxpos4_r52_g2_isogeny1(&n,&n,1);REQUIRE(p1_unpack(&p,(uint64_t *)&n,shape()));blst_p2_to_affine(&affine,&p.p2);
            for (unsigned c=0;c<4;++c) {
                blst_fp want;fp_hex(&want,rfc_vectors[trial].fp[4+4*input+c]);
                REQUIRE(!memcmp(&want,c<2?&affine.x.fp[c]:&affine.y.fp[c-2],sizeof(want)));
            }
            ++stages;
        }
    }
}
static void test_memory(void)
{
    size_t page=(size_t)sysconf(_SC_PAGESIZE);
    unsigned char *m=mmap(NULL,6*page,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);REQUIRE(m!=MAP_FAILED);
    for (unsigned i=1;i<6;i+=2) REQUIRE(!mprotect(m+i*page,page,PROT_NONE));
    unsigned char *msg=m+page-33;memset(msg,0x5a,33);
    blst_p2 *out=(void *)(m+3*page-sizeof(*out)),want;
    avxpos4_hash_to_g2_1x(out,msg,33,NULL,0,NULL,0);blst_hash_to_g2(&want,msg,33,NULL,0,NULL,0);REQUIRE(blst_p2_is_equal(out,&want));++hashes;
    for (unsigned mode=0;mode<3;++mode) {
        avxpos4_hash_to_g2_1x_mode(out,msg,33,NULL,0,NULL,0,mode);
        REQUIRE(blst_p2_is_equal(out,&want));++hashes;
    }
    avxpos4_g2_jac1 *native=(void *)(m+5*page-sizeof(*native));p8_oracle p;p.p2=*out;
    p1_pack((uint64_t *)native,&p,shape(),91);h8_clear(&want,out);avxpos4_r52_g2_clear_cofactor1(native,native);check(native,&want);
    REQUIRE(!munmap(m,6*page));
}
int main(void)
{
    if (!avxpos4_cpu_supports_ifma()) return 77;
    test_stages();test_cofactor();test_hashes();test_vectors();test_memory();
    printf("PASS hash1: %u isogeny/cofactor stages, %u hashes vs scalar/R48/RFC; E-prime exceptions, pole, full curve/torsion, lazy fields, aliases and guards\n",stages,hashes);return 0;
}
