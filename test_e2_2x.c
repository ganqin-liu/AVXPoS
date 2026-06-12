#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "batch_avx.h"

static void psi_blstp2_ref(blst_p2 *out, const blst_p2 *in);

static void scalar_to_be32(unsigned char out[32], uint64_t n)
{
    memset(out, 0, 32);
    for (int i = 0; i < 8; i++)
        out[31 - i] = (unsigned char)((n >> (8 * i)) & 0xff);
}

static void make_point(blst_p2 *out, uint64_t scalar)
{
    unsigned char be[32];

    scalar_to_be32(be, scalar);
    blst_p2_mult(out, blst_p2_generator(), be, 256);
}

static void make_inf(blst_p2 *out)
{
    memset(out, 0, sizeof(*out));
}

static void p2_pair_to_2x(pointe2_2x *out, const blst_p2 in[2])
{
    uint64_t active[NWORDS];

    memset(out, 0, sizeof(*out));
    for (int lane = 0; lane < 2; lane++)
    {
        conv_u64_mont48_to_active_mpi(active, in[lane].x.fp[0].l);
        set_channel_8x1w(out->xy, active, 4 + 2 * lane);
        conv_u64_mont48_to_active_mpi(active, in[lane].x.fp[1].l);
        set_channel_8x1w(out->xy, active, 5 + 2 * lane);

        conv_u64_mont48_to_active_mpi(active, in[lane].y.fp[0].l);
        set_channel_8x1w(out->xy, active, 0 + 2 * lane);
        conv_u64_mont48_to_active_mpi(active, in[lane].y.fp[1].l);
        set_channel_8x1w(out->xy, active, 1 + 2 * lane);

        conv_u64_mont48_to_active_mpi(active, in[lane].z.fp[0].l);
        set_channel_8x1w(out->zz, active, 4 + 2 * lane);
        set_channel_8x1w(out->zz, active, 0 + 2 * lane);
        conv_u64_mont48_to_active_mpi(active, in[lane].z.fp[1].l);
        set_channel_8x1w(out->zz, active, 5 + 2 * lane);
        set_channel_8x1w(out->zz, active, 1 + 2 * lane);
    }
}

static void p2_2x_to_pair(blst_p2 out[2], const pointe2_2x *in)
{
    uint64_t active[NWORDS];

    for (int lane = 0; lane < 2; lane++)
    {
        get_channel_8x1w(active, in->xy, 4 + 2 * lane);
        conv_active_to_u64_mont48_mpi(out[lane].x.fp[0].l, active);
        get_channel_8x1w(active, in->xy, 5 + 2 * lane);
        conv_active_to_u64_mont48_mpi(out[lane].x.fp[1].l, active);

        get_channel_8x1w(active, in->xy, 0 + 2 * lane);
        conv_active_to_u64_mont48_mpi(out[lane].y.fp[0].l, active);
        get_channel_8x1w(active, in->xy, 1 + 2 * lane);
        conv_active_to_u64_mont48_mpi(out[lane].y.fp[1].l, active);

        get_channel_8x1w(active, in->zz, 4 + 2 * lane);
        conv_active_to_u64_mont48_mpi(out[lane].z.fp[0].l, active);
        get_channel_8x1w(active, in->zz, 5 + 2 * lane);
        conv_active_to_u64_mont48_mpi(out[lane].z.fp[1].l, active);
    }
}

static void p2_2x2x2_to_pair(blst_p2 out[2], const pointe2_2x2x2 *in)
{
    uint64_t active[NWORDS];

    memset(out, 0, 2 * sizeof(*out));
    for (int lane = 0; lane < 2; lane++)
    {
        const int rech = lane == 0 ? 4 : 0;
        const int imch = lane == 0 ? 6 : 2;

        get_channel_4x2w(active, in->x, rech);
        conv_active_to_u64_mont48_mpi(out[lane].x.fp[0].l, active);
        get_channel_4x2w(active, in->x, imch);
        conv_active_to_u64_mont48_mpi(out[lane].x.fp[1].l, active);

        get_channel_4x2w(active, in->y, rech);
        conv_active_to_u64_mont48_mpi(out[lane].y.fp[0].l, active);
        get_channel_4x2w(active, in->y, imch);
        conv_active_to_u64_mont48_mpi(out[lane].y.fp[1].l, active);

        get_channel_4x2w(active, in->z, rech);
        conv_active_to_u64_mont48_mpi(out[lane].z.fp[0].l, active);
        get_channel_4x2w(active, in->z, imch);
        conv_active_to_u64_mont48_mpi(out[lane].z.fp[1].l, active);
    }
}

