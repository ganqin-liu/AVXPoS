#include "fp12_avx.h"

void vec2x2x2_to_p2(blst_p2 *r, const fp2_2x2x2w pa, const fp2_2x2x2w paz)
{
    uint64_t active[NWORDS];

    get_channel_4x2w(active, pa, 4);
    conv_active_to_u64_mont48_mpi(r->x.fp[0].l, active);
    get_channel_4x2w(active, pa, 6);
    conv_active_to_u64_mont48_mpi(r->x.fp[1].l, active);
    get_channel_4x2w(active, pa, 0);
    conv_active_to_u64_mont48_mpi(r->y.fp[0].l, active);
    get_channel_4x2w(active, pa, 2);
    conv_active_to_u64_mont48_mpi(r->y.fp[1].l, active);
    get_channel_4x2w(active, paz, 4);
    conv_active_to_u64_mont48_mpi(r->z.fp[0].l, active);
    get_channel_4x2w(active, paz, 6);
    conv_active_to_u64_mont48_mpi(r->z.fp[1].l, active);
}
void p2_to_vec2x2x2(fp2_2x2x2w r, fp2_2x2x2w rz, const blst_p2 *p)
{
    uint64_t active[NWORDS];

    conv_u64_mont48_to_active_mpi(active, p->x.fp[0].l);
    set_channel_4x2w(r, active, 4);
    conv_u64_mont48_to_active_mpi(active, p->x.fp[1].l);
    set_channel_4x2w(r, active, 6);
    conv_u64_mont48_to_active_mpi(active, p->y.fp[0].l);
    set_channel_4x2w(r, active, 0);
    conv_u64_mont48_to_active_mpi(active, p->y.fp[1].l);
    set_channel_4x2w(r, active, 2);
    conv_u64_mont48_to_active_mpi(active, p->z.fp[0].l);
    set_channel_4x2w(rz, active, 4);
    set_channel_4x2w(rz, active, 0);
    conv_u64_mont48_to_active_mpi(active, p->z.fp[1].l);
    set_channel_4x2w(rz, active, 6);
    set_channel_4x2w(rz, active, 2);
}
void fp2_to_vec2x2x2(fp2_2x2x2w *r, const blst_fp2 *t1, const blst_fp2 *t2)
{
    uint64_t active[NWORDS];

    conv_u64_mont48_to_active_mpi(active, t1->fp[0].l);
    set_channel_4x2w(r, active, 4);
    conv_u64_mont48_to_active_mpi(active, t1->fp[1].l);
    set_channel_4x2w(r, active, 6);
    conv_u64_mont48_to_active_mpi(active, t2->fp[0].l);
    set_channel_4x2w(r, active, 0);
    conv_u64_mont48_to_active_mpi(active, t2->fp[1].l);
    set_channel_4x2w(r, active, 2);
}
static int checkdblv3(fp2_4x2x1w a)
{

    __m512i t0 = _mm512_or_si512(a[0], a[1]);
    __m512i t1 = _mm512_or_si512(a[2], a[3]);
    __m512i t2 = _mm512_or_si512(a[4], a[5]);
    __m512i t3 = _mm512_or_si512(a[6], a[7]);

    __m512i m0 = _mm512_or_si512(t0, t1);
    __m512i m1 = _mm512_or_si512(t2, t3);

    __m512i accum = _mm512_or_si512(m0, m1);

    __mmask8 mask = _mm512_test_epi64_mask(accum, accum);

    return !(mask & 0x03);
}

static inline int vec_check_high4_zero(__m512i v[4])
{

    __m512i t0 = _mm512_or_si512(v[0], v[1]);
    __m512i t1 = _mm512_or_si512(v[2], v[3]);
    __m512i accum = _mm512_or_si512(t0, t1);

    __mmask8 mask = _mm512_test_epi64_mask(accum, accum);

    return (mask & 0x0F) == 0;
}
static inline int is_zero_vec4(__m512i a[4])
{

    __m512i t0 = _mm512_or_si512(a[0], a[1]);
    __m512i t1 = _mm512_or_si512(a[2], a[3]);
    __m512i accum = _mm512_or_si512(t0, t1);

    return _mm512_test_epi64_mask(accum, accum) == 0;
}

// ret = sel_a ? a : b
static inline void vec_select_4x512(__m512i ret[4],
                                    __m512i a[4],
                                    __m512i b[4],
                                    int sel_a)
{
    __mmask8 mask = -sel_a & 0xFF;
    //__mmask8 mask = sel_a ? 0xFF : 0x00;
    for (int i = 0; i < 4; i++)
    {
        ret[i] = _mm512_mask_blend_epi64(mask, b[i], a[i]);
    }
}
static inline void vec_select_8x512(__m512i ret[8],
                                    __m512i a[8],
                                    __m512i b[8],
                                    int sel_a)
{
    //__mmask8 mask = sel_a ? 0xFF : 0x00;
    __mmask8 mask = -sel_a & 0xFF;
    for (int i = 0; i < 8; i++)
    {
        ret[i] = _mm512_mask_blend_epi64(mask, b[i], a[i]);
    }
}
static void pointe2_vec_select(fp2_2x2x2w r, fp2_2x2x2w pa, fp2_2x2x2w pb,
                               fp2_2x2x2w rz, fp2_2x2x2w paz, fp2_2x2x2w pbz,
                               int sel_a)
{
    vec_select_4x512(r, pa, pb, sel_a);
    vec_select_4x512(rz, paz, pbz, sel_a);
}
// a a3i | a3 | a2i | a2 | a1i | a1 | a0i | a0
// r1 a3ih | a3il | a3h | a3l | a2ih | a2il | a2h | a2l
// r2 a1ih | a1il | a1h | a1l | a0ih | a0il | a0h | a0l
static void fp2_4x2x1_to_2x2x2(fp2_2x2x2w r1, fp2_2x2x2w r2, const fp2_4x2x1w a)
{

    fp2_2x2x2w t1, t2;
    const __m512i m0 = VSET(7, 7, 6, 6, 5, 5, 4, 4);
    const __m512i m1 = VSET(3, 3, 2, 2, 1, 1, 0, 0);
    perm_var_hl(r1, &a[0], m0);
    perm_var_hl(r2, &a[0], m1);
    perm_var_hl(t1, &a[4], m0);
    perm_var_hl(t2, &a[4], m1);
    blend_0x55_hl(r1, t1, r1);
    blend_0x55_hl(r2, t2, r2);
}

static void fp2_2x2x2_to_4x2x1(fp2_4x2x1w r, const fp2_2x2x2w a, const fp2_2x2x2w b)
{
    fp2_4x2x1w t1, t2;
    const __m512i m0 = VSET(7, 5, 3, 1, 7, 5, 3, 1);
    const __m512i m1 = VSET(6, 4, 2, 0, 6, 4, 2, 0);
    perm_var_hl(&t1[0], a, m1);
    perm_var_hl(&t1[4], a, m0);
    perm_var_hl(&t2[0], b, m1);
    perm_var_hl(&t2[4], b, m0);
    blend_0x0F(r, t1, t2);
}
// a a3i | a3 | a2i | a2 | a1i | a1 | a0i | a0
// r1 a3ih | a3il | a3h | a3l | a2ih | a2il | a2h | a2l
static void fp2_4x2x1_to_2x2x2_h(fp2_2x2x2w r1, const fp2_4x2x1w a)
{
    fp2_2x2x2w t1;
    const __m512i m0 = VSET(7, 7, 6, 6, 5, 5, 4, 4);
    perm_var_hl(r1, &a[0], m0);
    perm_var_hl(t1, &a[4], m0);
    blend_0x55_hl(r1, t1, r1);
}
// a a3i | a3 | a2i | a2 | a1i | a1 | a0i | a0
// r1 a3ih | a3il | a3h | a3l | a2ih | a2il | a2h | a2l
static void fp2_4x2x1_to_2x2x2_31(fp2_2x2x2w r1, const fp2_4x2x1w a)
{
    fp2_2x2x2w t1;
    const __m512i m0 = VSET(7, 7, 6, 6, 3, 3, 2, 2);
    perm_var_hl(r1, &a[0], m0);
    perm_var_hl(t1, &a[4], m0);
    blend_0x55_hl(r1, t1, r1);
}
// a a3i | a3 | a2i | a2 | a1i | a1 | a0i | a0
// r1 a3ih | a3il | a3h | a3l | a2ih | a2il | a2h | a2l
static void fp2_4x2x1_to_2x2x2_12(fp2_2x2x2w r1, const fp2_4x2x1w a)
{
    fp2_2x2x2w t1;
    const __m512i m0 = VSET(3, 3, 2, 2, 5, 5, 4, 4);
    perm_var_hl(r1, &a[0], m0);
    perm_var_hl(t1, &a[4], m0);
    blend_0x55_hl(r1, t1, r1);
}

static void fp2_4x2x1_to_2x2x2_0(fp2_2x2x2w r1, const fp2_4x2x1w a)
{
    fp2_2x2x2w t1;
    const __m512i m0 = VSET(1, 1, 0, 0, 1, 1, 0, 0);
    perm_var_hl(r1, a, m0);
    perm_var_hl(t1, &a[4], m0);
    blend_0x55_hl(r1, t1, r1);
}

