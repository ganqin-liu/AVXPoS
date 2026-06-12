#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "batch_avx.h"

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

static void p2_quad_to_4x(pointe2_4x *out, const blst_p2 in[4])
{
    blst_p2_4x tmp;

    memcpy(tmp, in, sizeof(tmp));
    memset(out, 0, sizeof(*out));
    p2_4x_to_vec4x2x1(out->x, out->y, out->z, &tmp);
}

static void p2_4x_to_quad(blst_p2 out[4], const pointe2_4x *in)
{
    blst_p2_4x tmp;

    vec4x2x1_to_p2_4x(&tmp, in->x, in->y, in->z);
    memcpy(out, tmp, sizeof(tmp));
}

static void ref_dadd_quad(blst_p2 out[4], const blst_p2 lhs[4], const blst_p2 rhs[4])
{
    pointe2_2x2x2w va, vb, vr;

    for (int lane = 0; lane < 4; lane++)
    {
        memset(&va, 0, sizeof(va));
        memset(&vb, 0, sizeof(vb));
        p2_to_vec2x2x2(va.xy, va.zz, &lhs[lane]);
        p2_to_vec2x2x2(vb.xy, vb.zz, &rhs[lane]);
        pointe2_dadd_v2(&vr, &va, &vb);
        vec2x2x2_to_p2(&out[lane], vr.xy, vr.zz);
    }
}

static void ref_add_quad(blst_p2 out[4], const blst_p2 lhs[4], const blst_p2 rhs[4])
{
    pointe2_2x2x2w va, vb, vr;

    for (int lane = 0; lane < 4; lane++)
    {
        memset(&va, 0, sizeof(va));
        memset(&vb, 0, sizeof(vb));
        p2_to_vec2x2x2(va.xy, va.zz, &lhs[lane]);
        p2_to_vec2x2x2(vb.xy, vb.zz, &rhs[lane]);
        pointe2_add_v1(&vr, &va, &vb);
        vec2x2x2_to_p2(&out[lane], vr.xy, vr.zz);
    }
}