static void p2_pair_to_4x_duplicate(pointe2_4x *out, const blst_p2 in[2])
{
    blst_p2 quad[4];
    blst_p2_4x tmp;

    memcpy(&quad[0], &in[0], sizeof(blst_p2));
    memcpy(&quad[1], &in[1], sizeof(blst_p2));
    memcpy(&quad[2], &in[0], sizeof(blst_p2));
    memcpy(&quad[3], &in[1], sizeof(blst_p2));
    memcpy(tmp, quad, sizeof(tmp));
    memset(out, 0, sizeof(*out));
    p2_4x_to_vec4x2x1(out->x, out->y, out->z, &tmp);
}

static void p2_4x_to_pair01(blst_p2 out[2], const pointe2_4x *in)
{
    blst_p2 quad[4];
    blst_p2_4x tmp;

    vec4x2x1_to_p2_4x(&tmp, in->x, in->y, in->z);
    memcpy(quad, tmp, sizeof(quad));
    memcpy(&out[0], &quad[0], sizeof(blst_p2));
    memcpy(&out[1], &quad[1], sizeof(blst_p2));
}

static void psi_pair(blst_p2 out[2], const blst_p2 in[2])
{
    for (int lane = 0; lane < 2; lane++)
        psi_blstp2_ref(&out[lane], &in[lane]);
}

static void cneg_pair(blst_p2 out[2], const blst_p2 in[2])
{
    memcpy(out, in, 2 * sizeof(*out));
    for (int lane = 0; lane < 2; lane++)
        blst_p2_cneg(&out[lane], 1);
}

static void ref_dadd_pair(blst_p2 out[2], const blst_p2 lhs[2], const blst_p2 rhs[2])
{
    pointe2_2x2x2w va, vb, vr;

    for (int lane = 0; lane < 2; lane++)
    {
        memset(&va, 0, sizeof(va));
        memset(&vb, 0, sizeof(vb));
        p2_to_vec2x2x2(va.xy, va.zz, &lhs[lane]);
        p2_to_vec2x2x2(vb.xy, vb.zz, &rhs[lane]);
        pointe2_dadd_v2(&vr, &va, &vb);
        vec2x2x2_to_p2(&out[lane], vr.xy, vr.zz);
    }
}

static void ref_add_pair(blst_p2 out[2], const blst_p2 lhs[2], const blst_p2 rhs[2])
{
    pointe2_2x2x2w va, vb, vr;

    for (int lane = 0; lane < 2; lane++)
    {
        memset(&va, 0, sizeof(va));
        memset(&vb, 0, sizeof(vb));
        p2_to_vec2x2x2(va.xy, va.zz, &lhs[lane]);
        p2_to_vec2x2x2(vb.xy, vb.zz, &rhs[lane]);
        pointe2_add_v1(&vr, &va, &vb);
        vec2x2x2_to_p2(&out[lane], vr.xy, vr.zz);
    }
}

static void ref_double_pair(blst_p2 out[2], const blst_p2 in[2])
{
    pointe2_2x2x2w va, vr;

    for (int lane = 0; lane < 2; lane++)
    {
        memset(&va, 0, sizeof(va));
        p2_to_vec2x2x2(va.xy, va.zz, &in[lane]);
        pointe2_double_v1(&vr, &va);
        vec2x2x2_to_p2(&out[lane], vr.xy, vr.zz);
    }
}

static int eq_p2_jac(const blst_p2 *a, const blst_p2 *b)
{
    blst_p2 aa, bb;

    memcpy(&aa, a, sizeof(aa));
    memcpy(&bb, b, sizeof(bb));
    blst_p2_from_jacobian(&aa, &aa);
    blst_p2_from_jacobian(&bb, &bb);
    return blst_p2_is_equal(&aa, &bb);
}