// x |y |z | z
// 4x2x1 to 2x2x2
void pointe2_dadd_v3(pointe2_2x2x2w *r, const pointe2_2x2x2w *p1, const pointe2_2x2x2w *p2)
{

    fp2_4x2x1w pa, pb;
    fp2_2x2x2_to_4x2x1(pa, p1->xy, p1->zz);
    fp2_2x2x2_to_4x2x1(pb, p2->xy, p2->zz);

    int p1inf, p2inf, doa;
    fp2_4x2x1w t1, t2, t3, t4, t5, t6, t7, addh, dblh, addr, dblr;
    fp2_2x2x2w zt;
    const __m512i m0 = VSET(3, 2, 5, 4, 7, 6, 3, 2);
    const __m512i m1 = VSET(5, 4, 3, 2, 7, 6, 7, 6);
    const __m512i m2 = VSET(7, 6, 5, 4, 5, 4, 7, 6);
    const __m512i m3 = VSET(1, 0, 5, 4, 5, 4, 3, 2);
    const __m512i m4 = VSET(0, 1, 7, 6, 4, 5, 6, 7);
    const __m512i m5 = VSET(3, 2, 3, 2, 3, 2, 3, 2);
    const __m512i m6 = VSET(3, 2, 1, 0, 7, 6, 5, 4);
    const __m512i m7 = VSET(3, 2, 3, 2, 7, 6, 3, 2);
    p1inf = is_zero_vec4(p1->zz);
    p2inf = is_zero_vec4(p2->zz);

    perm_var(t1, pa, m0);         // z1 | y1 | x1 | z1
    perm_var(t2, pb, m7);         // z2 | z2 | x2 | z2
    blend_0x33(t3, t1, t2);       // z1 | z2 | x1 | z2
    blend_0x30(dblh, t1, t2);     // z1 | z2 | x1 | z1
    mul_fp2_4x2x1w(t4, t3, dblh); // 1. t1=z1^2 | s1=z2^2 | w1=x1^2 | z3=z1*z2

    perm_var(t1, pb, m1);       // y2 | .. | .. | x2
    blend_0x03(t3, dblh, t1);   // z1 | z2 | x1 | x2
    perm_var(t2, t4, m2);       // .. | .. | s1 | t1
    blend_0x0F(t2, pa, t2);     // .. | y1 | s1 | t1
    blend_0xC0(t2, t2, t1);     // y2 | y1 | s1 | t1
    mul_fp2_4x2x1w(t2, t2, t3); // 2. ar=y2*z1 | t2=y1*z2 | w2=x1*z2^2 | ah=x2*z1^2

    blend_0x0F(t1, pb, t4);      // .. | y1 | w1 | ..
    perm_var(t1, t1, m1);        // y1 | w1 | .. | ..
    perm_1032(t6, t2);           // t2 | ar | ah | w2
    blend_0x0F(t5, t1, t6);      // y1 | w1 | ah | w2
    blend_0x0F(t1, t1, t2);      // y1 | w1 | w2 | ah
    aaas_fp2_4x2x1w(t1, t1, t5); // 3. dh=2y1 | dr=2x1^2 | asx=ah+w2 | ah=ah-w2

    doa = checkdblv3(t1);
    blend_0x0F(dblh, t1, dblh);              // dh | .. | x1 | z1
    blend_0x33(addh, t2, t4);                // .. | .. | w2 | z3
    perm_var(t7, t1, m3);                    // ah | .. | dr | asx
    blend_0x0F(addh, t7, addh);              // ah | .. | w2 | z3
    vec_select_8x512(addh, dblh, addh, doa); // H | .. | x3 | z3

    perm_var(t5, addh, m1);       // .. | x3 | H | H
    blend_0x0F(dblh, t4, t5);     // t1 | s1 | H | H
    blend_0x33(t6, dblh, addh);   // .. | .. | H | z3
    blend_0x0F(t6, t2, t6);       // ar | t2 | H | z3
    mul_fp2_4x2x1w(t6, t6, dblh); // 4. ar=ar*t1=y2*z1^3 | t3=t2*s1=y1*z2^3 | hh=H*H | z3=z3*H
    fp2_4x2x1_to_2x2x2_0(zt, t6);

    perm_var(t3, t6, m4);              // .. | ar | .. | ..
    blend_0x33(addr, pa, t3);          // x1 | ar | .. | ..
    blend_0x0F(addr, addr, t4);        // x1 | ar | w1 | ..
    blend_0x33(dblr, pa, t6);          // x1 | t3 | .. | ..
    blend_0x0F(dblr, dblr, t7);        // x1 | t3 | dr | ..
    asaa_fp2_4x2x1w(dblr, addr, dblr); // 5. dsx=2x1 | ar=ar-t3 | dr=dr+w1=3x1^2 | ..

    perm_var(t4, dblr, m2);                  // .. | .. | ar | dsx
    blend_0x33(dblr, dblr, t4);              // .. | .. | dr | dsx
    blend_0x0F(dblr, pa, dblr);              // .. | y1 | dr | dsx
    blend_0xC0(dblr, dblr, t1);              // dh | y1 | dr | dsx
    blend_0x30(addr, t7, t6);                // ah | t3 | .. | asx
    blend_0x0C(addr, addr, t4);              // ah | t3 | ar | asx
    vec_select_8x512(addr, dblr, addr, doa); // h` | s | r | sx

    perm_var(t4, t6, m5);         // hh | hh | .. | hh
    blend_0x0C(t4, t4, addr);     // hh | hh | r | hh
    blend_0x30(dblh, addr, t5);   // h` | x3 | r | sx
    mul_fp2_4x2x1w(t4, t4, dblh); // 6. R=h`*hh | y3=x3*hh | x3=r*r | h=hh*sx

    perm_var(t1, addr, m0);         // r | s | .. | ..
    fp2_4x2x1_to_2x2x2(t2, t3, t4); // t2 R | y3 .. t3 | x3 | h
    fp2_4x2x1_to_2x2x2_h(t4, t1);   // r | s

    perm_var_hl(t1, t3, m6);    // h | x3
    sub_fp2_2x2x2w(t1, t3, t1); // 7. x3=x3-h | ..

    perm_var_hl(t5, t2, m6);     // y3 | R
    sblr_fp2_2x2x2w(t6, t5, t1); // 8. y3= y3-x3 | ..

    blend_0x0F_hl(t6, t6, t5);  // y3 | R
    mul_fp2_2x2x2w(t4, t4, t6); // 9. y3=y3*r | R=R*s

    perm_var_hl(t6, t4, m6);    // R | y3
    sub_fp2_2x2x2w(t4, t6, t4); // 10. .. | y3=y3-R

    blend_0x0F_hl(t1, t1, t4);

    pointe2_vec_select(t1, p1->xy, t1, zt, p1->zz, zt, p2inf);
    pointe2_vec_select(r->xy, p2->xy, t1, r->zz, p2->zz, zt, p1inf);
}
// x |y    z | z
// pure 2x2
void pointe2_dadd_v2(pointe2_2x2x2w *r, const pointe2_2x2x2w *pa, const pointe2_2x2x2w *pb)
{
    fp2_2x2x2w t1, t2, t3, t4, s1, u1, dblsxh, dblr, addsxh, addr, rt;
    int p1inf, p2inf, doa;
    const __m512i m0 = VSET(3, 2, 1, 0, 7, 6, 5, 4);
    const __m512i m1 = VSET(7, 6, 5, 4, 7, 6, 5, 4);
    const __m512i m2 = VSET(3, 2, 1, 0, 3, 2, 1, 0);
    p1inf = is_zero_vec4(pa->zz);
    p2inf = is_zero_vec4(pb->zz);

    add_fp2_2x2x2w(dblsxh, pa->xy, pa->xy); // 1. sx | h
    blend_0x0F_hl(t1, pa->xy, pa->zz);      // x1 | z1
    blend_0x0F_hl(t2, pa->xy, pb->zz);      // x1 | z2

    mul_fp2_2x2x2w(rt, t1, t2); // 2. x1^2 | z1*z2

    add_fp2_2x2x2w(dblr, rt, rt); // 3. r=2*x1^2 | ..

    blend_0x0F_hl(t3, pa->zz, pb->zz); // p1z | p2z
    sqr_fp2_2x2x2w(t3, t3);            // 4. z1^2 | z2^2

    perm_var_hl(t2, pb->xy, m0);       // y2 | x2
    blend_0x0F_hl(t1, t2, pb->zz);     // y2 | z2
    blend_0x0F_hl(t4, pa->zz, pa->xy); // z1 | y1
    mul_fp2_2x2x2w(s1, t1, t4);        // 5. z1y2  |  y1z2

    mul_fp2_2x2x2w(s1, s1, t3); // 6. s2=z1^3*y2  | s1=y1*z2^3

    perm_var_hl(t2, pa->xy, m0);   // y1 |x1
    blend_0x0F_hl(u1, pb->xy, t2); // x2 | x1
    mul_fp2_2x2x2w(t1, u1, t3);    // 7. u2=X2*Z1^2  | u1=X1*Z2^2

    perm_var_hl(u1, t1, m0);       // u1 | u2
    as_fp2_2x2x2w(addsxh, u1, t1); // 8.sx | h sx=u2+u1 h=u2-u1

    perm_var_hl(t1, s1, m0);     // s1 | s2
    blend_0x0F_hl(t2, rt, t1);   // x1^2 | s2
    blend_0x0F_hl(t1, dblr, s1); // 2*x1^2 | s1
    as_fp2_2x2x2w(addr, t2, t1); // 9.r = 3*x1^2 | r =s2-s1

    perm_var_hl(dblr, addr, m0); // .. | 3*x1^2

    // if u2-u1=0 dbl else add
    doa = vec_check_high4_zero(addsxh);
    pointe2_vec_select(addsxh, dblsxh, addsxh, addr, dblr, addr, doa);
    vec_select_4x512(rt, pa->zz, rt, doa);
    vec_select_4x512(s1, pa->xy, s1, doa);
    vec_select_4x512(u1, pa->xy, u1, doa);

    perm_var_hl(t1, addsxh, m0); // h | sx
    blend_0x0F_hl(t1, t1, addr); // h | r
    sqr_fp2_2x2x2w(t1, t1);      // 10. h^2 | r^2

    perm_var_hl(t2, t1, m1);        // h^2 | h^2
    mul_fp2_2x2x2w(t2, addsxh, t2); // 11. h^2*sx | h^3

    blend_0x0F_hl(rt, u1, rt);     // u1 | z1z2
    blend_0x0F_hl(t3, t1, addsxh); // h^2 | h
    mul_fp2_2x2x2w(rt, rt, t3);    // 12. h^2*u1 | z3=h*z1z2

    perm_var_hl(t1, t1, m0);    // r^2 | r^2
    sub_fp2_2x2x2w(t1, t1, t2); // 13. x3=r^2-h^2*sx |..

    sblr_fp2_2x2x2w(t3, rt, t1); // 14. h^2*u1-x3 |..

    blend_0x0F_hl(s1, t3, s1);  // h^2*u1-x3 | s1
    perm_var_hl(t4, addr, m0);  // r |  ..
    blend_0x0F_hl(t2, t4, t2);  // r |  h^3
    mul_fp2_2x2x2w(t3, s1, t2); // 15. r*(h^2*u1-x3) | h^3*s1

    perm_var_hl(t2, t3, m0);    // h^3*s1 | r*(h^2*u1-x3)
    sub_fp2_2x2x2w(t2, t2, t3); // 16. .. | y3=r*(h^2*u1-x3)-h^3*s1
    blend_0x0F_hl(t1, t1, t2);  // x3 | y3
    perm_var_hl(rt, rt, m2);    // z3 | z3

    pointe2_vec_select(t1, pa->xy, t1, rt, pa->zz, rt, p2inf);
    pointe2_vec_select(r->xy, pb->xy, t1, r->zz, pb->zz, rt, p1inf);
}

