#include "fp12_avx.h"
#include "batch_avx.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const vec384x Aprime_E21_test = {
    {0},
    {TO_LIMB_T(0xe53a000003135242), TO_LIMB_T(0x01080c0fdef80285),
     TO_LIMB_T(0xe7889edbe340f6bd), TO_LIMB_T(0x0b51375126310601),
     TO_LIMB_T(0x02d6985717c744ab), TO_LIMB_T(0x1220b4e979ea5467)}};

static const vec384 Aprime_E11_test = {
    TO_LIMB_T(0x2f65aa0e9af5aa51), TO_LIMB_T(0x86464c2d1e8416c3),
    TO_LIMB_T(0xb85ce591b7bd31e2), TO_LIMB_T(0x27e11c91b5f24e7c),
    TO_LIMB_T(0x28376eda6bfc1835), TO_LIMB_T(0x155455c3e5071d85)};

static void scalar_to_be32_test(unsigned char out[32], uint64_t n)
{
    memset(out, 0, 32);
    for (int i = 0; i < 8; i++)
        out[31 - i] = (unsigned char)((n >> (8 * i)) & 0xff);
}

static void scalar_to_le32_test(unsigned char out[32], uint64_t seed)
{
    uint64_t x = seed ^ 0x9e3779b97f4a7c15ULL;

    for (int i = 0; i < 32; i++)
    {
        x = x * 6364136223846793005ULL + 1442695040888963407ULL + (uint64_t)i;
        out[i] = (unsigned char)(x >> 56);
    }
}

static void make_p1_point_test(blst_p1 *out, uint64_t scalar)
{
    unsigned char be[32];

    scalar_to_be32_test(be, scalar);
    blst_p1_mult(out, &BLS12_381_G1, be, 256);
}

static void make_p2_point_test(blst_p2 *out, uint64_t scalar)
{
    unsigned char be[32];

    scalar_to_be32_test(be, scalar);
    blst_p2_mult(out, blst_p2_generator(), be, 256);
}

static void make_p1_inf_test(blst_p1 *out)
{
    memset(out, 0, sizeof(*out));
}

static void make_p2_inf_test(blst_p2 *out)
{
    memset(out, 0, sizeof(*out));
}

static void make_p1_comp_inf_test(byte out[48])
{
    memset(out, 0, 48);
    out[0] = 0xC0;
}

static void make_p2_comp_inf_test(byte out[96])
{
    memset(out, 0, 96);
    out[0] = 0xC0;
}

static int eq_p1_jac_test(const blst_p1 *a, const blst_p1 *b)
{
    blst_p1 aa, bb;

    memcpy(&aa, a, sizeof(aa));
    memcpy(&bb, b, sizeof(bb));
    blst_p1_from_jacobian(&aa, &aa);
    blst_p1_from_jacobian(&bb, &bb);
    return blst_p1_is_equal(&aa, &bb);
}

static int eq_p2_jac_test(const blst_p2 *a, const blst_p2 *b)
{
    blst_p2 aa, bb;

    memcpy(&aa, a, sizeof(aa));
    memcpy(&bb, b, sizeof(bb));
    blst_p2_from_jacobian(&aa, &aa);
    blst_p2_from_jacobian(&bb, &bb);
    return blst_p2_is_equal(&aa, &bb);
}

static void ref_p1_oct_add(blst_p1 out[8], const blst_p1 lhs[8], const blst_p1 rhs[8])
{
    for (int lane = 0; lane < 8; lane++)
        blst_p1_add_or_double(&out[lane], &lhs[lane], &rhs[lane], NULL);
}

static void ref_p1_oct_double(blst_p1 out[8], const blst_p1 in[8])
{
    for (int lane = 0; lane < 8; lane++)
        blst_p1_double(&out[lane], &in[lane]);
}

static void ref_p1_oct_mult(blst_p1 out[8], const blst_p1 in[8],
                            const byte *const scalars[8], size_t bits)
{
    for (int lane = 0; lane < 8; lane++)
    {
        if (bits == 0 || scalars[lane] == NULL)
            make_p1_inf_test(&out[lane]);
        else
            blst_p1_mult(&out[lane], &in[lane], scalars[lane], bits);
    }
}

static void ref_p2_oct_add(blst_p2 out[8], const blst_p2 lhs[8], const blst_p2 rhs[8])
{
    for (int lane = 0; lane < 8; lane++)
        blst_p2_add_or_double(&out[lane], &lhs[lane], &rhs[lane], NULL);
}

static void ref_p2_oct_double(blst_p2 out[8], const blst_p2 in[8])
{
    for (int lane = 0; lane < 8; lane++)
        blst_p2_double(&out[lane], &in[lane]);
}

static void ref_p2_oct_mult(blst_p2 out[8], const blst_p2 in[8],
                            const byte *const scalars[8], size_t bits)
{
    for (int lane = 0; lane < 8; lane++)
    {
        if (bits == 0 || scalars[lane] == NULL)
            make_p2_inf_test(&out[lane]);
        else
            blst_p2_mult(&out[lane], &in[lane], scalars[lane], bits);
    }
}

static void zero_fp_8x1w_test(fp_8x1w r)
{
    int i;
    for (i = 0; i < NWORDS; i++)
        r[i] = _mm512_setzero_si512();
}

static void set_const_fp_from_vec384_8x1w_test(fp_8x1w r, const vec384 c)
{
    uint64_t r48[NWORDS];
    int i;

    conv_64to48_mpi(r48, c, NWORDS, SWORDS);
    for (i = 0; i < NWORDS; i++)
        r[i] = _mm512_set1_epi64((long long)r48[i]);
}

static int test_hash_to_g2_8x(void)
{
    static const char *msgs[8] = {
        "m0", "m1", "m2", "m3", "m4", "m5", "m6", "m7"};
    static const size_t lens[8] = {2, 2, 2, 2, 2, 2, 2, 2};
    static const char *augs[8] = {
        "a0", "a1", "a2", "a3", "a4", "a5", "a6", "a7"};
    static const size_t aug_lens[8] = {2, 2, 2, 2, 2, 2, 2, 2};
    static const char dst[] = "AVX8_TEST_DST";
    const unsigned char *msg_ptrs[8];
    const unsigned char *aug_ptrs[8];
    blst_p2 out8[8];
    int i;

    for (i = 0; i < 8; i++)
    {
        msg_ptrs[i] = (const unsigned char *)msgs[i];
        aug_ptrs[i] = (const unsigned char *)augs[i];
    }

    hash_to_g2_8x(out8, msg_ptrs, lens,
                  (const unsigned char *)dst, strlen(dst),
                  aug_ptrs, aug_lens);

    for (i = 0; i < 8; i++)
    {
        blst_p2 ref;
        blst_hash_to_g2(&ref, msg_ptrs[i], lens[i],
                        (const unsigned char *)dst, strlen(dst),
                        aug_ptrs[i], aug_lens[i]);
        if (memcmp(&ref, &out8[i], sizeof(ref)) != 0)
        {
            printf("[FAIL] hash_to_g2_8x lane=%d\n", i);
            return 1;
        }
    }

    return 0;
}

static int test_uncompress_g1_batch8_v8x(void)
{
    byte enc[8][48];
    blst_p1 jac;
    blst_p1_affine aff, got[8], ref[8];
    int lane;

    for (lane = 0; lane < 8; lane++)
    {
        if (lane == 6 || lane == 7)
        {
            make_p1_comp_inf_test(enc[lane]);
            continue;
        }
        make_p1_point_test(&jac, (uint64_t)(lane + 1) * 17);
        blst_p1_to_affine(&aff, &jac);
        blst_p1_affine_compress(enc[lane], &aff);
    }

    if (!blst_p1s_uncompress_batch8_v8x(got, &enc[0][0], 8))
    {
        printf("[FAIL] g1 uncompress batch8 valid returned false\n");
        return 1;
    }

    for (lane = 0; lane < 8; lane++)
    {
        BLST_ERROR err = blst_p1_uncompress(&ref[lane], enc[lane]);
        if (err != BLST_SUCCESS)
        {
            printf("[FAIL] g1 scalar uncompress valid lane=%d err=%d\n", lane, (int)err);
            return 1;
        }
        if (memcmp(&got[lane], &ref[lane], sizeof(ref[lane])) != 0)
        {
            printf("[FAIL] g1 uncompress batch8 mismatch lane=%d\n", lane);
            return 1;
        }
    }

    memcpy(enc[3], enc[2], 48);
    enc[3][0] &= 0x7f;
    if (blst_p1s_uncompress_batch8_v8x(got, &enc[0][0], 8))
    {
        printf("[FAIL] g1 uncompress batch8 invalid returned true\n");
        return 1;
    }
    if (blst_p1_uncompress(&ref[3], enc[3]) == BLST_SUCCESS)
    {
        printf("[FAIL] g1 scalar uncompress invalid lane accepted\n");
        return 1;
    }

    return 0;
}

static int test_uncompress_g1_batch4_v4x(void)
{
    byte enc[4][48];
    blst_p1 jac;
    blst_p1_affine aff, got[4], ref[4];
    int lane;

    for (lane = 0; lane < 4; lane++)
    {
        if (lane == 3)
        {
            make_p1_comp_inf_test(enc[lane]);
            continue;
        }
        make_p1_point_test(&jac, (uint64_t)(lane + 1) * 23);
        blst_p1_to_affine(&aff, &jac);
        blst_p1_affine_compress(enc[lane], &aff);
    }

    if (!blst_p1s_uncompress_batch4_v4x(got, &enc[0][0], 4))
    {
        printf("[FAIL] g1 uncompress batch4 valid returned false\n");
        return 1;
    }

    for (lane = 0; lane < 4; lane++)
    {
        BLST_ERROR err = blst_p1_uncompress(&ref[lane], enc[lane]);
        if (err != BLST_SUCCESS)
        {
            printf("[FAIL] g1 scalar uncompress batch4 valid lane=%d err=%d\n", lane, (int)err);
            return 1;
        }
        if (memcmp(&got[lane], &ref[lane], sizeof(ref[lane])) != 0)
        {
            vec384 negy;
            vec384 got_norm, ref_norm;
            vec768 wide;
            int xeq = memcmp(got[lane].x.l, ref[lane].x.l, sizeof(ref[lane].x.l)) == 0;
            int yeq = memcmp(got[lane].y.l, ref[lane].y.l, sizeof(ref[lane].y.l)) == 0;
            cneg_fp(negy, ref[lane].y.l, 1);
            vec_zero(wide, sizeof(wide));
            vec_copy(wide, got[lane].y.l, sizeof(vec384));
            redc_fp(got_norm, wide);
            vec_zero(wide, sizeof(wide));
            vec_copy(wide, ref[lane].y.l, sizeof(vec384));
            redc_fp(ref_norm, wide);
            printf("[FAIL] g1 uncompress batch4 mismatch lane=%d\n", lane);
            printf("       xeq=%d yeq=%d yneg=%d sign=%u gotlsb=%llu reflsb=%llu\n",
                   xeq, yeq, memcmp(got[lane].y.l, negy, sizeof(negy)) == 0,
                   (unsigned)((enc[lane][0] >> 5) & 1u),
                   (unsigned long long)(got_norm[0] & 1u),
                   (unsigned long long)(ref_norm[0] & 1u));
            return 1;
        }
    }

    memcpy(enc[1], enc[0], 48);
    enc[1][0] &= 0x7f;
    if (blst_p1s_uncompress_batch4_v4x(got, &enc[0][0], 4))
    {
        printf("[FAIL] g1 uncompress batch4 invalid returned true\n");
        return 1;
    }
    if (blst_p1_uncompress(&ref[1], enc[1]) == BLST_SUCCESS)
    {
        printf("[FAIL] g1 scalar uncompress batch4 invalid lane accepted\n");
        return 1;
    }

    return 0;
}

static int test_uncompress_g2_batch8_v8x(void)
{
    byte enc[8][96];
    blst_p2 jac;
    blst_p2_affine aff, got[8], ref[8];
    int lane;

    for (lane = 0; lane < 8; lane++)
    {
        if (lane == 6 || lane == 7)
        {
            make_p2_comp_inf_test(enc[lane]);
            continue;
        }
        make_p2_point_test(&jac, (uint64_t)(lane + 1) * 19);
        blst_p2_to_affine(&aff, &jac);
        blst_p2_affine_compress(enc[lane], &aff);
    }

    if (!blst_p2s_uncompress_batch8_v8x(got, &enc[0][0], 8))
    {
        printf("[FAIL] g2 uncompress batch8 valid returned false\n");
        return 1;
    }

    for (lane = 0; lane < 8; lane++)
    {
        BLST_ERROR err = blst_p2_uncompress(&ref[lane], enc[lane]);
        if (err != BLST_SUCCESS)
        {
            printf("[FAIL] g2 scalar uncompress valid lane=%d err=%d\n", lane, (int)err);
            return 1;
        }
        if (memcmp(&got[lane], &ref[lane], sizeof(ref[lane])) != 0)
        {
            printf("[FAIL] g2 uncompress batch8 mismatch lane=%d\n", lane);
            return 1;
        }
    }

    memcpy(enc[4], enc[1], 96);
    enc[4][0] &= 0x7f;
    if (blst_p2s_uncompress_batch8_v8x(got, &enc[0][0], 8))
    {
        printf("[FAIL] g2 uncompress batch8 invalid returned true\n");
        return 1;
    }
    if (blst_p2_uncompress(&ref[4], enc[4]) == BLST_SUCCESS)
    {
        printf("[FAIL] g2 scalar uncompress invalid lane accepted\n");
        return 1;
    }

    return 0;
}

static int test_uncompress_g2_batch4_v4x(void)
{
    byte enc[4][96];
    blst_p2 jac;
    blst_p2_affine aff, got[4], ref[4];
    int lane;

    for (lane = 0; lane < 4; lane++)
    {
        if (lane == 3)
        {
            make_p2_comp_inf_test(enc[lane]);
            continue;
        }
        make_p2_point_test(&jac, (uint64_t)(lane + 1) * 19);
        blst_p2_to_affine(&aff, &jac);
        blst_p2_affine_compress(enc[lane], &aff);
    }

    if (!blst_p2s_uncompress_batch4_v4x(got, &enc[0][0], 4))
    {
        printf("[FAIL] g2 uncompress batch4 valid returned false\n");
        return 1;
    }

    for (lane = 0; lane < 4; lane++)
    {
        BLST_ERROR err = blst_p2_uncompress(&ref[lane], enc[lane]);
        if (err != BLST_SUCCESS)
        {
            printf("[FAIL] g2 scalar uncompress batch4 valid lane=%d err=%d\n", lane, (int)err);
            return 1;
        }
        if (memcmp(&got[lane], &ref[lane], sizeof(ref[lane])) != 0)
        {
            printf("[FAIL] g2 uncompress batch4 mismatch lane=%d\n", lane);
            return 1;
        }
    }

    memcpy(enc[1], enc[0], 96);
    enc[1][0] &= 0x7f;
    if (blst_p2s_uncompress_batch4_v4x(got, &enc[0][0], 4))
    {
        printf("[FAIL] g2 uncompress batch4 invalid returned true\n");
        return 1;
    }
    if (blst_p2_uncompress(&ref[1], enc[1]) == BLST_SUCCESS)
    {
        printf("[FAIL] g2 scalar uncompress batch4 invalid lane accepted\n");
        return 1;
    }

    return 0;
}

static int test_hash_to_g1_8x(void)
{
    static const char *msgs[8] = {
        "g1m0", "g1m1", "g1m2", "g1m3", "g1m4", "g1m5", "g1m6", "g1m7"};
    static const size_t lens[8] = {4, 4, 4, 4, 4, 4, 4, 4};
    static const char *augs[8] = {
        "u0", "u1", "u2", "u3", "u4", "u5", "u6", "u7"};
    static const size_t aug_lens[8] = {2, 2, 2, 2, 2, 2, 2, 2};
    static const char dst[] = "AVX8_TEST_DST_G1";
    const unsigned char *msg_ptrs[8];
    const unsigned char *aug_ptrs[8];
    blst_p1 out8[8];
    int i;

    for (i = 0; i < 8; i++)
    {
        msg_ptrs[i] = (const unsigned char *)msgs[i];
        aug_ptrs[i] = (const unsigned char *)augs[i];
    }

    hash_to_g1_8x(out8, msg_ptrs, lens,
                  (const unsigned char *)dst, strlen(dst),
                  aug_ptrs, aug_lens);

    for (i = 0; i < 8; i++)
    {
        blst_p1 ref;
        blst_hash_to_g1(&ref, msg_ptrs[i], lens[i],
                        (const unsigned char *)dst, strlen(dst),
                        aug_ptrs[i], aug_lens[i]);
        if (memcmp(&ref, &out8[i], sizeof(ref)) != 0)
        {
            printf("[FAIL] hash_to_g1_8x lane=%d\n", i);
            return 1;
        }
    }

    return 0;
}

