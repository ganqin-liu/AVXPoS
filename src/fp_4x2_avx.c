#include "fp12_avx.h"


void add_fp_4x2w(fp_4x2w r, const fp_4x2w a, const fp_4x2w b)
{
    const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
    const __m512i p0 = VSET(P48[4], P48[0], P48[4], P48[0], P48[4], P48[0], P48[4], P48[0]);
    const __m512i p1 = VSET(P48[5], P48[1], P48[5], P48[1], P48[5], P48[1], P48[5], P48[1]);
    const __m512i p2 = VSET(P48[6], P48[2], P48[6], P48[2], P48[6], P48[2], P48[6], P48[2]);
    const __m512i p3 = VSET(P48[7], P48[3], P48[7], P48[3], P48[7], P48[3], P48[7], P48[3]);
    const __m512i bmask = VSET1(BMASK);
    __m512i r0, r1, r2, r3, smask, t0;

    // r = a + b
    r0 = VADD(a0, b0);
    r1 = VADD(a1, b1);
    r2 = VADD(a2, b2);
    r3 = VADD(a3, b3);

    // r = r - p
    r0 = VSUB(r0, p0);
    r1 = VSUB(r1, p1);
    r2 = VSUB(r2, p2);
    r3 = VSUB(r3, p3);

    // get sign mask
    t0 = VMADD(r1, 0x55, r1, VSRA(r0, BRADIX));
    t0 = VMADD(r2, 0x55, r2, VSRA(t0, BRADIX));
    t0 = VMADD(r3, 0x55, r3, VSRA(t0, BRADIX));
    t0 = VMADD(r0, 0xAA, r0, VZSHUF(0xCCCC, VSRA(t0, BRADIX), 0x4E));
    // t0 = VMADD(r0, 0xAA, r0, VSHUF(VSRA(t0, BRADIX), 0x4E));
    t0 = VMADD(r1, 0xAA, r1, VSRA(t0, BRADIX));
    t0 = VMADD(r2, 0xAA, r2, VSRA(t0, BRADIX));
    t0 = VMADD(r3, 0xAA, r3, VSRA(t0, BRADIX));

    // if r is non-negative, smask = all-0
    // if r is     negative, smask = all-1
    smask = VSRA(t0, 63);
    smask = VSHUF(smask, 0xEE);

    // r = r + (p & smask)
    r0 = VADD(r0, VAND(p0, smask));
    r1 = VADD(r1, VAND(p1, smask));
    r2 = VADD(r2, VAND(p2, smask));
    r3 = VADD(r3, VAND(p3, smask));

    // carry propagation

    r1 = VMADD(r1, 0x55, r1, VSRA(r0, BRADIX));
    r2 = VMADD(r2, 0x55, r2, VSRA(r1, BRADIX));
    r3 = VMADD(r3, 0x55, r3, VSRA(r2, BRADIX));
    r0 = VMADD(r0, 0xAA, r0, VZSHUF(0xCCCC, VSRA(r3, BRADIX), 0x4E));
    // r0 = VMADD(r0, 0xAA, r0, VZPERM(0xAA,VSRA(r3, BRADIX), 0xB1));
    r1 = VMADD(r1, 0xAA, r1, VSRA(r0, BRADIX));
    r0 = VAND(r0, bmask);
    r2 = VMADD(r2, 0xAA, r2, VSRA(r1, BRADIX));
    r1 = VAND(r1, bmask);
    r3 = VMADD(r3, 0xAA, r3, VSRA(r2, BRADIX));
    r2 = VAND(r2, bmask);
    r3 = VAND(r3, bmask);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
}

// add without signmask and carryprop [0,2p)
void adlr_fp_4x2w(fp_4x2w r, const fp_4x2w a, const fp_4x2w b)
{
    const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
    const __m512i p0 = VSET(P48[4], P48[0], P48[4], P48[0], P48[4], P48[0], P48[4], P48[0]);
    const __m512i p1 = VSET(P48[5], P48[1], P48[5], P48[1], P48[5], P48[1], P48[5], P48[1]);
    const __m512i p2 = VSET(P48[6], P48[2], P48[6], P48[2], P48[6], P48[2], P48[6], P48[2]);
    const __m512i p3 = VSET(P48[7], P48[3], P48[7], P48[3], P48[7], P48[3], P48[7], P48[3]);
    const __m512i bmask = VSET1(BMASK);
    __m512i r0, r1, r2, r3, smask, t0;

    // r = a + b
    r0 = VADD(a0, b0);
    r1 = VADD(a1, b1);
    r2 = VADD(a2, b2);
    r3 = VADD(a3, b3);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
}

void sub_fp_4x2w(fp_4x2w r, const fp_4x2w a, const fp_4x2w b)
{
    const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
    const __m512i p0 = VSET(P48[4], P48[0], P48[4], P48[0], P48[4], P48[0], P48[4], P48[0]);
    const __m512i p1 = VSET(P48[5], P48[1], P48[5], P48[1], P48[5], P48[1], P48[5], P48[1]);
    const __m512i p2 = VSET(P48[6], P48[2], P48[6], P48[2], P48[6], P48[2], P48[6], P48[2]);
    const __m512i p3 = VSET(P48[7], P48[3], P48[7], P48[3], P48[7], P48[3], P48[7], P48[3]);
    const __m512i bmask = VSET1(BMASK);
    __m512i r0, r1, r2, r3, smask, t0;

    // r = a - b
    r0 = VSUB(a0, b0);
    r1 = VSUB(a1, b1);
    r2 = VSUB(a2, b2);
    r3 = VSUB(a3, b3);

    // get sign mask
    t0 = VMADD(r1, 0x55, r1, VSRA(r0, BRADIX));
    t0 = VMADD(r2, 0x55, r2, VSRA(t0, BRADIX));
    t0 = VMADD(r3, 0x55, r3, VSRA(t0, BRADIX));
    t0 = VMADD(r0, 0xAA, r0, VZSHUF(0xCCCC, VSRA(t0, BRADIX), 0x4E));
    t0 = VMADD(r1, 0xAA, r1, VSRA(t0, BRADIX));
    t0 = VMADD(r2, 0xAA, r2, VSRA(t0, BRADIX));
    t0 = VMADD(r3, 0xAA, r3, VSRA(t0, BRADIX));

    // if r is non-negative, smask = all-0
    // if r is     negative, smask = all-1
    smask = VSRA(t0, 63);
    smask = VSHUF(smask, 0xEE);

    // r = r + (p & smask)
    r0 = VADD(r0, VAND(p0, smask));
    r1 = VADD(r1, VAND(p1, smask));
    r2 = VADD(r2, VAND(p2, smask));
    r3 = VADD(r3, VAND(p3, smask));

    // carry propagation

    r1 = VMADD(r1, 0x55, r1, VSRA(r0, BRADIX));
    r2 = VMADD(r2, 0x55, r2, VSRA(r1, BRADIX));
    r3 = VMADD(r3, 0x55, r3, VSRA(r2, BRADIX));
    r0 = VMADD(r0, 0xAA, r0, VZSHUF(0xCCCC, VSRA(r3, BRADIX), 0x4E));
    r1 = VMADD(r1, 0xAA, r1, VSRA(r0, BRADIX));
    r0 = VAND(r0, bmask);
    r2 = VMADD(r2, 0xAA, r2, VSRA(r1, BRADIX));
    r1 = VAND(r1, bmask);
    r3 = VMADD(r3, 0xAA, r3, VSRA(r2, BRADIX));
    r2 = VAND(r2, bmask);
    r3 = VAND(r3, bmask);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
}

// sub without signmask [0,2p)
void sblr_fp_4x2w(fp_4x2w r, const fp_4x2w a, const fp_4x2w b)
{
    const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
    const __m512i p0 = VSET(P48[4], P48[0], P48[4], P48[0], P48[4], P48[0], P48[4], P48[0]);
    const __m512i p1 = VSET(P48[5], P48[1], P48[5], P48[1], P48[5], P48[1], P48[5], P48[1]);
    const __m512i p2 = VSET(P48[6], P48[2], P48[6], P48[2], P48[6], P48[2], P48[6], P48[2]);
    const __m512i p3 = VSET(P48[7], P48[3], P48[7], P48[3], P48[7], P48[3], P48[7], P48[3]);
    const __m512i bmask = VSET1(BMASK);
    __m512i r0, r1, r2, r3, smask, t0;

    // r = a - b
    r0 = VSUB(a0, b0);
    r1 = VSUB(a1, b1);
    r2 = VSUB(a2, b2);
    r3 = VSUB(a3, b3);

    // r = r + (p & smask)
    r0 = VADD(r0, p0);
    r1 = VADD(r1, p1);
    r2 = VADD(r2, p2);
    r3 = VADD(r3, p3);

    // carry propagation

    r1 = VMADD(r1, 0x55, r1, VSRA(r0, BRADIX));
    r2 = VMADD(r2, 0x55, r2, VSRA(r1, BRADIX));
    r3 = VMADD(r3, 0x55, r3, VSRA(r2, BRADIX));
    r0 = VMADD(r0, 0xAA, r0, VZSHUF(0xCCCC, VSRA(r3, BRADIX), 0x4E));
    r1 = VMADD(r1, 0xAA, r1, VSRA(r0, BRADIX));
    r0 = VAND(r0, bmask);
    r2 = VMADD(r2, 0xAA, r2, VSRA(r1, BRADIX));
    r1 = VAND(r1, bmask);
    r3 = VMADD(r3, 0xAA, r3, VSRA(r2, BRADIX));
    r2 = VAND(r2, bmask);
    r3 = VAND(r3, bmask);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
}

// sub without signmask [0,3p) add 2p
void s2p_fp_4x2w(fp_4x2w r, const fp_4x2w a, const fp_4x2w b)
{
    const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
    const __m512i p0 = VSET(dp48[4], dp48[0], dp48[4], dp48[0], dp48[4], dp48[0], dp48[4], dp48[0]);
    const __m512i p1 = VSET(dp48[5], dp48[1], dp48[5], dp48[1], dp48[5], dp48[1], dp48[5], dp48[1]);
    const __m512i p2 = VSET(dp48[6], dp48[2], dp48[6], dp48[2], dp48[6], dp48[2], dp48[6], dp48[2]);
    const __m512i p3 = VSET(dp48[7], dp48[3], dp48[7], dp48[3], dp48[7], dp48[3], dp48[7], dp48[3]);
    const __m512i bmask = VSET1(BMASK);
    __m512i r0, r1, r2, r3, smask, t0;

    // r = a - b
    r0 = VSUB(a0, b0);
    r1 = VSUB(a1, b1);
    r2 = VSUB(a2, b2);
    r3 = VSUB(a3, b3);

    // r = r + (p & smask)
    r0 = VADD(r0, p0);
    r1 = VADD(r1, p1);
    r2 = VADD(r2, p2);
    r3 = VADD(r3, p3);

    // carry propagation

    r1 = VMADD(r1, 0x55, r1, VSRA(r0, BRADIX));
    r2 = VMADD(r2, 0x55, r2, VSRA(r1, BRADIX));
    r3 = VMADD(r3, 0x55, r3, VSRA(r2, BRADIX));
    r0 = VMADD(r0, 0xAA, r0, VZSHUF(0xCCCC, VSRA(r3, BRADIX), 0x4E));
    r1 = VMADD(r1, 0xAA, r1, VSRA(r0, BRADIX));
    r0 = VAND(r0, bmask);
    r2 = VMADD(r2, 0xAA, r2, VSRA(r1, BRADIX));
    r1 = VAND(r1, bmask);
    r3 = VMADD(r3, 0xAA, r3, VSRA(r2, BRADIX));
    r2 = VAND(r2, bmask);
    r3 = VAND(r3, bmask);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
}

