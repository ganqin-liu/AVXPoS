#include "fp12_avx.h"

void vec2x2_to_p1(blst_p1 *r, const fp_2x2w pa, const fp_2x2w paz)
{
    __m256i xy64[3], zz64[3];
    uint64_t lanes[4];
    uint64_t x64[6], y64[6], z64[6];
    int i;

    conv_48to64_fp_2x2w(xy64, pa);
    conv_48to64_fp_2x2w(zz64, paz);

    for (i = 0; i < 3; i++)
    {
        _mm256_storeu_si256((void *)lanes, xy64[i]);
        y64[i] = lanes[0];
        y64[i + 3] = lanes[1];
        x64[i] = lanes[2];
        x64[i + 3] = lanes[3];

        _mm256_storeu_si256((void *)lanes, zz64[i]);
        z64[i] = lanes[2];
        z64[i + 3] = lanes[3];
    }

    vec_copy(r->x.l, x64, sizeof(x64));
    vec_copy(r->y.l, y64, sizeof(y64));
    vec_copy(r->z.l, z64, sizeof(z64));
}
void p1_to_vec2x2(fp_2x2w r, fp_2x2w rz, const blst_p1 *p1)
{
    __m256i xy64[3], zz64[3];
    int i;

    for (i = 0; i < 3; i++)
    {
        xy64[i] = VSET256(p1->x.l[i + 3], p1->x.l[i],
                          p1->y.l[i + 3], p1->y.l[i]);
        zz64[i] = VSET256(p1->z.l[i + 3], p1->z.l[i],
                          p1->z.l[i + 3], p1->z.l[i]);
    }

    conv_64to48_fp_2x2w(r, xy64);
    conv_64to48_fp_2x2w(rz, zz64);
}
void fp_to_vec2x2(fp_2x2w r, const blst_fp *t1, const blst_fp *t2)
{
    uint64_t active[NWORDS];
    conv_u64_mont48_to_active_mpi(active, t1->l);
    set_channel_2x2w(r, active, 2);
    conv_u64_mont48_to_active_mpi(active, t2->l);
    set_channel_2x2w(r, active, 0);
}
void fp_4x2to2x2(fp_2x2w r1, fp_2x2w r2, const fp_4x2w a)
{
    r1[0] = VEXTR256(a[0], 1);
    r1[1] = VEXTR256(a[1], 1);
    r1[2] = VEXTR256(a[2], 1);
    r1[3] = VEXTR256(a[3], 1);
    r2[0] = VEXTR256(a[0], 0);
    r2[1] = VEXTR256(a[1], 0);
    r2[2] = VEXTR256(a[2], 0);
    r2[3] = VEXTR256(a[3], 0);
}

void fp_4x2to2x2_h(fp_2x2w r1, const fp_4x2w a)
{
    r1[0] = VEXTR256(a[0], 1);
    r1[1] = VEXTR256(a[1], 1);
    r1[2] = VEXTR256(a[2], 1);
    r1[3] = VEXTR256(a[3], 1);
}
void fp_4x2to2x2_l(fp_2x2w r1, const fp_4x2w a)
{
    r1[0] = VEXTR256(a[0], 0);
    r1[1] = VEXTR256(a[1], 0);
    r1[2] = VEXTR256(a[2], 0);
    r1[3] = VEXTR256(a[3], 0);
}
void fp_2x2to4x2(fp_4x2w r, const fp_2x2w a, const fp_2x2w b)
{
    r[0] = VINSERT256(r[0], a[0], 1);
    r[1] = VINSERT256(r[1], a[1], 1);
    r[2] = VINSERT256(r[2], a[2], 1);
    r[3] = VINSERT256(r[3], a[3], 1);
    r[0] = VINSERT256(r[0], b[0], 0);
    r[1] = VINSERT256(r[1], b[1], 0);
    r[2] = VINSERT256(r[2], b[2], 0);
    r[3] = VINSERT256(r[3], b[3], 0);
}

static int checkdblE1(fp_4x2w a)
{

    __m512i t0 = _mm512_or_si512(a[0], a[1]);
    __m512i t1 = _mm512_or_si512(a[2], a[3]);
    __m512i accum = _mm512_or_si512(t0, t1);

    __mmask8 mask = _mm512_test_epi64_mask(accum, accum);

    return !(mask & 0x03);
}

static inline int is_zero256_vec4(__m256i a[4])
{
    const __m512i *ptr = (const __m512i *)a;

    __m512i v0 = _mm512_loadu_si512(&ptr[0]);
    __m512i v1 = _mm512_loadu_si512(&ptr[1]);

    __m512i accum = _mm512_or_si512(v0, v1);

    return _mm512_test_epi64_mask(accum, accum) == 0;
}
static inline void vec_select_4x256(__m256i ret[4],
                                    __m256i a[4],
                                    __m256i b[4],
                                    int sel_a)
{
    // __mmask8 mask = sel_a ? 0xF : 0x0;
    __mmask8 mask = -sel_a & 0xF;

    for (int i = 0; i < 4; i++)
    {
        ret[i] = _mm256_mask_blend_epi64(mask, b[i], a[i]);
    }
}
static void pointe1_vec_select(fp_2x2w r, fp_2x2w pa, fp_2x2w pb,
                               fp_2x2w rz, fp_2x2w paz, fp_2x2w pbz,
                               int sel_a)
{
    vec_select_4x256(r, pa, pb, sel_a);
    vec_select_4x256(rz, paz, pbz, sel_a);
}

static inline void vec_select_4x512E1(__m512i ret[4],
                                      __m512i a[4],
                                      __m512i b[4],
                                      int sel_a)
{
    //__mmask8 mask = sel_a ? 0xFF : 0x00;
    __mmask8 mask = -sel_a & 0xFF;
    for (int i = 0; i < 4; i++)
    {
        ret[i] = _mm512_mask_blend_epi64(mask, b[i], a[i]);
    }
}
void fp_4x2_to_2x4(fp_2x4w r1, fp_2x4w r2, const fp_4x2w a)
{
    fp_2x4w t1, t2;
    const __m512i m0 = VSET(7, 7, 6, 6, 5, 5, 4, 4);
    const __m512i m1 = VSET(3, 3, 2, 2, 1, 1, 0, 0);
    perm_var_hhl(r1, &a[0], m0);
    perm_var_hhl(r2, &a[0], m1);
    perm_var_hhl(t1, &a[2], m0);
    perm_var_hhl(t2, &a[2], m1);
    blend_0x55_hhl(r1, t1, r1);
    blend_0x55_hhl(r2, t2, r2);
}
void fp_2x4_to_4x2(fp_4x2w r, const fp_2x4w a, const fp_2x4w b)
{
    fp_4x2w t1, t2;
    const __m512i m0 = VSET(7, 5, 3, 1, 7, 5, 3, 1);
    const __m512i m1 = VSET(6, 4, 2, 0, 6, 4, 2, 0);
    perm_var_hhl(&t1[0], a, m1);
    perm_var_hhl(&t1[2], a, m0);
    perm_var_hhl(&t2[0], b, m1);
    perm_var_hhl(&t2[2], b, m0);
    blend_0x0F_hl(r, t1, t2);
}
// x | y | z | z
// standard out
void pointe1_dadd_v1(pointe1_2x2w *r, const pointe1_2x2w *p1, const pointe1_2x2w *p2)
{
    fp_4x2w a, b;
    fp_2x2to4x2(a, p1->xy, p1->zz);
    fp_2x2to4x2(b, p2->xy, p2->zz);
    int p1inf, p2inf, doa;
    fp_4x2w t1, t2, t3, t4, t5, t6, t7, t8, addh, dblh, addr, dblr;
    fp_2x2w zt;
    const __m512i m0 = VSET(3, 2, 5, 4, 7, 6, 3, 2);
    const __m512i m1 = VSET(5, 4, 3, 2, 7, 6, 7, 6);
    const __m512i m2 = VSET(7, 6, 5, 4, 5, 4, 7, 6);
    const __m512i m3 = VSET(1, 0, 5, 4, 5, 4, 3, 2);
    const __m512i m4 = VSET(0, 1, 7, 6, 4, 5, 6, 7);
    const __m512i m5 = VSET(3, 2, 3, 2, 3, 2, 3, 2);
    // const __m512i m6 = VSET(3, 2, 1, 0, 7, 6, 5, 4);
    const __m512i m7 = VSET(3, 2, 3, 2, 7, 6, 3, 2);
    p1inf = is_zero256_vec4(&p1->zz);
    p2inf = is_zero256_vec4(&p2->zz);

    perm_var_hl(t1, a, m0);
    perm_var_hl(t2, b, m7);
    blend_0x33_hl(t3, t1, t2);
    blend_m_hl(dblh, t1, t2, 0x30);
    mul_fp_4x2w(t4, t3, dblh); // 1. t1=z1^2 | s1=z2^2 | w1=x1^2 | z3=z1*z2

    perm_var_hl(t1, b, m1);
    blend_m_hl(t3, dblh, t1, 0x03);
    perm_var_hl(t2, t4, m2);
    blend_0x0F_hl(t2, a, t2);
    blend_m_hl(t2, t2, t1, 0xC0);
    mul_fp_4x2w(t2, t2, t3); // 2. ar=y2*z1 | t2=y1*z2 | w2=x1*z2^2 | ah=x2*z1^2

    blend_0x0F_hl(t1, b, t4);
    perm_var_hl(t1, t1, m1);
    perm_1032_hl(t6, t2);
    blend_0x0F_hl(t5, t1, t6);
    blend_0x0F_hl(t1, t1, t2);
    aaas_fp_2x2x2w(t1, t1, t5); // 3. dh=2y1 | dr=2x1^2 | asx=ah+w2 | ah=ah-w2

    doa = checkdblE1(t1);
    blend_0x0F_hl(dblh, t1, dblh);             // dh | .. | x1 | z1
    blend_0x33_hl(addh, t2, t4);               // .. | .. | w2 | z3
    perm_var_hl(t7, t1, m3);                   // ah | .. | dr | asx
    blend_0x0F_hl(addh, t7, addh);             // ah | .. | w2 | z3
    vec_select_4x512E1(addh, dblh, addh, doa); // H | .. | x3 | z3

    perm_var_hl(t5, addh, m1);
    blend_0x0F_hl(t8, t4, t5);
    blend_0x33_hl(t6, t8, addh);
    blend_0x0F_hl(t6, t2, t6);
    mul_fp_4x2w(t6, t6, t8); // 4. ar=ar*t1=y2*z1^3 | t3=t2*s1=y1*z2^3 | hh=H*H | z3=z3*H
    fp_4x2to2x2_l(zt, t6);
    perm256_1010_hl(zt, zt);

    perm_var_hl(t3, t6, m4);
    blend_0x33_hl(addr, a, t3);
    blend_0x0F_hl(addr, addr, t4);
    blend_0x33_hl(dblr, a, t6);
    blend_0x0F_hl(dblr, dblr, t7);
    asaac_fp_2x2x2w(dblr, addr, dblr); // 5. dsx=2x1 | ar=ar-t3 | dr=dr+w1=3x1^2 | ..

    perm_var_hl(t4, dblr, m2);
    blend_0x33_hl(dblr, dblr, t4);
    blend_0x0F_hl(dblr, a, dblr);
    blend_m_hl(dblr, dblr, t1, 0xC0);
    blend_m_hl(addr, t7, t6, 0x30);
    blend_m_hl(addr, addr, t4, 0x0C);
    vec_select_4x512E1(addr, dblr, addr, doa); // h` | s | r | sx

    perm_var_hl(t4, t6, m5);
    blend_m_hl(t4, t4, addr, 0x0C);
    blend_m_hl(dblh, addr, t5, 0x30);
    mul_fp_4x2w(t4, t4, dblh); // 6. R=h`*hh | y3=x3*hh | x3=r*r | h=hh*sx

    perm_var_hl(t1, addr, m0);
    fp_2x2w tt1, tt2, tt3, tt4, tt5, tt6;
    fp_4x2to2x2(tt2, tt3, t4); // t2 R | y3 .. t3 | x3 | h
    fp_4x2to2x2_h(tt4, t1);    // r | s

    perm256_1032_hl(tt1, tt3);
    sub_fp_2x2w(tt1, tt3, tt1); // 7. x3=x3-h | ..

    perm256_1032_hl(tt5, tt2);   // y3 | R
    sblr_fp_2x2w(tt6, tt5, tt1); // 8. y3= y3-x3 | ..

    blend256_0x0F_hl(tt6, tt6, tt5); // y3 | R
    mul_fp_2x2w(tt4, tt6, tt4);      // 9. y3=y3*r | R=R*s

    perm256_1032_hl(tt6, tt4);
    sub_fp_2x2w(tt4, tt6, tt4); // 10. .. | y3=y3-R

    blend256_0x0F_hl(tt1, tt1, tt4);
    pointe1_vec_select(tt1, p1->xy, tt1, zt, p1->zz, zt, p2inf); // inf clear
    pointe1_vec_select(r->xy, p2->xy, tt1, r->zz, p2->zz, zt, p1inf);
}