static int test_encode_to_g1_8x(void)
{
    static const char *msgs[8] = {
        "eg1m0", "eg1m1", "eg1m2", "eg1m3", "eg1m4", "eg1m5", "eg1m6", "eg1m7"};
    static const size_t lens[8] = {5, 5, 5, 5, 5, 5, 5, 5};
    static const char *augs[8] = {
        "ea0", "ea1", "ea2", "ea3", "ea4", "ea5", "ea6", "ea7"};
    static const size_t aug_lens[8] = {3, 3, 3, 3, 3, 3, 3, 3};
    static const char dst[] = "AVX8_TEST_ENCODE_DST_G1";
    const unsigned char *msg_ptrs[8];
    const unsigned char *aug_ptrs[8];
    blst_p1 out8[8];
    int i;

    for (i = 0; i < 8; i++)
    {
        msg_ptrs[i] = (const unsigned char *)msgs[i];
        aug_ptrs[i] = (const unsigned char *)augs[i];
    }

    encode_to_g1_8x(out8, msg_ptrs, lens,
                    (const unsigned char *)dst, strlen(dst),
                    aug_ptrs, aug_lens);

    for (i = 0; i < 8; i++)
    {
        blst_p1 ref;
        encode_to_g1_vec(&ref, msg_ptrs[i], lens[i],
                         (const unsigned char *)dst, strlen(dst),
                         aug_ptrs[i], aug_lens[i]);
        if (memcmp(&ref, &out8[i], sizeof(ref)) != 0)
        {
            printf("[FAIL] encode_to_g1_8x lane=%d\n", i);
            return 1;
        }
    }

    return 0;
}

static int test_hash_to_g1_8x_varlen(void)
{
    static const unsigned char m1[] = {0x01};
    static const unsigned char m2[] = {0x02, 0x03, 0x04};
    static const unsigned char m3[] = {0x11, 0x22, 0x00, 0x44, 0x55, 0x66, 0x77};
    static const unsigned char m4[] = "lane4 message for g1 xmd batch";
    static const unsigned char m5[] = {0xa5, 0x5a, 0xc3, 0x3c, 0x7e, 0xe7, 0x19, 0x91, 0x00, 0xff};
    static const unsigned char m6[] = "short";
    static const unsigned char m7[] = "very very long lane7 message for expand_message_xmd_8x g1";
    static const unsigned char a1[] = "A";
    static const unsigned char a3[] = "aug-3";
    static const unsigned char a4[] = {0x00, 0x10, 0x20, 0x30};
    static const unsigned char a6[] = "aug-six";
    static const unsigned char a7[] = "aug-seven-xxxxxxxx";
    const unsigned char *msg_ptrs[8];
    const unsigned char *aug_ptrs[8];
    size_t msg_lens[8];
    size_t aug_lens[8];
    unsigned char dst[300];
    blst_p1 out8[8];
    int i;

    msg_ptrs[0] = NULL;
    msg_ptrs[1] = m1;
    msg_ptrs[2] = m2;
    msg_ptrs[3] = m3;
    msg_ptrs[4] = m4;
    msg_ptrs[5] = m5;
    msg_ptrs[6] = m6;
    msg_ptrs[7] = m7;

    msg_lens[0] = 0;
    msg_lens[1] = sizeof(m1);
    msg_lens[2] = sizeof(m2);
    msg_lens[3] = sizeof(m3);
    msg_lens[4] = sizeof(m4) - 1;
    msg_lens[5] = sizeof(m5);
    msg_lens[6] = sizeof(m6) - 1;
    msg_lens[7] = sizeof(m7) - 1;

    aug_ptrs[0] = NULL;
    aug_ptrs[1] = a1;
    aug_ptrs[2] = NULL;
    aug_ptrs[3] = a3;
    aug_ptrs[4] = a4;
    aug_ptrs[5] = NULL;
    aug_ptrs[6] = a6;
    aug_ptrs[7] = a7;

    aug_lens[0] = 0;
    aug_lens[1] = sizeof(a1) - 1;
    aug_lens[2] = 0;
    aug_lens[3] = sizeof(a3) - 1;
    aug_lens[4] = sizeof(a4);
    aug_lens[5] = 0;
    aug_lens[6] = sizeof(a6) - 1;
    aug_lens[7] = sizeof(a7) - 1;

    for (i = 0; i < (int)sizeof(dst); i++)
        dst[i] = (unsigned char)('A' + (i % 26));

    hash_to_g1_8x(out8, msg_ptrs, msg_lens, dst, sizeof(dst), aug_ptrs, aug_lens);

    for (i = 0; i < 8; i++)
    {
        blst_p1 ref;
        const unsigned char *m = msg_ptrs[i];
        const unsigned char *a = aug_ptrs[i];
        size_t ml = msg_lens[i];
        size_t al = aug_lens[i];

        blst_hash_to_g1(&ref, m, ml, dst, sizeof(dst), a, al);
        if (memcmp(&ref, &out8[i], sizeof(ref)) != 0)
        {
            printf("[FAIL] hash_to_g1_8x varlen lane=%d\n", i);
            return 1;
        }
    }

    return 0;
}

static int test_hash_to_g2_8x_varlen(void)
{
    static const unsigned char m1[] = {0x01};
    static const unsigned char m2[] = {0x02, 0x03, 0x04};
    static const unsigned char m3[] = {0x11, 0x22, 0x00, 0x44, 0x55, 0x66, 0x77};
    static const unsigned char m4[] = "lane4 message for xmd batch";
    static const unsigned char m5[] = {0xa5, 0x5a, 0xc3, 0x3c, 0x7e, 0xe7, 0x19, 0x91, 0x00, 0xff};
    static const unsigned char m6[] = "short";
    static const unsigned char m7[] = "very very long lane7 message for expand_message_xmd_8x";
    static const unsigned char a1[] = "A";
    static const unsigned char a3[] = "aug-3";
    static const unsigned char a4[] = {0x00, 0x10, 0x20, 0x30};
    static const unsigned char a6[] = "aug-six";
    static const unsigned char a7[] = "aug-seven-xxxxxxxx";
    const unsigned char *msg_ptrs[8];
    const unsigned char *aug_ptrs[8];
    size_t msg_lens[8];
    size_t aug_lens[8];
    unsigned char dst[300];
    blst_p2 out8[8];
    int i;

    msg_ptrs[0] = NULL;
    msg_ptrs[1] = m1;
    msg_ptrs[2] = m2;
    msg_ptrs[3] = m3;
    msg_ptrs[4] = m4;
    msg_ptrs[5] = m5;
    msg_ptrs[6] = m6;
    msg_ptrs[7] = m7;

    msg_lens[0] = 0;
    msg_lens[1] = sizeof(m1);
    msg_lens[2] = sizeof(m2);
    msg_lens[3] = sizeof(m3);
    msg_lens[4] = sizeof(m4) - 1;
    msg_lens[5] = sizeof(m5);
    msg_lens[6] = sizeof(m6) - 1;
    msg_lens[7] = sizeof(m7) - 1;

    aug_ptrs[0] = NULL;
    aug_ptrs[1] = a1;
    aug_ptrs[2] = NULL;
    aug_ptrs[3] = a3;
    aug_ptrs[4] = a4;
    aug_ptrs[5] = NULL;
    aug_ptrs[6] = a6;
    aug_ptrs[7] = a7;

    aug_lens[0] = 0;
    aug_lens[1] = sizeof(a1) - 1;
    aug_lens[2] = 0;
    aug_lens[3] = sizeof(a3) - 1;
    aug_lens[4] = sizeof(a4);
    aug_lens[5] = 0;
    aug_lens[6] = sizeof(a6) - 1;
    aug_lens[7] = sizeof(a7) - 1;

    for (i = 0; i < (int)sizeof(dst); i++)
        dst[i] = (unsigned char)('A' + (i % 26));

    hash_to_g2_8x(out8, msg_ptrs, msg_lens, dst, sizeof(dst), aug_ptrs, aug_lens);

    for (i = 0; i < 8; i++)
    {
        blst_p2 ref;
        const unsigned char *m = msg_ptrs[i];
        const unsigned char *a = aug_ptrs[i];
        size_t ml = msg_lens[i];
        size_t al = aug_lens[i];

        blst_hash_to_g2(&ref, m, ml, dst, sizeof(dst), a, al);
        if (memcmp(&ref, &out8[i], sizeof(ref)) != 0)
        {
            printf("[FAIL] hash_to_g2_8x varlen lane=%d\n", i);
            return 1;
        }
    }

    return 0;
}

static int test_encode_to_g2_8x(void)
{
    static const char *msgs[8] = {
        "eg2m0", "eg2m1", "eg2m2", "eg2m3", "eg2m4", "eg2m5", "eg2m6", "eg2m7"};
    static const size_t lens[8] = {5, 5, 5, 5, 5, 5, 5, 5};
    static const char *augs[8] = {
        "eb0", "eb1", "eb2", "eb3", "eb4", "eb5", "eb6", "eb7"};
    static const size_t aug_lens[8] = {3, 3, 3, 3, 3, 3, 3, 3};
    static const char dst[] = "AVX8_TEST_ENCODE_DST_G2";
    const unsigned char *msg_ptrs[8];
    const unsigned char *aug_ptrs[8];
    blst_p2 out8[8];
    int i;

    for (i = 0; i < 8; i++)
    {
        msg_ptrs[i] = (const unsigned char *)msgs[i];
        aug_ptrs[i] = (const unsigned char *)augs[i];
    }

    encode_to_g2_8x(out8, msg_ptrs, lens,
                    (const unsigned char *)dst, strlen(dst),
                    aug_ptrs, aug_lens);

    for (i = 0; i < 8; i++)
    {
        blst_p2 ref;
        encode_to_g2_vec(&ref, msg_ptrs[i], lens[i],
                         (const unsigned char *)dst, strlen(dst),
                         aug_ptrs[i], aug_lens[i]);
        if (memcmp(&ref, &out8[i], sizeof(ref)) != 0)
        {
            printf("[FAIL] encode_to_g2_8x lane=%d\n", i);
            return 1;
        }
    }

    return 0;
}

static int test_pointe1_v8x_dadd(void)
{
    const int trials = 64;

    for (int i = 0; i < trials; i++)
    {
        blst_p1 lhs[8], rhs[8], ref[8];
        pointe1_8x vin_lhs, vin_rhs, vout, vref;
        __mmask8 eq;

        for (int lane = 0; lane < 8; lane++)
        {
            make_p1_point_test(&lhs[lane], (uint64_t)(32 * i + 2 * lane + 1));
            make_p1_point_test(&rhs[lane], (uint64_t)(32 * i + 2 * lane + 17));
        }

        if ((i % 7) == 0)
            memcpy(&rhs[0], &lhs[0], sizeof(blst_p1));
        if ((i % 11) == 0)
            memcpy(&rhs[1], &lhs[1], sizeof(blst_p1));
        if ((i % 13) == 0)
            make_p1_inf_test(&lhs[2]);
        if ((i % 17) == 0)
            make_p1_inf_test(&rhs[3]);
        if ((i % 19) == 0)
            memcpy(&rhs[5], &lhs[5], sizeof(blst_p1));
        if ((i % 23) == 0)
            make_p1_inf_test(&lhs[6]);
        if ((i % 29) == 0)
            make_p1_inf_test(&rhs[7]);

        blstp1_8x_to_vec8x(&vin_lhs, (const blst_p1_8x *)lhs);
        blstp1_8x_to_vec8x(&vin_rhs, (const blst_p1_8x *)rhs);
        pointe1_v8x_dadd(&vout, &vin_lhs, &vin_rhs);
        ref_p1_oct_add(ref, lhs, rhs);
        blstp1_8x_to_vec8x(&vref, (const blst_p1_8x *)ref);
        eq = pointe1_v8x_eq_proj_mask(&vout, &vref);
        if (eq != 0xFF)
        {
            printf("[FAIL] pointe1_v8x_dadd trial=%d eq_mask=%02x\n", i, (unsigned)eq);
            return 1;
        }
    }

    return 0;
}

static int test_pointe1_v8x_add(void)
{
    const int trials = 64;

    for (int i = 0; i < trials; i++)
    {
        blst_p1 lhs[8], rhs[8], ref[8];
        pointe1_8x vin_lhs, vin_rhs, vout, vref;
        __mmask8 eq;

        for (int lane = 0; lane < 8; lane++)
        {
            make_p1_point_test(&lhs[lane], (uint64_t)(40 * i + 3 * lane + 1));
            make_p1_point_test(&rhs[lane], (uint64_t)(40 * i + 3 * lane + 33));
        }

        if ((i % 5) == 0)
            make_p1_inf_test(&lhs[0]);
        if ((i % 9) == 0)
            make_p1_inf_test(&rhs[2]);
        if ((i % 17) == 0)
            make_p1_inf_test(&lhs[7]);

        blstp1_8x_to_vec8x(&vin_lhs, (const blst_p1_8x *)lhs);
        blstp1_8x_to_vec8x(&vin_rhs, (const blst_p1_8x *)rhs);
        pointe1_v8x_add(&vout, &vin_lhs, &vin_rhs);
        ref_p1_oct_add(ref, lhs, rhs);
        blstp1_8x_to_vec8x(&vref, (const blst_p1_8x *)ref);
        eq = pointe1_v8x_eq_proj_mask(&vout, &vref);
        if (eq != 0xFF)
        {
            printf("[FAIL] pointe1_v8x_add trial=%d eq_mask=%02x\n", i, (unsigned)eq);
            return 1;
        }
    }

    return 0;
}

static int test_pointe1_v8x_double(void)
{
    const int trials = 64;

    for (int i = 0; i < trials; i++)
    {
        blst_p1 in[8], ref[8];
        pointe1_8x vin, vout, vref;
        __mmask8 eq;

        for (int lane = 0; lane < 8; lane++)
            make_p1_point_test(&in[lane], (uint64_t)(48 * i + lane + 1));

        if ((i % 7) == 0)
            make_p1_inf_test(&in[1]);
        if ((i % 11) == 0)
            make_p1_inf_test(&in[5]);

        blstp1_8x_to_vec8x(&vin, (const blst_p1_8x *)in);
        pointe1_v8x_double(&vout, &vin);
        ref_p1_oct_double(ref, in);
        blstp1_8x_to_vec8x(&vref, (const blst_p1_8x *)ref);
        eq = pointe1_v8x_eq_proj_mask(&vout, &vref);
        if (eq != 0xFF)
        {
            printf("[FAIL] pointe1_v8x_double trial=%d eq_mask=%02x\n", i, (unsigned)eq);
            return 1;
        }
    }

    return 0;
}

static int test_pointe1_v8x_mult_w5(void)
{
    static const size_t bit_cases[] = {0, 1, 4, 5, 6, 63, 64, 65, 127, 128, 129, 255, 256};
    const int trials = 64;

    for (int i = 0; i < trials; i++)
    {
        blst_p1 in[8], ref[8];
        pointe1_8x vin, vout, vref;
        byte scalar_bytes[8][32];
        const byte *scalar_ptrs[8];
        size_t bits = bit_cases[i % (sizeof(bit_cases) / sizeof(bit_cases[0]))];
        __mmask8 eq;

        for (int lane = 0; lane < 8; lane++)
            make_p1_point_test(&in[lane], (uint64_t)(64 * i + lane + 1));

        if ((i % 13) == 0)
            make_p1_inf_test(&in[1]);
        if ((i % 17) == 0)
            make_p1_inf_test(&in[6]);

        for (int lane = 0; lane < 8; lane++)
        {
            scalar_to_le32_test(scalar_bytes[lane], (uint64_t)(0x5000 + 71 * i + lane));
            if ((i + lane) % 11 == 0)
                memset(scalar_bytes[lane], 0, sizeof(scalar_bytes[lane]));
            scalar_ptrs[lane] = (((i + lane) % 9) == 0) ? NULL : scalar_bytes[lane];
        }

        blstp1_8x_to_vec8x(&vin, (const blst_p1_8x *)in);
        pointe1_v8x_mult_w5(&vout, &vin, scalar_ptrs, bits);
        ref_p1_oct_mult(ref, in, scalar_ptrs, bits);
        blstp1_8x_to_vec8x(&vref, (const blst_p1_8x *)ref);
        eq = pointe1_v8x_eq_proj_mask(&vout, &vref);
        if (eq != 0xFF)
        {
            printf("[FAIL] pointe1_v8x_mult_w5 trial=%d bits=%zu eq_mask=%02x\n",
                   i, bits, (unsigned)eq);
            return 1;
        }
    }

    return 0;
}

static int test_pointe2_v8x_dadd(void)
{
    const int trials = 64;

    for (int i = 0; i < trials; i++)
    {
        blst_p2 lhs[8], rhs[8], ref[8];
        pointe2_8x vin_lhs, vin_rhs, vout, vref;
        __mmask8 eq;

        for (int lane = 0; lane < 8; lane++)
        {
            make_p2_point_test(&lhs[lane], (uint64_t)(32 * i + 2 * lane + 1));
            make_p2_point_test(&rhs[lane], (uint64_t)(32 * i + 2 * lane + 17));
        }

        if ((i % 7) == 0)
            memcpy(&rhs[0], &lhs[0], sizeof(blst_p2));
        if ((i % 11) == 0)
            memcpy(&rhs[1], &lhs[1], sizeof(blst_p2));
        if ((i % 13) == 0)
            make_p2_inf_test(&lhs[2]);
        if ((i % 17) == 0)
            make_p2_inf_test(&rhs[3]);
        if ((i % 19) == 0)
            memcpy(&rhs[5], &lhs[5], sizeof(blst_p2));
        if ((i % 23) == 0)
            make_p2_inf_test(&lhs[6]);
        if ((i % 29) == 0)
            make_p2_inf_test(&rhs[7]);

        blstp2_8x_to_vec8x(&vin_lhs, (const blst_p2_8x *)lhs);
        blstp2_8x_to_vec8x(&vin_rhs, (const blst_p2_8x *)rhs);
        pointe2_v8x_dadd(&vout, &vin_lhs, &vin_rhs);
        ref_p2_oct_add(ref, lhs, rhs);
        blstp2_8x_to_vec8x(&vref, (const blst_p2_8x *)ref);
        eq = pointe2_v8x_eq_proj_mask(&vout, &vref);
        if (eq != 0xFF)
        {
            printf("[FAIL] pointe2_v8x_dadd trial=%d eq_mask=%02x\n", i, (unsigned)eq);
            return 1;
        }
    }

    return 0;
}