// x | y    z |  z   dbl-2009-l pure 2x2
void pointe2_double_v1(pointe2_2x2x2w *r, const pointe2_2x2x2w *pa)
{
    fp2_2x2x2w t1, t2, t3, t4, t5, t6, c;
    const __m512i m0 = VSET(3, 2, 1, 0, 7, 6, 5, 4);
    const __m512i m1 = VSET(7, 6, 5, 4, 7, 6, 5, 4);
    const __m512i m2 = VSET(3, 2, 1, 0, 3, 2, 1, 0);

    sqr_fp2_2x2x2w(t1, pa->xy); // 1.a=x^2 |  b=y^2

    perm_var_hl(t2, t1, m0);       // b | a
    blend_0x0F_hl(t3, pa->xy, t2); // x1 | a
    add_fp2_2x2x2w(t4, t2, t3);    // 2. x1+b | 2a

    blend_0x0F_hl(t5, t4, t1); // x1+b | b
    sqr_fp2_2x2x2w(c, t5);     // 3. (x1+b)^2 | c=b^2

    blend_0x0F_hl(t2, c, t4);  // (x1+b)^2 | 2a
    perm_var_hl(t1, t1, m1);   // a | a
    sa_fp2_2x2x2w(t3, t2, t1); // 4. (x1+b)^2-a | e=3a

    perm_var_hl(c, c, m2);    // c | c
    blend_0x0F_hl(t6, t3, c); //(x1+b)^2-a | c
    sa_fp2_2x2x2w(c, t6, c);  // 5.(x1+b)^2-a-c | 2c

    add_fp2_2x2x2w(c, c, c); // 6.d=2*((x1+b)^2-a-c) | 4c

    sqr_fp2_2x2x2w(t2, t3); // 7. .. | f=e^2

    perm_var_hl(t4, t2, m0);  // f | ..
    blend_0x0F_hl(t4, t4, c); // f | 4c
    sa_fp2_2x2x2w(t4, t4, c); // 8.f-d | 8c

    blend_0x0F_hl(t1, t4, pa->zz); // f-d | z1
    blend_0x0F_hl(c, c, pa->zz);   // d | z1
    sa_fp2_2x2x2w(t2, t1, c);      // 9.x3=f-2d | 2*z1

    sblr_fp2_2x2x2w(t5, c, t2); // 10.d-x3 | ..

    perm_var_hl(t3, t3, m0);       //  e | ..
    blend_0x0F_hl(t5, t5, t2);     // d-x3 | 2*z1
    blend_0x0F_hl(t3, t3, pa->xy); // e | y1
    mul_fp2_2x2x2w(r->zz, t3, t5); // 11. e*(d-x3) | z3=2*z1*y1

    perm_var_hl(t1, r->zz, m0); // .. | e*(d-x3)
    sub_fp2_2x2x2w(t3, t1, t4); // 12. .. | y3=e*(d-x3)-8c

    blend_0x0F_hl(r->xy, t2, t3);  // x3 | y3
    perm_var_hl(r->zz, r->zz, m2); // z3 | z3
}

// x | y    z |  z    dbl-2009-alnr pure 2x2
void pointe2_double_v2(pointe2_2x2x2w *r, const pointe2_2x2x2w *pa)
{
    fp2_2x2x2w t1, t2, t3, t4, t5, t6;
    const __m512i m0 = VSET(3, 2, 1, 0, 7, 6, 5, 4);

    sqr_fp2_2x2x2w(t1, pa->xy); // a=x^2 |  b=y^2    1s

    add_fp2_2x2x2w(t2, t1, t1); // 2a | ..       1a

    blend_0x0F_hl(t3, t2, pa->xy); // 2a | y
    blend_0x0F_hl(t4, t1, pa->zz); // a | z
    add_fp2_2x2x2w(t5, t3, t4);    // e=3a | y+z    2a

    blend_0x0F_hl(t2, t5, t1); // e | b
    sqr_fp2_2x2x2w(t2, t2);    // f=e^2 | c=b^2    2s

    perm_var_hl(t3, t1, m0);       // b | a
    blend_0x0F_hl(t4, pa->xy, t2); // x | c
    add_fp2_2x2x2w(t4, t3, t4);    // x+b | a+c     3a

    blend_0x0F_hl(t6, t4, t5); // x+b | y+z
    sqr_fp2_2x2x2w(t6, t6);    //(x+b)^2 | (y+z)^2   3s

    perm_var_hl(t4, t4, m0);    // a+c | x+b
    blend_0x0F_hl(t4, t4, t1);  // a+c | b
    sub_fp2_2x2x2w(t6, t6, t4); //(x+b)^2-a-c | (y+z)^2-b  4a

    blend_0x0F_hl(t3, t6, t2);  // (x+b)^2-a-c | c
    add_fp2_2x2x2w(t3, t3, t3); // d=2((x+b)^2-a-c) | 2c   5a

    add_fp2_2x2x2w(t1, t3, t3); // 2d | 4c                  6a

    blend_0x0F_hl(t2, t2, t1);    // f | 4c
    sa_fp2_2x2x2w(r->xy, t2, t1); // x3=f-2d | 8c              7a

    sblr_fp2_2x2x2w(t4, t3, r->xy); // d-x3 | ..                8a

    blend_0x0F_hl(t4, t4, pa->zz); // d-x3 | z
    blend_0x0F_hl(t5, t5, pa->zz); // e  | z
    mul_fp2_2x2x2w(t4, t4, t5);    // e*(d-x3) | z^2           1m

    blend_0x0F_hl(t6, t4, t6);  // e*(d-x3) | (y+z)^2-b
    perm_var_hl(t1, r->xy, m0); // 8c | ..
    blend_0x0F_hl(t1, t1, t4);  // 8c | z^2
    sub_fp2_2x2x2w(t2, t6, t1); // y3=e*(d-x3)-8c | z3=(y+z)^2-b-z^2   9a

    perm_var_hl(t1, t2, m0);         // z3 | y3
    blend_0x0F_hl(r->xy, r->xy, t1); // x3 | y3
    blend_0x0F_hl(r->zz, t1, t2);    // z3 | z3
}