// out: 0-2p x 0-2p y
void pointe1_dadd_v2(pointe1_2x2w *r, const pointe1_2x2w *p1, const pointe1_2x2w *p2)
{
    fp_4x2w a, b;
    fp_2x2to4x2(a, p1->xy, p1->zz);
    fp_2x2to4x2(b, p2->xy, p2->zz);
    int p1inf, p2inf, doa;
    fp_4x2w t1, t2, t3, t4, t5, t6, t7, t8, addh, dblh, addr, dblr;
    fp_2x2w zt;
    const __m512i m0 = VSET(3, 2, 5, 4, 7, 6, 3, 2);
    const __m512i m1 = VSET(5, 4, 3, 2, 7, 6, 7, 6);
    const __m512i m2 = VSET(7, 6, 5, 4, 5, 4, 7, 6);
    const __m512i m3 = VSET(1, 0, 5, 4, 5, 4, 3, 2);
    const __m512i m4 = VSET(0, 1, 7, 6, 4, 5, 6, 7);
    const __m512i m5 = VSET(3, 2, 3, 2, 3, 2, 3, 2);
    // const __m512i m6 = VSET(3, 2, 1, 0, 7, 6, 5, 4);
    const __m512i m7 = VSET(3, 2, 3, 2, 7, 6, 3, 2);
    p1inf = is_zero256_vec4(&p1->zz);
    p2inf = is_zero256_vec4(&p2->zz);

    perm_var_hl(t1, a, m0);
    perm_var_hl(t2, b, m7);
    blend_0x33_hl(t3, t1, t2);
    blend_m_hl(dblh, t1, t2, 0x30);
    mul_fp_4x2w(t4, t3, dblh); // 1. t1=z1^2 | s1=z2^2 | w1=x1^2 | z3=z1*z2

    perm_var_hl(t1, b, m1);
    blend_m_hl(t3, dblh, t1, 0x03);
    perm_var_hl(t2, t4, m2);
    blend_0x0F_hl(t2, a, t2);
    blend_m_hl(t2, t2, t1, 0xC0);
    mul_fp_4x2w(t2, t2, t3); // 2. ar=y2*z1 | t2=y1*z2 | w2=x1*z2^2 | ah=x2*z1^2

    blend_0x0F_hl(t1, b, t4);
    perm_var_hl(t1, t1, m1);
    perm_1032(t6, t2);
    blend_0x0F_hl(t5, t1, t6);
    blend_0x0F_hl(t1, t1, t2);
    aaas_fp_2x2x2w(t1, t1, t5); // 3. dh=2y1 | dr=2x1^2 | asx=ah+w2 | ah=ah-w2

    doa = checkdblE1(t1);
    blend_0x0F_hl(dblh, t1, dblh);             // dh | .. | x1 | z1
    blend_0x33_hl(addh, t2, t4);               // .. | .. | w2 | z3
    perm_var_hl(t7, t1, m3);                   // ah | .. | dr | asx
    blend_0x0F_hl(addh, t7, addh);             // ah | .. | w2 | z3
    vec_select_4x512E1(addh, dblh, addh, doa); // H | .. | x3 | z3

    perm_var_hl(t5, addh, m1);
    blend_0x0F_hl(t8, t4, t5);
    blend_0x33_hl(t6, t8, addh);
    blend_0x0F_hl(t6, t2, t6);
    mul_fp_4x2w(t6, t6, t8); // 4. ar=ar*t1=y2*z1^3 | t3=t2*s1=y1*z2^3 | hh=H*H | z3=z3*H
    fp_4x2to2x2_l(zt, t6);
    perm256_1010_hl(zt, zt);

    perm_var_hl(t3, t6, m4);
    blend_0x33_hl(addr, a, t3);
    blend_0x0F_hl(addr, addr, t4);
    blend_0x33_hl(dblr, a, t6);
    blend_0x0F_hl(dblr, dblr, t7);
    asaac_fp_2x2x2w(dblr, addr, dblr); // 5. dsx=2x1 | ar=ar-t3 | dr=dr+w1=3x1^2 | ..

    perm_var_hl(t4, dblr, m2);
    blend_0x33_hl(dblr, dblr, t4);
    blend_0x0F_hl(dblr, a, dblr);
    blend_m_hl(dblr, dblr, t1, 0xC0);
    blend_m_hl(addr, t7, t6, 0x30);
    blend_m_hl(addr, addr, t4, 0x0C);
    vec_select_4x512E1(addr, dblr, addr, doa); // h` | s | r | sx

    perm_var_hl(t4, t6, m5);
    blend_m_hl(t4, t4, addr, 0x0C);
    blend_m_hl(dblh, addr, t5, 0x30);
    mul_fp_4x2w(t4, t4, dblh); // 6. R=h`*hh | y3=x3*hh | x3=r*r | h=hh*sx

    perm_var_hl(t1, addr, m0);
    fp_2x2w tt1, tt2, tt3, tt4, tt5, tt6;
    fp_4x2to2x2(tt2, tt3, t4); // t2 R | y3 .. t3 | x3 | h
    fp_4x2to2x2_h(tt4, t1);    // r | s

    perm256_1032_hl(tt1, tt3);
    sblr_fp_2x2w(tt1, tt3, tt1); // 7. x3=x3-h | ..

    perm256_1032_hl(tt5, tt2);  // y3 | R
    s2p_fp_2x2w(tt6, tt5, tt1); // 8. y3= y3-x3 | ..

    blend256_0x0F_hl(tt6, tt6, tt5); // y3 | R
    mul_fp_2x2w(tt4, tt6, tt4);      // 9. y3=y3*r | R=R*s

    perm256_1032_hl(tt6, tt4);
    sblr_fp_2x2w(tt4, tt6, tt4); // 10. .. | y3=y3-R

    blend256_0x0F_hl(tt1, tt1, tt4);

    pointe1_vec_select(tt1, p1->xy, tt1, zt, p1->zz, zt, p2inf); // inf clear
    pointe1_vec_select(r->xy, p2->xy, tt1, r->zz, p2->zz, zt, p1inf);
}

// standard out
void pointe1_double_v1(pointe1_2x2w *r, const pointe1_2x2w *pa)
{
    fp_2x2w t1, t2, t3, t4, sw;
    fp_4x2w t5, t6, t7;
    const __m512i m0 = VSET(3, 2, 7, 6, 5, 4, 5, 4);

    adlr_fp_2x2w(t1, pa->xy, pa->zz); // 1. .. | z3=y1+z1

    blend256_0x0F_hl(t1, pa->zz, t1); // z1 | z3
    fp_2x2to4x2(t5, pa->xy, t1);      // x1 | y1 | z1 | z3
    sqr_fp_4x2w(t7, t5);              // 2. t1=x1^2 | s1=y1^2 | zz=z1^2 | z3=(y1+z1)^2

    perm_var_hl(t6, t7, m0);      // .. | t1 | s1 | s1
    blend_m_hl(t6, t6, t5, 0xC0); // x1 | t1 | s1 | s1
    blend_m_hl(t5, t6, t7, 0x03); // x1 | t1 | s1 | z3
    aaas_fp_2x2x2w(t5, t5, t6);   // 3. t2=2x1 | s2=2x1^2 | w2=2y1^2 | z3=z3-s1

    fp_4x2to2x2(t1, t2, t5);         // t2 | s2     w2 | z3
    fp_4x2to2x2_h(t3, t7);           // t1 | ..
    fp_4x2to2x2_l(t4, t7);           // zz | ..
    perm256_1032_hl(t4, t4);         // .. | zz
    blend256_0x0F_hl(t3, t3, t4);    // t1 | zz
    perm256_1032_hl(t4, t1);         // s2 | t2
    blend256_0x0F_hl(r->zz, t4, t2); // s2 | z3
    as_fp_2x2w(r->zz, r->zz, t3);    // 4. s2=s2+t1 | z3=z3-zz

    blend256_0x0F_hl(t1, r->zz, t4); // s2 | t2
    perm256_1032_hl(t2, t2);         // .. | w2
    blend256_0x0F_hl(sw, t1, t2);    // s2 | w2
    mul_fp_2x2w(t1, t1, sw);         // 5. t3=s2*s2 | s3=t2*w2

    add_fp_2x2w(t2, t1, t1); // 6. .. | s4=2s3

    perm256_1032_hl(t3, t2);    // s4 | ..
    sub_fp_2x2w(r->xy, t1, t3); // 7. x3=t3-s4 | ..

    perm256_1032_hl(t4, t1);     // s3 | ..
    sblr_fp_2x2w(t4, t4, r->xy); // 8.t4=s3-x3 | ..

    blend256_0x0F_hl(t4, t4, sw); // t4 | w2
    mul_fp_2x2w(sw, sw, t4);      // 9. y3=s2*t4 | s4=w2*w2

    add_fp_2x2w(t1, sw, sw); // 10. .. | s4=2s4

    perm256_1032_hl(sw, sw); // .. | y3
    sub_fp_2x2w(t1, sw, t1); // 11.  .. | y3=y3-s4

    blend256_0x0F_hl(r->xy, r->xy, t1);
    perm256_1010_hl(r->zz, r->zz);
}

