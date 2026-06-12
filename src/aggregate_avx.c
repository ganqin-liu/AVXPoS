#include "fp12_avx.h"
#include "batch_avx.h"
#include <stdlib.h>

// miller loop batch size
#ifndef N_MAX
#define N_MAX 8
#endif

#ifndef MLOOP_8XN_CHUNK
#define MLOOP_8XN_CHUNK 64
#endif

#ifndef SCALAR_MAX_BYTES
#define SCALAR_MAX_BYTES 64
#endif

// Union to hold the aggregated signature in either G1 or G2
typedef union
{
    POINTonE13 e1;
    POINTonE23 e2;
} AggregatedSignature;

// Main context for pairing operations.
// Stores the aggregated signature, current batch of points (Q, P), and the accumulated Miller loop result (GT).
typedef struct
{
    unsigned int ctrl;
    unsigned int nelems;
    const void *DST;
    size_t DST_len;
    vec384fp12 GT;
    AggregatedSignature AggrSign;
    POINTonE23_affine Q[N_MAX];
    POINTonE13_affine P[N_MAX];
} PAIRING;
enum
{
    AGGR_UNDEFINED = 0,
    AGGR_MIN_SIG = 1, // Minimal-signature-size variant (Sig in G1, PK in G2)
    AGGR_MIN_PK = 2,  // Minimal-pubkey-size variant (PK in G1, Sig in G2)
    AGGR_SIGN_SET = 0x10,
    AGGR_GT_SET = 0x20,
    AGGR_HASH_OR_ENCODE = 0x40
};
#define MIN_SIG_OR_PK (AGGR_MIN_SIG | AGGR_MIN_PK)
static const size_t sizeof_pairing = (sizeof(PAIRING) + 7) & ~(size_t)7;

static void load_active_fp_one(vec384 out)
{
    vec_copy(out, BLS12_381_Rx.p, sizeof(vec384));
}

static void load_active_fp2_one(vec384x out)
{
    load_active_fp_one(out[0]);
    vec_zero(out[1], sizeof(out[1]));
}

static void load_active_from_mont48_fp(vec384 out, const vec384 in)
{
    vec_copy(out, in, sizeof(vec384));
}

static void load_active_from_mont48_fp2(vec384x out, const vec384x in)
{
    vec_copy(out, in, sizeof(vec384x));
}

static void load_blst_mont_fp_one(vec384 out)
{
    vec_copy(out, BLS12_381_Rx.p, sizeof(vec384));
}

static void load_blst_mont_fp2_one(vec384x out)
{
    load_blst_mont_fp_one(out[0]);
    vec_zero(out[1], sizeof(out[1]));
}

static void blst_p1_from_affine_local(blst_p1 *out, const blst_p1_affine *in)
{
    vec384 one;

    vec_copy(&out->x, &in->x, sizeof(in->x));
    vec_copy(&out->y, &in->y, sizeof(in->y));
    load_blst_mont_fp_one(one);
    vec_select(&out->z, &in->x, one, sizeof(out->z),
               vec_is_zero(&in->x, sizeof(in->x)));
}

static void blst_p2_from_affine_local(blst_p2 *out, const blst_p2_affine *in)
{
    vec384x one;

    vec_copy(&out->x, &in->x, sizeof(in->x));
    vec_copy(&out->y, &in->y, sizeof(in->y));
    load_blst_mont_fp2_one(one);
    vec_select(&out->z, &in->x, one, sizeof(out->z),
               vec_is_zero(&in->x, sizeof(in->x)));
}

static void point_e13_from_affine(POINTonE13 *out, const POINTonE13_affine *in)
{
    vec384 one;

    load_active_from_mont48_fp(out->X, in->X);
    load_active_from_mont48_fp(out->Y, in->Y);
    load_active_fp_one(one);
    vec_select(out->Z, in->X, one, sizeof(out->Z),
               vec_is_zero(in->X, sizeof(in->X)));
}

static void point_e23_from_affine(POINTonE23 *out, const POINTonE23_affine *in)
{
    vec384x one;

    load_active_from_mont48_fp2(out->X, in->X);
    load_active_from_mont48_fp2(out->Y, in->Y);
    load_active_fp2_one(one);
    vec_select(out->Z, in->X, one, sizeof(out->Z),
               vec_is_zero(in->X, sizeof(in->X)));
}

static const void *pairing_get_dst(const PAIRING *ctx)
{
    return (uptr_t)ctx->DST == (uptr_t)42 ? (const byte *)ctx + sizeof_pairing
                                          : ctx->DST;
}

static void p1_affine_batch8_to_vec8x(pointe1_8x *out, const blst_p1_affine in[8])
{
    static const uint64_t one_active[NWORDS] = {ONE_MONT_P_R48};
    uint64_t zero_active[NWORDS] = {0};
    uint64_t x_active[8][NWORDS], y_active[8][NWORDS], z_active[8][NWORDS];
    int i, j;

    for (i = 0; i < 8; i++)
    {
        int is_inf = vec_is_zero(&in[i].x, sizeof(in[i].x)) &&
                     vec_is_zero(&in[i].y, sizeof(in[i].y));

        conv_u64_mont48_to_active_mpi(x_active[i], in[i].x.l);
        conv_u64_mont48_to_active_mpi(y_active[i], in[i].y.l);
        vec_copy(z_active[i], is_inf ? zero_active : one_active, sizeof(z_active[i]));
    }

    for (j = 0; j < NWORDS; j++)
    {
        out->x[j] = VSET(x_active[7][j], x_active[6][j], x_active[5][j], x_active[4][j],
                         x_active[3][j], x_active[2][j], x_active[1][j], x_active[0][j]);
        out->y[j] = VSET(y_active[7][j], y_active[6][j], y_active[5][j], y_active[4][j],
                         y_active[3][j], y_active[2][j], y_active[1][j], y_active[0][j]);
        out->z[j] = VSET(z_active[7][j], z_active[6][j], z_active[5][j], z_active[4][j],
                         z_active[3][j], z_active[2][j], z_active[1][j], z_active[0][j]);
    }
}

static void p2_affine_batch8_to_vec8x(pointe2_8x *out, const blst_p2_affine in[8])
{
    static const uint64_t one_active[NWORDS] = {ONE_MONT_P_R48};
    uint64_t zero_active[NWORDS] = {0};
    uint64_t x0_active[8][NWORDS], x1_active[8][NWORDS];
    uint64_t y0_active[8][NWORDS], y1_active[8][NWORDS];
    uint64_t z0_active[8][NWORDS], z1_active[8][NWORDS];
    int i, j;

    for (i = 0; i < 8; i++)
    {
        int is_inf = vec_is_zero(&in[i].x, sizeof(in[i].x)) &&
                     vec_is_zero(&in[i].y, sizeof(in[i].y));

        conv_u64_mont48_to_active_mpi(x0_active[i], in[i].x.fp[0].l);
        conv_u64_mont48_to_active_mpi(x1_active[i], in[i].x.fp[1].l);
        conv_u64_mont48_to_active_mpi(y0_active[i], in[i].y.fp[0].l);
        conv_u64_mont48_to_active_mpi(y1_active[i], in[i].y.fp[1].l);

        if (is_inf)
        {
            vec_copy(z0_active[i], zero_active, sizeof(z0_active[i]));
            vec_copy(z1_active[i], zero_active, sizeof(z1_active[i]));
        }
        else
        {
            vec_copy(z0_active[i], one_active, sizeof(z0_active[i]));
            vec_copy(z1_active[i], zero_active, sizeof(z1_active[i]));
        }
    }

    for (j = 0; j < NWORDS; j++)
    {
        out->x[0][j] = VSET(x0_active[7][j], x0_active[6][j], x0_active[5][j], x0_active[4][j],
                            x0_active[3][j], x0_active[2][j], x0_active[1][j], x0_active[0][j]);
        out->x[1][j] = VSET(x1_active[7][j], x1_active[6][j], x1_active[5][j], x1_active[4][j],
                            x1_active[3][j], x1_active[2][j], x1_active[1][j], x1_active[0][j]);
        out->y[0][j] = VSET(y0_active[7][j], y0_active[6][j], y0_active[5][j], y0_active[4][j],
                            y0_active[3][j], y0_active[2][j], y0_active[1][j], y0_active[0][j]);
        out->y[1][j] = VSET(y1_active[7][j], y1_active[6][j], y1_active[5][j], y1_active[4][j],
                            y1_active[3][j], y1_active[2][j], y1_active[1][j], y1_active[0][j]);
        out->z[0][j] = VSET(z0_active[7][j], z0_active[6][j], z0_active[5][j], z0_active[4][j],
                            z0_active[3][j], z0_active[2][j], z0_active[1][j], z0_active[0][j]);
        out->z[1][j] = VSET(z1_active[7][j], z1_active[6][j], z1_active[5][j], z1_active[4][j],
                            z1_active[3][j], z1_active[2][j], z1_active[1][j], z1_active[0][j]);
    }
}

static void p2_affine_batch8_to_jacobian(blst_p2 out[8], const blst_p2_affine in[8])
{
    int i;

    for (i = 0; i < 8; i++)
        blst_p2_from_affine_local(&out[i], &in[i]);
}

static void p2_affine_batch4_to_jacobian(blst_p2 out[4], const blst_p2_affine in[4])
{
    int i;

    for (i = 0; i < 4; i++)
        blst_p2_from_affine_local(&out[i], &in[i]);
}

static void p2_affine_batch2_to_jacobian(blst_p2 out[2], const blst_p2_affine in[2])
{
    int i;

    for (i = 0; i < 2; i++)
        blst_p2_from_affine_local(&out[i], &in[i]);
}

static void p1_affine_batch4_to_jacobian(blst_p1 out[4], const blst_p1_affine in[4])
{
    int i;

    for (i = 0; i < 4; i++)
        blst_p1_from_affine_local(&out[i], &in[i]);
}

static void p1_affine_batch2_to_jacobian(blst_p1 out[2], const blst_p1_affine in[2])
{
    int i;

    for (i = 0; i < 2; i++)
        blst_p1_from_affine_local(&out[i], &in[i]);
}

static bool_t groupcheck_g2_affines_batch8(const POINTonE23_affine in[8])
{
    pointe2_8x vin;
    __mmask8 subgroup_mask;
    __mmask8 inf_mask;

    p2_affine_batch8_to_vec8x(&vin, in);
    subgroup_mask = subgroup_test_g2_pointe2_v8x(&vin);
    inf_mask = pointe2_v8x_is_inf_mask(&vin);
    return (bool_t)((subgroup_mask & (__mmask8)(~inf_mask)) == 0xFF);
}

static bool_t groupcheck_g1_affines_batch8(const POINTonE13_affine in[8])
{
    pointe1_8x vin;
    __mmask8 subgroup_mask;
    __mmask8 inf_mask;

    p1_affine_batch8_to_vec8x(&vin, in);
    subgroup_mask = subgroup_test_g1_pointe1_v8x(&vin);
    inf_mask = pointe1_v8x_is_inf_mask(&vin);
    return (bool_t)((subgroup_mask & (__mmask8)(~inf_mask)) == 0xFF);
}

static bool_t mask_all_set_u8(const uint8_t *mask, size_t n)
{
    size_t i;

    for (i = 0; i < n; i++) {
        if (mask[i] == 0)
            return 0;
    }
    return 1;
}

static bool_t groupcheck_g1_affines_batch4(const POINTonE13_affine in[4])
{
    blst_p1 p[4];
    uint8_t out_mask[4];

    p1_affine_batch4_to_jacobian(p, (const blst_p1_affine *)in);
    return groupcheck_g1_4x(p, out_mask) && mask_all_set_u8(out_mask, 4);
}

static bool_t groupcheck_g1_affines_batch2(const POINTonE13_affine in[2])
{
    blst_p1 p[2];
    uint8_t out_mask[2];

    p1_affine_batch2_to_jacobian(p, (const blst_p1_affine *)in);
    return groupcheck_g1_2x(p, out_mask) && mask_all_set_u8(out_mask, 2);
}

static bool_t groupcheck_g2_affines_batch4(const POINTonE23_affine in[4])
{
    blst_p2 p[4];
    uint8_t out_mask[4];

    p2_affine_batch4_to_jacobian(p, (const blst_p2_affine *)in);
    return groupcheck_g2_4x(p, out_mask) && mask_all_set_u8(out_mask, 4);
}

static bool_t groupcheck_g2_affines_batch2(const POINTonE23_affine in[2])
{
    blst_p2 p[2];
    uint8_t out_mask[2];

    p2_affine_batch2_to_jacobian(p, (const blst_p2_affine *)in);
    return groupcheck_g2_2x(p, out_mask) && mask_all_set_u8(out_mask, 2);
}

