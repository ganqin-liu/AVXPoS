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

static void make_point(blst_p1 *out, uint64_t scalar)
{
    unsigned char be[32];

    scalar_to_be32(be, scalar);
    blst_p1_mult(out, &BLS12_381_G1, be, 256);
}

static void make_inf(blst_p1 *out)
{
    memset(out, 0, sizeof(*out));
}

static void p1_quad_to_4x(pointe1_4x *out, const blst_p1 in[4])
{
    blst_p1_4x tmp;

    memcpy(tmp, in, sizeof(tmp));
    memset(out, 0, sizeof(*out));
    p1_4x_to_vec8x1(out->xy, out->zz, &tmp);
}

static void p1_4x_to_quad(blst_p1 out[4], const pointe1_4x *in)
{
    blst_p1_4x tmp;

    vec8x1_to_p1_4x(&tmp, in->xy, in->zz);
    memcpy(out, tmp, sizeof(tmp));
}

static void ref_dadd_quad(blst_p1 out[4], const blst_p1 lhs[4], const blst_p1 rhs[4])
{
    pointe1_2x2w va, vb, vr;

    for (int lane = 0; lane < 4; lane++)
    {
        memset(&va, 0, sizeof(va));
        memset(&vb, 0, sizeof(vb));
        p1_to_vec2x2(va.xy, va.zz, &lhs[lane]);
        p1_to_vec2x2(vb.xy, vb.zz, &rhs[lane]);
        pointe1_dadd_v1(&vr, &va, &vb);
        vec2x2_to_p1(&out[lane], vr.xy, vr.zz);
    }
}

static void ref_add_quad(blst_p1 out[4], const blst_p1 lhs[4], const blst_p1 rhs[4])
{
    pointe1_2x2w va, vb, vr;

    for (int lane = 0; lane < 4; lane++)
    {
        memset(&va, 0, sizeof(va));
        memset(&vb, 0, sizeof(vb));
        p1_to_vec2x2(va.xy, va.zz, &lhs[lane]);
        p1_to_vec2x2(vb.xy, vb.zz, &rhs[lane]);
        pointe1_add_v1(&vr, &va, &vb);
        vec2x2_to_p1(&out[lane], vr.xy, vr.zz);
    }
}

static void ref_double_quad(blst_p1 out[4], const blst_p1 in[4])
{
    pointe1_2x2w va, vr;

    for (int lane = 0; lane < 4; lane++)
    {
        memset(&va, 0, sizeof(va));
        p1_to_vec2x2(va.xy, va.zz, &in[lane]);
        pointe1_double_v1(&vr, &va);
        vec2x2_to_p1(&out[lane], vr.xy, vr.zz);
    }
}

static int eq_p1_jac(const blst_p1 *a, const blst_p1 *b)
{
    blst_p1 aa, bb;

    memcpy(&aa, a, sizeof(aa));
    memcpy(&bb, b, sizeof(bb));
    blst_p1_from_jacobian(&aa, &aa);
    blst_p1_from_jacobian(&bb, &bb);
    return blst_p1_is_equal(&aa, &bb);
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

static void ref_mult_quad(blst_p1 out[4], const blst_p1 in[4],
                          const byte *const scalars[4], size_t bits)
{
    for (int lane = 0; lane < 4; lane++)
    {
        if (bits == 0 || scalars[lane] == NULL)
            make_inf(&out[lane]);
        else
            blst_p1_mult(&out[lane], &in[lane], scalars[lane], bits);
    }
}

static int test_mult(void)
{
    static const size_t bit_cases[] = {0, 1, 4, 5, 6, 63, 64, 65, 127, 128, 129, 255, 256};
    const int trials = 96;

    for (int i = 0; i < trials; i++)
    {
        blst_p1 in[4], ref[4], got[4];
        pointe1_4x vin, vout;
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
            scalar_to_le32(scalar_bytes[lane], (uint64_t)(0x2000 + 53 * i + lane));
            if ((i + lane) % 11 == 0)
                memset(scalar_bytes[lane], 0, sizeof(scalar_bytes[lane]));
            scalar_ptrs[lane] = (((i + lane) % 9) == 0) ? NULL : scalar_bytes[lane];
        }

        p1_quad_to_4x(&vin, in);
        pointe1_4x_mult_w5(&vout, &vin, scalar_ptrs, bits);
        p1_4x_to_quad(got, &vout);
        ref_mult_quad(ref, in, scalar_ptrs, bits);

        for (int lane = 0; lane < 4; lane++)
        {
            if (!eq_p1_jac(&got[lane], &ref[lane]))
            {
                fprintf(stderr, "pointe1_4x_mult_w5 mismatch: trial=%d lane=%d bits=%zu\n",
                        i, lane, bits);
                return 1;
            }
        }
    }

    printf("pointe1_4x_mult_w5 test passed (%d trials)\n", trials);
    return 0;
}

static void perturb_point(blst_p1 *out, int which)
{
    if (which == 0)
        out->x.l[0] ^= 1;
    else if (which == 1)
        out->y.l[0] ^= 1;
    else
        out->z.l[0] ^= 1;
}

