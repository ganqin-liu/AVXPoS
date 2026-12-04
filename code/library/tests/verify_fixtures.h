#ifndef AVXPOS4_VERIFY_FIXTURES_H
#define AVXPOS4_VERIFY_FIXTURES_H
#include "blst.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define VERIFY_MAX_KEYS 1025
#define VERIFY_ROTATIONS 8
#define VERIFY_KEY_COUNT (VERIFY_MAX_KEYS+VERIFY_ROTATIONS-1)
static const uint8_t verify_dst[]="BLS_SIG_BLS12381G2_XMD:SHA-256_SSWU_RO_POP_";
typedef struct {
    blst_scalar sk[VERIFY_KEY_COUNT];
    blst_p1_affine pk[VERIFY_KEY_COUNT];
    uint8_t msg[VERIFY_ROTATIONS][32];
} verify_fixtures;

static inline void verify_make_fixtures(verify_fixtures *f)
{
    for (unsigned i=0;i<VERIFY_KEY_COUNT;++i) {
        uint8_t ikm[32];blst_p1 pk;
        for (unsigned j=0;j<32;++j) ikm[j]=(uint8_t)(0x53+17*j)^(uint8_t)(i>>((j%4)*8));
        blst_keygen(&f->sk[i],ikm,sizeof(ikm),NULL,0);
        blst_sk_to_pk_in_g1(&pk,&f->sk[i]);blst_p1_to_affine(&f->pk[i],&pk);
    }
    for (unsigned i=0;i<VERIFY_ROTATIONS;++i) for (unsigned j=0;j<32;++j)
        f->msg[i][j]=(uint8_t)(0x23+29*i+7*j);
}

/* Independent scalar BLST fixture: summing secret scalars creates the
 * aggregate signature without using either public-key aggregation backend. */
static inline void verify_sign(blst_p2_affine *out,const verify_fixtures *f,
    unsigned offset,size_t n,const uint8_t *msg,size_t msg_len,
    const uint8_t *dst,size_t dst_len,const uint8_t *aug,size_t aug_len)
{
    blst_fr sum={0},term;blst_scalar sk;blst_p2 hash,sig;
    for (size_t i=0;i<n;++i) {
        blst_fr_from_scalar(&term,&f->sk[offset+i]);
        blst_fr_add(&sum,&sum,&term);
    }
    blst_scalar_from_fr(&sk,&sum);
    blst_hash_to_g2(&hash,msg,msg_len,dst,dst_len,aug,aug_len);
    blst_sign_pk_in_g1(&sig,&hash,&sk);blst_p2_to_affine(out,&sig);
}

static inline void verify_blst_sum(blst_p1_affine *out,const blst_p1_affine *in,size_t n)
{
    blst_p1 sum={0},term;
    for (size_t i=0;i<n;++i) {
        blst_p1_from_affine(&term,in+i);
        if (blst_p1_is_equal(&sum,&term)) blst_p1_double(&sum,&sum);
        else blst_p1_add(&sum,&sum,&term);
    }
    blst_p1_to_affine(out,&sum);
}

#endif