// sub without signmask [0,4p) add 3p
void s3p_fp_4x2w(fp_4x2w r, const fp_4x2w a, const fp_4x2w b)
{
    const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
    const __m512i p0 = VSET(tp48[4], tp48[0], tp48[4], tp48[0], tp48[4], tp48[0], tp48[4], tp48[0]);
    const __m512i p1 = VSET(tp48[5], tp48[1], tp48[5], tp48[1], tp48[5], tp48[1], tp48[5], tp48[1]);
    const __m512i p2 = VSET(tp48[6], tp48[2], tp48[6], tp48[2], tp48[6], tp48[2], tp48[6], tp48[2]);
    const __m512i p3 = VSET(tp48[7], tp48[3], tp48[7], tp48[3], tp48[7], tp48[3], tp48[7], tp48[3]);
    const __m512i bmask = VSET1(BMASK);
    __m512i r0, r1, r2, r3, smask, t0;

    // r = a - b
    r0 = VSUB(a0, b0);
    r1 = VSUB(a1, b1);
    r2 = VSUB(a2, b2);
    r3 = VSUB(a3, b3);

    // r = r + (p & smask)
    r0 = VADD(r0, p0);
    r1 = VADD(r1, p1);
    r2 = VADD(r2, p2);
    r3 = VADD(r3, p3);

    // carry propagation

    r1 = VMADD(r1, 0x55, r1, VSRA(r0, BRADIX));
    r2 = VMADD(r2, 0x55, r2, VSRA(r1, BRADIX));
    r3 = VMADD(r3, 0x55, r3, VSRA(r2, BRADIX));
    r0 = VMADD(r0, 0xAA, r0, VZSHUF(0xCCCC, VSRA(r3, BRADIX), 0x4E));
    r1 = VMADD(r1, 0xAA, r1, VSRA(r0, BRADIX));
    r0 = VAND(r0, bmask);
    r2 = VMADD(r2, 0xAA, r2, VSRA(r1, BRADIX));
    r1 = VAND(r1, bmask);
    r3 = VMADD(r3, 0xAA, r3, VSRA(r2, BRADIX));
    r2 = VAND(r2, bmask);
    r3 = VAND(r3, bmask);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
}

