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

static void perturb_point(blst_p1 *out, int which)
{
    if (which == 0)
        out->x.l[0] ^= 1;
    else if (which == 1)
        out->y.l[0] ^= 1;
    else
        out->z.l[0] ^= 1;
}

static void dump_p1_local(const char *tag, const blst_p1 *p)
{
    fprintf(stderr, "%s\n", tag);
    fprintf(stderr, "x=");
    for (int i = 5; i >= 0; i--)
        fprintf(stderr, "%016llx", (unsigned long long)p->x.l[i]);
    fprintf(stderr, "\n");
    fprintf(stderr, "y=");
    for (int i = 5; i >= 0; i--)
        fprintf(stderr, "%016llx", (unsigned long long)p->y.l[i]);
    fprintf(stderr, "\n");
    fprintf(stderr, "z=");
    for (int i = 5; i >= 0; i--)
        fprintf(stderr, "%016llx", (unsigned long long)p->z.l[i]);
    fprintf(stderr, "\n");
}

static void p1_pair_to_2x(pointe1_2x *out, const blst_p1 in[2])
{
    uint64_t active[NWORDS];
    pointe1_2x2w tmp;

    memset(out, 0, sizeof(*out));
    for (int lane = 0; lane < 2; lane++)
    {
        const int xch = 4 + 2 * lane;
        const int ych = 0 + 2 * lane;

        memset(&tmp, 0, sizeof(tmp));
        p1_to_vec2x2(tmp.xy, tmp.zz, &in[lane]);

        get_channel_2x2w(active, tmp.xy, 2);
        set_channel_4x2w(out->xy, active, xch);
        get_channel_2x2w(active, tmp.xy, 0);
        set_channel_4x2w(out->xy, active, ych);
        get_channel_2x2w(active, tmp.zz, 2);
        set_channel_4x2w(out->zz, active, xch);
        set_channel_4x2w(out->zz, active, ych);
    }
}

static void p1_2x_to_pair(blst_p1 out[2], const pointe1_2x *in)
{
    uint64_t active[NWORDS];
    pointe1_2x2w tmp;

    for (int lane = 0; lane < 2; lane++)
    {
        const int xch = 4 + 2 * lane;
        const int ych = 0 + 2 * lane;

        memset(&tmp, 0, sizeof(tmp));
        get_channel_4x2w(active, in->xy, xch);
        set_channel_2x2w(tmp.xy, active, 2);
        get_channel_4x2w(active, in->xy, ych);
        set_channel_2x2w(tmp.xy, active, 0);
        get_channel_4x2w(active, in->zz, xch);
        set_channel_2x2w(tmp.zz, active, 2);
        set_channel_2x2w(tmp.zz, active, 0);
        vec2x2_to_p1(&out[lane], tmp.xy, tmp.zz);
    }
}

static void roundtrip_pair_local(blst_p1 out[2], const blst_p1 in[2])
{
    pointe1_2x tmp;

    p1_pair_to_2x(&tmp, in);
    p1_2x_to_pair(out, &tmp);
}

static void ref_dadd_pair(blst_p1 out[2], const blst_p1 lhs[2], const blst_p1 rhs[2])
{
    pointe1_2x2w va, vb, vr;

    for (int lane = 0; lane < 2; lane++)
    {
        memset(&va, 0, sizeof(va));
        memset(&vb, 0, sizeof(vb));
        p1_to_vec2x2(va.xy, va.zz, &lhs[lane]);
        p1_to_vec2x2(vb.xy, vb.zz, &rhs[lane]);
        pointe1_dadd_v1(&vr, &va, &vb);
        vec2x2_to_p1(&out[lane], vr.xy, vr.zz);
    }
}