static int eq_p2_pair_jac(const blst_p2 a[2], const blst_p2 b[2])
{
    return eq_p2_jac(&a[0], &b[0]) && eq_p2_jac(&a[1], &b[1]);
}


static void scalar_to_le32(unsigned char out[32], uint64_t seed)
{
    uint64_t x = seed ^ 0x9e3779b97f4a7c15ULL;

    for (int i = 0; i < 32; i++)
    {
        x = x * 6364136223846793005ULL + 1442695040888963407ULL + (uint64_t)i;
        out[i] = (unsigned char)(x >> 56);
    }
}

static void ref_mult_pair(blst_p2 out[2], const blst_p2 in[2],
                          const byte *const scalars[2], size_t bits)
{
    for (int lane = 0; lane < 2; lane++)
    {
        if (bits == 0 || scalars[lane] == NULL)
            make_inf(&out[lane]);
        else
            blst_p2_mult(&out[lane], &in[lane], scalars[lane], bits);
    }
}

static int test_mult(void)
{
    static const size_t bit_cases[] = {0, 1, 4, 5, 6, 63, 64, 65, 127, 128, 129, 255, 256};
    const int trials = 96;

    for (int i = 0; i < trials; i++)
    {
        blst_p2 in[2], ref[2], got[2];
        pointe2_2x vin, vout;
        byte scalar_bytes[2][32];
        const byte *scalar_ptrs[2];
        size_t bits = bit_cases[i % (sizeof(bit_cases) / sizeof(bit_cases[0]))];

        make_point(&in[0], (uint64_t)(8 * i + 1));
        make_point(&in[1], (uint64_t)(8 * i + 2));

        if ((i % 13) == 0)
            make_inf(&in[0]);
        if ((i % 17) == 0)
            make_inf(&in[1]);

        for (int lane = 0; lane < 2; lane++)
        {
            scalar_to_le32(scalar_bytes[lane], (uint64_t)(0x3000 + 41 * i + lane));
            if ((i + lane) % 9 == 0)
                memset(scalar_bytes[lane], 0, sizeof(scalar_bytes[lane]));
            scalar_ptrs[lane] = (((i + lane) % 7) == 0) ? NULL : scalar_bytes[lane];
        }

        p2_pair_to_2x(&vin, in);
        pointe2_2x_mult_w5(&vout, &vin, scalar_ptrs, bits);
        p2_2x_to_pair(got, &vout);
        ref_mult_pair(ref, in, scalar_ptrs, bits);

        for (int lane = 0; lane < 2; lane++)
        {
            if (!eq_p2_jac(&got[lane], &ref[lane]))
            {
                fprintf(stderr, "pointe2_2x_mult_w5 mismatch: trial=%d lane=%d bits=%zu\n",
                        i, lane, bits);
                return 1;
            }
        }
    }

    printf("pointe2_2x_mult_w5 test passed (%d trials)\n", trials);
    return 0;
}

static void psi_blstp2_ref(blst_p2 *out, const blst_p2 *in)
{
    pointe2_2x2x2w vin, vout;

    p2_to_vec2x2x2(vin.xy, vin.zz, in);
    psi_vec(&vout, &vin);
    vec2x2x2_to_p2(out, vout.xy, vout.zz);
}

static const vec384x Aprime_E21_ref = {
    {0},
    {TO_LIMB_T(0xe53a000003135242), TO_LIMB_T(0x01080c0fdef80285),
     TO_LIMB_T(0xe7889edbe340f6bd), TO_LIMB_T(0x0b51375126310601),
     TO_LIMB_T(0x02d6985717c744ab), TO_LIMB_T(0x1220b4e979ea5467)}};