/*
 * Prysm main path:
 *   signature.go:AggregateCompressedSignatures / AggregateSignatures
 *   -> aggregate_avx_enabled.go P2 aggregate helpers with groupcheck=true
 *   -> avxbridge.P2AffinesGroupcheckBatch8
 *   -> bridge.c:avx_p2_affines_groupcheck_batch8.
 */
bool_t p2_affines_groupcheck_batch8_vec(const blst_p2_affine *in, size_t n)
{
    size_t i;

    if (in == NULL || n == 0 || n > 8)
        return 0;
    if (n == 8)
        return groupcheck_g2_affines_batch8((const POINTonE23_affine *)in);
    if (n == 4)
        return groupcheck_g2_affines_batch4((const POINTonE23_affine *)in);
    if (n == 2)
        return groupcheck_g2_affines_batch2((const POINTonE23_affine *)in);

    for (i = 0; i < n; i++)
    {
        blst_p2 tmp;
        blst_p2_from_affine_local(&tmp, in + i);
        if (!groupcheck_g2_vec(&tmp))
            return 0;
    }
    return 1;
}

/*
 * Prysm main path:
 *   public_key.go:AggregatePublicKeys / AggregateMultiplePubkeys
 *   -> aggregate_avx_enabled.go P1 aggregate helpers with groupcheck=true
 *   -> avxbridge.P1AffinesGroupcheckBatch8
 *   -> bridge.c:avx_p1_affines_groupcheck_batch8.
 */
bool_t p1_affines_groupcheck_batch8_vec(const blst_p1_affine *in, size_t n)
{
    size_t i;

    if (in == NULL || n == 0 || n > 8)
        return 0;
    if (n == 8)
        return groupcheck_g1_affines_batch8((const POINTonE13_affine *)in);
    if (n == 4)
        return groupcheck_g1_affines_batch4((const POINTonE13_affine *)in);
    if (n == 2)
        return groupcheck_g1_affines_batch2((const POINTonE13_affine *)in);

    for (i = 0; i < n; i++)
    {
        blst_p1 tmp;
        blst_p1_from_affine_local(&tmp, in + i);
        if (!groupcheck_g1_vec(&tmp))
            return 0;
    }
    return 1;
}

static inline void scalar_mul_p1_single(POINTonE13 *out, const POINTonE13 *in,
                                        const byte *scalar, size_t nbits)
{
    if (scalar == NULL || nbits == 0)
    {
        vec_copy(out, in, sizeof(*out));
        return;
    }

    blst_p1_mult((blst_p1 *)out, (const blst_p1 *)in, scalar, nbits);
}

static inline void scalar_mul_p2_single(POINTonE23 *out, const POINTonE23 *in,
                                        const byte *scalar, size_t nbits)
{
    if (scalar == NULL || nbits == 0)
    {
        vec_copy(out, in, sizeof(*out));
        return;
    }

    blst_p2_mult((blst_p2 *)out, (const blst_p2 *)in, scalar, nbits);
}

static void PAIRING_Commit(PAIRING *ctx);
static void p1_batch8_to_affine(blst_p1_affine out[8], const blst_p1 in[8]);
static void scalar_mul_p1_affine_batch8_to_jacobian(blst_p1 out[8],
                                                    const blst_p1_affine in[8],
                                                    const byte *const scalars[8],
                                                    size_t nbits);
static void scalar_mul_p1_affine_batch4_to_jacobian(blst_p1 out[4],
                                                    const blst_p1_affine in[4],
                                                    const byte *const scalars[4],
                                                    size_t nbits);
static void scalar_mul_p1_affine_batch2_to_jacobian(blst_p1 out[2],
                                                    const blst_p1_affine in[2],
                                                    const byte *const scalars[2],
                                                    size_t nbits);

static void scalar_mul_p1_affine_batch4(blst_p1_affine out[4],
                                        const blst_p1_affine in[4],
                                        const byte *const scalars[4],
                                        size_t nbits);
static void scalar_mul_p2_affine_batch4_to_jacobian(blst_p2 out[4],
                                                    const blst_p2_affine in[4],
                                                    const byte *const scalars[4],
                                                    size_t nbits);

static void scalar_mul_p1_batch8(blst_p1 io[8], const byte *const scalars[8], size_t nbits)
{
    pointe1_8x vin, vout;

    blstp1_8x_to_vec8x(&vin, (const blst_p1_8x *)io);
    pointe1_v8x_mult_w5(&vout, &vin, scalars, nbits);
    vec8x_to_blstp1_8x((blst_p1_8x *)io, &vout);
}

static void scalar_mul_p1_affine_batch8(blst_p1_affine out[8],
                                        const blst_p1_affine in[8],
                                        const byte *const scalars[8],
                                        size_t nbits)
{
    blst_p1 jac[8];

    scalar_mul_p1_affine_batch8_to_jacobian(jac, in, scalars, nbits);
    p1_batch8_to_affine(out, jac);
}

static void scalar_mul_p1_affine_batch8_to_jacobian(blst_p1 out[8],
                                                    const blst_p1_affine in[8],
                                                    const byte *const scalars[8],
                                                    size_t nbits)
{
    pointe1_8x vin, vout;

    if (nbits == 0)
    {
        for (size_t i = 0; i < 8; i++)
            blst_p1_from_affine_local(out + i, in + i);
        return;
    }

    p1_affine_batch8_to_vec8x(&vin, in);
    pointe1_v8x_mult_w5(&vout, &vin, scalars, nbits);
    vec8x_to_blstp1_8x((blst_p1_8x *)out, &vout);
}

static void scalar_mul_p2_affine_batch8_to_jacobian(blst_p2 out[8],
                                                    const blst_p2_affine in[8],
                                                    const byte *const scalars[8],
                                                    size_t nbits)
{
    pointe2_8x vin, vout;

    if (nbits == 0)
    {
        p2_affine_batch8_to_jacobian(out, in);
        return;
    }

    p2_affine_batch8_to_vec8x(&vin, in);
    pointe2_v8x_mult_w5(&vout, &vin, scalars, nbits);
    vec8x_to_blstp2_8x((blst_p2_8x *)out, &vout);
}

static void scalar_mul_p1_affine_batch4(blst_p1_affine out[4],
                                        const blst_p1_affine in[4],
                                        const byte *const scalars[4],
                                        size_t nbits)
{
    blst_p1 jac[4];

    scalar_mul_p1_affine_batch4_to_jacobian(jac, in, scalars, nbits);
    for (size_t i = 0; i < 4; i++)
        blst_p1_to_affine(out + i, jac + i);
}

static void scalar_mul_p1_affine_batch4_to_jacobian(blst_p1 out[4],
                                                    const blst_p1_affine in[4],
                                                    const byte *const scalars[4],
                                                    size_t nbits)
{
    pointe1_4x vin, vout;

    if (nbits == 0)
    {
        p1_affine_batch4_to_jacobian(out, in);
        return;
    }

    p1_affine_batch4_to_jacobian(out, in);
    p1_4x_to_vec8x1(vin.xy, vin.zz, (const blst_p1_4x *)out);
    pointe1_4x_mult_w5(&vout, &vin, scalars, nbits);
    vec8x1_to_p1_4x((blst_p1_4x *)out, vout.xy, vout.zz);
}

static void scalar_mul_p1_affine_batch2(blst_p1_affine out[2],
                                        const blst_p1_affine in[2],
                                        const byte *const scalars[2],
                                        size_t nbits)
{
    blst_p1 jac[2];

    scalar_mul_p1_affine_batch2_to_jacobian(jac, in, scalars, nbits);
    for (size_t i = 0; i < 2; i++)
        blst_p1_to_affine(out + i, jac + i);
}

static void scalar_mul_p1_affine_batch2_to_jacobian(blst_p1 out[2],
                                                    const blst_p1_affine in[2],
                                                    const byte *const scalars[2],
                                                    size_t nbits)
{
    pointe1_2x vin, vout;

    if (nbits == 0)
    {
        p1_affine_batch2_to_jacobian(out, in);
        return;
    }

    p1_affine_batch2_to_jacobian(out, in);
    p1_2x_to_vec4x2(vin.xy, vin.zz, (const blst_p1_2x *)out);
    pointe1_2x_mult_w5(&vout, &vin, scalars, nbits);
    vec4x2_to_p1_2x((blst_p1_2x *)out, vout.xy, vout.zz);
}

static void scalar_mul_p2_affine_batch4_to_jacobian(blst_p2 out[4],
                                                    const blst_p2_affine in[4],
                                                    const byte *const scalars[4],
                                                    size_t nbits)
{
    pointe2_4x vin, vout;

    if (nbits == 0)
    {
        p2_affine_batch4_to_jacobian(out, in);
        return;
    }

    p2_affine_batch4_to_jacobian(out, in);
    p2_4x_to_vec4x2x1(vin.x, vin.y, vin.z, (const blst_p2_4x *)out);
    pointe2_4x_mult_w5(&vout, &vin, scalars, nbits);
    vec4x2x1_to_p2_4x((blst_p2_4x *)out, vout.x, vout.y, vout.z);
}

static void scalar_mul_p2_affine_batch2_to_jacobian(blst_p2 out[2],
                                                    const blst_p2_affine in[2],
                                                    const byte *const scalars[2],
                                                    size_t nbits)
{
    pointe2_2x vin, vout;

    if (nbits == 0)
    {
        p2_affine_batch2_to_jacobian(out, in);
        return;
    }

    p2_affine_batch2_to_jacobian(out, in);
    p2_2x_to_vec4x2x1(vin.xy, vin.zz, (const blst_p2_2x *)out);
    pointe2_2x_mult_w5(&vout, &vin, scalars, nbits);
    vec4x2x1_to_p2_2x((blst_p2_2x *)out, vout.xy, vout.zz);
}

static inline void p1_add_assign_dadd(POINTonE13 *acc, const POINTonE13 *addend)
{
    pointe1_2x2w vacc, vadd;

    p1_to_vec2x2(vacc.xy, vacc.zz, (const blst_p1 *)acc);
    p1_to_vec2x2(vadd.xy, vadd.zz, (const blst_p1 *)addend);
    pointe1_dadd_v1(&vacc, &vacc, &vadd);
    vec2x2_to_p1((blst_p1 *)acc, vacc.xy, vacc.zz);
}

static inline void p2_add_assign_dadd(POINTonE23 *acc, const POINTonE23 *addend)
{
    pointe2_2x2x2w vacc, vadd;

    p2_to_vec2x2x2(vacc.xy, vacc.zz, (const blst_p2 *)acc);
    p2_to_vec2x2x2(vadd.xy, vadd.zz, (const blst_p2 *)addend);
    pointe2_dadd_v3(&vacc, &vacc, &vadd);
    vec2x2x2_to_p2((blst_p2 *)acc, vacc.xy, vacc.zz);
}

static inline void p2_sum_jacobian_dadd(POINTonE23 *out, const POINTonE23 *in, size_t n)
{
    pointe2_2x2x2w vacc, vtmp;
    size_t i;

    p2_to_vec2x2x2(vacc.xy, vacc.zz, (const blst_p2 *)&in[0]);
    for (i = 1; i < n; i++)
    {
        p2_to_vec2x2x2(vtmp.xy, vtmp.zz, (const blst_p2 *)&in[i]);
        pointe2_dadd_v3(&vacc, &vacc, &vtmp);
    }
    vec2x2x2_to_p2((blst_p2 *)out, vacc.xy, vacc.zz);
}

/* Batch normalize 8 Jacobian points to affine using blst multi-point APIs. */
static void p1_batch8_to_affine(blst_p1_affine out[8], const blst_p1 in[8])
{
    const blst_p1 *points[8];
    int i;
    for (i = 0; i < 8; i++)
        points[i] = &in[i];
    blst_p1s_to_affine(out, points, 8);
}

/* Batch normalize 8 Jacobian points to affine using blst multi-point APIs. */
static void p2_batch8_to_affine(blst_p2_affine out[8], const blst_p2 in[8])
{
    const blst_p2 *points[8];
    int i;
    for (i = 0; i < 8; i++)
        points[i] = &in[i];
    blst_p2s_to_affine(out, points, 8);
}