static void ref_add_pair(blst_p1 out[2], const blst_p1 lhs[2], const blst_p1 rhs[2])
{
    pointe1_2x2w va, vb, vr;

    for (int lane = 0; lane < 2; lane++)
    {
        memset(&va, 0, sizeof(va));
        memset(&vb, 0, sizeof(vb));
        p1_to_vec2x2(va.xy, va.zz, &lhs[lane]);
        p1_to_vec2x2(vb.xy, vb.zz, &rhs[lane]);
        pointe1_add_v1(&vr, &va, &vb);
        vec2x2_to_p1(&out[lane], vr.xy, vr.zz);
    }
}

static void ref_double_pair(blst_p1 out[2], const blst_p1 in[2])
{
    pointe1_2x2w va, vr;

    for (int lane = 0; lane < 2; lane++)
    {
        memset(&va, 0, sizeof(va));
        p1_to_vec2x2(va.xy, va.zz, &in[lane]);
        pointe1_double_v1(&vr, &va);
        vec2x2_to_p1(&out[lane], vr.xy, vr.zz);
    }
}

static void ref_times_minus_z_pair(blst_p1 out[2], const blst_p1 in[2])
{
    pointe1_2x2w va, vr;

    for (int lane = 0; lane < 2; lane++)
    {
        memset(&va, 0, sizeof(va));
        p1_to_vec2x2(va.xy, va.zz, &in[lane]);
        pointe1_times_minus_z_vec(&vr, &va);
        vec2x2_to_p1(&out[lane], vr.xy, vr.zz);
    }
}

static void times_minus_z_2x_public(pointe1_2x *out, const pointe1_2x *in)
{
    pointe1_double_2x(out, in);
    pointe1_dadd_2x(out, out, in);
    for (size_t n = 2; n > 0; n--)
        pointe1_double_2x(out, out);

    pointe1_dadd_2x(out, out, in);
    for (size_t n = 3; n > 0; n--)
        pointe1_double_2x(out, out);

    pointe1_dadd_2x(out, out, in);
    for (size_t n = 9; n > 0; n--)
        pointe1_double_2x(out, out);

    pointe1_dadd_2x(out, out, in);
    for (size_t n = 32; n > 0; n--)
        pointe1_double_2x(out, out);

    pointe1_dadd_2x(out, out, in);
    for (size_t n = 15; n > 0; n--)
        pointe1_double_2x(out, out);

    pointe1_double_2x(out, out);
}

static void sigma_pair_ref(blst_p1 out[2], const blst_p1 in[2])
{
    static const vec384 beta = {
        TO_LIMB_T(0xcd03c9e48671f071), TO_LIMB_T(0x5dab22461fcda5d2),
        TO_LIMB_T(0x587042afd3851b95), TO_LIMB_T(0x8eb60ebe01bacb9e),
        TO_LIMB_T(0x03f97d6e83d050d2), TO_LIMB_T(0x18f0206554638741)
    };
    for (int lane = 0; lane < 2; lane++)
    {
        memcpy(&out[lane], &in[lane], sizeof(blst_p1));
        mul_fp(out[lane].z.l, in[lane].z.l, beta);
    }
}