static int test_dadd(void)
{
    const int trials = 128;

    for (int i = 0; i < trials; i++)
    {
        blst_p1 lhs[4], rhs[4], ref[4], got[4];
        pointe1_4x vin_lhs, vin_rhs, vout;

        for (int lane = 0; lane < 4; lane++)
        {
            make_point(&lhs[lane], (uint64_t)(16 * i + 2 * lane + 1));
            make_point(&rhs[lane], (uint64_t)(16 * i + 2 * lane + 9));
        }

        if ((i % 7) == 0)
            memcpy(&rhs[0], &lhs[0], sizeof(blst_p1));
        if ((i % 11) == 0)
            memcpy(&rhs[1], &lhs[1], sizeof(blst_p1));
        if ((i % 13) == 0)
            make_inf(&lhs[2]);
        if ((i % 17) == 0)
            make_inf(&rhs[3]);

        p1_quad_to_4x(&vin_lhs, lhs);
        p1_quad_to_4x(&vin_rhs, rhs);
        pointe1_dadd_4x(&vout, &vin_lhs, &vin_rhs);
        p1_4x_to_quad(got, &vout);
        ref_dadd_quad(ref, lhs, rhs);

        for (int lane = 0; lane < 4; lane++)
        {
            if (!eq_p1_jac(&got[lane], &ref[lane]))
            {
                fprintf(stderr, "pointe1_dadd_4x mismatch: trial=%d lane=%d\n", i, lane);
                return 1;
            }
        }
    }

    printf("pointe1_dadd_4x test passed (%d trials)\n", trials);
    return 0;
}

static int test_add(void)
{
    const int trials = 128;

    for (int i = 0; i < trials; i++)
    {
        blst_p1 lhs[4], rhs[4], ref[4], got[4];
        pointe1_4x vin_lhs, vin_rhs, vout;

        for (int lane = 0; lane < 4; lane++)
        {
            make_point(&lhs[lane], (uint64_t)(32 * i + 2 * lane + 1));
            make_point(&rhs[lane], (uint64_t)(32 * i + 2 * lane + 17));
        }

        if ((i % 13) == 0)
            make_inf(&lhs[0]);
        if ((i % 17) == 0)
            make_inf(&rhs[3]);

        p1_quad_to_4x(&vin_lhs, lhs);
        p1_quad_to_4x(&vin_rhs, rhs);
        pointe1_add_4x(&vout, &vin_lhs, &vin_rhs);
        p1_4x_to_quad(got, &vout);
        ref_add_quad(ref, lhs, rhs);

        for (int lane = 0; lane < 4; lane++)
        {
            if (!eq_p1_jac(&got[lane], &ref[lane]))
            {
                fprintf(stderr, "pointe1_add_4x mismatch: trial=%d lane=%d\n", i, lane);
                return 1;
            }
        }
    }

    printf("pointe1_add_4x test passed (%d trials)\n", trials);
    return 0;
}

static int test_double(void)
{
    const int trials = 128;

    for (int i = 0; i < trials; i++)
    {
        blst_p1 in[4], ref[4], got[4];
        pointe1_4x vin, vout;

        for (int lane = 0; lane < 4; lane++)
            make_point(&in[lane], (uint64_t)(16 * i + lane + 1));

        if ((i % 13) == 0)
            make_inf(&in[1]);
        if ((i % 19) == 0)
            make_inf(&in[3]);

        p1_quad_to_4x(&vin, in);
        pointe1_double_4x(&vout, &vin);
        p1_4x_to_quad(got, &vout);
        ref_double_quad(ref, in);

        for (int lane = 0; lane < 4; lane++)
        {
            if (!eq_p1_jac(&got[lane], &ref[lane]))
            {
                fprintf(stderr, "pointe1_double_4x mismatch: trial=%d lane=%d\n", i, lane);
                return 1;
            }
        }
    }

    printf("pointe1_double_4x test passed (%d trials)\n", trials);
    return 0;
}

static int test_groupcheck(void)
{
    const int trials = 128;

    for (int i = 0; i < trials; i++)
    {
        blst_p1 in[4];
        uint8_t got_mask[4], ref_mask[4];
        int got_all, ref_all;

        for (int lane = 0; lane < 4; lane++)
            make_point(&in[lane], (uint64_t)(16 * i + lane + 1));

        if ((i % 5) == 0)
            make_inf(&in[0]);
        if ((i % 7) == 0)
            make_inf(&in[1]);
        if ((i % 11) == 0 && (i % 5) != 0)
            perturb_point(&in[2], 0);
        if ((i % 13) == 0 && (i % 7) != 0)
            perturb_point(&in[3], 2);

        ref_all = 1;
        for (int lane = 0; lane < 4; lane++)
        {
            ref_mask[lane] = (uint8_t)((groupcheck_g1_vec(&in[lane]) &&
                                        !vec_is_zero(&in[lane].z, sizeof(in[lane].z))) ? 1 : 0);
            ref_all &= ref_mask[lane];
        }

        got_all = groupcheck_g1_4x(in, got_mask);

        for (int lane = 0; lane < 4; lane++)
        {
            if (got_mask[lane] != ref_mask[lane])
            {
                fprintf(stderr,
                        "groupcheck_g1_4x mismatch: trial=%d lane=%d got=%u ref=%u\n",
                        i, lane, got_mask[lane], ref_mask[lane]);
                return 1;
            }
        }

        if (got_all != ref_all)
        {
            fprintf(stderr,
                    "groupcheck_g1_4x mismatch: trial=%d got_all=%d ref_all=%d\n",
                    i, got_all, ref_all);
            return 1;
        }
    }

    printf("groupcheck_g1_4x test passed (%d trials)\n", trials);
    return 0;
}

int main(void)
{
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

    printf("all pointe1_4x tests passed\n");
    return 0;
}