static BLST_ERROR normalize_scalars_batch8(const byte *const scalar_in[8],
                                           const size_t nbits_in[8],
                                           byte scalar_buf[8][SCALAR_MAX_BYTES],
                                           const byte *scalar_ptrs[8],
                                           size_t *max_bits_out)
{
    size_t max_bits = 0;
    size_t i;
    int all_64bit = 1;

    if (scalar_in == NULL || nbits_in == NULL)
    {
        *max_bits_out = 0;
        return BLST_SUCCESS;
    }

    for (i = 0; i < 8; i++)
    {
        if (nbits_in[i] != 64)
        {
            all_64bit = 0;
            break;
        }
    }
    if (all_64bit)
    {
        for (i = 0; i < 8; i++)
        {
            if (scalar_in[i] != NULL)
            {
                scalar_ptrs[i] = scalar_in[i];
            }
            else
            {
                memset(scalar_buf[i], 0, 8);
                scalar_buf[i][0] = 1;
                scalar_ptrs[i] = scalar_buf[i];
            }
        }
        *max_bits_out = 64;
        return BLST_SUCCESS;
    }

    for (i = 0; i < 8; i++)
    {
        size_t bits = nbits_in[i];
        size_t nbytes;

        memset(scalar_buf[i], 0, SCALAR_MAX_BYTES);
        if (scalar_in[i] == NULL || bits == 0)
        {
            scalar_buf[i][0] = 1;
            scalar_ptrs[i] = scalar_buf[i];
            if (max_bits < 1)
                max_bits = 1;
            continue;
        }

        if (bits > SCALAR_MAX_BYTES * 8)
            return BLST_BAD_SCALAR;

        nbytes = (bits + 7) / 8;
        memcpy(scalar_buf[i], scalar_in[i], nbytes);
        if ((bits & 7) != 0)
            scalar_buf[i][nbytes - 1] &= (byte)((1u << (bits & 7)) - 1u);

        scalar_ptrs[i] = scalar_buf[i];
        if (max_bits < bits)
            max_bits = bits;
    }

    *max_bits_out = max_bits;
    return BLST_SUCCESS;
}

/*
 * Prysm main path:
 *   AggregateVerify / MultipleSignatureVerification range workers
 *   accumulate each 8/4/2/1 Miller result here before bridge.c commits
 *   and merges pairing contexts.
 */
static void pairing_accumulate_gt(PAIRING *ctx, const vec384fp12 addend)
{
    if (ctx->ctrl & AGGR_GT_SET)
        mul_fp12(ctx->GT, ctx->GT, addend);
    else
    {
        vec_copy(ctx->GT, addend, sizeof(ctx->GT));
        ctx->ctrl |= AGGR_GT_SET;
    }
}

void miller_loop_mav_scheduled_vec(vec384fp12 ret,
                                   const POINTonE23_affine *Q,
                                   const POINTonE13_affine *P,
                                   size_t n)
{
    if (n == 0)
    {
        vec_copy(ret, BLS12_381_Rx.p12, sizeof(vec384fp12));
        return;
    }

    vec384fp12 a, b;

    switch (n)
    {
    case 1:
    case 2:
    case 3:
        miller_loop_n_vec(ret, Q, P, n);
        break;
    case 4:
        miller_loop_n_4x(ret, Q, P);
        break;
    case 5:
        miller_loop_n_4x(a, Q, P);
        miller_loop_n_vec(b, Q + 4, P + 4, 1);
        mul_fp12_vector(ret, a, b);
        break;
    case 6:
        miller_loop_batch2xn_vec(ret, Q, P, 3);
        break;
    case 7:
        miller_loop_4xn_4x_padded(ret, Q, P, 7);
        break;
    case 8:
        miller_loop_batch4xn_vec(ret, Q, P, 2);
        break;
    case 9:
        miller_loop_batch4xn_vec(a, Q, P, 2);
        miller_loop_n_vec(b, Q + 8, P + 8, 1);
        mul_fp12_vector(ret, a, b);
        break;
    case 10:
    case 11:
    case 12:
        miller_loop_4xn_4x_padded(ret, Q, P, n);
        break;
    case 13:
        miller_loop_batch4xn_vec(a, Q, P, 3);
        miller_loop_n_vec(b, Q + 12, P + 12, 1);
        mul_fp12_vector(ret, a, b);
        break;
    case 14:
    case 15:
    case 16:
        miller_loop_8xn_8x_padded(ret, Q, P, n);
        break;
    default:
        miller_loop_8xn_8x_padded(ret, Q, P, n);
        break;
    }
}

/*
 * Prysm main path:
 *   Tail batches that are not handled by the 8xn streaming path land here
 *   through pairing_absorb_affines / PAIRING_Commit.
 */
static void pairing_run_miller_and_accumulate(PAIRING *ctx,
                                              const POINTonE23_affine *Q,
                                              const POINTonE13_affine *P,
                                              size_t n)
{
    vec384fp12 GT;

    if (n == 0)
        return;

    if (n == 8)
        miller_loop_n_8x(GT, Q, P);
    else if (n == 4)
        miller_loop_n_4x(GT, Q, P);
    else if (n == 2)
        miller_loop_2x(GT, Q, P);
    else
        miller_loop_n_vec(GT, Q, P, n);

    pairing_accumulate_gt(ctx, GT);
}

/*
 * Prysm main path:
 *   bridge.c:avx_pairing_chk_n_aggr_pk_in_g1_range_ctx and
 *   bridge.c:avx_pairing_chk_n_mul_n_aggr_pk_in_g1_range_ctx
 *   -> *_mloop_n_msg32* entry points
 *   -> this function. n<=16 follows the measured MAV schedule table;
 *      n>16 reuses the padded 8xn streaming path.
 */
static BLST_ERROR pairing_accumulate_miller_8xn(PAIRING *ctx,
                                                const POINTonE23_affine *Q,
                                                const POINTonE13_affine *P,
                                                size_t n)
{
    vec384fp12 GT;

    if (n == 0)
        return BLST_SUCCESS;

    miller_loop_mav_scheduled_vec(GT, Q, P, n);
    pairing_accumulate_gt(ctx, GT);
    return BLST_SUCCESS;
}

/*
 * Prysm main path:
 *   Scalar/tail aggregate calls append affine (Q, P) terms here; full buffers
 *   are consumed by pairing_run_miller_and_accumulate.
 */
static void pairing_absorb_affines(PAIRING *ctx,
                                   const POINTonE23_affine *Q,
                                   const POINTonE13_affine *P,
                                   size_t n)
{
    size_t off = 0;

    while (off < n)
    {
        unsigned int used = ctx->nelems;
        size_t take = N_MAX - used;

        if (take > n - off)
            take = n - off;

        vec_copy(ctx->Q + used, Q + off, take * sizeof(ctx->Q[0]));
        vec_copy(ctx->P + used, P + off, take * sizeof(ctx->P[0]));
        used += (unsigned int)take;
        off += take;

        if (used == N_MAX)
        {
            pairing_run_miller_and_accumulate(ctx, ctx->Q, ctx->P, N_MAX);
            used = 0;
        }

        ctx->nelems = used;
    }
}

/*
 * Core function to aggregate Public Keys in G2 (Min-Sig variant).
 * This accumulates the signature and queues the (PK, H(msg)) pair for the pairing calculation.
 */
static BLST_ERROR PAIRING_Aggregate_PK_in_G2_vec(PAIRING *ctx,
                                                 const POINTonE23_affine *PK,
                                                 size_t pk_groupcheck,
                                                 const POINTonE13_affine *sig,
                                                 size_t sig_groupcheck,
                                                 const byte *scalar, size_t nbits,
                                                 const void *msg, size_t msg_len,
                                                 const void *aug, size_t aug_len)
{
    pointe1_2x2w p1, p2;
    if (ctx->ctrl & AGGR_MIN_PK)
        return BLST_AGGR_TYPE_MISMATCH;

    ctx->ctrl |= AGGR_MIN_SIG;

    if (sig != NULL && !vec_is_zero(sig, sizeof(*sig)))
    {
        POINTonE13 *S = &ctx->AggrSign.e1;
        POINTonE13 P[1];

        blst_p1_from_affine_local((blst_p1 *)P, (const blst_p1_affine *)sig);

        if (sig_groupcheck && !groupcheck_g1_vec((blst_p1 *)P))
            return BLST_POINT_NOT_IN_GROUP;

        if (ctx->ctrl & AGGR_SIGN_SET)
        {
            if (nbits != 0 && scalar != NULL)
            {
                p1_to_vec2x2(p1.xy, p1.zz, (const blst_p1 *)P);
                p1_to_vec2x2(p2.xy, p2.zz, (const blst_p1 *)S);
                pointe1_mult_w5_vec(&p1, &p1, scalar, nbits);
                pointe1_dadd_v1(&p2, &p1, &p2);
                vec2x2_to_p1((blst_p1 *)S, p2.xy, p2.zz);
            }
            else
            {
                p1_add_assign_dadd(S, P);
            }
        }
        else
        {
            ctx->ctrl |= AGGR_SIGN_SET;
            if (nbits != 0 && scalar != NULL)
            {
                p1_to_vec2x2(p1.xy, p1.zz, (const blst_p1 *)P);
                pointe1_mult_w5_vec(&p2, &p1, scalar, nbits);
                vec2x2_to_p1((blst_p1 *)S, p2.xy, p2.zz);
            }
            else
            {
                vec_copy(S, P, sizeof(P));
            }
        }
    }

    if (PK != NULL)
    {
        unsigned int n;
        POINTonE13 H[1];
        const void *DST = blst_pairing_get_dst(ctx);

        if (vec_is_zero(PK, sizeof(*PK)))
            return BLST_PK_IS_INFINITY;

        if (pk_groupcheck)
        {
            POINTonE23 P[1];

            blst_p2_from_affine_local((blst_p2 *)P, (const blst_p2_affine *)PK);
            if (!groupcheck_g2_vec((blst_p2 *)P))
                return BLST_POINT_NOT_IN_GROUP;
        }

        if (ctx->ctrl & AGGR_HASH_OR_ENCODE)
            hash_to_g1_vec(H, msg, msg_len, DST, ctx->DST_len, aug, aug_len);
        else
            encode_to_g1_vec(H, msg, msg_len, DST, ctx->DST_len, aug, aug_len);

        if (nbits != 0 && scalar != NULL)
        {
            p1_to_vec2x2(p1.xy, p1.zz, (const blst_p1 *)H);
            pointe1_mult_w5_vec(&p1, &p1, scalar, nbits);
            vec2x2_to_p1((blst_p1 *)H, p1.xy, p1.zz);
        }

        blst_p1_to_affine((blst_p1_affine *)H, (const blst_p1 *)H);

        n = ctx->nelems;
        vec_copy(ctx->Q + n, PK, sizeof(POINTonE23_affine));
        vec_copy(ctx->P + n, H, sizeof(POINTonE13_affine));

        if (++n == N_MAX)
        {
            pairing_run_miller_and_accumulate(ctx, ctx->Q, ctx->P, n);
            n = 0;
        }
        ctx->nelems = n;
    }

    return BLST_SUCCESS;
}

// Wrapper functions for specific use cases
BLST_ERROR pairing_chk_n_aggr_pk_in_g2_vec(blst_pairing *ctx,
                                                const blst_p2_affine *PK,
                                                size_t pk_grpchk,
                                                const blst_p1_affine *signature,
                                                size_t sig_grpchk,
                                                const void *msg, size_t msg_len,
                                                const void *aug, size_t aug_len)
{
    return PAIRING_Aggregate_PK_in_G2_vec(ctx, PK, pk_grpchk, signature, sig_grpchk,
                                          NULL, 0, msg, msg_len, aug, aug_len);
}

BLST_ERROR pairing_chk_n_mul_n_aggr_pk_in_g2_vec(blst_pairing *ctx,
                                                      const blst_p2_affine *PK,
                                                      size_t pk_grpchk,
                                                      const blst_p1_affine *sig,
                                                      size_t sig_grpchk,
                                                      const byte *scalar,
                                                      size_t nbits,
                                                      const void *msg,
                                                      size_t msg_len,
                                                      const void *aug,
                                                      size_t aug_len)
{
    return PAIRING_Aggregate_PK_in_G2_vec(ctx, PK, pk_grpchk, sig, sig_grpchk,
                                          scalar, nbits,
                                          msg, msg_len, aug, aug_len);
}
/*
 * Core function to aggregate Public Keys in G1 (Min-PK variant).
 * Symmetric to the G2 version above, but swaps G1/G2 roles for PK and Signature.
 */
/*
 * Prysm main path:
 *   bridge.c:avx_pairing_set_sig_in_g1_ctx attaches aggregate signatures.
 *   Tail fallback calls from bridge.c:*_vec_ctx also enter here for single
 *   PK/message/signature terms.
 */