// 4x2x1 to 2x2x2 dbl-2009-alnr
void pointe2_double_v3(pointe2_2x2x2w *r, const pointe2_2x2x2w *pa)
{
    fp2_2x2x2w t1, t2, t3, t4, sw;
    fp2_4x2x1w t5, t6, t7;
    const __m512i m0 = VSET(3, 2, 7, 6, 5, 4, 5, 4);
    const __m512i m1 = VSET(3, 2, 1, 0, 7, 6, 5, 4);
    const __m512i m2 = VSET(3, 2, 1, 0, 3, 2, 1, 0);

    add_fp2_2x2x2w(t1, pa->xy, pa->zz); // 1. .. | z3=y1+z1

    blend_0x0F_hl(t1, pa->zz, t1);      // z1 | z3
    fp2_2x2x2_to_4x2x1(t5, pa->xy, t1); // x1 | y1 | z1 | z3
    sqr_fp2_4x2x1w(t7, t5);             // 2. t1=x1^2 | s1=y1^2 | zz=z1^2 | z3=(y1+z1)^2

    perm_var(t6, t7, m0);        // .. | t1 | s1 | s1
    blend_0xC0(t6, t6, t5);      // x1 | t1 | s1 | s1
    blend_0x03(t5, t6, t7);      // x1 | t1 | s1 | z3
    aaas_fp2_4x2x1w(t5, t5, t6); // 3. t2=2x1 | s2=2x1^2 | w2=2y1^2 | z3=z3-s1

    fp2_4x2x1_to_2x2x2(t1, t2, t5);  // t2 | s2     w2 | z3
    fp2_4x2x1_to_2x2x2_31(t3, t7);   // t1 | zz
    perm_var_hl(t4, t1, m1);         // s2 | t2
    blend_0x0F_hl(r->zz, t4, t2);    // s2 | z3
    as_fp2_2x2x2w(r->zz, r->zz, t3); // 4. s2=s2+t1 | z3=z3-zz

    blend_0x0F_hl(t1, r->zz, t4); // s2 | t2
    perm_var_hl(t2, t2, m1);      // .. | w2
    blend_0x0F_hl(sw, t1, t2);    // s2 | w2
    mul_fp2_2x2x2w(t1, t1, sw);   // 5. t3=s2*s2 | s3=t2*w2

    add_fp2_2x2x2w(t2, t1, t1); // 6. .. | s4=2s3

    perm_var_hl(t3, t2, m1);       // s4 | ..
    sub_fp2_2x2x2w(r->xy, t1, t3); // 7. x3=t3-s4 | ..

    perm_var_hl(t4, t1, m1);        // s3 | ..
    sblr_fp2_2x2x2w(t4, t4, r->xy); // 8.t4=s3-x3 | ..

    blend_0x0F_hl(t4, t4, sw);  // t4 | w2
    mul_fp2_2x2x2w(sw, sw, t4); // 9. y3=s2*t4 | s4=w2*w2

    add_fp2_2x2x2w(t1, sw, sw); // 10. .. | s4=2s4

    perm_var_hl(sw, sw, m1);    // .. | y3
    sub_fp2_2x2x2w(t1, sw, t1); // 11.  .. | y3=y3-s4

    blend_0x0F_hl(r->xy, r->xy, t1);
    perm_var_hl(r->zz, r->zz, m2);
}
// pure 2x2x2  add-2007-bl
void pointe2_add_v1(pointe2_2x2x2w *r, const pointe2_2x2x2w *pa, const pointe2_2x2x2w *pb)
{
    fp2_2x2x2w t1, t2, t3, t4, s1, u1, z1z2, z2z1, jv, h, rr;
    int p1inf, p2inf;
    p1inf = is_zero_vec4(pa->zz);
    p2inf = is_zero_vec4(pb->zz);
    const __m512i m0 = VSET(3, 2, 1, 0, 7, 6, 5, 4);
    const __m512i m1 = VSET(7, 6, 5, 4, 7, 6, 5, 4);

    blend_0x0F_hl(t4, pa->zz, pb->zz); // z1 | z2
    sqr_fp2_2x2x2w(z1z2, t4);          // 1.z1^2 | z2^2

    mul_fp2_2x2x2w(t4, z1z2, t4); // 2.z1^3 | z2^3

    perm_var_hl(t3, pb->xy, m0);   // y2 | x2
    blend_0x0F_hl(t2, t3, pa->xy); // y2 | y1
    mul_fp2_2x2x2w(jv, t2, t4);    // 3.s2=y2*z1^3 | s1=y1*z2^3

    perm_var_hl(z2z1, z1z2, m0);   // z2^2 | z1^2
    blend_0x0F_hl(t1, pa->xy, t3); // x1 | x2
    mul_fp2_2x2x2w(u1, z2z1, t1);  // 4.u1=x1*z2^2 | u2=x2*z1^2

    perm_var_hl(s1, jv, m0);   // s1 | s2
    perm_var_hl(t2, u1, m0);   // u2 | u1
    blend_0x0F_hl(t3, t2, s1); // u2 | s2
    blend_0x0F_hl(t4, u1, jv); // u1 | s1
    sub_fp2_2x2x2w(h, t3, t4); // 5.h=u2-u1 | s2-s1

    add_fp2_2x2x2w(rr, h, h); // 6.2h | r=2*(s2-s1)

    sqr_fp2_2x2x2w(t4, rr); // 7. i=(2h)^2 | r^2

    perm_var_hl(t3, t4, m1);    // i | i
    blend_0x0F_hl(t2, h, t2);   // h | u1
    mul_fp2_2x2x2w(jv, t3, t2); // 8.j=h*i | v=u1*i

    perm_var_hl(t3, t4, m0);       // r^2 | i
    blend_0x0F_hl(t3, t3, pa->zz); // r^2 | z1
    blend_0x0F_hl(t2, jv, pb->zz); // j | z2
    sa_fp2_2x2x2w(t4, t3, t2);     // 9. r^2-j | z1+z2

    blend_0x0F_hl(t1, t2, t4);  // j | z1+z2
    blend_0x0F_hl(s1, s1, t4);  // s1 | z1+z2
    mul_fp2_2x2x2w(t3, s1, t1); // 10. s1*j | (z1+z2)^2

    blend_0x0F_hl(t4, t4, t3);   // r^2-j |(z1+z2)^2
    perm_var_hl(t1, jv, m0);     // v | j
    blend_0x0F_hl(t1, t1, z2z1); // v | z1^2
    sub_fp2_2x2x2w(s1, t4, t1);  // 11. r^2-j-v | (z1+z2)^2-z1^2

    blend_0x0F_hl(t1, t1, z1z2); // v | z2^2
    sub_fp2_2x2x2w(s1, s1, t1);  // 12. x3=r^2-j-2v | (z1+z2)^2-z1^2-z2^2

    sblr_fp2_2x2x2w(t1, t1, s1); // 13.v-x3 | ..

    blend_0x0F_hl(t1, t1, s1);  // v-x3 | (z1+z2)^2-z1^2-z2^2
    perm_var_hl(t1, t1, m0);    // (z1+z2)^2-z1^2-z2^2 | v-x3
    blend_0x0F_hl(t2, h, rr);   // h | r
    mul_fp2_2x2x2w(t1, t1, t2); // 14.z3=((z1+z2)^2-z1^2-z2^2)*h | r*(v-x3)

    perm_var_hl(t3, t3, m0); // .. | s1*j
    sub_fp2_2x2x2w(t2, t1, t3);
    sub_fp2_2x2x2w(t2, t2, t3); // 16. .. | y3=r*(v-x3)-2*s1*j

    blend_0x0F_hl(s1, s1, t2); // x3 | y3
    perm_var_hl(t1, t1, m1);   // z3 | z3
    pointe2_vec_select(s1, pa->xy, s1, t1, pa->zz, t1, p2inf);
    pointe2_vec_select(r->xy, pb->xy, s1, r->zz, pb->zz, t1, p1inf);
}

// 4x2x1 to 2x2x2 add-2007-bl
void pointe2_add_v2(pointe2_2x2x2w *r, const pointe2_2x2x2w *p1, const pointe2_2x2x2w *p2)
{
    fp2_4x2x1w pa, pb;
    fp2_2x2x2_to_4x2x1(pa, p1->xy, p1->zz);
    fp2_2x2x2_to_4x2x1(pb, p2->xy, p2->zz);

    int p1inf, p2inf;
    fp2_4x2x1w t1, t2, t3, t4, t5;
    fp2_2x2x2w t6, t7, t8, t9, t10, t11, t12, t13;
    const __m512i m0 = VSET(3, 2, 1, 0, 7, 6, 5, 4);
    const __m512i m1 = VSET(7, 6, 5, 4, 7, 6, 5, 4);
    const __m512i m2 = VSET(3, 2, 7, 6, 5, 4, 1, 0);
    const __m512i m3 = VSET(7, 6, 3, 2, 3, 2, 5, 4);
    const __m512i m4 = VSET(3, 2, 7, 6, 5, 4, 7, 6);
    const __m512i m5 = VSET(5, 4, 5, 4, 1, 0, 3, 2);
    p1inf = is_zero_vec4(p1->zz);
    p2inf = is_zero_vec4(p2->zz);

    perm_var(t1, pa, m2);       // z1 | x1 | y1 | z1
    perm_var(t2, pb, m3);       // x2 | z2 | z2 | y2
    blend_0xC0(t3, t2, t1);     // z1 | z2 | z2 | y2
    blend_0x30(t4, t1, t2);     // z1 | z2 | y1 | z1
    mul_fp2_4x2x1w(t3, t3, t4); // 1. zz1=z1^2 | zz2=z2^2 | u1=y1*z2 | v1=y2*z1

    perm_var(t5, t3, m4);          //.. | zz1 | zz2 | zz1
    blend_0x30(t4, t5, t1);        // .. | x1 | zz2 | zz1
    blend_0xC0(t4, t4, t2);        // x2 | x1 | zz2 | zz1
    mul_fp2_4x2x1w(t4, t4, t3);    // 2. v2=x2*zz1 | u2=x1*zz2 | t1=u1*zz2 | s1=v1*zz1
    fp2_4x2x1_to_2x2x2_12(t6, t4); // t1 | u2

    perm_var(t1, t4, m5);        // u2 | .. | .. | t1
    blend_0xC0(t1, t1, pa);      // u2 | .. | z1 | t1
    blend_0x30(t1, t1, t5);      // u2 | zz1 | z1 | t1
    blend_0xC0(t4, t4, pb);      // v2 | .. | z2 | s1
    blend_0x30(t4, t4, t3);      // v2 | zz2 | z2 | s1
    saas_fp2_4x2x1w(t4, t4, t1); // 3. s2=v2-u2 | v3=zz1+zz2 | u3=z1+z2 | t2=s1-t1

    fp2_4x2x1_to_2x2x2(t7, t8, t4); // s2 | v3  ...   u3 | t2
    blend_0x0F_hl(t9, t7, t8);      // s2 | t2
    add_fp2_2x2x2w(t9, t9, t9);     // 4. s3=2s2 | t3=2t2

    sqr_fp2_2x2x2w(t10, t9); // 5. s4=s3^2 | t4=t3^2

    perm_var_hl(t8, t8, m0);     // t2 | u3
    blend_0x0F_hl(t8, t7, t8);   // s2 | u3
    blend_0x0F_hl(t11, t10, t8); // s4 | u3
    mul_fp2_2x2x2w(t8, t11, t8); // 6. t5=s4*s2 | z3=u3^2

    perm_var_hl(t11, t10, m0);     // t4 | s4
    blend_0x0F_hl(t12, t11, t8);   // t4 | z3
    blend_0x0F_hl(t13, t8, t7);    // t5 | v3
    sub_fp2_2x2x2w(t13, t12, t13); // 7. x3=t4-t5 | z3=z3-v3

    blend_0x0F_hl(t11, t8, t11); // t5 | s4
    mul_fp2_2x2x2w(t6, t11, t6); // 8. t6=t1*t5 | y3=u2*s4

    perm_var_hl(t10, t6, m0);      // y3 | t6
    sub_fp2_2x2x2w(t12, t13, t10); // 9. x3=x3-y3 | ..

    sub_fp2_2x2x2w(t12, t12, t10); // 10. x3=x3-y3 | ..

    blend_0x0F_hl(t12, t12, t10); // x3 | t6
    sa_fp2_2x2x2w(t10, t10, t12); // 11. y3=y3-x3 | s5=2t6

    blend_0x0F_hl(t9, t7, t9);    // s2 | t3
    perm_var_hl(t9, t9, m0);      // t3 | s2
    blend_0x0F_hl(t13, t10, t13); // y3 | z3
    mul_fp2_2x2x2w(t9, t13, t9);  // 12. y3=y3*t3 | z3=z3*s2

    perm_var_hl(t7, t9, m0);     // z3 | y3
    blend_0x0F_hl(t11, t7, t9);  // z3 | z3
    sub_fp2_2x2x2w(t7, t7, t10); // 13. .. | y3=y3-s5

    blend_0x0F_hl(t7, t12, t7); // x3 | y3
    pointe2_vec_select(t7, p1->xy, t7, t11, p1->zz, t11, p2inf);
    pointe2_vec_select(r->xy, p2->xy, t7, r->zz, p2->zz, t11, p1inf);
}