static int test_pointe2_v8x_add(void)
{
    const int trials = 64;

    for (int i = 0; i < trials; i++)
    {
        blst_p2 lhs[8], rhs[8], ref[8];
        pointe2_8x vin_lhs, vin_rhs, vout, vref;
        __mmask8 eq;

        for (int lane = 0; lane < 8; lane++)
        {
            make_p2_point_test(&lhs[lane], (uint64_t)(40 * i + 3 * lane + 1));
            make_p2_point_test(&rhs[lane], (uint64_t)(40 * i + 3 * lane + 33));
        }

        if ((i % 5) == 0)
            make_p2_inf_test(&lhs[0]);
        if ((i % 9) == 0)
            make_p2_inf_test(&rhs[2]);
        if ((i % 17) == 0)
            make_p2_inf_test(&lhs[7]);

        blstp2_8x_to_vec8x(&vin_lhs, (const blst_p2_8x *)lhs);
        blstp2_8x_to_vec8x(&vin_rhs, (const blst_p2_8x *)rhs);
        pointe2_v8x_add(&vout, &vin_lhs, &vin_rhs);
        ref_p2_oct_add(ref, lhs, rhs);
        blstp2_8x_to_vec8x(&vref, (const blst_p2_8x *)ref);
        eq = pointe2_v8x_eq_proj_mask(&vout, &vref);
        if (eq != 0xFF)
        {
            printf("[FAIL] pointe2_v8x_add trial=%d eq_mask=%02x\n", i, (unsigned)eq);
            return 1;
        }
    }

    return 0;
}

static int test_pointe2_v8x_double(void)
{
    const int trials = 64;

    for (int i = 0; i < trials; i++)
    {
        blst_p2 in[8], ref[8];
        pointe2_8x vin, vout, vref;
        __mmask8 eq;

        for (int lane = 0; lane < 8; lane++)
            make_p2_point_test(&in[lane], (uint64_t)(48 * i + lane + 1));

        if ((i % 7) == 0)
            make_p2_inf_test(&in[1]);
        if ((i % 11) == 0)
            make_p2_inf_test(&in[5]);

        blstp2_8x_to_vec8x(&vin, (const blst_p2_8x *)in);
        pointe2_v8x_double(&vout, &vin);
        ref_p2_oct_double(ref, in);
        blstp2_8x_to_vec8x(&vref, (const blst_p2_8x *)ref);
        eq = pointe2_v8x_eq_proj_mask(&vout, &vref);
        if (eq != 0xFF)
        {
            printf("[FAIL] pointe2_v8x_double trial=%d eq_mask=%02x\n", i, (unsigned)eq);
            return 1;
        }
    }

    return 0;
}

static int test_pointe2_v8x_mult_w5(void)
{
    static const size_t bit_cases[] = {0, 1, 4, 5, 6, 63, 64, 65, 127, 128, 129, 255, 256};
    const int trials = 64;

    for (int i = 0; i < trials; i++)
    {
        blst_p2 in[8], ref[8];
        pointe2_8x vin, vout, vref;
        byte scalar_bytes[8][32];
        const byte *scalar_ptrs[8];
        size_t bits = bit_cases[i % (sizeof(bit_cases) / sizeof(bit_cases[0]))];
        __mmask8 eq;

        for (int lane = 0; lane < 8; lane++)
            make_p2_point_test(&in[lane], (uint64_t)(64 * i + lane + 1));

        if ((i % 13) == 0)
            make_p2_inf_test(&in[1]);
        if ((i % 17) == 0)
            make_p2_inf_test(&in[6]);

        for (int lane = 0; lane < 8; lane++)
        {
            scalar_to_le32_test(scalar_bytes[lane], (uint64_t)(0x7000 + 79 * i + lane));
            if ((i + lane) % 11 == 0)
                memset(scalar_bytes[lane], 0, sizeof(scalar_bytes[lane]));
            scalar_ptrs[lane] = (((i + lane) % 9) == 0) ? NULL : scalar_bytes[lane];
        }

        blstp2_8x_to_vec8x(&vin, (const blst_p2_8x *)in);
        pointe2_v8x_mult_w5(&vout, &vin, scalar_ptrs, bits);
        ref_p2_oct_mult(ref, in, scalar_ptrs, bits);
        blstp2_8x_to_vec8x(&vref, (const blst_p2_8x *)ref);
        eq = pointe2_v8x_eq_proj_mask(&vout, &vref);
        if (eq != 0xFF)
        {
            printf("[FAIL] pointe2_v8x_mult_w5 trial=%d bits=%zu eq_mask=%02x\n",
                   i, bits, (unsigned)eq);
            return 1;
        }
    }

    return 0;
}

static int test_groupcheck_g2_8x(void)
{
    static const char *msgs[8] = {
        "g0", "g1", "g2", "g3", "g4", "g5", "g6", "g7"};
    static const size_t lens[8] = {2, 2, 2, 2, 2, 2, 2, 2};
    static const char dst[] = "AVX8_GRP_DST";
    const unsigned char *msg_ptrs[8];
    blst_p2 points[8];
    uint8_t mask[8];
    bool_t all;
    bool_t expect_all = 1;
    int i;

    for (i = 0; i < 8; i++)
    {
        msg_ptrs[i] = (const unsigned char *)msgs[i];
        blst_hash_to_g2(&points[i], msg_ptrs[i], lens[i],
                        (const unsigned char *)dst, strlen(dst), NULL, 0);
    }

    all = groupcheck_g2_8x(points, mask);

    for (i = 0; i < 8; i++)
    {
        uint8_t expect = (uint8_t)blst_p2_in_g2(&points[i]);
        expect_all &= (bool_t)expect;
        if (mask[i] != expect)
        {
            printf("[FAIL] groupcheck_g2_8x lane=%d got=%u expect=%u\n",
                   i, (unsigned)mask[i], (unsigned)expect);
            return 1;
        }
    }

    if (all != expect_all)
    {
        printf("[FAIL] groupcheck_g2_8x all=%u expect_all=%u\n",
               (unsigned)all, (unsigned)expect_all);
        return 1;
    }

    return 0;
}

static int test_groupcheck_g1_8x(void)
{
    blst_p1 points[8];
    uint8_t mask[8];
    bool_t all;
    bool_t expect_all = 1;
    int i;

    for (i = 0; i < 8; i++)
    {
        blst_scalar sk;
        unsigned char ikm[32];
        memset(ikm, i + 1, sizeof(ikm));
        blst_keygen(&sk, ikm, sizeof(ikm), NULL, 0);
        blst_sk_to_pk_in_g1(&points[i], &sk);
    }

    all = groupcheck_g1_8x(points, mask);

    for (i = 0; i < 8; i++)
    {
        uint8_t expect = (uint8_t)blst_p1_in_g1(&points[i]);
        expect_all &= (bool_t)expect;
        if (mask[i] != expect)
        {
            printf("[FAIL] groupcheck_g1_8x lane=%d got=%u expect=%u\n",
                   i, (unsigned)mask[i], (unsigned)expect);
            return 1;
        }
    }

    if (all != expect_all)
    {
        printf("[FAIL] groupcheck_g1_8x all=%u expect_all=%u\n",
               (unsigned)all, (unsigned)expect_all);
        return 1;
    }

    return 0;
}

static int test_groupcheck_g1_8x_negative(void)
{
    blst_p1 points[8];
    uint8_t mask[8];
    bool_t all;
    int i;

    for (i = 0; i < 8; i++)
    {
        blst_scalar sk;
        unsigned char ikm[32];
        memset(ikm, i + 0x31, sizeof(ikm));
        blst_keygen(&sk, ikm, sizeof(ikm), NULL, 0);
        blst_sk_to_pk_in_g1(&points[i], &sk);
    }

    points[2].x.l[0] ^= 1ULL;
    all = groupcheck_g1_8x(points, mask);
    if (mask[2] != (uint8_t)blst_p1_in_g1(&points[2]))
    {
        printf("[FAIL] groupcheck_g1_8x corrupted lane=2 got=%u expect=%u\n",
               (unsigned)mask[2], (unsigned)blst_p1_in_g1(&points[2]));
        return 1;
    }
    if (all != 0)
    {
        printf("[FAIL] groupcheck_g1_8x corrupted all=%u expect=0\n", (unsigned)all);
        return 1;
    }

    memset(points[6].z.l, 0, sizeof(points[6].z.l));
    all = groupcheck_g1_8x(points, mask);
    if (mask[6] != 0)
    {
        printf("[FAIL] groupcheck_g1_8x infinity lane=6 got=%u expect=0\n",
               (unsigned)mask[6]);
        return 1;
    }
    if (all != 0)
    {
        printf("[FAIL] groupcheck_g1_8x infinity all=%u expect=0\n", (unsigned)all);
        return 1;
    }

    return 0;
}

static int check_groupcheck_matches_blst(const blst_p2 points[8], const char *tag)
{
    uint8_t mask[8];
    bool_t all;
    bool_t expect_all = 1;
    int i;

    all = groupcheck_g2_8x(points, mask);

    for (i = 0; i < 8; i++)
    {
        uint8_t expect = (uint8_t)blst_p2_in_g2(&points[i]);
        expect_all &= (bool_t)expect;
        if (mask[i] != expect)
        {
            printf("[FAIL] %s lane=%d got=%u expect=%u\n",
                   tag, i, (unsigned)mask[i], (unsigned)expect);
            return 1;
        }
    }

    if (all != expect_all)
    {
        printf("[FAIL] %s all=%u expect_all=%u\n",
               tag, (unsigned)all, (unsigned)expect_all);
        return 1;
    }

    return 0;
}

static int test_groupcheck_g2_8x_negative(void)
{
    static const char *msgs[8] = {
        "n0", "n1", "n2", "n3", "n4", "n5", "n6", "n7"};
    static const size_t lens[8] = {2, 2, 2, 2, 2, 2, 2, 2};
    static const char dst[] = "AVX8_GRP_NEG_DST";
    const unsigned char *msg_ptrs[8];
    blst_p2 points[8];
    int i;

    for (i = 0; i < 8; i++)
    {
        msg_ptrs[i] = (const unsigned char *)msgs[i];
        blst_hash_to_g2(&points[i], msg_ptrs[i], lens[i],
                        (const unsigned char *)dst, strlen(dst), NULL, 0);
    }

    points[3].x.fp[0].l[0] ^= 1ULL;
    if (check_groupcheck_matches_blst(points, "groupcheck_g2_8x corrupted-x") != 0)
        return 1;

    memset(points[6].z.fp[0].l, 0, sizeof(points[6].z.fp[0].l));
    memset(points[6].z.fp[1].l, 0, sizeof(points[6].z.fp[1].l));
    {
        uint8_t mask[8];
        bool_t all;
        int j;

        all = groupcheck_g2_8x(points, mask);
        if (mask[6] != 0)
        {
            printf("[FAIL] groupcheck_g2_8x infinity lane=6 got=%u expect=0\n",
                   (unsigned)mask[6]);
            return 1;
        }
        for (j = 0; j < 8; j++)
        {
            if (j == 6)
                continue;
            if (mask[j] != (uint8_t)blst_p2_in_g2(&points[j]))
            {
                printf("[FAIL] groupcheck_g2_8x infinity lane=%d mismatch\n", j);
                return 1;
            }
        }
        if (all != 0)
        {
            printf("[FAIL] groupcheck_g2_8x infinity all=%u expect=0\n", (unsigned)all);
            return 1;
        }
    }

    return 0;
}

static int test_miller_loop_n_8x(void)
{
    blst_p2_affine q_aff[8];
    blst_p1_affine p_aff[8];
    POINTonE23_affine q_vec[8];
    POINTonE13_affine p_vec[8];
    const blst_p2_affine *q_ptrs[8];
    const blst_p1_affine *p_ptrs[8];
    vec384fp12 out8;
    blst_fp12 ref;
    int i;

    for (i = 0; i < 8; i++)
    {
        blst_scalar sk;
        unsigned char ikm[32];
        blst_p2 pk2;
        blst_p1 pk1;

        memset(ikm, i + 1, sizeof(ikm));
        blst_keygen(&sk, ikm, sizeof(ikm), NULL, 0);
        blst_sk_to_pk_in_g2(&pk2, &sk);
        blst_sk_to_pk_in_g1(&pk1, &sk);
        blst_p2_to_affine(&q_aff[i], &pk2);
        blst_p1_to_affine(&p_aff[i], &pk1);

        memcpy(&q_vec[i], &q_aff[i], sizeof(q_vec[i]));
        memcpy(&p_vec[i], &p_aff[i], sizeof(p_vec[i]));
        q_ptrs[i] = &q_aff[i];
        p_ptrs[i] = &p_aff[i];
    }

    miller_loop_n_8x(out8, q_vec, p_vec);
    blst_miller_loop_n(&ref, q_ptrs, p_ptrs, 8);

    if (memcmp(out8, &ref, sizeof(ref)) != 0)
    {
        printf("[FAIL] miller_loop_n_8x mismatch\n");
        return 1;
    }

    return 0;
}

static int test_miller_loop_8xn_8x(void)
{
    enum { MAX_PAIRS = 64 };
    blst_p2_affine q_aff[MAX_PAIRS];
    blst_p1_affine p_aff[MAX_PAIRS];
    POINTonE23_affine q_vec[MAX_PAIRS];
    POINTonE13_affine p_vec[MAX_PAIRS];
    const blst_p2_affine *q_ptrs[MAX_PAIRS];
    const blst_p1_affine *p_ptrs[MAX_PAIRS];
    const int counts[] = {16, 24, 32, 64};
    int c, i;

    for (i = 0; i < MAX_PAIRS; i++)
    {
        blst_scalar sk;
        unsigned char ikm[32];
        blst_p2 pk2;
        blst_p1 pk1;

        memset(ikm, i + 49, sizeof(ikm));
        blst_keygen(&sk, ikm, sizeof(ikm), NULL, 0);
        blst_sk_to_pk_in_g2(&pk2, &sk);
        blst_sk_to_pk_in_g1(&pk1, &sk);
        blst_p2_to_affine(&q_aff[i], &pk2);
        blst_p1_to_affine(&p_aff[i], &pk1);

        memcpy(&q_vec[i], &q_aff[i], sizeof(q_vec[i]));
        memcpy(&p_vec[i], &p_aff[i], sizeof(p_vec[i]));
        q_ptrs[i] = &q_aff[i];
        p_ptrs[i] = &p_aff[i];
    }

    for (c = 0; c < (int)(sizeof(counts) / sizeof(counts[0])); c++)
    {
        vec384fp12 out8;
        blst_fp12 ref;
        int count = counts[c];

        miller_loop_8xn_8x(out8, q_vec, p_vec, (size_t)count);
        blst_miller_loop_n(&ref, q_ptrs, p_ptrs, (size_t)count);

        if (memcmp(out8, &ref, sizeof(ref)) != 0)
        {
            printf("[FAIL] miller_loop_8xn_8x count=%d mismatch\n", count);
            return 1;
        }
    }

    return 0;
}

static int test_miller_loop_8xn_8x_padded(void)
{
    enum { MAX_PAIRS = 64 };
    blst_p2_affine q_aff[MAX_PAIRS];
    blst_p1_affine p_aff[MAX_PAIRS];
    POINTonE23_affine q_vec[MAX_PAIRS];
    POINTonE13_affine p_vec[MAX_PAIRS];
    const blst_p2_affine *q_ptrs[MAX_PAIRS];
    const blst_p1_affine *p_ptrs[MAX_PAIRS];
    const int counts[] = {9, 15, 17, 31, 63};
    int c, i;

    for (i = 0; i < MAX_PAIRS; i++)
    {
        blst_scalar sk;
        unsigned char ikm[32];
        blst_p2 pk2;
        blst_p1 pk1;

        memset(ikm, i + 109, sizeof(ikm));
        blst_keygen(&sk, ikm, sizeof(ikm), NULL, 0);
        blst_sk_to_pk_in_g2(&pk2, &sk);
        blst_sk_to_pk_in_g1(&pk1, &sk);
        blst_p2_to_affine(&q_aff[i], &pk2);
        blst_p1_to_affine(&p_aff[i], &pk1);

        memcpy(&q_vec[i], &q_aff[i], sizeof(q_vec[i]));
        memcpy(&p_vec[i], &p_aff[i], sizeof(p_vec[i]));
        q_ptrs[i] = &q_aff[i];
        p_ptrs[i] = &p_aff[i];
    }

    for (c = 0; c < (int)(sizeof(counts) / sizeof(counts[0])); c++)
    {
        vec384fp12 out8;
        blst_fp12 ref;
        int count = counts[c];

        miller_loop_8xn_8x_padded(out8, q_vec, p_vec, (size_t)count);
        blst_miller_loop_n(&ref, q_ptrs, p_ptrs, (size_t)count);

        if (memcmp(out8, &ref, sizeof(ref)) != 0)
        {
            printf("[FAIL] miller_loop_8xn_8x_padded count=%d mismatch\n", count);
            return 1;
        }
    }

    return 0;
}