// 0-3p x 0-2p y 0-2p z
void pointe1_double_v2(pointe1_2x2w *r, const pointe1_2x2w *pa)
{
    fp_2x2w t1, t2, t3, t4, sw;
    fp_4x2w t5, t6, t7;
    const __m512i m0 = VSET(3, 2, 7, 6, 5, 4, 5, 4);

    adlr_fp_2x2w(t1, pa->xy, pa->zz); // 1. .. | z3=y1+z1

    blend256_0x0F_hl(t1, pa->zz, t1); // z1 | z3
    fp_2x2to4x2(t5, pa->xy, t1);      // x1 | y1 | z1 | z3
    sqr_fp_4x2w(t7, t5);              // 2. t1=x1^2 | s1=y1^2 | zz=z1^2 | z3=(y1+z1)^2

    perm_var_hl(t6, t7, m0);      // .. | t1 | s1 | s1
    blend_m_hl(t6, t6, t5, 0xC0); // x1 | t1 | s1 | s1
    blend_m_hl(t5, t6, t7, 0x03); // x1 | t1 | s1 | z3
    aaas_fp_2x2x2w(t5, t5, t6);   // 3. t2=2x1 | s2=2x1^2 | w2=2y1^2 | z3=z3-s1

    fp_4x2to2x2(t1, t2, t5);         // t2 | s2     w2 | z3
    fp_4x2to2x2_h(t3, t7);           // t1 | ..
    fp_4x2to2x2_l(t4, t7);           // zz | ..
    perm256_1032_hl(t4, t4);         // .. | zz
    blend256_0x0F_hl(t3, t3, t4);    // t1 | zz
    perm256_1032_hl(t4, t1);         // s2 | t2
    blend256_0x0F_hl(r->zz, t4, t2); // s2 | z3
    asc_fp_2x2w(r->zz, r->zz, t3);   // 4. s2=s2+t1 | z3=z3-zz

    blend256_0x0F_hl(t1, r->zz, t4); // s2 | t2
    perm256_1032_hl(t2, t2);         // .. | w2
    blend256_0x0F_hl(sw, t1, t2);    // s2 | w2
    mul_fp_2x2w(t1, t1, sw);         // 5. t3=s2*s2 | s3=t2*w2

    adlr_fp_2x2w(t2, t1, t1); // 6. .. | s4=2s3

    perm256_1032_hl(t3, t2);    // s4 | ..
    s2p_fp_2x2w(r->xy, t1, t3); // 7. x3=t3-s4 | ..

    perm256_1032_hl(t4, t1);    // s3 | ..
    s3p_fp_2x2w(t4, t4, r->xy); // 8.t4=s3-x3 | ..

    blend256_0x0F_hl(t4, t4, sw); // t4 | w2
    mul_fp_2x2w(sw, sw, t4);      // 9. y3=s2*t4 | s4=w2*w2

    add_fp_2x2w(t1, sw, sw); // 10. .. | s4=2s4

    perm256_1032_hl(sw, sw);  // .. | y3
    sblr_fp_2x2w(t1, sw, t1); // 11.  .. | y3=y3-s4

    blend256_0x0F_hl(r->xy, r->xy, t1);
    perm256_1010_hl(r->zz, r->zz);
}

// standard out
void pointe1_add_v1(pointe1_2x2w *r, const pointe1_2x2w *p1, const pointe1_2x2w *p2)
{
    fp_4x2w pa, pb;
    fp_2x2to4x2(pa, p1->xy, p1->zz);
    fp_2x2to4x2(pb, p2->xy, p2->zz);
    // print_4x2x1w(pa,2);

    int p1inf, p2inf;
    fp_4x2w t1, t2, t3, t4, t5, t6, t7;
    fp_2x2w t8, t9, t10, t11, t12;
    const __m512i m2 = VSET(3, 2, 7, 6, 5, 4, 1, 0);
    const __m512i m3 = VSET(7, 6, 3, 2, 3, 2, 5, 4);
    const __m512i m4 = VSET(3, 2, 7, 6, 5, 4, 7, 6);
    const __m512i m5 = VSET(5, 4, 7, 6, 5, 4, 3, 2);
    const __m512i m6 = VSET(5, 4, 7, 6, 7, 6, 5, 4);
    const __m512i m7 = VSET(7, 6, 7, 6, 7, 6, 7, 6);
    p1inf = is_zero256_vec4(p1->zz);
    p2inf = is_zero256_vec4(p2->zz);

    perm_var_hl(t1, pa, m2);      // z1 | x1 | y1 | z1
    perm_var_hl(t2, pb, m3);      // x2 | z2 | z2 | y2
    blend_m_hl(t3, t2, t1, 0xC0); // z1 | z2 | z2 | y2
    blend_m_hl(t4, t1, t2, 0x30); // z1 | z2 | y1 | z1
    mul_fp_4x2w(t3, t3, t4);      // 1. zz1=z1^2 | zz2=z2^2 | u1=y1*z2 | v1=y2*z1

    perm_var_hl(t5, t3, m4);      //.. | zz1 | zz2 | zz1
    blend_m_hl(t4, t5, t1, 0x30); // .. | x1 | zz2 | zz1
    blend_m_hl(t4, t4, t2, 0xC0); // x2 | x1 | zz2 | zz1
    mul_fp_4x2w(t4, t4, t3);      // 2. s1=x2*zz1 | t1=x1*zz2 | u2=u1*zz2 | v2=v1*zz1

    perm_var_hl(t6, t4, m5);     // t1 | s1 | t1 | u2
    saasc_fp_2x2x2w(t5, t4, t6); // 3. t2=s1-t1 | u3=s1+t1 | .. | s2=v2-u2

    fp_4x2to2x2_l(t8, t5);        // .. | s2
    perm_var_hl(t1, t5, m6);      // .. | t2 | t2 | u3
    blend_m_hl(t2, t5, t1, 0x30); // t2 | t2 | .. | s2
    blend_m_hl(t2, t2, pa, 0x0C); // t2 | t2 | z1 | s2
    perm_var_hl(t4, t4, m3);      // .. | u2 | .. | ..
    blend_m_hl(t4, t2, t4, 0x30); // t2 | u2 | .. | s2
    blend_m_hl(t4, t4, pb, 0x0C); // t2 | u2 | z2 | s2
    mul_fp_4x2w(t4, t4, t2);      // 5. t3=t2^2 | u4=u2*t2 | z3=z1*z2 | s3=s2*s2
    fp_4x2to2x2_l(t9, t4);        // .. | s3

    perm_var_hl(t2, t4, m7);      // t3 | t3 | .. | t3
    blend_m_hl(t2, t2, t1, 0x0C); // t3 | t3 | t2 | t3
    blend_m_hl(t6, t4, t6, 0xC0); // t1 | u4 | z3 | ..
    blend_m_hl(t6, t6, t1, 0x03); // t1 | u4 | z3 | u3
    mul_fp_4x2w(t6, t6, t2);      // 6. u5=t1*t3 | s4=u4*t3 | z3=z3*t2 | x3=u3*t3

    fp_4x2to2x2(t10, t11, t6); // u5 | s4   ...   z3 | x3
    sub_fp_2x2w(t9, t9, t11);  // 7. .. | x3=s3-x3

    perm256_1032_hl(t9, t9);    // x3 | ..
    sblr_fp_2x2w(t12, t10, t9); // 8. y3=u5-x3 | ..

    perm256_1032_hl(t12, t12); // .. | y3
    mul_fp_2x2w(t12, t8, t12); // 9. .. | y3=y3*s2

    sub_fp_2x2w(t12, t12, t10); // 10. .. | y3=y3-s4

    blend256_0x0F_hl(t12, t9, t12); // x3 | y3
    perm256_3232_hl(t11, t11);      // z3 | z3

    pointe1_vec_select(t12, p1->xy, t12, t11, p1->zz, t11, p2inf); // inf clear
    pointe1_vec_select(r->xy, p2->xy, t12, r->zz, p2->zz, t11, p1inf);
}

// out: 0-2p x 0-2p y
void pointe1_add_v2(pointe1_2x2w *r, const pointe1_2x2w *p1, const pointe1_2x2w *p2)
{
    fp_4x2w pa, pb;
    fp_2x2to4x2(pa, p1->xy, p1->zz);
    fp_2x2to4x2(pb, p2->xy, p2->zz);

    int p1inf, p2inf;
    fp_4x2w t1, t2, t3, t4, t5, t6, t7;
    fp_2x2w t8, t9, t10, t11, t12;
    // const __m512i m0 = VSET(3, 2, 1, 0, 7, 6, 5, 4);
    // const __m512i m1 = VSET(7, 6, 5, 4, 7, 6, 5, 4);
    const __m512i m2 = VSET(3, 2, 7, 6, 5, 4, 1, 0);
    const __m512i m3 = VSET(7, 6, 3, 2, 3, 2, 5, 4);
    const __m512i m4 = VSET(3, 2, 7, 6, 5, 4, 7, 6);
    const __m512i m5 = VSET(5, 4, 7, 6, 5, 4, 3, 2);
    const __m512i m6 = VSET(5, 4, 7, 6, 7, 6, 5, 4);
    const __m512i m7 = VSET(7, 6, 7, 6, 7, 6, 7, 6);
    p1inf = is_zero256_vec4(p1->zz);
    p2inf = is_zero256_vec4(p2->zz);

    perm_var_hl(t1, pa, m2);      // z1 | x1 | y1 | z1
    perm_var_hl(t2, pb, m3);      // x2 | z2 | z2 | y2
    blend_m_hl(t3, t2, t1, 0xC0); // z1 | z2 | z2 | y2
    blend_m_hl(t4, t1, t2, 0x30); // z1 | z2 | y1 | z1
    mul_fp_4x2w(t3, t3, t4);      // 1. zz1=z1^2 | zz2=z2^2 | u1=y1*z2 | v1=y2*z1

    perm_var_hl(t5, t3, m4);      //.. | zz1 | zz2 | zz1
    blend_m_hl(t4, t5, t1, 0x30); // .. | x1 | zz2 | zz1
    blend_m_hl(t4, t4, t2, 0xC0); // x2 | x1 | zz2 | zz1
    mul_fp_4x2w(t4, t4, t3);      // 2. s1=x2*zz1 | t1=x1*zz2 | u2=u1*zz2 | v2=v1*zz1

    perm_var_hl(t6, t4, m5);     // t1 | s1 | t1 | u2
    saasc_fp_2x2x2w(t5, t4, t6); // 3. t2=s1-t1 | u3=s1+t1 | .. | s2=v2-u2

    fp_4x2to2x2_l(t8, t5); // .. | s2

    perm_var_hl(t1, t5, m6);      // .. | t2 | t2 | u3
    blend_m_hl(t2, t5, t1, 0x30); // t2 | t2 | .. | s2
    blend_m_hl(t2, t2, pa, 0x0C); // t2 | t2 | z1 | s2
    perm_var_hl(t4, t4, m3);      // .. | u2 | .. | ..
    blend_m_hl(t4, t2, t4, 0x30); // t2 | u2 | .. | s2
    blend_m_hl(t4, t4, pb, 0x0C); // t2 | u2 | z2 | s2
    mul_fp_4x2w(t4, t4, t2);      // 5. t3=t2^2 | u4=u2*t2 | z3=z1*z2 | s3=s2*s2
    fp_4x2to2x2_l(t9, t4);        // .. | s3

    perm_var_hl(t2, t4, m7);      // t3 | t3 | .. | t3
    blend_m_hl(t2, t2, t1, 0x0C); // t3 | t3 | t2 | t3
    blend_m_hl(t6, t4, t6, 0xC0); // t1 | u4 | z3 | ..
    blend_m_hl(t6, t6, t1, 0x03); // t1 | u4 | z3 | u3
    mul_fp_4x2w(t6, t6, t2);      // 6. u5=t1*t3 | s4=u4*t3 | z3=z3*t2 | x3=u3*t3

    fp_4x2to2x2(t10, t11, t6); // u5 | s4   ...   z3 | x3
    sblr_fp_2x2w(t9, t9, t11); // 7. .. | x3=s3-x3

    perm256_1032_hl(t9, t9);   // x3 | ..
    s2p_fp_2x2w(t12, t10, t9); // 8. y3=u5-x3 | ..

    perm256_1032_hl(t12, t12); // .. | y3
    mul_fp_2x2w(t12, t8, t12); // 9. .. | y3=y3*s2

    sblr_fp_2x2w(t12, t12, t10); // 10. .. | y3=y3-s4

    blend256_0x0F_hl(t12, t9, t12); // x3 | y3
    perm256_3232_hl(t11, t11);      // z3 | z3

    pointe1_vec_select(t12, p1->xy, t12, t11, p1->zz, t11, p2inf); // inf clear
    pointe1_vec_select(r->xy, p2->xy, t12, r->zz, p2->zz, t11, p1inf);
}
#if POINTE1_1X_DBLVEC
// p1 precomute
// px 0-3p py 0-2p pz 0-2p
void pointe1_precompute_w5_vec(pointe1_2x2w row[1 << (WINDOWSIZEGLV_1X - 1)], const pointe1_2x2w *pa)
{
    size_t i, j;
    memcpy(&row[0], pa, sizeof(pointe1_2x2w));

    pointe1_double_v2(&row[1], pa);

    for (i = 2, j = 1; i < 1 << (WINDOWSIZEGLV_1X - 1); i += 2, j++)
    {
        pointe1_add_v2(&row[i], &row[j], &row[j - 1]);
        pointe1_double_v2(&row[i + 1], &row[j]);
    }
}
#else
void pointe1_precompute_w5_vec(pointe1_2x2w row[1 << (WINDOWSIZEGLV_1X - 1)], const pointe1_2x2w *pa)
{
    blst_p1 t;
    size_t i, j;
    memcpy(&row[0], pa, sizeof(pointe1_2x2w));
    vec2x2_to_p1(&t, pa->xy, pa->zz);
    blst_p1_double(&t, &t);
    p1_to_vec2x2(&row[1].xy, &row[1].zz, &t);
    // pointe1_double_v2(&row[1], pa);

    for (i = 2, j = 1; i < 1 << (WINDOWSIZEGLV_1X - 1); i += 2, j++)
    {
        pointe1_add_v1(&row[i], &row[j], &row[j - 1]);
        vec2x2_to_p1(&t, row[j].xy, row[j].zz);
        blst_p1_double(&t, &t);
        p1_to_vec2x2(&row[i + 1].xy, &row[i + 1].zz, &t);
        // pointe1_double_v2(&row[i + 1], &row[j]);
    }
}
#endif

