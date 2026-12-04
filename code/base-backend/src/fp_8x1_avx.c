#include "fp12_avx.h"


void add_fp_8x1w(fp_8x1w r, const fp_8x1w a, const fp_8x1w b)
{
    const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
    const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
    const __m512i b4 = b[4], b5 = b[5], b6 = b[6], b7 = b[7];
    const __m512i p0 = VSET1(P48[0]), p1 = VSET1(P48[1]), p2 = VSET1(P48[2]);
    const __m512i p3 = VSET1(P48[3]), p4 = VSET1(P48[4]), p5 = VSET1(P48[5]);
    const __m512i p6 = VSET1(P48[6]), p7 = VSET1(P48[7]);
    const __m512i bmask = VSET1(BMASK);
    __m512i r0, r1, r2, r3, r4, r5, r6, r7, smask, t0;

    // r = a + b
    r0 = VADD(a0, b0);
    r1 = VADD(a1, b1);
    r2 = VADD(a2, b2);
    r3 = VADD(a3, b3);
    r4 = VADD(a4, b4);
    r5 = VADD(a5, b5);
    r6 = VADD(a6, b6);
    r7 = VADD(a7, b7);

    // r = r - p
    r0 = VSUB(r0, p0);
    r1 = VSUB(r1, p1);
    r2 = VSUB(r2, p2);
    r3 = VSUB(r3, p3);
    r4 = VSUB(r4, p4);
    r5 = VSUB(r5, p5);
    r6 = VSUB(r6, p6);
    r7 = VSUB(r7, p7);

    // get sign mask
    t0 = VADD(r1, VSRA(r0, BRADIX));
    t0 = VADD(r2, VSRA(t0, BRADIX));
    t0 = VADD(r3, VSRA(t0, BRADIX));
    t0 = VADD(r4, VSRA(t0, BRADIX));
    t0 = VADD(r5, VSRA(t0, BRADIX));
    t0 = VADD(r6, VSRA(t0, BRADIX));
    t0 = VADD(r7, VSRA(t0, BRADIX));

    // if r is non-negative, smask = all-0
    // if r is     negative, smask = all-1
    smask = VSRA(t0, 63);
    // r = r + (p & smask)
    r0 = VADD(r0, VAND(p0, smask));
    r1 = VADD(r1, VAND(p1, smask));
    r2 = VADD(r2, VAND(p2, smask));
    r3 = VADD(r3, VAND(p3, smask));
    r4 = VADD(r4, VAND(p4, smask));
    r5 = VADD(r5, VAND(p5, smask));
    r6 = VADD(r6, VAND(p6, smask));
    r7 = VADD(r7, VAND(p7, smask));

    // carry propagation
    r1 = VADD(r1, VSRA(r0, BRADIX));
    r0 = VAND(r0, bmask);
    r2 = VADD(r2, VSRA(r1, BRADIX));
    r1 = VAND(r1, bmask);
    r3 = VADD(r3, VSRA(r2, BRADIX));
    r2 = VAND(r2, bmask);
    r4 = VADD(r4, VSRA(r3, BRADIX));
    r3 = VAND(r3, bmask);
    r5 = VADD(r5, VSRA(r4, BRADIX));
    r4 = VAND(r4, bmask);
    r6 = VADD(r6, VSRA(r5, BRADIX));
    r5 = VAND(r5, bmask);
    r7 = VADD(r7, VSRA(r6, BRADIX));
    r6 = VAND(r6, bmask);
    r7 = VAND(r7, bmask);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
    r[4] = r4;
    r[5] = r5;
    r[6] = r6;
    r[7] = r7;
}
// add without signmask and carryprop [0,2p)
void adlr_fp_8x1w(fp_8x1w r, const fp_8x1w a, const fp_8x1w b)
{
    const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
    const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
    const __m512i b4 = b[4], b5 = b[5], b6 = b[6], b7 = b[7];

    __m512i r0, r1, r2, r3, r4, r5, r6, r7; //, smask, t0;

    // r = a + b
    r0 = VADD(a0, b0);
    r1 = VADD(a1, b1);
    r2 = VADD(a2, b2);
    r3 = VADD(a3, b3);
    r4 = VADD(a4, b4);
    r5 = VADD(a5, b5);
    r6 = VADD(a6, b6);
    r7 = VADD(a7, b7);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
    r[4] = r4;
    r[5] = r5;
    r[6] = r6;
    r[7] = r7;
}

void sub_fp_8x1w(fp_8x1w r, const fp_8x1w a, const fp_8x1w b)
{
    const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
    const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
    const __m512i b4 = b[4], b5 = b[5], b6 = b[6], b7 = b[7];
    const __m512i p0 = VSET1(P48[0]), p1 = VSET1(P48[1]), p2 = VSET1(P48[2]);
    const __m512i p3 = VSET1(P48[3]), p4 = VSET1(P48[4]), p5 = VSET1(P48[5]);
    const __m512i p6 = VSET1(P48[6]), p7 = VSET1(P48[7]);
    const __m512i bmask = VSET1(BMASK);
    __m512i r0, r1, r2, r3, r4, r5, r6, r7, smask, t0;

    // r = a - b
    r0 = VSUB(a0, b0);
    r1 = VSUB(a1, b1);
    r2 = VSUB(a2, b2);
    r3 = VSUB(a3, b3);
    r4 = VSUB(a4, b4);
    r5 = VSUB(a5, b5);
    r6 = VSUB(a6, b6);
    r7 = VSUB(a7, b7);

    // get sign mask
    t0 = VADD(r1, VSRA(r0, BRADIX));
    t0 = VADD(r2, VSRA(t0, BRADIX));
    t0 = VADD(r3, VSRA(t0, BRADIX));
    t0 = VADD(r4, VSRA(t0, BRADIX));
    t0 = VADD(r5, VSRA(t0, BRADIX));
    t0 = VADD(r6, VSRA(t0, BRADIX));
    t0 = VADD(r7, VSRA(t0, BRADIX));

    // if r is non-negative, smask = all-0
    // if r is     negative, smask = all-1
    smask = VSRA(t0, 63);
    // r = r + (p & smask)
    r0 = VADD(r0, VAND(p0, smask));
    r1 = VADD(r1, VAND(p1, smask));
    r2 = VADD(r2, VAND(p2, smask));
    r3 = VADD(r3, VAND(p3, smask));
    r4 = VADD(r4, VAND(p4, smask));
    r5 = VADD(r5, VAND(p5, smask));
    r6 = VADD(r6, VAND(p6, smask));
    r7 = VADD(r7, VAND(p7, smask));

    // carry propagation
    r1 = VADD(r1, VSRA(r0, BRADIX));
    r0 = VAND(r0, bmask);
    r2 = VADD(r2, VSRA(r1, BRADIX));
    r1 = VAND(r1, bmask);
    r3 = VADD(r3, VSRA(r2, BRADIX));
    r2 = VAND(r2, bmask);
    r4 = VADD(r4, VSRA(r3, BRADIX));
    r3 = VAND(r3, bmask);
    r5 = VADD(r5, VSRA(r4, BRADIX));
    r4 = VAND(r4, bmask);
    r6 = VADD(r6, VSRA(r5, BRADIX));
    r5 = VAND(r5, bmask);
    r7 = VADD(r7, VSRA(r6, BRADIX));
    r6 = VAND(r6, bmask);
    r7 = VAND(r7, bmask);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
    r[4] = r4;
    r[5] = r5;
    r[6] = r6;
    r[7] = r7;
}

void sblr_fp_8x1w(fp_8x1w r, const fp_8x1w a, const fp_8x1w b)
{
    const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
    const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
    const __m512i b4 = b[4], b5 = b[5], b6 = b[6], b7 = b[7];
    const __m512i p0 = VSET1(P48[0]), p1 = VSET1(P48[1]), p2 = VSET1(P48[2]);
    const __m512i p3 = VSET1(P48[3]), p4 = VSET1(P48[4]), p5 = VSET1(P48[5]);
    const __m512i p6 = VSET1(P48[6]), p7 = VSET1(P48[7]);
    const __m512i bmask = VSET1(BMASK);
    __m512i r0, r1, r2, r3, r4, r5, r6, r7, smask, t0;

    // r = a - b
    r0 = VSUB(a0, b0);
    r1 = VSUB(a1, b1);
    r2 = VSUB(a2, b2);
    r3 = VSUB(a3, b3);
    r4 = VSUB(a4, b4);
    r5 = VSUB(a5, b5);
    r6 = VSUB(a6, b6);
    r7 = VSUB(a7, b7);

    r0 = VADD(r0, p0);
    r1 = VADD(r1, p1);
    r2 = VADD(r2, p2);
    r3 = VADD(r3, p3);
    r4 = VADD(r4, p4);
    r5 = VADD(r5, p5);
    r6 = VADD(r6, p6);
    r7 = VADD(r7, p7);

    // carry propagation
    r1 = VADD(r1, VSRA(r0, BRADIX));
    r0 = VAND(r0, bmask);
    r2 = VADD(r2, VSRA(r1, BRADIX));
    r1 = VAND(r1, bmask);
    r3 = VADD(r3, VSRA(r2, BRADIX));
    r2 = VAND(r2, bmask);
    r4 = VADD(r4, VSRA(r3, BRADIX));
    r3 = VAND(r3, bmask);
    r5 = VADD(r5, VSRA(r4, BRADIX));
    r4 = VAND(r4, bmask);
    r6 = VADD(r6, VSRA(r5, BRADIX));
    r5 = VAND(r5, bmask);
    r7 = VADD(r7, VSRA(r6, BRADIX));
    r6 = VAND(r6, bmask);
    r7 = VAND(r7, bmask);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
    r[4] = r4;
    r[5] = r5;
    r[6] = r6;
    r[7] = r7;
}

void s2p_fp_8x1w(fp_8x1w r, const fp_8x1w a, const fp_8x1w b)
{
    const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
    const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
    const __m512i b4 = b[4], b5 = b[5], b6 = b[6], b7 = b[7];
    const __m512i p0 = VSET1(dp48[0]), p1 = VSET1(dp48[1]), p2 = VSET1(dp48[2]);
    const __m512i p3 = VSET1(dp48[3]), p4 = VSET1(dp48[4]), p5 = VSET1(dp48[5]);
    const __m512i p6 = VSET1(dp48[6]), p7 = VSET1(dp48[7]);
    const __m512i bmask = VSET1(BMASK);
    __m512i r0, r1, r2, r3, r4, r5, r6, r7, smask, t0;

    // r = a - b
    r0 = VSUB(a0, b0);
    r1 = VSUB(a1, b1);
    r2 = VSUB(a2, b2);
    r3 = VSUB(a3, b3);
    r4 = VSUB(a4, b4);
    r5 = VSUB(a5, b5);
    r6 = VSUB(a6, b6);
    r7 = VSUB(a7, b7);

    r0 = VADD(r0, p0);
    r1 = VADD(r1, p1);
    r2 = VADD(r2, p2);
    r3 = VADD(r3, p3);
    r4 = VADD(r4, p4);
    r5 = VADD(r5, p5);
    r6 = VADD(r6, p6);
    r7 = VADD(r7, p7);

    // carry propagation
    r1 = VADD(r1, VSRA(r0, BRADIX));
    r0 = VAND(r0, bmask);
    r2 = VADD(r2, VSRA(r1, BRADIX));
    r1 = VAND(r1, bmask);
    r3 = VADD(r3, VSRA(r2, BRADIX));
    r2 = VAND(r2, bmask);
    r4 = VADD(r4, VSRA(r3, BRADIX));
    r3 = VAND(r3, bmask);
    r5 = VADD(r5, VSRA(r4, BRADIX));
    r4 = VAND(r4, bmask);
    r6 = VADD(r6, VSRA(r5, BRADIX));
    r5 = VAND(r5, bmask);
    r7 = VADD(r7, VSRA(r6, BRADIX));
    r6 = VAND(r6, bmask);
    r7 = VAND(r7, bmask);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
    r[4] = r4;
    r[5] = r5;
    r[6] = r6;
    r[7] = r7;
}