void mul_fp_4x2w_inter(fp_4x2w r, const fp_4x2w a, const fp_4x2w b)
{
    const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
    __m512i z0 = VZERO, z1 = VZERO, z2 = VZERO, z3 = VZERO;
    __m512i z4 = VZERO, z5 = VZERO, z6 = VZERO, z7 = VZERO;
    __m512i z8 = VZERO, z9 = VZERO, z10 = VZERO, z11 = VZERO;
    __m512i y0 = VZERO, y1 = VZERO, y2 = VZERO, y3 = VZERO;
    __m512i y4 = VZERO, y5 = VZERO, y6 = VZERO, y7 = VZERO;
    __m512i y8 = VZERO, y9 = VZERO, y10 = VZERO, tb;
    const __m512i p0 = VSET(P48[4], P48[0], P48[4], P48[0], P48[4], P48[0], P48[4], P48[0]);
    const __m512i p1 = VSET(P48[5], P48[1], P48[5], P48[1], P48[5], P48[1], P48[5], P48[1]);
    const __m512i p2 = VSET(P48[6], P48[2], P48[6], P48[2], P48[6], P48[2], P48[6], P48[2]);
    const __m512i p3 = VSET(P48[7], P48[3], P48[7], P48[3], P48[7], P48[3], P48[7], P48[3]);
    const __m512i bmask = VSET1(BMASK), montw = VSET1(MONT_W_R48), zero = VZERO;
    __m512i r0, r1, r2, r3, smask, u, t0;

    tb = VSHUF(b0, 0x44);
    z0 = VMACLO(z0, tb, a0);
    z1 = VMACLO(z1, tb, a1);
    z2 = VMACLO(z2, tb, a2);
    z3 = VMACLO(z3, tb, a3);
    y0 = VMACHI(y0, tb, a0);
    y1 = VMACHI(y1, tb, a1);
    y2 = VMACHI(y2, tb, a2);
    y3 = VMACHI(y3, tb, a3);

    tb = VSHUF(b1, 0x44);
    z1 = VMACLO(z1, tb, a0);
    z2 = VMACLO(z2, tb, a1);
    z3 = VMACLO(z3, tb, a2);
    z4 = VMACLO(z4, tb, a3);
    y1 = VMACHI(y1, tb, a0);
    y2 = VMACHI(y2, tb, a1);
    y3 = VMACHI(y3, tb, a2);
    y4 = VMACHI(y4, tb, a3);

    u = VSHUF(VAND(VMACLO(zero, z0, montw), bmask), 0x44);
    z0 = VMACLO(z0, u, p0);
    z1 = VMACLO(z1, u, p1);
    z2 = VMACLO(z2, u, p2);
    z3 = VMACLO(z3, u, p3);
    y0 = VMACHI(y0, u, p0);
    y1 = VMACHI(y1, u, p1);
    y2 = VMACHI(y2, u, p2);
    y3 = VMACHI(y3, u, p3);
    z4 = VMADD(z4, 0x55, z4, VSHUF(z0, 0x4E));
    z1 = VMADD(z1, 0x55, z1, VSRA(z0, BRADIX));
    z1 = VADD(z1, VSHL(y0, BALIGN));

    tb = VSHUF(b2, 0x44);
    z2 = VMACLO(z2, tb, a0);
    z3 = VMACLO(z3, tb, a1);
    z4 = VMACLO(z4, tb, a2);
    z5 = VMACLO(z5, tb, a3);
    y2 = VMACHI(y2, tb, a0);
    y3 = VMACHI(y3, tb, a1);
    y4 = VMACHI(y4, tb, a2);
    y5 = VMACHI(y5, tb, a3);

    u = VSHUF(VAND(VMACLO(zero, z1, montw), bmask), 0x44);
    z1 = VMACLO(z1, u, p0);
    z2 = VMACLO(z2, u, p1);
    z3 = VMACLO(z3, u, p2);
    z4 = VMACLO(z4, u, p3);
    y1 = VMACHI(y1, u, p0);
    y2 = VMACHI(y2, u, p1);
    y3 = VMACHI(y3, u, p2);
    y4 = VMACHI(y4, u, p3);
    z5 = VMADD(z5, 0x55, z5, VSHUF(z1, 0x4E));
    z2 = VMADD(z2, 0x55, z2, VSRA(z1, BRADIX));
    z2 = VADD(z2, VSHL(y1, BALIGN));

    tb = VSHUF(b3, 0x44);
    z3 = VMACLO(z3, tb, a0);
    z4 = VMACLO(z4, tb, a1);
    z5 = VMACLO(z5, tb, a2);
    z6 = VMACLO(z6, tb, a3);
    y3 = VMACHI(y3, tb, a0);
    y4 = VMACHI(y4, tb, a1);
    y5 = VMACHI(y5, tb, a2);
    y6 = VMACHI(y6, tb, a3);

    u = VSHUF(VAND(VMACLO(zero, z2, montw), bmask), 0x44);
    z2 = VMACLO(z2, u, p0);
    z3 = VMACLO(z3, u, p1);
    z4 = VMACLO(z4, u, p2);
    z5 = VMACLO(z5, u, p3);
    y2 = VMACHI(y2, u, p0);
    y3 = VMACHI(y3, u, p1);
    y4 = VMACHI(y4, u, p2);
    y5 = VMACHI(y5, u, p3);
    z6 = VMADD(z6, 0x55, z6, VSHUF(z2, 0x4E));
    z3 = VMADD(z3, 0x55, z3, VSRA(z2, BRADIX));
    z3 = VADD(z3, VSHL(y2, BALIGN));

    tb = VSHUF(b0, 0xEE);
    z4 = VMACLO(z4, tb, a0);
    z5 = VMACLO(z5, tb, a1);
    z6 = VMACLO(z6, tb, a2);
    z7 = VMACLO(z7, tb, a3);
    y4 = VMACHI(y4, tb, a0);
    y5 = VMACHI(y5, tb, a1);
    y6 = VMACHI(y6, tb, a2);
    y7 = VMACHI(y7, tb, a3);

    u = VSHUF(VAND(VMACLO(zero, z3, montw), bmask), 0x44);
    z3 = VMACLO(z3, u, p0);
    z4 = VMACLO(z4, u, p1);
    z5 = VMACLO(z5, u, p2);
    z6 = VMACLO(z6, u, p3);
    y3 = VMACHI(y3, u, p0);
    y4 = VMACHI(y4, u, p1);
    y5 = VMACHI(y5, u, p2);
    y6 = VMACHI(y6, u, p3);
    z7 = VMADD(z7, 0x55, z7, VSHUF(z3, 0x4E));
    z4 = VMADD(z4, 0x55, z4, VSRA(z3, BRADIX));
    z4 = VADD(z4, VSHL(y3, BALIGN));

    tb = VSHUF(b1, 0xEE);
    z5 = VMACLO(z5, tb, a0);
    z6 = VMACLO(z6, tb, a1);
    z7 = VMACLO(z7, tb, a2);
    z8 = VMACLO(z8, tb, a3);
    y5 = VMACHI(y5, tb, a0);
    y6 = VMACHI(y6, tb, a1);
    y7 = VMACHI(y7, tb, a2);
    y8 = VMACHI(y8, tb, a3);

    u = VSHUF(VAND(VMACLO(zero, z4, montw), bmask), 0x44);
    z4 = VMACLO(z4, u, p0);
    z5 = VMACLO(z5, u, p1);
    z6 = VMACLO(z6, u, p2);
    z7 = VMACLO(z7, u, p3);
    y4 = VMACHI(y4, u, p0);
    y5 = VMACHI(y5, u, p1);
    y6 = VMACHI(y6, u, p2);
    y7 = VMACHI(y7, u, p3);
    z8 = VMADD(z8, 0x55, z8, VSHUF(z4, 0x4E));
    z5 = VMADD(z5, 0x55, z5, VSRA(z4, BRADIX));
    z5 = VADD(z5, VSHL(y4, BALIGN));

    tb = VSHUF(b2, 0xEE);
    z6 = VMACLO(z6, tb, a0);
    z7 = VMACLO(z7, tb, a1);
    z8 = VMACLO(z8, tb, a2);
    z9 = VMACLO(z9, tb, a3);
    y6 = VMACHI(y6, tb, a0);
    y7 = VMACHI(y7, tb, a1);
    y8 = VMACHI(y8, tb, a2);
    y9 = VMACHI(y9, tb, a3);

    u = VSHUF(VAND(VMACLO(zero, z5, montw), bmask), 0x44);
    z5 = VMACLO(z5, u, p0);
    z6 = VMACLO(z6, u, p1);
    z7 = VMACLO(z7, u, p2);
    z8 = VMACLO(z8, u, p3);
    y5 = VMACHI(y5, u, p0);
    y6 = VMACHI(y6, u, p1);
    y7 = VMACHI(y7, u, p2);
    y8 = VMACHI(y8, u, p3);
    z9 = VMADD(z9, 0x55, z9, VSHUF(z5, 0x4E));
    z6 = VMADD(z6, 0x55, z6, VSRA(z5, BRADIX));
    z6 = VADD(z6, VSHL(y5, BALIGN));

    tb = VSHUF(b3, 0xEE);
    z7 = VMACLO(z7, tb, a0);
    z8 = VMACLO(z8, tb, a1);
    z9 = VMACLO(z9, tb, a2);
    z10 = VMACLO(z10, tb, a3);
    y7 = VMACHI(y7, tb, a0);
    y8 = VMACHI(y8, tb, a1);
    y9 = VMACHI(y9, tb, a2);
    y10 = VMACHI(y10, tb, a3);

    u = VSHUF(VAND(VMACLO(zero, z6, montw), bmask), 0x44);
    z6 = VMACLO(z6, u, p0);
    z7 = VMACLO(z7, u, p1);
    z8 = VMACLO(z8, u, p2);
    z9 = VMACLO(z9, u, p3);
    y6 = VMACHI(y6, u, p0);
    y7 = VMACHI(y7, u, p1);
    y8 = VMACHI(y8, u, p2);
    y9 = VMACHI(y9, u, p3);
    z10 = VMADD(z10, 0x55, z10, VSHUF(z6, 0x4E));
    z7 = VMADD(z7, 0x55, z7, VSRA(z6, BRADIX));
    z7 = VADD(z7, VSHL(y6, BALIGN));

    u = VSHUF(VAND(VMACLO(zero, z7, montw), bmask), 0x44);
    z7 = VMACLO(z7, u, p0);
    z8 = VMACLO(z8, u, p1);
    z9 = VMACLO(z9, u, p2);
    z10 = VMACLO(z10, u, p3);
    y7 = VMACHI(y7, u, p0);
    y8 = VMACHI(y8, u, p1);
    y9 = VMACHI(y9, u, p2);
    y10 = VMACHI(y10, u, p3);
    z11 = VMADD(z11, 0x55, z11, VSHUF(z7, 0x4E));
    z8 = VMADD(z8, 0x55, z8, VSRA(z7, BRADIX));
    z8 = VADD(z8, VSHL(y7, BALIGN));

    z9 = VADD(z9, VSHL(y8, BALIGN));
    z10 = VADD(z10, VSHL(y9, BALIGN));
    z11 = VADD(z11, VSHL(y10, BALIGN));

    // final subtraction
    r0 = z8;
    r1 = z9;
    r2 = z10;
    r3 = z11;

    // r = r - p
    r0 = VSUB(r0, p0);
    r1 = VSUB(r1, p1);
    r2 = VSUB(r2, p2);
    r3 = VSUB(r3, p3);

    // // get sign mask
    t0 = VMADD(r1, 0x55, r1, VSRA(r0, BRADIX));
    t0 = VMADD(r2, 0x55, r2, VSRA(t0, BRADIX));
    t0 = VMADD(r3, 0x55, r3, VSRA(t0, BRADIX));
    t0 = VMADD(r0, 0xAA, r0, VZSHUF(0xCCCC, VSRA(t0, BRADIX), 0x4E));
    t0 = VMADD(r1, 0xAA, r1, VSRA(t0, BRADIX));
    t0 = VMADD(r2, 0xAA, r2, VSRA(t0, BRADIX));
    t0 = VMADD(r3, 0xAA, r3, VSRA(t0, BRADIX));

    // if r is non-negative, smask = all-0
    // if r is     negative, smask = all-1
    smask = VSRA(t0, 63);
    smask = VSHUF(smask, 0xEE);

    // r = r + (p & smask)
    r0 = VADD(r0, VAND(p0, smask));
    r1 = VADD(r1, VAND(p1, smask));
    r2 = VADD(r2, VAND(p2, smask));
    r3 = VADD(r3, VAND(p3, smask));

    // carry propagation

    r1 = VMADD(r1, 0x55, r1, VSRA(r0, BRADIX));
    r2 = VMADD(r2, 0x55, r2, VSRA(r1, BRADIX));
    r3 = VMADD(r3, 0x55, r3, VSRA(r2, BRADIX));
    r0 = VMADD(r0, 0xAA, r0, VZSHUF(0xCCCC, VSRA(r3, BRADIX), 0x4E));
    r1 = VMADD(r1, 0xAA, r1, VSRA(r0, BRADIX));
    r0 = VAND(r0, bmask);
    r2 = VMADD(r2, 0xAA, r2, VSRA(r1, BRADIX));
    r1 = VAND(r1, bmask);
    r3 = VMADD(r3, 0xAA, r3, VSRA(r2, BRADIX));
    r2 = VAND(r2, bmask);
    r3 = VAND(r3, bmask);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
}
void sqr_fp_4x2w_inter(fp_4x2w r, const fp_4x2w a)
{
    const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    // const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
    __m512i z0 = VZERO, z1 = VZERO, z2 = VZERO, z3 = VZERO;
    __m512i z4 = VZERO, z5 = VZERO, z6 = VZERO, z7 = VZERO;
    __m512i z8 = VZERO, z9 = VZERO, z10 = VZERO, z11 = VZERO;
    __m512i y0 = VZERO, y1 = VZERO, y2 = VZERO, y3 = VZERO;
    __m512i y4 = VZERO, y5 = VZERO, y6 = VZERO, y7 = VZERO;
    __m512i y8 = VZERO, y9 = VZERO, y10 = VZERO;
    __m512i tb, db;
    const __m512i p0 = VSET(P48[4], P48[0], P48[4], P48[0], P48[4], P48[0], P48[4], P48[0]);
    const __m512i p1 = VSET(P48[5], P48[1], P48[5], P48[1], P48[5], P48[1], P48[5], P48[1]);
    const __m512i p2 = VSET(P48[6], P48[2], P48[6], P48[2], P48[6], P48[2], P48[6], P48[2]);
    const __m512i p3 = VSET(P48[7], P48[3], P48[7], P48[3], P48[7], P48[3], P48[7], P48[3]);
    const __m512i bmask = VSET1(BMASK), montw = VSET1(MONT_W_R48), zero = VZERO;
    __m512i r0, r1, r2, r3, smask, u, t0;

    tb = VSHUF(a0, 0x44);
    db = VADD(tb, tb);
    z0 = VMACLO(z0, tb, a0);
    z1 = VMACLO(z1, db, a1);
    z2 = VMACLO(z2, db, a2);
    z3 = VMACLO(z3, db, a3);
    y0 = VMACHI(y0, tb, a0);
    y1 = VMACHI(y1, db, a1);
    y2 = VMACHI(y2, db, a2);
    y3 = VMACHI(y3, db, a3);

    tb = VSHUF(a1, 0x44);
    db = VADD(tb, tb);
    z2 = VMACLO(z2, tb, a1);
    z3 = VMACLO(z3, db, a2);
    z4 = VMACLO(z4, db, a3);
    y2 = VMACHI(y2, tb, a1);
    y3 = VMACHI(y3, db, a2);
    y4 = VMACHI(y4, db, a3);

    u = VSHUF(VAND(VMACLO(zero, z0, montw), bmask), 0x44);
    z0 = VMACLO(z0, u, p0);
    z1 = VMACLO(z1, u, p1);
    z2 = VMACLO(z2, u, p2);
    z3 = VMACLO(z3, u, p3);
    y0 = VMACHI(y0, u, p0);
    y1 = VMACHI(y1, u, p1);
    y2 = VMACHI(y2, u, p2);
    y3 = VMACHI(y3, u, p3);
    z4 = VMADD(z4, 0x55, z4, VSHUF(z0, 0x4E));
    z1 = VMADD(z1, 0x55, z1, VSRA(z0, BRADIX));
    z1 = VADD(z1, VSHL(y0, BALIGN));

    tb = VSHUF(a2, 0x44);
    db = VADD(tb, tb);
    z4 = VMACLO(z4, tb, a2);
    z5 = VMACLO(z5, db, a3);
    y4 = VMACHI(y4, tb, a2);
    y5 = VMACHI(y5, db, a3);

    u = VSHUF(VAND(VMACLO(zero, z1, montw), bmask), 0x44);
    z1 = VMACLO(z1, u, p0);
    z2 = VMACLO(z2, u, p1);
    z3 = VMACLO(z3, u, p2);
    z4 = VMACLO(z4, u, p3);
    y1 = VMACHI(y1, u, p0);
    y2 = VMACHI(y2, u, p1);
    y3 = VMACHI(y3, u, p2);
    y4 = VMACHI(y4, u, p3);
    z5 = VMADD(z5, 0x55, z5, VSHUF(z1, 0x4E));
    z2 = VMADD(z2, 0x55, z2, VSRA(z1, BRADIX));
    z2 = VADD(z2, VSHL(y1, BALIGN));

    tb = VSHUF(a3, 0x44);
    z6 = VMACLO(z6, tb, a3);
    y6 = VMACHI(y6, tb, a3);

    u = VSHUF(VAND(VMACLO(zero, z2, montw), bmask), 0x44);
    z2 = VMACLO(z2, u, p0);
    z3 = VMACLO(z3, u, p1);
    z4 = VMACLO(z4, u, p2);
    z5 = VMACLO(z5, u, p3);
    y2 = VMACHI(y2, u, p0);
    y3 = VMACHI(y3, u, p1);
    y4 = VMACHI(y4, u, p2);
    y5 = VMACHI(y5, u, p3);
    z6 = VMADD(z6, 0x55, z6, VSHUF(z2, 0x4E));
    z3 = VMADD(z3, 0x55, z3, VSRA(z2, BRADIX));
    z3 = VADD(z3, VSHL(y2, BALIGN));

    tb = VSHUF(a0, 0xEE);
    db = VADD(tb, tb);
    z4 = VMACLO(z4, tb, a0);
    z5 = VMACLO(z5, db, a1);
    z6 = VMACLO(z6, db, a2);
    z7 = VMACLO(z7, db, a3);
    y4 = VMACHI(y4, tb, a0);
    y5 = VMACHI(y5, db, a1);
    y6 = VMACHI(y6, db, a2);
    y7 = VMACHI(y7, db, a3);

    u = VSHUF(VAND(VMACLO(zero, z3, montw), bmask), 0x44);
    z3 = VMACLO(z3, u, p0);
    z4 = VMACLO(z4, u, p1);
    z5 = VMACLO(z5, u, p2);
    z6 = VMACLO(z6, u, p3);
    y3 = VMACHI(y3, u, p0);
    y4 = VMACHI(y4, u, p1);
    y5 = VMACHI(y5, u, p2);
    y6 = VMACHI(y6, u, p3);
    z7 = VMADD(z7, 0x55, z7, VSHUF(z3, 0x4E));
    z4 = VMADD(z4, 0x55, z4, VSRA(z3, BRADIX));
    z4 = VADD(z4, VSHL(y3, BALIGN));

    tb = VSHUF(a1, 0xEE);
    db = VADD(tb, tb);
    z6 = VMACLO(z6, tb, a1);
    z7 = VMACLO(z7, db, a2);
    z8 = VMACLO(z8, db, a3);
    y6 = VMACHI(y6, tb, a1);
    y7 = VMACHI(y7, db, a2);
    y8 = VMACHI(y8, db, a3);

    u = VSHUF(VAND(VMACLO(zero, z4, montw), bmask), 0x44);
    z4 = VMACLO(z4, u, p0);
    z5 = VMACLO(z5, u, p1);
    z6 = VMACLO(z6, u, p2);
    z7 = VMACLO(z7, u, p3);
    y4 = VMACHI(y4, u, p0);
    y5 = VMACHI(y5, u, p1);
    y6 = VMACHI(y6, u, p2);
    y7 = VMACHI(y7, u, p3);
    z8 = VMADD(z8, 0x55, z8, VSHUF(z4, 0x4E));
    z5 = VMADD(z5, 0x55, z5, VSRA(z4, BRADIX));
    z5 = VADD(z5, VSHL(y4, BALIGN));

    tb = VSHUF(a2, 0xEE);
    db = VADD(tb, tb);
    z8 = VMACLO(z8, tb, a2);
    z9 = VMACLO(z9, db, a3);
    y8 = VMACHI(y8, tb, a2);
    y9 = VMACHI(y9, db, a3);

    u = VSHUF(VAND(VMACLO(zero, z5, montw), bmask), 0x44);
    z5 = VMACLO(z5, u, p0);
    z6 = VMACLO(z6, u, p1);
    z7 = VMACLO(z7, u, p2);
    z8 = VMACLO(z8, u, p3);
    y5 = VMACHI(y5, u, p0);
    y6 = VMACHI(y6, u, p1);
    y7 = VMACHI(y7, u, p2);
    y8 = VMACHI(y8, u, p3);
    z9 = VMADD(z9, 0x55, z9, VSHUF(z5, 0x4E));
    z6 = VMADD(z6, 0x55, z6, VSRA(z5, BRADIX));
    z6 = VADD(z6, VSHL(y5, BALIGN));

    tb = VSHUF(a3, 0xEE);
    z10 = VMACLO(z10, tb, a3);
    y10 = VMACHI(y10, tb, a3);

    u = VSHUF(VAND(VMACLO(zero, z6, montw), bmask), 0x44);
    z6 = VMACLO(z6, u, p0);
    z7 = VMACLO(z7, u, p1);
    z8 = VMACLO(z8, u, p2);
    z9 = VMACLO(z9, u, p3);
    y6 = VMACHI(y6, u, p0);
    y7 = VMACHI(y7, u, p1);
    y8 = VMACHI(y8, u, p2);
    y9 = VMACHI(y9, u, p3);
    z10 = VMADD(z10, 0x55, z10, VSHUF(z6, 0x4E));
    z7 = VMADD(z7, 0x55, z7, VSRA(z6, BRADIX));
    z7 = VADD(z7, VSHL(y6, BALIGN));

    u = VSHUF(VAND(VMACLO(zero, z7, montw), bmask), 0x44);
    z7 = VMACLO(z7, u, p0);
    z8 = VMACLO(z8, u, p1);
    z9 = VMACLO(z9, u, p2);
    z10 = VMACLO(z10, u, p3);
    y7 = VMACHI(y7, u, p0);
    y8 = VMACHI(y8, u, p1);
    y9 = VMACHI(y9, u, p2);
    y10 = VMACHI(y10, u, p3);
    z11 = VMADD(z11, 0x55, z11, VSHUF(z7, 0x4E));
    z8 = VMADD(z8, 0x55, z8, VSRA(z7, BRADIX));
    z8 = VADD(z8, VSHL(y7, BALIGN));

    z9 = VADD(z9, VSHL(y8, BALIGN));
    z10 = VADD(z10, VSHL(y9, BALIGN));
    z11 = VADD(z11, VSHL(y10, BALIGN));

    // final subtraction
    r0 = z8;
    r1 = z9;
    r2 = z10;
    r3 = z11;

    // r = r - p
    r0 = VSUB(r0, p0);
    r1 = VSUB(r1, p1);
    r2 = VSUB(r2, p2);
    r3 = VSUB(r3, p3);

    // // get sign mask
    t0 = VMADD(r1, 0x55, r1, VSRA(r0, BRADIX));
    t0 = VMADD(r2, 0x55, r2, VSRA(t0, BRADIX));
    t0 = VMADD(r3, 0x55, r3, VSRA(t0, BRADIX));
    t0 = VMADD(r0, 0xAA, r0, VZSHUF(0xCCCC, VSRA(t0, BRADIX), 0x4E));
    t0 = VMADD(r1, 0xAA, r1, VSRA(t0, BRADIX));
    t0 = VMADD(r2, 0xAA, r2, VSRA(t0, BRADIX));
    t0 = VMADD(r3, 0xAA, r3, VSRA(t0, BRADIX));

    // if r is non-negative, smask = all-0
    // if r is     negative, smask = all-1
    smask = VSRA(t0, 63);
    smask = VSHUF(smask, 0xEE);

    // r = r + (p & smask)
    r0 = VADD(r0, VAND(p0, smask));
    r1 = VADD(r1, VAND(p1, smask));
    r2 = VADD(r2, VAND(p2, smask));
    r3 = VADD(r3, VAND(p3, smask));

    // carry propagation

    r1 = VMADD(r1, 0x55, r1, VSRA(r0, BRADIX));
    r2 = VMADD(r2, 0x55, r2, VSRA(r1, BRADIX));
    r3 = VMADD(r3, 0x55, r3, VSRA(r2, BRADIX));
    r0 = VMADD(r0, 0xAA, r0, VZSHUF(0xCCCC, VSRA(r3, BRADIX), 0x4E));
    r1 = VMADD(r1, 0xAA, r1, VSRA(r0, BRADIX));
    r0 = VAND(r0, bmask);
    r2 = VMADD(r2, 0xAA, r2, VSRA(r1, BRADIX));
    r1 = VAND(r1, bmask);
    r3 = VMADD(r3, 0xAA, r3, VSRA(r2, BRADIX));
    r2 = VAND(r2, bmask);
    r3 = VAND(r3, bmask);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
}
void sqr_fp_4x2w_v1(fp_4x2w r, const fp_4x2w a)
{
    const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    // const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
    __m512i z0 = VZERO, z1 = VZERO, z2 = VZERO, z3 = VZERO;
    __m512i z4 = VZERO, z5 = VZERO, z6 = VZERO, z7 = VZERO;
    __m512i z8 = VZERO, z9 = VZERO, z10 = VZERO, z11 = VZERO;
    __m512i y0 = VZERO, y1 = VZERO, y2 = VZERO, y3 = VZERO;
    __m512i y4 = VZERO, y5 = VZERO, y6 = VZERO, y7 = VZERO;
    __m512i y8 = VZERO, y9 = VZERO, y10 = VZERO;
    __m512i tb, db;

    tb = VSHUF(a0, 0x44);
    db = VADD(tb, tb);
    z0 = VMACLO(z0, tb, a0);
    z1 = VMACLO(z1, db, a1);
    z2 = VMACLO(z2, db, a2);
    z3 = VMACLO(z3, db, a3);
    y0 = VMACHI(y0, tb, a0);
    y1 = VMACHI(y1, db, a1);
    y2 = VMACHI(y2, db, a2);
    y3 = VMACHI(y3, db, a3);

    tb = VSHUF(a1, 0x44);
    db = VADD(tb, tb);
    z2 = VMACLO(z2, tb, a1);
    z3 = VMACLO(z3, db, a2);
    z4 = VMACLO(z4, db, a3);
    y2 = VMACHI(y2, tb, a1);
    y3 = VMACHI(y3, db, a2);
    y4 = VMACHI(y4, db, a3);

    tb = VSHUF(a2, 0x44);
    db = VADD(tb, tb);
    z4 = VMACLO(z4, tb, a2);
    z5 = VMACLO(z5, db, a3);
    y4 = VMACHI(y4, tb, a2);
    y5 = VMACHI(y5, db, a3);

    tb = VSHUF(a3, 0x44);
    z6 = VMACLO(z6, tb, a3);
    y6 = VMACHI(y6, tb, a3);

    tb = VSHUF(a0, 0xEE);
    db = VADD(tb, tb);
    z4 = VMACLO(z4, tb, a0);
    z5 = VMACLO(z5, db, a1);
    z6 = VMACLO(z6, db, a2);
    z7 = VMACLO(z7, db, a3);
    y4 = VMACHI(y4, tb, a0);
    y5 = VMACHI(y5, db, a1);
    y6 = VMACHI(y6, db, a2);
    y7 = VMACHI(y7, db, a3);

    tb = VSHUF(a1, 0xEE);
    db = VADD(tb, tb);
    z6 = VMACLO(z6, tb, a1);
    z7 = VMACLO(z7, db, a2);
    z8 = VMACLO(z8, db, a3);
    y6 = VMACHI(y6, tb, a1);
    y7 = VMACHI(y7, db, a2);
    y8 = VMACHI(y8, db, a3);

    tb = VSHUF(a2, 0xEE);
    db = VADD(tb, tb);
    z8 = VMACLO(z8, tb, a2);
    z9 = VMACLO(z9, db, a3);
    y8 = VMACHI(y8, tb, a2);
    y9 = VMACHI(y9, db, a3);

    tb = VSHUF(a3, 0xEE);
    z10 = VMACLO(z10, tb, a3);
    y10 = VMACHI(y10, tb, a3);

    z1 = VADD(z1, VSHL(y0, BALIGN));
    z2 = VADD(z2, VSHL(y1, BALIGN));
    z3 = VADD(z3, VSHL(y2, BALIGN));
    z4 = VADD(z4, VSHL(y3, BALIGN));
    z5 = VADD(z5, VSHL(y4, BALIGN));
    z6 = VADD(z6, VSHL(y5, BALIGN));
    z7 = VADD(z7, VSHL(y6, BALIGN));
    z8 = VADD(z8, VSHL(y7, BALIGN));
    z9 = VADD(z9, VSHL(y8, BALIGN));
    z10 = VADD(z10, VSHL(y9, BALIGN));
    z11 = VADD(z11, VSHL(y10, BALIGN));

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
}
void mul_fp_4x2w(fp_4x2w r, const fp_4x2w a, const fp_4x2w b)
{
    // fp2x2_1x4x2w tt0;
    // mul_fpx2_4x2w(tt0, a, b);
    // redc_fpx2_4x2w(r, tt0);
    mul_fp_4x2w_inter(r, a, b);
}