static inline bool_t byte_is_zero(byte x)
{
    return (bool_t)((((unsigned)x - 1) >> 8) & 1);
}

static void pointe1_vcneg(fp_2x2w *rxy, const fp_2x2w *axy, bool_t c)
{
    fp_2x2w t;

    t[0] = VSET256(0, 0, P48[4], P48[0]);
    t[1] = VSET256(0, 0, P48[5], P48[1]);
    t[2] = VSET256(0, 0, P48[6], P48[2]);
    t[3] = VSET256(0, 0, P48[7], P48[3]);
    sub_fp_2x2w(t, t, axy);      // .. | -y
    blend256_0x0F_hl(t, axy, t); // x | -y
    uint8_t mask = 0 - (uint8_t)c;
    blend256_m_hl(rxy, rxy, t, mask);
}

// p1vcneg in gather booth
// 0-2p y
static void pointe1_vbneg(fp_2x2w *rxy, const fp_2x2w *axy, bool_t c)
{
    fp_2x2w t;

    neg2p_fp_2x2w(t, axy);
    blend256_0x0F_hl(t, axy, t); // x | -y
    uint8_t mask = 0 - (uint8_t)c;
    blend256_m_hl(rxy, rxy, t, mask);
}

// p1neg
// 0-2p y
static void pointe1_vneg(fp_2x2w *rxy, const fp_2x2w *axy)
{
    fp_2x2w t;

    neg2p_fp_2x2w(t, axy);
    blend256_0x0F_hl(rxy, axy, t); // x | -y
}

// constanttime select
static void pointe1_vcopy(pointe1_2x2w *dst, const pointe1_2x2w *src, bool_t move)
{
    size_t i;
    uint8_t mask = 0 - (uint8_t)move;
    blend256_m_hl(dst->xy, dst->xy, src->xy, mask);
    blend256_m_hl(dst->zz, dst->zz, src->zz, mask);
}

// look up table by boothidx
bool_t pointe1_gather_booth_w5(pointe1_2x2w *restrict pa, const pointe1_2x2w table[1 << (WINDOWSIZEGLV_1X - 1)], limb_t booth_idx)
{
    size_t i;
    bool_t booth_sign = (booth_idx >> WINDOWSIZEGLV_1X) & 1;
    booth_idx &= (1 << WINDOWSIZEGLV_1X) - 1; // mask out high bit
    memcpy(pa, table, sizeof(pointe1_2x2w));
    for (i = 2; i <= 1 << (WINDOWSIZEGLV_1X - 1); i++)
    {
        pointe1_vcopy(pa, table + i - 1, byte_is_zero((byte)(i ^ booth_idx)));
    }
    pointe1_vbneg(pa->xy, pa->xy, booth_sign);
    return byte_is_zero((byte)booth_idx);
}

// boothidx gen-----------------------------------------------------------
static limb_t get_wval(const byte *d, size_t off, size_t bits) // 127 4
{
    size_t top = off + bits - 1; // 130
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
    limb_t mask = 0 - (wval >> sz);
    launder(mask);

    wval = (wval + 1) >> 1;
    wval = (wval ^ mask) - mask;

    return wval;
}
//---------------------------------------------------------------------------------
// constant time clear
static void clear_vec256(fp_2x2w r, bool_t move)
{
    uint8_t mask = 0 - (uint8_t)move;
    fp_2x2w t;
    t[0] = VZERO256;
    t[1] = VZERO256;
    t[2] = VZERO256;
    t[3] = VZERO256;
    blend256_m_hl(r, r, t, mask);
}

// glv mul kernel
void pointe1s_mult_w5_vec(pointe1_2x2w *ret, size_t npoints, const byte *scalars[], size_t bits, pointe1_2x2w table[][1 << (WINDOWSIZEGLV_1X - 1)])
{
    limb_t wmask, wval;
    size_t i, j, window, nbytes;
    const byte *scalar, **scalar_s = scalars;
    pointe1_2x2w sum, row;
    bool_t sum_is_inf, row_is_inf, ret_is_inf;

    nbytes = (bits + 7) / 8; // 16
    scalar = *scalar_s++;
    window = bits % WINDOWSIZEGLV_1X;        // 3
    wmask = ((limb_t)1 << (window + 1)) - 1; // 15

    bits -= window; // 125
    if (bits > 0)
        wval = get_wval(scalar, bits - 1, window + 1) & wmask;
    else
        wval = (scalar[0] << 1) & wmask;

    wval = booth_encode(wval, WINDOWSIZEGLV_1X);
    ret_is_inf = pointe1_gather_booth_w5(ret, table[0], wval);

    i = 1;
    while (bits > 0)
    {
        for (; i < npoints; i++)
        {
            scalar = *scalar_s ? *scalar_s++ : scalar + nbytes;
            wval = get_wval(scalar, bits - 1, window + 1) & wmask;
            wval = booth_encode(wval, WINDOWSIZEGLV_1X);

            row_is_inf = pointe1_gather_booth_w5(&row, table[i], wval);

            pointe1_dadd_v2(&sum, ret, &row);

            pointe1_vcopy(ret, &sum, (ret_is_inf | row_is_inf) ^ 1);
            sum_is_inf = is_zero256_vec4(ret->zz);
            ret_is_inf |= sum_is_inf;
            row_is_inf |= sum_is_inf;
            pointe1_vcopy(ret, &row, ret_is_inf);
            ret_is_inf &= row_is_inf;
        }

        for (j = 0; j < WINDOWSIZEGLV_1X - 1; j++)
        {
            pointe1_double_v2(ret, ret);
        }
        pointe1_double_v2(ret, ret);

        window = WINDOWSIZEGLV_1X;
        wmask = ((limb_t)1 << (window + 1)) - 1;
        bits -= window;
        i = 0;
        scalar_s = scalars;
    }

    for (; i < npoints; i++)
    {
        scalar = *scalar_s ? *scalar_s++ : scalar + nbytes;
        wval = (scalar[0] << 1) & wmask;
        wval = booth_encode(wval, WINDOWSIZEGLV_1X);
        row_is_inf = pointe1_gather_booth_w5(&row, table[i], wval);
        pointe1_dadd_v1(&sum, ret, &row); // ensure output [0,p)
        pointe1_vcopy(ret, &sum, (ret_is_inf | row_is_inf) ^ 1);
        sum_is_inf = is_zero256_vec4(ret->zz);
        ret_is_inf |= sum_is_inf;
        row_is_inf |= sum_is_inf;
        pointe1_vcopy(ret, &row, ret_is_inf);
        ret_is_inf &= row_is_inf;
    }

    clear_vec256(ret->zz, ret_is_inf);
}

// wNAF
void pointe1_mult_w5_vec(pointe1_2x2w *ret, const pointe1_2x2w *P,
                         const byte *scalar, size_t nbits)
{
    blst_p1 tt;
    limb_t wmask, wval;
    size_t j, window;
    pointe1_2x2w sum[1], row[1];
    bool_t sum_is_inf, row_is_inf, ret_is_inf;
    pointe1_2x2w table[1 << (WINDOWSIZEGLV_1X - 1)];

    pointe1_precompute_w5_vec(table, P);

    window = nbits % WINDOWSIZEGLV_1X;
    wmask = ((limb_t)1 << (window + 1)) - 1;

    nbits -= window;
    wval = nbits ? get_wval(scalar, nbits - 1, window + 1)
                 : (limb_t)scalar[0] << 1;
    wval &= wmask;
    wval = booth_encode(wval, WINDOWSIZEGLV_1X);
    ret_is_inf = pointe1_gather_booth_w5(ret, table, wval);

    while (nbits > WINDOWSIZEGLV_1X)
    {
#if POINTE1_1X_DBLVEC
        for (j = 0; j < WINDOWSIZEGLV_1X - 1; j++)
        {
            pointe1_double_v2(ret, ret);
        }
        pointe1_double_v2(ret, ret);
#else
        vec2x2_to_p1(&tt, ret->xy, ret->zz);
        for (j = 0; j < WINDOWSIZEGLV_1X - 1; j++)
        {

            blst_p1_double(&tt, &tt);
            // pointe1_double_v2(ret, ret);
        }
        // pointe1_double_v2(ret, ret);
        blst_p1_double(&tt, &tt);
        p1_to_vec2x2(ret->xy, ret->zz, &tt);
#endif
        window = WINDOWSIZEGLV_1X;
        wmask = ((limb_t)1 << (window + 1)) - 1;
        nbits -= window;

        wval = nbits ? get_wval(scalar, nbits - 1, window + 1)
                     : (limb_t)scalar[0] << 1;
        wval &= wmask;
        wval = booth_encode(wval, WINDOWSIZEGLV_1X);
        row_is_inf = pointe1_gather_booth_w5(row, table, wval);

        pointe1_dadd_v2(sum, ret, row);
        pointe1_vcopy(ret, sum, (ret_is_inf | row_is_inf) ^ 1);

        sum_is_inf = is_zero256_vec4(ret->zz);
        ret_is_inf |= sum_is_inf;
        row_is_inf |= sum_is_inf;
        pointe1_vcopy(ret, row, ret_is_inf);
        ret_is_inf &= row_is_inf;
    }
    {
#if POINTE1_1X_DBLVEC
        for (j = 0; j < WINDOWSIZEGLV_1X - 1; j++)
        {
            pointe1_double_v2(ret, ret);
        }
        pointe1_double_v2(ret, ret);
#else
        vec2x2_to_p1(&tt, ret->xy, ret->zz);
        for (j = 0; j < WINDOWSIZEGLV_1X - 1; j++)
        {

            blst_p1_double(&tt, &tt);
            // pointe1_double_v2(ret, ret);
        }
        // pointe1_double_v2(ret, ret);
        blst_p1_double(&tt, &tt);
        p1_to_vec2x2(ret->xy, ret->zz, &tt);
#endif

        window = WINDOWSIZEGLV_1X;
        wmask = ((limb_t)1 << (window + 1)) - 1;
        nbits -= window;

        wval = nbits ? get_wval(scalar, nbits - 1, window + 1)
                     : (limb_t)scalar[0] << 1;
        wval &= wmask;
        wval = booth_encode(wval, WINDOWSIZEGLV_1X);
        row_is_inf = pointe1_gather_booth_w5(row, table, wval);

        pointe1_dadd_v1(sum, ret, row); // ensure output [0,p)
        pointe1_vcopy(ret, sum, (ret_is_inf | row_is_inf) ^ 1);

        sum_is_inf = is_zero256_vec4(ret->zz);
        ret_is_inf |= sum_is_inf;
        row_is_inf |= sum_is_inf;
        pointe1_vcopy(ret, row, ret_is_inf);
        ret_is_inf &= row_is_inf;
    }

    clear_vec256(ret->zz, ret_is_inf);
}

