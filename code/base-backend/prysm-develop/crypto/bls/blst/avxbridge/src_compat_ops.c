#include "../../../../../bindings/fp12_avx.h"

/*
 * Compatibility shims for symbols referenced by aggregate_avx.c.
 * These wrappers keep linking simple while batch8 hot paths stay on AVX code.
 */

void map_to_g1_vec(blst_p1 *out, const vec384 u, const vec384 v)
{
    blst_map_to_g1(out, (const blst_fp *)u, (const blst_fp *)v);
}

void hash_to_g1_vec(blst_p1 *p, const unsigned char *msg, size_t msg_len,
                    const unsigned char *DST, size_t DST_len, const unsigned char *aug, size_t aug_len)
{
    blst_hash_to_g1(p, msg, msg_len, DST, DST_len, aug, aug_len);
}

void encode_to_g1_vec(blst_p1 *p, const unsigned char *msg, size_t msg_len,
                      const unsigned char *DST, size_t DST_len, const unsigned char *aug, size_t aug_len)
{
    blst_encode_to_g1(p, msg, msg_len, DST, DST_len, aug, aug_len);
}

void map_to_g2_vec(blst_p2 *out, const vec384x u, const vec384x v)
{
    blst_map_to_g2(out, (const blst_fp2 *)u, (const blst_fp2 *)v);
}

void hash_to_g2_vec(blst_p2 *p, const unsigned char *msg, size_t msg_len,
                    const unsigned char *DST, size_t DST_len, const unsigned char *aug, size_t aug_len)
{
    blst_hash_to_g2(p, msg, msg_len, DST, DST_len, aug, aug_len);
}

void encode_to_g2_vec(blst_p2 *p, const unsigned char *msg, size_t msg_len,
                      const unsigned char *DST, size_t DST_len, const unsigned char *aug, size_t aug_len)
{
    blst_encode_to_g2(p, msg, msg_len, DST, DST_len, aug, aug_len);
}