static int test_miller_loop_mav_scheduled_vec(void)
{
    enum { MAX_PAIRS = 32 };
    blst_p2_affine q_aff[MAX_PAIRS];
    blst_p1_affine p_aff[MAX_PAIRS];
    POINTonE23_affine q_vec[MAX_PAIRS];
    POINTonE13_affine p_vec[MAX_PAIRS];
    const blst_p2_affine *q_ptrs[MAX_PAIRS];
    const blst_p1_affine *p_ptrs[MAX_PAIRS];
    int count, i;

    for (i = 0; i < MAX_PAIRS; i++)
    {
        blst_scalar sk;
        unsigned char ikm[32];
        blst_p2 pk2;
        blst_p1 pk1;

        memset(ikm, i + 151, sizeof(ikm));
        blst_keygen(&sk, ikm, sizeof(ikm), NULL, 0);
        blst_sk_to_pk_in_g2(&pk2, &sk);
        blst_sk_to_pk_in_g1(&pk1, &sk);
        blst_p2_to_affine(&q_aff[i], &pk2);
        blst_p1_to_affine(&p_aff[i], &pk1);

        memcpy(&q_vec[i], &q_aff[i], sizeof(q_vec[i]));
        memcpy(&p_vec[i], &p_aff[i], sizeof(p_vec[i]));
        q_ptrs[i] = &q_aff[i];
        p_ptrs[i] = &p_aff[i];
    }

    for (count = 1; count <= 16; count++)
    {
        vec384fp12 out;
        blst_fp12 ref;

        miller_loop_mav_scheduled_vec(out, q_vec, p_vec, (size_t)count);
        blst_miller_loop_n(&ref, q_ptrs, p_ptrs, (size_t)count);

        if (memcmp(out, &ref, sizeof(ref)) != 0)
        {
            printf("[FAIL] miller_loop_mav_scheduled_vec count=%d mismatch\n", count);
            return 1;
        }
    }

    return 0;
}

static int test_miller_loop_n_4x(void)
{
    blst_p2_affine q_aff[4];
    blst_p1_affine p_aff[4];
    POINTonE23_affine q_vec[4];
    POINTonE13_affine p_vec[4];
    const blst_p2_affine *q_ptrs[4];
    const blst_p1_affine *p_ptrs[4];
    vec384fp12 out4;
    blst_fp12 ref;
    int i;

    for (i = 0; i < 4; i++)
    {
        blst_scalar sk;
        unsigned char ikm[32];
        blst_p2 pk2;
        blst_p1 pk1;

        memset(ikm, i + 17, sizeof(ikm));
        blst_keygen(&sk, ikm, sizeof(ikm), NULL, 0);
        blst_sk_to_pk_in_g2(&pk2, &sk);
        blst_sk_to_pk_in_g1(&pk1, &sk);
        blst_p2_to_affine(&q_aff[i], &pk2);
        blst_p1_to_affine(&p_aff[i], &pk1);

        memcpy(&q_vec[i], &q_aff[i], sizeof(q_vec[i]));
        memcpy(&p_vec[i], &p_aff[i], sizeof(p_vec[i]));
        q_ptrs[i] = &q_aff[i];
        p_ptrs[i] = &p_aff[i];
    }

    miller_loop_n_4x(out4, q_vec, p_vec);
    blst_miller_loop_n(&ref, q_ptrs, p_ptrs, 4);

    if (memcmp(out4, &ref, sizeof(ref)) != 0)
    {
        printf("[FAIL] miller_loop_n_4x mismatch\n");
        return 1;
    }

    return 0;
}

static int test_miller_loop_batch4xn_vec(void)
{
    enum { MAX_PAIRS = 64 };
    blst_p2_affine q_aff[MAX_PAIRS];
    blst_p1_affine p_aff[MAX_PAIRS];
    POINTonE23_affine q_vec[MAX_PAIRS];
    POINTonE13_affine p_vec[MAX_PAIRS];
    const blst_p2_affine *q_ptrs[MAX_PAIRS];
    const blst_p1_affine *p_ptrs[MAX_PAIRS];
    const int groups[] = {2, 3, 4, 8, 16};
    int c, i;

    for (i = 0; i < MAX_PAIRS; i++)
    {
        blst_scalar sk;
        unsigned char ikm[32];
        blst_p2 pk2;
        blst_p1 pk1;

        memset(ikm, i + 83, sizeof(ikm));
        blst_keygen(&sk, ikm, sizeof(ikm), NULL, 0);
        blst_sk_to_pk_in_g2(&pk2, &sk);
        blst_sk_to_pk_in_g1(&pk1, &sk);
        blst_p2_to_affine(&q_aff[i], &pk2);
        blst_p1_to_affine(&p_aff[i], &pk1);

        memcpy(&q_vec[i], &q_aff[i], sizeof(q_vec[i]));
        memcpy(&p_vec[i], &p_aff[i], sizeof(p_vec[i]));
        q_ptrs[i] = &q_aff[i];
        p_ptrs[i] = &p_aff[i];
    }

    for (c = 0; c < (int)(sizeof(groups) / sizeof(groups[0])); c++)
    {
        vec384fp12 out4;
        blst_fp12 ref;
        int count = groups[c] * 4;

        miller_loop_batch4xn_vec(out4, q_vec, p_vec, (size_t)groups[c]);
        blst_miller_loop_n(&ref, q_ptrs, p_ptrs, (size_t)count);

        if (memcmp(out4, &ref, sizeof(ref)) != 0)
        {
            printf("[FAIL] miller_loop_batch4xn_vec groups=%d mismatch\n", groups[c]);
            return 1;
        }
    }

    return 0;
}

static int test_miller_loop_4xn_4x_padded(void)
{
    enum { MAX_PAIRS = 16 };
    blst_p2_affine q_aff[MAX_PAIRS];
    blst_p1_affine p_aff[MAX_PAIRS];
    POINTonE23_affine q_vec[MAX_PAIRS];
    POINTonE13_affine p_vec[MAX_PAIRS];
    const blst_p2_affine *q_ptrs[MAX_PAIRS];
    const blst_p1_affine *p_ptrs[MAX_PAIRS];
    const int counts[] = {5, 6, 7, 9, 15};
    int c, i;

    for (i = 0; i < MAX_PAIRS; i++)
    {
        blst_scalar sk;
        unsigned char ikm[32];
        blst_p2 pk2;
        blst_p1 pk1;

        memset(ikm, i + 127, sizeof(ikm));
        blst_keygen(&sk, ikm, sizeof(ikm), NULL, 0);
        blst_sk_to_pk_in_g2(&pk2, &sk);
        blst_sk_to_pk_in_g1(&pk1, &sk);
        blst_p2_to_affine(&q_aff[i], &pk2);
        blst_p1_to_affine(&p_aff[i], &pk1);

        memcpy(&q_vec[i], &q_aff[i], sizeof(q_vec[i]));
        memcpy(&p_vec[i], &p_aff[i], sizeof(p_vec[i]));
        q_ptrs[i] = &q_aff[i];
        p_ptrs[i] = &p_aff[i];
    }

    for (c = 0; c < (int)(sizeof(counts) / sizeof(counts[0])); c++)
    {
        vec384fp12 out4;
        blst_fp12 ref;
        int count = counts[c];

        miller_loop_4xn_4x_padded(out4, q_vec, p_vec, (size_t)count);
        blst_miller_loop_n(&ref, q_ptrs, p_ptrs, (size_t)count);

        if (memcmp(out4, &ref, sizeof(ref)) != 0)
        {
            printf("[FAIL] miller_loop_4xn_4x_padded count=%d mismatch\n", count);
            return 1;
        }
    }

    return 0;
}

static int test_miller_loop_2x(void)
{
    blst_p2_affine q_aff[2];
    blst_p1_affine p_aff[2];
    POINTonE23_affine q_vec[2];
    POINTonE13_affine p_vec[2];
    vec384fp12 out2, ref2;
    int i;

    for (i = 0; i < 2; i++)
    {
        blst_scalar sk;
        unsigned char ikm[32];
        blst_p2 pk2;
        blst_p1 pk1;

        memset(ikm, i + 33, sizeof(ikm));
        blst_keygen(&sk, ikm, sizeof(ikm), NULL, 0);
        blst_sk_to_pk_in_g2(&pk2, &sk);
        blst_sk_to_pk_in_g1(&pk1, &sk);
        blst_p2_to_affine(&q_aff[i], &pk2);
        blst_p1_to_affine(&p_aff[i], &pk1);

        memcpy(&q_vec[i], &q_aff[i], sizeof(q_vec[i]));
        memcpy(&p_vec[i], &p_aff[i], sizeof(p_vec[i]));
    }

    miller_loop_2x(out2, q_vec, p_vec);
    miller_loop_n_vec(ref2, q_vec, p_vec, 2);

    if (memcmp(out2, ref2, sizeof(ref2)) != 0)
    {
        printf("[FAIL] miller_loop_2x mismatch\n");
        return 1;
    }

    return 0;
}

static int test_miller_loop_batch2xn_vec(void)
{
    enum { MAX_PAIRS = 64 };
    blst_p2_affine q_aff[MAX_PAIRS];
    blst_p1_affine p_aff[MAX_PAIRS];
    POINTonE23_affine q_vec[MAX_PAIRS];
    POINTonE13_affine p_vec[MAX_PAIRS];
    const blst_p2_affine *q_ptrs[MAX_PAIRS];
    const blst_p1_affine *p_ptrs[MAX_PAIRS];
    const int groups[] = {2, 3, 4, 8, 16, 32};
    int c, i;

    for (i = 0; i < MAX_PAIRS; i++)
    {
        blst_scalar sk;
        unsigned char ikm[32];
        blst_p2 pk2;
        blst_p1 pk1;

        memset(ikm, i + 117, sizeof(ikm));
        blst_keygen(&sk, ikm, sizeof(ikm), NULL, 0);
        blst_sk_to_pk_in_g2(&pk2, &sk);
        blst_sk_to_pk_in_g1(&pk1, &sk);
        blst_p2_to_affine(&q_aff[i], &pk2);
        blst_p1_to_affine(&p_aff[i], &pk1);

        memcpy(&q_vec[i], &q_aff[i], sizeof(q_vec[i]));
        memcpy(&p_vec[i], &p_aff[i], sizeof(p_vec[i]));
        q_ptrs[i] = &q_aff[i];
        p_ptrs[i] = &p_aff[i];
    }

    for (c = 0; c < (int)(sizeof(groups) / sizeof(groups[0])); c++)
    {
        vec384fp12 out2;
        blst_fp12 ref;
        int count = groups[c] * 2;

        miller_loop_batch2xn_vec(out2, q_vec, p_vec, (size_t)groups[c]);
        blst_miller_loop_n(&ref, q_ptrs, p_ptrs, (size_t)count);

        if (memcmp(out2, &ref, sizeof(ref)) != 0)
        {
            printf("[FAIL] miller_loop_batch2xn_vec groups=%d mismatch\n", groups[c]);
            return 1;
        }
    }

    return 0;
}

static int test_core_verify_pk_in_g1_v2(void)
{
    static const unsigned char dst[] = "AVX8_CORE_VERIFY_G1_V2_DST";
    static const unsigned char *msgs[] = {
        (const unsigned char *)"hello",
        (const unsigned char *)"vector verify path",
        (const unsigned char *)"two miller loops packed",
        (const unsigned char *)"final exp check"};
    static const size_t msg_lens[] = {5, 18, 24, 15};
    static const unsigned char *augs[] = {
        NULL,
        (const unsigned char *)"aug-a",
        NULL,
        (const unsigned char *)"aug-bb"};
    static const size_t aug_lens[] = {0, 5, 0, 6};
    int i;

    for (i = 0; i < 4; i++)
    {
        blst_scalar sk;
        unsigned char ikm[32];
        blst_p1 pk;
        blst_p2 hash, sig;
        blst_p1_affine pk_aff;
        blst_p2_affine sig_aff;
        BLST_ERROR e_ref, e_vec, e_v2;

        memset(ikm, 0x51 + i, sizeof(ikm));
        blst_keygen(&sk, ikm, sizeof(ikm), NULL, 0);
        blst_sk_to_pk_in_g1(&pk, &sk);
        blst_p1_to_affine(&pk_aff, &pk);
        blst_hash_to_g2(&hash, msgs[i], msg_lens[i], dst, sizeof(dst) - 1,
                        augs[i], aug_lens[i]);
        blst_sign_pk_in_g1(&sig, &hash, &sk);
        blst_p2_to_affine(&sig_aff, &sig);

        e_ref = blst_core_verify_pk_in_g1(&pk_aff, &sig_aff, 1,
                                          msgs[i], msg_lens[i],
                                          dst, sizeof(dst) - 1,
                                          augs[i], aug_lens[i]);
        e_vec = core_verify_pk_in_g1_vec(&pk_aff, &sig_aff, 1,
                                         msgs[i], msg_lens[i],
                                         dst, sizeof(dst) - 1,
                                         augs[i], aug_lens[i]);
        e_v2 = core_verify_pk_in_g1_v2(&pk_aff, &sig_aff, 1,
                                       msgs[i], msg_lens[i],
                                       dst, sizeof(dst) - 1,
                                       augs[i], aug_lens[i]);
        if (e_ref != BLST_SUCCESS || e_vec != e_ref || e_v2 != e_ref)
        {
            printf("[FAIL] core_verify_pk_in_g1_v2 valid mismatch at trial=%d ref=%d vec=%d v2=%d\n",
                   i, (int)e_ref, (int)e_vec, (int)e_v2);
            return 1;
        }

        e_ref = blst_core_verify_pk_in_g1(&pk_aff, &sig_aff, 1,
                                          "wrong-message", 13,
                                          dst, sizeof(dst) - 1,
                                          augs[i], aug_lens[i]);
        e_vec = core_verify_pk_in_g1_vec(&pk_aff, &sig_aff, 1,
                                         "wrong-message", 13,
                                         dst, sizeof(dst) - 1,
                                         augs[i], aug_lens[i]);
        e_v2 = core_verify_pk_in_g1_v2(&pk_aff, &sig_aff, 1,
                                       "wrong-message", 13,
                                       dst, sizeof(dst) - 1,
                                       augs[i], aug_lens[i]);
        if (e_ref != BLST_VERIFY_FAIL || e_vec != e_ref || e_v2 != e_ref)
        {
            printf("[FAIL] core_verify_pk_in_g1_v2 invalid mismatch at trial=%d ref=%d vec=%d v2=%d\n",
                   i, (int)e_ref, (int)e_vec, (int)e_v2);
            return 1;
        }
    }

    {
        blst_p1_affine inf_pk;
        blst_p2_affine inf_sig;
        BLST_ERROR e;

        memset(&inf_pk, 0, sizeof(inf_pk));
        memset(&inf_sig, 0, sizeof(inf_sig));
        e = core_verify_pk_in_g1_v2(&inf_pk, &inf_sig, 1,
                                    msgs[0], msg_lens[0],
                                    dst, sizeof(dst) - 1, NULL, 0);
        if (e != BLST_PK_IS_INFINITY)
        {
            printf("[FAIL] core_verify_pk_in_g1_v2 expected BLST_PK_IS_INFINITY got=%d\n",
                   (int)e);
            return 1;
        }
    }

    return 0;
}

static int test_line_add_2x(void)
{
    const int trials = 32;
    int trial, lane, limb;

    for (trial = 0; trial < trials; trial++)
    {
        POINTonE23 r[2], t2[2], tref[2];
        POINTonE23_affine q[2];
        vec384fp6 line2[2], line_ref[2];

        for (lane = 0; lane < 2; lane++)
        {
            blst_p2 rr, qq;
            blst_p2_affine qaff;

            make_p2_point_test(&rr, (uint64_t)(trial * 17 + lane + 1));
            make_p2_point_test(&qq, (uint64_t)(trial * 17 + lane + 101));
            blst_p2_to_affine(&qaff, &qq);

            memcpy(&r[lane], &rr, sizeof(rr));
            memcpy(&q[lane], &qaff, sizeof(qaff));
        }

        line_add_2x(line2, t2, r, q);

        for (lane = 0; lane < 2; lane++)
            line_add_vector(line_ref[lane], &tref[lane], &r[lane], &q[lane]);

        for (lane = 0; lane < 2; lane++)
        {
            if (!eq_p2_jac_test((const blst_p2 *)&t2[lane], (const blst_p2 *)&tref[lane]))
            {
                printf("[FAIL] line_add_2x T lane=%d trial=%d\n", lane, trial);
                return 1;
            }

            for (limb = 0; limb < (int)sizeof(vec384fp6) / (int)sizeof(limb_t); limb++)
            {
                const limb_t *got = (const limb_t *)&line2[lane];
                const limb_t *ref = (const limb_t *)&line_ref[lane];
                if (got[limb] != ref[limb])
                {
                    printf("[FAIL] line_add_2x line lane=%d trial=%d limb=%d\n",
                           lane, trial, limb);
                    return 1;
                }
            }
        }
    }

    return 0;
}