static BLST_ERROR PAIRING_Aggregate_PK_in_G1_vec(PAIRING *ctx,
                                                 const POINTonE13_affine *PK,
                                                 size_t pk_groupcheck,
                                                 const POINTonE23_affine *sig,
                                                 size_t sig_groupcheck,
                                                 const byte *scalar, size_t nbits,
                                                 const void *msg, size_t msg_len,
                                                 const void *aug, size_t aug_len)
{
    pointe1_2x2w p1;
    pointe2_2x2x2w pp1, pp2;
    if (ctx->ctrl & AGGR_MIN_SIG)
        return BLST_AGGR_TYPE_MISMATCH;

    ctx->ctrl |= AGGR_MIN_PK;

    if (sig != NULL && !vec_is_zero(sig, sizeof(*sig)))
    {
        POINTonE23 *S = &ctx->AggrSign.e2;
        POINTonE23 P[1];

        blst_p2_from_affine_local((blst_p2 *)P, (const blst_p2_affine *)sig);

        if (sig_groupcheck && !groupcheck_g2_vec((blst_p2 *)P))
            return BLST_POINT_NOT_IN_GROUP;

        if (ctx->ctrl & AGGR_SIGN_SET)
        {
            if (nbits != 0 && scalar != NULL)
            {
                p2_to_vec2x2x2(pp1.xy, pp1.zz, (const blst_p2 *)P);
                p2_to_vec2x2x2(pp2.xy, pp2.zz, (const blst_p2 *)S);
                pointe2_mult_w5_vec(&pp1, &pp1, scalar, nbits);
                pointe2_dadd_v3(&pp2, &pp1, &pp2);
                vec2x2x2_to_p2((blst_p2 *)S, pp2.xy, pp2.zz);
            }
            else
            {
                p2_add_assign_dadd(S, P);
            }
        }
        else
        {
            ctx->ctrl |= AGGR_SIGN_SET;
            if (nbits != 0 && scalar != NULL)
            {
                p2_to_vec2x2x2(pp1.xy, pp1.zz, (const blst_p2 *)P);
                pointe2_mult_w5_vec(&pp2, &pp1, scalar, nbits);
                vec2x2x2_to_p2((blst_p2 *)S, pp2.xy, pp2.zz);
            }
            else
                vec_copy(S, P, sizeof(P));
        }
    }

    if (PK != NULL)
    {
        unsigned int n;
        POINTonE23 H[1];
        POINTonE13 pk[1];
        const void *DST = pairing_get_dst(ctx);

        if (vec_is_zero(PK, sizeof(*PK)))
            return BLST_PK_IS_INFINITY;

        if (pk_groupcheck)
        {
            POINTonE13 P[1];

            blst_p1_from_affine_local((blst_p1 *)P, (const blst_p1_affine *)PK);
            if (!groupcheck_g1_vec((blst_p1 *)P))
                return BLST_POINT_NOT_IN_GROUP;
        }

        if (ctx->ctrl & AGGR_HASH_OR_ENCODE)
            hash_to_g2_vec(H, msg, msg_len, DST, ctx->DST_len, aug, aug_len);
        else
            encode_to_g2_vec(H, msg, msg_len, DST, ctx->DST_len, aug, aug_len);

        blst_p2_to_affine((blst_p2_affine *)H, (const blst_p2 *)H);

        if (nbits != 0 && scalar != NULL)
        {
            blst_p1_from_affine_local((blst_p1 *)pk, (const blst_p1_affine *)PK);
            p1_to_vec2x2(p1.xy, p1.zz, (const blst_p1 *)pk);
            pointe1_mult_w5_vec(&p1, &p1, scalar, nbits);
            vec2x2_to_p1((blst_p1 *)pk, p1.xy, p1.zz);
            blst_p1_to_affine((blst_p1_affine *)pk, (const blst_p1 *)pk);
            PK = (const POINTonE13_affine *)pk;
        }

        n = ctx->nelems;
        vec_copy(ctx->Q + n, H, sizeof(POINTonE23_affine));
        vec_copy(ctx->P + n, PK, sizeof(POINTonE13_affine));
        if (++n == N_MAX)
        {
            pairing_run_miller_and_accumulate(ctx, ctx->Q, ctx->P, n);
            n = 0;
        }
        ctx->nelems = n;
    }

    return BLST_SUCCESS;
}

/*
 * Prysm main path:
 *   bridge.c:avx_pairing_chk_n_aggr_pk_in_g1_vec_ctx and tail fallback in
 *   bridge.c:avx_pairing_chk_n_aggr_pk_in_g1_range_ctx.
 */
BLST_ERROR pairing_chk_n_aggr_pk_in_g1_vec(blst_pairing *ctx,
                                                const blst_p1_affine *PK,
                                                size_t pk_grpchk,
                                                const blst_p2_affine *signature,
                                                size_t sig_grpchk,
                                                const void *msg, size_t msg_len,
                                                const void *aug, size_t aug_len)
{
    return PAIRING_Aggregate_PK_in_G1_vec(ctx, PK, pk_grpchk, signature, sig_grpchk,
                                          NULL, 0, msg, msg_len, aug, aug_len);
}

/*
 * Prysm main path:
 *   bridge.c:avx_pairing_chk_n_mul_n_aggr_pk_in_g1_vec_ctx and tail fallback
 *   in MultipleSignatureVerification range processing.
 */
BLST_ERROR pairing_chk_n_mul_n_aggr_pk_in_g1_vec(blst_pairing *ctx,
                                                      const blst_p1_affine *PK,
                                                      size_t pk_grpchk,
                                                      const blst_p2_affine *sig,
                                                      size_t sig_grpchk,
                                                      const byte *scalar,
                                                      size_t nbits,
                                                      const void *msg,
                                                      size_t msg_len,
                                                      const void *aug,
                                                      size_t aug_len)
{
    return PAIRING_Aggregate_PK_in_G1_vec(ctx, PK, pk_grpchk, sig, sig_grpchk,
                                          scalar, nbits,
                                          msg, msg_len, aug, aug_len);
}

static BLST_ERROR PAIRING_Aggregate_PK_in_G2_batch8(PAIRING *ctx,
                                                    const POINTonE23_affine PK[8],
                                                    size_t pk_groupcheck,
                                                    const POINTonE13_affine *sig,
                                                    size_t sig_groupcheck,
                                                    const byte *const scalars[8],
                                                    const size_t scalar_nbits[8],
                                                    const void *const msg[8],
                                                    const size_t msg_len[8],
                                                    const void *const aug[8],
                                                    const size_t aug_len[8])
{
    const byte *sig_scalar = NULL;
    size_t sig_nbits = 0;

    if (ctx->ctrl & AGGR_MIN_PK)
        return BLST_AGGR_TYPE_MISMATCH;

    ctx->ctrl |= AGGR_MIN_SIG;
    if (scalars != NULL && scalar_nbits != NULL)
    {
        sig_scalar = scalars[0];
        sig_nbits = scalar_nbits[0];
    }

    if (sig != NULL && !vec_is_zero(sig, sizeof(*sig)))
    {
        POINTonE13 *S = &ctx->AggrSign.e1;
        POINTonE13 P[1];

        point_e13_from_affine(P, sig);
        if (sig_groupcheck)
        {
            blst_p1 sig_jac[1];
            blst_p1_from_affine(sig_jac, (const blst_p1_affine *)sig);
            if (!groupcheck_g1_vec(sig_jac))
                return BLST_POINT_NOT_IN_GROUP;
        }

        if (ctx->ctrl & AGGR_SIGN_SET)
        {
            POINTonE13 addend;
            if (sig_scalar != NULL && sig_nbits != 0)
                scalar_mul_p1_single(&addend, P, sig_scalar, sig_nbits);
            else
                vec_copy(&addend, P, sizeof(addend));
            p1_add_assign_dadd(S, &addend);
        }
        else
        {
            ctx->ctrl |= AGGR_SIGN_SET;
            if (sig_scalar != NULL && sig_nbits != 0)
                scalar_mul_p1_single(S, P, sig_scalar, sig_nbits);
            else
                vec_copy(S, P, sizeof(P));
        }
    }

    if (PK != NULL)
    {
        blst_p1 H_jac[8];
        blst_p1_affine H_aff[8];
        const unsigned char *msg8[8];
        size_t msg_len8[8];
        const unsigned char *aug8[8];
        size_t aug_len8[8];
        int i;

        if (msg == NULL || msg_len == NULL)
            return BLST_BAD_ENCODING;

        for (i = 0; i < 8; i++)
        {
            if (vec_is_zero(&PK[i], sizeof(PK[i])))
                return BLST_PK_IS_INFINITY;

            msg8[i] = (const unsigned char *)msg[i];
            msg_len8[i] = msg_len[i];
            if (msg8[i] == NULL && msg_len8[i] != 0)
                return BLST_BAD_ENCODING;

            if (aug != NULL)
            {
                aug8[i] = (const unsigned char *)aug[i];
                aug_len8[i] = (aug_len != NULL) ? aug_len[i] : 0;
            }
            else
            {
                aug8[i] = NULL;
                aug_len8[i] = 0;
            }
            if (aug8[i] == NULL && aug_len8[i] != 0)
                return BLST_BAD_ENCODING;
        }

        if (pk_groupcheck && !groupcheck_g2_affines_batch8(PK))
            return BLST_POINT_NOT_IN_GROUP;

        if (ctx->ctrl & AGGR_HASH_OR_ENCODE)
        {
            hash_to_g1_8x(H_jac, msg8, msg_len8,
                          pairing_get_dst(ctx), ctx->DST_len, aug8, aug_len8);
        }
        else
            encode_to_g1_8x(H_jac, msg8, msg_len8,
                            pairing_get_dst(ctx), ctx->DST_len, aug8, aug_len8);

        if (scalars != NULL && scalar_nbits != NULL)
        {
            byte scalar_buf[8][SCALAR_MAX_BYTES];
            const byte *scalar_ptrs[8];
            size_t max_bits = 0;
            BLST_ERROR er = normalize_scalars_batch8(scalars, scalar_nbits,
                                                     scalar_buf, scalar_ptrs,
                                                     &max_bits);
            if (er != BLST_SUCCESS)
                return er;
            if (max_bits != 0)
                scalar_mul_p1_batch8(H_jac, scalar_ptrs, max_bits);
        }

        p1_batch8_to_affine(H_aff, H_jac);
        pairing_absorb_affines(ctx, PK, H_aff, 8);
    }

    return BLST_SUCCESS;
}

BLST_ERROR pairing_chk_n_aggr_pk_in_g2_batch8_vec(blst_pairing *ctx,
                                                       const blst_p2_affine PK[8],
                                                       size_t pk_grpchk,
                                                       const blst_p1_affine *signature,
                                                       size_t sig_grpchk,
                                                       const void *const msg[8],
                                                       const size_t msg_len[8],
                                                       const void *const aug[8],
                                                       const size_t aug_len[8])
{
    return PAIRING_Aggregate_PK_in_G2_batch8(ctx, PK, pk_grpchk, signature, sig_grpchk,
                                             NULL, NULL, msg, msg_len, aug, aug_len);
}

BLST_ERROR pairing_chk_n_mul_n_aggr_pk_in_g2_batch8_vec(blst_pairing *ctx,
                                                             const blst_p2_affine PK[8],
                                                             size_t pk_grpchk,
                                                             const blst_p1_affine *signature,
                                                             size_t sig_grpchk,
                                                             const byte *const scalars[8],
                                                             const size_t scalar_nbits[8],
                                                             const void *const msg[8],
                                                             const size_t msg_len[8],
                                                             const void *const aug[8],
                                                             const size_t aug_len[8])
{
    return PAIRING_Aggregate_PK_in_G2_batch8(ctx, PK, pk_grpchk, signature, sig_grpchk,
                                             scalars, scalar_nbits, msg, msg_len, aug, aug_len);
}

/*
 * Prysm main path:
 *   Exact 8-lane bridge paths call this through
 *   pairing_chk_n_aggr_pk_in_g1_batch8_vec or
 *   pairing_chk_n_mul_n_aggr_pk_in_g1_sig8_batch8_vec.
 * The newer large-n AggregateVerify path prefers the msg32 8xn entry below.
 */
