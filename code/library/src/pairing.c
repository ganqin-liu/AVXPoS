#include "avxpos4_pairing.h"
#include "pairing_r52_internal.h"
#include <stdint.h>
#include <string.h>

static void final_exp_r52(blst_fp12 *out, const blst_fp12 *in)
{
    r52_fp12 source, result;
    r52_fp12_import(&source,in);
    r52_fp12_final_exp(&result,&source);
    r52_fp12_export(out,&result);
}

/* Blocks of up to 64 terms; block products stay R416 and are combined with
 * the packed v3 Fp12 multiply, exporting once (R48 combined them in-vector). */
static int miller_block(r52_fp12 *product, int *have, const blst_p2_affine *q,
                        const blst_p1_affine *p, size_t n)
{
    r52_fp12 result;
    if (r52_miller_scheduled(&result,q,p,n)) return -1;
    if (*have) r52_fp12_mul_layout(product,product,&result);
    else { *product=result;*have=1; }
    return 0;
}

int avxpos4_miller_loop_n(blst_fp12 *out, const blst_p2_affine *q,
                        const blst_p1_affine *p, size_t n)
{
    if (!out || (n && (!q || !p)) ||
        n > SIZE_MAX / sizeof(*q) || n > SIZE_MAX / sizeof(*p))
        return -1;

    r52_fp12 product;
    blst_p1_affine finite_p[64];
    blst_p2_affine finite_q[64];
    size_t used = 0;
    int have_product = 0;
    for (size_t i = 0; i < n; ++i) {
        if (blst_p1_affine_is_inf(p + i) || blst_p2_affine_is_inf(q + i))
            continue;
        memcpy(finite_p + used, p + i, sizeof(*p));
        memcpy(finite_q + used, q + i, sizeof(*q));
        ++used;
        if (used == 64) {
            if (miller_block(&product, &have_product, finite_q, finite_p, used)) return -1;
            used = 0;
        }
    }
    if (used && miller_block(&product, &have_product, finite_q, finite_p, used)) return -1;
    if (have_product) r52_fp12_export(out,&product);
    else *out = *blst_fp12_one();
    return 0;
}

/* R48 miller_loop_vec(n=1): the fused register-resident loop. */
int avxpos4_miller_loop_1(blst_fp12 *out, const blst_p2_affine *q,
                          const blst_p1_affine *p)
{
    if (!out || !q || !p) return -1;
    r52_fp12 result;
    if (r52_miller_1_fused(&result,q,p)) return -1;
    r52_fp12_export(out,&result);
    return 0;
}

/* R48 core_verify_pk_in_g1_v2 pairing check for q=[H,sig], p=[pk,G1]:
 * signature infinity -> fused n=1 loop on (H,pk); otherwise the two-way
 * unmerged lanes, GT=lane1*conj(lane0) (packed v3), final exponentiation,
 * compare with one. All in R416. */
int avxpos4_single_pairing_is_one(const blst_p2_affine q[2], const blst_p1_affine p[2])
{
    if (!q || !p || blst_p1_affine_is_inf(&p[0]) || blst_p1_affine_is_inf(&p[1])) return 0;
    if (blst_p2_affine_is_inf(&q[0])) {
        /* Degenerate hash point (not reachable from hash-to-G2 in practice):
         * keep the generic infinity-filtering product semantics. */
        blst_p1_affine pp[2]={p[0],p[1]};blst_fp_cneg(&pp[0].y,&pp[0].y,1);
        return avxpos4_pairing_product_is_one(q,pp,2);
    }
    r52_fp12 gt;
    if (blst_p2_affine_is_inf(&q[1])) {
        if (r52_miller_1_fused(&gt,&q[0],&p[0])) return 0;
    } else {
        r52_fp12 lanes[2];
        if (r52_miller_2_unmerged(lanes,q,p)) return 0;
        r52_fp12_conj(&lanes[0],&lanes[0]);
        r52_fp12_mul_layout(&gt,&lanes[1],&lanes[0]);
    }
    r52_fp12_final_exp(&gt,&gt);
    return r52_fp12_is_one(&gt);
}

int avxpos4_final_exp(blst_fp12 *out, const blst_fp12 *in)
{
    if (!out || !in) return -1;
    blst_fp12 result;
    final_exp_r52(&result, in);
    *out = result;
    return 0;
}

/* As R48 mul_fp12_vector: canonical R384 in/out around the packed v3 graph
 * D(a0j,b0j,a1j,b1j). Used for the context GT accumulation. */
int avxpos4_fp12_mul(blst_fp12 *out, const blst_fp12 *a, const blst_fp12 *b)
{
    if (!out || !a || !b) return -1;
    r52_fp12 x,y;
    r52_fp12_import(&x,a);r52_fp12_import(&y,b);
    r52_fp12_mul_layout(&x,&x,&y);
    r52_fp12_export(out,&x);
    return 0;
}

int avxpos4_fp12_finalverify(const blst_fp12 *a, const blst_fp12 *b)
{
    const blst_fp12 zero = {0};
    if (!a || !b || !memcmp(a, &zero, sizeof(zero)) ||
        !memcmp(b, &zero, sizeof(zero))) return 0;
    /* R48 PAIRING_FinalVerify_vec: conjugate(GT); GT*=ctx->GT with the packed
     * v3 multiply; final exponentiation. Here all in R416 after one import. */
    r52_fp12 native,other;
    r52_fp12_import(&native,a);r52_fp12_import(&other,b);
    r52_fp12_conj(&native,&native);
    r52_fp12_mul_layout(&native,&native,&other);
    r52_fp12_final_exp(&native,&native);
    return r52_fp12_is_one(&native);
}

int avxpos4_pairing_product_is_one(const blst_p2_affine *q,
                                const blst_p1_affine *p, size_t n)
{
    blst_fp12 product;
    if (n<=3) {
        if (n && (!q || !p)) return 0;
        blst_p1_affine pp[3];blst_p2_affine qq[3];size_t used=0;
        for (size_t i=0;i<n;++i) {
            if (blst_p1_affine_is_inf(p+i) || blst_p2_affine_is_inf(q+i)) continue;
            pp[used]=p[i];qq[used]=q[i];++used;
        }
        /* Single/FAV's two pairing terms remain R52 through final exponentiation. */
        r52_fp12 native;
        if (r52_miller_narrow(&native,qq,pp,used)) return 0;
        r52_fp12_final_exp(&native,&native);
        return r52_fp12_is_one(&native);
    }
    if (avxpos4_miller_loop_n(&product, q, p, n)) return 0;
    r52_fp12 native;r52_fp12_import(&native,&product);
    r52_fp12_final_exp(&native,&native);
    return r52_fp12_is_one(&native);
}