static int test_line_dbl_2x(void)
{
    const int trials = 32;
    int trial, lane, limb;

    for (trial = 0; trial < trials; trial++)
    {
        POINTonE23 q[2], t2[2], tref[2];
        vec384fp6 line2[2], line_ref[2];

        for (lane = 0; lane < 2; lane++)
        {
            blst_p2 qq;
            make_p2_point_test(&qq, (uint64_t)(trial * 19 + lane + 1));
            memcpy(&q[lane], &qq, sizeof(qq));
        }

        line_dbl_2x(line2, t2, q);

        for (lane = 0; lane < 2; lane++)
            line_dbl_vector(line_ref[lane], &tref[lane], &q[lane]);

        for (lane = 0; lane < 2; lane++)
        {
            if (!eq_p2_jac_test((const blst_p2 *)&t2[lane], (const blst_p2 *)&tref[lane]))
            {
                printf("[FAIL] line_dbl_2x T lane=%d trial=%d\n", lane, trial);
                return 1;
            }

            for (limb = 0; limb < (int)sizeof(vec384fp6) / (int)sizeof(limb_t); limb++)
            {
                const limb_t *got = (const limb_t *)&line2[lane];
                const limb_t *ref = (const limb_t *)&line_ref[lane];
                if (got[limb] != ref[limb])
                {
                    printf("[FAIL] line_dbl_2x line lane=%d trial=%d limb=%d\n",
                           lane, trial, limb);
                    return 1;
                }
            }
        }
    }

    return 0;
}

static int test_clear_cofactor_g2_pointe2_v8x(void)
{
    static const char *msgs[8] = {
        "c0", "c1", "c2", "c3", "c4", "c5", "c6", "c7"};
    static const size_t lens[8] = {2, 2, 2, 2, 2, 2, 2, 2};
    static const char dst[] = "AVX8_CLRCOF_DST";
    blst_p2 in[8], got[8], ref[8];
    pointe2_8x vin, vout;
    int i;

    for (i = 0; i < 8; i++)
    {
        vec384x u[2];
        POINTonE23 q0;
        pointe2_2x2x2w mapped, cleared;

        hash_to_field(u[0], 3, NULL, 0,
                      (const unsigned char *)msgs[i], lens[i],
                      (const unsigned char *)dst, strlen(dst));
        map_to_isogenous_E2(&q0, u[0]);
        isogeny_map_to_e2_vec_v1(&mapped, (const blst_p2 *)&q0);
        clear_cofactor_vec(&cleared, &mapped);

        vec2x2x2_to_p2(&in[i], mapped.xy, mapped.zz);
        vec2x2x2_to_p2(&ref[i], cleared.xy, cleared.zz);
    }

    blstp2_8x_to_vec8x(&vin, (const blst_p2_8x *)in);
    clear_cofactor_g2_pointe2_v8x(&vout, &vin);
    vec8x_to_blstp2_8x((blst_p2_8x *)got, &vout);

    for (i = 0; i < 8; i++)
    {
        if (memcmp(&got[i], &ref[i], sizeof(ref[i])) != 0)
        {
            printf("[FAIL] clear_cofactor_g2_pointe2_v8x lane=%d\n", i);
            return 1;
        }
    }

    return 0;
}

static int test_pointe2_v8x_dadd_a4(void)
{
    static const char *msgs[8] = {
        "d0", "d1", "d2", "d3", "d4", "d5", "d6", "d7"};
    static const size_t lens[8] = {2, 2, 2, 2, 2, 2, 2, 2};
    static const char dst[] = "AVX8_DADD_A4_DST";
    POINTonE23 q0[8], q1[8];
    blst_p2 p0[8], p1[8], ref[8], got[8];
    pointe2_8x vp0, vp1, vref, vgot;
    fp2_8x1x1w a4;
    __mmask8 eq;
    int i;

    for (i = 0; i < 8; i++)
    {
        vec384x u[2];
        hash_to_field(u[0], 4, NULL, 0,
                      (const unsigned char *)msgs[i], lens[i],
                      (const unsigned char *)dst, strlen(dst));
        map_to_isogenous_E2(&q0[i], u[0]);
        map_to_isogenous_E2(&q1[i], u[1]);
        memcpy(&p0[i], &q0[i], sizeof(p0[i]));
        memcpy(&p1[i], &q1[i], sizeof(p1[i]));

        ref[i] = p0[i];
        blst_p2_add_or_double(&ref[i], &ref[i], &p1[i], Aprime_E21_test);
    }

    zero_fp_8x1w_test(a4[0]);
    set_const_fp_from_vec384_8x1w_test(a4[1], Aprime_E21_test[1]);
    blstp2_8x_to_vec8x(&vp0, (const blst_p2_8x *)p0);
    blstp2_8x_to_vec8x(&vp1, (const blst_p2_8x *)p1);
    pointe2_v8x_dadd_a4(&vgot, &vp0, &vp1, a4);
    vec8x_to_blstp2_8x((blst_p2_8x *)got, &vgot);

    blstp2_8x_to_vec8x(&vgot, (const blst_p2_8x *)got);
    blstp2_8x_to_vec8x(&vref, (const blst_p2_8x *)ref);
    eq = pointe2_v8x_eq_proj_mask(&vgot, &vref);
    if (eq != 0xFF)
    {
        printf("[FAIL] pointe2_v8x_dadd_a4 eq_mask=%02x\n", (unsigned)eq);
        return 1;
    }

    return 0;
}

static int test_isogeny_map_to_e2_pointe2_v8x(void)
{
    static const char *msgs[8] = {
        "i0", "i1", "i2", "i3", "i4", "i5", "i6", "i7"};
    static const size_t lens[8] = {2, 2, 2, 2, 2, 2, 2, 2};
    static const char dst[] = "AVX8_ISOG_E2_DST";
    POINTonE23 q0[8];
    blst_p2 in[8], ref[8], got[8];
    pointe2_8x vin, vref, vgot;
    int i;
    __mmask8 eq;

    for (i = 0; i < 8; i++)
    {
        vec384x u[2];
        pointe2_2x2x2w mapped;

        hash_to_field(u[0], 4, NULL, 0,
                      (const unsigned char *)msgs[i], lens[i],
                      (const unsigned char *)dst, strlen(dst));
        map_to_isogenous_E2(&q0[i], u[0]);
        memcpy(&in[i], &q0[i], sizeof(in[i]));

        isogeny_map_to_e2_vec_v1(&mapped, &in[i]);
        vec2x2x2_to_p2(&ref[i], mapped.xy, mapped.zz);
    }

    blstp2_8x_to_vec8x(&vin, (const blst_p2_8x *)in);
    isogeny_map_to_e2_pointe2_v8x(&vgot, &vin);
    vec8x_to_blstp2_8x((blst_p2_8x *)got, &vgot);

    blstp2_8x_to_vec8x(&vgot, (const blst_p2_8x *)got);
    blstp2_8x_to_vec8x(&vref, (const blst_p2_8x *)ref);
    eq = pointe2_v8x_eq_proj_mask(&vgot, &vref);
    if (eq != 0xFF)
    {
        printf("[FAIL] isogeny_map_to_e2_pointe2_v8x eq_mask=%02x\n", (unsigned)eq);
        return 1;
    }

    return 0;
}

static int test_map_to_isogenous_e2_pointe2_v8x(void)
{
    static const char *msgs[8] = {
        "m20", "m21", "m22", "m23", "m24", "m25", "m26", "m27"};
    static const size_t lens[8] = {3, 3, 3, 3, 3, 3, 3, 3};
    static const char dst[] = "AVX8_MAP_ISO_E2_DST";
    vec384x u0[8];
    POINTonE23 mapped[8];
    blst_p2 ref[8], got[8];
    pointe2_8x vgot, vref;
    __mmask8 eq;
    int i;

    for (i = 0; i < 8; i++)
    {
        vec384x u[2];
        hash_to_field(u[0], 4, NULL, 0,
                      (const unsigned char *)msgs[i], lens[i],
                      (const unsigned char *)dst, strlen(dst));
        memcpy(u0[i], u[0], sizeof(vec384x));
        map_to_isogenous_E2(&mapped[i], u0[i]);
        memcpy(&ref[i], &mapped[i], sizeof(ref[i]));
    }

    map_to_isogenous_e2_pointe2_v8x(&vgot, u0);
    vec8x_to_blstp2_8x((blst_p2_8x *)got, &vgot);

    blstp2_8x_to_vec8x(&vgot, (const blst_p2_8x *)got);
    blstp2_8x_to_vec8x(&vref, (const blst_p2_8x *)ref);
    eq = pointe2_v8x_eq_proj_mask(&vgot, &vref);
    if (eq != 0xFF)
    {
        printf("[FAIL] map_to_isogenous_e2_pointe2_v8x eq_mask=%02x\n", (unsigned)eq);
        return 1;
    }

    return 0;
}

static int test_map_to_isogenous_e2_pair_pointe2_v8x(void)
{
    static const char *msgs[8] = {
        "p20", "p21", "p22", "p23", "p24", "p25", "p26", "p27"};
    static const size_t lens[8] = {3, 3, 3, 3, 3, 3, 3, 3};
    static const char dst[] = "AVX8_MAP_ISO_E2_PAIR_DST";
    vec384x u0[8], u1[8];
    POINTonE23 mapped;
    blst_p2 ref0[8], ref1[8], got0[8], got1[8];
    pointe2_8x v0, v1, vref0, vref1;
    __mmask8 eq0, eq1;
    int i;

    for (i = 0; i < 8; i++)
    {
        vec384x u[2];
        hash_to_field(u[0], 4, NULL, 0,
                      (const unsigned char *)msgs[i], lens[i],
                      (const unsigned char *)dst, strlen(dst));
        memcpy(u0[i], u[0], sizeof(vec384x));
        memcpy(u1[i], u[1], sizeof(vec384x));

        map_to_isogenous_E2(&mapped, u0[i]);
        memcpy(&ref0[i], &mapped, sizeof(ref0[i]));
        map_to_isogenous_E2(&mapped, u1[i]);
        memcpy(&ref1[i], &mapped, sizeof(ref1[i]));
    }

    map_to_isogenous_e2_pair_pointe2_v8x(&v0, &v1, u0, u1);
    vec8x_to_blstp2_8x((blst_p2_8x *)got0, &v0);
    vec8x_to_blstp2_8x((blst_p2_8x *)got1, &v1);

    blstp2_8x_to_vec8x(&v0, (const blst_p2_8x *)got0);
    blstp2_8x_to_vec8x(&v1, (const blst_p2_8x *)got1);
    blstp2_8x_to_vec8x(&vref0, (const blst_p2_8x *)ref0);
    blstp2_8x_to_vec8x(&vref1, (const blst_p2_8x *)ref1);
    eq0 = pointe2_v8x_eq_proj_mask(&v0, &vref0);
    eq1 = pointe2_v8x_eq_proj_mask(&v1, &vref1);
    if (eq0 != 0xFF || eq1 != 0xFF)
    {
        printf("[FAIL] map_to_isogenous_e2_pair_pointe2_v8x eq0=%02x eq1=%02x\n",
               (unsigned)eq0, (unsigned)eq1);
        return 1;
    }

    return 0;
}

static int test_map_to_isogenous_e1_pointe1_v8x(void)
{
    static const char *msgs[8] = {
        "g1i0", "g1i1", "g1i2", "g1i3", "g1i4", "g1i5", "g1i6", "g1i7"};
    static const size_t lens[8] = {4, 4, 4, 4, 4, 4, 4, 4};
    static const char dst[] = "AVX8_MAP_ISO_E1_DST";
    vec384 u0[8], u[2];
    blst_p1 ref[8], got[8];
    pointe1_8x vgot, vref;
    __mmask8 eq;
    int i;

    for (i = 0; i < 8; i++)
    {
        hash_to_field(u, 1, NULL, 0,
                      (const unsigned char *)msgs[i], lens[i],
                      (const unsigned char *)dst, strlen(dst));
        memcpy(u0[i], u[0], sizeof(vec384));
        map_to_isogenous_E1((POINTonE13 *)&ref[i], u0[i]);
    }

    map_to_isogenous_e1_pointe1_v8x(&vgot, u0);
    vec8x_to_blstp1_8x((blst_p1_8x *)got, &vgot);

    blstp1_8x_to_vec8x(&vgot, (const blst_p1_8x *)got);
    blstp1_8x_to_vec8x(&vref, (const blst_p1_8x *)ref);
    eq = pointe1_v8x_eq_proj_mask(&vgot, &vref);
    if (eq != 0xFF)
    {
        printf("[FAIL] map_to_isogenous_e1_pointe1_v8x eq_mask=%02x\n", (unsigned)eq);
        return 1;
    }

    return 0;
}

static int test_isogeny_map_to_e1_pointe1_v8x(void)
{
    static const char *msgs[8] = {
        "g1j0", "g1j1", "g1j2", "g1j3", "g1j4", "g1j5", "g1j6", "g1j7"};
    static const size_t lens[8] = {4, 4, 4, 4, 4, 4, 4, 4};
    static const char dst[] = "AVX8_ISOG_E1_DST";
    blst_p1 in[8], ref[8], got[8];
    pointe1_8x vin, vout, vref, vgot;
    int i;
    __mmask8 eq;

    for (i = 0; i < 8; i++)
    {
        vec384 u[2];
        blst_p1 q0, q1, sum;
        pointe1_2x2w mapped;

        hash_to_field(u, 2, NULL, 0,
                      (const unsigned char *)msgs[i], lens[i],
                      (const unsigned char *)dst, strlen(dst));

        map_to_isogenous_E1((POINTonE13 *)&q0, u[0]);
        map_to_isogenous_E1((POINTonE13 *)&q1, u[1]);
        sum = q0;
        blst_p1_add_or_double(&sum, &sum, &q1, Aprime_E11_test);
        memcpy(&in[i], &sum, sizeof(in[i]));

        isogeny_map_to_e1_vec_v1(&mapped, &in[i]);
        vec2x2_to_p1(&ref[i], mapped.xy, mapped.zz);
    }

    blstp1_8x_to_vec8x(&vin, (const blst_p1_8x *)in);
    isogeny_map_to_e1_pointe1_v8x(&vout, &vin);
    vec8x_to_blstp1_8x((blst_p1_8x *)got, &vout);

    blstp1_8x_to_vec8x(&vout, (const blst_p1_8x *)got);
    blstp1_8x_to_vec8x(&vref, (const blst_p1_8x *)ref);
    vgot = vout;
    eq = pointe1_v8x_eq_proj_mask(&vgot, &vref);
    if (eq != 0xFF)
    {
        printf("[FAIL] isogeny_map_to_e1_pointe1_v8x eq_mask=%02x\n", (unsigned)eq);
        return 1;
    }

    return 0;
}

static int test_clear_cofactor_g1_pointe1_v8x(void)
{
    static const char *msgs[8] = {
        "g1c0", "g1c1", "g1c2", "g1c3", "g1c4", "g1c5", "g1c6", "g1c7"};
    static const size_t lens[8] = {4, 4, 4, 4, 4, 4, 4, 4};
    static const char dst[] = "AVX8_CLRCOF_E1_DST";
    blst_p1 in[8], ref[8], got[8];
    pointe1_8x vin, vout, vref, vgot;
    int i;
    __mmask8 eq;

    for (i = 0; i < 8; i++)
    {
        vec384 u[2];
        blst_p1 q0, q1, sum;
        pointe1_2x2w iso;

        hash_to_field(u, 2, NULL, 0,
                      (const unsigned char *)msgs[i], lens[i],
                      (const unsigned char *)dst, strlen(dst));

        map_to_isogenous_E1((POINTonE13 *)&q0, u[0]);
        map_to_isogenous_E1((POINTonE13 *)&q1, u[1]);
        sum = q0;
        blst_p1_add_or_double(&sum, &sum, &q1, Aprime_E11_test);

        isogeny_map_to_e1_vec_v1(&iso, &sum);
        vec2x2_to_p1(&in[i], iso.xy, iso.zz);

        map_to_g1_vec(&ref[i], u[0], u[1]);
    }

    blstp1_8x_to_vec8x(&vin, (const blst_p1_8x *)in);
    clear_cofactor_g1_pointe1_v8x(&vout, &vin);
    vec8x_to_blstp1_8x((blst_p1_8x *)got, &vout);

    blstp1_8x_to_vec8x(&vout, (const blst_p1_8x *)got);
    blstp1_8x_to_vec8x(&vref, (const blst_p1_8x *)ref);
    vgot = vout;
    eq = pointe1_v8x_eq_proj_mask(&vgot, &vref);
    if (eq != 0xFF)
    {
        printf("[FAIL] clear_cofactor_g1_pointe1_v8x eq_mask=%02x\n", (unsigned)eq);
        return 1;
    }

    return 0;
}

