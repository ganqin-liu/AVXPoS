#include "avxpos4_verify.h"
#include "avxpos4_pairing.h"
#include "avxpos4_vms8.h"
#include "avxpos4_hash1.h"
#include "avxpos4_frontend1.h"
#include "avxpos4_frontend2.h"
#include "avxpos4_frontend4.h"
#include <string.h>
#include "generated/verify_data.h"

static int bytes_ok(const uint8_t *msg,size_t msg_len,const uint8_t *dst,size_t dst_len,
                    const uint8_t *aug,size_t aug_len)
{
    return (msg || !msg_len) && (dst || !dst_len) && (aug || !aug_len)
        && aug_len<=SIZE_MAX-msg_len;
}
static int pk_is_infinity(const blst_p1_affine *pk)
{
    uint64_t bits=0;
    for (unsigned i=0;i<6;++i) bits|=pk->x.l[i]|pk->y.l[i];
    return bits==0;
}
static int canonical(const blst_fp *a)
{
    for (unsigned i=6;i--;) {
        if (a->l[i]<verify_p384[i]) return 1;
        if (a->l[i]>verify_p384[i]) return 0;
    }
    return 0;
}
static BLST_ERROR check_pk(const blst_p1_affine *pk,int subgroup)
{
    if (!canonical(&pk->x)||!canonical(&pk->y)) return BLST_BAD_ENCODING;
    if (pk_is_infinity(pk)) return BLST_PK_IS_INFINITY;
    if (!blst_p1_affine_on_curve(pk)) return BLST_POINT_NOT_ON_CURVE;
    if (subgroup&&!avxpos4_p1_affine_groupcheck1(pk)) return BLST_POINT_NOT_IN_GROUP;
    return BLST_SUCCESS;
}
static BLST_ERROR check_signature(const blst_p2_affine *sig)
{
    for (unsigned i=0;i<2;++i)
        if (!canonical(&sig->x.fp[i])||!canonical(&sig->y.fp[i])) return BLST_BAD_ENCODING;
    if (!blst_p2_affine_on_curve(sig)) return BLST_POINT_NOT_ON_CURVE;
    /* The checked verification contract permits signature infinity for the
     * pairing equation; the strict finite-point frontend predicate does not. */
    if (!blst_p2_affine_is_inf(sig)&&!avxpos4_p2_affine_groupcheck1(sig))
        return BLST_POINT_NOT_IN_GROUP;
    return BLST_SUCCESS;
}
static uint64_t check_pk_batch(const blst_p1_affine *keys,size_t n)
{
    return n>=5?avxpos4_p1_affines_groupcheck_batch8(keys,n):
           n>=3?avxpos4_p1_affines_groupcheck_batch4(keys,n):
           n==2?avxpos4_p1_affines_groupcheck_batch2(keys,n):
                avxpos4_p1_affine_groupcheck1(keys);
}

BLST_ERROR avxpos4_single_verify_pk_in_g1(const blst_p1_affine *pk,
    const blst_p2_affine *signature,const uint8_t *msg,size_t msg_len,
    const uint8_t *dst,size_t dst_len,const uint8_t *aug,size_t aug_len)
{
    if (!pk || !signature || !bytes_ok(msg,msg_len,dst,dst_len,aug,aug_len)) return BLST_BAD_ENCODING;
    if (pk_is_infinity(pk)) return BLST_PK_IS_INFINITY;
    blst_p2 hash;
    blst_p2_affine q[2];
    blst_p1_affine p[2];
    avxpos4_hash_to_g2_1x(&hash,msg,msg_len,dst,dst_len,aug,aug_len);
    blst_p2_to_affine(&q[0],&hash);q[1]=*signature;
    /* Submitted R48 core_verify_pk_in_g1_v2: Q=[H,sig], P=[pk,G1]. */
    p[0]=*pk;p[1]=*blst_p1_affine_generator();
    return avxpos4_single_pairing_is_one(q,p)?BLST_SUCCESS:BLST_VERIFY_FAIL;
}

BLST_ERROR avxpos4_fast_aggregate_verify_pk_in_g1(
    const blst_p1_affine *public_keys,size_t n,const blst_p2_affine *signature,
    const uint8_t *msg,size_t msg_len,const uint8_t *dst,size_t dst_len,
    const uint8_t *aug,size_t aug_len)
{
    if (!signature || !bytes_ok(msg,msg_len,dst,dst_len,aug,aug_len)) return BLST_BAD_ENCODING;
    blst_p1_affine pk;
    if (!avxpos4_p1s_add_affine_r52(&pk,public_keys,n)) return BLST_BAD_ENCODING;
    return avxpos4_single_verify_pk_in_g1(&pk,signature,msg,msg_len,dst,dst_len,aug,aug_len);
}

BLST_ERROR avxpos4_single_verify_pk_in_g1_checked(const blst_p1_affine *pk,
    const blst_p2_affine *signature,const uint8_t *msg,size_t msg_len,
    const uint8_t *dst,size_t dst_len,const uint8_t *aug,size_t aug_len)
{
    if (!pk || !signature || !bytes_ok(msg,msg_len,dst,dst_len,aug,aug_len)) return BLST_BAD_ENCODING;
    BLST_ERROR error=check_pk(pk,1);
    if (error!=BLST_SUCCESS) return error;
    error=check_signature(signature);
    if (error!=BLST_SUCCESS) return error;
    return avxpos4_single_verify_pk_in_g1(pk,signature,msg,msg_len,dst,dst_len,aug,aug_len);
}

BLST_ERROR avxpos4_fast_aggregate_verify_pk_in_g1_checked(
    const blst_p1_affine *public_keys,size_t n,const blst_p2_affine *signature,
    const uint8_t *msg,size_t msg_len,const uint8_t *dst,size_t dst_len,
    const uint8_t *aug,size_t aug_len)
{
    if (!public_keys || !n || n>(size_t)PTRDIFF_MAX/sizeof(*public_keys) || !signature ||
        !bytes_ok(msg,msg_len,dst,dst_len,aug,aug_len)) return BLST_BAD_ENCODING;
    for (size_t pos=0;pos<n;) {
        size_t count=n-pos<8?n-pos:8;
        for (size_t j=0;j<count;++j) {
            BLST_ERROR error=check_pk(public_keys+pos+j,0);
            if (error!=BLST_SUCCESS) {
                /* Small old tails checked each member before the next key's
                 * encoding. Preserve that error precedence on malformed input. */
                if (count<5 && j && !check_pk_batch(public_keys+pos,j))
                    return BLST_POINT_NOT_IN_GROUP;
                return error;
            }
        }
        if (!check_pk_batch(public_keys+pos,count)) return BLST_POINT_NOT_IN_GROUP;
        pos+=count;
    }
    BLST_ERROR error=check_signature(signature);
    if (error!=BLST_SUCCESS) return error;
    return avxpos4_fast_aggregate_verify_pk_in_g1(public_keys,n,signature,msg,msg_len,dst,dst_len,aug,aug_len);
}