static BLST_ERROR PAIRING_Aggregate_PK_in_G1_batch8(PAIRING *ctx,
                                                    const POINTonE13_affine PK[8],
                                                    size_t pk_groupcheck,
                                                    const POINTonE23_affine *sig,
                                                    size_t sig_groupcheck,
                                                    const byte *const scalars[8],
                                                    const size_t scalar_nbits[8],
                                                    const void *const msg[8],
                                                    const size_t msg_len[8],
                                                    const void *const aug[8],
                                                    const size_t aug_len[8])
{
    const byte *sig_scalar = NULL;
    size_t sig_nbits = 0;

    if (ctx->ctrl & AGGR_MIN_SIG)
        return BLST_AGGR_TYPE_MISMATCH;

    ctx->ctrl |= AGGR_MIN_PK;
    if (scalars != NULL && scalar_nbits != NULL)
    {
        sig_scalar = scalars[0];
        sig_nbits = scalar_nbits[0];
    }

    if (sig != NULL && !vec_is_zero(sig, sizeof(*sig)))
    {
        POINTonE23 *S = &ctx->AggrSign.e2;
        POINTonE23 P[1];

        point_e23_from_affine(P, sig);
        if (sig_groupcheck)
        {
            blst_p2 sig_jac[1];
            blst_p2_from_affine(sig_jac, (const blst_p2_affine *)sig);
            if (!groupcheck_g2_vec(sig_jac))
                return BLST_POINT_NOT_IN_GROUP;
        }

        if (ctx->ctrl & AGGR_SIGN_SET)
        {
            POINTonE23 addend;
            if (sig_scalar != NULL && sig_nbits != 0)
                scalar_mul_p2_single(&addend, P, sig_scalar, sig_nbits);
            else
                vec_copy(&addend, P, sizeof(addend));
            p2_add_assign_dadd(S, &addend);
        }
        else
        {
            ctx->ctrl |= AGGR_SIGN_SET;
            if (sig_scalar != NULL && sig_nbits != 0)
                scalar_mul_p2_single(S, P, sig_scalar, sig_nbits);
            else
                vec_copy(S, P, sizeof(P));
        }
    }

    if (PK != NULL)
    {
        blst_p2 H_jac[8];
        blst_p2_affine H_aff[8];
        blst_p1 P_jac[8];
        blst_p1_affine P_aff[8];
        const unsigned char *msg8[8];
        size_t msg_len8[8];
        const unsigned char *aug8[8];
        size_t aug_len8[8];
        int i;

        if (msg == NULL || msg_len == NULL)
            return BLST_BAD_ENCODING;

        for (i = 0; i < 8; i++)
        {
            if (vec_is_zero(&PK[i], sizeof(PK[i])))
                return BLST_PK_IS_INFINITY;

            msg8[i] = (const unsigned char *)msg[i];
            msg_len8[i] = msg_len[i];
            if (msg8[i] == NULL && msg_len8[i] != 0)
                return BLST_BAD_ENCODING;

            if (aug != NULL)
            {
                aug8[i] = (const unsigned char *)aug[i];
                aug_len8[i] = (aug_len != NULL) ? aug_len[i] : 0;
            }
            else
            {
                aug8[i] = NULL;
                aug_len8[i] = 0;
            }
            if (aug8[i] == NULL && aug_len8[i] != 0)
                return BLST_BAD_ENCODING;
        }

        if (pk_groupcheck && !groupcheck_g1_affines_batch8(PK))
            return BLST_POINT_NOT_IN_GROUP;

        if (ctx->ctrl & AGGR_HASH_OR_ENCODE)
        {
            hash_to_g2_8x(H_jac, msg8, msg_len8,
                          pairing_get_dst(ctx), ctx->DST_len, aug8, aug_len8);
        }
        else
            encode_to_g2_8x(H_jac, msg8, msg_len8,
                            pairing_get_dst(ctx), ctx->DST_len, aug8, aug_len8);
        p2_batch8_to_affine(H_aff, H_jac);

        if (scalars != NULL && scalar_nbits != NULL)
        {
            byte scalar_buf[8][SCALAR_MAX_BYTES];
            const byte *scalar_ptrs[8];
            size_t max_bits = 0;
            BLST_ERROR er = normalize_scalars_batch8(scalars, scalar_nbits,
                                                     scalar_buf, scalar_ptrs,
                                                     &max_bits);
            if (er != BLST_SUCCESS)
                return er;

            if (max_bits != 0)
                scalar_mul_p1_affine_batch8(P_aff, PK, scalar_ptrs, max_bits);
            else
                memcpy(P_aff, PK, sizeof(P_aff));
        }
        else
        {
            memcpy(P_aff, PK, sizeof(P_aff));
        }

        pairing_absorb_affines(ctx, H_aff, P_aff, 8);
    }

    return BLST_SUCCESS;
}

/*
 * Prysm main path:
 *   bridge.c:avx_pairing_chk_n_aggr_pk_in_g1_batch8_ctx and short/exact-8
 *   ranges from bridge.c:avx_pairing_chk_n_aggr_pk_in_g1_range_ctx.
 */
BLST_ERROR pairing_chk_n_aggr_pk_in_g1_batch8_vec(blst_pairing *ctx,
                                                       const blst_p1_affine PK[8],
                                                       size_t pk_grpchk,
                                                       const blst_p2_affine *signature,
                                                       size_t sig_grpchk,
                                                       const void *const msg[8],
                                                       const size_t msg_len[8],
                                                       const void *const aug[8],
                                                       const size_t aug_len[8])
{
    return PAIRING_Aggregate_PK_in_G1_batch8(ctx, PK, pk_grpchk, signature, sig_grpchk,
                                             NULL, NULL, msg, msg_len, aug, aug_len);
}

BLST_ERROR pairing_chk_n_mul_n_aggr_pk_in_g1_batch8_vec(blst_pairing *ctx,
                                                             const blst_p1_affine PK[8],
                                                             size_t pk_grpchk,
                                                             const blst_p2_affine *signature,
                                                             size_t sig_grpchk,
                                                             const byte *const scalars[8],
                                                             const size_t scalar_nbits[8],
                                                             const void *const msg[8],
                                                             const size_t msg_len[8],
                                                             const void *const aug[8],
                                                             const size_t aug_len[8])
{
    return PAIRING_Aggregate_PK_in_G1_batch8(ctx, PK, pk_grpchk, signature, sig_grpchk,
                                             scalars, scalar_nbits, msg, msg_len, aug, aug_len);
}

/*
 * Internal helper for exact-8 MultipleSignatureVerification paths.
 * Called by the exported sig8+PK batch wrapper and the msg32+scalar64 range
 * wrapper after Go has already batched inputs.
 */
static BLST_ERROR pairing_chk_n_mul_n_aggr_sig_in_g1_batch8_vec(blst_pairing *ctx,
                                                                const blst_p2_affine sig[8],
                                                                size_t sig_grpchk,
                                                                const byte *const scalars[8],
                                                                const size_t scalar_nbits[8])
{
    PAIRING *c = (PAIRING *)ctx;
    byte scalar_buf[8][SCALAR_MAX_BYTES];
    const byte *scalar_ptrs[8];
    size_t max_bits = 0;
    blst_p2 sig_jac[8];
    blst_p2 sum;
    POINTonE23 *S;
    int i;
    BLST_ERROR er;

    if (c->ctrl & AGGR_MIN_SIG)
        return BLST_AGGR_TYPE_MISMATCH;

    c->ctrl |= AGGR_MIN_PK;

    if (sig == NULL || scalars == NULL || scalar_nbits == NULL)
        return BLST_BAD_ENCODING;

    if (sig_grpchk && !groupcheck_g2_affines_batch8(sig))
        return BLST_POINT_NOT_IN_GROUP;

    er = normalize_scalars_batch8(scalars, scalar_nbits,
                                  scalar_buf, scalar_ptrs, &max_bits);
    if (er != BLST_SUCCESS)
        return er;

    scalar_mul_p2_affine_batch8_to_jacobian(sig_jac, sig, scalar_ptrs, max_bits);

    p2_sum_jacobian_dadd(&sum, sig_jac, 8);

    S = &c->AggrSign.e2;
    if (c->ctrl & AGGR_SIGN_SET)
        p2_add_assign_dadd(S, &sum);
    else
    {
        c->ctrl |= AGGR_SIGN_SET;
        vec_copy(S, &sum, sizeof(*S));
    }

    return BLST_SUCCESS;
}

/*
 * Prysm main path:
 *   bridge.c:avx_pairing_chk_n_mul_n_aggr_pk_in_g1_sig8_batch8_ctx and
 *   exact-8 MultipleSignatureVerification ranges use this combined
 *   signature-fold + PK/message batch entry.
 */
BLST_ERROR pairing_chk_n_mul_n_aggr_pk_in_g1_sig8_batch8_vec(blst_pairing *ctx,
                                                                  const blst_p1_affine PK[8],
                                                                  size_t pk_grpchk,
                                                                  const blst_p2_affine signature[8],
                                                                  size_t sig_grpchk,
                                                                  const byte *const scalars[8],
                                                                  const size_t scalar_nbits[8],
                                                                  const void *const msg[8],
                                                                  const size_t msg_len[8],
                                                                  const void *const aug[8],
                                                                  const size_t aug_len[8])
{
    BLST_ERROR er = pairing_chk_n_mul_n_aggr_sig_in_g1_batch8_vec(
        ctx, signature, sig_grpchk, scalars, scalar_nbits);
    if (er != BLST_SUCCESS)
        return er;

    return PAIRING_Aggregate_PK_in_G1_batch8(ctx, PK, pk_grpchk,
                                             NULL, 0,
                                             scalars, scalar_nbits,
                                             msg, msg_len, aug, aug_len);
}

/*
 * Prysm main path:
 *   Signature.AggregateVerify
 *   -> signature_avx_enabled.go:aggregateVerifyWithAVXMinPk
 *   -> avxbridge.AggregateVerifyMinPkAffine / aggregateRangeIntoCtx
 *   -> bridge.c:avx_pairing_chk_n_aggr_pk_in_g1_range_ctx
 *   -> this streaming msg32 entry. n is the worker range length.
 */
BLST_ERROR pairing_chk_n_aggr_pk_in_g1_mloop_n_msg32_vec(blst_pairing *ctx,
                                                              const blst_p1_affine *PK,
                                                              size_t pk_grpchk,
                                                              const blst_p2_affine *signature,
                                                              size_t sig_grpchk,
                                                              const uint8_t *msgs32,
                                                              size_t n)
{
    PAIRING *c = (PAIRING *)ctx;
    const void *DST;
    size_t i;
    BLST_ERROR er = BLST_SUCCESS;

    if (ctx == NULL || PK == NULL || msgs32 == NULL || n == 0)
        return BLST_BAD_ENCODING;
    if (c->ctrl & AGGR_MIN_SIG)
        return BLST_AGGR_TYPE_MISMATCH;
    c->ctrl |= AGGR_MIN_PK;

    if (signature != NULL && !vec_is_zero(signature, sizeof(*signature)))
    {
        er = PAIRING_Aggregate_PK_in_G1_vec(c, NULL, 0, signature, sig_grpchk,
                                            NULL, 0, NULL, 0, NULL, 0);
        if (er != BLST_SUCCESS)
            return er;
    }

    if (pk_grpchk)
    {
        i = 0;
        for (; i + 8 <= n; i += 8)
        {
            if (!groupcheck_g1_affines_batch8(PK + i))
                return BLST_POINT_NOT_IN_GROUP;
        }
        if (i + 4 <= n)
        {
            if (!groupcheck_g1_affines_batch4(PK + i))
                return BLST_POINT_NOT_IN_GROUP;
            i += 4;
        }
        if (i + 2 <= n)
        {
            if (!groupcheck_g1_affines_batch2(PK + i))
                return BLST_POINT_NOT_IN_GROUP;
            i += 2;
        }
        for (; i < n; i++)
        {
            blst_p1 p[1];
            blst_p1_from_affine(p, PK + i);
            if (!groupcheck_g1_vec(p))
                return BLST_POINT_NOT_IN_GROUP;
        }
    }

    DST = pairing_get_dst(c);
    if (c->nelems != 0)
        PAIRING_Commit(c);

    i = 0;
    while (i + 8 <= n)
    {
        blst_p2_affine H_aff[MLOOP_8XN_CHUNK];
        size_t take = n - i;
        size_t base;

        if (take > MLOOP_8XN_CHUNK)
            take = MLOOP_8XN_CHUNK;
        take &= ~(size_t)7;

        for (base = 0; base < take; base += 8)
        {
            blst_p2 H_jac[8];
            const unsigned char *msg8[8];
            size_t msg_len8[8];
            const unsigned char *aug8[8];
            size_t aug_len8[8];
            size_t j;

            for (j = 0; j < 8; j++)
            {
                msg8[j] = msgs32 + (i + base + j) * 32;
                msg_len8[j] = 32;
                aug8[j] = NULL;
                aug_len8[j] = 0;
            }

            if (c->ctrl & AGGR_HASH_OR_ENCODE)
                hash_to_g2_8x(H_jac, msg8, msg_len8, DST, c->DST_len, aug8, aug_len8);
            else
                encode_to_g2_8x(H_jac, msg8, msg_len8, DST, c->DST_len, aug8, aug_len8);

            p2_batch8_to_affine(H_aff + base, H_jac);
        }

        er = pairing_accumulate_miller_8xn(c, H_aff, PK + i, take);
        if (er != BLST_SUCCESS)
            return er;
        i += take;
    }

    if (i + 4 <= n)
    {
        blst_p2 H_jac[4];
        blst_p2_affine H_aff[4];
        const unsigned char *msg4[4];
        size_t msg_len4[4] = {32, 32, 32, 32};
        size_t j;

        for (j = 0; j < 4; j++)
            msg4[j] = msgs32 + (i + j) * 32;

        if (c->ctrl & AGGR_HASH_OR_ENCODE)
            hash_to_g2_4x(H_jac, msg4, msg_len4, DST, c->DST_len, NULL, NULL);
        else
            for (j = 0; j < 4; j++)
                encode_to_g2_vec(H_jac + j, msg4[j], 32, DST, c->DST_len, NULL, 0);

        for (j = 0; j < 4; j++)
            blst_p2_to_affine(H_aff + j, H_jac + j);
        er = pairing_accumulate_miller_8xn(c, H_aff, PK + i, 4);
        if (er != BLST_SUCCESS)
            return er;
        i += 4;
    }

    if (i + 2 <= n)
    {
        blst_p2 H_jac[2];
        blst_p2_affine H_aff[2];
        const unsigned char *msg2[2];
        size_t msg_len2[2] = {32, 32};
        size_t j;

        for (j = 0; j < 2; j++)
            msg2[j] = msgs32 + (i + j) * 32;

        if (c->ctrl & AGGR_HASH_OR_ENCODE)
            for (j = 0; j < 2; j++)
                hash_to_g2_vec(H_jac + j, msg2[j], 32, DST, c->DST_len, NULL, 0);
        else
            for (j = 0; j < 2; j++)
                encode_to_g2_vec(H_jac + j, msg2[j], 32, DST, c->DST_len, NULL, 0);

        for (j = 0; j < 2; j++)
            blst_p2_to_affine(H_aff + j, H_jac + j);
        er = pairing_accumulate_miller_8xn(c, H_aff, PK + i, 2);
        if (er != BLST_SUCCESS)
            return er;
        i += 2;
    }

    for (; i < n; i++)
    {
        blst_p2 H_jac[1];
        blst_p2_affine H_aff[1];
        const unsigned char *msg = msgs32 + i * 32;

        if (c->ctrl & AGGR_HASH_OR_ENCODE)
            hash_to_g2_vec(H_jac, msg, 32, DST, c->DST_len, NULL, 0);
        else
            encode_to_g2_vec(H_jac, msg, 32, DST, c->DST_len, NULL, 0);

        blst_p2_to_affine(H_aff, H_jac);
        pairing_absorb_affines(c, H_aff, PK + i, 1);
    }

    return BLST_SUCCESS;
}