void sqr_fp_4x2w(fp_4x2w r, const fp_4x2w a)
{
    // fp2x2_1x4x2w tt0;
    // sqr_fp_4x2w_v1(tt0, a);
    // redc_fpx2_4x2w(r, tt0);
    sqr_fp_4x2w_inter(r, a);
}

// a = < B1' | B1 | B0' | B0 | A1' | A1 | A0' | A0 >
// b = < D1' | D1 | D0' | D0 | C1' | C1 | C0' | C0 >
// r = < B1'+D1' | B1+D1 | B0'+D0' | B0+D0 | A1'+C1' | A1+C1 | A0'-C0' | A0-C0 >
void aaas_fp_2x2x2w(fp_4x2w r, const fp_4x2w a, const fp_4x2w b)
{
    const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
    const __m512i p0 = VSET(P48[4], P48[0], P48[4], P48[0], P48[4], P48[0], P48[4], P48[0]);
    const __m512i p1 = VSET(P48[5], P48[1], P48[5], P48[1], P48[5], P48[1], P48[5], P48[1]);
    const __m512i p2 = VSET(P48[6], P48[2], P48[6], P48[2], P48[6], P48[2], P48[6], P48[2]);
    const __m512i p3 = VSET(P48[7], P48[3], P48[7], P48[3], P48[7], P48[3], P48[7], P48[3]);
    const __m512i bmask = VSET1(BMASK);
    __m512i r0, r1, r2, r3, smask;
    __m512i t0, t1, t2, t3;

    // r =  B1'+D1' | B1+D1 | B0'+D0' | B0+D0 | A1' | A1 | A0' | A0
    r0 = VMADD(a0, 0xFC, a0, b0);
    r1 = VMADD(a1, 0xFC, a1, b1);
    r2 = VMADD(a2, 0xFC, a2, b2);
    r3 = VMADD(a3, 0xFC, a3, b3);

    // t = p' | p | p' | p | C1' | C1 | C0' | C0
    t0 = VMBLEND(0xFC, b0, p0);
    t1 = VMBLEND(0xFC, b1, p1);
    t2 = VMBLEND(0xFC, b2, p2);
    t3 = VMBLEND(0xFC, b3, p3);

    // r = B1'+D1'-p' | B1+D1-p | B0'+D0'-p' | B0+D0-p | A1'-C1' | A1-C1 | A0'-C0' | A0-C0
    r0 = VSUB(r0, t0);
    r1 = VSUB(r1, t1);
    r2 = VSUB(r2, t2);
    r3 = VSUB(r3, t3);

    // get sign mask
    t0 = VMADD(r1, 0x55, r1, VSRA(r0, BRADIX));
    t0 = VMADD(r2, 0x55, r2, VSRA(t0, BRADIX));
    t0 = VMADD(r3, 0x55, r3, VSRA(t0, BRADIX));
    t0 = VMADD(r0, 0xAA, r0, VZSHUF(0xCCCC, VSRA(t0, BRADIX), 0x4E));
    t0 = VMADD(r1, 0xAA, r1, VSRA(t0, BRADIX));
    t0 = VMADD(r2, 0xAA, r2, VSRA(t0, BRADIX));
    t0 = VMADD(r3, 0xAA, r3, VSRA(t0, BRADIX));

    // if r is non-negative, smask = all-0
    // if r is     negative, smask = all-1
    smask = VSRA(t0, 63);
    smask = VSHUF(smask, 0xEE);

    // r = r + (p & smask)
    r0 = VADD(r0, VAND(p0, smask));
    r1 = VADD(r1, VAND(p1, smask));
    r2 = VADD(r2, VAND(p2, smask));
    r3 = VADD(r3, VAND(p3, smask));

    // carry propagation

    r1 = VMADD(r1, 0x55, r1, VSRA(r0, BRADIX));
    r2 = VMADD(r2, 0x55, r2, VSRA(r1, BRADIX));
    r3 = VMADD(r3, 0x55, r3, VSRA(r2, BRADIX));
    r0 = VMADD(r0, 0xAA, r0, VZSHUF(0xCCCC, VSRA(r3, BRADIX), 0x4E));
    r1 = VMADD(r1, 0xAA, r1, VSRA(r0, BRADIX));
    r0 = VAND(r0, bmask);
    r2 = VMADD(r2, 0xAA, r2, VSRA(r1, BRADIX));
    r1 = VAND(r1, bmask);
    r3 = VMADD(r3, 0xAA, r3, VSRA(r2, BRADIX));
    r2 = VAND(r2, bmask);
    r3 = VAND(r3, bmask);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
}