static int test_hash_to_g2_2x(void)
{
    enum { trials = 64, max_msg_len = 96, max_aug_len = 40, dst_len = 192 };
    unsigned char msg_buf[2][max_msg_len];
    unsigned char aug_buf[2][max_aug_len];
    unsigned char dst[dst_len];
    const unsigned char *msg_ptrs[2];
    const unsigned char *aug_ptrs[2];
    size_t msg_lens[2];
    size_t aug_lens[2];
    blst_p2 out2[2];

    for (int i = 0; i < dst_len; i++)
        dst[i] = (unsigned char)('A' + (i % 23));

    for (int trial = 0; trial < trials; trial++)
    {
        for (int lane = 0; lane < 2; lane++)
        {
            const size_t ml = (size_t)((trial * 17 + lane * 29) % (max_msg_len + 1));
            const size_t al = ((trial + lane) & 1) ? 0 : (size_t)((trial * 11 + lane * 7) % (max_aug_len + 1));

            msg_lens[lane] = ml;
            aug_lens[lane] = al;
            msg_ptrs[lane] = ml ? msg_buf[lane] : NULL;
            aug_ptrs[lane] = al ? aug_buf[lane] : NULL;

            for (size_t j = 0; j < ml; j++)
                msg_buf[lane][j] = (unsigned char)((trial * 31 + lane * 13 + (int)j * 7 + 0x42) & 0xff);
            for (size_t j = 0; j < al; j++)
                aug_buf[lane][j] = (unsigned char)((trial * 19 + lane * 5 + (int)j * 11 + 0x24) & 0xff);
        }

        hash_to_g2_2x(out2, msg_ptrs, msg_lens, dst, sizeof(dst), aug_ptrs, aug_lens);

        for (int lane = 0; lane < 2; lane++)
        {
            blst_p2 ref;

            blst_hash_to_g2(&ref, msg_ptrs[lane], msg_lens[lane],
                            dst, sizeof(dst), aug_ptrs[lane], aug_lens[lane]);
            if (!eq_p2_jac(&out2[lane], &ref))
            {
                fprintf(stderr,
                        "hash_to_g2_2x mismatch: trial=%d lane=%d msg_len=%zu aug_len=%zu\n",
                        trial, lane, msg_lens[lane], aug_lens[lane]);
                return 1;
            }
        }
    }

    printf("hash_to_g2_2x test passed (%d trials)\n", trials);
    return 0;
}

static uint8_t ref_groupcheck_single(const blst_p2 *in)
{
    pointe2_2x2x2w p0, mz;
    blst_p2 lhs, rhs;

    if (blst_p2_is_inf(in))
        return 0;

    memset(&p0, 0, sizeof(p0));
    p2_to_vec2x2x2(p0.xy, p0.zz, in);
    pointe2_times_minus_z_vec(&mz, &p0);
    vec2x2x2_to_p2(&lhs, mz.xy, mz.zz);
    blst_p2_cneg(&lhs, 1);

    psi_blstp2_ref(&rhs, in);
    blst_p2_from_jacobian(&lhs, &lhs);
    blst_p2_from_jacobian(&rhs, &rhs);
    return (uint8_t)(blst_p2_is_equal(&lhs, &rhs) ? 1 : 0);
}

static int test_dadd(void)
{
    const int trials = 128;

    for (int i = 0; i < trials; i++)
    {
        blst_p2 lhs[2], rhs[2], ref[2], got[2];
        pointe2_2x vin_lhs, vin_rhs, vout;

        make_point(&lhs[0], (uint64_t)(4 * i + 1));
        make_point(&lhs[1], (uint64_t)(4 * i + 2));
        make_point(&rhs[0], (uint64_t)(4 * i + 3));
        make_point(&rhs[1], (uint64_t)(4 * i + 4));

        if ((i % 7) == 0)
            memcpy(&rhs[0], &lhs[0], sizeof(blst_p2));
        if ((i % 11) == 0)
            memcpy(&rhs[1], &lhs[1], sizeof(blst_p2));
        if ((i % 13) == 0)
            make_inf(&lhs[0]);
        if ((i % 17) == 0)
            make_inf(&rhs[1]);

        p2_pair_to_2x(&vin_lhs, lhs);
        p2_pair_to_2x(&vin_rhs, rhs);
        pointe2_dadd_2x(&vout, &vin_lhs, &vin_rhs);
        p2_2x_to_pair(got, &vout);
        ref_dadd_pair(ref, lhs, rhs);

        for (int lane = 0; lane < 2; lane++)
        {
            if (!eq_p2_jac(&got[lane], &ref[lane]))
            {
                fprintf(stderr, "pointe2_dadd_2x mismatch: trial=%d lane=%d\n", i, lane);
                return 1;
            }
        }
    }

    printf("pointe2_dadd_2x test passed (%d trials)\n", trials);
    return 0;
}