// 4x2x1 to 2x2x2 add-1986-cc
void pointe2_add_v3(pointe2_2x2x2w *r, const pointe2_2x2x2w *p1, const pointe2_2x2x2w *p2)
{

    fp2_4x2x1w pa, pb;
    fp2_2x2x2_to_4x2x1(pa, p1->xy, p1->zz);
    fp2_2x2x2_to_4x2x1(pb, p2->xy, p2->zz);
    // print_4x2x1w(pa,2);

    int p1inf, p2inf;
    fp2_4x2x1w t1, t2, t3, t4, t5, t6, t7;
    fp2_2x2x2w t8, t9, t10, t11, t12;
    const __m512i m0 = VSET(3, 2, 1, 0, 7, 6, 5, 4);
    const __m512i m1 = VSET(7, 6, 5, 4, 7, 6, 5, 4);
    const __m512i m2 = VSET(3, 2, 7, 6, 5, 4, 1, 0);
    const __m512i m3 = VSET(7, 6, 3, 2, 3, 2, 5, 4);
    const __m512i m4 = VSET(3, 2, 7, 6, 5, 4, 7, 6);
    const __m512i m5 = VSET(5, 4, 7, 6, 5, 4, 3, 2);
    const __m512i m6 = VSET(5, 4, 7, 6, 7, 6, 5, 4);
    const __m512i m7 = VSET(7, 6, 7, 6, 7, 6, 7, 6);
    p1inf = is_zero_vec4(p1->zz);
    p2inf = is_zero_vec4(p2->zz);

    perm_var(t1, pa, m2);       // z1 | x1 | y1 | z1
    perm_var(t2, pb, m3);       // x2 | z2 | z2 | y2
    blend_0xC0(t3, t2, t1);     // z1 | z2 | z2 | y2
    blend_0x30(t4, t1, t2);     // z1 | z2 | y1 | z1
    mul_fp2_4x2x1w(t3, t3, t4); // 1. zz1=z1^2 | zz2=z2^2 | u1=y1*z2 | v1=y2*z1

    perm_var(t5, t3, m4);       //.. | zz1 | zz2 | zz1
    blend_0x30(t4, t5, t1);     // .. | x1 | zz2 | zz1
    blend_0xC0(t4, t4, t2);     // x2 | x1 | zz2 | zz1
    mul_fp2_4x2x1w(t4, t4, t3); // 2. s1=x2*zz1 | t1=x1*zz2 | u2=u1*zz2 | v2=v1*zz1

    perm_var(t6, t4, m5);         // t1 | s1 | t1 | u2
    saas_fp2_4x2x1w(t5, t4, t6);  // 3. t2=s1-t1 | u3=s1+t1 | .. | s2=v2-u2
    fp2_4x2x1_to_2x2x2_0(t8, t5); // s2 | s2

    perm_var(t1, t5, m6);         // .. | t2 | t2 | u3
    blend_0x30(t2, t5, t1);       // t2 | t2 | .. | s2
    blend_0x0C(t2, t2, pa);       // t2 | t2 | z1 | s2
    perm_var(t4, t4, m3);         // .. | u2 | .. | ..
    blend_0x30(t4, t2, t4);       // t2 | u2 | .. | s2
    blend_0x0C(t4, t4, pb);       // t2 | u2 | z2 | s2
    mul_fp2_4x2x1w(t4, t4, t2);   // 5. t3=t2^2 | u4=u2*t2 | z3=z1*z2 | s3=s2*s2
    fp2_4x2x1_to_2x2x2_0(t9, t4); // s3 | s3

    perm_var(t2, t4, m7);       // t3 | t3 | .. | t3
    blend_0x0C(t2, t2, t1);     // t3 | t3 | t2 | t3
    blend_0xC0(t6, t4, t6);     // t1 | u4 | z3 | ..
    blend_0x03(t6, t6, t1);     // t1 | u4 | z3 | u3
    mul_fp2_4x2x1w(t6, t6, t2); // 6. u5=t1*t3 | s4=u4*t3 | z3=z3*t2 | x3=u3*t3

    fp2_4x2x1_to_2x2x2(t10, t11, t6); // u5 | s4   ...   z3 | x3
    sub_fp2_2x2x2w(t9, t9, t11);      // 7. .. | x3=s3-x3

    perm_var_hl(t9, t9, m0);      // x3 | ..
    sub_fp2_2x2x2w(t12, t10, t9); // 8. y3=u5-x3 | ..

    mul_fp2_1x4x2w(t12, t8, t12); // 9. y3=y3*s2 | ..

    perm_var_hl(t12, t12, m0);     // .. | y3
    sub_fp2_2x2x2w(t12, t12, t10); // 10. .. | y3=y3-s4

    blend_0x0F_hl(t12, t9, t12); // x3 | y3
    perm_var_hl(t11, t11, m1);   // z3 | z3
    pointe2_vec_select(t12, p1->xy, t12, t11, p1->zz, t11, p2inf);
    pointe2_vec_select(r->xy, p2->xy, t12, r->zz, p2->zz, t11, p1inf);
}

// untwist-Frobenius-twist endomorphism ψ
void psi_vec(pointe2_2x2x2w *r, const pointe2_2x2x2w *pa)
{
    fp2_2x2x2w a, t, t1;
    // bool_t fl;
    a[0] = VSET(frobenius_x48i[4], frobenius_x48i[0], 0, 0, frobenius_y48i[4], frobenius_y48i[0], frobenius_y48[4], frobenius_y48[0]);
    a[1] = VSET(frobenius_x48i[5], frobenius_x48i[1], 0, 0, frobenius_y48i[5], frobenius_y48i[1], frobenius_y48[5], frobenius_y48[1]);
    a[2] = VSET(frobenius_x48i[6], frobenius_x48i[2], 0, 0, frobenius_y48i[6], frobenius_y48i[2], frobenius_y48[6], frobenius_y48[2]);
    a[3] = VSET(frobenius_x48i[7], frobenius_x48i[3], 0, 0, frobenius_y48i[7], frobenius_y48i[3], frobenius_y48[7], frobenius_y48[3]);
    uint8_t maskx, masky;
    uint8_t maskz;
    maskz = (pa->zz[0][6] | pa->zz[0][7] | pa->zz[1][6] | pa->zz[1][7] | pa->zz[2][6] | pa->zz[2][7] | pa->zz[3][6] | pa->zz[3][7]) ? 0xFF : 0x33;
    t[0] = VSET(P48[4], P48[0], 0, 0, P48[4], P48[0], 0, 0);
    t[1] = VSET(P48[5], P48[1], 0, 0, P48[5], P48[1], 0, 0);
    t[2] = VSET(P48[6], P48[2], 0, 0, P48[6], P48[2], 0, 0);
    t[3] = VSET(P48[7], P48[3], 0, 0, P48[7], P48[3], 0, 0);

    sub_fp2_2x2x2w(t1, t, pa->xy); // p-xi | .. | p-yi | ..
    blend_0x33_hl(t1, t1, pa->xy); // p-xi | x | p-yi | y
    mul_fp2_2x2x2w(r->xy, t1, a);
    a[0] = VZERO;
    a[1] = VZERO;
    a[2] = VZERO;
    a[3] = VZERO;
    sub_fp2_2x2x2w(t1, t, pa->zz);    // p-zi | .. | p-zi | ..
    blend_0x33_hl(r->zz, t1, pa->zz); // p-zi | z | p-zi | z
    blend_m_hl(r->zz, a, r->zz, maskz);
}
static inline bool_t byte_is_zero(byte x)
{
    return (bool_t)((((unsigned)x - 1) >> 8) & 1);
}
static void pointe2_vcopy(pointe2_2x2x2w *dst, const pointe2_2x2x2w *src, bool_t move)
{
    size_t i;
    uint8_t mask = 0 - (uint8_t)move;
    blend_m_hl(dst->xy, dst->xy, src->xy, mask);
    blend_m_hl(dst->zz, dst->zz, src->zz, mask);
}
static void pointe2_vcneg(fp2_2x2x2w *rxy, const fp2_2x2x2w *axy, bool_t c)
{
    fp2_2x2x2w t;

    t[0] = VSET(0, 0, 0, 0, P48[4], P48[0], P48[4], P48[0]);
    t[1] = VSET(0, 0, 0, 0, P48[5], P48[1], P48[5], P48[1]);
    t[2] = VSET(0, 0, 0, 0, P48[6], P48[2], P48[6], P48[2]);
    t[3] = VSET(0, 0, 0, 0, P48[7], P48[3], P48[7], P48[3]);
    sub_fp2_2x2x2w(t, t, axy); // .. | -y
    blend_0x0F_hl(t, axy, t);  // x | -y
    uint8_t mask = 0 - (uint8_t)c;
    blend_m_hl(rxy, rxy, t, mask);
}
bool_t pointe2_gather_booth_w5(pointe2_2x2x2w *restrict pa, const pointe2_2x2x2w table[1 << (WINDOWSIZEGLS_1X - 1)], limb_t booth_idx)
{
    size_t i;
    bool_t booth_sign = (booth_idx >> WINDOWSIZEGLS_1X) & 1;

    booth_idx &= (1 << WINDOWSIZEGLS_1X) - 1; // mask out high bit
    memcpy(pa, table, sizeof(pointe2_2x2x2w));

    for (i = 2; i <= 1 << (WINDOWSIZEGLS_1X - 1); i++)
    {
        pointe2_vcopy(pa, table + i - 1, byte_is_zero((byte)(i ^ booth_idx)));
    }

    pointe2_vcneg(pa->xy, pa->xy, booth_sign);

    return byte_is_zero((byte)booth_idx);
}

void pointe2_precompute_w5_vec(pointe2_2x2x2w row[1 << (WINDOWSIZEGLS_1X - 1)], const pointe2_2x2x2w *pa)
{
    size_t i, j;
    memcpy(&row[0], pa, sizeof(pointe2_2x2x2w));

    pointe2_double_v3(&row[1], pa);

    for (i = 2, j = 1; i < 1 << (WINDOWSIZEGLS_1X - 1); i += 2, j++)
    {
        pointe2_add_v3(&row[i], &row[j - 1], &row[j]);
        pointe2_double_v3(&row[i + 1], &row[j]);
    }
}

static limb_t get_wval(const byte *d, size_t off, size_t bits)
{
    size_t top = off + bits - 1;
    limb_t ret;

    ret = ((limb_t)d[top / 8] << 8) | d[off / 8];

    return ret >> (off % 8);
}

static limb_t get_wval_limb(const byte *d, size_t off, size_t bits)
{
    size_t i, top = (off + bits - 1) / 8;
    limb_t ret, mask = (limb_t)0 - 1;

    d += off / 8;
    top -= off / 8 - 1;

    for (ret = 0, i = 0; i < 4;)
    {
        ret |= (*d & mask) << (8 * i);
        mask = (limb_t)0 - ((++i - top) >> (8 * sizeof(top) - 1));
        d += 1 & mask;
    }

    return ret >> (off % 8);
}

static limb_t booth_encode(limb_t wval, size_t sz)
{
    limb_t mask = 0 - (wval >> sz); /* "sign" bit -> mask */
    launder(mask);

    wval = (wval + 1) >> 1;
    wval = (wval ^ mask) - mask;

    /* &0x1f, but <=0x10, is index in table, rest is extended "sign" bit */
    return wval;
}