void saas_fp_2x2x2w(fp_4x2w r, const fp_4x2w a, const fp_4x2w b)
{
    const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
    const __m512i p0 = VSET(P48[4], P48[0], P48[4], P48[0], P48[4], P48[0], P48[4], P48[0]);
    const __m512i p1 = VSET(P48[5], P48[1], P48[5], P48[1], P48[5], P48[1], P48[5], P48[1]);
    const __m512i p2 = VSET(P48[6], P48[2], P48[6], P48[2], P48[6], P48[2], P48[6], P48[2]);
    const __m512i p3 = VSET(P48[7], P48[3], P48[7], P48[3], P48[7], P48[3], P48[7], P48[3]);
    const __m512i bmask = VSET1(BMASK);
    __m512i r0, r1, r2, r3, smask;
    __m512i t0, t1, t2, t3;

    // r =  B1'+D1' | B1+D1 | B0'+D0' | B0+D0 | A1' | A1 | A0' | A0
    r0 = VMADD(a0, 0x3C, a0, b0);
    r1 = VMADD(a1, 0x3C, a1, b1);
    r2 = VMADD(a2, 0x3C, a2, b2);
    r3 = VMADD(a3, 0x3C, a3, b3);

    // t = p' | p | p' | p | C1' | C1 | C0' | C0
    t0 = VMBLEND(0x3C, b0, p0);
    t1 = VMBLEND(0x3C, b1, p1);
    t2 = VMBLEND(0x3C, b2, p2);
    t3 = VMBLEND(0x3C, b3, p3);

    // r = B1'+D1'-p' | B1+D1-p | B0'+D0'-p' | B0+D0-p | A1'-C1' | A1-C1 | A0'-C0' | A0-C0
    r0 = VSUB(r0, t0);
    r1 = VSUB(r1, t1);
    r2 = VSUB(r2, t2);
    r3 = VSUB(r3, t3);

    // get sign mask
    t0 = VMADD(r1, 0x55, r1, VSRA(r0, BRADIX));
    t0 = VMADD(r2, 0x55, r2, VSRA(t0, BRADIX));
    t0 = VMADD(r3, 0x55, r3, VSRA(t0, BRADIX));
    t0 = VMADD(r0, 0xAA, r0, VZSHUF(0xCCCC, VSRA(t0, BRADIX), 0x4E));
    t0 = VMADD(r1, 0xAA, r1, VSRA(t0, BRADIX));
    t0 = VMADD(r2, 0xAA, r2, VSRA(t0, BRADIX));
    t0 = VMADD(r3, 0xAA, r3, VSRA(t0, BRADIX));

    // if r is non-negative, smask = all-0
    // if r is     negative, smask = all-1
    smask = VSRA(t0, 63);
    smask = VSHUF(smask, 0xEE);

    // r = r + (p & smask)
    r0 = VADD(r0, VAND(p0, smask));
    r1 = VADD(r1, VAND(p1, smask));
    r2 = VADD(r2, VAND(p2, smask));
    r3 = VADD(r3, VAND(p3, smask));

    // carry propagation

    r1 = VMADD(r1, 0x55, r1, VSRA(r0, BRADIX));
    r2 = VMADD(r2, 0x55, r2, VSRA(r1, BRADIX));
    r3 = VMADD(r3, 0x55, r3, VSRA(r2, BRADIX));
    r0 = VMADD(r0, 0xAA, r0, VZSHUF(0xCCCC, VSRA(r3, BRADIX), 0x4E));
    r1 = VMADD(r1, 0xAA, r1, VSRA(r0, BRADIX));
    r0 = VAND(r0, bmask);
    r2 = VMADD(r2, 0xAA, r2, VSRA(r1, BRADIX));
    r1 = VAND(r1, bmask);
    r3 = VMADD(r3, 0xAA, r3, VSRA(r2, BRADIX));
    r2 = VAND(r2, bmask);
    r3 = VAND(r3, bmask);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
}
// a = < B1' | B1 | B0' | B0 | A1' | A1 | A0' | A0 >
// b = < D1' | D1 | D0' | D0 | C1' | C1 | C0' | C0 >
// r = < B1'+D1' | B1+D1 | B0'+D0' | B0+D0 | A1'+C1' | A1+C1 | A0'-C0' | A0-C0 >
void asaa_fp_2x2x2w(fp_4x2w r, const fp_4x2w a, const fp_4x2w b)
{
    const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
    const __m512i p0 = VSET(P48[4], P48[0], P48[4], P48[0], P48[4], P48[0], P48[4], P48[0]);
    const __m512i p1 = VSET(P48[5], P48[1], P48[5], P48[1], P48[5], P48[1], P48[5], P48[1]);
    const __m512i p2 = VSET(P48[6], P48[2], P48[6], P48[2], P48[6], P48[2], P48[6], P48[2]);
    const __m512i p3 = VSET(P48[7], P48[3], P48[7], P48[3], P48[7], P48[3], P48[7], P48[3]);
    const __m512i bmask = VSET1(BMASK);
    __m512i r0, r1, r2, r3, smask;
    __m512i t0, t1, t2, t3;

    // r =  B1'+D1' | B1+D1 | B0'+D0' | B0+D0 | A1' | A1 | A0' | A0
    r0 = VMADD(a0, 0xCF, a0, b0);
    r1 = VMADD(a1, 0xCF, a1, b1);
    r2 = VMADD(a2, 0xCF, a2, b2);
    r3 = VMADD(a3, 0xCF, a3, b3);

    // t = p' | p | p' | p | C1' | C1 | C0' | C0
    t0 = VMBLEND(0xCF, b0, p0);
    t1 = VMBLEND(0xCF, b1, p1);
    t2 = VMBLEND(0xCF, b2, p2);
    t3 = VMBLEND(0xCF, b3, p3);

    // r = B1'+D1'-p' | B1+D1-p | B0'+D0'-p' | B0+D0-p | A1'-C1' | A1-C1 | A0'-C0' | A0-C0
    r0 = VSUB(r0, t0);
    r1 = VSUB(r1, t1);
    r2 = VSUB(r2, t2);
    r3 = VSUB(r3, t3);

    // get sign mask
    t0 = VMADD(r1, 0x55, r1, VSRA(r0, BRADIX));
    t0 = VMADD(r2, 0x55, r2, VSRA(t0, BRADIX));
    t0 = VMADD(r3, 0x55, r3, VSRA(t0, BRADIX));
    t0 = VMADD(r0, 0xAA, r0, VZSHUF(0xCCCC, VSRA(t0, BRADIX), 0x4E));
    t0 = VMADD(r1, 0xAA, r1, VSRA(t0, BRADIX));
    t0 = VMADD(r2, 0xAA, r2, VSRA(t0, BRADIX));
    t0 = VMADD(r3, 0xAA, r3, VSRA(t0, BRADIX));

    // if r is non-negative, smask = all-0
    // if r is     negative, smask = all-1
    smask = VSRA(t0, 63);
    smask = VSHUF(smask, 0xEE);

    // r = r + (p & smask)
    r0 = VADD(r0, VAND(p0, smask));
    r1 = VADD(r1, VAND(p1, smask));
    r2 = VADD(r2, VAND(p2, smask));
    r3 = VADD(r3, VAND(p3, smask));

    // carry propagation

    r1 = VMADD(r1, 0x55, r1, VSRA(r0, BRADIX));
    r2 = VMADD(r2, 0x55, r2, VSRA(r1, BRADIX));
    r3 = VMADD(r3, 0x55, r3, VSRA(r2, BRADIX));
    r0 = VMADD(r0, 0xAA, r0, VZSHUF(0xCCCC, VSRA(r3, BRADIX), 0x4E));
    r1 = VMADD(r1, 0xAA, r1, VSRA(r0, BRADIX));
    r0 = VAND(r0, bmask);
    r2 = VMADD(r2, 0xAA, r2, VSRA(r1, BRADIX));
    r1 = VAND(r1, bmask);
    r3 = VMADD(r3, 0xAA, r3, VSRA(r2, BRADIX));
    r2 = VAND(r2, bmask);
    r3 = VAND(r3, bmask);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
}