void sa_fp_8x1w(fp_8x1w r, const fp_8x1w a, const fp_8x1w b)
{
    const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
    const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
    const __m512i b4 = b[4], b5 = b[5], b6 = b[6], b7 = b[7];
    const __m512i p0 = VSET1(P48[0]), p1 = VSET1(P48[1]), p2 = VSET1(P48[2]);
    const __m512i p3 = VSET1(P48[3]), p4 = VSET1(P48[4]), p5 = VSET1(P48[5]);
    const __m512i p6 = VSET1(P48[6]), p7 = VSET1(P48[7]);
    const __m512i bmask = VSET1(BMASK);
    __m512i r0, r1, r2, r3, r4, r5, r6, r7, smask;
    __m512i t0, t1, t2, t3, t4, t5, t6, t7;

    // r = D1+H1 | D0+H0 | C1+G1 | C0+G0 | B1 | B0 | A1 | A0
    r0 = VMADD(a0, 0x0F, a0, b0);
    r1 = VMADD(a1, 0x0F, a1, b1);
    r2 = VMADD(a2, 0x0F, a2, b2);
    r3 = VMADD(a3, 0x0F, a3, b3);
    r4 = VMADD(a4, 0x0F, a4, b4);
    r5 = VMADD(a5, 0x0F, a5, b5);
    r6 = VMADD(a6, 0x0F, a6, b6);
    r7 = VMADD(a7, 0x0F, a7, b7);

    // t = p | p | p | p | F1 | F0 | E1 | E0
    t0 = VMBLEND(0x0F, b0, p0);
    t1 = VMBLEND(0x0F, b1, p1);
    t2 = VMBLEND(0x0F, b2, p2);
    t3 = VMBLEND(0x0F, b3, p3);
    t4 = VMBLEND(0x0F, b4, p4);
    t5 = VMBLEND(0x0F, b5, p5);
    t6 = VMBLEND(0x0F, b6, p6);
    t7 = VMBLEND(0x0F, b7, p7);

    // r = D1+H1-p | D0+H0-p | C1+G1-p | C0+G0-p | B1-F1 | B0-F0 | A1-E1 | A0-E0
    r0 = VSUB(r0, t0);
    r1 = VSUB(r1, t1);
    r2 = VSUB(r2, t2);
    r3 = VSUB(r3, t3);
    r4 = VSUB(r4, t4);
    r5 = VSUB(r5, t5);
    r6 = VSUB(r6, t6);
    r7 = VSUB(r7, t7);

    // get sign mask
    t0 = VADD(r1, VSRA(r0, BRADIX));
    t0 = VADD(r2, VSRA(t0, BRADIX));
    t0 = VADD(r3, VSRA(t0, BRADIX));
    t0 = VADD(r4, VSRA(t0, BRADIX));
    t0 = VADD(r5, VSRA(t0, BRADIX));
    t0 = VADD(r6, VSRA(t0, BRADIX));
    t0 = VADD(r7, VSRA(t0, BRADIX));

    // if r is non-negative, smask = all-0
    // if r is     negative, smask = all-1
    smask = VSRA(t0, 63);
    // r = r + (p & smask)
    r0 = VADD(r0, VAND(p0, smask));
    r1 = VADD(r1, VAND(p1, smask));
    r2 = VADD(r2, VAND(p2, smask));
    r3 = VADD(r3, VAND(p3, smask));
    r4 = VADD(r4, VAND(p4, smask));
    r5 = VADD(r5, VAND(p5, smask));
    r6 = VADD(r6, VAND(p6, smask));
    r7 = VADD(r7, VAND(p7, smask));

    // carry propagation
    r1 = VADD(r1, VSRA(r0, BRADIX));
    r0 = VAND(r0, bmask);
    r2 = VADD(r2, VSRA(r1, BRADIX));
    r1 = VAND(r1, bmask);
    r3 = VADD(r3, VSRA(r2, BRADIX));
    r2 = VAND(r2, bmask);
    r4 = VADD(r4, VSRA(r3, BRADIX));
    r3 = VAND(r3, bmask);
    r5 = VADD(r5, VSRA(r4, BRADIX));
    r4 = VAND(r4, bmask);
    r6 = VADD(r6, VSRA(r5, BRADIX));
    r5 = VAND(r5, bmask);
    r7 = VADD(r7, VSRA(r6, BRADIX));
    r6 = VAND(r6, bmask);
    r7 = VAND(r7, bmask);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
    r[4] = r4;
    r[5] = r5;
    r[6] = r6;
    r[7] = r7;
}
void mul_fp_8x1w(fp_8x1w r, const fp_8x1w a, const fp_8x1w b)
{
    __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3], a4 = a[4];
    __m512i a5 = a[5], a6 = a[6], a7 = a[7];
    __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3], b4 = b[4];
    __m512i b5 = b[5], b6 = b[6], b7 = b[7];
    __m512i z0 = VZERO, z1 = VZERO, z2 = VZERO, z3 = VZERO, z4 = VZERO;
    __m512i z5 = VZERO, z6 = VZERO, z7 = VZERO, z8 = VZERO, z9 = VZERO;
    __m512i z10 = VZERO, z11 = VZERO, z12 = VZERO, z13 = VZERO, z14 = VZERO;
    __m512i z15 = VZERO;
    __m512i y0 = VZERO, y1 = VZERO, y2 = VZERO, y3 = VZERO;
    __m512i y4 = VZERO, y5 = VZERO, y6 = VZERO, y7 = VZERO;
    __m512i y8 = VZERO, y9 = VZERO, y10 = VZERO, y11 = VZERO;
    __m512i y12 = VZERO, y13 = VZERO, y14 = VZERO;
    __m512i x0 = VZERO, x1 = VZERO, x2 = VZERO, x3 = VZERO;
    __m512i x4 = VZERO, x5 = VZERO, x6 = VZERO, x7 = VZERO;
    __m512i x8 = VZERO, x9 = VZERO, x10 = VZERO, x11 = VZERO;
    __m512i x12 = VZERO, x13 = VZERO, x14 = VZERO;
    __m512i r0, r1, r2, r3, r4, r5, r6, r7, u, smask, t0;
    const __m512i vp0 = VSET1(P48[0]), vp1 = VSET1(P48[1]);
    const __m512i vp2 = VSET1(P48[2]), vp3 = VSET1(P48[3]);
    const __m512i vp4 = VSET1(P48[4]), vp5 = VSET1(P48[5]);
    const __m512i vp6 = VSET1(P48[6]), vp7 = VSET1(P48[7]);

    const __m512i vbmask = VSET1(BMASK), vw = VSET1(MONT_W_R48), zero = VZERO;

    // ---------------------------------------------------------------------------
    // 1st loop of integer multiplication

    z0 = VMACLO(z0, a0, b0);
    x0 = VMACHI(x0, a0, b0);
    x0 = VSHL(x0, BALIGN);

    z1 = VMACLO(x0, a0, b1);
    z1 = VMACLO(z1, a1, b0);
    x1 = VMACHI(x1, a0, b1);
    x1 = VMACHI(x1, a1, b0);
    x1 = VSHL(x1, BALIGN);

    z2 = VMACLO(x1, a0, b2);
    z2 = VMACLO(z2, a1, b1);
    z2 = VMACLO(z2, a2, b0);
    x2 = VMACHI(x2, a0, b2);
    x2 = VMACHI(x2, a1, b1);
    x2 = VMACHI(x2, a2, b0);
    x2 = VSHL(x2, BALIGN);

    z3 = VMACLO(x2, a0, b3);
    z3 = VMACLO(z3, a1, b2);
    z3 = VMACLO(z3, a2, b1);
    z3 = VMACLO(z3, a3, b0);
    x3 = VMACHI(x3, a0, b3);
    x3 = VMACHI(x3, a1, b2);
    x3 = VMACHI(x3, a2, b1);
    x3 = VMACHI(x3, a3, b0);
    x3 = VSHL(x3, BALIGN);

    z4 = VMACLO(x3, a0, b4);
    z4 = VMACLO(z4, a1, b3);
    z4 = VMACLO(z4, a2, b2);
    z4 = VMACLO(z4, a3, b1);
    z4 = VMACLO(z4, a4, b0);
    x4 = VMACHI(x4, a0, b4);
    x4 = VMACHI(x4, a1, b3);
    x4 = VMACHI(x4, a2, b2);
    x4 = VMACHI(x4, a3, b1);
    x4 = VMACHI(x4, a4, b0);
    x4 = VSHL(x4, BALIGN);

    z5 = VMACLO(x4, a0, b5);
    z5 = VMACLO(z5, a1, b4);
    z5 = VMACLO(z5, a2, b3);
    z5 = VMACLO(z5, a3, b2);
    z5 = VMACLO(z5, a4, b1);
    z5 = VMACLO(z5, a5, b0);
    x5 = VMACHI(x5, a0, b5);
    x5 = VMACHI(x5, a1, b4);
    x5 = VMACHI(x5, a2, b3);
    x5 = VMACHI(x5, a3, b2);
    x5 = VMACHI(x5, a4, b1);
    x5 = VMACHI(x5, a5, b0);
    x5 = VSHL(x5, BALIGN);

    z6 = VMACLO(x5, a0, b6);
    z6 = VMACLO(z6, a1, b5);
    z6 = VMACLO(z6, a2, b4);
    z6 = VMACLO(z6, a3, b3);
    z6 = VMACLO(z6, a4, b2);
    z6 = VMACLO(z6, a5, b1);
    z6 = VMACLO(z6, a6, b0);
    x6 = VMACHI(x6, a0, b6);
    x6 = VMACHI(x6, a1, b5);
    x6 = VMACHI(x6, a2, b4);
    x6 = VMACHI(x6, a3, b3);
    x6 = VMACHI(x6, a4, b2);
    x6 = VMACHI(x6, a5, b1);
    x6 = VMACHI(x6, a6, b0);
    x6 = VSHL(x6, BALIGN);

    z7 = VMACLO(x6, a0, b7);
    z7 = VMACLO(z7, a1, b6);
    z7 = VMACLO(z7, a2, b5);
    z7 = VMACLO(z7, a3, b4);
    z7 = VMACLO(z7, a4, b3);
    z7 = VMACLO(z7, a5, b2);
    z7 = VMACLO(z7, a6, b1);
    z7 = VMACLO(z7, a7, b0);
    x7 = VMACHI(x7, a0, b7);
    x7 = VMACHI(x7, a1, b6);
    x7 = VMACHI(x7, a2, b5);
    x7 = VMACHI(x7, a3, b4);
    x7 = VMACHI(x7, a4, b3);
    x7 = VMACHI(x7, a5, b2);
    x7 = VMACHI(x7, a6, b1);
    x7 = VMACHI(x7, a7, b0);
    x7 = VSHL(x7, BALIGN);

    // ---------------------------------------------------------------------------
    // 2nd loop of integer multiplication + Montgomery reduction
    u = VAND(VMACLO(zero, z0, vw), vbmask);
    z0 = VMACLO(z0, u, vp0);
    y0 = VMACHI(y0, u, vp0);
    z1 = VMACLO(z1, u, vp1);
    y1 = VMACHI(y1, u, vp1);
    z2 = VMACLO(z2, u, vp2);
    y2 = VMACHI(y2, u, vp2);
    z3 = VMACLO(z3, u, vp3);
    y3 = VMACHI(y3, u, vp3);
    z4 = VMACLO(z4, u, vp4);
    y4 = VMACHI(y4, u, vp4);
    z5 = VMACLO(z5, u, vp5);
    y5 = VMACHI(y5, u, vp5);
    z6 = VMACLO(z6, u, vp6);
    y6 = VMACHI(y6, u, vp6);
    z7 = VMACLO(z7, u, vp7);
    y7 = VMACHI(y7, u, vp7);
    z1 = VADD(VADD(z1, VSRA(z0, BRADIX)), VSHL(y0, BALIGN));

    z8 = VMACLO(x7, a1, b7);
    z8 = VMACLO(z8, a2, b6);
    z8 = VMACLO(z8, a3, b5);
    z8 = VMACLO(z8, a4, b4);
    z8 = VMACLO(z8, a5, b3);
    z8 = VMACLO(z8, a6, b2);
    z8 = VMACLO(z8, a7, b1);
    x8 = VMACHI(x8, a1, b7);
    x8 = VMACHI(x8, a2, b6);
    x8 = VMACHI(x8, a3, b5);
    x8 = VMACHI(x8, a4, b4);
    x8 = VMACHI(x8, a5, b3);
    x8 = VMACHI(x8, a6, b2);
    x8 = VMACHI(x8, a7, b1);
    x8 = VSHL(x8, BALIGN);

    u = VAND(VMACLO(zero, z1, vw), vbmask);
    z1 = VMACLO(z1, u, vp0);
    z2 = VMACLO(z2, u, vp1);
    z3 = VMACLO(z3, u, vp2);
    z4 = VMACLO(z4, u, vp3);
    z5 = VMACLO(z5, u, vp4);
    z6 = VMACLO(z6, u, vp5);
    z7 = VMACLO(z7, u, vp6);
    z8 = VMACLO(z8, u, vp7);
    y1 = VMACHI(y1, u, vp0);
    y2 = VMACHI(y2, u, vp1);
    y3 = VMACHI(y3, u, vp2);
    y4 = VMACHI(y4, u, vp3);
    y5 = VMACHI(y5, u, vp4);
    y6 = VMACHI(y6, u, vp5);
    y7 = VMACHI(y7, u, vp6);
    y8 = VMACHI(y8, u, vp7);
    z2 = VADD(VADD(z2, VSRA(z1, BRADIX)), VSHL(y1, BALIGN));

    z9 = VMACLO(x8, a2, b7);
    z9 = VMACLO(z9, a3, b6);
    z9 = VMACLO(z9, a4, b5);
    z9 = VMACLO(z9, a5, b4);
    z9 = VMACLO(z9, a6, b3);
    z9 = VMACLO(z9, a7, b2);
    x9 = VMACHI(x9, a2, b7);
    x9 = VMACHI(x9, a3, b6);
    x9 = VMACHI(x9, a4, b5);
    x9 = VMACHI(x9, a5, b4);
    x9 = VMACHI(x9, a6, b3);
    x9 = VMACHI(x9, a7, b2);
    x9 = VSHL(x9, BALIGN);

    u = VAND(VMACLO(zero, z2, vw), vbmask);
    z2 = VMACLO(z2, u, vp0);
    z3 = VMACLO(z3, u, vp1);
    z4 = VMACLO(z4, u, vp2);
    z5 = VMACLO(z5, u, vp3);
    z6 = VMACLO(z6, u, vp4);
    z7 = VMACLO(z7, u, vp5);
    z8 = VMACLO(z8, u, vp6);
    z9 = VMACLO(z9, u, vp7);
    y2 = VMACHI(y2, u, vp0);
    y3 = VMACHI(y3, u, vp1);
    y4 = VMACHI(y4, u, vp2);
    y5 = VMACHI(y5, u, vp3);
    y6 = VMACHI(y6, u, vp4);
    y7 = VMACHI(y7, u, vp5);
    y8 = VMACHI(y8, u, vp6);
    y9 = VMACHI(y9, u, vp7);
    z3 = VADD(VADD(z3, VSRA(z2, BRADIX)), VSHL(y2, BALIGN));

    z10 = VMACLO(x9, a3, b7);
    z10 = VMACLO(z10, a4, b6);
    z10 = VMACLO(z10, a5, b5);
    z10 = VMACLO(z10, a6, b4);
    z10 = VMACLO(z10, a7, b3);
    x10 = VMACHI(x10, a3, b7);
    x10 = VMACHI(x10, a4, b6);
    x10 = VMACHI(x10, a5, b5);
    x10 = VMACHI(x10, a6, b4);
    x10 = VMACHI(x10, a7, b3);
    x10 = VSHL(x10, BALIGN);

    u = VAND(VMACLO(zero, z3, vw), vbmask);
    z3 = VMACLO(z3, u, vp0);
    z4 = VMACLO(z4, u, vp1);
    z5 = VMACLO(z5, u, vp2);
    z6 = VMACLO(z6, u, vp3);
    z7 = VMACLO(z7, u, vp4);
    z8 = VMACLO(z8, u, vp5);
    z9 = VMACLO(z9, u, vp6);
    z10 = VMACLO(z10, u, vp7);
    y3 = VMACHI(y3, u, vp0);
    y4 = VMACHI(y4, u, vp1);
    y5 = VMACHI(y5, u, vp2);
    y6 = VMACHI(y6, u, vp3);
    y7 = VMACHI(y7, u, vp4);
    y8 = VMACHI(y8, u, vp5);
    y9 = VMACHI(y9, u, vp6);
    y10 = VMACHI(y10, u, vp7);
    z4 = VADD(VADD(z4, VSRA(z3, BRADIX)), VSHL(y3, BALIGN));

    z11 = VMACLO(x10, a4, b7);
    z11 = VMACLO(z11, a5, b6);
    z11 = VMACLO(z11, a6, b5);
    z11 = VMACLO(z11, a7, b4);
    x11 = VMACHI(x11, a4, b7);
    x11 = VMACHI(x11, a5, b6);
    x11 = VMACHI(x11, a6, b5);
    x11 = VMACHI(x11, a7, b4);
    x11 = VSHL(x11, BALIGN);

    u = VAND(VMACLO(zero, z4, vw), vbmask);
    z4 = VMACLO(z4, u, vp0);
    z5 = VMACLO(z5, u, vp1);
    z6 = VMACLO(z6, u, vp2);
    z7 = VMACLO(z7, u, vp3);
    z8 = VMACLO(z8, u, vp4);
    z9 = VMACLO(z9, u, vp5);
    z10 = VMACLO(z10, u, vp6);
    z11 = VMACLO(z11, u, vp7);
    y4 = VMACHI(y4, u, vp0);
    y5 = VMACHI(y5, u, vp1);
    y6 = VMACHI(y6, u, vp2);
    y7 = VMACHI(y7, u, vp3);
    y8 = VMACHI(y8, u, vp4);
    y9 = VMACHI(y9, u, vp5);
    y10 = VMACHI(y10, u, vp6);
    y11 = VMACHI(y11, u, vp7);
    z5 = VADD(VADD(z5, VSRA(z4, BRADIX)), VSHL(y4, BALIGN));

    z12 = VMACLO(x11, a5, b7);
    z12 = VMACLO(z12, a6, b6);
    z12 = VMACLO(z12, a7, b5);
    x12 = VMACHI(x12, a5, b7);
    x12 = VMACHI(x12, a6, b6);
    x12 = VMACHI(x12, a7, b5);
    x12 = VSHL(x12, BALIGN);

    u = VAND(VMACLO(zero, z5, vw), vbmask);
    z5 = VMACLO(z5, u, vp0);
    z6 = VMACLO(z6, u, vp1);
    z7 = VMACLO(z7, u, vp2);
    z8 = VMACLO(z8, u, vp3);
    z9 = VMACLO(z9, u, vp4);
    z10 = VMACLO(z10, u, vp5);
    z11 = VMACLO(z11, u, vp6);
    z12 = VMACLO(z12, u, vp7);
    y5 = VMACHI(y5, u, vp0);
    y6 = VMACHI(y6, u, vp1);
    y7 = VMACHI(y7, u, vp2);
    y8 = VMACHI(y8, u, vp3);
    y9 = VMACHI(y9, u, vp4);
    y10 = VMACHI(y10, u, vp5);
    y11 = VMACHI(y11, u, vp6);
    y12 = VMACHI(y12, u, vp7);
    z6 = VADD(VADD(z6, VSRA(z5, BRADIX)), VSHL(y5, BALIGN));

    z13 = VMACLO(x12, a6, b7);
    z13 = VMACLO(z13, a7, b6);
    x13 = VMACHI(x13, a6, b7);
    x13 = VMACHI(x13, a7, b6);
    x13 = VSHL(x13, BALIGN);

    u = VAND(VMACLO(zero, z6, vw), vbmask);
    z6 = VMACLO(z6, u, vp0);
    z7 = VMACLO(z7, u, vp1);
    z8 = VMACLO(z8, u, vp2);
    z9 = VMACLO(z9, u, vp3);
    z10 = VMACLO(z10, u, vp4);
    z11 = VMACLO(z11, u, vp5);
    z12 = VMACLO(z12, u, vp6);
    z13 = VMACLO(z13, u, vp7);
    y6 = VMACHI(y6, u, vp0);
    y7 = VMACHI(y7, u, vp1);
    y8 = VMACHI(y8, u, vp2);
    y9 = VMACHI(y9, u, vp3);
    y10 = VMACHI(y10, u, vp4);
    y11 = VMACHI(y11, u, vp5);
    y12 = VMACHI(y12, u, vp6);
    y13 = VMACHI(y13, u, vp7);
    z7 = VADD(VADD(z7, VSRA(z6, BRADIX)), VSHL(y6, BALIGN));

    z14 = VMACLO(x13, a7, b7);
    x14 = VMACHI(x14, a7, b7);
    x14 = VSHL(x14, BALIGN);
    z15 = x14;

    u = VAND(VMACLO(zero, z7, vw), vbmask);
    z7 = VMACLO(z7, u, vp0);
    z8 = VMACLO(z8, u, vp1);
    z9 = VMACLO(z9, u, vp2);
    z10 = VMACLO(z10, u, vp3);
    z11 = VMACLO(z11, u, vp4);
    z12 = VMACLO(z12, u, vp5);
    z13 = VMACLO(z13, u, vp6);
    z14 = VMACLO(z14, u, vp7);
    y7 = VMACHI(y7, u, vp0);
    y8 = VMACHI(y8, u, vp1);
    y9 = VMACHI(y9, u, vp2);
    y10 = VMACHI(y10, u, vp3);
    y11 = VMACHI(y11, u, vp4);
    y12 = VMACHI(y12, u, vp5);
    y13 = VMACHI(y13, u, vp6);
    y14 = VMACHI(y14, u, vp7);
    z8 = VADD(VADD(z8, VSRA(z7, BRADIX)), VSHL(y7, BALIGN));

    z9 = VADD(z9, VSHL(y8, BALIGN));
    z10 = VADD(z10, VSHL(y9, BALIGN));
    z11 = VADD(z11, VSHL(y10, BALIGN));
    z12 = VADD(z12, VSHL(y11, BALIGN));
    z13 = VADD(z13, VSHL(y12, BALIGN));
    z14 = VADD(z14, VSHL(y13, BALIGN));
    z15 = VADD(z15, VSHL(y14, BALIGN));

    // final subtraction
    r0 = z8;
    r1 = z9;
    r2 = z10;
    r3 = z11;
    r4 = z12;
    r5 = z13;
    r6 = z14;
    r7 = z15;

    // r = r - p
    r0 = VSUB(r0, vp0);
    r1 = VSUB(r1, vp1);
    r2 = VSUB(r2, vp2);
    r3 = VSUB(r3, vp3);
    r4 = VSUB(r4, vp4);
    r5 = VSUB(r5, vp5);
    r6 = VSUB(r6, vp6);
    r7 = VSUB(r7, vp7);

    // get sign mask
    t0 = VADD(r1, VSRA(r0, BRADIX));
    t0 = VADD(r2, VSRA(t0, BRADIX));
    t0 = VADD(r3, VSRA(t0, BRADIX));
    t0 = VADD(r4, VSRA(t0, BRADIX));
    t0 = VADD(r5, VSRA(t0, BRADIX));
    t0 = VADD(r6, VSRA(t0, BRADIX));
    t0 = VADD(r7, VSRA(t0, BRADIX));

    // if r is non-negative, smask = all-0
    // if r is     negative, smask = all-1
    smask = VSRA(t0, 63);
    // r = r + (p & smask)
    r0 = VADD(r0, VAND(vp0, smask));
    r1 = VADD(r1, VAND(vp1, smask));
    r2 = VADD(r2, VAND(vp2, smask));
    r3 = VADD(r3, VAND(vp3, smask));
    r4 = VADD(r4, VAND(vp4, smask));
    r5 = VADD(r5, VAND(vp5, smask));
    r6 = VADD(r6, VAND(vp6, smask));
    r7 = VADD(r7, VAND(vp7, smask));

    // carry propagation
    r1 = VADD(r1, VSRA(r0, BRADIX));
    r0 = VAND(r0, vbmask);
    r2 = VADD(r2, VSRA(r1, BRADIX));
    r1 = VAND(r1, vbmask);
    r3 = VADD(r3, VSRA(r2, BRADIX));
    r2 = VAND(r2, vbmask);
    r4 = VADD(r4, VSRA(r3, BRADIX));
    r3 = VAND(r3, vbmask);
    r5 = VADD(r5, VSRA(r4, BRADIX));
    r4 = VAND(r4, vbmask);
    r6 = VADD(r6, VSRA(r5, BRADIX));
    r5 = VAND(r5, vbmask);
    r7 = VADD(r7, VSRA(r6, BRADIX));
    r6 = VAND(r6, vbmask);
    r7 = VAND(r7, vbmask);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
    r[4] = r4;
    r[5] = r5;
    r[6] = r6;
    r[7] = r7;
}