static void ref_double_quad(blst_p2 out[4], const blst_p2 in[4])
{
    pointe2_2x2x2w va, vr;

    for (int lane = 0; lane < 4; lane++)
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


static void scalar_to_le32(unsigned char out[32], uint64_t seed)
{
    uint64_t x = seed ^ 0x9e3779b97f4a7c15ULL;

    for (int i = 0; i < 32; i++)
    {
        x = x * 6364136223846793005ULL + 1442695040888963407ULL + (uint64_t)i;
        out[i] = (unsigned char)(x >> 56);
    }
}

static void ref_mult_quad(blst_p2 out[4], const blst_p2 in[4],
                          const byte *const scalars[4], size_t bits)
{
    for (int lane = 0; lane < 4; lane++)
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
        blst_p2 in[4], ref[4], got[4];
        pointe2_4x vin, vout;
        byte scalar_bytes[4][32];
        const byte *scalar_ptrs[4];
        size_t bits = bit_cases[i % (sizeof(bit_cases) / sizeof(bit_cases[0]))];

        for (int lane = 0; lane < 4; lane++)
            make_point(&in[lane], (uint64_t)(16 * i + lane + 1));

        if ((i % 13) == 0)
            make_inf(&in[1]);
        if ((i % 17) == 0)
            make_inf(&in[3]);

        for (int lane = 0; lane < 4; lane++)
        {
            scalar_to_le32(scalar_bytes[lane], (uint64_t)(0x4000 + 59 * i + lane));
            if ((i + lane) % 11 == 0)
                memset(scalar_bytes[lane], 0, sizeof(scalar_bytes[lane]));
            scalar_ptrs[lane] = (((i + lane) % 9) == 0) ? NULL : scalar_bytes[lane];
        }

        p2_quad_to_4x(&vin, in);
        pointe2_4x_mult_w5(&vout, &vin, scalar_ptrs, bits);
        p2_4x_to_quad(got, &vout);
        ref_mult_quad(ref, in, scalar_ptrs, bits);

        for (int lane = 0; lane < 4; lane++)
        {
            if (!eq_p2_jac(&got[lane], &ref[lane]))
            {
                fprintf(stderr, "pointe2_4x_mult_w5 mismatch: trial=%d lane=%d bits=%zu\n",
                        i, lane, bits);
                return 1;
            }
        }
    }

    printf("pointe2_4x_mult_w5 test passed (%d trials)\n", trials);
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

static int test_hash_to_g2_4x(void)
{
    enum { trials = 64, max_msg_len = 96, max_aug_len = 40, dst_len = 192 };
    unsigned char msg_buf[4][max_msg_len];
    unsigned char aug_buf[4][max_aug_len];
    unsigned char dst[dst_len];
    const unsigned char *msg_ptrs[4];
    const unsigned char *aug_ptrs[4];
    size_t msg_lens[4];
    size_t aug_lens[4];
    blst_p2 out4[4];

    for (int i = 0; i < dst_len; i++)
        dst[i] = (unsigned char)('A' + (i % 23));

    for (int trial = 0; trial < trials; trial++)
    {
        for (int lane = 0; lane < 4; lane++)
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

        hash_to_g2_4x(out4, msg_ptrs, msg_lens, dst, sizeof(dst), aug_ptrs, aug_lens);

        for (int lane = 0; lane < 4; lane++)
        {
            blst_p2 ref;

            blst_hash_to_g2(&ref, msg_ptrs[lane], msg_lens[lane],
                            dst, sizeof(dst), aug_ptrs[lane], aug_lens[lane]);
            if (!eq_p2_jac(&out4[lane], &ref))
            {
                fprintf(stderr,
                        "hash_to_g2_4x mismatch: trial=%d lane=%d msg_len=%zu aug_len=%zu\n",
                        trial, lane, msg_lens[lane], aug_lens[lane]);
                return 1;
            }
        }
    }

    printf("hash_to_g2_4x test passed (%d trials)\n", trials);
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

static int test_roundtrip(void)
{
    const int trials = 32;

    for (int i = 0; i < trials; i++)
    {
        blst_p2 in[4], got[4];
        pointe2_4x vin;

        for (int lane = 0; lane < 4; lane++)
            make_point(&in[lane], (uint64_t)(16 * i + lane + 1));

        if ((i % 5) == 0)
            make_inf(&in[1]);
        if ((i % 7) == 0)
            make_inf(&in[3]);

        p2_quad_to_4x(&vin, in);
        p2_4x_to_quad(got, &vin);

        for (int lane = 0; lane < 4; lane++)
        {
            if (!eq_p2_jac(&got[lane], &in[lane]))
            {
                fprintf(stderr, "pointe2_4x roundtrip mismatch: trial=%d lane=%d\n", i, lane);
                return 1;
            }
        }
    }

    printf("pointe2_4x roundtrip test passed (%d trials)\n", trials);
    return 0;
}

static int test_dadd(void)
{
    const int trials = 96;

    for (int i = 0; i < trials; i++)
    {
        blst_p2 lhs[4], rhs[4], ref[4], got[4];
        pointe2_4x vin_lhs, vin_rhs, vout;

        for (int lane = 0; lane < 4; lane++)
        {
            make_point(&lhs[lane], (uint64_t)(16 * i + 2 * lane + 1));
            make_point(&rhs[lane], (uint64_t)(16 * i + 2 * lane + 9));
        }

        if ((i % 13) == 0)
            make_inf(&lhs[2]);
        if ((i % 17) == 0)
            make_inf(&rhs[3]);

        p2_quad_to_4x(&vin_lhs, lhs);
        p2_quad_to_4x(&vin_rhs, rhs);
        pointe2_dadd_4x(&vout, &vin_lhs, &vin_rhs);
        p2_4x_to_quad(got, &vout);
        ref_dadd_quad(ref, lhs, rhs);

        for (int lane = 0; lane < 4; lane++)
        {
            if (!eq_p2_jac(&got[lane], &ref[lane]))
            {
                fprintf(stderr, "pointe2_dadd_4x mismatch: trial=%d lane=%d\n", i, lane);
                return 1;
            }
        }
    }

    printf("pointe2_dadd_4x test passed (%d trials)\n", trials);
    return 0;
}

static int test_add(void)
{
    const int trials = 96;

    for (int i = 0; i < trials; i++)
    {
        blst_p2 lhs[4], rhs[4], ref[4], got[4];
        pointe2_4x vin_lhs, vin_rhs, vout;

        for (int lane = 0; lane < 4; lane++)
        {
            make_point(&lhs[lane], (uint64_t)(32 * i + 2 * lane + 1));
            make_point(&rhs[lane], (uint64_t)(32 * i + 2 * lane + 17));
        }

        if ((i % 13) == 0)
            make_inf(&lhs[0]);
        if ((i % 17) == 0)
            make_inf(&rhs[3]);

        p2_quad_to_4x(&vin_lhs, lhs);
        p2_quad_to_4x(&vin_rhs, rhs);
        pointe2_add_4x(&vout, &vin_lhs, &vin_rhs);
        p2_4x_to_quad(got, &vout);
        ref_add_quad(ref, lhs, rhs);

        for (int lane = 0; lane < 4; lane++)
        {
            if (!eq_p2_jac(&got[lane], &ref[lane]))
            {
                fprintf(stderr, "pointe2_add_4x mismatch: trial=%d lane=%d\n", i, lane);
                return 1;
            }
        }
    }

    printf("pointe2_add_4x test passed (%d trials)\n", trials);
    return 0;
}

static int test_double(void)
{
    const int trials = 96;

    for (int i = 0; i < trials; i++)
    {
        blst_p2 in[4], ref[4], got[4];
        pointe2_4x vin, vout;

        for (int lane = 0; lane < 4; lane++)
            make_point(&in[lane], (uint64_t)(16 * i + lane + 1));

        if ((i % 13) == 0)
            make_inf(&in[1]);
        if ((i % 19) == 0)
            make_inf(&in[3]);

        p2_quad_to_4x(&vin, in);
        pointe2_double_4x(&vout, &vin);
        p2_4x_to_quad(got, &vout);
        ref_double_quad(ref, in);

        for (int lane = 0; lane < 4; lane++)
        {
            if (!eq_p2_jac(&got[lane], &ref[lane]))
            {
                fprintf(stderr, "pointe2_double_4x mismatch: trial=%d lane=%d\n", i, lane);
                return 1;
            }
        }
    }

    printf("pointe2_double_4x test passed (%d trials)\n", trials);
    return 0;
}

static int test_groupcheck(void)
{
    const int trials = 96;

    for (int i = 0; i < trials; i++)
    {
        blst_p2 in[4];
        uint8_t got[4], ref[4];
        bool_t got_all, ref_all = 1;

        for (int lane = 0; lane < 4; lane++)
            make_point(&in[lane], (uint64_t)(16 * i + lane + 1));

        if ((i % 7) == 0)
            make_inf(&in[0]);
        if ((i % 11) == 0)
            make_inf(&in[3]);
        if ((i % 13) == 0)
            blst_p2_cneg(&in[1], 1);
        if ((i % 17) == 0)
            blst_p2_double(&in[2], &in[2]);

        got_all = groupcheck_g2_4x(in, got);
        for (int lane = 0; lane < 4; lane++)
        {
            ref[lane] = ref_groupcheck_single(&in[lane]);
            ref_all = (bool_t)(ref_all & ref[lane]);
        }

        if (got_all != ref_all)
        {
            fprintf(stderr, "groupcheck_g2_4x mismatch: trial=%d got_all=%d ref_all=%d\n",
                    i, (int)got_all, (int)ref_all);
            return 1;
        }

        for (int lane = 0; lane < 4; lane++)
        {
            if (got[lane] != ref[lane])
            {
                fprintf(stderr,
                        "groupcheck_g2_4x mismatch: trial=%d lane=%d got=%u ref=%u\n",
                        i, lane, (unsigned)got[lane], (unsigned)ref[lane]);
                return 1;
            }
        }
    }

    printf("groupcheck_g2_4x test passed (%d trials)\n", trials);
    return 0;
}

int main(void)
{
    if (test_hash_to_g2_4x() != 0)
        return 1;
    if (test_roundtrip() != 0)
        return 1;
    if (test_add() != 0)
        return 1;
    if (test_double() != 0)
        return 1;
    if (test_mult() != 0)
        return 1;
    if (test_dadd() != 0)
        return 1;
    if (test_groupcheck() != 0)
        return 1;

    printf("all pointe2_4x tests passed\n");
    return 0;
}