void asaac_fp_2x2x2w(fp_4x2w r, const fp_4x2w a, const fp_4x2w b)
{
    const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
    const __m512i p0 = VSET(P48[4], P48[0], P48[4], P48[0], P48[4], P48[0], P48[4], P48[0]);
    const __m512i p1 = VSET(P48[5], P48[1], P48[5], P48[1], P48[5], P48[1], P48[5], P48[1]);
    const __m512i p2 = VSET(P48[6], P48[2], P48[6], P48[2], P48[6], P48[2], P48[6], P48[2]);
    const __m512i p3 = VSET(P48[7], P48[3], P48[7], P48[3], P48[7], P48[3], P48[7], P48[3]);
    const __m512i bmask = VSET1(BMASK);
    __m512i r0, r1, r2, r3, smask;
    __m512i t0, t1, t2, t3;

    t0 = VMBLEND(0x30, b0, p0);
    t1 = VMBLEND(0x30, b1, p1);
    t2 = VMBLEND(0x30, b2, p2);
    t3 = VMBLEND(0x30, b3, p3);

    r0 = VADD(a0, t0);
    r1 = VADD(a1, t1);
    r2 = VADD(a2, t2);
    r3 = VADD(a3, t3);

    r0 = VMSUB(r0, 0x30, r0, b0);
    r1 = VMSUB(r1, 0x30, r1, b1);
    r2 = VMSUB(r2, 0x30, r2, b2);
    r3 = VMSUB(r3, 0x30, r3, b3);

    // carry propagation

    r1 = VMADD(r1, 0x55, r1, VSRA(r0, BRADIX));
    r2 = VMADD(r2, 0x55, r2, VSRA(r1, BRADIX));
    r3 = VMADD(r3, 0x55, r3, VSRA(r2, BRADIX));
    r0 = VMADD(r0, 0xAA, r0, VZSHUF(0xCCCC, VSRA(r3, BRADIX), 0x4E));
    r1 = VMADD(r1, 0xAA, r1, VSRA(r0, BRADIX));
    r0 = VAND(r0, bmask);
    r2 = VMADD(r2, 0xAA, r2, VSRA(r1, BRADIX));
    r1 = VAND(r1, bmask);
    r3 = VMADD(r3, 0xAA, r3, VSRA(r2, BRADIX));
    r2 = VAND(r2, bmask);
    r3 = VAND(r3, bmask);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
}
void saasc_fp_2x2x2w(fp_4x2w r, const fp_4x2w a, const fp_4x2w b)
{
    const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
    const __m512i p0 = VSET(P48[4], P48[0], P48[4], P48[0], P48[4], P48[0], P48[4], P48[0]);
    const __m512i p1 = VSET(P48[5], P48[1], P48[5], P48[1], P48[5], P48[1], P48[5], P48[1]);
    const __m512i p2 = VSET(P48[6], P48[2], P48[6], P48[2], P48[6], P48[2], P48[6], P48[2]);
    const __m512i p3 = VSET(P48[7], P48[3], P48[7], P48[3], P48[7], P48[3], P48[7], P48[3]);
    const __m512i bmask = VSET1(BMASK);
    __m512i r0, r1, r2, r3, smask;
    __m512i t0, t1, t2, t3;

    t0 = VMBLEND(0xC3, b0, p0);
    t1 = VMBLEND(0xC3, b1, p1);
    t2 = VMBLEND(0xC3, b2, p2);
    t3 = VMBLEND(0xC3, b3, p3);

    r0 = VADD(a0, t0);
    r1 = VADD(a1, t1);
    r2 = VADD(a2, t2);
    r3 = VADD(a3, t3);

    r0 = VMSUB(r0, 0xC3, r0, b0);
    r1 = VMSUB(r1, 0xC3, r1, b1);
    r2 = VMSUB(r2, 0xC3, r2, b2);
    r3 = VMSUB(r3, 0xC3, r3, b3);

    // carry propagation

    r1 = VMADD(r1, 0x55, r1, VSRA(r0, BRADIX));
    r2 = VMADD(r2, 0x55, r2, VSRA(r1, BRADIX));
    r3 = VMADD(r3, 0x55, r3, VSRA(r2, BRADIX));
    r0 = VMADD(r0, 0xAA, r0, VZSHUF(0xCCCC, VSRA(r3, BRADIX), 0x4E));
    r1 = VMADD(r1, 0xAA, r1, VSRA(r0, BRADIX));
    r0 = VAND(r0, bmask);
    r2 = VMADD(r2, 0xAA, r2, VSRA(r1, BRADIX));
    r1 = VAND(r1, bmask);
    r3 = VMADD(r3, 0xAA, r3, VSRA(r2, BRADIX));
    r2 = VAND(r2, bmask);
    r3 = VAND(r3, bmask);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
}