// Karatsuba (excl. carry prop.)

void mul_fpx2_8x1w_v2(fpx2_8x1w r, const fp_8x1w a, const fp_8x1w b)
{
    const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
    const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
    const __m512i b4 = b[4], b5 = b[5], b6 = b[6], b7 = b[7];
    const __m512i bmask = VSET1(BMASK);
    __m512i ta0, ta1, ta2, ta3;
    __m512i tb0, tb1, tb2, tb3;
    __m512i z0 = VZERO, z1 = VZERO, z2 = VZERO, z3 = VZERO;
    __m512i z4 = VZERO, z5 = VZERO, z6 = VZERO, z7 = VZERO;
    __m512i z8 = VZERO, z9 = VZERO, z10 = VZERO, z11 = VZERO;
    __m512i z12 = VZERO, z13 = VZERO, z14 = VZERO, z15 = VZERO;
    __m512i y0 = VZERO, y1 = VZERO, y2 = VZERO, y3 = VZERO;
    __m512i y4 = VZERO, y5 = VZERO, y6 = VZERO, y7 = VZERO;
    __m512i y8 = VZERO, y9 = VZERO, y10 = VZERO, y11 = VZERO;
    __m512i y12 = VZERO, y13 = VZERO, y14 = VZERO, y15 = VZERO;
    __m512i m0 = VZERO, m1 = VZERO, m2 = VZERO, m3 = VZERO;
    __m512i m4 = VZERO, m5 = VZERO, m6 = VZERO, m7 = VZERO;

    // compute zL(z0-z7) by aL(a0-a3) * bL(b0-b4)

    z0 = VMACLO(z0, a0, b0);
    y0 = VMACHI(y0, a0, b0);
    y0 = VSHL(y0, BALIGN);

    z1 = VMACLO(y0, a0, b1);
    z1 = VMACLO(z1, a1, b0);
    y1 = VMACHI(y1, a0, b1);
    y1 = VMACHI(y1, a1, b0);
    y1 = VSHL(y1, BALIGN);

    z2 = VMACLO(y1, a0, b2);
    z2 = VMACLO(z2, a1, b1);
    z2 = VMACLO(z2, a2, b0);
    y2 = VMACHI(y2, a0, b2);
    y2 = VMACHI(y2, a1, b1);
    y2 = VMACHI(y2, a2, b0);
    y2 = VSHL(y2, BALIGN);

    z3 = VMACLO(y2, a0, b3);
    z3 = VMACLO(z3, a1, b2);
    z3 = VMACLO(z3, a2, b1);
    z3 = VMACLO(z3, a3, b0);
    y3 = VMACHI(y3, a0, b3);
    y3 = VMACHI(y3, a1, b2);
    y3 = VMACHI(y3, a2, b1);
    y3 = VMACHI(y3, a3, b0);
    y3 = VSHL(y3, BALIGN);

    z4 = VMACLO(y3, a1, b3);
    z4 = VMACLO(z4, a2, b2);
    z4 = VMACLO(z4, a3, b1);
    y4 = VMACHI(y4, a1, b3);
    y4 = VMACHI(y4, a2, b2);
    y4 = VMACHI(y4, a3, b1);
    y4 = VSHL(y4, BALIGN);

    z5 = VMACLO(y4, a2, b3);
    z5 = VMACLO(z5, a3, b2);
    y5 = VMACHI(y5, a2, b3);
    y5 = VMACHI(y5, a3, b2);
    y5 = VSHL(y5, BALIGN);

    z6 = VMACLO(y5, a3, b3);
    y6 = VMACHI(y6, a3, b3);
    y6 = VSHL(y6, BALIGN);

    z7 = y6;

    // compute zH(z8-z15) by aH(a4-a7) * bH(b4-b7)

    z8 = VMACLO(z8, a4, b4);
    y8 = VMACHI(y8, a4, b4);
    y8 = VSHL(y8, BALIGN);

    z9 = VMACLO(y8, a4, b5);
    z9 = VMACLO(z9, a5, b4);
    y9 = VMACHI(y9, a4, b5);
    y9 = VMACHI(y9, a5, b4);
    y9 = VSHL(y9, BALIGN);

    z10 = VMACLO(y9, a4, b6);
    z10 = VMACLO(z10, a5, b5);
    z10 = VMACLO(z10, a6, b4);
    y10 = VMACHI(y10, a4, b6);
    y10 = VMACHI(y10, a5, b5);
    y10 = VMACHI(y10, a6, b4);
    y10 = VSHL(y10, BALIGN);

    z11 = VMACLO(y10, a4, b7);
    z11 = VMACLO(z11, a5, b6);
    z11 = VMACLO(z11, a6, b5);
    z11 = VMACLO(z11, a7, b4);
    y11 = VMACHI(y11, a4, b7);
    y11 = VMACHI(y11, a5, b6);
    y11 = VMACHI(y11, a6, b5);
    y11 = VMACHI(y11, a7, b4);
    y11 = VSHL(y11, BALIGN);

    z12 = VMACLO(y11, a5, b7);
    z12 = VMACLO(z12, a6, b6);
    z12 = VMACLO(z12, a7, b5);
    y12 = VMACHI(y12, a5, b7);
    y12 = VMACHI(y12, a6, b6);
    y12 = VMACHI(y12, a7, b5);
    y12 = VSHL(y12, BALIGN);

    z13 = VMACLO(y12, a6, b7);
    z13 = VMACLO(z13, a7, b6);
    y13 = VMACHI(y13, a6, b7);
    y13 = VMACHI(y13, a7, b6);
    y13 = VSHL(y13, BALIGN);

    z14 = VMACLO(y13, a7, b7);
    y14 = VMACHI(y14, a7, b7);
    y14 = VSHL(y14, BALIGN);

    z15 = y14;

    // ta(ta0-ta3) = aL(a0-a3) + aH(a4-a7)
    ta0 = VADD(a0, a4);
    ta1 = VADD(a1, a5);
    ta2 = VADD(a2, a6);
    ta3 = VADD(a3, a7);

    // tb(tb0-tb3) = bL(b0-b3) + bH(b4-b7)
    tb0 = VADD(b0, b4);
    tb1 = VADD(b1, b5);
    tb2 = VADD(b2, b6);
    tb3 = VADD(b3, b7);

    // zM = ta * tb - zL - zH

    y0 = y1 = y2 = y3 = y4 = y5 = y6 = y7 = VZERO;

    m0 = VMACLO(m0, ta0, tb0);
    y0 = VMACHI(y0, ta0, tb0);
    y0 = VSHL(y0, BALIGN);

    m1 = VMACLO(y0, ta0, tb1);
    m1 = VMACLO(m1, ta1, tb0);
    y1 = VMACHI(y1, ta0, tb1);
    y1 = VMACHI(y1, ta1, tb0);
    y1 = VSHL(y1, BALIGN);

    m2 = VMACLO(y1, ta0, tb2);
    m2 = VMACLO(m2, ta1, tb1);
    m2 = VMACLO(m2, ta2, tb0);
    y2 = VMACHI(y2, ta0, tb2);
    y2 = VMACHI(y2, ta1, tb1);
    y2 = VMACHI(y2, ta2, tb0);
    y2 = VSHL(y2, BALIGN);

    m3 = VMACLO(y2, ta0, tb3);
    m3 = VMACLO(m3, ta1, tb2);
    m3 = VMACLO(m3, ta2, tb1);
    m3 = VMACLO(m3, ta3, tb0);
    y3 = VMACHI(y3, ta0, tb3);
    y3 = VMACHI(y3, ta1, tb2);
    y3 = VMACHI(y3, ta2, tb1);
    y3 = VMACHI(y3, ta3, tb0);
    y3 = VSHL(y3, BALIGN);

    m4 = VMACLO(y3, ta1, tb3);
    m4 = VMACLO(m4, ta2, tb2);
    m4 = VMACLO(m4, ta3, tb1);
    y4 = VMACHI(y4, ta1, tb3);
    y4 = VMACHI(y4, ta2, tb2);
    y4 = VMACHI(y4, ta3, tb1);
    y4 = VSHL(y4, BALIGN);

    m5 = VMACLO(y4, ta2, tb3);
    m5 = VMACLO(m5, ta3, tb2);
    y5 = VMACHI(y5, ta2, tb3);
    y5 = VMACHI(y5, ta3, tb2);
    y5 = VSHL(y5, BALIGN);

    m6 = VMACLO(y5, ta3, tb3);
    y6 = VMACHI(y6, ta3, tb3);
    y6 = VSHL(y6, BALIGN);

    m7 = y6;

    m0 = VSUB(m0, VADD(z0, z8));
    m1 = VSUB(m1, VADD(z1, z9));
    m2 = VSUB(m2, VADD(z2, z10));
    m3 = VSUB(m3, VADD(z3, z11));
    m4 = VSUB(m4, VADD(z4, z12));
    m5 = VSUB(m5, VADD(z5, z13));
    m6 = VSUB(m6, VADD(z6, z14));
    m7 = VSUB(m7, VADD(z7, z15));

    // z = z + zM
    z4 = VADD(z4, m0);
    z5 = VADD(z5, m1);
    z6 = VADD(z6, m2);
    z7 = VADD(z7, m3);
    z8 = VADD(z8, m4);
    z9 = VADD(z9, m5);
    z10 = VADD(z10, m6);
    z11 = VADD(z11, m7);

    r[0] = z0;
    r[1] = z1;
    r[2] = z2;
    r[3] = z3;
    r[4] = z4;
    r[5] = z5;
    r[6] = z6;
    r[7] = z7;
    r[8] = z8;
    r[9] = z9;
    r[10] = z10;
    r[11] = z11;
    r[12] = z12;
    r[13] = z13;
    r[14] = z14;
    r[15] = z15;
}