static const vec384 beta = {/* such that beta^3 - 1 = 0  */
                            /* -1/2 * (1 + sqrt(-3)) = ((P-2)^(P-2)) * (1 + (P-3)^((P+1)/4)) */
                            /* (0x1a0111ea397fe699ec02408663d4de85aa0d857d89759ad4
                                  897d29650fb85f9b409427eb4f49fffd8bfd00000000aaac << 384) % P */
                            TO_LIMB_T(0xcd03c9e48671f071), TO_LIMB_T(0x5dab22461fcda5d2),
                            TO_LIMB_T(0x587042afd3851b95), TO_LIMB_T(0x8eb60ebe01bacb9e),
                            TO_LIMB_T(0x03f97d6e83d050d2), TO_LIMB_T(0x18f0206554638741)};

// ϕ(x, y) = (βx, y)
void glvtablemul(pointe1_2x2w *out, const pointe1_2x2w *in)
{
    uint64_t r48[8];
    uint64_t r64[8];
    memcpy(out->xy, in->xy, sizeof(out->zz));
    get_channel_2x2w(r48, in->xy, 2);
    conv_active_to_u64_mont48_mpi(r64, r48);
    blst_fp_mul(r64, beta, r64);
    conv_u64_mont48_to_active_mpi(r48, r64);
    set_channel_2x2w(out->xy, r48, 2);
}
void pointe1_mult_glv_vec(blst_p1 *out, const blst_p1 *in, const pow256 SK)
{
    union
    {
        vec256 l;
        pow256 s;
    } val;
    pointe1_2x2w invec, outvec;

    /* SK/z^2 [in constant time] */

    limbs_from_le_bytes(val.l, SK, 32);
    div_by_zz(val.l);
    le_bytes_from_limbs(val.s, val.l, 32);
    p1_to_vec2x2(invec.xy, invec.zz, in);
    {
        const byte *scalars[2] = {val.s + 16, val.s};
        pointe1_2x2w table[2][1 << (WINDOWSIZEGLV_1X - 1)];
        size_t i;

        pointe1_precompute_w5_vec(table[0], &invec);
        for (i = 0; i < 1 << (WINDOWSIZEGLV_1X - 1); i++)
        {
            glvtablemul(&table[1][i], &table[0][i]);
            pointe1_vcneg(&table[1][i].xy, &table[1][i].xy, 1);
            memcpy(table[1][i].zz, table[0][i].zz, sizeof(table[1][i].zz));
        }
        pointe1s_mult_w5_vec(&outvec, 2, scalars, 128, table);
        pointe1_vcneg(&outvec.xy, &outvec.xy, 1);
        vec2x2_to_p1(out, outvec.xy, outvec.zz);
        blst_fp_mul(&out->z, &out->z, beta);
        blst_fp_mul(&out->z, &out->z, beta);
    }

    vec_zero(val.l, sizeof(val)); /* scrub the copy of SK */
}

static const vec384 bls12e1z = {ONE_MONT_P};

void pointe1_sign_vec(blst_p1 *out, const blst_p1 *in, const pow256 SK)
{
    vec384 Z, ZZ;
    limb_t inf;

    pointe1_mult_glv_vec(out, in, SK);

    /* convert to affine to remove possible bias in out->Z */
    inf = vec_is_zero(&out->z, sizeof(out->z));

    blst_fp_inverse(Z, &out->z); /* 1/Z   */

    blst_fp_sqr(ZZ, Z);
    blst_fp_mul(&out->x, &out->x, ZZ); /* X = X/Z^2 */

    blst_fp_mul(ZZ, ZZ, Z);
    blst_fp_mul(&out->y, &out->y, ZZ); /* Y = Y/Z^3 */

    vec_select(&out->z, &out->z, &bls12e1z, sizeof(bls12e1z),
               inf); /* Z = inf ? 0 : 1 */
}
#if POINTE1_1X_DBLVEC
void pointe1_add_n_dbl_vec(pointe1_2x2w *out, const pointe1_2x2w *in, size_t n)
{
    pointe1_dadd_v2(out, out, in);
    for (; n > 0; n--) // while (n--)
    {
        pointe1_double_v2(out, out);
    }
}
#else
void pointe1_add_n_dbl_vec(pointe1_2x2w *out, const pointe1_2x2w *in, size_t n)
{
    blst_p1 T;
    pointe1_dadd_v1(out, out, in);
    vec2x2_to_p1(&T, out->xy, out->zz);
    for (; n > 0; n--) // while (n--)
    {
        blst_p1_double(&T, &T);
        // pointe1_double_v2(out, out);
    }
    p1_to_vec2x2(out->xy, out->zz, &T);
}
#endif

#if POINTE1_1X_DBLVEC
void pointe1_times_minus_z_vec(pointe1_2x2w *out, const pointe1_2x2w *in)
{
    pointe1_double_v1(out, in);
    pointe1_add_n_dbl_vec(out, in, 2);
    pointe1_add_n_dbl_vec(out, in, 3);
    pointe1_add_n_dbl_vec(out, in, 9);
    pointe1_add_n_dbl_vec(out, in, 32);
    pointe1_add_n_dbl_vec(out, in, 15);
    pointe1_double_v1(out, out);
}
#else

void pointe1_times_minus_z_vec(pointe1_2x2w *out, const pointe1_2x2w *in)
{
    blst_p1 T;
    vec2x2_to_p1(&T, in->xy, in->zz);
    blst_p1_double(&T, &T);
    p1_to_vec2x2(out->xy, out->zz, &T);
    pointe1_add_n_dbl_vec(out, in, 2);
    pointe1_add_n_dbl_vec(out, in, 3);
    pointe1_add_n_dbl_vec(out, in, 9);
    pointe1_add_n_dbl_vec(out, in, 32);
    pointe1_add_n_dbl_vec(out, in, 15);
    vec2x2_to_p1(&T, out->xy, out->zz);
    blst_p1_double(&T, &T);
    p1_to_vec2x2(out->xy, out->zz, &T);
}
void pointe1_times_minus_z_vec1(blst_p1 *out, const blst_p1 *in)
{
    pointe1_2x2w T1, T2;
    // vec2x2_to_p1(&T, in->xy, in->zz);
    blst_p1_double(out, in);
    p1_to_vec2x2(T1.xy, T1.zz, in);
    p1_to_vec2x2(T2.xy, T2.zz, out);
    // p1_to_vec2x2(out->xy, out->zz, &T);
    pointe1_add_n_dbl_vec(&T2, &T1, 2);
    pointe1_add_n_dbl_vec(&T2, &T1, 3);
    pointe1_add_n_dbl_vec(&T2, &T1, 9);
    pointe1_add_n_dbl_vec(&T2, &T1, 32);
    pointe1_add_n_dbl_vec(&T2, &T1, 15);
    vec2x2_to_p1(out, T2.xy, T2.zz);
    blst_p1_double(out, out);
    // p1_to_vec2x2(out->xy, out->zz, &T);
}
#endif