void mul_fp_4x2w_lr(fp_4x2w r, const fp_4x2w a, const fp_4x2w b)
{
    const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
    __m512i z0 = VZERO, z1 = VZERO, z2 = VZERO, z3 = VZERO;
    __m512i z4 = VZERO, z5 = VZERO, z6 = VZERO, z7 = VZERO;
    __m512i z8 = VZERO, z9 = VZERO, z10 = VZERO, z11 = VZERO;
    __m512i y0 = VZERO, y1 = VZERO, y2 = VZERO, y3 = VZERO;
    __m512i y4 = VZERO, y5 = VZERO, y6 = VZERO, y7 = VZERO;
    __m512i y8 = VZERO, y9 = VZERO, y10 = VZERO, tb;
    const __m512i p0 = VSET(P48[4], P48[0], P48[4], P48[0], P48[4], P48[0], P48[4], P48[0]);
    const __m512i p1 = VSET(P48[5], P48[1], P48[5], P48[1], P48[5], P48[1], P48[5], P48[1]);
    const __m512i p2 = VSET(P48[6], P48[2], P48[6], P48[2], P48[6], P48[2], P48[6], P48[2]);
    const __m512i p3 = VSET(P48[7], P48[3], P48[7], P48[3], P48[7], P48[3], P48[7], P48[3]);
    const __m512i bmask = VSET1(BMASK), montw = VSET1(MONT_W_R48), zero = VZERO;
    __m512i r0, r1, r2, r3, smask, u, t0;

    tb = VSHUF(b0, 0x44);
    z0 = VMACLO(z0, tb, a0);
    z1 = VMACLO(z1, tb, a1);
    z2 = VMACLO(z2, tb, a2);
    z3 = VMACLO(z3, tb, a3);
    y0 = VMACHI(y0, tb, a0);
    y1 = VMACHI(y1, tb, a1);
    y2 = VMACHI(y2, tb, a2);
    y3 = VMACHI(y3, tb, a3);

    tb = VSHUF(b1, 0x44);
    z1 = VMACLO(z1, tb, a0);
    z2 = VMACLO(z2, tb, a1);
    z3 = VMACLO(z3, tb, a2);
    z4 = VMACLO(z4, tb, a3);
    y1 = VMACHI(y1, tb, a0);
    y2 = VMACHI(y2, tb, a1);
    y3 = VMACHI(y3, tb, a2);
    y4 = VMACHI(y4, tb, a3);

    u = VSHUF(VAND(VMACLO(zero, z0, montw), bmask), 0x44);
    z0 = VMACLO(z0, u, p0);
    z1 = VMACLO(z1, u, p1);
    z2 = VMACLO(z2, u, p2);
    z3 = VMACLO(z3, u, p3);
    y0 = VMACHI(y0, u, p0);
    y1 = VMACHI(y1, u, p1);
    y2 = VMACHI(y2, u, p2);
    y3 = VMACHI(y3, u, p3);
    z4 = VMADD(z4, 0x55, z4, VSHUF(z0, 0x4E));
    z1 = VMADD(z1, 0x55, z1, VSRA(z0, BRADIX));
    z1 = VADD(z1, VSHL(y0, BALIGN));

    tb = VSHUF(b2, 0x44);
    z2 = VMACLO(z2, tb, a0);
    z3 = VMACLO(z3, tb, a1);
    z4 = VMACLO(z4, tb, a2);
    z5 = VMACLO(z5, tb, a3);
    y2 = VMACHI(y2, tb, a0);
    y3 = VMACHI(y3, tb, a1);
    y4 = VMACHI(y4, tb, a2);
    y5 = VMACHI(y5, tb, a3);

    u = VSHUF(VAND(VMACLO(zero, z1, montw), bmask), 0x44);
    z1 = VMACLO(z1, u, p0);
    z2 = VMACLO(z2, u, p1);
    z3 = VMACLO(z3, u, p2);
    z4 = VMACLO(z4, u, p3);
    y1 = VMACHI(y1, u, p0);
    y2 = VMACHI(y2, u, p1);
    y3 = VMACHI(y3, u, p2);
    y4 = VMACHI(y4, u, p3);
    z5 = VMADD(z5, 0x55, z5, VSHUF(z1, 0x4E));
    z2 = VMADD(z2, 0x55, z2, VSRA(z1, BRADIX));
    z2 = VADD(z2, VSHL(y1, BALIGN));

    tb = VSHUF(b3, 0x44);
    z3 = VMACLO(z3, tb, a0);
    z4 = VMACLO(z4, tb, a1);
    z5 = VMACLO(z5, tb, a2);
    z6 = VMACLO(z6, tb, a3);
    y3 = VMACHI(y3, tb, a0);
    y4 = VMACHI(y4, tb, a1);
    y5 = VMACHI(y5, tb, a2);
    y6 = VMACHI(y6, tb, a3);

    u = VSHUF(VAND(VMACLO(zero, z2, montw), bmask), 0x44);
    z2 = VMACLO(z2, u, p0);
    z3 = VMACLO(z3, u, p1);
    z4 = VMACLO(z4, u, p2);
    z5 = VMACLO(z5, u, p3);
    y2 = VMACHI(y2, u, p0);
    y3 = VMACHI(y3, u, p1);
    y4 = VMACHI(y4, u, p2);
    y5 = VMACHI(y5, u, p3);
    z6 = VMADD(z6, 0x55, z6, VSHUF(z2, 0x4E));
    z3 = VMADD(z3, 0x55, z3, VSRA(z2, BRADIX));
    z3 = VADD(z3, VSHL(y2, BALIGN));

    tb = VSHUF(b0, 0xEE);
    z4 = VMACLO(z4, tb, a0);
    z5 = VMACLO(z5, tb, a1);
    z6 = VMACLO(z6, tb, a2);
    z7 = VMACLO(z7, tb, a3);
    y4 = VMACHI(y4, tb, a0);
    y5 = VMACHI(y5, tb, a1);
    y6 = VMACHI(y6, tb, a2);
    y7 = VMACHI(y7, tb, a3);

    u = VSHUF(VAND(VMACLO(zero, z3, montw), bmask), 0x44);
    z3 = VMACLO(z3, u, p0);
    z4 = VMACLO(z4, u, p1);
    z5 = VMACLO(z5, u, p2);
    z6 = VMACLO(z6, u, p3);
    y3 = VMACHI(y3, u, p0);
    y4 = VMACHI(y4, u, p1);
    y5 = VMACHI(y5, u, p2);
    y6 = VMACHI(y6, u, p3);
    z7 = VMADD(z7, 0x55, z7, VSHUF(z3, 0x4E));
    z4 = VMADD(z4, 0x55, z4, VSRA(z3, BRADIX));
    z4 = VADD(z4, VSHL(y3, BALIGN));

    tb = VSHUF(b1, 0xEE);
    z5 = VMACLO(z5, tb, a0);
    z6 = VMACLO(z6, tb, a1);
    z7 = VMACLO(z7, tb, a2);
    z8 = VMACLO(z8, tb, a3);
    y5 = VMACHI(y5, tb, a0);
    y6 = VMACHI(y6, tb, a1);
    y7 = VMACHI(y7, tb, a2);
    y8 = VMACHI(y8, tb, a3);

    u = VSHUF(VAND(VMACLO(zero, z4, montw), bmask), 0x44);
    z4 = VMACLO(z4, u, p0);
    z5 = VMACLO(z5, u, p1);
    z6 = VMACLO(z6, u, p2);
    z7 = VMACLO(z7, u, p3);
    y4 = VMACHI(y4, u, p0);
    y5 = VMACHI(y5, u, p1);
    y6 = VMACHI(y6, u, p2);
    y7 = VMACHI(y7, u, p3);
    z8 = VMADD(z8, 0x55, z8, VSHUF(z4, 0x4E));
    z5 = VMADD(z5, 0x55, z5, VSRA(z4, BRADIX));
    z5 = VADD(z5, VSHL(y4, BALIGN));

    tb = VSHUF(b2, 0xEE);
    z6 = VMACLO(z6, tb, a0);
    z7 = VMACLO(z7, tb, a1);
    z8 = VMACLO(z8, tb, a2);
    z9 = VMACLO(z9, tb, a3);
    y6 = VMACHI(y6, tb, a0);
    y7 = VMACHI(y7, tb, a1);
    y8 = VMACHI(y8, tb, a2);
    y9 = VMACHI(y9, tb, a3);

    u = VSHUF(VAND(VMACLO(zero, z5, montw), bmask), 0x44);
    z5 = VMACLO(z5, u, p0);
    z6 = VMACLO(z6, u, p1);
    z7 = VMACLO(z7, u, p2);
    z8 = VMACLO(z8, u, p3);
    y5 = VMACHI(y5, u, p0);
    y6 = VMACHI(y6, u, p1);
    y7 = VMACHI(y7, u, p2);
    y8 = VMACHI(y8, u, p3);
    z9 = VMADD(z9, 0x55, z9, VSHUF(z5, 0x4E));
    z6 = VMADD(z6, 0x55, z6, VSRA(z5, BRADIX));
    z6 = VADD(z6, VSHL(y5, BALIGN));

    tb = VSHUF(b3, 0xEE);
    z7 = VMACLO(z7, tb, a0);
    z8 = VMACLO(z8, tb, a1);
    z9 = VMACLO(z9, tb, a2);
    z10 = VMACLO(z10, tb, a3);
    y7 = VMACHI(y7, tb, a0);
    y8 = VMACHI(y8, tb, a1);
    y9 = VMACHI(y9, tb, a2);
    y10 = VMACHI(y10, tb, a3);

    u = VSHUF(VAND(VMACLO(zero, z6, montw), bmask), 0x44);
    z6 = VMACLO(z6, u, p0);
    z7 = VMACLO(z7, u, p1);
    z8 = VMACLO(z8, u, p2);
    z9 = VMACLO(z9, u, p3);
    y6 = VMACHI(y6, u, p0);
    y7 = VMACHI(y7, u, p1);
    y8 = VMACHI(y8, u, p2);
    y9 = VMACHI(y9, u, p3);
    z10 = VMADD(z10, 0x55, z10, VSHUF(z6, 0x4E));
    z7 = VMADD(z7, 0x55, z7, VSRA(z6, BRADIX));
    z7 = VADD(z7, VSHL(y6, BALIGN));

    u = VSHUF(VAND(VMACLO(zero, z7, montw), bmask), 0x44);
    z7 = VMACLO(z7, u, p0);
    z8 = VMACLO(z8, u, p1);
    z9 = VMACLO(z9, u, p2);
    z10 = VMACLO(z10, u, p3);
    y7 = VMACHI(y7, u, p0);
    y8 = VMACHI(y8, u, p1);
    y9 = VMACHI(y9, u, p2);
    y10 = VMACHI(y10, u, p3);
    z11 = VMADD(z11, 0x55, z11, VSHUF(z7, 0x4E));
    z8 = VMADD(z8, 0x55, z8, VSRA(z7, BRADIX));
    z8 = VADD(z8, VSHL(y7, BALIGN));

    z9 = VADD(z9, VSHL(y8, BALIGN));
    z10 = VADD(z10, VSHL(y9, BALIGN));
    z11 = VADD(z11, VSHL(y10, BALIGN));

    // final subtraction
    r0 = z8;
    r1 = z9;
    r2 = z10;
    r3 = z11;

    // // r = r - p
    // r0 = VSUB(r0, p0);
    // r1 = VSUB(r1, p1);
    // r2 = VSUB(r2, p2);
    // r3 = VSUB(r3, p3);

    // // // get sign mask
    // t0 = VMADD(r1, 0x55, r1, VSRA(r0, BRADIX));
    // t0 = VMADD(r2, 0x55, r2, VSRA(t0, BRADIX));
    // t0 = VMADD(r3, 0x55, r3, VSRA(t0, BRADIX));
    // t0 = VMADD(r0, 0xAA, r0, VZSHUF(0xCCCC, VSRA(t0, BRADIX), 0x4E));
    // t0 = VMADD(r1, 0xAA, r1, VSRA(t0, BRADIX));
    // t0 = VMADD(r2, 0xAA, r2, VSRA(t0, BRADIX));
    // t0 = VMADD(r3, 0xAA, r3, VSRA(t0, BRADIX));

    // // if r is non-negative, smask = all-0
    // // if r is     negative, smask = all-1
    // smask = VSRA(t0, 63);
    // smask = VSHUF(smask, 0xEE);

    // // r = r + (p & smask)
    // r0 = VADD(r0, VAND(p0, smask));
    // r1 = VADD(r1, VAND(p1, smask));
    // r2 = VADD(r2, VAND(p2, smask));
    // r3 = VADD(r3, VAND(p3, smask));

    // carry propagation

    r1 = VMADD(r1, 0x55, r1, VSRA(r0, BRADIX));
    r2 = VMADD(r2, 0x55, r2, VSRA(r1, BRADIX));
    r3 = VMADD(r3, 0x55, r3, VSRA(r2, BRADIX));
    r0 = VMADD(r0, 0xAA, r0, VZSHUF(0xCCCC, VSRA(r3, BRADIX), 0x4E));
    r1 = VMADD(r1, 0xAA, r1, VSRA(r0, BRADIX));
    r0 = VAND(r0, bmask);
    r2 = VMADD(r2, 0xAA, r2, VSRA(r1, BRADIX));
    r1 = VAND(r1, bmask);
    r3 = VMADD(r3, 0xAA, r3, VSRA(r2, BRADIX));
    r2 = VAND(r2, bmask);
    r3 = VAND(r3, bmask);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
}
void sqr_fp_4x2w_lr(fp_4x2w r, const fp_4x2w a)
{
    const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    // const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
    __m512i z0 = VZERO, z1 = VZERO, z2 = VZERO, z3 = VZERO;
    __m512i z4 = VZERO, z5 = VZERO, z6 = VZERO, z7 = VZERO;
    __m512i z8 = VZERO, z9 = VZERO, z10 = VZERO, z11 = VZERO;
    __m512i y0 = VZERO, y1 = VZERO, y2 = VZERO, y3 = VZERO;
    __m512i y4 = VZERO, y5 = VZERO, y6 = VZERO, y7 = VZERO;
    __m512i y8 = VZERO, y9 = VZERO, y10 = VZERO;
    __m512i tb, db;
    const __m512i p0 = VSET(P48[4], P48[0], P48[4], P48[0], P48[4], P48[0], P48[4], P48[0]);
    const __m512i p1 = VSET(P48[5], P48[1], P48[5], P48[1], P48[5], P48[1], P48[5], P48[1]);
    const __m512i p2 = VSET(P48[6], P48[2], P48[6], P48[2], P48[6], P48[2], P48[6], P48[2]);
    const __m512i p3 = VSET(P48[7], P48[3], P48[7], P48[3], P48[7], P48[3], P48[7], P48[3]);
    const __m512i bmask = VSET1(BMASK), montw = VSET1(MONT_W_R48), zero = VZERO;
    __m512i r0, r1, r2, r3, smask, u, t0;

    tb = VSHUF(a0, 0x44);
    db = VADD(tb, tb);
    z0 = VMACLO(z0, tb, a0);
    z1 = VMACLO(z1, db, a1);
    z2 = VMACLO(z2, db, a2);
    z3 = VMACLO(z3, db, a3);
    y0 = VMACHI(y0, tb, a0);
    y1 = VMACHI(y1, db, a1);
    y2 = VMACHI(y2, db, a2);
    y3 = VMACHI(y3, db, a3);

    tb = VSHUF(a1, 0x44);
    db = VADD(tb, tb);
    z2 = VMACLO(z2, tb, a1);
    z3 = VMACLO(z3, db, a2);
    z4 = VMACLO(z4, db, a3);
    y2 = VMACHI(y2, tb, a1);
    y3 = VMACHI(y3, db, a2);
    y4 = VMACHI(y4, db, a3);

    u = VSHUF(VAND(VMACLO(zero, z0, montw), bmask), 0x44);
    z0 = VMACLO(z0, u, p0);
    z1 = VMACLO(z1, u, p1);
    z2 = VMACLO(z2, u, p2);
    z3 = VMACLO(z3, u, p3);
    y0 = VMACHI(y0, u, p0);
    y1 = VMACHI(y1, u, p1);
    y2 = VMACHI(y2, u, p2);
    y3 = VMACHI(y3, u, p3);
    z4 = VMADD(z4, 0x55, z4, VSHUF(z0, 0x4E));
    z1 = VMADD(z1, 0x55, z1, VSRA(z0, BRADIX));
    z1 = VADD(z1, VSHL(y0, BALIGN));

    tb = VSHUF(a2, 0x44);
    db = VADD(tb, tb);
    z4 = VMACLO(z4, tb, a2);
    z5 = VMACLO(z5, db, a3);
    y4 = VMACHI(y4, tb, a2);
    y5 = VMACHI(y5, db, a3);

    u = VSHUF(VAND(VMACLO(zero, z1, montw), bmask), 0x44);
    z1 = VMACLO(z1, u, p0);
    z2 = VMACLO(z2, u, p1);
    z3 = VMACLO(z3, u, p2);
    z4 = VMACLO(z4, u, p3);
    y1 = VMACHI(y1, u, p0);
    y2 = VMACHI(y2, u, p1);
    y3 = VMACHI(y3, u, p2);
    y4 = VMACHI(y4, u, p3);
    z5 = VMADD(z5, 0x55, z5, VSHUF(z1, 0x4E));
    z2 = VMADD(z2, 0x55, z2, VSRA(z1, BRADIX));
    z2 = VADD(z2, VSHL(y1, BALIGN));

    tb = VSHUF(a3, 0x44);
    z6 = VMACLO(z6, tb, a3);
    y6 = VMACHI(y6, tb, a3);

    u = VSHUF(VAND(VMACLO(zero, z2, montw), bmask), 0x44);
    z2 = VMACLO(z2, u, p0);
    z3 = VMACLO(z3, u, p1);
    z4 = VMACLO(z4, u, p2);
    z5 = VMACLO(z5, u, p3);
    y2 = VMACHI(y2, u, p0);
    y3 = VMACHI(y3, u, p1);
    y4 = VMACHI(y4, u, p2);
    y5 = VMACHI(y5, u, p3);
    z6 = VMADD(z6, 0x55, z6, VSHUF(z2, 0x4E));
    z3 = VMADD(z3, 0x55, z3, VSRA(z2, BRADIX));
    z3 = VADD(z3, VSHL(y2, BALIGN));

    tb = VSHUF(a0, 0xEE);
    db = VADD(tb, tb);
    z4 = VMACLO(z4, tb, a0);
    z5 = VMACLO(z5, db, a1);
    z6 = VMACLO(z6, db, a2);
    z7 = VMACLO(z7, db, a3);
    y4 = VMACHI(y4, tb, a0);
    y5 = VMACHI(y5, db, a1);
    y6 = VMACHI(y6, db, a2);
    y7 = VMACHI(y7, db, a3);

    u = VSHUF(VAND(VMACLO(zero, z3, montw), bmask), 0x44);
    z3 = VMACLO(z3, u, p0);
    z4 = VMACLO(z4, u, p1);
    z5 = VMACLO(z5, u, p2);
    z6 = VMACLO(z6, u, p3);
    y3 = VMACHI(y3, u, p0);
    y4 = VMACHI(y4, u, p1);
    y5 = VMACHI(y5, u, p2);
    y6 = VMACHI(y6, u, p3);
    z7 = VMADD(z7, 0x55, z7, VSHUF(z3, 0x4E));
    z4 = VMADD(z4, 0x55, z4, VSRA(z3, BRADIX));
    z4 = VADD(z4, VSHL(y3, BALIGN));

    tb = VSHUF(a1, 0xEE);
    db = VADD(tb, tb);
    z6 = VMACLO(z6, tb, a1);
    z7 = VMACLO(z7, db, a2);
    z8 = VMACLO(z8, db, a3);
    y6 = VMACHI(y6, tb, a1);
    y7 = VMACHI(y7, db, a2);
    y8 = VMACHI(y8, db, a3);

    u = VSHUF(VAND(VMACLO(zero, z4, montw), bmask), 0x44);
    z4 = VMACLO(z4, u, p0);
    z5 = VMACLO(z5, u, p1);
    z6 = VMACLO(z6, u, p2);
    z7 = VMACLO(z7, u, p3);
    y4 = VMACHI(y4, u, p0);
    y5 = VMACHI(y5, u, p1);
    y6 = VMACHI(y6, u, p2);
    y7 = VMACHI(y7, u, p3);
    z8 = VMADD(z8, 0x55, z8, VSHUF(z4, 0x4E));
    z5 = VMADD(z5, 0x55, z5, VSRA(z4, BRADIX));
    z5 = VADD(z5, VSHL(y4, BALIGN));

    tb = VSHUF(a2, 0xEE);
    db = VADD(tb, tb);
    z8 = VMACLO(z8, tb, a2);
    z9 = VMACLO(z9, db, a3);
    y8 = VMACHI(y8, tb, a2);
    y9 = VMACHI(y9, db, a3);

    u = VSHUF(VAND(VMACLO(zero, z5, montw), bmask), 0x44);
    z5 = VMACLO(z5, u, p0);
    z6 = VMACLO(z6, u, p1);
    z7 = VMACLO(z7, u, p2);
    z8 = VMACLO(z8, u, p3);
    y5 = VMACHI(y5, u, p0);
    y6 = VMACHI(y6, u, p1);
    y7 = VMACHI(y7, u, p2);
    y8 = VMACHI(y8, u, p3);
    z9 = VMADD(z9, 0x55, z9, VSHUF(z5, 0x4E));
    z6 = VMADD(z6, 0x55, z6, VSRA(z5, BRADIX));
    z6 = VADD(z6, VSHL(y5, BALIGN));

    tb = VSHUF(a3, 0xEE);
    z10 = VMACLO(z10, tb, a3);
    y10 = VMACHI(y10, tb, a3);

    u = VSHUF(VAND(VMACLO(zero, z6, montw), bmask), 0x44);
    z6 = VMACLO(z6, u, p0);
    z7 = VMACLO(z7, u, p1);
    z8 = VMACLO(z8, u, p2);
    z9 = VMACLO(z9, u, p3);
    y6 = VMACHI(y6, u, p0);
    y7 = VMACHI(y7, u, p1);
    y8 = VMACHI(y8, u, p2);
    y9 = VMACHI(y9, u, p3);
    z10 = VMADD(z10, 0x55, z10, VSHUF(z6, 0x4E));
    z7 = VMADD(z7, 0x55, z7, VSRA(z6, BRADIX));
    z7 = VADD(z7, VSHL(y6, BALIGN));

    u = VSHUF(VAND(VMACLO(zero, z7, montw), bmask), 0x44);
    z7 = VMACLO(z7, u, p0);
    z8 = VMACLO(z8, u, p1);
    z9 = VMACLO(z9, u, p2);
    z10 = VMACLO(z10, u, p3);
    y7 = VMACHI(y7, u, p0);
    y8 = VMACHI(y8, u, p1);
    y9 = VMACHI(y9, u, p2);
    y10 = VMACHI(y10, u, p3);
    z11 = VMADD(z11, 0x55, z11, VSHUF(z7, 0x4E));
    z8 = VMADD(z8, 0x55, z8, VSRA(z7, BRADIX));
    z8 = VADD(z8, VSHL(y7, BALIGN));

    z9 = VADD(z9, VSHL(y8, BALIGN));
    z10 = VADD(z10, VSHL(y9, BALIGN));
    z11 = VADD(z11, VSHL(y10, BALIGN));

    // final subtraction
    r0 = z8;
    r1 = z9;
    r2 = z10;
    r3 = z11;

    // // r = r - p
    // r0 = VSUB(r0, p0);
    // r1 = VSUB(r1, p1);
    // r2 = VSUB(r2, p2);
    // r3 = VSUB(r3, p3);

    // // // get sign mask
    // t0 = VMADD(r1, 0x55, r1, VSRA(r0, BRADIX));
    // t0 = VMADD(r2, 0x55, r2, VSRA(t0, BRADIX));
    // t0 = VMADD(r3, 0x55, r3, VSRA(t0, BRADIX));
    // t0 = VMADD(r0, 0xAA, r0, VZSHUF(0xCCCC, VSRA(t0, BRADIX), 0x4E));
    // t0 = VMADD(r1, 0xAA, r1, VSRA(t0, BRADIX));
    // t0 = VMADD(r2, 0xAA, r2, VSRA(t0, BRADIX));
    // t0 = VMADD(r3, 0xAA, r3, VSRA(t0, BRADIX));

    // // if r is non-negative, smask = all-0
    // // if r is     negative, smask = all-1
    // smask = VSRA(t0, 63);
    // smask = VSHUF(smask, 0xEE);

    // // r = r + (p & smask)
    // r0 = VADD(r0, VAND(p0, smask));
    // r1 = VADD(r1, VAND(p1, smask));
    // r2 = VADD(r2, VAND(p2, smask));
    // r3 = VADD(r3, VAND(p3, smask));

    // carry propagation

    r1 = VMADD(r1, 0x55, r1, VSRA(r0, BRADIX));
    r2 = VMADD(r2, 0x55, r2, VSRA(r1, BRADIX));
    r3 = VMADD(r3, 0x55, r3, VSRA(r2, BRADIX));
    r0 = VMADD(r0, 0xAA, r0, VZSHUF(0xCCCC, VSRA(r3, BRADIX), 0x4E));
    r1 = VMADD(r1, 0xAA, r1, VSRA(r0, BRADIX));
    r0 = VAND(r0, bmask);
    r2 = VMADD(r2, 0xAA, r2, VSRA(r1, BRADIX));
    r1 = VAND(r1, bmask);
    r3 = VMADD(r3, 0xAA, r3, VSRA(r2, BRADIX));
    r2 = VAND(r2, bmask);
    r3 = VAND(r3, bmask);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
}