// Montgomery reduction

void redc_fpx2_8x1w(fp_8x1w r, const fpx2_8x1w a)
{
    __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
    __m512i a8 = a[8], a9 = a[9], a10 = a[10], a11 = a[11];
    __m512i a12 = a[12], a13 = a[13], a14 = a[14], a15 = a[15];
    __m512i y0 = VZERO, y1 = VZERO, y2 = VZERO, y3 = VZERO;
    __m512i y4 = VZERO, y5 = VZERO, y6 = VZERO, y7 = VZERO;
    __m512i y8 = VZERO, y9 = VZERO, y10 = VZERO, y11 = VZERO;
    __m512i y12 = VZERO, y13 = VZERO, y14 = VZERO;
    const __m512i p0 = VSET1(P48[0]), p1 = VSET1(P48[1]), p2 = VSET1(P48[2]);
    const __m512i p3 = VSET1(P48[3]), p4 = VSET1(P48[4]), p5 = VSET1(P48[5]);
    const __m512i p6 = VSET1(P48[6]), p7 = VSET1(P48[7]);
    const __m512i bmask = VSET1(BMASK), montw = VSET1(MONT_W_R48), zero = VZERO;
    __m512i r0, r1, r2, r3, r4, r5, r6, r7, smask, u, t0;

    u = VAND(VMACLO(zero, a0, montw), bmask);
    a0 = VMACLO(a0, u, p0);
    a1 = VMACLO(a1, u, p1);
    a2 = VMACLO(a2, u, p2);
    a3 = VMACLO(a3, u, p3);
    a4 = VMACLO(a4, u, p4);
    a5 = VMACLO(a5, u, p5);
    a6 = VMACLO(a6, u, p6);
    a7 = VMACLO(a7, u, p7);
    y0 = VMACHI(y0, u, p0);
    y1 = VMACHI(y1, u, p1);
    y2 = VMACHI(y2, u, p2);
    y3 = VMACHI(y3, u, p3);
    y4 = VMACHI(y4, u, p4);
    y5 = VMACHI(y5, u, p5);
    y6 = VMACHI(y6, u, p6);
    y7 = VMACHI(y7, u, p7);
    a1 = VADD(VADD(a1, VSRA(a0, BRADIX)), VSHL(y0, BALIGN));

    u = VAND(VMACLO(zero, a1, montw), bmask);
    a1 = VMACLO(a1, u, p0);
    a2 = VMACLO(a2, u, p1);
    a3 = VMACLO(a3, u, p2);
    a4 = VMACLO(a4, u, p3);
    a5 = VMACLO(a5, u, p4);
    a6 = VMACLO(a6, u, p5);
    a7 = VMACLO(a7, u, p6);
    a8 = VMACLO(a8, u, p7);
    y1 = VMACHI(y1, u, p0);
    y2 = VMACHI(y2, u, p1);
    y3 = VMACHI(y3, u, p2);
    y4 = VMACHI(y4, u, p3);
    y5 = VMACHI(y5, u, p4);
    y6 = VMACHI(y6, u, p5);
    y7 = VMACHI(y7, u, p6);
    y8 = VMACHI(y8, u, p7);
    a2 = VADD(VADD(a2, VSRA(a1, BRADIX)), VSHL(y1, BALIGN));

    u = VAND(VMACLO(zero, a2, montw), bmask);
    a2 = VMACLO(a2, u, p0);
    a3 = VMACLO(a3, u, p1);
    a4 = VMACLO(a4, u, p2);
    a5 = VMACLO(a5, u, p3);
    a6 = VMACLO(a6, u, p4);
    a7 = VMACLO(a7, u, p5);
    a8 = VMACLO(a8, u, p6);
    a9 = VMACLO(a9, u, p7);
    y2 = VMACHI(y2, u, p0);
    y3 = VMACHI(y3, u, p1);
    y4 = VMACHI(y4, u, p2);
    y5 = VMACHI(y5, u, p3);
    y6 = VMACHI(y6, u, p4);
    y7 = VMACHI(y7, u, p5);
    y8 = VMACHI(y8, u, p6);
    y9 = VMACHI(y9, u, p7);
    a3 = VADD(VADD(a3, VSRA(a2, BRADIX)), VSHL(y2, BALIGN));

    u = VAND(VMACLO(zero, a3, montw), bmask);
    a3 = VMACLO(a3, u, p0);
    a4 = VMACLO(a4, u, p1);
    a5 = VMACLO(a5, u, p2);
    a6 = VMACLO(a6, u, p3);
    a7 = VMACLO(a7, u, p4);
    a8 = VMACLO(a8, u, p5);
    a9 = VMACLO(a9, u, p6);
    a10 = VMACLO(a10, u, p7);
    y3 = VMACHI(y3, u, p0);
    y4 = VMACHI(y4, u, p1);
    y5 = VMACHI(y5, u, p2);
    y6 = VMACHI(y6, u, p3);
    y7 = VMACHI(y7, u, p4);
    y8 = VMACHI(y8, u, p5);
    y9 = VMACHI(y9, u, p6);
    y10 = VMACHI(y10, u, p7);
    a4 = VADD(VADD(a4, VSRA(a3, BRADIX)), VSHL(y3, BALIGN));

    u = VAND(VMACLO(zero, a4, montw), bmask);
    a4 = VMACLO(a4, u, p0);
    a5 = VMACLO(a5, u, p1);
    a6 = VMACLO(a6, u, p2);
    a7 = VMACLO(a7, u, p3);
    a8 = VMACLO(a8, u, p4);
    a9 = VMACLO(a9, u, p5);
    a10 = VMACLO(a10, u, p6);
    a11 = VMACLO(a11, u, p7);
    y4 = VMACHI(y4, u, p0);
    y5 = VMACHI(y5, u, p1);
    y6 = VMACHI(y6, u, p2);
    y7 = VMACHI(y7, u, p3);
    y8 = VMACHI(y8, u, p4);
    y9 = VMACHI(y9, u, p5);
    y10 = VMACHI(y10, u, p6);
    y11 = VMACHI(y11, u, p7);
    a5 = VADD(VADD(a5, VSRA(a4, BRADIX)), VSHL(y4, BALIGN));

    u = VAND(VMACLO(zero, a5, montw), bmask);
    a5 = VMACLO(a5, u, p0);
    a6 = VMACLO(a6, u, p1);
    a7 = VMACLO(a7, u, p2);
    a8 = VMACLO(a8, u, p3);
    a9 = VMACLO(a9, u, p4);
    a10 = VMACLO(a10, u, p5);
    a11 = VMACLO(a11, u, p6);
    a12 = VMACLO(a12, u, p7);
    y5 = VMACHI(y5, u, p0);
    y6 = VMACHI(y6, u, p1);
    y7 = VMACHI(y7, u, p2);
    y8 = VMACHI(y8, u, p3);
    y9 = VMACHI(y9, u, p4);
    y10 = VMACHI(y10, u, p5);
    y11 = VMACHI(y11, u, p6);
    y12 = VMACHI(y12, u, p7);
    a6 = VADD(VADD(a6, VSRA(a5, BRADIX)), VSHL(y5, BALIGN));

    u = VAND(VMACLO(zero, a6, montw), bmask);
    a6 = VMACLO(a6, u, p0);
    a7 = VMACLO(a7, u, p1);
    a8 = VMACLO(a8, u, p2);
    a9 = VMACLO(a9, u, p3);
    a10 = VMACLO(a10, u, p4);
    a11 = VMACLO(a11, u, p5);
    a12 = VMACLO(a12, u, p6);
    a13 = VMACLO(a13, u, p7);
    y6 = VMACHI(y6, u, p0);
    y7 = VMACHI(y7, u, p1);
    y8 = VMACHI(y8, u, p2);
    y9 = VMACHI(y9, u, p3);
    y10 = VMACHI(y10, u, p4);
    y11 = VMACHI(y11, u, p5);
    y12 = VMACHI(y12, u, p6);
    y13 = VMACHI(y13, u, p7);
    a7 = VADD(VADD(a7, VSRA(a6, BRADIX)), VSHL(y6, BALIGN));

    u = VAND(VMACLO(zero, a7, montw), bmask);
    a7 = VMACLO(a7, u, p0);
    a8 = VMACLO(a8, u, p1);
    a9 = VMACLO(a9, u, p2);
    a10 = VMACLO(a10, u, p3);
    a11 = VMACLO(a11, u, p4);
    a12 = VMACLO(a12, u, p5);
    a13 = VMACLO(a13, u, p6);
    a14 = VMACLO(a14, u, p7);
    y7 = VMACHI(y7, u, p0);
    y8 = VMACHI(y8, u, p1);
    y9 = VMACHI(y9, u, p2);
    y10 = VMACHI(y10, u, p3);
    y11 = VMACHI(y11, u, p4);
    y12 = VMACHI(y12, u, p5);
    y13 = VMACHI(y13, u, p6);
    y14 = VMACHI(y14, u, p7);
    a8 = VADD(VADD(a8, VSRA(a7, BRADIX)), VSHL(y7, BALIGN));

    a9 = VADD(a9, VSHL(y8, BALIGN));
    a10 = VADD(a10, VSHL(y9, BALIGN));
    a11 = VADD(a11, VSHL(y10, BALIGN));
    a12 = VADD(a12, VSHL(y11, BALIGN));
    a13 = VADD(a13, VSHL(y12, BALIGN));
    a14 = VADD(a14, VSHL(y13, BALIGN));
    a15 = VADD(a15, VSHL(y14, BALIGN));

    // final subtraction
    r0 = a8;
    r1 = a9;
    r2 = a10;
    r3 = a11;
    r4 = a12;
    r5 = a13;
    r6 = a14;
    r7 = a15;

    // r = r - p
    r0 = VSUB(r0, p0);
    r1 = VSUB(r1, p1);
    r2 = VSUB(r2, p2);
    r3 = VSUB(r3, p3);
    r4 = VSUB(r4, p4);
    r5 = VSUB(r5, p5);
    r6 = VSUB(r6, p6);
    r7 = VSUB(r7, p7);

    // get sign mask
    t0 = VADD(r1, VSRA(r0, BRADIX));
    t0 = VADD(r2, VSRA(t0, BRADIX));
    t0 = VADD(r3, VSRA(t0, BRADIX));
    t0 = VADD(r4, VSRA(t0, BRADIX));
    t0 = VADD(r5, VSRA(t0, BRADIX));
    t0 = VADD(r6, VSRA(t0, BRADIX));
    t0 = VADD(r7, VSRA(t0, BRADIX));

    // if r is non-negative, smask = all-0
    // if r is     negative, smask = all-1
    smask = VSRA(t0, 63);
    // r = r + (p & smask)
    r0 = VADD(r0, VAND(p0, smask));
    r1 = VADD(r1, VAND(p1, smask));
    r2 = VADD(r2, VAND(p2, smask));
    r3 = VADD(r3, VAND(p3, smask));
    r4 = VADD(r4, VAND(p4, smask));
    r5 = VADD(r5, VAND(p5, smask));
    r6 = VADD(r6, VAND(p6, smask));
    r7 = VADD(r7, VAND(p7, smask));

    // carry propagation
    r1 = VADD(r1, VSRA(r0, BRADIX));
    r0 = VAND(r0, bmask);
    r2 = VADD(r2, VSRA(r1, BRADIX));
    r1 = VAND(r1, bmask);
    r3 = VADD(r3, VSRA(r2, BRADIX));
    r2 = VAND(r2, bmask);
    r4 = VADD(r4, VSRA(r3, BRADIX));
    r3 = VAND(r3, bmask);
    r5 = VADD(r5, VSRA(r4, BRADIX));
    r4 = VAND(r4, bmask);
    r6 = VADD(r6, VSRA(r5, BRADIX));
    r5 = VAND(r5, bmask);
    r7 = VADD(r7, VSRA(r6, BRADIX));
    r6 = VAND(r6, bmask);
    r7 = VAND(r7, bmask);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
    r[4] = r4;
    r[5] = r5;
    r[6] = r6;
    r[7] = r7;
}