void isogeny_map_to_e1_vec_v1(pointe1_2x2w *out, const blst_p1 *p)
{
    static const uint64_t xnum[12][NWORDS] = {
        {0xb6f3af00131cULL, 0x93fee28c4d18ULL, 0x19ae19fa2197ULL, 0x3f2885f1467fULL, 0xea34f2ffb304ULL, 0xffc0005423dcULL, 0xbef4d15b58d2ULL, 0x0913be200a20ULL},
        {0x85385cdbbd8bULL, 0xc7d966aa8989ULL, 0x233a3c79e43cULL, 0x1597e193f4cdULL, 0xef1e4d6623adULL, 0xd20d827b8637ULL, 0x84ad11b22deeULL, 0x07097bc59987ULL},
        {0x583a480b664bULL, 0x26e568c6a542ULL, 0xb5a6fc7169c0ULL, 0x5ba2ef314ed8ULL, 0x91c05102f0e7ULL, 0x7d2a00795b54ULL, 0x5524df6e9970ULL, 0x0784151ed760ULL},
        {0x212870f72741ULL, 0xbda43021494eULL, 0x4c3dab9be52fULL, 0x26f5577994e3ULL, 0xfee82aefbd60ULL, 0x28505289049dULL, 0x1aeb65dadd78ULL, 0x0e93d431ea01ULL},
        {0x774bd6a74d45ULL, 0x41bfb18590eeULL, 0xf4647ada1c8aULL, 0x0f1a8953b325ULL, 0x24211be4805cULL, 0x19ea7a8f104cULL, 0x2bf6169139d3ULL, 0x09f20ead8e53ULL},
        {0x93e2f43626b7ULL, 0xa1ccd7bd6dddULL, 0xf4bda5482c9aULL, 0x143245631883ULL, 0x94ccf77ec0dbULL, 0x0e56489f2e0aULL, 0x8929b0282d48ULL, 0x18f4bfcbb436ULL},
        {0xf0c953402dfdULL, 0x58ce4fe923c5ULL, 0xdf637a43ff69ULL, 0x2c390d3d2da5ULL, 0x5c98e1f9d70fULL, 0xa572b297d0dfULL, 0xe8feffd89869ULL, 0x1277ffc72f25ULL},
        {0xf0490f06a8a6ULL, 0x8030fd8179f4ULL, 0x641085f894a8ULL, 0x12da3054b18bULL, 0x7f6505880d65ULL, 0x60e400f1e2a5ULL, 0xd028bba074f2ULL, 0x08b76279f621ULL},
        {0x45ba78d5b00bULL, 0x1f186475e672ULL, 0x3bb48456ba9aULL, 0x7888bff6e6b3ULL, 0x85b9a30f86cbULL, 0xef55feeee215ULL, 0xa5ac05a69cdcULL, 0x09e699dd9adfULL},
        {0xc357bff57107ULL, 0x6b1a10b20de5ULL, 0xcd8d0a0db4aeULL, 0xe256bb67b3b3ULL, 0x56574e9db24fULL, 0x50fd41798ad4ULL, 0x63750443915fULL, 0x098c4bf7de8bULL},
        {0x617e7dd929c7ULL, 0x42537375e6b0ULL, 0x489efe6e37d4ULL, 0x1dafdeda137aULL, 0xd1ad3f767cebULL, 0x7f0fe1cfe4efULL, 0x821c4a51d866ULL, 0x054fdf4bbf1dULL},
        {0x2a50658d767bULL, 0xa257b3d572dbULL, 0xab478abf91faULL, 0xe969d6833764ULL, 0x70142a1009ebULL, 0xdb30be2f4641ULL, 0x715db14f01aaULL, 0x18ae6a856f40ULL}
    };
    static const uint64_t xden[10][NWORDS] = {
        {0xa077fdb0f945ULL, 0xefda13a0b962ULL, 0xc544a6a9740fULL, 0xc14d568c3ed6ULL, 0xc37b908b133eULL, 0x29599016b43fULL, 0x115f9c0b3ac9ULL, 0x0165aa6c93adULL},
        {0x9a3ba506c1d9ULL, 0x9465176a2327ULL, 0xf0ff92cfca0aULL, 0x3b294ab13755ULL, 0xda1c5070ae93ULL, 0x4cec2045116dULL, 0xf1ceed453092ULL, 0x083383d6ed81ULL},
        {0xc2a6449fecfcULL, 0xd37733f09885ULL, 0xc1424a2b54ccULL, 0x17da9ffd8738ULL, 0xa72732b3fafdULL, 0xe54b6812a0fbULL, 0x23e2ff364f36ULL, 0x0f29c13c6605ULL},
        {0xcc118278f041ULL, 0x2f3204fbe349ULL, 0x5150d487228fULL, 0xc9d325849adeULL, 0x2bd69c15c2dfULL, 0xbc417be443a9ULL, 0x440c1c2c7844ULL, 0x12025184f407ULL},
        {0x65ae6acb057bULL, 0x5140201f587fULL, 0xda491444ef32ULL, 0xfbf995e71270ULL, 0x066072436a42ULL, 0x0f186bb2ccdaULL, 0xc0157408904fULL, 0x13b93c63edf6ULL},
        {0x8622cd141920ULL, 0x3ecaddb4fb91ULL, 0xfb264a4c6442ULL, 0x0beb232927f7ULL, 0x4df6f83a3dc2ULL, 0xd780f38830f9ULL, 0xbbebaeedd424ULL, 0x06cc402dd594ULL},
        {0x761151b23f8fULL, 0x435719b3d41fULL, 0x2cb932a92465ULL, 0x64f436e888c6ULL, 0xa9a1f757c6e4ULL, 0x5b594c81df70ULL, 0x66066933a38dULL, 0x0c6f7f7237b4ULL},
        {0x08747876c8f7ULL, 0xf9cf80f0693cULL, 0xc12422c9850bULL, 0x8e9071dab950ULL, 0x62d61c7baf23ULL, 0xdad57c2389bcULL, 0xa122bc6be2d8ULL, 0x17916987aa14ULL},
        {0xff439c1316fdULL, 0x7571dfa71be3ULL, 0xcd819965243aULL, 0xc7f7f62962f5ULL, 0xaa9af394361cULL, 0xe1c227f432c6ULL, 0xbb34bbc2ee18ULL, 0x0c102cbac531ULL},
        {0x14c97bacbf07ULL, 0xb99192c09976ULL, 0x3fc361f86372ULL, 0x5b8c95fc1435ULL, 0x066c2a87492fULL, 0xbf698711ca2bULL, 0xe0e816178f5bULL, 0x12a6dcd7f0f4ULL}
    };
    static const uint64_t ynum[16][NWORDS] = {
        {0x7ff3e2837267ULL, 0xb958a7672b56ULL, 0x73731d4d9e57ULL, 0xce028fea04bdULL, 0xa30a0b6cd3dfULL, 0x82692693cc31ULL, 0x03107d7b18a6ULL, 0x0d300744d42aULL},
        {0x555fa542493fULL, 0x4874f87899c2ULL, 0x608afe7f53ccULL, 0x5df0608b8f97ULL, 0x3832052b49c8ULL, 0x957dd5a414e0ULL, 0x4555706326a6ULL, 0x0a8dadd9c241ULL},
        {0x42922a5cf63aULL, 0x6e261e7d13d9ULL, 0x088d357e33e3ULL, 0xcf05a27c8456ULL, 0xbd1de7ba50f0ULL, 0x2f8c1fde0000ULL, 0x290583d0c753ULL, 0x13f70bf38bbfULL},
        {0xfd95bfafbdbbULL, 0x5e5417075c57ULL, 0x0b6d28a359a6ULL, 0x3983ceb4f636ULL, 0x9ff6f97e6d53ULL, 0x50192bf7afe1ULL, 0xa257b3468f45ULL, 0x0bb6cde49d8bULL},
        {0x62c7ff8a513fULL, 0x72cacefd590bULL, 0xa800314b4ce3ULL, 0x6bef32ce94b8ULL, 0x84a095713d5fULL, 0xb09821916ddfULL, 0x888d64eace4cULL, 0x0386213c651bULL},
        {0x0a31111bbcddULL, 0xda148982a531ULL, 0xd2e9a14ac0f5ULL, 0xf9ad9cc95423ULL, 0xc095283ee4a7ULL, 0x2e1c9107aa6eULL, 0x1793cf5b1f02ULL, 0x01fddf5aed88ULL},
        {0x72b0d7a7d950ULL, 0x83473a1965a5ULL, 0x7dbde25c2d81ULL, 0xc2fcebe7cb87ULL, 0xd36c769a89b0ULL, 0xe86e9efb05b2ULL, 0xde1fba12961bULL, 0x07eb1b29c1dfULL},
        {0x9572f7c4cd24ULL, 0x7679509193e0ULL, 0x51b5364e9290ULL, 0x8569467e68afULL, 0xa89439f5340fULL, 0x82e44d64a47dULL, 0x5a79f4fa9180ULL, 0x0ad52ba3e669ULL},
        {0x29844e0d5f54ULL, 0x516bb2339114ULL, 0x6e66d03f51a3ULL, 0x3d587e564053ULL, 0xd2a3a9a73482ULL, 0xf1ed5537fa86ULL, 0x7393a90ed5adULL, 0x149c9c326a5eULL},
        {0xbeb03c12921aULL, 0x0a274a17462bULL, 0xebeddc9af5faULL, 0x9a558ebde836ULL, 0xf8f11a4fae46ULL, 0x2b3cdc62649eULL, 0xdacb8100e165ULL, 0x1862bd62c291ULL},
        {0xb8ca89f12c26ULL, 0xa9b9ac4f05c9ULL, 0xfa2c0194160fULL, 0x6a643d5a6879ULL, 0x5bdd8846e19dULL, 0xaf3ff6bf1466ULL, 0x62e5bb1d0d53ULL, 0x12c7e1c3b289ULL},
        {0xbf900b8a3e17ULL, 0x1a9201c4b55eULL, 0x4df4fedc77ecULL, 0x1f07db10ea1aULL, 0xd15dc41a594dULL, 0x334a53910dfbULL, 0x71a4389547f2ULL, 0x02419f981658ULL},
        {0xaf000745fc20ULL, 0x1ea6d0f5b416ULL, 0x06528e563e9dULL, 0x7c763e17763aULL, 0x8ef0159ebbefULL, 0x1f96bb130145ULL, 0x24d28346fe42ULL, 0x0d2d7b829ce3ULL},
        {0x6bb538d64615ULL, 0x951d823a9309ULL, 0x4fa46f2a2619ULL, 0x8f66b3ea5951ULL, 0xe63704f7092fULL, 0x4cf2d9faf563ULL, 0xbf49724b136cULL, 0x046959cfcfd0ULL},
        {0x8d4b6e405346ULL, 0x2c02d58fea74ULL, 0x9b5991e9079cULL, 0x41064965946dULL, 0x31f1d2bbe1eeULL, 0x67a33f1ba067ULL, 0x0e5f07f897e2ULL, 0x101729091921ULL},
        {0xa6c17d985097ULL, 0x1264562a872aULL, 0x5002eecc5316ULL, 0x07afe37afff5ULL, 0x9078e5be6838ULL, 0xdb8acca85475ULL, 0x13b9c4b92d15ULL, 0x106d87d1b51dULL}
    };
    static const uint64_t yden[15][NWORDS] = {
        {0x359d47e52b1cULL, 0x10634d60eb6cULL, 0x5b7e18ef5f8aULL, 0xddfa71a0889dULL, 0x71dcc5fc1323ULL, 0xb70d5c69723eULL, 0x91f152f45700ULL, 0x0a8b981ee476ULL},
        {0x3c4f5535b9fbULL, 0x95dbd911616aULL, 0x65da6f5f0373ULL, 0xf25f4cc5e35cULL, 0xdffea3c62658ULL, 0x235607763e50ULL, 0xfe3e6a33dca5ULL, 0x0fadeff77b6bULL},
        {0xb66df470059cULL, 0xa3d367422be9ULL, 0x2a3724a2c159ULL, 0x115dbe7ad10cULL, 0x4a652ee5884dULL, 0xb8d81af4b663ULL, 0x9c4104fe8bb2ULL, 0x01c2a7a256feULL},
        {0xf8ef3b75a386ULL, 0x76c9073ff27bULL, 0x4e5f898b3674ULL, 0x24482e6b8c2fULL, 0xbbd6fe110806ULL, 0x7631448ac8e0ULL, 0xbfbd59b0c17fULL, 0x11037cd58b3dULL},
        {0x912ea267eec6ULL, 0x5fcdb70031c7ULL, 0xfdb11dbf6f1cULL, 0xd30d4fe3ba86ULL, 0x528fbee9a2a4ULL, 0x6aa9ad9a3caeULL, 0x94fbb1cce69bULL, 0x044393bb632dULL},
        {0xf6efeeb5c7e8ULL, 0xdd72bb55c66eULL, 0x981d9824c289ULL, 0x71b1a4d2f119ULL, 0xc1aafb0919ccULL, 0xd942a628104fULL, 0x72d40e49df01ULL, 0x096c3a097732ULL},
        {0x11eb5fadeff4ULL, 0x885728f09abcULL, 0x734c32dca50aULL, 0xfb1fa3721569ULL, 0x6271ea6506b3ULL, 0x99ce728ec4b7ULL, 0xb6edd466a755ULL, 0x0c81d4645f4cULL},
        {0xf10e5b8be45bULL, 0xb1e879304199ULL, 0xe4ffda64e495ULL, 0xcb353efe9b33ULL, 0xfb24aa6424c6ULL, 0x0a2374659e9eULL, 0x7406f08d3368ULL, 0x0d3378023e4cULL},
        {0xae92ec74d3a5ULL, 0x9fac34977eb4ULL, 0x7687c341b4aaULL, 0x5be603899e90ULL, 0xd9cca75cbdebULL, 0xa96bfa9303bfULL, 0xfdb5564c2935ULL, 0x0ef3c33371e2ULL},
        {0x1fd449f6ac2eULL, 0xb9357a307ee9ULL, 0x1380e5d5bd5cULL, 0x773a8ca5196bULL, 0xa172174ed023ULL, 0xa776aeadd0fdULL, 0x7cff6cb95e0fULL, 0x0d22d5a40cecULL},
        {0xe09285fd8519ULL, 0x3017897bf727ULL, 0x94aedc9d55a8ULL, 0x7549d8bd0578ULL, 0x19613d90d8f8ULL, 0xeb5b490a1784ULL, 0xc49efce95ebdULL, 0x0467ffaef23fULL},
        {0x9e6a7c385f1bULL, 0xeac01c03c176ULL, 0xe3b579bc930dULL, 0x5461c75a23edULL, 0x829e5c230c45ULL, 0x772a53cd6e20ULL, 0x7bff828e0f1eULL, 0x116aefa74912ULL},
        {0x10bf2744c10aULL, 0x3a6a3154101cULL, 0xf602bbf18d05ULL, 0xa0ecf39ef026ULL, 0x9d4996dc5153ULL, 0xd5bd08d3fc00ULL, 0xd73cb9000209ULL, 0x189e5fe4470cULL},
        {0x546ca1575ed2ULL, 0x1d081b557ebdULL, 0xca21e47d5a98ULL, 0x57b2b625b6d4ULL, 0xba04228520ccULL, 0xc2107ff3b0a1ULL, 0x81d698738983ULL, 0x13dddbc4799dULL},
        {0x9f2e39834935ULL, 0xbdb05c210931ULL, 0x6493039e952cULL, 0x55ba77a9a2f7ULL, 0xe3dfc6086467ULL, 0x7d78742efd04ULL, 0x5e0efb95832eULL, 0x0ef9c24eccafULL}
    };
    fp_4x2w xyz, xx, t1, t2, t3, t4, t5, t6, t7, t8, t9, t10;
    fp_4x2w zz14, zz12, zz13, zz0, zz1, zz2, zz3, zz4, zz5, zz6, zz7, zz8, zz9, zz10, zz11;
    int i;
    uint64_t r48[NWORDS];
    const __m512i m0 = VSET(3, 2, 3, 2, 3, 2, 3, 2);
    const __m512i m1 = VSET(5, 4, 5, 4, 5, 4, 5, 4);
    const __m512i m2 = VSET(7, 6, 7, 6, 7, 6, 7, 6);
    const __m512i m3 = VSET(7, 6, 5, 4, 5, 4, 1, 0);
    const __m512i m4 = VSET(1, 0, 1, 0, 3, 2, 1, 0);
    const __m512i m5 = VSET(3, 2, 1, 0, 7, 6, 5, 4);
    const __m512i m6 = VSET(1, 0, 1, 0, 1, 0, 1, 0);
    const __m512i m7 = VSET(5, 4, 7, 6, 3, 2, 1, 0);
    const __m512i m8 = VSET(7, 6, 3, 2, 3, 2, 1, 0);
    const __m512i m9 = VSET(7, 6, 5, 4, 1, 0, 5, 4);

    conv_u64_mont48_to_active_mpi(r48, &p->x);
    set_channel_4x2w(&xyz, r48, 6);
    blend_0x0F_hl(xx, xyz, xyz);
    set_channel_4x2w(&xx, r48, 4);
    set_channel_4x2w(&xx, r48, 2);
    set_channel_4x2w(&xx, r48, 0);

    conv_u64_mont48_to_active_mpi(r48, &p->y);
    set_channel_4x2w(&xyz, r48, 2);
    conv_u64_mont48_to_active_mpi(r48, &p->z);
    set_channel_4x2w(&xyz, r48, 4); // x | z | y | ..

    set_channel_4x2w(t1, r48, 4);
    set_channel_4x2w(t1, xnum[11], 6);
    set_channel_4x2w(t1, ynum[15], 2); // xn11 | z | yn15 | ..
    blend_0x0F_hl(t3, xyz, xx);
    mul_fp_4x2w(t2, t1, t3); // 1. xn=xn11*x | zzp14=z^2 | yn=yn15*x | ..

    perm_var_hl(zz14, t2, m1); // zzp14 | zzp14 | zzp14 | zzp14
    blend_0x0F_hl(t3, zz14, zz14);
    set_channel_4x2w(t3, yden[14], 4);
    set_channel_4x2w(t3, ynum[14], 2);
    set_channel_4x2w(t3, xden[9], 0);
    mul_fp_4x2w(zz13, t3, zz14); // 2. zzp13=zzp14^2 | mapyd14=zzp14*yd14 | mapyn14=zzp14*yn14 | mapxd9=zzp14*xd9

    blend_0x33_hl(t1, t2, xx);  // .. | x | yn | x
    adlr_fp_4x2w(t1, t1, zz13); // .. | yd=x+mapyd14 | yn=yn+mapyn14 | xd=mapxd9+x

    perm_var_hl(zz13, zz13, m2);    // zzp13 | zzp13 | zzp13 | zzp13
    blend_m_hl(t3, zz13, xx, 0x3C); // zzp13 | x | x | zzp13
    blend_0x0F_hl(t4, t1, t1);      // .. | yd | yn | ..
    set_channel_4x2w(t4, yden[13], 6);
    set_channel_4x2w(t4, ynum[13], 0);
    mul_fp_4x2w(t3, t4, t3); // 3. mapyd13=zzp13*yd13 | yd=yd*x | yn=yn*x | mapyn13=zzp13*yn13

    perm_1032_hl(t4, t3);     // .. | mapyd13 | mapyn13 | ..
    adlr_fp_4x2w(t3, t4, t3); // .. | yd=mapyd13+yd | yn=yn+mapyn13 | ..

    blend_m_hl(t3, zz13, t3, 0x3C); // zzp13 | yd | yn | zzp13
    blend_m_hl(t4, zz13, xx, 0x3C); // zzp13 | x | x | zzp13
    blend_m_hl(t4, t4, zz14, 0xC0); // zzp14 | x | x | zzp13
    mul_fp_4x2w(t3, t3, t4);        // 4. zzp12=zzp13*zzp14 | yd=yd*x | yn=yn*x | zzp11=zzp13^2

    perm_var_hl(zz12, t3, m2);
    perm_var_hl(zz11, t3, m6);
    blend_m_hl(t5, zz11, zz12, 0x3C); // zzp11 | zzp12 | zzp12 | zzp11
    blend_0x0F_hl(t6, t4, t4);
    set_channel_4x2w(t6, yden[12], 4);
    set_channel_4x2w(t6, ynum[12], 2); // zzp14 | yd12 | yn12 | zzp13
    mul_fp_4x2w(t5, t5, t6);           // 5. zzp10=zzp11*zzp14 | mapyd12=zzp12*yd12 | mapyn12=zzp12*yn12 | zzp9=zzp11*zzp13

    perm_var_hl(zz10, t5, m2);
    perm_var_hl(zz9, t5, m6);
    adlr_fp_4x2w(t3, t3, t5); // .. | yd=mapyd12+yd | yn=yn+mapyn12 | ..

    blend_m_hl(t3, zz9, t3, 0x3C);
    mul_fp_4x2w(t3, t3, t4); // 6. zzp8=zzp9*zzp14 | yd=yd*x | yn=yn*x | zzp7=zzp13*zzp9

    perm_var_hl(zz8, t3, m2);
    perm_var_hl(zz7, t3, m6);
    blend_m_hl(t5, zz7, zz11, 0x3C); // zzp7 | zzp11 | zzp11 | zzp7
    blend_0x0F_hl(t6, t4, t4);
    set_channel_4x2w(t6, yden[11], 4);
    set_channel_4x2w(t6, ynum[11], 2);
    mul_fp_4x2w(t5, t5, t6); // 7. zzp6=zzp7*zzp14 | mapyd11=zzp11*yd11 | mapyn11=zzp11*yn11 | zzp5=zzp7*zzp13

    perm_var_hl(zz6, t5, m2);
    perm_var_hl(zz5, t5, m6);
    adlr_fp_4x2w(t3, t3, t5); // .. | yd=mapyd11+yd | yn=yn+mapyn11 | ..

    blend_m_hl(t3, zz5, t3, 0x3C);
    mul_fp_4x2w(t3, t3, t4); // 8. zzp4=zzp5*zzp14 | yd=yd*x | yn=yn*x | zzp3=zzp5*zzp13

    perm_var_hl(zz4, t3, m2);
    perm_var_hl(zz3, t3, m6);
    blend_m_hl(t5, zz3, zz10, 0x3C); // zzp3 | zzp10 | zzp10 | zzp3
    blend_0x0F_hl(t6, t4, t4);
    set_channel_4x2w(t6, yden[10], 4);
    set_channel_4x2w(t6, ynum[10], 2);
    mul_fp_4x2w(t5, t5, t6); // 9. zzp2=zzp3*zzp14 | mapyd10=zzp10*yd10 | mapyn10=zzp10*yn10 | zzp1=zzp3*zzp13

    perm_var_hl(zz2, t5, m2);
    perm_var_hl(zz1, t5, m6);
    adlr_fp_4x2w(t3, t3, t5); // .. | yd=mapyd10+yd | yn=yn+mapyn10 | ..

    blend_m_hl(t3, t1, t3, 0x3C);  // .. | yd | yn | xd
    blend_m_hl(t3, t3, zz1, 0xC0); // zzp1 | yd | yn | xd
    blend_m_hl(t5, t4, xx, 0x03);  // zzp14 | x | x | x
    mul_fp_4x2w(t3, t3, t5);       // 10. zzp0=zzp1*zzp14 | yd=yd*x | yn=yn*x | xd=xd*x

    perm_var_hl(zz0, t3, m2);
    blend_m_hl(t4, t4, zz9, 0x3C); // zzp14 | zzp9 | zzp9 | zzp13
    set_channel_4x2w(t5, xnum[10], 6);
    set_channel_4x2w(t5, yden[9], 4);
    set_channel_4x2w(t5, ynum[9], 2);
    set_channel_4x2w(t5, xden[8], 0);
    mul_fp_4x2w(t4, t4, t5); // 11. mapxd10=zzp14*xd10 | mapyd9=zzp9*yd9 | mapyn9=zzp9*yn9 | mapxd8=zzp13*xd8

    blend_m_hl(t3, t3, t2, 0xC0); // xn | yd | yn | xd
    adlr_fp_4x2w(t3, t3, t4);

    mul_fp_4x2w(t3, t3, xx); // 12. xn=xn*x | yd=yd*x | yn=yn*x | xd=xd*x

    blend_m_hl(t4, zz13, zz8, 0x3C);
    blend_m_hl(t4, t4, zz12, 0x03);
    set_channel_4x2w(t5, xnum[9], 6);
    set_channel_4x2w(t5, yden[8], 4);
    set_channel_4x2w(t5, ynum[8], 2);
    set_channel_4x2w(t5, xden[7], 0);
    mul_fp_4x2w(t4, t4, t5); // 13. mapxd9=zzp13*xd9 | mapyd8=zzp8*yd8 | mapyn8=zzp8*yn8 | mapxd7=zzp12*xd7

    adlr_fp_4x2w(t3, t3, t4);

    mul_fp_4x2w(t3, t3, xx); // 14. xn=xn*x | yd=yd*x | yn=yn*x | xd=xd*x

    blend_m_hl(t4, zz12, zz7, 0x3C);
    blend_m_hl(t4, t4, zz11, 0x03);
    set_channel_4x2w(t5, xnum[8], 6);
    set_channel_4x2w(t5, yden[7], 4);
    set_channel_4x2w(t5, ynum[7], 2);
    set_channel_4x2w(t5, xden[6], 0);
    mul_fp_4x2w(t4, t4, t5); // 15. mapxd8=zzp12*xd8 | mapyd7=zzp7*yd7 | mapyn7=zzp7*yn7 | mapxd6=zzp11*xd6

    adlr_fp_4x2w(t3, t3, t4);

    mul_fp_4x2w(t3, t3, xx); // 16. xn=xn*x | yd=yd*x | yn=yn*x | xd=xd*x

    blend_m_hl(t4, zz11, zz6, 0x3C);
    blend_m_hl(t4, t4, zz10, 0x03);
    set_channel_4x2w(t5, xnum[7], 6);
    set_channel_4x2w(t5, yden[6], 4);
    set_channel_4x2w(t5, ynum[6], 2);
    set_channel_4x2w(t5, xden[5], 0);
    mul_fp_4x2w(t4, t4, t5); // 17. mapxd7=zzp11*xd7 | mapyd6=zzp6*yd6 | mapyn6=zzp6*yn6 | mapxd5=zzp10*xd5

    adlr_fp_4x2w(t3, t3, t4);

    mul_fp_4x2w(t3, t3, xx); // 18. xn=xn*x | yd=yd*x | yn=yn*x | xd=xd*x

    blend_m_hl(t4, zz10, zz5, 0x3C);
    blend_m_hl(t4, t4, zz9, 0x03);
    set_channel_4x2w(t5, xnum[6], 6);
    set_channel_4x2w(t5, yden[5], 4);
    set_channel_4x2w(t5, ynum[5], 2);
    set_channel_4x2w(t5, xden[4], 0);
    mul_fp_4x2w(t4, t4, t5); // 19. mapxd6=zzp10*xd6 | mapyd5=zzp5*yd5 | mapyn5=zzp5*yn5 | mapxd4=zzp9*xd4

    adlr_fp_4x2w(t3, t3, t4);

    mul_fp_4x2w(t3, t3, xx); // 20. xn=xn*x | yd=yd*x | yn=yn*x | xd=xd*x

    blend_m_hl(t4, zz9, zz4, 0x3C);
    blend_m_hl(t4, t4, zz8, 0x03);
    set_channel_4x2w(t5, xnum[5], 6);
    set_channel_4x2w(t5, yden[4], 4);
    set_channel_4x2w(t5, ynum[4], 2);
    set_channel_4x2w(t5, xden[3], 0);
    mul_fp_4x2w(t4, t4, t5); // 21. mapxd5=zzp9*xd5 | mapyd4=zzp4*yd4 | mapyn4=zzp4*yn4 | mapxd3=zzp8*xd3

    adlr_fp_4x2w(t3, t3, t4);

    mul_fp_4x2w(t3, t3, xx); // 22. xn=xn*x | yd=yd*x | yn=yn*x | xd=xd*x

    blend_m_hl(t4, zz8, zz3, 0x3C);
    blend_m_hl(t4, t4, zz7, 0x03);
    set_channel_4x2w(t5, xnum[4], 6);
    set_channel_4x2w(t5, yden[3], 4);
    set_channel_4x2w(t5, ynum[3], 2);
    set_channel_4x2w(t5, xden[2], 0);
    mul_fp_4x2w(t4, t4, t5); // 23. mapxd4=zzp8*xd4 | mapyd3=zzp3*yd3 | mapyn3=zzp3*yn3 | mapxd2=zzp7*xd2

    adlr_fp_4x2w(t3, t3, t4);

    mul_fp_4x2w(t3, t3, xx); // 24. xn=xn*x | yd=yd*x | yn=yn*x | xd=xd*x

    blend_m_hl(t4, zz7, zz2, 0x3C);
    blend_0x0F_hl(t4, t4, zz1);
    blend_m_hl(t4, t4, zz6, 0x03); // zzp7 | zzp2 | zzp1 | zzp6
    set_channel_4x2w(t5, xnum[3], 6);
    set_channel_4x2w(t5, yden[2], 4);
    set_channel_4x2w(t5, yden[1], 2);
    set_channel_4x2w(t5, xden[1], 0);
    mul_fp_4x2w(t4, t4, t5); // 25. mapxd3=zzp7*xd3 | mapyd2=zzp2*yd2 | mapyd1=zzp1*yd1 | mapxd1=zzp6*xd1

    adlr_fp_4x2w(t5, t3, t4); // xn=xn+mapxd3 | yd=yd+mapyd2 | .. | xd=xd+mapxd1

    set_channel_4x2w(t5, yden[0], 2);
    blend_m_hl(t6, xx, zz0, 0x0C); // x | x | zzp0 | x
    mul_fp_4x2w(t5, t5, t6);       // 26. xn=xn*x | yd=yd*x | mapyd0=zzp0*yd0 | xd=xd*x

    perm_var_hl(t6, t4, m0);  // .. | mapyd1 | .. | ..
    adlr_fp_4x2w(t6, t5, t6); // .. | yd=yd+mapyd1 | .. | ..

    perm_var_hl(t1, xyz, m7); // z | x | .. | ..
    set_channel_4x2w(t1, ynum[2], 2);
    set_channel_4x2w(t1, xden[0], 0); // z | x | yn2 | xd0
    blend_m_hl(t6, t6, zz14, 0xC0);   // zzp14 | yd | .. | ..
    blend_m_hl(t6, t6, zz5, 0x03);
    blend_m_hl(t6, t6, zz2, 0x0C); // zzp14 | yd | zzp2 | zzp5
    mul_fp_4x2w(t1, t1, t6);       // 27. zt=zzp14*z | yd=yd*x | mapyn2=zzp2*yn2 | mapxd0=zzp5*xd0

    perm_var_hl(t6, t5, m8);      // .. | mapyd0 | .. | xd
    blend_m_hl(t6, t6, t3, 0x0C); // .. | mapyd0 | yn | xd
    adlr_fp_4x2w(t6, t1, t6);     // .. | yd=yd+mapyd0 | yn=yn+mapyn2 | xd=xd+mapxd0

    blend_m_hl(t3, t6, zz6, 0xC0);    // zzp6 | yd | yn | xd
    perm_var_hl(t4, t1, m2);          // .. | zt | .. | ..
    set_channel_4x2w(t4, xnum[2], 6); // xn2 | zt | .. | ..
    blend_m_hl(t4, t4, xx, 0x0C);
    blend_m_hl(t4, t4, zz14, 0x03); // xn2 | zt | x | zzp14
    mul_fp_4x2w(t3, t3, t4);        // 28. mapxn2=zzp6*xn2 | yd=yd*zt | yn=yn*x | xd=xd*zzp14

    adlr_fp_4x2w(t5, t5, t3); // xn=xn+mapxn2 | .. | .. | ..

    perm_var_hl(t2, t3, m6); // .. | xd | .. | xd
    blend_m_hl(t6, t2, xx, 0xC0);
    set_channel_4x2w(t6, ynum[1], 2);
    set_channel_4x2w(t6, ynum[0], 0); // x | xd | yn1 | yn0
    blend_m_hl(t5, t5, t3, 0x30);     // xn | yd | .. | ..
    blend_m_hl(t5, t5, zz1, 0x0C);
    blend_m_hl(t5, t5, zz0, 0x03); // xn | yd | zzp1 | zzp0
    mul_fp_4x2w(t5, t5, t6);       // 29. xn=xn*x | rz=yd*xd | mapyn1=zzp1*yn1 | mapyn0=zzp0*yn0

    adlr_fp_4x2w(t6, t3, t5);         // .. | .. | yn=yn+mapyn1 | ..
    perm_var_hl(t4, t5, m9);          // .. | rz | mapyn0 | rz
    blend_m_hl(t6, t4, t6, 0x0C);     // .. | rz | yn | rz
    blend_m_hl(t1, t6, zz5, 0xC0);    // zzp5 | rz | yn | rz
    set_channel_4x2w(t6, xnum[1], 6); // xn1 | .. | .. | rz
    blend_m_hl(t6, t6, xx, 0x0C);
    blend_m_hl(t6, t6, t3, 0x30); // xn1 | yd | x | rz
    mul_fp_4x2w(t1, t1, t6);      // 30. mapxn1=zzp5*xn1 | rx=rz*yd | yn=yn*x | ry=rz^2

    blend_0x0F_hl(t4, t5, t4); // xn | .. | mapyn0 | ..
    adlr_fp_4x2w(t4, t4, t1);  // xn=xn+mapxn1 | .. | yn=yn+mapyn0 | ..

    blend_m_hl(t4, t4, t1, 0x03);
    set_channel_4x2w(t4, xnum[0], 4); // xn | xn0 | yn | ry
    blend_m_hl(xx, xx, zz4, 0x30);
    blend_m_hl(xx, xx, xyz, 0x0C);
    blend_m_hl(xx, xx, t2, 0x03); // x | zzp4 | y | xd
    mul_fp_4x2w(t4, t4, xx);      // 31. xn=xn*x | mapxn0=zzp4*xn0 | yn=yn*y | ry=ry*xd

    fp_2x2w tt1, tt2;
    fp_4x2to2x2(tt1, tt2, t4);

    perm256_1032_hl(out->xy, tt1);
    add_fp_2x2w(tt1, tt1, out->xy); // xn | xn

    fp_4x2to2x2_h(out->zz, t1);
    perm256_1032_hl(out->zz, out->zz);       // rx | ..
    blend256_0x0F_hl(tt1, tt1, tt2);         // xn | ry
    perm256_1032_hl(out->xy, tt2);           // .. | yn
    blend256_0x0F_hl(tt2, out->zz, out->xy); // rx | yn
    mul_fp_2x2w(out->xy, tt1, tt2);          // 32. rx=rx*xn | ry=ry*yn
    fp_4x2to2x2_h(out->zz, t5);
    perm256_1010_hl(out->zz, out->zz);
}
#ifndef AVXBRIDGE_COMPAT_SHIMS
static const vec384 Aprime_E11 = {
    /* (0x00144698a3b8e9433d693a02c96d4982b0ea985383ee66a8
          d8e8981aefd881ac98936f8da0e0f97f5cf428082d584c1d << 384) % P */
    TO_LIMB_T(0x2f65aa0e9af5aa51), TO_LIMB_T(0x86464c2d1e8416c3),
    TO_LIMB_T(0xb85ce591b7bd31e2), TO_LIMB_T(0x27e11c91b5f24e7c),
    TO_LIMB_T(0x28376eda6bfc1835), TO_LIMB_T(0x155455c3e5071d85)};