/*
 * Prysm main path:
 *   Signature.MultipleSignatureVerification
 *   -> signature_avx_enabled.go:multipleVerifyWithAVXMinPk
 *   -> avxbridge.MultipleAggregateVerifyMinPkAffine / aggregateMulRangeIntoCtx
 *   -> bridge.c:avx_pairing_chk_n_mul_n_aggr_pk_in_g1_range_ctx
 *   -> this streaming msg32 + scalar64 entry. n is the worker range length.
 */
BLST_ERROR pairing_chk_n_mul_n_aggr_pk_in_g1_mloop_n_msg32_scalar64_vec(blst_pairing *ctx,
                                                                             const blst_p1_affine *PK,
                                                                             size_t pk_grpchk,
                                                                             const blst_p2_affine *signature,
                                                                             size_t sig_grpchk,
                                                                             const uint8_t *msgs32,
                                                                             const uint8_t *scalars64,
                                                                             size_t n)
{
    PAIRING *c = (PAIRING *)ctx;
    const void *DST;
    size_t i;
    BLST_ERROR er = BLST_SUCCESS;

    if (ctx == NULL || PK == NULL || signature == NULL || msgs32 == NULL || scalars64 == NULL || n == 0)
        return BLST_BAD_ENCODING;
    if (c->ctrl & AGGR_MIN_SIG)
        return BLST_AGGR_TYPE_MISMATCH;
    c->ctrl |= AGGR_MIN_PK;

    i = 0;
    for (; i + 8 <= n; i += 8)
    {
        const byte *scalar_ptrs[8];
        size_t scalar_bits[8];
        size_t j;

        for (j = 0; j < 8; j++)
        {
            scalar_ptrs[j] = scalars64 + (i + j) * 8;
            scalar_bits[j] = 64;
        }

        er = pairing_chk_n_mul_n_aggr_sig_in_g1_batch8_vec(
            ctx, signature + i, sig_grpchk, scalar_ptrs, scalar_bits);
        if (er != BLST_SUCCESS)
            return er;
    }
    for (; i < n; i++)
    {
        er = PAIRING_Aggregate_PK_in_G1_vec(
            c, NULL, 0, signature + i, sig_grpchk,
            scalars64 + i * 8, 64, NULL, 0, NULL, 0);
        if (er != BLST_SUCCESS)
            return er;
    }

    if (pk_grpchk)
    {
        i = 0;
        for (; i + 8 <= n; i += 8)
        {
            if (!groupcheck_g1_affines_batch8(PK + i))
                return BLST_POINT_NOT_IN_GROUP;
        }
        if (i + 4 <= n)
        {
            if (!groupcheck_g1_affines_batch4(PK + i))
                return BLST_POINT_NOT_IN_GROUP;
            i += 4;
        }
        if (i + 2 <= n)
        {
            if (!groupcheck_g1_affines_batch2(PK + i))
                return BLST_POINT_NOT_IN_GROUP;
            i += 2;
        }
        for (; i < n; i++)
        {
            blst_p1 p[1];
            blst_p1_from_affine(p, PK + i);
            if (!groupcheck_g1_vec(p))
                return BLST_POINT_NOT_IN_GROUP;
        }
    }

    DST = pairing_get_dst(c);
    if (c->nelems != 0)
        PAIRING_Commit(c);

    i = 0;
    while (i + 8 <= n)
    {
        blst_p2_affine H_aff[MLOOP_8XN_CHUNK];
        blst_p1_affine P_aff[MLOOP_8XN_CHUNK];
        size_t take = n - i;
        size_t base;

        if (take > MLOOP_8XN_CHUNK)
            take = MLOOP_8XN_CHUNK;
        take &= ~(size_t)7;

        for (base = 0; base < take; base += 8)
        {
            blst_p2 H_jac[8];
            blst_p1 P_jac[8];
            const unsigned char *msg8[8];
            size_t msg_len8[8];
            const unsigned char *aug8[8];
            size_t aug_len8[8];
            const byte *scalar_ptrs[8];
            size_t j;

            for (j = 0; j < 8; j++)
            {
                msg8[j] = msgs32 + (i + base + j) * 32;
                msg_len8[j] = 32;
                aug8[j] = NULL;
                aug_len8[j] = 0;
                scalar_ptrs[j] = scalars64 + (i + base + j) * 8;
            }
            if (c->ctrl & AGGR_HASH_OR_ENCODE)
                hash_to_g2_8x(H_jac, msg8, msg_len8, DST, c->DST_len, aug8, aug_len8);
            else
                encode_to_g2_8x(H_jac, msg8, msg_len8, DST, c->DST_len, aug8, aug_len8);

            p2_batch8_to_affine(H_aff + base, H_jac);
            scalar_mul_p1_affine_batch8(P_aff + base, PK + i + base, scalar_ptrs, 64);
        }

        er = pairing_accumulate_miller_8xn(c, H_aff, P_aff, take);
        if (er != BLST_SUCCESS)
            return er;
        i += take;
    }

    if (i + 4 <= n)
    {
        blst_p2 H_jac[4];
        blst_p2_affine H_aff[4];
        blst_p1 pk_jac[4];
        blst_p1_affine P_aff[4];
        const unsigned char *msg4[4];
        size_t msg_len4[4] = {32, 32, 32, 32};
        size_t j;

        for (j = 0; j < 4; j++)
            msg4[j] = msgs32 + (i + j) * 32;

        if (c->ctrl & AGGR_HASH_OR_ENCODE)
            hash_to_g2_4x(H_jac, msg4, msg_len4, DST, c->DST_len, NULL, NULL);
        else
            for (j = 0; j < 4; j++)
                encode_to_g2_vec(H_jac + j, msg4[j], 32, DST, c->DST_len, NULL, 0);

        for (j = 0; j < 4; j++)
        {
            blst_p2_to_affine(H_aff + j, H_jac + j);
            blst_p1_from_affine(pk_jac + j, PK + i + j);
            scalar_mul_p1_single(pk_jac + j, pk_jac + j, scalars64 + (i + j) * 8, 64);
            blst_p1_to_affine(P_aff + j, pk_jac + j);
        }
        er = pairing_accumulate_miller_8xn(c, H_aff, P_aff, 4);
        if (er != BLST_SUCCESS)
            return er;
        i += 4;
    }

    if (i + 2 <= n)
    {
        blst_p2 H_jac[2];
        blst_p2_affine H_aff[2];
        blst_p1 pk_jac[2];
        blst_p1_affine P_aff[2];
        const unsigned char *msg2[2];
        size_t msg_len2[2] = {32, 32};
        size_t j;

        for (j = 0; j < 2; j++)
            msg2[j] = msgs32 + (i + j) * 32;

        if (c->ctrl & AGGR_HASH_OR_ENCODE)
            for (j = 0; j < 2; j++)
                hash_to_g2_vec(H_jac + j, msg2[j], 32, DST, c->DST_len, NULL, 0);
        else
            for (j = 0; j < 2; j++)
                encode_to_g2_vec(H_jac + j, msg2[j], 32, DST, c->DST_len, NULL, 0);

        for (j = 0; j < 2; j++)
        {
            blst_p2_to_affine(H_aff + j, H_jac + j);
            blst_p1_from_affine(pk_jac + j, PK + i + j);
            scalar_mul_p1_single(pk_jac + j, pk_jac + j, scalars64 + (i + j) * 8, 64);
            blst_p1_to_affine(P_aff + j, pk_jac + j);
        }
        er = pairing_accumulate_miller_8xn(c, H_aff, P_aff, 2);
        if (er != BLST_SUCCESS)
            return er;
        i += 2;
    }

    for (; i < n; i++)
    {
        blst_p2 H_jac[1];
        blst_p2_affine H_aff[1];
        blst_p1 pk_jac[1];
        blst_p1_affine P_aff[1];
        const unsigned char *msg = msgs32 + i * 32;

        if (c->ctrl & AGGR_HASH_OR_ENCODE)
            hash_to_g2_vec(H_jac, msg, 32, DST, c->DST_len, NULL, 0);
        else
            encode_to_g2_vec(H_jac, msg, 32, DST, c->DST_len, NULL, 0);

        blst_p2_to_affine(H_aff, H_jac);
        blst_p1_from_affine(pk_jac, PK + i);
        scalar_mul_p1_single(pk_jac, pk_jac, scalars64 + i * 8, 64);
        blst_p1_to_affine(P_aff, pk_jac);
        pairing_absorb_affines(c, H_aff, P_aff, 1);
    }

    return BLST_SUCCESS;
}

static size_t select_fused_batch_case(size_t remaining)
{
    if (remaining >= 8)
        return 8;
    return remaining;
}

static void pad_p2_affines_to_4(blst_p2_affine out[4],
                                const blst_p2_affine in[8],
                                size_t n)
{
    size_t i;

    for (i = 0; i < n; i++)
        out[i] = in[i];
    for (; i < 4; i++)
        out[i] = in[0];
}

static void pad_p2_affines_to_8(blst_p2_affine out[8],
                                const blst_p2_affine in[8],
                                size_t n)
{
    size_t i;

    for (i = 0; i < n; i++)
        out[i] = in[i];
    for (; i < 8; i++)
        out[i] = in[0];
}

static void pad_p1_affines_to_4(blst_p1_affine out[4],
                                const blst_p1_affine in[8],
                                size_t n)
{
    size_t i;

    for (i = 0; i < n; i++)
        out[i] = in[i];
    for (; i < 4; i++)
        out[i] = in[0];
}

static void pad_p1_affines_to_8(blst_p1_affine out[8],
                                const blst_p1_affine in[8],
                                size_t n)
{
    size_t i;

    for (i = 0; i < n; i++)
        out[i] = in[i];
    for (; i < 8; i++)
        out[i] = in[0];
}

static void fill_scalar_ptrs64_padded(const byte *scalar_ptrs[8],
                                      const uint8_t *scalars64,
                                      size_t n,
                                      size_t padded)
{
    static const byte zero_scalar64[8] = {0};
    size_t i;

    for (i = 0; i < n; i++)
        scalar_ptrs[i] = scalars64 + i * 8;
    for (; i < padded; i++)
        scalar_ptrs[i] = zero_scalar64;
}

static BLST_ERROR compressed_sig_uncompress_select(blst_p2_affine out[8],
                                                   const uint8_t *sigs96,
                                                   size_t ncase)
{
    size_t i;

    switch (ncase)
    {
    case 8:
        return blst_p2s_uncompress_batch8_v8x(out, sigs96, 8) ? BLST_SUCCESS : BLST_BAD_ENCODING;
    case 7:
    case 6:
    case 5:
        return blst_p2s_uncompress_batch8_v8x(out, sigs96, ncase) ? BLST_SUCCESS : BLST_BAD_ENCODING;
    case 4:
        return blst_p2s_uncompress_batch4_v4x(out, sigs96, 4) ? BLST_SUCCESS : BLST_BAD_ENCODING;
    case 3:
        return blst_p2s_uncompress_batch4_v4x(out, sigs96, 3) ? BLST_SUCCESS : BLST_BAD_ENCODING;
    case 2:
    case 1:
        for (i = 0; i < ncase; i++)
            if (blst_p2_uncompress(out + i, sigs96 + i * 96) != BLST_SUCCESS)
                return BLST_BAD_ENCODING;
        return BLST_SUCCESS;
    default:
        return BLST_BAD_ENCODING;
    }
}