void sqr_fp_8x1w(fp_8x1w r, const fp_8x1w a)
{
    __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3], a4 = a[4];
    __m512i a5 = a[5], a6 = a[6], a7 = a[7];
    __m512i z0 = VZERO, z1 = VZERO, z2 = VZERO, z3 = VZERO, z4 = VZERO;
    __m512i z5 = VZERO, z6 = VZERO, z7 = VZERO, z8 = VZERO, z9 = VZERO;
    __m512i z10 = VZERO, z11 = VZERO, z12 = VZERO, z13 = VZERO, z14 = VZERO;
    __m512i z15 = VZERO;
    __m512i y0 = VZERO, y1 = VZERO, y2 = VZERO, y3 = VZERO;
    __m512i y4 = VZERO, y5 = VZERO, y6 = VZERO, y7 = VZERO;
    __m512i y8 = VZERO, y9 = VZERO, y10 = VZERO, y11 = VZERO;
    __m512i y12 = VZERO, y13 = VZERO, y14 = VZERO;
    __m512i db0, db1, db2, db3, db4, db5, db6;
    __m512i x0 = VZERO, x1 = VZERO, x2 = VZERO, x3 = VZERO;
    __m512i x4 = VZERO, x5 = VZERO, x6 = VZERO, x7 = VZERO;
    __m512i x8 = VZERO, x9 = VZERO, x10 = VZERO, x11 = VZERO;
    __m512i x12 = VZERO, x13 = VZERO, x14 = VZERO;
    __m512i r0, r1, r2, r3, r4, r5, r6, r7, u, smask, t0;
    const __m512i vp0 = VSET1(P48[0]), vp1 = VSET1(P48[1]);
    const __m512i vp2 = VSET1(P48[2]), vp3 = VSET1(P48[3]);
    const __m512i vp4 = VSET1(P48[4]), vp5 = VSET1(P48[5]);
    const __m512i vp6 = VSET1(P48[6]), vp7 = VSET1(P48[7]);

    const __m512i vbmask = VSET1(BMASK), vw = VSET1(MONT_W_R48), zero = VZERO;

    // ---------------------------------------------------------------------------
    // 1st loop of integer squaring

    z0 = VMACLO(z0, a0, a0);
    y0 = VMACHI(y0, a0, a0);
    y0 = VSHL(y0, BALIGN);

    db0 = VADD(a0, a0);
    z1 = VMACLO(y0, db0, a1);
    y1 = VMACHI(y1, db0, a1);
    y1 = VSHL(y1, BALIGN);

    z2 = VMACLO(y1, db0, a2);
    y2 = VMACHI(y2, db0, a2);
    z2 = VMACLO(z2, a1, a1);
    y2 = VMACHI(y2, a1, a1);
    y2 = VSHL(y2, BALIGN);

    db1 = VADD(a1, a1);
    z3 = VMACLO(y2, db0, a3);
    y3 = VMACHI(y3, db0, a3);
    z3 = VMACLO(z3, db1, a2);
    y3 = VMACHI(y3, db1, a2);
    y3 = VSHL(y3, BALIGN);

    z4 = VMACLO(y3, db0, a4);
    y4 = VMACHI(y4, db0, a4);
    z4 = VMACLO(z4, db1, a3);
    y4 = VMACHI(y4, db1, a3);
    z4 = VMACLO(z4, a2, a2);
    y4 = VMACHI(y4, a2, a2);
    y4 = VSHL(y4, BALIGN);

    db2 = VADD(a2, a2);
    z5 = VMACLO(y4, db0, a5);
    y5 = VMACHI(y5, db0, a5);
    z5 = VMACLO(z5, db1, a4);
    y5 = VMACHI(y5, db1, a4);
    z5 = VMACLO(z5, db2, a3);
    y5 = VMACHI(y5, db2, a3);
    y5 = VSHL(y5, BALIGN);

    z6 = VMACLO(y5, db0, a6);
    y6 = VMACHI(y6, db0, a6);
    z6 = VMACLO(z6, db1, a5);
    y6 = VMACHI(y6, db1, a5);
    z6 = VMACLO(z6, db2, a4);
    y6 = VMACHI(y6, db2, a4);
    z6 = VMACLO(z6, a3, a3);
    y6 = VMACHI(y6, a3, a3);
    y6 = VSHL(y6, BALIGN);

    db3 = VADD(a3, a3);
    z7 = VMACLO(y6, db0, a7);
    y7 = VMACHI(y7, db0, a7);
    z7 = VMACLO(z7, db1, a6);
    y7 = VMACHI(y7, db1, a6);
    z7 = VMACLO(z7, db2, a5);
    y7 = VMACHI(y7, db2, a5);
    z7 = VMACLO(z7, db3, a4);
    y7 = VMACHI(y7, db3, a4);
    y7 = VSHL(y7, BALIGN);

    // ---------------------------------------------------------------------------
    // 2nd loop of integer squaring + Montgomery reduction

    u = VAND(VMACLO(zero, z0, vw), vbmask);
    z0 = VMACLO(z0, u, vp0);
    x0 = VMACHI(x0, u, vp0);
    z1 = VMACLO(z1, u, vp1);
    x1 = VMACHI(x1, u, vp1);
    z2 = VMACLO(z2, u, vp2);
    x2 = VMACHI(x2, u, vp2);
    z3 = VMACLO(z3, u, vp3);
    x3 = VMACHI(x3, u, vp3);
    z4 = VMACLO(z4, u, vp4);
    x4 = VMACHI(x4, u, vp4);
    z5 = VMACLO(z5, u, vp5);
    x5 = VMACHI(x5, u, vp5);
    z6 = VMACLO(z6, u, vp6);
    x6 = VMACHI(x6, u, vp6);
    z7 = VMACLO(z7, u, vp7);
    x7 = VMACHI(x7, u, vp7);
    z1 = VADD(VADD(z1, VSRA(z0, BRADIX)), VSHL(x0, BALIGN));

    z8 = VMACLO(y7, db1, a7);
    y8 = VMACHI(y8, db1, a7);
    z8 = VMACLO(z8, db2, a6);
    y8 = VMACHI(y8, db2, a6);
    z8 = VMACLO(z8, db3, a5);
    y8 = VMACHI(y8, db3, a5);
    z8 = VMACLO(z8, a4, a4);
    y8 = VMACHI(y8, a4, a4);
    y8 = VSHL(y8, BALIGN);

    u = VAND(VMACLO(zero, z1, vw), vbmask);
    z1 = VMACLO(z1, u, vp0);
    z2 = VMACLO(z2, u, vp1);
    z3 = VMACLO(z3, u, vp2);
    z4 = VMACLO(z4, u, vp3);
    z5 = VMACLO(z5, u, vp4);
    z6 = VMACLO(z6, u, vp5);
    z7 = VMACLO(z7, u, vp6);
    z8 = VMACLO(z8, u, vp7);
    x1 = VMACHI(x1, u, vp0);
    x2 = VMACHI(x2, u, vp1);
    x3 = VMACHI(x3, u, vp2);
    x4 = VMACHI(x4, u, vp3);
    x5 = VMACHI(x5, u, vp4);
    x6 = VMACHI(x6, u, vp5);
    x7 = VMACHI(x7, u, vp6);
    x8 = VMACHI(x8, u, vp7);
    z2 = VADD(VADD(z2, VSRA(z1, BRADIX)), VSHL(x1, BALIGN));

    db4 = VADD(a4, a4);
    z9 = VMACLO(y8, db2, a7);
    y9 = VMACHI(y9, db2, a7);
    z9 = VMACLO(z9, db3, a6);
    y9 = VMACHI(y9, db3, a6);
    z9 = VMACLO(z9, db4, a5);
    y9 = VMACHI(y9, db4, a5);
    y9 = VSHL(y9, BALIGN);

    u = VAND(VMACLO(zero, z2, vw), vbmask);
    z2 = VMACLO(z2, u, vp0);
    z3 = VMACLO(z3, u, vp1);
    z4 = VMACLO(z4, u, vp2);
    z5 = VMACLO(z5, u, vp3);
    z6 = VMACLO(z6, u, vp4);
    z7 = VMACLO(z7, u, vp5);
    z8 = VMACLO(z8, u, vp6);
    z9 = VMACLO(z9, u, vp7);
    x2 = VMACHI(x2, u, vp0);
    x3 = VMACHI(x3, u, vp1);
    x4 = VMACHI(x4, u, vp2);
    x5 = VMACHI(x5, u, vp3);
    x6 = VMACHI(x6, u, vp4);
    x7 = VMACHI(x7, u, vp5);
    x8 = VMACHI(x8, u, vp6);
    x9 = VMACHI(x9, u, vp7);
    z3 = VADD(VADD(z3, VSRA(z2, BRADIX)), VSHL(x2, BALIGN));

    z10 = VMACLO(y9, db3, a7);
    y10 = VMACHI(y10, db3, a7);
    z10 = VMACLO(z10, db4, a6);
    y10 = VMACHI(y10, db4, a6);
    z10 = VMACLO(z10, a5, a5);
    y10 = VMACHI(y10, a5, a5);
    y10 = VSHL(y10, BALIGN);

    u = VAND(VMACLO(zero, z3, vw), vbmask);
    z3 = VMACLO(z3, u, vp0);
    z4 = VMACLO(z4, u, vp1);
    z5 = VMACLO(z5, u, vp2);
    z6 = VMACLO(z6, u, vp3);
    z7 = VMACLO(z7, u, vp4);
    z8 = VMACLO(z8, u, vp5);
    z9 = VMACLO(z9, u, vp6);
    z10 = VMACLO(z10, u, vp7);
    x3 = VMACHI(x3, u, vp0);
    x4 = VMACHI(x4, u, vp1);
    x5 = VMACHI(x5, u, vp2);
    x6 = VMACHI(x6, u, vp3);
    x7 = VMACHI(x7, u, vp4);
    x8 = VMACHI(x8, u, vp5);
    x9 = VMACHI(x9, u, vp6);
    x10 = VMACHI(x10, u, vp7);
    z4 = VADD(VADD(z4, VSRA(z3, BRADIX)), VSHL(x3, BALIGN));

    db5 = VADD(a5, a5);
    z11 = VMACLO(y10, db4, a7);
    y11 = VMACHI(y11, db4, a7);
    z11 = VMACLO(z11, db5, a6);
    y11 = VMACHI(y11, db5, a6);
    y11 = VSHL(y11, BALIGN);

    u = VAND(VMACLO(zero, z4, vw), vbmask);
    z4 = VMACLO(z4, u, vp0);
    z5 = VMACLO(z5, u, vp1);
    z6 = VMACLO(z6, u, vp2);
    z7 = VMACLO(z7, u, vp3);
    z8 = VMACLO(z8, u, vp4);
    z9 = VMACLO(z9, u, vp5);
    z10 = VMACLO(z10, u, vp6);
    z11 = VMACLO(z11, u, vp7);
    x4 = VMACHI(x4, u, vp0);
    x5 = VMACHI(x5, u, vp1);
    x6 = VMACHI(x6, u, vp2);
    x7 = VMACHI(x7, u, vp3);
    x8 = VMACHI(x8, u, vp4);
    x9 = VMACHI(x9, u, vp5);
    x10 = VMACHI(x10, u, vp6);
    x11 = VMACHI(x11, u, vp7);
    z5 = VADD(VADD(z5, VSRA(z4, BRADIX)), VSHL(x4, BALIGN));

    z12 = VMACLO(y11, db5, a7);
    y12 = VMACHI(y12, db5, a7);
    z12 = VMACLO(z12, a6, a6);
    y12 = VMACHI(y12, a6, a6);
    y12 = VSHL(y12, BALIGN);

    u = VAND(VMACLO(zero, z5, vw), vbmask);
    z5 = VMACLO(z5, u, vp0);
    z6 = VMACLO(z6, u, vp1);
    z7 = VMACLO(z7, u, vp2);
    z8 = VMACLO(z8, u, vp3);
    z9 = VMACLO(z9, u, vp4);
    z10 = VMACLO(z10, u, vp5);
    z11 = VMACLO(z11, u, vp6);
    z12 = VMACLO(z12, u, vp7);
    x5 = VMACHI(x5, u, vp0);
    x6 = VMACHI(x6, u, vp1);
    x7 = VMACHI(x7, u, vp2);
    x8 = VMACHI(x8, u, vp3);
    x9 = VMACHI(x9, u, vp4);
    x10 = VMACHI(x10, u, vp5);
    x11 = VMACHI(x11, u, vp6);
    x12 = VMACHI(x12, u, vp7);
    z6 = VADD(VADD(z6, VSRA(z5, BRADIX)), VSHL(x5, BALIGN));

    db6 = VADD(a6, a6);
    z13 = VMACLO(y12, db6, a7);
    y13 = VMACHI(y13, db6, a7);
    y13 = VSHL(y13, BALIGN);

    u = VAND(VMACLO(zero, z6, vw), vbmask);
    z6 = VMACLO(z6, u, vp0);
    z7 = VMACLO(z7, u, vp1);
    z8 = VMACLO(z8, u, vp2);
    z9 = VMACLO(z9, u, vp3);
    z10 = VMACLO(z10, u, vp4);
    z11 = VMACLO(z11, u, vp5);
    z12 = VMACLO(z12, u, vp6);
    z13 = VMACLO(z13, u, vp7);
    x6 = VMACHI(x6, u, vp0);
    x7 = VMACHI(x7, u, vp1);
    x8 = VMACHI(x8, u, vp2);
    x9 = VMACHI(x9, u, vp3);
    x10 = VMACHI(x10, u, vp4);
    x11 = VMACHI(x11, u, vp5);
    x12 = VMACHI(x12, u, vp6);
    x13 = VMACHI(x13, u, vp7);
    z7 = VADD(VADD(z7, VSRA(z6, BRADIX)), VSHL(x6, BALIGN));

    z14 = VMACLO(y13, a7, a7);
    z15 = VMACHI(z15, a7, a7);
    z15 = VSHL(z15, BALIGN);

    u = VAND(VMACLO(zero, z7, vw), vbmask);
    z7 = VMACLO(z7, u, vp0);
    z8 = VMACLO(z8, u, vp1);
    z9 = VMACLO(z9, u, vp2);
    z10 = VMACLO(z10, u, vp3);
    z11 = VMACLO(z11, u, vp4);
    z12 = VMACLO(z12, u, vp5);
    z13 = VMACLO(z13, u, vp6);
    z14 = VMACLO(z14, u, vp7);
    x7 = VMACHI(x7, u, vp0);
    x8 = VMACHI(x8, u, vp1);
    x9 = VMACHI(x9, u, vp2);
    x10 = VMACHI(x10, u, vp3);
    x11 = VMACHI(x11, u, vp4);
    x12 = VMACHI(x12, u, vp5);
    x13 = VMACHI(x13, u, vp6);
    x14 = VMACHI(x14, u, vp7);
    z8 = VADD(VADD(z8, VSRA(z7, BRADIX)), VSHL(x7, BALIGN));

    z9 = VADD(z9, VSHL(x8, BALIGN));
    z10 = VADD(z10, VSHL(x9, BALIGN));
    z11 = VADD(z11, VSHL(x10, BALIGN));
    z12 = VADD(z12, VSHL(x11, BALIGN));
    z13 = VADD(z13, VSHL(x12, BALIGN));
    z14 = VADD(z14, VSHL(x13, BALIGN));
    z15 = VADD(z15, VSHL(x14, BALIGN));

    // final subtraction
    r0 = z8;
    r1 = z9;
    r2 = z10;
    r3 = z11;
    r4 = z12;
    r5 = z13;
    r6 = z14;
    r7 = z15;

    // r = r - p
    r0 = VSUB(r0, vp0);
    r1 = VSUB(r1, vp1);
    r2 = VSUB(r2, vp2);
    r3 = VSUB(r3, vp3);
    r4 = VSUB(r4, vp4);
    r5 = VSUB(r5, vp5);
    r6 = VSUB(r6, vp6);
    r7 = VSUB(r7, vp7);

    // get sign mask
    t0 = VADD(r1, VSRA(r0, BRADIX));
    t0 = VADD(r2, VSRA(t0, BRADIX));
    t0 = VADD(r3, VSRA(t0, BRADIX));
    t0 = VADD(r4, VSRA(t0, BRADIX));
    t0 = VADD(r5, VSRA(t0, BRADIX));
    t0 = VADD(r6, VSRA(t0, BRADIX));
    t0 = VADD(r7, VSRA(t0, BRADIX));

    // if r is non-negative, smask = all-0
    // if r is     negative, smask = all-1
    smask = VSRA(t0, 63);
    // r = r + (p & smask)
    r0 = VADD(r0, VAND(vp0, smask));
    r1 = VADD(r1, VAND(vp1, smask));
    r2 = VADD(r2, VAND(vp2, smask));
    r3 = VADD(r3, VAND(vp3, smask));
    r4 = VADD(r4, VAND(vp4, smask));
    r5 = VADD(r5, VAND(vp5, smask));
    r6 = VADD(r6, VAND(vp6, smask));
    r7 = VADD(r7, VAND(vp7, smask));

    // carry propagation
    r1 = VADD(r1, VSRA(r0, BRADIX));
    r0 = VAND(r0, vbmask);
    r2 = VADD(r2, VSRA(r1, BRADIX));
    r1 = VAND(r1, vbmask);
    r3 = VADD(r3, VSRA(r2, BRADIX));
    r2 = VAND(r2, vbmask);
    r4 = VADD(r4, VSRA(r3, BRADIX));
    r3 = VAND(r3, vbmask);
    r5 = VADD(r5, VSRA(r4, BRADIX));
    r4 = VAND(r4, vbmask);
    r6 = VADD(r6, VSRA(r5, BRADIX));
    r5 = VAND(r5, vbmask);
    r7 = VADD(r7, VSRA(r6, BRADIX));
    r6 = VAND(r6, vbmask);
    r7 = VAND(r7, vbmask);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
    r[4] = r4;
    r[5] = r5;
    r[6] = r6;
    r[7] = r7;
}