static int test_fp12_mul_8x1(void)
{
    blst_scalar sk_a, sk_b, sk_c, sk_d;
    unsigned char ikm_a[32], ikm_b[32], ikm_c[32], ikm_d[32];
    blst_p2 qa, qb;
    blst_p1 pa, pb;
    blst_p2_affine qa_aff, qb_aff;
    blst_p1_affine pa_aff, pb_aff;
    blst_fp12 f1, f2, ref, got;

    memset(ikm_a, 0x11, sizeof(ikm_a));
    memset(ikm_b, 0x22, sizeof(ikm_b));
    memset(ikm_c, 0x33, sizeof(ikm_c));
    memset(ikm_d, 0x44, sizeof(ikm_d));

    blst_keygen(&sk_a, ikm_a, sizeof(ikm_a), NULL, 0);
    blst_keygen(&sk_b, ikm_b, sizeof(ikm_b), NULL, 0);
    blst_keygen(&sk_c, ikm_c, sizeof(ikm_c), NULL, 0);
    blst_keygen(&sk_d, ikm_d, sizeof(ikm_d), NULL, 0);

    blst_sk_to_pk_in_g2(&qa, &sk_a);
    blst_sk_to_pk_in_g1(&pa, &sk_b);
    blst_sk_to_pk_in_g2(&qb, &sk_c);
    blst_sk_to_pk_in_g1(&pb, &sk_d);

    blst_p2_to_affine(&qa_aff, &qa);
    blst_p1_to_affine(&pa_aff, &pa);
    blst_p2_to_affine(&qb_aff, &qb);
    blst_p1_to_affine(&pb_aff, &pb);

    blst_miller_loop(&f1, &qa_aff, &pa_aff);
    blst_miller_loop(&f2, &qb_aff, &pb_aff);

    blst_fp12_mul(&ref, &f1, &f2);
    fp12_mul_8x1(&got, &f1, &f2);

    if (memcmp(&ref, &got, sizeof(ref)) != 0)
    {
        printf("[FAIL] fp12_mul_8x1 mismatch\n");
        return 1;
    }

    return 0;
}

static void make_fp12_miller_samples(blst_fp12 out[4])
{
    int i;

    for (i = 0; i < 4; i++)
    {
        blst_scalar sk_q, sk_p;
        blst_p2 q;
        blst_p1 p;
        blst_p2_affine q_aff;
        blst_p1_affine p_aff;
        unsigned char ikm_q[32];
        unsigned char ikm_p[32];

        memset(ikm_q, (unsigned char)(0x10 + i), sizeof(ikm_q));
        memset(ikm_p, (unsigned char)(0x40 + i), sizeof(ikm_p));
        blst_keygen(&sk_q, ikm_q, sizeof(ikm_q), NULL, 0);
        blst_keygen(&sk_p, ikm_p, sizeof(ikm_p), NULL, 0);
        blst_sk_to_pk_in_g2(&q, &sk_q);
        blst_sk_to_pk_in_g1(&p, &sk_p);
        blst_p2_to_affine(&q_aff, &q);
        blst_p1_to_affine(&p_aff, &p);
        blst_miller_loop(&out[i], &q_aff, &p_aff);
    }
}

static void fp6_mul_scalar_local(vec384fp6 ret, const vec384fp6 a, const vec384fp6 b);
static void fp6_add_scalar_local(vec384fp6 ret, const vec384fp6 a, const vec384fp6 b);
static void fp6_sub_scalar_local(vec384fp6 ret, const vec384fp6 a, const vec384fp6 b);
static void fp6_mul_by_v_scalar_local(vec384fp6 ret, const vec384fp6 a);

static int test_fp12_sqr_8x1(void)
{
    blst_fp12 samples[4];
    int i;

    make_fp12_miller_samples(samples);

    for (i = 0; i < 4; i++)
    {
        blst_fp12 ref, got, inplace;

        blst_fp12_sqr(&ref, &samples[i]);

        fp12_sqr_8x1(&got, &samples[i]);
        if (memcmp(&ref, &got, sizeof(ref)) != 0)
        {
            printf("[FAIL] fp12_sqr_8x1 mismatch case=%d\n", i);
            return 1;
        }

        inplace = samples[i];
        fp12_sqr_8x1(&inplace, &inplace);
        if (memcmp(&ref, &inplace, sizeof(ref)) != 0)
        {
            printf("[FAIL] fp12_sqr_8x1 inplace mismatch case=%d\n", i);
            return 1;
        }
    }

    return 0;
}

static int test_fp12_sqr_2x(void)
{
    blst_fp12 samples[4];
    vec384fp12 in[2], got[2], ref[2];
    int case_id, lane;

    make_fp12_miller_samples(samples);

    for (case_id = 0; case_id < 2; case_id++)
    {
        for (lane = 0; lane < 2; lane++)
            memcpy(&in[lane], &samples[case_id * 2 + lane], sizeof(vec384fp12));

        sqr_fp12_vector(ref[0], in[0]);
        sqr_fp12_vector(ref[1], in[1]);
        sqr_fp12_2x(got, in);

        for (lane = 0; lane < 2; lane++)
        {
            if (memcmp(&ref[lane], &got[lane], sizeof(vec384fp12)) != 0)
            {
                printf("[FAIL] fp12_sqr_2x mismatch case=%d lane=%d\n", case_id, lane);
                return 1;
            }
        }

        sqr_fp12_2x(in, in);
        for (lane = 0; lane < 2; lane++)
        {
            if (memcmp(&ref[lane], &in[lane], sizeof(vec384fp12)) != 0)
            {
                printf("[FAIL] fp12_sqr_2x inplace mismatch case=%d lane=%d\n", case_id, lane);
                return 1;
            }
        }
    }

    return 0;
}

static void set_fp2_lane_from_vec384_local(fp2_4x2x1w out, int lane, const vec384x v)
{
    uint64_t active[NWORDS];
    conv_u64_mont48_to_active_mpi(active, v[0]);
    set_channel_8x1w(out, active, 2 * lane);
    conv_u64_mont48_to_active_mpi(active, v[1]);
    set_channel_8x1w(out, active, 2 * lane + 1);
}

static void make_mul_by_xy00z0_inputs_from_fp12(fp2_4x2x1w a01, fp2_4x2x1w a2,
                                                fp2_4x2x1w b01, fp2_4x2x1w b4,
                                                const vec384fp12 *a, const vec384fp12 *b)
{
    vec_zero(a01, sizeof(fp2_4x2x1w));
    vec_zero(a2, sizeof(fp2_4x2x1w));
    vec_zero(b01, sizeof(fp2_4x2x1w));
    vec_zero(b4, sizeof(fp2_4x2x1w));

    set_fp2_lane_from_vec384_local(a01, 0, (*a)[0][0]);
    set_fp2_lane_from_vec384_local(a01, 1, (*a)[0][1]);
    set_fp2_lane_from_vec384_local(a01, 2, (*a)[1][0]);
    set_fp2_lane_from_vec384_local(a01, 3, (*a)[1][1]);

    set_fp2_lane_from_vec384_local(a2, 0, (*a)[0][2]);
    set_fp2_lane_from_vec384_local(a2, 1, (*a)[0][2]);
    set_fp2_lane_from_vec384_local(a2, 2, (*a)[1][2]);
    set_fp2_lane_from_vec384_local(a2, 3, (*a)[1][2]);

    set_fp2_lane_from_vec384_local(b01, 0, (*b)[0][0]);
    set_fp2_lane_from_vec384_local(b01, 1, (*b)[0][1]);
    set_fp2_lane_from_vec384_local(b01, 2, (*b)[0][0]);
    set_fp2_lane_from_vec384_local(b01, 3, (*b)[0][1]);

    set_fp2_lane_from_vec384_local(b4, 0, (*b)[1][1]);
    set_fp2_lane_from_vec384_local(b4, 1, (*b)[1][1]);
    set_fp2_lane_from_vec384_local(b4, 2, (*b)[1][1]);
    set_fp2_lane_from_vec384_local(b4, 3, (*b)[1][1]);
}

static int test_mul_by_xy00z0_fp12_2x(void)
{
    blst_fp12 samples[4];
    fp2_4x2x1w a01[2], a2[2], b01[2], b4[2], got0[2], ref0[2];
    fp2_2x2x2w got1[2], ref1[2];
    int i;

    make_fp12_miller_samples(samples);
    for (i = 0; i < 2; i++)
        make_mul_by_xy00z0_inputs_from_fp12(a01[i], a2[i], b01[i], b4[i],
                                            &samples[i], &samples[i + 2]);

    mul_by_xy00z0_fp12_vec_v1(ref0[0], ref1[0], a01[0], a2[0], b01[0], b4[0]);
    mul_by_xy00z0_fp12_vec_v1(ref0[1], ref1[1], a01[1], a2[1], b01[1], b4[1]);
    mul_by_xy00z0_fp12_2x(got0, got1, a01, a2, b01, b4);

    for (i = 0; i < 2; i++)
    {
        if (memcmp(ref0[i], got0[i], sizeof(fp2_4x2x1w)) != 0 ||
            memcmp(ref1[i], got1[i], sizeof(fp2_2x2x2w)) != 0)
        {
            printf("[FAIL] mul_by_xy00z0_fp12_2x mismatch lane=%d\n", i);
            return 1;
        }
    }

    return 0;
}

static void fp6_mul_scalar_local(vec384fp6 ret, const vec384fp6 a, const vec384fp6 b)
{
    vec384x t0, t1, t2, t3;

    mul_fp2(t0, a[0], b[0]);
    mul_fp2(t1, a[1], b[1]);
    mul_fp2(t2, a[2], b[2]);

    add_fp2(t3, a[1], a[2]);
    add_fp2(ret[0], b[1], b[2]);
    mul_fp2(ret[0], t3, ret[0]);
    sub_fp2(ret[0], ret[0], t1);
    sub_fp2(ret[0], ret[0], t2);
    mul_by_1_plus_i_mod_384x(ret[1], ret[0], BLS12_381_P);
    add_fp2(ret[0], ret[1], t0);

    add_fp2(t3, a[0], a[1]);
    add_fp2(ret[1], b[0], b[1]);
    mul_fp2(ret[1], t3, ret[1]);
    sub_fp2(ret[1], ret[1], t0);
    sub_fp2(ret[1], ret[1], t1);
    mul_by_1_plus_i_mod_384x(t3, t2, BLS12_381_P);
    add_fp2(ret[1], ret[1], t3);

    add_fp2(t3, a[0], a[2]);
    add_fp2(ret[2], b[0], b[2]);
    mul_fp2(ret[2], t3, ret[2]);
    sub_fp2(ret[2], ret[2], t0);
    sub_fp2(ret[2], ret[2], t2);
    add_fp2(ret[2], ret[2], t1);
}

static void fp6_add_scalar_local(vec384fp6 ret, const vec384fp6 a, const vec384fp6 b)
{
    int i;
    for (i = 0; i < 3; i++)
        add_fp2(ret[i], a[i], b[i]);
}

static void fp6_sub_scalar_local(vec384fp6 ret, const vec384fp6 a, const vec384fp6 b)
{
    int i;
    for (i = 0; i < 3; i++)
        sub_fp2(ret[i], a[i], b[i]);
}

static void fp6_mul_by_v_scalar_local(vec384fp6 ret, const vec384fp6 a)
{
    mul_by_1_plus_i_mod_384x(ret[0], a[2], BLS12_381_P);
    vec_copy(ret[1], a[0], sizeof(vec384x));
    vec_copy(ret[2], a[1], sizeof(vec384x));
}

static void fill_fp2_small(vec384x out, uint64_t re, uint64_t im)
{
    memset(out, 0, sizeof(vec384x));
    out[0][0] = (limb_t)re;
    out[1][0] = (limb_t)im;
}

static void fill_fp6_small(vec384fp6 out, uint64_t base)
{
    fill_fp2_small(out[0], base + 0, base + 1);
    fill_fp2_small(out[1], base + 2, base + 3);
    fill_fp2_small(out[2], base + 4, base + 5);
}

static int test_fp6_sqr_8x1(void)
{
    blst_fp12 samples[4];
    int i, comp;

    make_fp12_miller_samples(samples);

    for (i = 0; i < 4; i++)
    {
        for (comp = 0; comp < 2; comp++)
        {
            blst_fp12 in12, ref12;
            blst_fp6 ref, got, inplace;

            memset(&in12, 0, sizeof(in12));
            in12.fp6[0] = samples[i].fp6[comp];
            blst_fp12_sqr(&ref12, &in12);
            ref = ref12.fp6[0];

            fp6_sqr_8x1(&got, &in12.fp6[0]);
            if (memcmp(&ref, &got, sizeof(ref)) != 0)
            {
                printf("[FAIL] fp6_sqr_8x1 mismatch case=%d comp=%d\n", i, comp);
                return 1;
            }

            inplace = in12.fp6[0];
            fp6_sqr_8x1(&inplace, &inplace);
            if (memcmp(&ref, &inplace, sizeof(ref)) != 0)
            {
                printf("[FAIL] fp6_sqr_8x1 inplace mismatch case=%d comp=%d\n", i, comp);
                return 1;
            }
        }
    }

    return 0;
}

static size_t make_pairing_msg(unsigned char out[64], int case_id, int lane)
{
    size_t len = (size_t)(8 + ((case_id * 13 + lane * 7) % 31));
    size_t i;
    for (i = 0; i < len; i++)
        out[i] = (unsigned char)(0x20 + ((case_id * 17 + lane * 19 + (int)i) % 95));
    return len;
}

static void map_msg_for_pairing_g1(blst_p1 *out,
                                   const unsigned char *msg, size_t msg_len,
                                   const unsigned char *dst, size_t dst_len)
{
    blst_hash_to_g1(out, msg, msg_len, dst, dst_len, NULL, 0);
}

static void map_msg_for_pairing_g2(blst_p2 *out,
                                   const unsigned char *msg, size_t msg_len,
                                   const unsigned char *dst, size_t dst_len)
{
    blst_hash_to_g2(out, msg, msg_len, dst, dst_len, NULL, 0);
}

static int run_pairing_e2e_min_sig_g2_vec(int n,
                                          const unsigned char *dst, size_t dst_len,
                                          int case_id)
{
    blst_scalar sk;
    blst_p2 pk_jac;
    blst_p2_affine pk_aff[16];
    blst_p1 h, sig_i, sig_aggr;
    blst_p1_affine sig_aggr_aff;
    unsigned char msgs[16][64];
    size_t msg_lens[16];
    unsigned char ikm[32];
    blst_pairing *ctx;
    size_t sz;
    int i, j;

    if (n <= 0 || n > 16)
        return 1;

    for (i = 0; i < n; i++)
    {
        for (j = 0; j < (int)sizeof(ikm); j++)
            ikm[j] = (unsigned char)(case_id * 29 + i * 11 + j);
        blst_keygen(&sk, ikm, sizeof(ikm), NULL, 0);
        blst_sk_to_pk_in_g2(&pk_jac, &sk);
        blst_p2_to_affine(&pk_aff[i], &pk_jac);

        msg_lens[i] = make_pairing_msg(msgs[i], case_id, i);
        map_msg_for_pairing_g1(&h, msgs[i], msg_lens[i], dst, dst_len);
        blst_sign_pk_in_g2(&sig_i, &h, &sk);
        if (i == 0)
            memcpy(&sig_aggr, &sig_i, sizeof(sig_aggr));
        else
            blst_p1_add_or_double(&sig_aggr, &sig_aggr, &sig_i, NULL);
    }
    blst_p1_to_affine(&sig_aggr_aff, &sig_aggr);

    sz = blst_pairing_sizeof();
    ctx = (blst_pairing *)malloc(sz);
    if (ctx == NULL)
    {
        printf("[FAIL] alloc pairing ctx (g2 min-sig)\n");
        return 1;
    }

    blst_pairing_init(ctx, 1, dst, dst_len);
    for (i = 0; i < n; i++)
    {
        BLST_ERROR e = pairing_chk_n_aggr_pk_in_g2_vec(
            ctx,
            &pk_aff[i],
            1,
            (i == 0) ? &sig_aggr_aff : NULL,
            1,
            msgs[i], msg_lens[i],
            NULL, 0);
        if (e != BLST_SUCCESS)
        {
            printf("[FAIL] pairing g2 vec aggregate n=%d i=%d err=%d\n",
                   n, i, (int)e);
            free(ctx);
            return 1;
        }
    }

    blst_pairing_commit(ctx);
    if (!pairing_finalverify_vec(ctx, NULL))
    {
        printf("[FAIL] pairing g2 vec finalverify n=%d\n", n);
        free(ctx);
        return 1;
    }

    free(ctx);
    return 0;
}