static BLST_ERROR sig_subgroup_check_select(const blst_p2_affine sig[8],
                                            size_t ncase)
{
    size_t i;
    BLST_ERROR ret = BLST_SUCCESS;
    switch (ncase)
    {
    case 8:
        ret = groupcheck_g2_affines_batch8((const POINTonE23_affine *)sig)
                  ? BLST_SUCCESS
                  : BLST_POINT_NOT_IN_GROUP;
        goto done;
    case 7:
    case 6:
    case 5:
        {
            blst_p2_affine padded[8];
            pad_p2_affines_to_8(padded, sig, ncase);
            ret = groupcheck_g2_affines_batch8((const POINTonE23_affine *)padded)
                      ? BLST_SUCCESS
                      : BLST_POINT_NOT_IN_GROUP;
            goto done;
        }
    case 4:
        ret = groupcheck_g2_affines_batch4((const POINTonE23_affine *)sig)
                  ? BLST_SUCCESS
                  : BLST_POINT_NOT_IN_GROUP;
        goto done;
    case 3:
        {
            blst_p2_affine padded[4];
            pad_p2_affines_to_4(padded, sig, ncase);
            ret = groupcheck_g2_affines_batch4((const POINTonE23_affine *)padded)
                      ? BLST_SUCCESS
                      : BLST_POINT_NOT_IN_GROUP;
            goto done;
        }
    case 2:
        ret = groupcheck_g2_affines_batch2((const POINTonE23_affine *)sig)
                  ? BLST_SUCCESS
                  : BLST_POINT_NOT_IN_GROUP;
        goto done;
    case 1:
        break;
    default:
        ret = BLST_BAD_ENCODING;
        goto done;
    }

    for (i = 0; i < ncase; i++)
    {
        blst_p2 p[1];
        blst_p2_from_affine_local(p, sig + i);
        if (!groupcheck_g2_vec(p))
        {
            ret = BLST_POINT_NOT_IN_GROUP;
            goto done;
        }
    }

done:
    return ret;
}

static BLST_ERROR pk_subgroup_check_select(const blst_p1_affine PK[8],
                                           size_t ncase)
{
    size_t i;
    BLST_ERROR ret = BLST_SUCCESS;
    switch (ncase)
    {
    case 8:
        ret = groupcheck_g1_affines_batch8((const POINTonE13_affine *)PK)
                  ? BLST_SUCCESS
                  : BLST_POINT_NOT_IN_GROUP;
        goto done;
    case 7:
    case 6:
    case 5:
        {
            blst_p1_affine padded[8];
            pad_p1_affines_to_8(padded, PK, ncase);
            ret = groupcheck_g1_affines_batch8((const POINTonE13_affine *)padded)
                      ? BLST_SUCCESS
                      : BLST_POINT_NOT_IN_GROUP;
            goto done;
        }
    case 4:
        ret = groupcheck_g1_affines_batch4((const POINTonE13_affine *)PK)
                  ? BLST_SUCCESS
                  : BLST_POINT_NOT_IN_GROUP;
        goto done;
    case 3:
        {
            blst_p1_affine padded[4];
            pad_p1_affines_to_4(padded, PK, ncase);
            ret = groupcheck_g1_affines_batch4((const POINTonE13_affine *)padded)
                      ? BLST_SUCCESS
                      : BLST_POINT_NOT_IN_GROUP;
            goto done;
        }
    case 2:
        ret = groupcheck_g1_affines_batch2((const POINTonE13_affine *)PK)
                  ? BLST_SUCCESS
                  : BLST_POINT_NOT_IN_GROUP;
        goto done;
    case 1:
        {
            blst_p1 p[1];
            blst_p1_from_affine_local(p, PK);
            ret = groupcheck_g1_vec(p) ? BLST_SUCCESS : BLST_POINT_NOT_IN_GROUP;
            goto done;
        }
    default:
        break;
    }

    for (i = 0; i < ncase; i++)
    {
        blst_p1 p[1];
        blst_p1_from_affine_local(p, PK + i);
        if (!groupcheck_g1_vec(p))
        {
            ret = BLST_POINT_NOT_IN_GROUP;
            goto done;
        }
    }

done:
    return ret;
}

static BLST_ERROR sig_scalar_accumulate_select(PAIRING *c,
                                               const blst_p2_affine sig[8],
                                               const uint8_t *scalars64,
                                               size_t ncase)
{
    const byte *scalar_ptrs[8];
    blst_p2 sig_jac[8];
    POINTonE23 sum;
    POINTonE23 *S;
    size_t i;

    if (c->ctrl & AGGR_MIN_SIG)
        return BLST_AGGR_TYPE_MISMATCH;
    c->ctrl |= AGGR_MIN_PK;
    for (i = 0; i < ncase; i++)
        scalar_ptrs[i] = scalars64 + i * 8;

    switch (ncase)
    {
    case 8:
        scalar_mul_p2_affine_batch8_to_jacobian(sig_jac, sig, scalar_ptrs, 64);
        p2_sum_jacobian_dadd(&sum, (const POINTonE23 *)sig_jac, ncase);
        S = &c->AggrSign.e2;
        if (c->ctrl & AGGR_SIGN_SET)
            p2_add_assign_dadd(S, &sum);
        else
        {
            c->ctrl |= AGGR_SIGN_SET;
            vec_copy(S, &sum, sizeof(*S));
        }
        break;
    case 7:
        {
            blst_p2_affine sig_pad[8];
            pad_p2_affines_to_8(sig_pad, sig, ncase);
            fill_scalar_ptrs64_padded(scalar_ptrs, scalars64, ncase, 8);
            scalar_mul_p2_affine_batch8_to_jacobian(sig_jac, sig_pad, scalar_ptrs, 64);
            p2_sum_jacobian_dadd(&sum, (const POINTonE23 *)sig_jac, ncase);
            S = &c->AggrSign.e2;
            if (c->ctrl & AGGR_SIGN_SET)
                p2_add_assign_dadd(S, &sum);
            else
            {
                c->ctrl |= AGGR_SIGN_SET;
                vec_copy(S, &sum, sizeof(*S));
            }
        }
        break;
    case 4:
        scalar_mul_p2_affine_batch4_to_jacobian(sig_jac, sig, scalar_ptrs, 64);
        p2_sum_jacobian_dadd(&sum, (const POINTonE23 *)sig_jac, ncase);
        S = &c->AggrSign.e2;
        if (c->ctrl & AGGR_SIGN_SET)
            p2_add_assign_dadd(S, &sum);
        else
        {
            c->ctrl |= AGGR_SIGN_SET;
            vec_copy(S, &sum, sizeof(*S));
        }
        break;
    case 6:
        scalar_mul_p2_affine_batch4_to_jacobian(sig_jac, sig, scalar_ptrs, 64);
        scalar_mul_p2_affine_batch2_to_jacobian(sig_jac + 4, sig + 4, scalar_ptrs + 4, 64);
        p2_sum_jacobian_dadd(&sum, (const POINTonE23 *)sig_jac, ncase);
        S = &c->AggrSign.e2;
        if (c->ctrl & AGGR_SIGN_SET)
            p2_add_assign_dadd(S, &sum);
        else
        {
            c->ctrl |= AGGR_SIGN_SET;
            vec_copy(S, &sum, sizeof(*S));
        }
        break;
    case 5:
        scalar_mul_p2_affine_batch4_to_jacobian(sig_jac, sig, scalar_ptrs, 64);
        blst_p2_from_affine_local(sig_jac + 4, sig + 4);
        scalar_mul_p2_single((POINTonE23 *)(sig_jac + 4),
                             (const POINTonE23 *)(sig_jac + 4),
                             scalars64 + 4 * 8, 64);
        p2_sum_jacobian_dadd(&sum, (const POINTonE23 *)sig_jac, ncase);
        S = &c->AggrSign.e2;
        if (c->ctrl & AGGR_SIGN_SET)
            p2_add_assign_dadd(S, &sum);
        else
        {
            c->ctrl |= AGGR_SIGN_SET;
            vec_copy(S, &sum, sizeof(*S));
        }
        break;
    case 3:
        {
            blst_p2_affine sig_pad[4];
            pad_p2_affines_to_4(sig_pad, sig, ncase);
            fill_scalar_ptrs64_padded(scalar_ptrs, scalars64, ncase, 4);
            scalar_mul_p2_affine_batch4_to_jacobian(sig_jac, sig_pad, scalar_ptrs, 64);
            p2_sum_jacobian_dadd(&sum, (const POINTonE23 *)sig_jac, ncase);
            S = &c->AggrSign.e2;
            if (c->ctrl & AGGR_SIGN_SET)
                p2_add_assign_dadd(S, &sum);
            else
            {
                c->ctrl |= AGGR_SIGN_SET;
                vec_copy(S, &sum, sizeof(*S));
            }
        }
        break;
    case 2:
        scalar_mul_p2_affine_batch2_to_jacobian(sig_jac, sig, scalar_ptrs, 64);
        p2_sum_jacobian_dadd(&sum, (const POINTonE23 *)sig_jac, ncase);
        S = &c->AggrSign.e2;
        if (c->ctrl & AGGR_SIGN_SET)
            p2_add_assign_dadd(S, &sum);
        else
        {
            c->ctrl |= AGGR_SIGN_SET;
            vec_copy(S, &sum, sizeof(*S));
        }
        break;
    case 1:
        for (i = 0; i < ncase; i++)
        {
            blst_p2_from_affine_local(sig_jac, sig + i);
            scalar_mul_p2_single((POINTonE23 *)sig_jac,
                                 (const POINTonE23 *)sig_jac,
                                 scalars64 + i * 8, 64);
            S = &c->AggrSign.e2;
            if (c->ctrl & AGGR_SIGN_SET)
                p2_add_assign_dadd(S, (const POINTonE23 *)sig_jac);
            else
            {
                c->ctrl |= AGGR_SIGN_SET;
                vec_copy(S, sig_jac, sizeof(*S));
            }
        }
        break;
    default:
        return BLST_BAD_ENCODING;
    }
    return BLST_SUCCESS;
}

static BLST_ERROR hash_to_g2_msg32_select(PAIRING *c,
                                          blst_p2_affine H_aff[8],
                                          const uint8_t *msgs32,
                                          size_t ncase)
{
    blst_p2 H_jac[8];
    const unsigned char *msg8[8];
    size_t msg_len8[8];
    const unsigned char *aug8[8];
    size_t aug_len8[8];
    const void *DST = pairing_get_dst(c);
    size_t i;

    if (ncase == 0 || ncase > 8)
        return BLST_BAD_ENCODING;

    for (i = 0; i < ncase; i++)
    {
        msg8[i] = msgs32 + i * 32;
        msg_len8[i] = 32;
        aug8[i] = NULL;
        aug_len8[i] = 0;
    }
    for (; i < 8; i++)
    {
        msg8[i] = msg8[0];
        msg_len8[i] = 32;
        aug8[i] = NULL;
        aug_len8[i] = 0;
    }

    if (c->ctrl & AGGR_HASH_OR_ENCODE)
    {
        switch (ncase)
        {
        case 8:
            hash_to_g2_8x(H_jac, msg8, msg_len8, DST, c->DST_len, aug8, aug_len8);
            break;
        case 7:
        case 6:
            hash_to_g2_8x(H_jac, msg8, msg_len8, DST, c->DST_len, aug8, aug_len8);
            break;
        case 5:
            hash_to_g2_4x(H_jac, msg8, msg_len8, DST, c->DST_len, aug8, aug_len8);
            hash_to_g2_vec(H_jac + 4, msg8[4], 32, DST, c->DST_len, NULL, 0);
            break;
        case 4:
            hash_to_g2_4x(H_jac, msg8, msg_len8, DST, c->DST_len, aug8, aug_len8);
            break;
        case 3:
            hash_to_g2_4x(H_jac, msg8, msg_len8, DST, c->DST_len, aug8, aug_len8);
            break;
        case 2:
            hash_to_g2_2x(H_jac, msg8, msg_len8, DST, c->DST_len, aug8, aug_len8);
            break;
        case 1:
            hash_to_g2_vec(H_jac, msg8[0], 32, DST, c->DST_len, NULL, 0);
            break;
        default:
            return BLST_BAD_ENCODING;
        }
    }
    else
    {
        if (ncase >= 5)
            encode_to_g2_8x(H_jac, msg8, msg_len8, DST, c->DST_len, aug8, aug_len8);
        else
            for (i = 0; i < ncase; i++)
                encode_to_g2_vec(H_jac + i, msg8[i], 32, DST, c->DST_len, NULL, 0);
    }

    for (i = 0; i < ncase; i++)
        blst_p2_to_affine(H_aff + i, H_jac + i);

    return BLST_SUCCESS;
}