void sqrlr_fp_8x1w(fp_8x1w r, const fp_8x1w a)
{
    __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3], a4 = a[4];
    __m512i a5 = a[5], a6 = a[6], a7 = a[7];
    __m512i z0 = VZERO, z1 = VZERO, z2 = VZERO, z3 = VZERO, z4 = VZERO;
    __m512i z5 = VZERO, z6 = VZERO, z7 = VZERO, z8 = VZERO, z9 = VZERO;
    __m512i z10 = VZERO, z11 = VZERO, z12 = VZERO, z13 = VZERO, z14 = VZERO;
    __m512i z15 = VZERO;
    __m512i y0 = VZERO, y1 = VZERO, y2 = VZERO, y3 = VZERO;
    __m512i y4 = VZERO, y5 = VZERO, y6 = VZERO, y7 = VZERO;
    __m512i y8 = VZERO, y9 = VZERO, y10 = VZERO, y11 = VZERO;
    __m512i y12 = VZERO, y13 = VZERO, y14 = VZERO;
    __m512i db0, db1, db2, db3, db4, db5, db6;
    __m512i x0 = VZERO, x1 = VZERO, x2 = VZERO, x3 = VZERO;
    __m512i x4 = VZERO, x5 = VZERO, x6 = VZERO, x7 = VZERO;
    __m512i x8 = VZERO, x9 = VZERO, x10 = VZERO, x11 = VZERO;
    __m512i x12 = VZERO, x13 = VZERO, x14 = VZERO;
    __m512i r0, r1, r2, r3, r4, r5, r6, r7, u, smask, t0;
    const __m512i vp0 = VSET1(P48[0]), vp1 = VSET1(P48[1]);
    const __m512i vp2 = VSET1(P48[2]), vp3 = VSET1(P48[3]);
    const __m512i vp4 = VSET1(P48[4]), vp5 = VSET1(P48[5]);
    const __m512i vp6 = VSET1(P48[6]), vp7 = VSET1(P48[7]);

    const __m512i vbmask = VSET1(BMASK), vw = VSET1(MONT_W_R48), zero = VZERO;

    // ---------------------------------------------------------------------------
    // 1st loop of integer squaring

    z0 = VMACLO(z0, a0, a0);
    y0 = VMACHI(y0, a0, a0);
    y0 = VSHL(y0, BALIGN);

    db0 = VADD(a0, a0);
    z1 = VMACLO(y0, db0, a1);
    y1 = VMACHI(y1, db0, a1);
    y1 = VSHL(y1, BALIGN);

    z2 = VMACLO(y1, db0, a2);
    y2 = VMACHI(y2, db0, a2);
    z2 = VMACLO(z2, a1, a1);
    y2 = VMACHI(y2, a1, a1);
    y2 = VSHL(y2, BALIGN);

    db1 = VADD(a1, a1);
    z3 = VMACLO(y2, db0, a3);
    y3 = VMACHI(y3, db0, a3);
    z3 = VMACLO(z3, db1, a2);
    y3 = VMACHI(y3, db1, a2);
    y3 = VSHL(y3, BALIGN);

    z4 = VMACLO(y3, db0, a4);
    y4 = VMACHI(y4, db0, a4);
    z4 = VMACLO(z4, db1, a3);
    y4 = VMACHI(y4, db1, a3);
    z4 = VMACLO(z4, a2, a2);
    y4 = VMACHI(y4, a2, a2);
    y4 = VSHL(y4, BALIGN);

    db2 = VADD(a2, a2);
    z5 = VMACLO(y4, db0, a5);
    y5 = VMACHI(y5, db0, a5);
    z5 = VMACLO(z5, db1, a4);
    y5 = VMACHI(y5, db1, a4);
    z5 = VMACLO(z5, db2, a3);
    y5 = VMACHI(y5, db2, a3);
    y5 = VSHL(y5, BALIGN);

    z6 = VMACLO(y5, db0, a6);
    y6 = VMACHI(y6, db0, a6);
    z6 = VMACLO(z6, db1, a5);
    y6 = VMACHI(y6, db1, a5);
    z6 = VMACLO(z6, db2, a4);
    y6 = VMACHI(y6, db2, a4);
    z6 = VMACLO(z6, a3, a3);
    y6 = VMACHI(y6, a3, a3);
    y6 = VSHL(y6, BALIGN);

    db3 = VADD(a3, a3);
    z7 = VMACLO(y6, db0, a7);
    y7 = VMACHI(y7, db0, a7);
    z7 = VMACLO(z7, db1, a6);
    y7 = VMACHI(y7, db1, a6);
    z7 = VMACLO(z7, db2, a5);
    y7 = VMACHI(y7, db2, a5);
    z7 = VMACLO(z7, db3, a4);
    y7 = VMACHI(y7, db3, a4);
    y7 = VSHL(y7, BALIGN);

    // ---------------------------------------------------------------------------
    // 2nd loop of integer squaring + Montgomery reduction

    u = VAND(VMACLO(zero, z0, vw), vbmask);
    z0 = VMACLO(z0, u, vp0);
    x0 = VMACHI(x0, u, vp0);
    z1 = VMACLO(z1, u, vp1);
    x1 = VMACHI(x1, u, vp1);
    z2 = VMACLO(z2, u, vp2);
    x2 = VMACHI(x2, u, vp2);
    z3 = VMACLO(z3, u, vp3);
    x3 = VMACHI(x3, u, vp3);
    z4 = VMACLO(z4, u, vp4);
    x4 = VMACHI(x4, u, vp4);
    z5 = VMACLO(z5, u, vp5);
    x5 = VMACHI(x5, u, vp5);
    z6 = VMACLO(z6, u, vp6);
    x6 = VMACHI(x6, u, vp6);
    z7 = VMACLO(z7, u, vp7);
    x7 = VMACHI(x7, u, vp7);
    z1 = VADD(VADD(z1, VSRA(z0, BRADIX)), VSHL(x0, BALIGN));

    z8 = VMACLO(y7, db1, a7);
    y8 = VMACHI(y8, db1, a7);
    z8 = VMACLO(z8, db2, a6);
    y8 = VMACHI(y8, db2, a6);
    z8 = VMACLO(z8, db3, a5);
    y8 = VMACHI(y8, db3, a5);
    z8 = VMACLO(z8, a4, a4);
    y8 = VMACHI(y8, a4, a4);
    y8 = VSHL(y8, BALIGN);

    u = VAND(VMACLO(zero, z1, vw), vbmask);
    z1 = VMACLO(z1, u, vp0);
    z2 = VMACLO(z2, u, vp1);
    z3 = VMACLO(z3, u, vp2);
    z4 = VMACLO(z4, u, vp3);
    z5 = VMACLO(z5, u, vp4);
    z6 = VMACLO(z6, u, vp5);
    z7 = VMACLO(z7, u, vp6);
    z8 = VMACLO(z8, u, vp7);
    x1 = VMACHI(x1, u, vp0);
    x2 = VMACHI(x2, u, vp1);
    x3 = VMACHI(x3, u, vp2);
    x4 = VMACHI(x4, u, vp3);
    x5 = VMACHI(x5, u, vp4);
    x6 = VMACHI(x6, u, vp5);
    x7 = VMACHI(x7, u, vp6);
    x8 = VMACHI(x8, u, vp7);
    z2 = VADD(VADD(z2, VSRA(z1, BRADIX)), VSHL(x1, BALIGN));

    db4 = VADD(a4, a4);
    z9 = VMACLO(y8, db2, a7);
    y9 = VMACHI(y9, db2, a7);
    z9 = VMACLO(z9, db3, a6);
    y9 = VMACHI(y9, db3, a6);
    z9 = VMACLO(z9, db4, a5);
    y9 = VMACHI(y9, db4, a5);
    y9 = VSHL(y9, BALIGN);

    u = VAND(VMACLO(zero, z2, vw), vbmask);
    z2 = VMACLO(z2, u, vp0);
    z3 = VMACLO(z3, u, vp1);
    z4 = VMACLO(z4, u, vp2);
    z5 = VMACLO(z5, u, vp3);
    z6 = VMACLO(z6, u, vp4);
    z7 = VMACLO(z7, u, vp5);
    z8 = VMACLO(z8, u, vp6);
    z9 = VMACLO(z9, u, vp7);
    x2 = VMACHI(x2, u, vp0);
    x3 = VMACHI(x3, u, vp1);
    x4 = VMACHI(x4, u, vp2);
    x5 = VMACHI(x5, u, vp3);
    x6 = VMACHI(x6, u, vp4);
    x7 = VMACHI(x7, u, vp5);
    x8 = VMACHI(x8, u, vp6);
    x9 = VMACHI(x9, u, vp7);
    z3 = VADD(VADD(z3, VSRA(z2, BRADIX)), VSHL(x2, BALIGN));

    z10 = VMACLO(y9, db3, a7);
    y10 = VMACHI(y10, db3, a7);
    z10 = VMACLO(z10, db4, a6);
    y10 = VMACHI(y10, db4, a6);
    z10 = VMACLO(z10, a5, a5);
    y10 = VMACHI(y10, a5, a5);
    y10 = VSHL(y10, BALIGN);

    u = VAND(VMACLO(zero, z3, vw), vbmask);
    z3 = VMACLO(z3, u, vp0);
    z4 = VMACLO(z4, u, vp1);
    z5 = VMACLO(z5, u, vp2);
    z6 = VMACLO(z6, u, vp3);
    z7 = VMACLO(z7, u, vp4);
    z8 = VMACLO(z8, u, vp5);
    z9 = VMACLO(z9, u, vp6);
    z10 = VMACLO(z10, u, vp7);
    x3 = VMACHI(x3, u, vp0);
    x4 = VMACHI(x4, u, vp1);
    x5 = VMACHI(x5, u, vp2);
    x6 = VMACHI(x6, u, vp3);
    x7 = VMACHI(x7, u, vp4);
    x8 = VMACHI(x8, u, vp5);
    x9 = VMACHI(x9, u, vp6);
    x10 = VMACHI(x10, u, vp7);
    z4 = VADD(VADD(z4, VSRA(z3, BRADIX)), VSHL(x3, BALIGN));

    db5 = VADD(a5, a5);
    z11 = VMACLO(y10, db4, a7);
    y11 = VMACHI(y11, db4, a7);
    z11 = VMACLO(z11, db5, a6);
    y11 = VMACHI(y11, db5, a6);
    y11 = VSHL(y11, BALIGN);

    u = VAND(VMACLO(zero, z4, vw), vbmask);
    z4 = VMACLO(z4, u, vp0);
    z5 = VMACLO(z5, u, vp1);
    z6 = VMACLO(z6, u, vp2);
    z7 = VMACLO(z7, u, vp3);
    z8 = VMACLO(z8, u, vp4);
    z9 = VMACLO(z9, u, vp5);
    z10 = VMACLO(z10, u, vp6);
    z11 = VMACLO(z11, u, vp7);
    x4 = VMACHI(x4, u, vp0);
    x5 = VMACHI(x5, u, vp1);
    x6 = VMACHI(x6, u, vp2);
    x7 = VMACHI(x7, u, vp3);
    x8 = VMACHI(x8, u, vp4);
    x9 = VMACHI(x9, u, vp5);
    x10 = VMACHI(x10, u, vp6);
    x11 = VMACHI(x11, u, vp7);
    z5 = VADD(VADD(z5, VSRA(z4, BRADIX)), VSHL(x4, BALIGN));

    z12 = VMACLO(y11, db5, a7);
    y12 = VMACHI(y12, db5, a7);
    z12 = VMACLO(z12, a6, a6);
    y12 = VMACHI(y12, a6, a6);
    y12 = VSHL(y12, BALIGN);

    u = VAND(VMACLO(zero, z5, vw), vbmask);
    z5 = VMACLO(z5, u, vp0);
    z6 = VMACLO(z6, u, vp1);
    z7 = VMACLO(z7, u, vp2);
    z8 = VMACLO(z8, u, vp3);
    z9 = VMACLO(z9, u, vp4);
    z10 = VMACLO(z10, u, vp5);
    z11 = VMACLO(z11, u, vp6);
    z12 = VMACLO(z12, u, vp7);
    x5 = VMACHI(x5, u, vp0);
    x6 = VMACHI(x6, u, vp1);
    x7 = VMACHI(x7, u, vp2);
    x8 = VMACHI(x8, u, vp3);
    x9 = VMACHI(x9, u, vp4);
    x10 = VMACHI(x10, u, vp5);
    x11 = VMACHI(x11, u, vp6);
    x12 = VMACHI(x12, u, vp7);
    z6 = VADD(VADD(z6, VSRA(z5, BRADIX)), VSHL(x5, BALIGN));

    db6 = VADD(a6, a6);
    z13 = VMACLO(y12, db6, a7);
    y13 = VMACHI(y13, db6, a7);
    y13 = VSHL(y13, BALIGN);

    u = VAND(VMACLO(zero, z6, vw), vbmask);
    z6 = VMACLO(z6, u, vp0);
    z7 = VMACLO(z7, u, vp1);
    z8 = VMACLO(z8, u, vp2);
    z9 = VMACLO(z9, u, vp3);
    z10 = VMACLO(z10, u, vp4);
    z11 = VMACLO(z11, u, vp5);
    z12 = VMACLO(z12, u, vp6);
    z13 = VMACLO(z13, u, vp7);
    x6 = VMACHI(x6, u, vp0);
    x7 = VMACHI(x7, u, vp1);
    x8 = VMACHI(x8, u, vp2);
    x9 = VMACHI(x9, u, vp3);
    x10 = VMACHI(x10, u, vp4);
    x11 = VMACHI(x11, u, vp5);
    x12 = VMACHI(x12, u, vp6);
    x13 = VMACHI(x13, u, vp7);
    z7 = VADD(VADD(z7, VSRA(z6, BRADIX)), VSHL(x6, BALIGN));

    z14 = VMACLO(y13, a7, a7);
    z15 = VMACHI(z15, a7, a7);
    z15 = VSHL(z15, BALIGN);

    u = VAND(VMACLO(zero, z7, vw), vbmask);
    z7 = VMACLO(z7, u, vp0);
    z8 = VMACLO(z8, u, vp1);
    z9 = VMACLO(z9, u, vp2);
    z10 = VMACLO(z10, u, vp3);
    z11 = VMACLO(z11, u, vp4);
    z12 = VMACLO(z12, u, vp5);
    z13 = VMACLO(z13, u, vp6);
    z14 = VMACLO(z14, u, vp7);
    x7 = VMACHI(x7, u, vp0);
    x8 = VMACHI(x8, u, vp1);
    x9 = VMACHI(x9, u, vp2);
    x10 = VMACHI(x10, u, vp3);
    x11 = VMACHI(x11, u, vp4);
    x12 = VMACHI(x12, u, vp5);
    x13 = VMACHI(x13, u, vp6);
    x14 = VMACHI(x14, u, vp7);
    z8 = VADD(VADD(z8, VSRA(z7, BRADIX)), VSHL(x7, BALIGN));

    z9 = VADD(z9, VSHL(x8, BALIGN));
    z10 = VADD(z10, VSHL(x9, BALIGN));
    z11 = VADD(z11, VSHL(x10, BALIGN));
    z12 = VADD(z12, VSHL(x11, BALIGN));
    z13 = VADD(z13, VSHL(x12, BALIGN));
    z14 = VADD(z14, VSHL(x13, BALIGN));
    z15 = VADD(z15, VSHL(x14, BALIGN));

    // final subtraction
    r0 = z8;
    r1 = z9;
    r2 = z10;
    r3 = z11;
    r4 = z12;
    r5 = z13;
    r6 = z14;
    r7 = z15;

    // r = r - p
    r0 = VSUB(r0, vp0);
    r1 = VSUB(r1, vp1);
    r2 = VSUB(r2, vp2);
    r3 = VSUB(r3, vp3);
    r4 = VSUB(r4, vp4);
    r5 = VSUB(r5, vp5);
    r6 = VSUB(r6, vp6);
    r7 = VSUB(r7, vp7);

    // get sign mask
    t0 = VADD(r1, VSRA(r0, BRADIX));
    t0 = VADD(r2, VSRA(t0, BRADIX));
    t0 = VADD(r3, VSRA(t0, BRADIX));
    t0 = VADD(r4, VSRA(t0, BRADIX));
    t0 = VADD(r5, VSRA(t0, BRADIX));
    t0 = VADD(r6, VSRA(t0, BRADIX));
    t0 = VADD(r7, VSRA(t0, BRADIX));

    // if r is non-negative, smask = all-0
    // if r is     negative, smask = all-1
    smask = VSRA(t0, 63);
    // r = r + (p & smask)
    r0 = VADD(r0, VAND(vp0, smask));
    r1 = VADD(r1, VAND(vp1, smask));
    r2 = VADD(r2, VAND(vp2, smask));
    r3 = VADD(r3, VAND(vp3, smask));
    r4 = VADD(r4, VAND(vp4, smask));
    r5 = VADD(r5, VAND(vp5, smask));
    r6 = VADD(r6, VAND(vp6, smask));
    r7 = VADD(r7, VAND(vp7, smask));

    // carry propagation
    r1 = VADD(r1, VSRA(r0, BRADIX));
    r0 = VAND(r0, vbmask);
    r2 = VADD(r2, VSRA(r1, BRADIX));
    r1 = VAND(r1, vbmask);
    r3 = VADD(r3, VSRA(r2, BRADIX));
    r2 = VAND(r2, vbmask);
    r4 = VADD(r4, VSRA(r3, BRADIX));
    r3 = VAND(r3, vbmask);
    r5 = VADD(r5, VSRA(r4, BRADIX));
    r4 = VAND(r4, vbmask);
    r6 = VADD(r6, VSRA(r5, BRADIX));
    r5 = VAND(r5, vbmask);
    r7 = VADD(r7, VSRA(r6, BRADIX));
    r6 = VAND(r6, vbmask);
    r7 = VAND(r7, vbmask);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
    r[4] = r4;
    r[5] = r5;
    r[6] = r6;
    r[7] = r7;
}