void map_to_g1_vec(blst_p1 *out, const vec384 u, const vec384 v)
{
    blst_p1 p;
    pointe1_2x2w p0, otx;

    map_to_isogenous_E1(&p, u);
    if (v != NULL)
    {
        map_to_isogenous_E1(out, v); /* borrow |out|                 */
        blst_p1_add_or_double(&p, &p, out, Aprime_E11);
    }
    isogeny_map_to_e1_vec_v1(&p0, &p); /* sprinkle isogenous powder    */
    pointe1_times_minus_z_vec(&otx, &p0);
    pointe1_dadd_v1(&otx, &otx, &p0);
    vec2x2_to_p1(out, otx.xy, otx.zz);
}

void hash_to_g1_vec(blst_p1 *p, const unsigned char *msg, size_t msg_len,
                    const unsigned char *DST, size_t DST_len, const unsigned char *aug, size_t aug_len)
{
    vec384 u[2];

    hash_to_field(u, 2, aug, aug_len, msg, msg_len, DST, DST_len);
    map_to_g1_vec(p, u[0], u[1]);
}
void encode_to_g1_vec(blst_p1 *p, const unsigned char *msg, size_t msg_len,
                      const unsigned char *DST, size_t DST_len, const unsigned char *aug, size_t aug_len)
{
    vec384 u[1];

    hash_to_field(u, 1, aug, aug_len, msg, msg_len, DST, DST_len);
    map_to_g1_vec(p, u[0], NULL);
}
#endif
static const uint64_t tau48[8] = {0x6c36f3181f22ULL, 0x1054b4571decULL, 0x5286b4b9bb64ULL, 0x25695a2be941ULL, 0x6cbf66c749bcULL, 0x1feb7873982bULL, 0xc0b97d58e1aeULL, 0x062c96300937ULL};
static const uint64_t b48[8] = {0x0000000cfff3ULL, 0xfc34000aaa27ULL, 0x807f53cc0032ULL, 0x478fe97a6b0aULL, 0x7ebee6ba24d7ULL, 0xbf78ab2fb1d3ULL, 0xde7e8ec9733bULL, 0x09d645513d83ULL};