static void p1_jacobian_batch_to_affine(blst_p1_affine *out, const blst_p1 *in, size_t n)
{
    const blst_p1 *points[MLOOP_8XN_CHUNK];
    size_t i;

    for (i = 0; i < n; i++)
        points[i] = in + i;
    blst_p1s_to_affine(out, points, n);
}

static BLST_ERROR pk_scalar_mul_select_to_jacobian(blst_p1 out[8],
                                                   const blst_p1_affine PK[8],
                                                   const uint8_t *scalars64,
                                                   size_t ncase)
{
    const byte *scalar_ptrs[8];
    size_t i;

    if (ncase == 0 || ncase > 8)
        return BLST_BAD_ENCODING;

    switch (ncase)
    {
    case 8:
        for (i = 0; i < 8; i++)
            scalar_ptrs[i] = scalars64 + i * 8;
        scalar_mul_p1_affine_batch8_to_jacobian(out, PK, scalar_ptrs, 64);
        return BLST_SUCCESS;
    case 7:
    case 6:
    case 5:
        {
            blst_p1_affine PK_pad[8];
            pad_p1_affines_to_8(PK_pad, PK, ncase);
            fill_scalar_ptrs64_padded(scalar_ptrs, scalars64, ncase, 8);
            scalar_mul_p1_affine_batch8_to_jacobian(out, PK_pad, scalar_ptrs, 64);
            return BLST_SUCCESS;
        }
    case 4:
        for (i = 0; i < 4; i++)
            scalar_ptrs[i] = scalars64 + i * 8;
        scalar_mul_p1_affine_batch4_to_jacobian(out, PK, scalar_ptrs, 64);
        return BLST_SUCCESS;
    case 3:
        {
            blst_p1_affine PK_pad[4];
            pad_p1_affines_to_4(PK_pad, PK, ncase);
            fill_scalar_ptrs64_padded(scalar_ptrs, scalars64, ncase, 4);
            scalar_mul_p1_affine_batch4_to_jacobian(out, PK_pad, scalar_ptrs, 64);
            return BLST_SUCCESS;
        }
    case 2:
        for (i = 0; i < 2; i++)
            scalar_ptrs[i] = scalars64 + i * 8;
        scalar_mul_p1_affine_batch2_to_jacobian(out, PK, scalar_ptrs, 64);
        return BLST_SUCCESS;
    case 1:
        blst_p1_from_affine_local(out, PK);
        scalar_mul_p1_single((POINTonE13 *)out,
                             (const POINTonE13 *)out,
                             scalars64, 64);
        return BLST_SUCCESS;
    default:
        return BLST_BAD_ENCODING;
    }
}

BLST_ERROR pairing_chk_n_mul_n_aggr_compressed_sig_pk_in_g1_mloop_n_msg32_scalar64_vec(blst_pairing *ctx,
                                                                                            const blst_p1_affine *PK,
                                                                                            size_t pk_grpchk,
                                                                                            const uint8_t *sigs96,
                                                                                            size_t sig_grpchk,
                                                                                            const uint8_t *msgs32,
                                                                                            const uint8_t *scalars64,
                                                                                            size_t n)
{
    PAIRING *c = (PAIRING *)ctx;
    size_t i = 0;
    BLST_ERROR er;

    if (ctx == NULL || PK == NULL || sigs96 == NULL || msgs32 == NULL || scalars64 == NULL || n == 0)
        return BLST_BAD_ENCODING;
    if (c->ctrl & AGGR_MIN_SIG)
        return BLST_AGGR_TYPE_MISMATCH;
    c->ctrl |= AGGR_MIN_PK;

    if (c->nelems != 0)
        PAIRING_Commit(c);

    while (i < n)
    {
        blst_p2_affine H_aff[MLOOP_8XN_CHUNK];
        blst_p1 P_jac[MLOOP_8XN_CHUNK];
        blst_p1_affine P_aff[MLOOP_8XN_CHUNK];
        size_t take = n - i;
        size_t base = 0;

        if (take > MLOOP_8XN_CHUNK)
            take = MLOOP_8XN_CHUNK;

        while (base < take)
        {
            blst_p2_affine sig_aff[8];
            size_t ncase = select_fused_batch_case(take - base);
            size_t off = i + base;

            er = compressed_sig_uncompress_select(sig_aff, sigs96 + off * 96, ncase);
            if (er != BLST_SUCCESS)
                return er;

            if (sig_grpchk)
            {
                er = sig_subgroup_check_select(sig_aff, ncase);
                if (er != BLST_SUCCESS)
                    return er;
            }

            if (pk_grpchk)
            {
                er = pk_subgroup_check_select(PK + off, ncase);
                if (er != BLST_SUCCESS)
                    return er;
            }

            er = sig_scalar_accumulate_select(c, sig_aff, scalars64 + off * 8, ncase);
            if (er != BLST_SUCCESS)
                return er;

            er = hash_to_g2_msg32_select(c, H_aff + base, msgs32 + off * 32, ncase);
            if (er != BLST_SUCCESS)
                return er;

            er = pk_scalar_mul_select_to_jacobian(P_jac + base, PK + off, scalars64 + off * 8, ncase);
            if (er != BLST_SUCCESS)
                return er;

            base += ncase;
        }

        p1_jacobian_batch_to_affine(P_aff, P_jac, take);
        er = pairing_accumulate_miller_8xn(c, H_aff, P_aff, take);
        if (er != BLST_SUCCESS)
            return er;

        i += take;
    }

    return BLST_SUCCESS;
}

// Finalize any remaining elements in the batch buffer (Miller loop)
/*
 * Prysm main path:
 *   bridge.c:avx_pairing_commit_ctx commits each worker pairing context before
 *   bridge.go tree-merges committed contexts.
 */
static void PAIRING_Commit(PAIRING *ctx)
{
    unsigned int n;

    if ((n = ctx->nelems) != 0)
    {
        pairing_run_miller_and_accumulate(ctx, ctx->Q, ctx->P, n);
        ctx->nelems = 0;
    }
}

// Performs Final Exponentiation and verifies the pairing equation
/*
 * Prysm main path:
 *   bridge.c:avx_pairing_finalverify_ctx calls this after all worker contexts
 *   have been merged.
 */
static bool_t PAIRING_FinalVerify_vec(const PAIRING *ctx, const vec384fp12 GTsig)
{
    vec384fp12 GT;

    if (!(ctx->ctrl & AGGR_GT_SET))
        return 0;

    if (GTsig != NULL)
    {
        vec_copy(GT, GTsig, sizeof(GT));
    }
    else if (ctx->ctrl & AGGR_SIGN_SET)
    {
        AggregatedSignature AggrSign;
        POINTonE13_affine sig_e1_aff;
        POINTonE23_affine sig_e2_aff;

        switch (ctx->ctrl & MIN_SIG_OR_PK)
        {
        case AGGR_MIN_SIG:
            blst_p1_from_jacobian(&AggrSign.e1, &ctx->AggrSign.e1);
            blst_p1_to_affine((blst_p1_affine *)&sig_e1_aff, &AggrSign.e1);
            miller_loop_vec(GT, (const POINTonE23_affine *)&BLS12_381_G2,
                            &sig_e1_aff, 1);
            break;
        case AGGR_MIN_PK:
            blst_p2_from_jacobian(&AggrSign.e2, &ctx->AggrSign.e2);
            blst_p2_to_affine((blst_p2_affine *)&sig_e2_aff, &AggrSign.e2);
            miller_loop_vec(GT, &sig_e2_aff,
                            (const POINTonE13_affine *)&BLS12_381_G1, 1);
            break;
        default:
            return 0;
        }
    }
    else
    {
        vec_copy(GT, BLS12_381_Rx.p12, sizeof(GT));
    }

    conjugate_fp12(GT);
    mul_fp12(GT, GT, ctx->GT);
    final_exp_vec(GT, GT);

    return vec_is_equal(GT[0][0], BLS12_381_Rx.p2, sizeof(GT[0][0])) &
           vec_is_zero(GT[0][1], sizeof(GT) - sizeof(GT[0][0]));
}
/*
 * Prysm main path:
 *   bridge.c:avx_pairing_finalverify_ctx and older direct bridge verify
 *   wrappers call this exported final-verify shim.
 */
int pairing_finalverify_vec(const blst_pairing *ctx, const vec384fp12 GTsig)
{
    return (int)PAIRING_FinalVerify_vec(ctx, GTsig);
}

/*
 * Test/benchmark compatibility path for the older commit/finalverify flow.
 * The current Prysm one-shot path uses core_verify_pk_in_g1_v2 below.
 */
static BLST_ERROR core_verify_pk_in_g1(const POINTonE13_affine *pk,
                                       const POINTonE23_affine *signature,
                                       int hash_or_encode,
                                       const void *msg, size_t msg_len,
                                       const void *DST, size_t DST_len,
                                       const void *aug, size_t aug_len)
{
    PAIRING ctx;
    BLST_ERROR ret;

    ctx.ctrl = AGGR_UNDEFINED | (hash_or_encode ? AGGR_HASH_OR_ENCODE : 0);
    ctx.nelems = 0;
    ctx.DST = DST;
    ctx.DST_len = DST_len;

    ret = PAIRING_Aggregate_PK_in_G1_vec(&ctx, pk, 0, signature, 0, NULL, 0,
                                         msg, msg_len, aug, aug_len);
    if (ret != BLST_SUCCESS)
        return ret;

    PAIRING_Commit(&ctx);

    return PAIRING_FinalVerify_vec(&ctx, NULL) ? BLST_SUCCESS : BLST_VERIFY_FAIL;
}
BLST_ERROR core_verify_pk_in_g1_vec(const blst_p1_affine *pk,
                                    const blst_p2_affine *signature,
                                    int hash_or_encode,
                                    const void *msg, size_t msg_len,
                                    const void *DST, size_t DST_len,
                                    const void *aug, size_t aug_len)
{
    return core_verify_pk_in_g1(pk, signature, hash_or_encode, msg, msg_len, DST, DST_len, aug, aug_len);
}

/*
 * Prysm main path:
 *   signature_avx_enabled.go:verifyWithAVXMinPk and
 *   fastAggregateVerifyWithAVXMinPk
 *   -> avxbridge.VerifyMinPkAffine
 *   -> bridge.c:avx_verify_pk_in_g1_affine
 *   -> this one-shot PK-in-G1 verify path.
 */
BLST_ERROR core_verify_pk_in_g1_v2(const blst_p1_affine *pk,
                                   const blst_p2_affine *signature,
                                   int hash_or_encode,
                                   const void *msg, size_t msg_len,
                                   const void *DST, size_t DST_len,
                                   const void *aug, size_t aug_len)
{
    POINTonE23 H_jac[1];
    POINTonE23_affine Q_pair[2];
    POINTonE13_affine P_pair[2];
    vec384fp12 gt_pair[2], GT;

    if (vec_is_zero(pk, sizeof(*pk)))
        return BLST_PK_IS_INFINITY;

    if (hash_or_encode)
        hash_to_g2_vec(H_jac, msg, msg_len, DST, DST_len, aug, aug_len);
    else
        encode_to_g2_vec(H_jac, msg, msg_len, DST, DST_len, aug, aug_len);

    blst_p2_to_affine((blst_p2_affine *)&Q_pair[0], (const blst_p2 *)H_jac);
    vec_copy(&Q_pair[1], signature, sizeof(Q_pair[1]));
    vec_copy(&P_pair[0], pk, sizeof(P_pair[0]));
    vec_copy(&P_pair[1], &BLS12_381_G1, sizeof(P_pair[1]));

    if (vec_is_zero(signature, sizeof(*signature)))
    {
        miller_loop_vec(GT, &Q_pair[0], &P_pair[0], 1);
    }
    else
    {
        miller_loop_2x_unmerged(gt_pair, Q_pair, P_pair);
        conjugate_fp12(gt_pair[0]);
        mul_fp12(GT, gt_pair[1], gt_pair[0]);
    }

    final_exp_vec(GT, GT);

    return vec_is_equal(GT[0][0], BLS12_381_Rx.p2, sizeof(GT[0][0])) &
           vec_is_zero(GT[0][1], sizeof(GT) - sizeof(GT[0][0]))
               ? BLST_SUCCESS
               : BLST_VERIFY_FAIL;
}

// Helper to initialize context and perform a one-shot verification (PK in G2)