static void clear_vec(fp2_2x2x2w r, bool_t move)
{
    uint8_t mask = 0 - (uint8_t)move;
    fp2_2x2x2w t;
    t[0] = VZERO;
    t[1] = VZERO;
    t[2] = VZERO;
    t[3] = VZERO;
    blend_m_hl(r, r, t, mask);
}
void pointe2s_mult_w5_vec(pointe2_2x2x2w *ret, size_t npoints, const byte *scalars[], size_t bits, pointe2_2x2x2w table[][1 << (WINDOWSIZEGLS_1X - 1)])
{
    limb_t wmask, wval;
    size_t i, j, window, nbytes;
    const byte *scalar, **scalar_s = scalars;
    pointe2_2x2x2w sum, row;
    bool_t sum_is_inf, row_is_inf, ret_is_inf;

    nbytes = (bits + 7) / 8;
    scalar = *scalar_s++;
    window = bits % WINDOWSIZEGLS_1X;
    wmask = ((limb_t)1 << (window + 1)) - 1;

    bits -= window;

    if (bits > 0)
        wval = get_wval(scalar, bits - 1, window + 1) & wmask;
    else
        wval = (scalar[0] << 1) & wmask;

    wval = booth_encode(wval, WINDOWSIZEGLS_1X);
    ret_is_inf = pointe2_gather_booth_w5(ret, table[0], wval);

    i = 1;
    while (bits > 0)
    {
        for (; i < npoints; i++)
        {
            scalar = *scalar_s ? *scalar_s++ : scalar + nbytes;
            wval = get_wval(scalar, bits - 1, window + 1) & wmask;
            wval = booth_encode(wval, WINDOWSIZEGLS_1X);

            row_is_inf = pointe2_gather_booth_w5(&row, table[i], wval);

            pointe2_dadd_v3(&sum, ret, &row);

            pointe2_vcopy(ret, &sum, (ret_is_inf | row_is_inf) ^ 1);
            sum_is_inf = is_zero_vec4(ret->zz);
            ret_is_inf |= sum_is_inf;
            row_is_inf |= sum_is_inf;
            pointe2_vcopy(ret, &row, ret_is_inf);
            ret_is_inf &= row_is_inf;
        }

        for (j = 0; j < WINDOWSIZEGLS_1X; j++)
            pointe2_double_v3(ret, ret);

        window = WINDOWSIZEGLS_1X;
        wmask = ((limb_t)1 << (window + 1)) - 1;
        bits -= window;
        i = 0;
        scalar_s = scalars;
    }

    for (; i < npoints; i++)
    {
        scalar = *scalar_s ? *scalar_s++ : scalar + nbytes;
        wval = (scalar[0] << 1) & wmask;
        wval = booth_encode(wval, WINDOWSIZEGLS_1X);
        row_is_inf = pointe2_gather_booth_w5(&row, table[i], wval);
        pointe2_dadd_v3(&sum, ret, &row);
        pointe2_vcopy(ret, &sum, (ret_is_inf | row_is_inf) ^ 1);
        sum_is_inf = is_zero_vec4(ret->zz);
        ret_is_inf |= sum_is_inf;
        row_is_inf |= sum_is_inf;
        pointe2_vcopy(ret, &row, ret_is_inf);
        ret_is_inf &= row_is_inf;
    }

    clear_vec(ret->zz, ret_is_inf);
}
void pointe2_mult_w5_vec(pointe2_2x2x2w *ret, const pointe2_2x2x2w *P,
                         const byte *scalar, size_t nbits)
{
    limb_t wmask, wval;
    size_t j, window;
    pointe2_2x2x2w sum[1], row[1];
    bool_t sum_is_inf, row_is_inf, ret_is_inf;
    pointe2_2x2x2w table[1 << (WINDOWSIZEGLS_1X - 1)];

    pointe2_precompute_w5_vec(table, P);

    window = nbits % WINDOWSIZEGLS_1X;
    wmask = ((limb_t)1 << (window + 1)) - 1;

    nbits -= window;
    wval = nbits ? get_wval(scalar, nbits - 1, window + 1)
                 : (limb_t)scalar[0] << 1;
    wval &= wmask;
    wval = booth_encode(wval, WINDOWSIZEGLS_1X);
    ret_is_inf = pointe2_gather_booth_w5(ret, table, wval);

    while (nbits > 0)
    {
        for (j = 0; j < WINDOWSIZEGLS_1X; j++)
        {
            pointe2_double_v3(ret, ret);
        }

        window = WINDOWSIZEGLS_1X;
        wmask = ((limb_t)1 << (window + 1)) - 1;
        nbits -= window;

        wval = nbits ? get_wval(scalar, nbits - 1, window + 1)
                     : (limb_t)scalar[0] << 1;
        wval &= wmask;
        wval = booth_encode(wval, WINDOWSIZEGLS_1X);
        row_is_inf = pointe2_gather_booth_w5(row, table, wval);

        pointe2_dadd_v3(sum, ret, row);
        pointe2_vcopy(ret, sum, (ret_is_inf | row_is_inf) ^ 1);

        sum_is_inf = is_zero_vec4(ret->zz);
        ret_is_inf |= sum_is_inf;
        row_is_inf |= sum_is_inf;
        pointe2_vcopy(ret, row, ret_is_inf);
        ret_is_inf &= row_is_inf;
    }

    clear_vec(ret->zz, ret_is_inf);
}

void pointe2_mult_gls_vec(pointe2_2x2x2w *out, const pointe2_2x2x2w *in, const pow256 SK)
{
    union
    {
        vec256 l;
        pow256 s;
    } val;

    /* break down SK to "digits" with |z| as radix [in constant time] */

    limbs_from_le_bytes(val.l, SK, 32);

    div_by_zz(val.l);
    div_by_z(val.l);
    div_by_z(val.l + 2);
    le_bytes_from_limbs(val.s, val.l, 32);
    {
        const byte *scalars[2] = {val.s, NULL};
        pointe2_2x2x2w table[4][1 << (WINDOWSIZEGLS_1X - 1)];
        size_t i;

        pointe2_precompute_w5_vec(table[0], in);
        for (i = 0; i < 1 << (WINDOWSIZEGLS_1X - 1); i++)
        {
            psi_vec(&table[1][i], &table[0][i]);
            psi_vec(&table[2][i], &table[1][i]);
            psi_vec(&table[3][i], &table[2][i]);
            pointe2_vcneg(table[1][i].xy, table[1][i].xy, 1);
            pointe2_vcneg(table[3][i].xy, table[3][i].xy, 1);
        }
        pointe2s_mult_w5_vec(out, 4, scalars, 64, table);
    }

    vec_zero(val.l, sizeof(val)); /* scrub the copy of SK */
}
const vec384x bls12e2z = {{ONE_MONT_P}, {0}};

void pointe2_sign_vec(blst_p2 *out, const blst_p2 *in, const pow256 SK)
{
    vec384x Z, ZZ;
    limb_t inf;
    pointe2_2x2x2w invec, outvec;
    p2_to_vec2x2x2(invec.xy, invec.zz, in);
    pointe2_mult_gls_vec(&outvec, &invec, SK);
    vec2x2x2_to_p2(out, outvec.xy, outvec.zz);

    /* convert to affine to remove possible bias in out->Z */
    inf = vec_is_zero(&out->z, sizeof(out->z));

    blst_fp2_inverse(Z, &out->z); /* 1/Z   */

    blst_fp2_sqr(ZZ, Z);
    blst_fp2_mul(&out->x, &out->x, ZZ); /* X = X/Z^2 */

    blst_fp2_mul(ZZ, ZZ, Z);
    blst_fp2_mul(&out->y, &out->y, ZZ); /* Y = Y/Z^3 */

    vec_select(&out->z, &out->z, &bls12e2z, sizeof(bls12e2z),
               inf); /* Z = inf ? 0 : 1 */
}