static int run_pairing_e2e_min_pk_g1_vec(int n,
                                         const unsigned char *dst, size_t dst_len,
                                         int case_id)
{
    blst_scalar sk;
    blst_p1 pk_jac;
    blst_p1_affine pk_aff[16];
    blst_p2 h, sig_i, sig_aggr;
    blst_p2_affine sig_aggr_aff;
    unsigned char msgs[16][64];
    size_t msg_lens[16];
    unsigned char ikm[32];
    blst_pairing *ctx;
    size_t sz;
    int i, j;

    if (n <= 0 || n > 16)
        return 1;

    for (i = 0; i < n; i++)
    {
        for (j = 0; j < (int)sizeof(ikm); j++)
            ikm[j] = (unsigned char)(case_id * 37 + i * 13 + j);
        blst_keygen(&sk, ikm, sizeof(ikm), NULL, 0);
        blst_sk_to_pk_in_g1(&pk_jac, &sk);
        blst_p1_to_affine(&pk_aff[i], &pk_jac);

        msg_lens[i] = make_pairing_msg(msgs[i], case_id, i);
        map_msg_for_pairing_g2(&h, msgs[i], msg_lens[i], dst, dst_len);
        blst_sign_pk_in_g1(&sig_i, &h, &sk);
        if (i == 0)
            memcpy(&sig_aggr, &sig_i, sizeof(sig_aggr));
        else
            blst_p2_add_or_double(&sig_aggr, &sig_aggr, &sig_i, NULL);
    }
    blst_p2_to_affine(&sig_aggr_aff, &sig_aggr);

    sz = blst_pairing_sizeof();
    ctx = (blst_pairing *)malloc(sz);
    if (ctx == NULL)
    {
        printf("[FAIL] alloc pairing ctx (g1 min-pk)\n");
        return 1;
    }

    blst_pairing_init(ctx, 1, dst, dst_len);
    for (i = 0; i < n; i++)
    {
        BLST_ERROR e = pairing_chk_n_aggr_pk_in_g1_vec(
            ctx,
            &pk_aff[i],
            1,
            (i == 0) ? &sig_aggr_aff : NULL,
            1,
            msgs[i], msg_lens[i],
            NULL, 0);
        if (e != BLST_SUCCESS)
        {
            printf("[FAIL] pairing g1 vec aggregate n=%d i=%d err=%d\n",
                   n, i, (int)e);
            free(ctx);
            return 1;
        }
    }

    blst_pairing_commit(ctx);
    if (!pairing_finalverify_vec(ctx, NULL))
    {
        printf("[FAIL] pairing g1 vec finalverify n=%d\n", n);
        free(ctx);
        return 1;
    }

    free(ctx);
    return 0;
}

static int test_pairing_aggregate_e2e_vec(void)
{
    static const unsigned char dst[] = "AVX8_PAIR_E2E_DST";

    if (run_pairing_e2e_min_sig_g2_vec(8, dst, sizeof(dst) - 1, 1) != 0)
        return 1;
    if (run_pairing_e2e_min_sig_g2_vec(7, dst, sizeof(dst) - 1, 2) != 0)
        return 1;
    if (run_pairing_e2e_min_sig_g2_vec(9, dst, sizeof(dst) - 1, 3) != 0)
        return 1;

    if (run_pairing_e2e_min_pk_g1_vec(8, dst, sizeof(dst) - 1, 4) != 0)
        return 1;
    if (run_pairing_e2e_min_pk_g1_vec(7, dst, sizeof(dst) - 1, 5) != 0)
        return 1;
    if (run_pairing_e2e_min_pk_g1_vec(9, dst, sizeof(dst) - 1, 6) != 0)
        return 1;

    return 0;
}

static int run_pairing_e2e_min_sig_g2_batch8(const unsigned char *dst, size_t dst_len,
                                             int case_id)
{
    blst_scalar sk;
    blst_p2 pk_jac;
    blst_p2_affine pk_aff[8];
    blst_p1 h, sig_i, sig_aggr;
    blst_p1_affine sig_aggr_aff;
    unsigned char msgs[8][64];
    size_t msg_lens[8];
    const void *msg_ptrs[8];
    unsigned char ikm[32];
    blst_pairing *ctx;
    size_t sz;
    int i, j;

    for (i = 0; i < 8; i++)
    {
        for (j = 0; j < (int)sizeof(ikm); j++)
            ikm[j] = (unsigned char)(0x90 + case_id * 11 + i * 7 + j);
        blst_keygen(&sk, ikm, sizeof(ikm), NULL, 0);
        blst_sk_to_pk_in_g2(&pk_jac, &sk);
        blst_p2_to_affine(&pk_aff[i], &pk_jac);

        msg_lens[i] = make_pairing_msg(msgs[i], case_id, i);
        msg_ptrs[i] = msgs[i];
        map_msg_for_pairing_g1(&h, msgs[i], msg_lens[i], dst, dst_len);
        blst_sign_pk_in_g2(&sig_i, &h, &sk);
        if (i == 0)
            memcpy(&sig_aggr, &sig_i, sizeof(sig_aggr));
        else
            blst_p1_add_or_double(&sig_aggr, &sig_aggr, &sig_i, NULL);
    }
    blst_p1_to_affine(&sig_aggr_aff, &sig_aggr);

    sz = blst_pairing_sizeof();
    ctx = (blst_pairing *)malloc(sz);
    if (ctx == NULL)
    {
        printf("[FAIL] alloc pairing ctx (g2 min-sig batch8)\n");
        return 1;
    }

    blst_pairing_init(ctx, 1, dst, dst_len);
    {
        BLST_ERROR e = pairing_chk_n_aggr_pk_in_g2_batch8_vec(
            ctx,
            pk_aff,
            1,
            &sig_aggr_aff,
            1,
            msg_ptrs, msg_lens,
            NULL, NULL);
        if (e != BLST_SUCCESS)
        {
            printf("[FAIL] pairing g2 batch8 aggregate err=%d\n", (int)e);
            free(ctx);
            return 1;
        }
    }

    blst_pairing_commit(ctx);
    if (!pairing_finalverify_vec(ctx, NULL))
    {
        printf("[FAIL] pairing g2 batch8 finalverify\n");
        free(ctx);
        return 1;
    }

    free(ctx);
    return 0;
}

static int run_pairing_e2e_min_pk_g1_batch8(const unsigned char *dst, size_t dst_len,
                                            int case_id)
{
    blst_scalar sk;
    blst_p1 pk_jac;
    blst_p1_affine pk_aff[8];
    blst_p2 h, sig_i, sig_aggr;
    blst_p2_affine sig_aggr_aff;
    unsigned char msgs[8][64];
    size_t msg_lens[8];
    const void *msg_ptrs[8];
    unsigned char ikm[32];
    blst_pairing *ctx;
    size_t sz;
    int i, j;

    for (i = 0; i < 8; i++)
    {
        for (j = 0; j < (int)sizeof(ikm); j++)
            ikm[j] = (unsigned char)(0xa0 + case_id * 13 + i * 9 + j);
        blst_keygen(&sk, ikm, sizeof(ikm), NULL, 0);
        blst_sk_to_pk_in_g1(&pk_jac, &sk);
        blst_p1_to_affine(&pk_aff[i], &pk_jac);

        msg_lens[i] = make_pairing_msg(msgs[i], case_id, i);
        msg_ptrs[i] = msgs[i];
        map_msg_for_pairing_g2(&h, msgs[i], msg_lens[i], dst, dst_len);
        blst_sign_pk_in_g1(&sig_i, &h, &sk);
        if (i == 0)
            memcpy(&sig_aggr, &sig_i, sizeof(sig_aggr));
        else
            blst_p2_add_or_double(&sig_aggr, &sig_aggr, &sig_i, NULL);
    }
    blst_p2_to_affine(&sig_aggr_aff, &sig_aggr);

    sz = blst_pairing_sizeof();
    ctx = (blst_pairing *)malloc(sz);
    if (ctx == NULL)
    {
        printf("[FAIL] alloc pairing ctx (g1 min-pk batch8)\n");
        return 1;
    }

    blst_pairing_init(ctx, 1, dst, dst_len);
    {
        BLST_ERROR e = pairing_chk_n_aggr_pk_in_g1_batch8_vec(
            ctx,
            pk_aff,
            1,
            &sig_aggr_aff,
            1,
            msg_ptrs, msg_lens,
            NULL, NULL);
        if (e != BLST_SUCCESS)
        {
            printf("[FAIL] pairing g1 batch8 aggregate err=%d\n", (int)e);
            free(ctx);
            return 1;
        }
    }

    blst_pairing_commit(ctx);
    if (!pairing_finalverify_vec(ctx, NULL))
    {
        printf("[FAIL] pairing g1 batch8 finalverify\n");
        free(ctx);
        return 1;
    }

    free(ctx);
    return 0;
}

static int test_pairing_aggregate_e2e_batch8(void)
{
    static const unsigned char dst[] = "AVX8_PAIR_E2E_BATCH8_DST";

    if (run_pairing_e2e_min_sig_g2_batch8(dst, sizeof(dst) - 1, 41) != 0)
        return 1;
    if (run_pairing_e2e_min_pk_g1_batch8(dst, sizeof(dst) - 1, 42) != 0)
        return 1;

    return 0;
}

static void make_pairing_scalar(unsigned char out[32], size_t *nbits,
                                int case_id, int lane)
{
    size_t i;
    size_t bits = (size_t)(96 + ((case_id * 17 + lane * 13) % 144)); /* [96,239] */
    size_t nbytes = (bits + 7) / 8;

    for (i = 0; i < 32; i++)
        out[i] = (unsigned char)(0x31 + ((case_id * 23 + lane * 29 + (int)i) & 0x7f));

    if ((bits & 7) != 0)
        out[nbytes - 1] &= (unsigned char)((1u << (bits & 7)) - 1u);
    out[0] |= 1u; /* avoid accidental zero scalar */
    *nbits = bits;
}

static int run_pairing_muln_min_sig_g2_vec_vs_ref(int n,
                                                  const unsigned char *dst, size_t dst_len,
                                                  int case_id)
{
    blst_scalar sk;
    blst_p2 pk_jac;
    blst_p2_affine pk_aff[16];
    blst_p1 h, sig_jac, sig_scaled, sig_aggr_jac;
    blst_p1_affine sig_aggr_aff;
    unsigned char msgs[16][64];
    size_t msg_lens[16];
    unsigned char scalars[16][32];
    size_t scalar_bits[16];
    unsigned char ikm[32];
    blst_pairing *ctx_vec;
    size_t sz;
    int i, j;
    int sig_aggr_init = 0;

    if (n <= 0 || n > 16)
        return 1;

    for (i = 0; i < n; i++)
    {
        for (j = 0; j < (int)sizeof(ikm); j++)
            ikm[j] = (unsigned char)(0x60 + case_id * 7 + i * 11 + j);
        blst_keygen(&sk, ikm, sizeof(ikm), NULL, 0);
        blst_sk_to_pk_in_g2(&pk_jac, &sk);
        blst_p2_to_affine(&pk_aff[i], &pk_jac);

        msg_lens[i] = make_pairing_msg(msgs[i], case_id, i);
        map_msg_for_pairing_g1(&h, msgs[i], msg_lens[i], dst, dst_len);
        blst_sign_pk_in_g2(&sig_jac, &h, &sk);
        make_pairing_scalar(scalars[i], &scalar_bits[i], case_id, i);

        blst_p1_mult(&sig_scaled, &sig_jac, scalars[i], scalar_bits[i]);
        if (!sig_aggr_init)
        {
            memcpy(&sig_aggr_jac, &sig_scaled, sizeof(sig_aggr_jac));
            sig_aggr_init = 1;
        }
        else
        {
            blst_p1_add_or_double(&sig_aggr_jac, &sig_aggr_jac, &sig_scaled, NULL);
        }
    }
    blst_p1_to_affine(&sig_aggr_aff, &sig_aggr_jac);

    sz = blst_pairing_sizeof();
    ctx_vec = (blst_pairing *)malloc(sz);
    if (ctx_vec == NULL)
    {
        printf("[FAIL] alloc pairing ctx (mul_n g2)\n");
        free(ctx_vec);
        return 1;
    }

    blst_pairing_init(ctx_vec, 1, dst, dst_len);
    {
        BLST_ERROR ev = pairing_chk_n_mul_n_aggr_pk_in_g2_vec(
            ctx_vec,
            NULL, 0,
            &sig_aggr_aff, 1,
            NULL, 0,
            NULL, 0,
            NULL, 0);
        if (ev != BLST_SUCCESS)
        {
            printf("[FAIL] mul_n g2 set aggr sig ev=%d\n", (int)ev);
            free(ctx_vec);
            return 1;
        }
    }
    for (i = 0; i < n; i++)
    {
        BLST_ERROR ev = pairing_chk_n_mul_n_aggr_pk_in_g2_vec(
            ctx_vec,
            &pk_aff[i], 1,
            NULL, 0,
            scalars[i], scalar_bits[i],
            msgs[i], msg_lens[i],
            NULL, 0);
        if (ev != BLST_SUCCESS)
        {
            printf("[FAIL] mul_n g2 aggregate n=%d i=%d ev=%d\n",
                   n, i, (int)ev);
            free(ctx_vec);
            return 1;
        }
    }

    blst_pairing_commit(ctx_vec);
    {
        int vv = pairing_finalverify_vec(ctx_vec, NULL);
        if (!vv)
        {
            printf("[FAIL] mul_n g2 finalverify n=%d vv=%d\n", n, vv);
            free(ctx_vec);
            return 1;
        }
    }

    free(ctx_vec);
    return 0;
}

static int run_pairing_muln_min_pk_g1_vec_vs_ref(int n,
                                                 const unsigned char *dst, size_t dst_len,
                                                 int case_id)
{
    blst_scalar sk;
    blst_p1 pk_jac;
    blst_p1_affine pk_aff[16];
    blst_p2 h, sig_jac, sig_scaled, sig_aggr_jac;
    blst_p2_affine sig_aggr_aff;
    unsigned char msgs[16][64];
    size_t msg_lens[16];
    unsigned char scalars[16][32];
    size_t scalar_bits[16];
    unsigned char ikm[32];
    blst_pairing *ctx_vec;
    size_t sz;
    int i, j;
    int sig_aggr_init = 0;

    if (n <= 0 || n > 16)
        return 1;

    for (i = 0; i < n; i++)
    {
        for (j = 0; j < (int)sizeof(ikm); j++)
            ikm[j] = (unsigned char)(0x70 + case_id * 9 + i * 13 + j);
        blst_keygen(&sk, ikm, sizeof(ikm), NULL, 0);
        blst_sk_to_pk_in_g1(&pk_jac, &sk);
        blst_p1_to_affine(&pk_aff[i], &pk_jac);

        msg_lens[i] = make_pairing_msg(msgs[i], case_id, i);
        map_msg_for_pairing_g2(&h, msgs[i], msg_lens[i], dst, dst_len);
        blst_sign_pk_in_g1(&sig_jac, &h, &sk);
        make_pairing_scalar(scalars[i], &scalar_bits[i], case_id, i);

        blst_p2_mult(&sig_scaled, &sig_jac, scalars[i], scalar_bits[i]);
        if (!sig_aggr_init)
        {
            memcpy(&sig_aggr_jac, &sig_scaled, sizeof(sig_aggr_jac));
            sig_aggr_init = 1;
        }
        else
        {
            blst_p2_add_or_double(&sig_aggr_jac, &sig_aggr_jac, &sig_scaled, NULL);
        }
    }
    blst_p2_to_affine(&sig_aggr_aff, &sig_aggr_jac);

    sz = blst_pairing_sizeof();
    ctx_vec = (blst_pairing *)malloc(sz);
    if (ctx_vec == NULL)
    {
        printf("[FAIL] alloc pairing ctx (mul_n g1)\n");
        free(ctx_vec);
        return 1;
    }

    blst_pairing_init(ctx_vec, 1, dst, dst_len);
    {
        BLST_ERROR ev = pairing_chk_n_mul_n_aggr_pk_in_g1_vec(
            ctx_vec,
            NULL, 0,
            &sig_aggr_aff, 1,
            NULL, 0,
            NULL, 0,
            NULL, 0);
        if (ev != BLST_SUCCESS)
        {
            printf("[FAIL] mul_n g1 set aggr sig ev=%d\n", (int)ev);
            free(ctx_vec);
            return 1;
        }
    }
    for (i = 0; i < n; i++)
    {
        BLST_ERROR ev = pairing_chk_n_mul_n_aggr_pk_in_g1_vec(
            ctx_vec,
            &pk_aff[i], 1,
            NULL, 0,
            scalars[i], scalar_bits[i],
            msgs[i], msg_lens[i],
            NULL, 0);
        if (ev != BLST_SUCCESS)
        {
            printf("[FAIL] mul_n g1 aggregate n=%d i=%d ev=%d\n",
                   n, i, (int)ev);
            free(ctx_vec);
            return 1;
        }
    }

    blst_pairing_commit(ctx_vec);
    {
        int vv = pairing_finalverify_vec(ctx_vec, NULL);
        if (!vv)
        {
            printf("[FAIL] mul_n g1 finalverify n=%d vv=%d\n", n, vv);
            free(ctx_vec);
            return 1;
        }
    }

    free(ctx_vec);
    return 0;
}

static int test_pairing_muln_e2e_vec(void)
{
    static const unsigned char dst[] = "AVX8_PAIR_MULN_DST";

    if (run_pairing_muln_min_sig_g2_vec_vs_ref(8, dst, sizeof(dst) - 1, 21) != 0)
        return 1;
    if (run_pairing_muln_min_sig_g2_vec_vs_ref(7, dst, sizeof(dst) - 1, 22) != 0)
        return 1;
    if (run_pairing_muln_min_sig_g2_vec_vs_ref(9, dst, sizeof(dst) - 1, 23) != 0)
        return 1;

    if (run_pairing_muln_min_pk_g1_vec_vs_ref(8, dst, sizeof(dst) - 1, 31) != 0)
        return 1;
    if (run_pairing_muln_min_pk_g1_vec_vs_ref(7, dst, sizeof(dst) - 1, 32) != 0)
        return 1;
    if (run_pairing_muln_min_pk_g1_vec_vs_ref(9, dst, sizeof(dst) - 1, 33) != 0)
        return 1;

    return 0;
}

