#ifndef AVXPOS4_VMS8_FIXTURES_H
#define AVXPOS4_VMS8_FIXTURES_H
#include "blst.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#ifndef VMS8_FIXTURE_COUNT
#define VMS8_FIXTURE_COUNT 65
#endif
static const uint8_t vms8_dst[]="BLS_SIG_BLS12381G2_XMD:SHA-256_SSWU_RO_POP_";
typedef struct {
    blst_p1_affine pk[VMS8_FIXTURE_COUNT];
    uint8_t sig[VMS8_FIXTURE_COUNT][96],msg[VMS8_FIXTURE_COUNT][32],scalar[VMS8_FIXTURE_COUNT][8];
} vms8_fixtures;

static void vms8_make_fixtures(vms8_fixtures *out)
{
    for (unsigned i=0;i<VMS8_FIXTURE_COUNT;++i) {
        uint8_t ikm[32];blst_scalar sk;blst_p1 pk;blst_p2 hash,sig;
        for (unsigned j=0;j<32;++j) {
            ikm[j]=(uint8_t)(0x69+i*13+j*7);
            out->msg[i][j]=(uint8_t)(0x38+i*29+j*11);
        }
        blst_keygen(&sk,ikm,sizeof(ikm),NULL,0);
        blst_sk_to_pk_in_g1(&pk,&sk);blst_p1_to_affine(&out->pk[i],&pk);
        blst_hash_to_g2(&hash,out->msg[i],32,vms8_dst,sizeof(vms8_dst)-1,NULL,0);
        blst_sign_pk_in_g1(&sig,&hash,&sk);blst_p2_compress(out->sig[i],&sig);
        uint64_t scalar=UINT64_C(0x923adbc01872389b)^(UINT64_C(0x9e3779b97f4a7c15)*(i+1));
        if (i%9==0) scalar=1;
        if (i%9==1) scalar=UINT64_MAX;
        for (unsigned j=0;j<8;++j) out->scalar[i][j]=(uint8_t)(scalar>>(8*j));
    }
}

static blst_pairing *vms8_context(void)
{
    blst_pairing *ctx=malloc(blst_pairing_sizeof());
    if (!ctx) abort();
    blst_pairing_init(ctx,1,vms8_dst,sizeof(vms8_dst)-1);return ctx;
}
#endif