static int test_add(void)
{
    const int trials = 128;

    for (int i = 0; i < trials; i++)
    {
        blst_p2 lhs[2], rhs[2], ref[2], got[2];
        pointe2_2x vin_lhs, vin_rhs, vout;

        make_point(&lhs[0], (uint64_t)(8 * i + 1));
        make_point(&lhs[1], (uint64_t)(8 * i + 2));
        make_point(&rhs[0], (uint64_t)(8 * i + 3));
        make_point(&rhs[1], (uint64_t)(8 * i + 4));

        if ((i % 13) == 0)
            make_inf(&lhs[0]);
        if ((i % 17) == 0)
            make_inf(&rhs[1]);

        p2_pair_to_2x(&vin_lhs, lhs);
        p2_pair_to_2x(&vin_rhs, rhs);
        pointe2_add_2x(&vout, &vin_lhs, &vin_rhs);
        p2_2x_to_pair(got, &vout);
        ref_add_pair(ref, lhs, rhs);

        for (int lane = 0; lane < 2; lane++)
        {
            if (!eq_p2_jac(&got[lane], &ref[lane]))
            {
                fprintf(stderr, "pointe2_add_2x mismatch: trial=%d lane=%d\n", i, lane);
                return 1;
            }
        }
    }

    printf("pointe2_add_2x test passed (%d trials)\n", trials);
    return 0;
}

static int test_double(void)
{
    const int trials = 128;

    for (int i = 0; i < trials; i++)
    {
        blst_p2 in[2], ref[2], got[2];
        pointe2_2x vin, vout;

        make_point(&in[0], (uint64_t)(4 * i + 1));
        make_point(&in[1], (uint64_t)(4 * i + 2));

        if ((i % 13) == 0)
            make_inf(&in[0]);
        if ((i % 19) == 0)
            make_inf(&in[1]);

        p2_pair_to_2x(&vin, in);
        pointe2_double_2x(&vout, &vin);
        p2_2x_to_pair(got, &vout);
        ref_double_pair(ref, in);

        for (int lane = 0; lane < 2; lane++)
        {
            if (!eq_p2_jac(&got[lane], &ref[lane]))
            {
                fprintf(stderr, "pointe2_double_2x mismatch: trial=%d lane=%d\n", i, lane);
                return 1;
            }
        }
    }

    printf("pointe2_double_2x test passed (%d trials)\n", trials);
    return 0;
}

static int test_groupcheck(void)
{
    const int trials = 128;

    for (int i = 0; i < trials; i++)
    {
        blst_p2 in[2];
        uint8_t got[2], ref[2];
        bool_t got_all, ref_all;

        make_point(&in[0], (uint64_t)(8 * i + 1));
        make_point(&in[1], (uint64_t)(8 * i + 2));

        if ((i % 7) == 0)
            make_inf(&in[0]);
        if ((i % 11) == 0)
            make_inf(&in[1]);
        if ((i % 13) == 0)
            blst_p2_cneg(&in[0], 1);
        if ((i % 17) == 0)
            blst_p2_double(&in[1], &in[1]);

        got_all = groupcheck_g2_2x(in, got);
        ref[0] = ref_groupcheck_single(&in[0]);
        ref[1] = ref_groupcheck_single(&in[1]);
        ref_all = (bool_t)(ref[0] & ref[1]);

        if (got[0] != ref[0] || got[1] != ref[1] || got_all != ref_all)
        {
            fprintf(stderr,
                    "groupcheck_g2_2x mismatch: trial=%d got=(%u,%u,%u) ref=(%u,%u,%u)\n",
                    i, (unsigned)got_all, (unsigned)got[0], (unsigned)got[1],
                    (unsigned)ref_all, (unsigned)ref[0], (unsigned)ref[1]);
            return 1;
        }
    }

    printf("groupcheck_g2_2x test passed (%d trials)\n", trials);
    return 0;
}

int main(void)
{
    if (test_hash_to_g2_2x() != 0)
        return 1;
    if (test_dadd() != 0)
        return 1;
    if (test_add() != 0)
        return 1;
    if (test_double() != 0)
        return 1;
    if (test_mult() != 0)
        return 1;
    if (test_groupcheck() != 0)
        return 1;

    printf("all pointe2_2x tests passed\n");
    return 0;
}