static int run_pairing_muln_min_sig_g2_batch8(const unsigned char *dst, size_t dst_len,
                                              int case_id)
{
    blst_scalar sk;
    blst_p2 pk_jac;
    blst_p2_affine pk_aff[8];
    blst_p1 h, sig_jac, sig_scaled, sig_aggr_jac;
    blst_p1_affine sig_aggr_aff;
    unsigned char msgs[8][64];
    size_t msg_lens[8];
    const void *msg_ptrs[8];
    unsigned char scalars_bytes[8][32];
    const byte *scalars[8];
    size_t scalar_bits[8];
    unsigned char ikm[32];
    blst_pairing *ctx_vec;
    size_t sz;
    int i, j;
    int sig_aggr_init = 0;

    for (i = 0; i < 8; i++)
    {
        for (j = 0; j < (int)sizeof(ikm); j++)
            ikm[j] = (unsigned char)(0xb0 + case_id * 7 + i * 11 + j);
        blst_keygen(&sk, ikm, sizeof(ikm), NULL, 0);
        blst_sk_to_pk_in_g2(&pk_jac, &sk);
        blst_p2_to_affine(&pk_aff[i], &pk_jac);

        msg_lens[i] = make_pairing_msg(msgs[i], case_id, i);
        msg_ptrs[i] = msgs[i];
        map_msg_for_pairing_g1(&h, msgs[i], msg_lens[i], dst, dst_len);
        blst_sign_pk_in_g2(&sig_jac, &h, &sk);
        make_pairing_scalar(scalars_bytes[i], &scalar_bits[i], case_id, i);
        scalars[i] = scalars_bytes[i];

        blst_p1_mult(&sig_scaled, &sig_jac, scalars_bytes[i], scalar_bits[i]);
        if (!sig_aggr_init)
        {
            memcpy(&sig_aggr_jac, &sig_scaled, sizeof(sig_aggr_jac));
            sig_aggr_init = 1;
        }
        else
        {
            blst_p1_add_or_double(&sig_aggr_jac, &sig_aggr_jac, &sig_scaled, NULL);
        }
    }
    blst_p1_to_affine(&sig_aggr_aff, &sig_aggr_jac);

    sz = blst_pairing_sizeof();
    ctx_vec = (blst_pairing *)malloc(sz);
    if (ctx_vec == NULL)
    {
        printf("[FAIL] alloc pairing ctx (mul_n g2 batch8)\n");
        return 1;
    }

    blst_pairing_init(ctx_vec, 1, dst, dst_len);
    {
        BLST_ERROR ev = pairing_chk_n_aggr_pk_in_g2_batch8_vec(
            ctx_vec,
            NULL, 0,
            &sig_aggr_aff, 1,
            NULL, NULL,
            NULL, NULL);
        if (ev != BLST_SUCCESS)
        {
            printf("[FAIL] mul_n g2 batch8 set aggr sig ev=%d\n", (int)ev);
            free(ctx_vec);
            return 1;
        }
    }
    {
        BLST_ERROR ev = pairing_chk_n_mul_n_aggr_pk_in_g2_batch8_vec(
            ctx_vec,
            pk_aff, 1,
            NULL, 0,
            scalars, scalar_bits,
            msg_ptrs, msg_lens,
            NULL, NULL);
        if (ev != BLST_SUCCESS)
        {
            printf("[FAIL] mul_n g2 batch8 aggregate ev=%d\n", (int)ev);
            free(ctx_vec);
            return 1;
        }
    }

    blst_pairing_commit(ctx_vec);
    if (!pairing_finalverify_vec(ctx_vec, NULL))
    {
        printf("[FAIL] mul_n g2 batch8 finalverify\n");
        free(ctx_vec);
        return 1;
    }

    free(ctx_vec);
    return 0;
}

static int run_pairing_muln_min_pk_g1_batch8(const unsigned char *dst, size_t dst_len,
                                             int case_id)
{
    blst_scalar sk;
    blst_p1 pk_jac;
    blst_p1_affine pk_aff[8];
    blst_p2 h, sig_jac, sig_scaled, sig_aggr_jac;
    blst_p2_affine sig_aggr_aff;
    unsigned char msgs[8][64];
    size_t msg_lens[8];
    const void *msg_ptrs[8];
    unsigned char scalars_bytes[8][32];
    const byte *scalars[8];
    size_t scalar_bits[8];
    unsigned char ikm[32];
    blst_pairing *ctx_vec;
    size_t sz;
    int i, j;
    int sig_aggr_init = 0;

    for (i = 0; i < 8; i++)
    {
        for (j = 0; j < (int)sizeof(ikm); j++)
            ikm[j] = (unsigned char)(0xc0 + case_id * 9 + i * 13 + j);
        blst_keygen(&sk, ikm, sizeof(ikm), NULL, 0);
        blst_sk_to_pk_in_g1(&pk_jac, &sk);
        blst_p1_to_affine(&pk_aff[i], &pk_jac);

        msg_lens[i] = make_pairing_msg(msgs[i], case_id, i);
        msg_ptrs[i] = msgs[i];
        map_msg_for_pairing_g2(&h, msgs[i], msg_lens[i], dst, dst_len);
        blst_sign_pk_in_g1(&sig_jac, &h, &sk);
        make_pairing_scalar(scalars_bytes[i], &scalar_bits[i], case_id, i);
        scalars[i] = scalars_bytes[i];

        blst_p2_mult(&sig_scaled, &sig_jac, scalars_bytes[i], scalar_bits[i]);
        if (!sig_aggr_init)
        {
            memcpy(&sig_aggr_jac, &sig_scaled, sizeof(sig_aggr_jac));
            sig_aggr_init = 1;
        }
        else
        {
            blst_p2_add_or_double(&sig_aggr_jac, &sig_aggr_jac, &sig_scaled, NULL);
        }
    }
    blst_p2_to_affine(&sig_aggr_aff, &sig_aggr_jac);

    sz = blst_pairing_sizeof();
    ctx_vec = (blst_pairing *)malloc(sz);
    if (ctx_vec == NULL)
    {
        printf("[FAIL] alloc pairing ctx (mul_n g1 batch8)\n");
        return 1;
    }

    blst_pairing_init(ctx_vec, 1, dst, dst_len);
    {
        BLST_ERROR ev = pairing_chk_n_aggr_pk_in_g1_batch8_vec(
            ctx_vec,
            NULL, 0,
            &sig_aggr_aff, 1,
            NULL, NULL,
            NULL, NULL);
        if (ev != BLST_SUCCESS)
        {
            printf("[FAIL] mul_n g1 batch8 set aggr sig ev=%d\n", (int)ev);
            free(ctx_vec);
            return 1;
        }
    }
    {
        BLST_ERROR ev = pairing_chk_n_mul_n_aggr_pk_in_g1_batch8_vec(
            ctx_vec,
            pk_aff, 1,
            NULL, 0,
            scalars, scalar_bits,
            msg_ptrs, msg_lens,
            NULL, NULL);
        if (ev != BLST_SUCCESS)
        {
            printf("[FAIL] mul_n g1 batch8 aggregate ev=%d\n", (int)ev);
            free(ctx_vec);
            return 1;
        }
    }

    blst_pairing_commit(ctx_vec);
    if (!pairing_finalverify_vec(ctx_vec, NULL))
    {
        printf("[FAIL] mul_n g1 batch8 finalverify\n");
        free(ctx_vec);
        return 1;
    }

    free(ctx_vec);
    return 0;
}

static int test_pairing_muln_e2e_batch8(void)
{
    static const unsigned char dst[] = "AVX8_PAIR_MULN_BATCH8_DST";

    if (run_pairing_muln_min_sig_g2_batch8(dst, sizeof(dst) - 1, 51) != 0)
        return 1;
    if (run_pairing_muln_min_pk_g1_batch8(dst, sizeof(dst) - 1, 52) != 0)
        return 1;

    return 0;
}

static int test_pairing_aggregate_error_paths_vec(void)
{
    static const unsigned char msg[] = "agg-error-path";
    static const unsigned char dst[] = "AVX8_PAIR_ERR_DST";
    blst_pairing *ctx;
    size_t sz;

    sz = blst_pairing_sizeof();
    ctx = (blst_pairing *)malloc(sz);
    if (ctx == NULL)
    {
        printf("[FAIL] alloc pairing ctx (error paths)\n");
        return 1;
    }

    blst_pairing_init(ctx, 1, dst, sizeof(dst) - 1);
    {
        blst_p2_affine inf_pk;
        BLST_ERROR e;
        memset(&inf_pk, 0, sizeof(inf_pk));
        e = pairing_chk_n_aggr_pk_in_g2_vec(
            ctx, &inf_pk, 1, NULL, 0, msg, sizeof(msg) - 1, NULL, 0);
        if (e != BLST_PK_IS_INFINITY)
        {
            printf("[FAIL] expected BLST_PK_IS_INFINITY got=%d\n", (int)e);
            free(ctx);
            return 1;
        }
    }
    free(ctx);

    ctx = (blst_pairing *)malloc(sz);
    if (ctx == NULL)
    {
        printf("[FAIL] alloc pairing ctx (error paths 2)\n");
        return 1;
    }
    blst_pairing_init(ctx, 1, dst, sizeof(dst) - 1);
    {
        BLST_ERROR e1, e2;
        e1 = pairing_chk_n_aggr_pk_in_g2_vec(
            ctx,
            (const blst_p2_affine *)&BLS12_381_G2,
            1,
            NULL,
            0,
            msg, sizeof(msg) - 1,
            NULL, 0);
        e2 = pairing_chk_n_aggr_pk_in_g1_vec(
            ctx,
            (const blst_p1_affine *)&BLS12_381_G1,
            1,
            NULL,
            0,
            msg, sizeof(msg) - 1,
            NULL, 0);
        if (e1 != BLST_SUCCESS || e2 != BLST_AGGR_TYPE_MISMATCH)
        {
            printf("[FAIL] expected type mismatch e1=%d e2=%d\n", (int)e1, (int)e2);
            free(ctx);
            return 1;
        }
    }
    free(ctx);

    ctx = (blst_pairing *)malloc(sz);
    if (ctx == NULL)
    {
        printf("[FAIL] alloc pairing ctx (error paths 3)\n");
        return 1;
    }
    blst_pairing_init(ctx, 1, dst, sizeof(dst) - 1);
    {
        blst_scalar sk;
        blst_p2 pk_jac;
        blst_p2_affine pk_aff;
        blst_p1 h, sig_jac;
        blst_p1_affine bad_sig_aff;
        unsigned char ikm[32];
        BLST_ERROR e;
        int i;

        for (i = 0; i < (int)sizeof(ikm); i++)
            ikm[i] = (unsigned char)(0x40 + i);
        blst_keygen(&sk, ikm, sizeof(ikm), NULL, 0);
        blst_sk_to_pk_in_g2(&pk_jac, &sk);
        blst_p2_to_affine(&pk_aff, &pk_jac);

        map_msg_for_pairing_g1(&h, msg, sizeof(msg) - 1, dst, sizeof(dst) - 1);
        blst_sign_pk_in_g2(&sig_jac, &h, &sk);
        blst_p1_to_affine(&bad_sig_aff, &sig_jac);
        bad_sig_aff.x.l[0] ^= 1ULL;

        e = pairing_chk_n_aggr_pk_in_g2_vec(
            ctx, &pk_aff, 1, &bad_sig_aff, 0, msg, sizeof(msg) - 1, NULL, 0);
        if (e != BLST_SUCCESS)
        {
            printf("[FAIL] bad signature aggregate returned err=%d\n", (int)e);
            free(ctx);
            return 1;
        }
        blst_pairing_commit(ctx);
        if (pairing_finalverify_vec(ctx, NULL))
        {
            printf("[FAIL] bad signature should fail finalverify\n");
            free(ctx);
            return 1;
        }
    }
    free(ctx);

    ctx = (blst_pairing *)malloc(sz);
    if (ctx == NULL)
    {
        printf("[FAIL] alloc pairing ctx (error paths 4)\n");
        return 1;
    }
    blst_pairing_init(ctx, 1, dst, sizeof(dst) - 1);
    {
        blst_scalar sk;
        blst_p1 pk_jac;
        blst_p1_affine pk_aff[8];
        unsigned char ikm[32];
        int i, j;

        for (i = 0; i < 8; i++)
        {
            for (j = 0; j < (int)sizeof(ikm); j++)
                ikm[j] = (unsigned char)(0x50 + i * 7 + j);
            blst_keygen(&sk, ikm, sizeof(ikm), NULL, 0);
            blst_sk_to_pk_in_g1(&pk_jac, &sk);
            blst_p1_to_affine(&pk_aff[i], &pk_jac);
        }

        /* Trigger the nelems==7 batch groupcheck path in Aggregate_PK_in_G1. */
        pk_aff[7].x.l[0] ^= 1ULL;
        for (i = 0; i < 8; i++)
        {
            BLST_ERROR e = pairing_chk_n_aggr_pk_in_g1_vec(
                ctx, &pk_aff[i], 1, NULL, 0, msg, sizeof(msg) - 1, NULL, 0);

            if (i < 7)
            {
                if (e != BLST_SUCCESS)
                {
                    printf("[FAIL] g1 batch prefill i=%d err=%d\n", i, (int)e);
                    free(ctx);
                    return 1;
                }
            }
            else if (e != BLST_POINT_NOT_IN_GROUP)
            {
                printf("[FAIL] expected BLST_POINT_NOT_IN_GROUP got=%d\n", (int)e);
                free(ctx);
                return 1;
            }
        }
    }
    free(ctx);

    return 0;
}

int main(void)
{
    if (test_hash_to_g2_8x() != 0)
        return 1;
    if (test_encode_to_g2_8x() != 0)
        return 1;
    if (test_hash_to_g2_8x_varlen() != 0)
        return 1;
    if (test_hash_to_g1_8x() != 0)
        return 1;
    if (test_encode_to_g1_8x() != 0)
        return 1;
    if (test_hash_to_g1_8x_varlen() != 0)
        return 1;
    if (test_uncompress_g1_batch4_v4x() != 0)
        return 1;
    if (test_uncompress_g1_batch8_v8x() != 0)
        return 1;
    if (test_uncompress_g2_batch4_v4x() != 0)
        return 1;
    if (test_uncompress_g2_batch8_v8x() != 0)
        return 1;
    if (test_pointe1_v8x_dadd() != 0)
        return 1;
    if (test_pointe1_v8x_add() != 0)
        return 1;
    if (test_pointe1_v8x_double() != 0)
        return 1;
    if (test_pointe1_v8x_mult_w5() != 0)
        return 1;
    if (test_pointe2_v8x_dadd() != 0)
        return 1;
    if (test_pointe2_v8x_add() != 0)
        return 1;
    if (test_pointe2_v8x_double() != 0)
        return 1;
    if (test_pointe2_v8x_mult_w5() != 0)
        return 1;
    if (test_groupcheck_g2_8x() != 0)
        return 1;
    if (test_groupcheck_g2_8x_negative() != 0)
        return 1;
    if (test_groupcheck_g1_8x() != 0)
        return 1;
    if (test_groupcheck_g1_8x_negative() != 0)
        return 1;
    if (test_fp12_mul_8x1() != 0)
        return 1;
    if (test_fp12_sqr_8x1() != 0)
        return 1;
    if (test_fp12_sqr_2x() != 0)
        return 1;
    if (test_mul_by_xy00z0_fp12_2x() != 0)
        return 1;
    if (test_miller_loop_2x() != 0)
        return 1;
    if (test_miller_loop_batch2xn_vec() != 0)
        return 1;
    if (test_core_verify_pk_in_g1_v2() != 0)
        return 1;
    if (test_fp6_sqr_8x1() != 0)
        return 1;
    // if (test_line_add_2x() != 0)
    //     return 1;
    // if (test_line_dbl_2x() != 0)
    //     return 1;
    if (test_miller_loop_n_4x() != 0)
        return 1;
    if (test_miller_loop_batch4xn_vec() != 0)
        return 1;
    if (test_miller_loop_4xn_4x_padded() != 0)
        return 1;
    if (test_miller_loop_n_8x() != 0)
        return 1;
    if (test_miller_loop_8xn_8x() != 0)
        return 1;
    if (test_miller_loop_8xn_8x_padded() != 0)
        return 1;
    if (test_miller_loop_mav_scheduled_vec() != 0)
        return 1;
    if (test_clear_cofactor_g2_pointe2_v8x() != 0)
        return 1;
    if (test_pointe2_v8x_dadd_a4() != 0)
        return 1;
    if (test_isogeny_map_to_e2_pointe2_v8x() != 0)
        return 1;
    if (test_map_to_isogenous_e2_pointe2_v8x() != 0)
        return 1;
    if (test_map_to_isogenous_e2_pair_pointe2_v8x() != 0)
        return 1;
    if (test_map_to_isogenous_e1_pointe1_v8x() != 0)
        return 1;
    if (test_isogeny_map_to_e1_pointe1_v8x() != 0)
        return 1;
    if (test_clear_cofactor_g1_pointe1_v8x() != 0)
        return 1;
    if (test_pairing_aggregate_e2e_vec() != 0)
        return 1;
    if (test_pairing_aggregate_e2e_batch8() != 0)
        return 1;
    if (test_pairing_muln_e2e_vec() != 0)
        return 1;
    if (test_pairing_muln_e2e_batch8() != 0)
        return 1;
    if (test_pairing_aggregate_error_paths_vec() != 0)
        return 1;

    printf("test_avx8x1: all tests passed\n");
    return 0;
}