static void sigma_2x_public(pointe1_2x *out, const pointe1_2x *in)
{
    static const vec384 beta = {
        TO_LIMB_T(0xcd03c9e48671f071), TO_LIMB_T(0x5dab22461fcda5d2),
        TO_LIMB_T(0x587042afd3851b95), TO_LIMB_T(0x8eb60ebe01bacb9e),
        TO_LIMB_T(0x03f97d6e83d050d2), TO_LIMB_T(0x18f0206554638741)
    };
    uint64_t active[NWORDS];
    vec384 zin, zout;

    memcpy(out->xy, in->xy, sizeof(out->xy));
    memset(out->zz, 0, sizeof(out->zz));

    for (int lane = 0; lane < 2; lane++)
    {
        const int xch = 4 + 2 * lane;
        const int ych = 0 + 2 * lane;

        get_channel_4x2w(active, in->zz, xch);
        conv_active_to_u64_mont48_mpi(zin, active);
        mul_fp(zout, zin, beta);
        conv_u64_mont48_to_active_mpi(active, zout);
        set_channel_4x2w(out->zz, active, xch);
        set_channel_4x2w(out->zz, active, ych);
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

static void ref_mult_pair(blst_p1 out[2], const blst_p1 in[2],
                          const byte *const scalars[2], size_t bits)
{
    for (int lane = 0; lane < 2; lane++)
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
    const int trials = 128;

    for (int i = 0; i < trials; i++)
    {
        blst_p1 in[2], ref[2], got[2];
        pointe1_2x vin, vout;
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
            scalar_to_le32(scalar_bytes[lane], (uint64_t)(0x1000 + 37 * i + lane));
            if ((i + lane) % 9 == 0)
                memset(scalar_bytes[lane], 0, sizeof(scalar_bytes[lane]));
            scalar_ptrs[lane] = (((i + lane) % 7) == 0) ? NULL : scalar_bytes[lane];
        }

        p1_pair_to_2x(&vin, in);
        pointe1_2x_mult_w5(&vout, &vin, scalar_ptrs, bits);
        p1_2x_to_pair(got, &vout);
        ref_mult_pair(ref, in, scalar_ptrs, bits);

        for (int lane = 0; lane < 2; lane++)
        {
            if (!eq_p1_jac(&got[lane], &ref[lane]))
            {
                fprintf(stderr, "pointe1_2x_mult_w5 mismatch: trial=%d lane=%d bits=%zu\n",
                        i, lane, bits);
                return 1;
            }
        }
    }

    printf("pointe1_2x_mult_w5 test passed (%d trials)\n", trials);
    return 0;
}

static int test_dadd(void)
{
    const int trials = 256;

    for (int i = 0; i < trials; i++)
    {
        blst_p1 lhs[2], rhs[2], ref[2], got[2];
        pointe1_2x vin_lhs, vin_rhs, vout;

        make_point(&lhs[0], (uint64_t)(4 * i + 1));
        make_point(&lhs[1], (uint64_t)(4 * i + 2));
        make_point(&rhs[0], (uint64_t)(4 * i + 3));
        make_point(&rhs[1], (uint64_t)(4 * i + 4));

        if ((i % 7) == 0)
            memcpy(&rhs[0], &lhs[0], sizeof(blst_p1));
        if ((i % 11) == 0)
            memcpy(&rhs[1], &lhs[1], sizeof(blst_p1));
        if ((i % 13) == 0)
            make_inf(&lhs[0]);
        if ((i % 17) == 0)
            make_inf(&rhs[1]);

        p1_pair_to_2x(&vin_lhs, lhs);
        p1_pair_to_2x(&vin_rhs, rhs);
        pointe1_dadd_2x(&vout, &vin_lhs, &vin_rhs);
        p1_2x_to_pair(got, &vout);

        ref_dadd_pair(ref, lhs, rhs);

        for (int lane = 0; lane < 2; lane++)
        {
            if (!eq_p1_jac(&got[lane], &ref[lane]))
            {
                fprintf(stderr, "pointe1_dadd_2x mismatch: trial=%d lane=%d\n", i, lane);
                return 1;
            }
        }
    }

    printf("pointe1_dadd_2x test passed (%d trials)\n", trials);
    return 0;
}

static int test_add(void)
{
    const int trials = 256;

    for (int i = 0; i < trials; i++)
    {
        blst_p1 lhs[2], rhs[2], ref[2], got[2];
        pointe1_2x vin_lhs, vin_rhs, vout;

        make_point(&lhs[0], (uint64_t)(8 * i + 1));
        make_point(&lhs[1], (uint64_t)(8 * i + 2));
        make_point(&rhs[0], (uint64_t)(8 * i + 3));
        make_point(&rhs[1], (uint64_t)(8 * i + 4));

        if ((i % 13) == 0)
            make_inf(&lhs[0]);
        if ((i % 17) == 0)
            make_inf(&rhs[1]);

        p1_pair_to_2x(&vin_lhs, lhs);
        p1_pair_to_2x(&vin_rhs, rhs);
        pointe1_add_2x(&vout, &vin_lhs, &vin_rhs);
        p1_2x_to_pair(got, &vout);

        ref_add_pair(ref, lhs, rhs);

        for (int lane = 0; lane < 2; lane++)
        {
            if (!eq_p1_jac(&got[lane], &ref[lane]))
            {
                fprintf(stderr, "pointe1_add_2x mismatch: trial=%d lane=%d\n", i, lane);
                return 1;
            }
        }
    }

    printf("pointe1_add_2x test passed (%d trials)\n", trials);
    return 0;
}

static int test_double(void)
{
    const int trials = 256;

    for (int i = 0; i < trials; i++)
    {
        blst_p1 in[2], ref[2], got[2];
        pointe1_2x vin, vout;

        make_point(&in[0], (uint64_t)(4 * i + 1));
        make_point(&in[1], (uint64_t)(4 * i + 2));

        if ((i % 13) == 0)
            make_inf(&in[0]);
        if ((i % 19) == 0)
            make_inf(&in[1]);

        p1_pair_to_2x(&vin, in);
        pointe1_double_2x(&vout, &vin);
        p1_2x_to_pair(got, &vout);

        ref_double_pair(ref, in);

        for (int lane = 0; lane < 2; lane++)
        {
            if (!eq_p1_jac(&got[lane], &ref[lane]))
            {
                fprintf(stderr, "pointe1_double_2x mismatch: trial=%d lane=%d\n", i, lane);
                return 1;
            }
        }
    }

    printf("pointe1_double_2x test passed (%d trials)\n", trials);
    return 0;
}

static int test_groupcheck(void)
{
    const int trials = 256;

    for (int i = 0; i < trials; i++)
    {
        blst_p1 in[2];
        uint8_t got_mask[2], ref_mask[2];
        int got_all, ref_all;

        make_point(&in[0], (uint64_t)(8 * i + 1));
        make_point(&in[1], (uint64_t)(8 * i + 2));

        if ((i % 5) == 0)
            make_inf(&in[0]);
        if ((i % 7) == 0)
            make_inf(&in[1]);
        if ((i % 11) == 0 && (i % 5) != 0)
            perturb_point(&in[0], 0);
        if ((i % 13) == 0 && (i % 7) != 0)
            perturb_point(&in[1], 2);

        ref_mask[0] = (uint8_t)((groupcheck_g1_vec(&in[0]) && !vec_is_zero(&in[0].z, sizeof(in[0].z))) ? 1 : 0);
        ref_mask[1] = (uint8_t)((groupcheck_g1_vec(&in[1]) && !vec_is_zero(&in[1].z, sizeof(in[1].z))) ? 1 : 0);
        ref_all = ref_mask[0] & ref_mask[1];

        got_all = groupcheck_g1_2x(in, got_mask);

        if (got_mask[0] != ref_mask[0] || got_mask[1] != ref_mask[1] || got_all != ref_all)
        {
            fprintf(stderr,
                    "groupcheck_g1_2x mismatch: trial=%d got={%u,%u}/%d ref={%u,%u}/%d\n",
                    i, got_mask[0], got_mask[1], got_all, ref_mask[0], ref_mask[1], ref_all);
            return 1;
        }
    }

    printf("groupcheck_g1_2x test passed (%d trials)\n", trials);
    return 0;
}

static int test_subgroup_chain(void)
{
    const int trials = 64;

    for (int i = 0; i < trials; i++)
    {
        blst_p1 in[2], canon[2], tmp[2], ref_sigma2[2], ref_mz2[2], got_sigma2[2], got_mz2[2];
        pointe1_2x vin, sigma1, sigma2, mz1, mz2;

        make_point(&in[0], (uint64_t)(8 * i + 1));
        make_point(&in[1], (uint64_t)(8 * i + 2));

        roundtrip_pair_local(canon, in);
        p1_pair_to_2x(&vin, in);

        sigma_2x_public(&sigma1, &vin);
        sigma_2x_public(&sigma2, &sigma1);
        p1_2x_to_pair(got_sigma2, &sigma2);

        sigma_pair_ref(tmp, canon);
        sigma_pair_ref(ref_sigma2, tmp);

        times_minus_z_2x_public(&mz1, &vin);
        p1_2x_to_pair(tmp, &mz1);
        p1_pair_to_2x(&mz1, tmp);
        times_minus_z_2x_public(&mz2, &mz1);
        p1_2x_to_pair(got_mz2, &mz2);
        blst_p1_cneg(&got_mz2[0], 1);
        blst_p1_cneg(&got_mz2[1], 1);

        ref_times_minus_z_pair(tmp, canon);
        ref_times_minus_z_pair(ref_mz2, tmp);
        blst_p1_cneg(&ref_mz2[0], 1);
        blst_p1_cneg(&ref_mz2[1], 1);

        for (int lane = 0; lane < 2; lane++)
        {
            if (!eq_p1_jac(&got_sigma2[lane], &ref_sigma2[lane]))
            {
                fprintf(stderr, "subgroup sigma2 mismatch: trial=%d lane=%d\n", i, lane);
                return 1;
            }
            if (!eq_p1_jac(&got_mz2[lane], &ref_mz2[lane]))
            {
                fprintf(stderr, "subgroup mz2 mismatch: trial=%d lane=%d\n", i, lane);
                return 1;
            }
            if (!eq_p1_jac(&got_sigma2[lane], &got_mz2[lane]))
            {
                fprintf(stderr, "subgroup relation mismatch: trial=%d lane=%d\n", i, lane);
                return 1;
            }
        }
    }

    printf("subgroup 2x chain test passed (%d trials)\n", trials);
    return 0;
}

static int test_times_minus_z(void)
{
    const int trials = 64;

    for (int i = 0; i < trials; i++)
    {
        blst_p1 in[2], canon[2], ref[2], got[2];
        pointe1_2x vin, vout;

        make_point(&in[0], (uint64_t)(8 * i + 1));
        make_point(&in[1], (uint64_t)(8 * i + 2));

        p1_pair_to_2x(&vin, in);
        times_minus_z_2x_public(&vout, &vin);
        p1_2x_to_pair(got, &vout);
        ref_times_minus_z_pair(ref, in);

        for (int lane = 0; lane < 2; lane++)
        {
            if (!eq_p1_jac(&got[lane], &ref[lane]))
            {
                fprintf(stderr, "times_minus_z_2x mismatch: trial=%d lane=%d\n", i, lane);
                return 1;
            }
        }
    }

    printf("times_minus_z_2x test passed (%d trials)\n", trials);
    return 0;
}

static int test_sigma(void)
{
    const int trials = 64;

    for (int i = 0; i < trials; i++)
    {
        blst_p1 in[2], canon[2], ref[2], got[2];
        pointe1_2x vin, vout;

        make_point(&in[0], (uint64_t)(8 * i + 1));
        make_point(&in[1], (uint64_t)(8 * i + 2));

        p1_pair_to_2x(&vin, in);
        sigma_2x_public(&vout, &vin);
        p1_2x_to_pair(got, &vout);
        roundtrip_pair_local(canon, in);
        sigma_pair_ref(ref, canon);

        for (int lane = 0; lane < 2; lane++)
        {
            if (!eq_p1_jac(&got[lane], &ref[lane]))
            {
                fprintf(stderr, "sigma_2x mismatch: trial=%d lane=%d\n", i, lane);
                dump_p1_local("input:", &in[lane]);
                dump_p1_local("got:", &got[lane]);
                dump_p1_local("ref:", &ref[lane]);
                return 1;
            }
        }
    }

    printf("sigma_2x test passed (%d trials)\n", trials);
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
    if (test_times_minus_z() != 0)
        return 1;
    if (test_sigma() != 0)
        return 1;
    if (test_subgroup_chain() != 0)
        return 1;
    if (test_groupcheck() != 0)
        return 1;

    printf("all pointe1_2x tests passed\n");
    return 0;
}