void pointe2_add_n_dbl_vec(pointe2_2x2x2w *out, const pointe2_2x2x2w *in, size_t n)
{
    pointe2_dadd_v3(out, out, in);
    while (n--)
    {
        pointe2_double_v3(out, out);
    }
}
void pointe2_times_minus_z_vec(pointe2_2x2x2w *out, const pointe2_2x2x2w *in)
{
    pointe2_double_v3(out, in);
    pointe2_add_n_dbl_vec(out, in, 2);
    pointe2_add_n_dbl_vec(out, in, 3);
    pointe2_add_n_dbl_vec(out, in, 9);
    pointe2_add_n_dbl_vec(out, in, 32);
    pointe2_add_n_dbl_vec(out, in, 16);
}
void clear_cofactor_vec(pointe2_2x2x2w *r, const pointe2_2x2x2w *in)
{

    pointe2_2x2x2w t0, t1, res;
    pointe2_double_v3(&res, in);
    psi_vec(&res, &res);
    psi_vec(&res, &res);
    memcpy(t0.zz, in->zz, sizeof(t0.zz));
    pointe2_vcneg(&t0, in, 1);
    psi_vec(&t1, &t0);
    pointe2_dadd_v3(&res, &res, &t0);
    pointe2_dadd_v3(&res, &res, &t1);
    pointe2_times_minus_z_vec(&t0, in);
    pointe2_dadd_v3(&t0, &t0, in);
    pointe2_dadd_v3(&t0, &t0, &t1);
    pointe2_times_minus_z_vec(&t1, &t0);
    pointe2_dadd_v3(r, &res, &t1);
}
static void fp2_4x2x1_to_2x2x2_2(fp2_2x2x2w r1, const fp2_4x2x1w a)
{

    fp2_2x2x2w t1;
    const __m512i m0 = VSET(5, 5, 4, 4, 5, 5, 4, 4);
    perm_var_hl(r1, a, m0);
    perm_var_hl(t1, &a[4], m0);
    blend_0x55_hl(r1, t1, r1);
}
void isogeny_map_to_e2_vec_v1(pointe2_2x2x2w *out, const blst_p2 *p)
{
    static uint64_t xnum48_0and0i[NWORDS] = {
        0x71C71CE05E62ULL, 0x1206393E47F6ULL, 0x71A206DD5707ULL, 0x7C80CD2AF3FDULL, 0x3EA9E6CD062ULL, 0xC8D037F60481ULL, 0xEA41C54516ACULL, 0x13808F550920ULL};
    static uint64_t zeroo[NWORDS] = {
        0, 0, 0, 0, 0, 0, 0, 0};
    static uint64_t xnum48_1i[NWORDS] = {
        0x5555554C71D0ULL, 0x236AAAA35FE5ULL, 0xF918873FFFDDULL, 0x6A6B4619B26EULL, 0x888408874945ULL, 0x28CABC521C2ULL, 0x5ABD2836CDA7ULL, 0xAC73310A7FDULL};
    static uint64_t xnum48_2[NWORDS] = {
        0x5555555971C3ULL, 0x1F9EAAAE0A0CULL, 0x7997DB0C0010ULL, 0xB1FB2F941D79ULL, 0x742EF416E1CULL, 0xC20556F4D396ULL, 0x393BB70040E2ULL, 0x149D7861E581ULL};
    static uint64_t xnum48_2i[NWORDS] = {
        0xAAAAAAA638E8ULL, 0x91B55551AFF2ULL, 0x7C8C439FFFEEULL, 0xB535A30CD937ULL, 0x44420443A4A2ULL, 0x814655E290E1ULL, 0xAD5E941B66D3ULL, 0x563998853FEULL};
    static uint64_t xnum48_3[NWORDS] = {
        0xC71C71C725EDULL, 0x7A84E38E40AAULL, 0xABC319095555ULL, 0xD817050A8F41ULL, 0x85D4C87F6FB1ULL, 0xF885D059D864ULL, 0x2D2696EB479ULL, 0x198E1A743280ULL};
    static uint64_t xden48_0i[NWORDS] = {
        0xFFFFFF13AB97ULL, 0x1DA3FF3E1F3AULL, 0xB208F25BFC61ULL, 0xCA3757CB3819ULL, 0x27366F8CEC18ULL, 0x6095B0893E64ULL, 0xA95203977BC8ULL, 0x4F69DB13F39ULL};
    static uint64_t xden48_1[NWORDS] = {
        0x27552EULL, 0x434800204476ULL, 0x8B59DCB8009AULL, 0x6F7EE9CE4A6EULL, 0x30B7C0A95BC6ULL, 0xFB1E54B7B103ULL, 0xB4E16140B1FCULL, 0x381BE097F0BULL};
    static uint64_t xden48_1i[NWORDS] = {
        0xFFFFFFD8557DULL, 0x6E0BFFDF7588ULL, 0x6ACA41F3FF64ULL, 0xF7B1E8D2AC42ULL, 0x1ACD32DBB6F8ULL, 0x482D581FB374ULL, 0x31B8E9DAF5B9ULL, 0x167F53E0BA74ULL};
    static uint64_t ynum48_0and0i[NWORDS] = {
        0xF684BDFC77BEULL, 0x3B66D0E296D8ULL, 0x52FDB530E4F4ULL, 0x184A88FF3796ULL, 0x23ECFAE804E1ULL, 0xADA3EBA957CBULL, 0xD5C30FD2E39EULL, 0x8C8055E31C5ULL};
    static uint64_t ynum48_1i[NWORDS] = {
        0x71C71C91B406ULL, 0x8B7638FDBF0AULL, 0x5AEE4D6D55D2ULL, 0x9D82F98E5F20ULL, 0xA27B1D1A18D5ULL, 0xD2938E86A27AULL, 0x807F02C3B2B2ULL, 0xC7D13420B09ULL};
    static uint64_t ynum48_2[NWORDS] = {
        0x555555531C74ULL, 0x48DAAAA8D7F9ULL, 0xBE4621CFFFF7ULL, 0x5A9AD1866C9BULL, 0xA2210221D251ULL, 0xC0A32AF14870ULL, 0x56AF4A0DB369ULL, 0x2B1CCC429FFULL};
    static uint64_t ynum48_2i[NWORDS] = {
        0xAAAAAAAC8E37ULL, 0x68795556E205ULL, 0x37DDFCDC0007ULL, 0xC96011A8A15ULL, 0xA963F163406EULL, 0x82A881E61C06ULL, 0x8FEB010DF44CULL, 0x174F45260F80ULL};
    static uint64_t ynum48_3[NWORDS] = {
        0xBDA12F67F35CULL, 0x3327B425A470ULL, 0x678DC0FE38E2ULL, 0xC9D3D0F2C6F0ULL, 0xC9935B5A982EULL, 0xF07467641C55ULL, 0x905427F6C0E2ULL, 0x117C5E6E28AAULL};
    static uint64_t yden48_0and0i[NWORDS] = {
        0xFFFFFA765ADFULL, 0x83FB750162ULL, 0x36118F7BEA48ULL, 0x561B3C2259E9ULL, 0x9FC1A9C875D5ULL, 0x36766011E1ULL, 0x1151CA713EFCULL, 0x3C6A03D41DAULL};
    static uint64_t yden48_1i[NWORDS] = {
        0xFFFFFD3B02C5ULL, 0x58EBFDBA5DB0ULL, 0x161AD713F523ULL, 0x5EA60761A84DULL, 0x75A34EA6C44AULL, 0x21C1119BBB2CULL, 0xFBF60AC67359ULL, 0xEE3D913BDACULL};
    static uint64_t yden48_2[NWORDS] = {
        0x3AFFC5ULL, 0x64EC003066B1ULL, 0xD106CB1400E7ULL, 0xA73E5EB56FA5ULL, 0xC913A0FE09A9ULL, 0x78AD7F138984ULL, 0x8F5211E10AFBULL, 0x5429D0E3E91ULL};
    static uint64_t yden48_2i[NWORDS] = {
        0xFFFFFFC4AAE6ULL, 0x4C67FFCF534DULL, 0x251D5397FF17ULL, 0xBFF273EB870BULL, 0x827152870915ULL, 0xCA9E2DC3DAF2ULL, 0x5748393A9CBAULL, 0x14BE74DBFAEEULL};
    vec384x zz;
    fp2_4x2x1w xyz, xx, t1, t2, t3, t4, t5, t6, zzp2, zzp1, zzp0;
    uint64_t r48[NWORDS];
    const __m512i m0 = VSET(3, 2, 3, 2, 3, 2, 3, 2);
    const __m512i m1 = VSET(5, 4, 5, 4, 5, 4, 5, 4);
    const __m512i m2 = VSET(7, 6, 7, 6, 7, 6, 7, 6);
    const __m512i m3 = VSET(7, 6, 5, 4, 5, 4, 1, 0);
    const __m512i m4 = VSET(1, 0, 1, 0, 3, 2, 1, 0);
    const __m512i m5 = VSET(3, 2, 1, 0, 7, 6, 5, 4);
    conv_u64_mont48_to_active_mpi(r48, &p->y.fp[0]);
    set_channel_8x1w(xyz, r48, 6);
    conv_u64_mont48_to_active_mpi(r48, &p->y.fp[1]);
    set_channel_8x1w(xyz, r48, 7);
    conv_u64_mont48_to_active_mpi(r48, &p->x.fp[0]);
    set_channel_8x1w(xyz, r48, 4);
    conv_u64_mont48_to_active_mpi(r48, &p->x.fp[1]);
    set_channel_8x1w(xyz, r48, 5);
    conv_u64_mont48_to_active_mpi(r48, &p->z.fp[0]);
    set_channel_8x1w(xyz, r48, 2);
    set_channel_8x1w(t2, r48, 2);
    conv_u64_mont48_to_active_mpi(r48, &p->z.fp[1]);
    set_channel_8x1w(xyz, r48, 3);
    set_channel_8x1w(t2, r48, 3);

    set_channel_8x1w(t2, ynum48_3, 6);
    set_channel_8x1w(t2, zeroo, 7);
    set_channel_8x1w(t2, xnum48_3, 4);
    set_channel_8x1w(t2, zeroo, 5); // t2 ynum3 | xnum3 | z | ..

    perm_var(xx, xyz, m1);      // x | x | x | x
    blend_0x0F(t1, xx, xyz);    // x | x | z | ..
    mul_fp2_4x2x1w(t1, t1, t2); // 1. yn=x*yn3 | xn=x*xn3 | zzp2=z^2 | ..

    perm_var(zzp2, t1, m0);    // zzp2 | zzp2 | zzp2 | zzp2
    blend_0x0F(t3, zzp2, xyz); // zzp2 | .. | z | ..
    set_channel_8x1w(t3, yden48_2, 4);
    set_channel_8x1w(t3, yden48_2i, 5);
    set_channel_8x1w(t3, xden48_1, 0);
    set_channel_8x1w(t3, xden48_1i, 1); // zzp2 | yd2 | z | xd1
    mul_fp2_4x2x1w(t2, t3, zzp2);       // 2. zzp1=zzp2^2 | mapyd2=zzp2*yd2 | zt=zzp2*z | mapxd1=zzp2*xd1

    adlr_fp2_4x2x1w(t4, xx, t2); // .. | yd=mapyd2+x | .. | xd=mapxd1+x

    perm_var(zzp1, t2, m2);   // zzp1 | zzp1 | zzp1 | zzp1
    blend_0x33(t4, zzp1, t4); // zzp1 | yd | zzp1 | xd
    blend_0x33(t5, zzp2, xx); // zzp2 | x | .. | x
    set_channel_8x1w(t5, zeroo, 2);
    set_channel_8x1w(t5, yden48_1i, 3); // zzp1 | x | yden1 | x
    mul_fp2_4x2x1w(t4, t4, t5);         // 3. zzp0=zzp1*zzp2 | yd=yd*x | mapyd1=yd1*zzp1 | xd=xd*x

    perm_var(t5, t4, m0);        // mapyd1 | mapyd1 | mapyd1 | mapyd1
    adlr_fp2_4x2x1w(t5, t5, t4); // .. | yd=mapyd1+yd | .. | ..

    set_channel_8x1w(t5, ynum48_2, 6);
    set_channel_8x1w(t5, ynum48_2i, 7);
    set_channel_8x1w(t5, yden48_0and0i, 2);
    set_channel_8x1w(t5, yden48_0and0i, 3);
    set_channel_8x1w(t5, zeroo, 0);
    set_channel_8x1w(t5, xden48_0i, 1); // ynum2 | yd | yd0 | xd0
    perm_var(zzp0, t4, m2);             // zzp0 | zzp0 | zzp0 | zzp0
    blend_0x33(t3, zzp0, zzp1);         // zzp0 | zzp1 | zzp0 | zzp1
    blend_0x0F(t3, xx, t3);             // x | x | zzp0 | zzp1
    blend_0xC0(t3, t3, zzp2);           // zzp2 | x | zzp0 | zzp1
    mul_fp2_4x2x1w(t3, t3, t5);         // 4. mapyn2=zzp2*ynum2 | yd=x*yd | mapyd0=zzp0*yd0 | mapxd0=xd0*zzp1

    perm_var(t5, t3, m0);        // mapyd0 | mapyd0 | mapyd0 | mapyd0
    blend_0xC0(t5, t5, t1);      // yn | mapyd0 | mapyd0 | mapyd0
    blend_0x0F(t5, t5, t4);      // yn | mapyd0 | .. | xd
    adlr_fp2_4x2x1w(t5, t5, t3); // yn=yn+mapyn2 | yd=yd+mapyd0 | .. | xd=xd+mapxd0

    set_channel_8x1w(t5, xnum48_2, 2);
    set_channel_8x1w(t5, xnum48_2i, 3); // yn | yd | xnum2 | xd
    perm_var(t6, t2, m0);               // zt | zt | zt | zt
    blend_0x0F(zzp2, t6, zzp2);         // zt | zt | zzp2 | zzp2
    blend_0xC0(zzp2, zzp2, xx);         // x | zt | zzp2 | zzp2
    mul_fp2_4x2x1w(zzp2, zzp2, t5);     // 5. yn=yn*x | yd=yd*zt | mapxn2=zzp2*xnum2 | xd=xd*zzp2

    perm_var(t1, t1, m1);          // xn | xn | xn | xn
    adlr_fp2_4x2x1w(t1, t1, zzp2); // .. | .. | xn=xn+mapxn2 | ..

    perm_var(t6, zzp2, m4); // xd | xd | .. | xd
    blend_0x0F(t6, t6, t1); // .. | xd | xn | ..
    set_channel_8x1w(t6, ynum48_0and0i, 0);
    set_channel_8x1w(t6, ynum48_0and0i, 1);
    set_channel_8x1w(t6, zeroo, 6);
    set_channel_8x1w(t6, ynum48_1i, 7); // ynum1 | xd | xn | ynum0
    blend_0x33(t1, xx, zzp0);           //.. | .. | x | zzp0
    blend_0x0F(t1, zzp2, t1);           //.. | yd | x | zzp0
    blend_0xC0(t1, t1, zzp1);           // zzp1 | yd | x | zzp0
    mul_fp2_4x2x1w(t1, t1, t6);         // 6.mapyn1=zzp1*ynum1 | rz=xd*yd | xn=xn*x | mapyn0=zzp0*ynum0

    adlr_fp2_4x2x1w(t2, t1, zzp2); // yn=yn+mapyn1 | .. | .. | ..

    perm_var(t3, t1, m1); // rz | rz | rz | rz
    set_channel_8x1w(t3, zeroo, 2);
    set_channel_8x1w(t3, xnum48_1i, 3); // rz | rz | xnum1 | rz
    blend_0xC0(t3, t3, xx);             // x | rz | xnum1 | rz
    blend_0x33(zzp1, zzp1, t3);         // .. | .. | zzp1 | rz
    blend_0x0F(zzp1, zzp2, zzp1);       // .. | yd | zzp1 | rz
    blend_0xC0(zzp1, zzp1, t2);         // yn | yd | zzp1 | rz
    mul_fp2_4x2x1w(zzp1, zzp1, t3);     // 7. yn=yn*x | rx=rz*yd | mapxn1=zzp1*xnum1 | ry=rz*rz

    perm_var(t2, t1, m4);          // mapyn0 | .. | xn | ..
    adlr_fp2_4x2x1w(t2, t2, zzp1); // yn=yn+mapyn0| .. | xn=xn+mapxn1 | ..

    blend_0x33(t2, t2, zzp2); // yn | .. | xn | xd
    set_channel_8x1w(t2, xnum48_0and0i, 4);
    set_channel_8x1w(t2, xnum48_0and0i, 5); // yn | xnum0 | xn | xd
    blend_0x0F(zzp0, zzp0, zzp1);           //.. | zzp0 | .. | ry
    blend_0x33(zzp0, xx, zzp0);             // .. | zzp0 | x | ry
    blend_0xC0(zzp0, zzp0, xyz);            // y | zzp0 | x | ry
    mul_fp2_4x2x1w(zzp0, zzp0, t2);         // 8.yn=yn*y | mapxn0=zzp0*xnum0 | xn=xn*x | ry=ry*xd

    fp2_2x2x2w t11, t12;
    fp2_4x2x1_to_2x2x2(t11, t12, zzp0);    // t11 yn | mapxn0 ....t12 xn | ry
    perm_var_hl(out->zz, t11, m5);         // mapxn0 | yn
    add_fp2_2x2x2w(out->xy, out->zz, t12); // 9.xn=mapxn0+xn | ..

    fp2_4x2x1_to_2x2x2_2(t11, zzp1);       // rx | rx
    blend_0x0F_hl(t11, t11, out->zz);      // rx | yn
    blend_0x0F_hl(out->xy, out->xy, t12);  // xn | ry
    mul_fp2_2x2x2w(out->xy, out->xy, t11); // 10.

    fp2_4x2x1_to_2x2x2_2(out->zz, t1);
}