static void sigma(POINTonE13 *out, const POINTonE13 *in)
{
    vec_copy(out->X, in->X, 2 * sizeof(out->X));
    mul_fp(out->Z, in->Z, beta);
}
#if POINTE1_1X_DBLVEC
// group membership testing
bool_t groupcheck_g1_vec(const blst_p1 *p)
{
    blst_p1 tt1, tt2;
    pointe1_2x2w p0, p1, p2;

    p1_to_vec2x2(p0.xy, p0.zz, p);

    pointe1_times_minus_z_vec(&p1, &p0);

    pointe1_times_minus_z_vec(&p2, &p1);
    vec2x2_to_p1(&tt1, p2.xy, p2.zz);
    blst_p1_cneg(&tt1, 1);

    sigma(&tt2, p);
    sigma(&tt2, &tt2);
    return blst_p1_is_equal(&tt1, &tt2);
}
#else
bool_t groupcheck_g1_vec(const blst_p1 *p)
{
    blst_p1 tt1, tt2;
    pointe1_2x2w p0, p1, p2;

    // p1_to_vec2x2(p0.xy, p0.zz, p);

    pointe1_times_minus_z_vec1(&tt2, p);

    pointe1_times_minus_z_vec1(&tt1, &tt2);
    // vec2x2_to_p1(&tt1, p2.xy, p2.zz);
    blst_p1_cneg(&tt1, 1);

    sigma(&tt2, p);
    sigma(&tt2, &tt2);
    return blst_p1_is_equal(&tt1, &tt2);
}
#endif
#ifndef AVXBRIDGE_COMPAT_SHIMS
void sign_in_g1_vec(blst_p1 *sig, const unsigned char *msg, size_t msg_len,
                    const unsigned char *DST, size_t DST_len, const unsigned char *aug, size_t aug_len, const pow256 SK)
{
    blst_p1 t1;
    hash_to_g1_vec(&t1, msg, msg_len, DST, DST_len, aug, aug_len);
    pointe1_sign_vec(sig, &t1, SK);
}
#endif