#ifndef AVXBRIDGE_COMPAT_SHIMS
static const vec384x Aprime_E21 = {/* 240*i */
                                   {0},
                                   {TO_LIMB_T(0xe53a000003135242), TO_LIMB_T(0x01080c0fdef80285),
                                    TO_LIMB_T(0xe7889edbe340f6bd), TO_LIMB_T(0x0b51375126310601),
                                    TO_LIMB_T(0x02d6985717c744ab), TO_LIMB_T(0x1220b4e979ea5467)}};
void map_to_g2_vec(blst_p2 *out, const vec384x u, const vec384x v)
{
    blst_p2 p;
    pointe2_2x2x2w p0;

    map_to_isogenous_E2(&p, u);

    if (v != NULL)
    {
        map_to_isogenous_E2(out, v); /* borrow |out|                 */
        blst_p2_add_or_double(&p, &p, out, Aprime_E21);
    }
    isogeny_map_to_e2_vec_v1(&p0, &p); /* sprinkle isogenous powder    */
    clear_cofactor_vec(&p0, &p0);
    vec2x2x2_to_p2(out, p0.xy, p0.zz);
}

void hash_to_g2_vec(blst_p2 *p, const unsigned char *msg, size_t msg_len,
                    const unsigned char *DST, size_t DST_len, const unsigned char *aug, size_t aug_len)
{
    vec384x u[2];

    hash_to_field(u[0], 4, aug, aug_len, msg, msg_len, DST, DST_len);
    map_to_g2_vec(p, u[0], u[1]);
}

void encode_to_g2_vec(blst_p2 *p, const unsigned char *msg, size_t msg_len,
                      const unsigned char *DST, size_t DST_len, const unsigned char *aug, size_t aug_len)
{
    vec384x u[1];

    hash_to_field(u[0], 3, aug, aug_len, msg, msg_len, DST, DST_len);
    map_to_g2_vec(p, u[0], NULL);
}
#endif
extern void fp_4x2to2x2_h(fp_2x2w r1, const fp_4x2w a);
extern void fp_2x2to4x2(fp_4x2w r, const fp_2x2w a, const fp_2x2w b);
static const uint64_t tau48[8] = {0x6c36f3181f22ULL, 0x1054b4571decULL, 0x5286b4b9bb64ULL, 0x25695a2be941ULL, 0x6cbf66c749bcULL, 0x1feb7873982bULL, 0xc0b97d58e1aeULL, 0x062c96300937ULL};
static const uint64_t b48[8] = {0x0000000cfff3ULL, 0xfc34000aaa27ULL, 0x807f53cc0032ULL, 0x478fe97a6b0aULL, 0x7ebee6ba24d7ULL, 0xbf78ab2fb1d3ULL, 0xde7e8ec9733bULL, 0x09d645513d83ULL};
bool_t groupcheck_g2_vec(const blst_p2 *p)
{
    pointe2_2x2x2w p0, p1, mz;
    fp2_2x2x2w z1z1, z2z2, t0, t1, lx, rx, ly, ry;
    fp_2x2w t2, t3, t4, t5;
    const __m512i m0 = VSET(3, 2, 1, 0, 7, 6, 5, 4);

    if (blst_p2_is_inf(p))
        return 0;

    p2_to_vec2x2x2(p0.xy, p0.zz, p);
    psi_vec(&p1, &p0);
    pointe2_times_minus_z_vec(&mz, &p0);
    pointe2_vcneg(mz.xy, mz.xy, 1);

    blend_0x0F_hl(t0, &mz.zz, &p1.zz); // z1 | z2
    sqr_fp2_2x2x2w(t1, t0);            // z1^2 | z2^2
    mul_fp2_2x2x2w(t0, t0, t1);        // z1^3 | z2^3

    perm_var_hl(lx, &mz.xy, m0);   // y1| x1
    blend_0x0F_hl(rx, &p1.xy, lx); // x2| x1
    mul_fp2_2x2x2w(t1, t1, rx);    // x2*z1^2 | x1*z2^2

    perm_var_hl(ly, &p1.xy, m0);   // y2| x2
    blend_0x0F_hl(ry, ly, &mz.xy); // y2 | y1
    mul_fp2_2x2x2w(t0, t0, ry);    // y2*z1^3 | y1*z2^3
    fp_4x2to2x2_h(t4, t1);         // x2
    fp_4x2to2x2_l(t2, t1);         // x1
    fp_4x2to2x2_h(t3, t0);         // y2
    fp_4x2to2x2_l(t5, t0);         // y1

    return vec_is_equal(t4, t2, sizeof(t4)) &&
           vec_is_equal(t3, t5, sizeof(t4));
}
#ifndef AVXBRIDGE_COMPAT_SHIMS
void sign_in_g2_vec(blst_p2 *sig, const unsigned char *msg, size_t msg_len,
                    const unsigned char *DST, size_t DST_len, const unsigned char *aug, size_t aug_len, const pow256 SK)
{
    blst_p2 t1;
    hash_to_g2_vec(&t1, msg, msg_len, DST, DST_len, aug, aug_len);
    pointe2_sign_vec(sig, &t1, SK);
}
#endif
