#include "fp12_avx.h"


void add_fp_2x2w(fp_2x2w r, const fp_2x2w a, const fp_2x2w b)
{
    const __m256i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    const __m256i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
    const __m256i p0 = VSET256(P48[4], P48[0], P48[4], P48[0]);
    const __m256i p1 = VSET256(P48[5], P48[1], P48[5], P48[1]);
    const __m256i p2 = VSET256(P48[6], P48[2], P48[6], P48[2]);
    const __m256i p3 = VSET256(P48[7], P48[3], P48[7], P48[3]);
    const __m256i bmask = VSET1256(BMASK);
    __m256i r0, r1, r2, r3, smask, t0;

    // r = a + b
    r0 = VADD256(a0, b0);
    r1 = VADD256(a1, b1);
    r2 = VADD256(a2, b2);
    r3 = VADD256(a3, b3);

    // r = r - p
    r0 = VSUB256(r0, p0);
    r1 = VSUB256(r1, p1);
    r2 = VSUB256(r2, p2);
    r3 = VSUB256(r3, p3);

    // get sign mask
    t0 = VMADD256(r1, 0x5, r1, VSRA256(r0, BRADIX));
    t0 = VMADD256(r2, 0x5, r2, VSRA256(t0, BRADIX));
    t0 = VMADD256(r3, 0x5, r3, VSRA256(t0, BRADIX));
    t0 = VMADD256(r0, 0xAA, r0, VZSHUF256(0xCC, VSRA256(t0, BRADIX), 0x4E));
    // t0 = VMADD256(r0, 0xA, r0, VSHUF256(VSRA256(t0, BRADIX), 0x4E));
    t0 = VMADD256(r1, 0xA, r1, VSRA256(t0, BRADIX));
    t0 = VMADD256(r2, 0xA, r2, VSRA256(t0, BRADIX));
    t0 = VMADD256(r3, 0xA, r3, VSRA256(t0, BRADIX));

    // if r is non-negative, smask = all-0
    // if r is     negative, smask = all-1
    smask = VSRA256(t0, 63);
    smask = VSHUF256(smask, 0xEE);

    // r = r + (p & smask)
    r0 = VADD256(r0, VAND256(p0, smask));
    r1 = VADD256(r1, VAND256(p1, smask));
    r2 = VADD256(r2, VAND256(p2, smask));
    r3 = VADD256(r3, VAND256(p3, smask));

    // carry propagation

    r1 = VMADD256(r1, 0x5, r1, VSRA256(r0, BRADIX));
    r2 = VMADD256(r2, 0x5, r2, VSRA256(r1, BRADIX));
    r3 = VMADD256(r3, 0x5, r3, VSRA256(r2, BRADIX));
    r0 = VMADD256(r0, 0xA, r0, VZSHUF256(0xCC, VSRA256(r3, BRADIX), 0x4E));

    r1 = VMADD256(r1, 0xA, r1, VSRA256(r0, BRADIX));
    r0 = VAND256(r0, bmask);
    r2 = VMADD256(r2, 0xA, r2, VSRA256(r1, BRADIX));
    r1 = VAND256(r1, bmask);
    r3 = VMADD256(r3, 0xA, r3, VSRA256(r2, BRADIX));
    r2 = VAND256(r2, bmask);
    r3 = VAND256(r3, bmask);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
}

// add without signmask and carryprop [0,2p)
void adlr_fp_2x2w(fp_2x2w r, const fp_2x2w a, const fp_2x2w b)
{
    const __m256i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    const __m256i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];

    __m256i r0, r1, r2, r3;

    // r = a + b
    r0 = VADD256(a0, b0);
    r1 = VADD256(a1, b1);
    r2 = VADD256(a2, b2);
    r3 = VADD256(a3, b3);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
}
void sub_fp_2x2w(fp_2x2w r, const fp_2x2w a, const fp_2x2w b)
{
    const __m256i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    const __m256i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
    const __m256i p0 = VSET256(P48[4], P48[0], P48[4], P48[0]);
    const __m256i p1 = VSET256(P48[5], P48[1], P48[5], P48[1]);
    const __m256i p2 = VSET256(P48[6], P48[2], P48[6], P48[2]);
    const __m256i p3 = VSET256(P48[7], P48[3], P48[7], P48[3]);
    const __m256i bmask = VSET1256(BMASK);
    __m256i r0, r1, r2, r3, smask, t0;

    // r = a - b
    r0 = VSUB256(a0, b0);
    r1 = VSUB256(a1, b1);
    r2 = VSUB256(a2, b2);
    r3 = VSUB256(a3, b3);

    // get sign mask
    t0 = VMADD256(r1, 0x5, r1, VSRA256(r0, BRADIX));
    t0 = VMADD256(r2, 0x5, r2, VSRA256(t0, BRADIX));
    t0 = VMADD256(r3, 0x5, r3, VSRA256(t0, BRADIX));
    t0 = VMADD256(r0, 0xA, r0, VZSHUF256(0xCC, VSRA256(t0, BRADIX), 0x4E));
    t0 = VMADD256(r1, 0xA, r1, VSRA256(t0, BRADIX));
    t0 = VMADD256(r2, 0xA, r2, VSRA256(t0, BRADIX));
    t0 = VMADD256(r3, 0xA, r3, VSRA256(t0, BRADIX));

    // if r is non-negative, smask = all-0
    // if r is     negative, smask = all-1
    smask = VSRA256(t0, 63);
    smask = VSHUF256(smask, 0xEE);

    // r = r + (p & smask)
    r0 = VADD256(r0, VAND256(p0, smask));
    r1 = VADD256(r1, VAND256(p1, smask));
    r2 = VADD256(r2, VAND256(p2, smask));
    r3 = VADD256(r3, VAND256(p3, smask));

    // carry propagation

    r1 = VMADD256(r1, 0x5, r1, VSRA256(r0, BRADIX));
    r2 = VMADD256(r2, 0x5, r2, VSRA256(r1, BRADIX));
    r3 = VMADD256(r3, 0x5, r3, VSRA256(r2, BRADIX));
    r0 = VMADD256(r0, 0xA, r0, VZSHUF256(0xCC, VSRA256(r3, BRADIX), 0x4E));
    r1 = VMADD256(r1, 0xA, r1, VSRA256(r0, BRADIX));
    r0 = VAND256(r0, bmask);
    r2 = VMADD256(r2, 0xA, r2, VSRA256(r1, BRADIX));
    r1 = VAND256(r1, bmask);
    r3 = VMADD256(r3, 0xA, r3, VSRA256(r2, BRADIX));
    r2 = VAND256(r2, bmask);
    r3 = VAND256(r3, bmask);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
}

// sub without signmask [0,2p)
void sblr_fp_2x2w(fp_2x2w r, const fp_2x2w a, const fp_2x2w b)
{
    const __m256i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    const __m256i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
    const __m256i p0 = VSET256(P48[4], P48[0], P48[4], P48[0]);
    const __m256i p1 = VSET256(P48[5], P48[1], P48[5], P48[1]);
    const __m256i p2 = VSET256(P48[6], P48[2], P48[6], P48[2]);
    const __m256i p3 = VSET256(P48[7], P48[3], P48[7], P48[3]);
    const __m256i bmask = VSET1256(BMASK);
    __m256i r0, r1, r2, r3;

    // r = a - b
    r0 = VSUB256(a0, b0);
    r1 = VSUB256(a1, b1);
    r2 = VSUB256(a2, b2);
    r3 = VSUB256(a3, b3);
    r0 = VADD256(r0, p0);
    r1 = VADD256(r1, p1);
    r2 = VADD256(r2, p2);
    r3 = VADD256(r3, p3);

    // // carry propagation

    r1 = VMADD256(r1, 0x5, r1, VSRA256(r0, BRADIX));
    r2 = VMADD256(r2, 0x5, r2, VSRA256(r1, BRADIX));
    r3 = VMADD256(r3, 0x5, r3, VSRA256(r2, BRADIX));
    r0 = VMADD256(r0, 0xA, r0, VZSHUF256(0xCC, VSRA256(r3, BRADIX), 0x4E));
    r1 = VMADD256(r1, 0xA, r1, VSRA256(r0, BRADIX));
    r0 = VAND256(r0, bmask);
    r2 = VMADD256(r2, 0xA, r2, VSRA256(r1, BRADIX));
    r1 = VAND256(r1, bmask);
    r3 = VMADD256(r3, 0xA, r3, VSRA256(r2, BRADIX));
    r2 = VAND256(r2, bmask);
    r3 = VAND256(r3, bmask);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
}

// neg by 2p
void neg2p_fp_2x2w(fp_2x2w r, const fp_2x2w a)
{
    const __m256i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    const __m256i p0 = VSET256(dp48[4], dp48[0], dp48[4], dp48[0]);
    const __m256i p1 = VSET256(dp48[5], dp48[1], dp48[5], dp48[1]);
    const __m256i p2 = VSET256(dp48[6], dp48[2], dp48[6], dp48[2]);
    const __m256i p3 = VSET256(dp48[7], dp48[3], dp48[7], dp48[3]);
    const __m256i bmask = VSET1256(BMASK);
    __m256i r0, r1, r2, r3;

    // r = a - b
    r0 = VSUB256(p0, a0);
    r1 = VSUB256(p1, a1);
    r2 = VSUB256(p2, a2);
    r3 = VSUB256(p3, a3);

    // // carry propagation

    r1 = VMADD256(r1, 0x5, r1, VSRA256(r0, BRADIX));
    r2 = VMADD256(r2, 0x5, r2, VSRA256(r1, BRADIX));
    r3 = VMADD256(r3, 0x5, r3, VSRA256(r2, BRADIX));
    r0 = VMADD256(r0, 0xA, r0, VZSHUF256(0xCC, VSRA256(r3, BRADIX), 0x4E));
    r1 = VMADD256(r1, 0xA, r1, VSRA256(r0, BRADIX));
    r0 = VAND256(r0, bmask);
    r2 = VMADD256(r2, 0xA, r2, VSRA256(r1, BRADIX));
    r1 = VAND256(r1, bmask);
    r3 = VMADD256(r3, 0xA, r3, VSRA256(r2, BRADIX));
    r2 = VAND256(r2, bmask);
    r3 = VAND256(r3, bmask);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
}

// sub without signmask [0,3p) add 2p
void s2p_fp_2x2w(fp_2x2w r, const fp_2x2w a, const fp_2x2w b)
{
    const __m256i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    const __m256i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
    const __m256i p0 = VSET256(dp48[4], dp48[0], dp48[4], dp48[0]);
    const __m256i p1 = VSET256(dp48[5], dp48[1], dp48[5], dp48[1]);
    const __m256i p2 = VSET256(dp48[6], dp48[2], dp48[6], dp48[2]);
    const __m256i p3 = VSET256(dp48[7], dp48[3], dp48[7], dp48[3]);
    const __m256i bmask = VSET1256(BMASK);
    __m256i r0, r1, r2, r3;

    // r = a - b
    r0 = VSUB256(a0, b0);
    r1 = VSUB256(a1, b1);
    r2 = VSUB256(a2, b2);
    r3 = VSUB256(a3, b3);
    r0 = VADD256(r0, p0);
    r1 = VADD256(r1, p1);
    r2 = VADD256(r2, p2);
    r3 = VADD256(r3, p3);

    // // carry propagation

    r1 = VMADD256(r1, 0x5, r1, VSRA256(r0, BRADIX));
    r2 = VMADD256(r2, 0x5, r2, VSRA256(r1, BRADIX));
    r3 = VMADD256(r3, 0x5, r3, VSRA256(r2, BRADIX));
    r0 = VMADD256(r0, 0xA, r0, VZSHUF256(0xCC, VSRA256(r3, BRADIX), 0x4E));
    r1 = VMADD256(r1, 0xA, r1, VSRA256(r0, BRADIX));
    r0 = VAND256(r0, bmask);
    r2 = VMADD256(r2, 0xA, r2, VSRA256(r1, BRADIX));
    r1 = VAND256(r1, bmask);
    r3 = VMADD256(r3, 0xA, r3, VSRA256(r2, BRADIX));
    r2 = VAND256(r2, bmask);
    r3 = VAND256(r3, bmask);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
}

// sub without signmask [0,4p) add 3p
void s3p_fp_2x2w(fp_2x2w r, const fp_2x2w a, const fp_2x2w b)
{
    const __m256i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    const __m256i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
    const __m256i p0 = VSET256(tp48[4], tp48[0], tp48[4], tp48[0]);
    const __m256i p1 = VSET256(tp48[5], tp48[1], tp48[5], tp48[1]);
    const __m256i p2 = VSET256(tp48[6], tp48[2], tp48[6], tp48[2]);
    const __m256i p3 = VSET256(tp48[7], tp48[3], tp48[7], tp48[3]);
    const __m256i bmask = VSET1256(BMASK);
    __m256i r0, r1, r2, r3;

    // r = a - b
    r0 = VSUB256(a0, b0);
    r1 = VSUB256(a1, b1);
    r2 = VSUB256(a2, b2);
    r3 = VSUB256(a3, b3);
    r0 = VADD256(r0, p0);
    r1 = VADD256(r1, p1);
    r2 = VADD256(r2, p2);
    r3 = VADD256(r3, p3);

    // // carry propagation

    r1 = VMADD256(r1, 0x5, r1, VSRA256(r0, BRADIX));
    r2 = VMADD256(r2, 0x5, r2, VSRA256(r1, BRADIX));
    r3 = VMADD256(r3, 0x5, r3, VSRA256(r2, BRADIX));
    r0 = VMADD256(r0, 0xA, r0, VZSHUF256(0xCC, VSRA256(r3, BRADIX), 0x4E));
    r1 = VMADD256(r1, 0xA, r1, VSRA256(r0, BRADIX));
    r0 = VAND256(r0, bmask);
    r2 = VMADD256(r2, 0xA, r2, VSRA256(r1, BRADIX));
    r1 = VAND256(r1, bmask);
    r3 = VMADD256(r3, 0xA, r3, VSRA256(r2, BRADIX));
    r2 = VAND256(r2, bmask);
    r3 = VAND256(r3, bmask);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
}

void as_fp_2x2w(fp_2x2w r, const fp_2x2w a, const fp_2x2w b)
{
    const __m256i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    const __m256i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
    const __m256i p0 = VSET256(P48[4], P48[0], P48[4], P48[0]);
    const __m256i p1 = VSET256(P48[5], P48[1], P48[5], P48[1]);
    const __m256i p2 = VSET256(P48[6], P48[2], P48[6], P48[2]);
    const __m256i p3 = VSET256(P48[7], P48[3], P48[7], P48[3]);
    const __m256i bmask = VSET1256(BMASK);
    __m256i r0, r1, r2, r3, smask;
    __m256i t0, t1, t2, t3;

    // r =  B1'+D1' | B1+D1 | B0'+D0' | B0+D0 | A1' | A1 | A0' | A0
    r0 = VMADD256(a0, 0xC, a0, b0);
    r1 = VMADD256(a1, 0xC, a1, b1);
    r2 = VMADD256(a2, 0xC, a2, b2);
    r3 = VMADD256(a3, 0xC, a3, b3);

    // t = p' | p | p' | p | C1' | C1 | C0' | C0
    t0 = VMBLEND256(0xF0, b0, p0);
    t1 = VMBLEND256(0xF0, b1, p1);
    t2 = VMBLEND256(0xF0, b2, p2);
    t3 = VMBLEND256(0xF0, b3, p3);

    // r = B1'+D1'-p' | B1+D1-p | B0'+D0'-p' | B0+D0-p | A1'-C1' | A1-C1 | A0'-C0' | A0-C0
    r0 = VSUB256(r0, t0);
    r1 = VSUB256(r1, t1);
    r2 = VSUB256(r2, t2);
    r3 = VSUB256(r3, t3);

    // get sign mask
    t0 = VMADD256(r1, 0x5, r1, VSRA256(r0, BRADIX));
    t0 = VMADD256(r2, 0x5, r2, VSRA256(t0, BRADIX));
    t0 = VMADD256(r3, 0x5, r3, VSRA256(t0, BRADIX));
    t0 = VMADD256(r0, 0xA, r0, VZSHUF256(0xCC, VSRA256(t0, BRADIX), 0x4E));
    t0 = VMADD256(r1, 0xA, r1, VSRA256(t0, BRADIX));
    t0 = VMADD256(r2, 0xA, r2, VSRA256(t0, BRADIX));
    t0 = VMADD256(r3, 0xA, r3, VSRA256(t0, BRADIX));

    // if r is non-negative, smask = all-0
    // if r is     negative, smask = all-1
    smask = VSRA256(t0, 63);
    smask = VSHUF256(smask, 0xEE);

    // r = r + (p & smask)
    r0 = VADD256(r0, VAND256(p0, smask));
    r1 = VADD256(r1, VAND256(p1, smask));
    r2 = VADD256(r2, VAND256(p2, smask));
    r3 = VADD256(r3, VAND256(p3, smask));

    // carry propagation
    r1 = VMADD256(r1, 0x5, r1, VSRA256(r0, BRADIX));
    r2 = VMADD256(r2, 0x5, r2, VSRA256(r1, BRADIX));
    r3 = VMADD256(r3, 0x5, r3, VSRA256(r2, BRADIX));
    r0 = VMADD256(r0, 0xA, r0, VZSHUF256(0xCC, VSRA256(r3, BRADIX), 0x4E));
    r1 = VMADD256(r1, 0xA, r1, VSRA256(r0, BRADIX));
    r0 = VAND256(r0, bmask);
    r2 = VMADD256(r2, 0xA, r2, VSRA256(r1, BRADIX));
    r1 = VAND256(r1, bmask);
    r3 = VMADD256(r3, 0xA, r3, VSRA256(r2, BRADIX));
    r2 = VAND256(r2, bmask);
    r3 = VAND256(r3, bmask);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
}

// mix add sub [0,2p)
void asc_fp_2x2w(fp_2x2w r, const fp_2x2w a, const fp_2x2w b)
{
    const __m256i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    const __m256i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
    const __m256i p0 = VSET256(P48[4], P48[0], P48[4], P48[0]);
    const __m256i p1 = VSET256(P48[5], P48[1], P48[5], P48[1]);
    const __m256i p2 = VSET256(P48[6], P48[2], P48[6], P48[2]);
    const __m256i p3 = VSET256(P48[7], P48[3], P48[7], P48[3]);
    const __m256i bmask = VSET1256(BMASK);
    __m256i r0, r1, r2, r3, smask;
    __m256i t0, t1, t2, t3;

    t0 = VMBLEND256(0x0F, b0, p0);
    t1 = VMBLEND256(0x0F, b1, p1);
    t2 = VMBLEND256(0x0F, b2, p2);
    t3 = VMBLEND256(0x0F, b3, p3);
    // r =  B1'+D1' | B1+D1 | B0'+D0' | B0+D0 | A1' | A1 | A0' | A0
    r0 = VADD256(a0, t0);
    r1 = VADD256(a1, t1);
    r2 = VADD256(a2, t2);
    r3 = VADD256(a3, t3);

    // t = p' | p | p' | p | C1' | C1 | C0' | C0

    // r = B1'+D1'-p' | B1+D1-p | B0'+D0'-p' | B0+D0-p | A1'-C1' | A1-C1 | A0'-C0' | A0-C0
    r0 = VMSUB256(r0, 0x3, r0, b0);
    r1 = VMSUB256(r1, 0x3, r1, b1);
    r2 = VMSUB256(r2, 0x3, r2, b2);
    r3 = VMSUB256(r3, 0x3, r3, b3);

    // carry propagation
    r1 = VMADD256(r1, 0x5, r1, VSRA256(r0, BRADIX));
    r2 = VMADD256(r2, 0x5, r2, VSRA256(r1, BRADIX));
    r3 = VMADD256(r3, 0x5, r3, VSRA256(r2, BRADIX));
    r0 = VMADD256(r0, 0xA, r0, VZSHUF256(0xCC, VSRA256(r3, BRADIX), 0x4E));
    r1 = VMADD256(r1, 0xA, r1, VSRA256(r0, BRADIX));
    r0 = VAND256(r0, bmask);
    r2 = VMADD256(r2, 0xA, r2, VSRA256(r1, BRADIX));
    r1 = VAND256(r1, bmask);
    r3 = VMADD256(r3, 0xA, r3, VSRA256(r2, BRADIX));
    r2 = VAND256(r2, bmask);
    r3 = VAND256(r3, bmask);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
}

void sa_fp_2x2w(fp_2x2w r, const fp_2x2w a, const fp_2x2w b)
{
    const __m256i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    const __m256i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
    const __m256i p0 = VSET256(P48[4], P48[0], P48[4], P48[0]);
    const __m256i p1 = VSET256(P48[5], P48[1], P48[5], P48[1]);
    const __m256i p2 = VSET256(P48[6], P48[2], P48[6], P48[2]);
    const __m256i p3 = VSET256(P48[7], P48[3], P48[7], P48[3]);
    const __m256i bmask = VSET1256(BMASK);
    __m256i r0, r1, r2, r3, smask;
    __m256i t0, t1, t2, t3;

    // r =  B1'+D1' | B1+D1 | B0'+D0' | B0+D0 | A1' | A1 | A0' | A0
    r0 = VMADD256(a0, 0x3, a0, b0);
    r1 = VMADD256(a1, 0x3, a1, b1);
    r2 = VMADD256(a2, 0x3, a2, b2);
    r3 = VMADD256(a3, 0x3, a3, b3);

    // t = p' | p | p' | p | C1' | C1 | C0' | C0
    t0 = VMBLEND256(0x0F, b0, p0);
    t1 = VMBLEND256(0x0F, b1, p1);
    t2 = VMBLEND256(0x0F, b2, p2);
    t3 = VMBLEND256(0x0F, b3, p3);

    // r = B1'+D1'-p' | B1+D1-p | B0'+D0'-p' | B0+D0-p | A1'-C1' | A1-C1 | A0'-C0' | A0-C0
    r0 = VSUB256(r0, t0);
    r1 = VSUB256(r1, t1);
    r2 = VSUB256(r2, t2);
    r3 = VSUB256(r3, t3);

    // get sign mask
    t0 = VMADD256(r1, 0x5, r1, VSRA256(r0, BRADIX));
    t0 = VMADD256(r2, 0x5, r2, VSRA256(t0, BRADIX));
    t0 = VMADD256(r3, 0x5, r3, VSRA256(t0, BRADIX));
    t0 = VMADD256(r0, 0xA, r0, VZSHUF256(0xCC, VSRA256(t0, BRADIX), 0x4E));
    t0 = VMADD256(r1, 0xA, r1, VSRA256(t0, BRADIX));
    t0 = VMADD256(r2, 0xA, r2, VSRA256(t0, BRADIX));
    t0 = VMADD256(r3, 0xA, r3, VSRA256(t0, BRADIX));

    // if r is non-negative, smask = all-0
    // if r is     negative, smask = all-1
    smask = VSRA256(t0, 63);
    smask = VSHUF256(smask, 0xEE);

    // r = r + (p & smask)
    r0 = VADD256(r0, VAND256(p0, smask));
    r1 = VADD256(r1, VAND256(p1, smask));
    r2 = VADD256(r2, VAND256(p2, smask));
    r3 = VADD256(r3, VAND256(p3, smask));

    // carry propagation
    r1 = VMADD256(r1, 0x5, r1, VSRA256(r0, BRADIX));
    r2 = VMADD256(r2, 0x5, r2, VSRA256(r1, BRADIX));
    r3 = VMADD256(r3, 0x5, r3, VSRA256(r2, BRADIX));
    r0 = VMADD256(r0, 0xA, r0, VZSHUF256(0xCC, VSRA256(r3, BRADIX), 0x4E));
    r1 = VMADD256(r1, 0xA, r1, VSRA256(r0, BRADIX));
    r0 = VAND256(r0, bmask);
    r2 = VMADD256(r2, 0xA, r2, VSRA256(r1, BRADIX));
    r1 = VAND256(r1, bmask);
    r3 = VMADD256(r3, 0xA, r3, VSRA256(r2, BRADIX));
    r2 = VAND256(r2, bmask);
    r3 = VAND256(r3, bmask);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
}

void mul_fpx2_2x2w(fpx2_2x2w r, const fp_2x2w a, const fp_2x2w b)
{
    const __m256i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    const __m256i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
    __m256i z0 = VZERO256, z1 = VZERO256, z2 = VZERO256, z3 = VZERO256;
    __m256i z4 = VZERO256, z5 = VZERO256, z6 = VZERO256, z7 = VZERO256;
    __m256i z8 = VZERO256, z9 = VZERO256, z10 = VZERO256, z11 = VZERO256;
    __m256i y0 = VZERO256, y1 = VZERO256, y2 = VZERO256, y3 = VZERO256;
    __m256i y4 = VZERO256, y5 = VZERO256, y6 = VZERO256, y7 = VZERO256;
    __m256i y8 = VZERO256, y9 = VZERO256, y10 = VZERO256, tb;

    tb = VSHUF256(b0, 0x44);
    z0 = VMACLO256(z0, tb, a0);
    z1 = VMACLO256(z1, tb, a1);
    z2 = VMACLO256(z2, tb, a2);
    z3 = VMACLO256(z3, tb, a3);
    y0 = VMACHI256(y0, tb, a0);
    y1 = VMACHI256(y1, tb, a1);
    y2 = VMACHI256(y2, tb, a2);
    y3 = VMACHI256(y3, tb, a3);

    tb = VSHUF256(b1, 0x44);
    z1 = VMACLO256(z1, tb, a0);
    z2 = VMACLO256(z2, tb, a1);
    z3 = VMACLO256(z3, tb, a2);
    z4 = VMACLO256(z4, tb, a3);
    y1 = VMACHI256(y1, tb, a0);
    y2 = VMACHI256(y2, tb, a1);
    y3 = VMACHI256(y3, tb, a2);
    y4 = VMACHI256(y4, tb, a3);

    tb = VSHUF256(b2, 0x44);
    z2 = VMACLO256(z2, tb, a0);
    z3 = VMACLO256(z3, tb, a1);
    z4 = VMACLO256(z4, tb, a2);
    z5 = VMACLO256(z5, tb, a3);
    y2 = VMACHI256(y2, tb, a0);
    y3 = VMACHI256(y3, tb, a1);
    y4 = VMACHI256(y4, tb, a2);
    y5 = VMACHI256(y5, tb, a3);

    tb = VSHUF256(b3, 0x44);
    z3 = VMACLO256(z3, tb, a0);
    z4 = VMACLO256(z4, tb, a1);
    z5 = VMACLO256(z5, tb, a2);
    z6 = VMACLO256(z6, tb, a3);
    y3 = VMACHI256(y3, tb, a0);
    y4 = VMACHI256(y4, tb, a1);
    y5 = VMACHI256(y5, tb, a2);
    y6 = VMACHI256(y6, tb, a3);

    tb = VSHUF256(b0, 0xEE);
    z4 = VMACLO256(z4, tb, a0);
    z5 = VMACLO256(z5, tb, a1);
    z6 = VMACLO256(z6, tb, a2);
    z7 = VMACLO256(z7, tb, a3);
    y4 = VMACHI256(y4, tb, a0);
    y5 = VMACHI256(y5, tb, a1);
    y6 = VMACHI256(y6, tb, a2);
    y7 = VMACHI256(y7, tb, a3);

    tb = VSHUF256(b1, 0xEE);
    z5 = VMACLO256(z5, tb, a0);
    z6 = VMACLO256(z6, tb, a1);
    z7 = VMACLO256(z7, tb, a2);
    z8 = VMACLO256(z8, tb, a3);
    y5 = VMACHI256(y5, tb, a0);
    y6 = VMACHI256(y6, tb, a1);
    y7 = VMACHI256(y7, tb, a2);
    y8 = VMACHI256(y8, tb, a3);

    tb = VSHUF256(b2, 0xEE);
    z6 = VMACLO256(z6, tb, a0);
    z7 = VMACLO256(z7, tb, a1);
    z8 = VMACLO256(z8, tb, a2);
    z9 = VMACLO256(z9, tb, a3);
    y6 = VMACHI256(y6, tb, a0);
    y7 = VMACHI256(y7, tb, a1);
    y8 = VMACHI256(y8, tb, a2);
    y9 = VMACHI256(y9, tb, a3);

    tb = VSHUF256(b3, 0xEE);
    z7 = VMACLO256(z7, tb, a0);
    z8 = VMACLO256(z8, tb, a1);
    z9 = VMACLO256(z9, tb, a2);
    z10 = VMACLO256(z10, tb, a3);
    y7 = VMACHI256(y7, tb, a0);
    y8 = VMACHI256(y8, tb, a1);
    y9 = VMACHI256(y9, tb, a2);
    y10 = VMACHI256(y10, tb, a3);

    z1 = VADD256(z1, VSHL256(y0, BALIGN));
    z2 = VADD256(z2, VSHL256(y1, BALIGN));
    z3 = VADD256(z3, VSHL256(y2, BALIGN));
    z4 = VADD256(z4, VSHL256(y3, BALIGN));
    z5 = VADD256(z5, VSHL256(y4, BALIGN));
    z6 = VADD256(z6, VSHL256(y5, BALIGN));
    z7 = VADD256(z7, VSHL256(y6, BALIGN));
    z8 = VADD256(z8, VSHL256(y7, BALIGN));
    z9 = VADD256(z9, VSHL256(y8, BALIGN));
    z10 = VADD256(z10, VSHL256(y9, BALIGN));
    z11 = VADD256(z11, VSHL256(y10, BALIGN));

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

void redc_fpx2_2x2w(fp_2x2w r, const fpx2_2x2w a)
{
    __m256i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    __m256i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
    __m256i a8 = a[8], a9 = a[9], a10 = a[10], a11 = a[11];
    __m256i y0 = VZERO256, y1 = VZERO256, y2 = VZERO256, y3 = VZERO256;
    __m256i y4 = VZERO256, y5 = VZERO256, y6 = VZERO256, y7 = VZERO256;
    __m256i y8 = VZERO256, y9 = VZERO256, y10 = VZERO256;
    const __m256i p0 = VSET256(P48[4], P48[0], P48[4], P48[0]);
    const __m256i p1 = VSET256(P48[5], P48[1], P48[5], P48[1]);
    const __m256i p2 = VSET256(P48[6], P48[2], P48[6], P48[2]);
    const __m256i p3 = VSET256(P48[7], P48[3], P48[7], P48[3]);
    const __m256i bmask = VSET1256(BMASK), montw = VSET1256(MONT_W_R48), zero = VZERO256;
    __m256i r0, r1, r2, r3, smask, u, t0;

    u = VSHUF256(VAND256(VMACLO256(zero, a0, montw), bmask), 0x44);
    a0 = VMACLO256(a0, u, p0);
    a1 = VMACLO256(a1, u, p1);
    a2 = VMACLO256(a2, u, p2);
    a3 = VMACLO256(a3, u, p3);
    y0 = VMACHI256(y0, u, p0);
    y1 = VMACHI256(y1, u, p1);
    y2 = VMACHI256(y2, u, p2);
    y3 = VMACHI256(y3, u, p3);
    a4 = VMADD256(a4, 0x5, a4, VSHUF256(a0, 0x4E));
    a1 = VMADD256(a1, 0x5, a1, VSRA256(a0, BRADIX));
    a1 = VADD256(a1, VSHL256(y0, BALIGN));

    u = VSHUF256(VAND256(VMACLO256(zero, a1, montw), bmask), 0x44);
    a1 = VMACLO256(a1, u, p0);
    a2 = VMACLO256(a2, u, p1);
    a3 = VMACLO256(a3, u, p2);
    a4 = VMACLO256(a4, u, p3);
    y1 = VMACHI256(y1, u, p0);
    y2 = VMACHI256(y2, u, p1);
    y3 = VMACHI256(y3, u, p2);
    y4 = VMACHI256(y4, u, p3);
    a5 = VMADD256(a5, 0x5, a5, VSHUF256(a1, 0x4E));
    a2 = VMADD256(a2, 0x5, a2, VSRA256(a1, BRADIX));
    a2 = VADD256(a2, VSHL256(y1, BALIGN));

    u = VSHUF256(VAND256(VMACLO256(zero, a2, montw), bmask), 0x44);
    a2 = VMACLO256(a2, u, p0);
    a3 = VMACLO256(a3, u, p1);
    a4 = VMACLO256(a4, u, p2);
    a5 = VMACLO256(a5, u, p3);
    y2 = VMACHI256(y2, u, p0);
    y3 = VMACHI256(y3, u, p1);
    y4 = VMACHI256(y4, u, p2);
    y5 = VMACHI256(y5, u, p3);
    a6 = VMADD256(a6, 0x5, a6, VSHUF256(a2, 0x4E));
    a3 = VMADD256(a3, 0x5, a3, VSRA256(a2, BRADIX));
    a3 = VADD256(a3, VSHL256(y2, BALIGN));

    u = VSHUF256(VAND256(VMACLO256(zero, a3, montw), bmask), 0x44);
    a3 = VMACLO256(a3, u, p0);
    a4 = VMACLO256(a4, u, p1);
    a5 = VMACLO256(a5, u, p2);
    a6 = VMACLO256(a6, u, p3);
    y3 = VMACHI256(y3, u, p0);
    y4 = VMACHI256(y4, u, p1);
    y5 = VMACHI256(y5, u, p2);
    y6 = VMACHI256(y6, u, p3);
    a7 = VMADD256(a7, 0x5, a7, VSHUF256(a3, 0x4E));
    a4 = VMADD256(a4, 0x5, a4, VSRA256(a3, BRADIX));
    a4 = VADD256(a4, VSHL256(y3, BALIGN));

    u = VSHUF256(VAND256(VMACLO256(zero, a4, montw), bmask), 0x44);
    a4 = VMACLO256(a4, u, p0);
    a5 = VMACLO256(a5, u, p1);
    a6 = VMACLO256(a6, u, p2);
    a7 = VMACLO256(a7, u, p3);
    y4 = VMACHI256(y4, u, p0);
    y5 = VMACHI256(y5, u, p1);
    y6 = VMACHI256(y6, u, p2);
    y7 = VMACHI256(y7, u, p3);
    a8 = VMADD256(a8, 0x5, a8, VSHUF256(a4, 0x4E));
    a5 = VMADD256(a5, 0x5, a5, VSRA256(a4, BRADIX));
    a5 = VADD256(a5, VSHL256(y4, BALIGN));

    u = VSHUF256(VAND256(VMACLO256(zero, a5, montw), bmask), 0x44);
    a5 = VMACLO256(a5, u, p0);
    a6 = VMACLO256(a6, u, p1);
    a7 = VMACLO256(a7, u, p2);
    a8 = VMACLO256(a8, u, p3);
    y5 = VMACHI256(y5, u, p0);
    y6 = VMACHI256(y6, u, p1);
    y7 = VMACHI256(y7, u, p2);
    y8 = VMACHI256(y8, u, p3);
    a9 = VMADD256(a9, 0x5, a9, VSHUF256(a5, 0x4E));
    a6 = VMADD256(a6, 0x5, a6, VSRA256(a5, BRADIX));
    a6 = VADD256(a6, VSHL256(y5, BALIGN));

    u = VSHUF256(VAND256(VMACLO256(zero, a6, montw), bmask), 0x44);
    a6 = VMACLO256(a6, u, p0);
    a7 = VMACLO256(a7, u, p1);
    a8 = VMACLO256(a8, u, p2);
    a9 = VMACLO256(a9, u, p3);
    y6 = VMACHI256(y6, u, p0);
    y7 = VMACHI256(y7, u, p1);
    y8 = VMACHI256(y8, u, p2);
    y9 = VMACHI256(y9, u, p3);
    a10 = VMADD256(a10, 0x5, a10, VSHUF256(a6, 0x4E));
    a7 = VMADD256(a7, 0x5, a7, VSRA256(a6, BRADIX));
    a7 = VADD256(a7, VSHL256(y6, BALIGN));

    u = VSHUF256(VAND256(VMACLO256(zero, a7, montw), bmask), 0x44);
    a7 = VMACLO256(a7, u, p0);
    a8 = VMACLO256(a8, u, p1);
    a9 = VMACLO256(a9, u, p2);
    a10 = VMACLO256(a10, u, p3);
    y7 = VMACHI256(y7, u, p0);
    y8 = VMACHI256(y8, u, p1);
    y9 = VMACHI256(y9, u, p2);
    y10 = VMACHI256(y10, u, p3);
    a11 = VMADD256(a11, 0x5, a11, VSHUF256(a7, 0x4E));
    a8 = VMADD256(a8, 0x5, a8, VSRA256(a7, BRADIX));
    a8 = VADD256(a8, VSHL256(y7, BALIGN));

    a9 = VADD256(a9, VSHL256(y8, BALIGN));
    a10 = VADD256(a10, VSHL256(y9, BALIGN));
    a11 = VADD256(a11, VSHL256(y10, BALIGN));

    // final subtraction
    r0 = a8;
    r1 = a9;
    r2 = a10;
    r3 = a11;

    // r = r - p
    r0 = VSUB256(r0, p0);
    r1 = VSUB256(r1, p1);
    r2 = VSUB256(r2, p2);
    r3 = VSUB256(r3, p3);

    // // get sign mask
    t0 = VMADD256(r1, 0x5, r1, VSRA256(r0, BRADIX));
    t0 = VMADD256(r2, 0x5, r2, VSRA256(t0, BRADIX));
    t0 = VMADD256(r3, 0x5, r3, VSRA256(t0, BRADIX));
    t0 = VMADD256(r0, 0xA, r0, VZSHUF256(0xCC, VSRA256(t0, BRADIX), 0x4E));
    t0 = VMADD256(r1, 0xA, r1, VSRA256(t0, BRADIX));
    t0 = VMADD256(r2, 0xA, r2, VSRA256(t0, BRADIX));
    t0 = VMADD256(r3, 0xA, r3, VSRA256(t0, BRADIX));

    // if r is non-negative, smask = all-0
    // if r is     negative, smask = all-1
    smask = VSRA256(t0, 63);
    smask = VSHUF256(smask, 0xEE);

    // r = r + (p & smask)
    r0 = VADD256(r0, VAND256(p0, smask));
    r1 = VADD256(r1, VAND256(p1, smask));
    r2 = VADD256(r2, VAND256(p2, smask));
    r3 = VADD256(r3, VAND256(p3, smask));

    // carry propagation

    r1 = VMADD256(r1, 0x5, r1, VSRA256(r0, BRADIX));
    r2 = VMADD256(r2, 0x5, r2, VSRA256(r1, BRADIX));
    r3 = VMADD256(r3, 0x5, r3, VSRA256(r2, BRADIX));
    r0 = VMADD256(r0, 0xA, r0, VZSHUF256(0xCC, VSRA256(r3, BRADIX), 0x4E));
    r1 = VMADD256(r1, 0xA, r1, VSRA256(r0, BRADIX));
    r0 = VAND256(r0, bmask);
    r2 = VMADD256(r2, 0xA, r2, VSRA256(r1, BRADIX));
    r1 = VAND256(r1, bmask);
    r3 = VMADD256(r3, 0xA, r3, VSRA256(r2, BRADIX));
    r2 = VAND256(r2, bmask);
    r3 = VAND256(r3, bmask);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
}
void mul_fp_2x2w_inter(fp_2x2w r, const fp_2x2w a, const fp_2x2w b)
{
    const __m256i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    const __m256i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
    __m256i z0 = VZERO256, z1 = VZERO256, z2 = VZERO256, z3 = VZERO256;
    __m256i z4 = VZERO256, z5 = VZERO256, z6 = VZERO256, z7 = VZERO256;
    __m256i z8 = VZERO256, z9 = VZERO256, z10 = VZERO256, z11 = VZERO256;
    __m256i y0 = VZERO256, y1 = VZERO256, y2 = VZERO256, y3 = VZERO256;
    __m256i y4 = VZERO256, y5 = VZERO256, y6 = VZERO256, y7 = VZERO256;
    __m256i y8 = VZERO256, y9 = VZERO256, y10 = VZERO256, tb;
    const __m256i p0 = VSET256(P48[4], P48[0], P48[4], P48[0]);
    const __m256i p1 = VSET256(P48[5], P48[1], P48[5], P48[1]);
    const __m256i p2 = VSET256(P48[6], P48[2], P48[6], P48[2]);
    const __m256i p3 = VSET256(P48[7], P48[3], P48[7], P48[3]);
    const __m256i bmask = VSET1256(BMASK), montw = VSET1256(MONT_W_R48), zero = VZERO256;
    __m256i r0, r1, r2, r3, smask, u, t0;

    tb = VSHUF256(b0, 0x44);
    z0 = VMACLO256(z0, tb, a0);
    z1 = VMACLO256(z1, tb, a1);
    z2 = VMACLO256(z2, tb, a2);
    z3 = VMACLO256(z3, tb, a3);
    y0 = VMACHI256(y0, tb, a0);
    y1 = VMACHI256(y1, tb, a1);
    y2 = VMACHI256(y2, tb, a2);
    y3 = VMACHI256(y3, tb, a3);

    tb = VSHUF256(b1, 0x44);
    z1 = VMACLO256(z1, tb, a0);
    z2 = VMACLO256(z2, tb, a1);
    z3 = VMACLO256(z3, tb, a2);
    z4 = VMACLO256(z4, tb, a3);
    y1 = VMACHI256(y1, tb, a0);
    y2 = VMACHI256(y2, tb, a1);
    y3 = VMACHI256(y3, tb, a2);
    y4 = VMACHI256(y4, tb, a3);

    u = VSHUF256(VAND256(VMACLO256(zero, z0, montw), bmask), 0x44);
    z0 = VMACLO256(z0, u, p0);
    z1 = VMACLO256(z1, u, p1);
    z2 = VMACLO256(z2, u, p2);
    z3 = VMACLO256(z3, u, p3);
    y0 = VMACHI256(y0, u, p0);
    y1 = VMACHI256(y1, u, p1);
    y2 = VMACHI256(y2, u, p2);
    y3 = VMACHI256(y3, u, p3);
    z4 = VMADD256(z4, 0x5, z4, VSHUF256(z0, 0x4E));
    z1 = VMADD256(z1, 0x5, z1, VSRA256(z0, BRADIX));
    z1 = VADD256(z1, VSHL256(y0, BALIGN));

    tb = VSHUF256(b2, 0x44);
    z2 = VMACLO256(z2, tb, a0);
    z3 = VMACLO256(z3, tb, a1);
    z4 = VMACLO256(z4, tb, a2);
    z5 = VMACLO256(z5, tb, a3);
    y2 = VMACHI256(y2, tb, a0);
    y3 = VMACHI256(y3, tb, a1);
    y4 = VMACHI256(y4, tb, a2);
    y5 = VMACHI256(y5, tb, a3);

    u = VSHUF256(VAND256(VMACLO256(zero, z1, montw), bmask), 0x44);
    z1 = VMACLO256(z1, u, p0);
    z2 = VMACLO256(z2, u, p1);
    z3 = VMACLO256(z3, u, p2);
    z4 = VMACLO256(z4, u, p3);
    y1 = VMACHI256(y1, u, p0);
    y2 = VMACHI256(y2, u, p1);
    y3 = VMACHI256(y3, u, p2);
    y4 = VMACHI256(y4, u, p3);
    z5 = VMADD256(z5, 0x5, z5, VSHUF256(z1, 0x4E));
    z2 = VMADD256(z2, 0x5, z2, VSRA256(z1, BRADIX));
    z2 = VADD256(z2, VSHL256(y1, BALIGN));

    tb = VSHUF256(b3, 0x44);
    z3 = VMACLO256(z3, tb, a0);
    z4 = VMACLO256(z4, tb, a1);
    z5 = VMACLO256(z5, tb, a2);
    z6 = VMACLO256(z6, tb, a3);
    y3 = VMACHI256(y3, tb, a0);
    y4 = VMACHI256(y4, tb, a1);
    y5 = VMACHI256(y5, tb, a2);
    y6 = VMACHI256(y6, tb, a3);

    u = VSHUF256(VAND256(VMACLO256(zero, z2, montw), bmask), 0x44);
    z2 = VMACLO256(z2, u, p0);
    z3 = VMACLO256(z3, u, p1);
    z4 = VMACLO256(z4, u, p2);
    z5 = VMACLO256(z5, u, p3);
    y2 = VMACHI256(y2, u, p0);
    y3 = VMACHI256(y3, u, p1);
    y4 = VMACHI256(y4, u, p2);
    y5 = VMACHI256(y5, u, p3);
    z6 = VMADD256(z6, 0x5, z6, VSHUF256(z2, 0x4E));
    z3 = VMADD256(z3, 0x5, z3, VSRA256(z2, BRADIX));
    z3 = VADD256(z3, VSHL256(y2, BALIGN));

    tb = VSHUF256(b0, 0xEE);
    z4 = VMACLO256(z4, tb, a0);
    z5 = VMACLO256(z5, tb, a1);
    z6 = VMACLO256(z6, tb, a2);
    z7 = VMACLO256(z7, tb, a3);
    y4 = VMACHI256(y4, tb, a0);
    y5 = VMACHI256(y5, tb, a1);
    y6 = VMACHI256(y6, tb, a2);
    y7 = VMACHI256(y7, tb, a3);

    u = VSHUF256(VAND256(VMACLO256(zero, z3, montw), bmask), 0x44);
    z3 = VMACLO256(z3, u, p0);
    z4 = VMACLO256(z4, u, p1);
    z5 = VMACLO256(z5, u, p2);
    z6 = VMACLO256(z6, u, p3);
    y3 = VMACHI256(y3, u, p0);
    y4 = VMACHI256(y4, u, p1);
    y5 = VMACHI256(y5, u, p2);
    y6 = VMACHI256(y6, u, p3);
    z7 = VMADD256(z7, 0x5, z7, VSHUF256(z3, 0x4E));
    z4 = VMADD256(z4, 0x5, z4, VSRA256(z3, BRADIX));
    z4 = VADD256(z4, VSHL256(y3, BALIGN));

    tb = VSHUF256(b1, 0xEE);
    z5 = VMACLO256(z5, tb, a0);
    z6 = VMACLO256(z6, tb, a1);
    z7 = VMACLO256(z7, tb, a2);
    z8 = VMACLO256(z8, tb, a3);
    y5 = VMACHI256(y5, tb, a0);
    y6 = VMACHI256(y6, tb, a1);
    y7 = VMACHI256(y7, tb, a2);
    y8 = VMACHI256(y8, tb, a3);

    u = VSHUF256(VAND256(VMACLO256(zero, z4, montw), bmask), 0x44);
    z4 = VMACLO256(z4, u, p0);
    z5 = VMACLO256(z5, u, p1);
    z6 = VMACLO256(z6, u, p2);
    z7 = VMACLO256(z7, u, p3);
    y4 = VMACHI256(y4, u, p0);
    y5 = VMACHI256(y5, u, p1);
    y6 = VMACHI256(y6, u, p2);
    y7 = VMACHI256(y7, u, p3);
    z8 = VMADD256(z8, 0x5, z8, VSHUF256(z4, 0x4E));
    z5 = VMADD256(z5, 0x5, z5, VSRA256(z4, BRADIX));
    z5 = VADD256(z5, VSHL256(y4, BALIGN));

    tb = VSHUF256(b2, 0xEE);
    z6 = VMACLO256(z6, tb, a0);
    z7 = VMACLO256(z7, tb, a1);
    z8 = VMACLO256(z8, tb, a2);
    z9 = VMACLO256(z9, tb, a3);
    y6 = VMACHI256(y6, tb, a0);
    y7 = VMACHI256(y7, tb, a1);
    y8 = VMACHI256(y8, tb, a2);
    y9 = VMACHI256(y9, tb, a3);

    u = VSHUF256(VAND256(VMACLO256(zero, z5, montw), bmask), 0x44);
    z5 = VMACLO256(z5, u, p0);
    z6 = VMACLO256(z6, u, p1);
    z7 = VMACLO256(z7, u, p2);
    z8 = VMACLO256(z8, u, p3);
    y5 = VMACHI256(y5, u, p0);
    y6 = VMACHI256(y6, u, p1);
    y7 = VMACHI256(y7, u, p2);
    y8 = VMACHI256(y8, u, p3);
    z9 = VMADD256(z9, 0x5, z9, VSHUF256(z5, 0x4E));
    z6 = VMADD256(z6, 0x5, z6, VSRA256(z5, BRADIX));
    z6 = VADD256(z6, VSHL256(y5, BALIGN));

    tb = VSHUF256(b3, 0xEE);
    z7 = VMACLO256(z7, tb, a0);
    z8 = VMACLO256(z8, tb, a1);
    z9 = VMACLO256(z9, tb, a2);
    z10 = VMACLO256(z10, tb, a3);
    y7 = VMACHI256(y7, tb, a0);
    y8 = VMACHI256(y8, tb, a1);
    y9 = VMACHI256(y9, tb, a2);
    y10 = VMACHI256(y10, tb, a3);

    u = VSHUF256(VAND256(VMACLO256(zero, z6, montw), bmask), 0x44);
    z6 = VMACLO256(z6, u, p0);
    z7 = VMACLO256(z7, u, p1);
    z8 = VMACLO256(z8, u, p2);
    z9 = VMACLO256(z9, u, p3);
    y6 = VMACHI256(y6, u, p0);
    y7 = VMACHI256(y7, u, p1);
    y8 = VMACHI256(y8, u, p2);
    y9 = VMACHI256(y9, u, p3);
    z10 = VMADD256(z10, 0x5, z10, VSHUF256(z6, 0x4E));
    z7 = VMADD256(z7, 0x5, z7, VSRA256(z6, BRADIX));
    z7 = VADD256(z7, VSHL256(y6, BALIGN));

    u = VSHUF256(VAND256(VMACLO256(zero, z7, montw), bmask), 0x44);
    z7 = VMACLO256(z7, u, p0);
    z8 = VMACLO256(z8, u, p1);
    z9 = VMACLO256(z9, u, p2);
    z10 = VMACLO256(z10, u, p3);
    y7 = VMACHI256(y7, u, p0);
    y8 = VMACHI256(y8, u, p1);
    y9 = VMACHI256(y9, u, p2);
    y10 = VMACHI256(y10, u, p3);
    z11 = VMADD256(z11, 0x5, z11, VSHUF256(z7, 0x4E));
    z8 = VMADD256(z8, 0x5, z8, VSRA256(z7, BRADIX));
    z8 = VADD256(z8, VSHL256(y7, BALIGN));

    z9 = VADD256(z9, VSHL256(y8, BALIGN));
    z10 = VADD256(z10, VSHL256(y9, BALIGN));
    z11 = VADD256(z11, VSHL256(y10, BALIGN));

    // final subtraction
    r0 = z8;
    r1 = z9;
    r2 = z10;
    r3 = z11;

    // r = r - p
    r0 = VSUB256(r0, p0);
    r1 = VSUB256(r1, p1);
    r2 = VSUB256(r2, p2);
    r3 = VSUB256(r3, p3);

    // // get sign mask
    t0 = VMADD256(r1, 0x5, r1, VSRA256(r0, BRADIX));
    t0 = VMADD256(r2, 0x5, r2, VSRA256(t0, BRADIX));
    t0 = VMADD256(r3, 0x5, r3, VSRA256(t0, BRADIX));
    t0 = VMADD256(r0, 0xA, r0, VZSHUF256(0xCC, VSRA256(t0, BRADIX), 0x4E));
    t0 = VMADD256(r1, 0xA, r1, VSRA256(t0, BRADIX));
    t0 = VMADD256(r2, 0xA, r2, VSRA256(t0, BRADIX));
    t0 = VMADD256(r3, 0xA, r3, VSRA256(t0, BRADIX));

    // if r is non-negative, smask = all-0
    // if r is     negative, smask = all-1
    smask = VSRA256(t0, 63);
    smask = VSHUF256(smask, 0xEE);

    // r = r + (p & smask)
    r0 = VADD256(r0, VAND256(p0, smask));
    r1 = VADD256(r1, VAND256(p1, smask));
    r2 = VADD256(r2, VAND256(p2, smask));
    r3 = VADD256(r3, VAND256(p3, smask));

    // carry propagation

    r1 = VMADD256(r1, 0x5, r1, VSRA256(r0, BRADIX));
    r2 = VMADD256(r2, 0x5, r2, VSRA256(r1, BRADIX));
    r3 = VMADD256(r3, 0x5, r3, VSRA256(r2, BRADIX));
    r0 = VMADD256(r0, 0xA, r0, VZSHUF256(0xCC, VSRA256(r3, BRADIX), 0x4E));
    r1 = VMADD256(r1, 0xA, r1, VSRA256(r0, BRADIX));
    r0 = VAND256(r0, bmask);
    r2 = VMADD256(r2, 0xA, r2, VSRA256(r1, BRADIX));
    r1 = VAND256(r1, bmask);
    r3 = VMADD256(r3, 0xA, r3, VSRA256(r2, BRADIX));
    r2 = VAND256(r2, bmask);
    r3 = VAND256(r3, bmask);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
}

void mul_fp_2x2w(fp_2x2w r, const fp_2x2w a, const fp_2x2w b)
{
    mul_fp_2x2w_inter(r, a, b);
    // fpx2_2x2w tt0;
    // mul_fpx2_2x2w(tt0, a, b);
    // redc_fpx2_2x2w(r, tt0);
}
void sqr_fp_2x2w(fp_2x2w r, const fp_2x2w a)
{
    const __m256i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    // const __m256i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
    __m256i z0 = VZERO256, z1 = VZERO256, z2 = VZERO256, z3 = VZERO256;
    __m256i z4 = VZERO256, z5 = VZERO256, z6 = VZERO256, z7 = VZERO256;
    __m256i z8 = VZERO256, z9 = VZERO256, z10 = VZERO256, z11 = VZERO256;
    __m256i y0 = VZERO256, y1 = VZERO256, y2 = VZERO256, y3 = VZERO256;
    __m256i y4 = VZERO256, y5 = VZERO256, y6 = VZERO256, y7 = VZERO256;
    __m256i y8 = VZERO256, y9 = VZERO256, y10 = VZERO256;
    __m256i tb, db;
    const __m256i p0 = VSET256(P48[4], P48[0], P48[4], P48[0]);
    const __m256i p1 = VSET256(P48[5], P48[1], P48[5], P48[1]);
    const __m256i p2 = VSET256(P48[6], P48[2], P48[6], P48[2]);
    const __m256i p3 = VSET256(P48[7], P48[3], P48[7], P48[3]);
    const __m256i bmask = VSET1256(BMASK), montw = VSET1256(MONT_W_R48), zero = VZERO256;
    __m256i r0, r1, r2, r3, smask, u, t0;

    tb = VSHUF256(a0, 0x44);
    db = VADD256(tb, tb);
    z0 = VMACLO256(z0, tb, a0);
    z1 = VMACLO256(z1, db, a1);
    z2 = VMACLO256(z2, db, a2);
    z3 = VMACLO256(z3, db, a3);
    y0 = VMACHI256(y0, tb, a0);
    y1 = VMACHI256(y1, db, a1);
    y2 = VMACHI256(y2, db, a2);
    y3 = VMACHI256(y3, db, a3);

    tb = VSHUF256(a1, 0x44);
    db = VADD256(tb, tb);
    z2 = VMACLO256(z2, tb, a1);
    z3 = VMACLO256(z3, db, a2);
    z4 = VMACLO256(z4, db, a3);
    y2 = VMACHI256(y2, tb, a1);
    y3 = VMACHI256(y3, db, a2);
    y4 = VMACHI256(y4, db, a3);

    u = VSHUF256(VAND256(VMACLO256(zero, z0, montw), bmask), 0x44);
    z0 = VMACLO256(z0, u, p0);
    z1 = VMACLO256(z1, u, p1);
    z2 = VMACLO256(z2, u, p2);
    z3 = VMACLO256(z3, u, p3);
    y0 = VMACHI256(y0, u, p0);
    y1 = VMACHI256(y1, u, p1);
    y2 = VMACHI256(y2, u, p2);
    y3 = VMACHI256(y3, u, p3);
    z4 = VMADD256(z4, 0x5, z4, VSHUF256(z0, 0x4E));
    z1 = VMADD256(z1, 0x5, z1, VSRA256(z0, BRADIX));
    z1 = VADD256(z1, VSHL256(y0, BALIGN));

    tb = VSHUF256(a2, 0x44);
    db = VADD256(tb, tb);
    z4 = VMACLO256(z4, tb, a2);
    z5 = VMACLO256(z5, db, a3);
    y4 = VMACHI256(y4, tb, a2);
    y5 = VMACHI256(y5, db, a3);

    u = VSHUF256(VAND256(VMACLO256(zero, z1, montw), bmask), 0x44);
    z1 = VMACLO256(z1, u, p0);
    z2 = VMACLO256(z2, u, p1);
    z3 = VMACLO256(z3, u, p2);
    z4 = VMACLO256(z4, u, p3);
    y1 = VMACHI256(y1, u, p0);
    y2 = VMACHI256(y2, u, p1);
    y3 = VMACHI256(y3, u, p2);
    y4 = VMACHI256(y4, u, p3);
    z5 = VMADD256(z5, 0x5, z5, VSHUF256(z1, 0x4E));
    z2 = VMADD256(z2, 0x5, z2, VSRA256(z1, BRADIX));
    z2 = VADD256(z2, VSHL256(y1, BALIGN));

    tb = VSHUF256(a3, 0x44);
    z6 = VMACLO256(z6, tb, a3);
    y6 = VMACHI256(y6, tb, a3);

    u = VSHUF256(VAND256(VMACLO256(zero, z2, montw), bmask), 0x44);
    z2 = VMACLO256(z2, u, p0);
    z3 = VMACLO256(z3, u, p1);
    z4 = VMACLO256(z4, u, p2);
    z5 = VMACLO256(z5, u, p3);
    y2 = VMACHI256(y2, u, p0);
    y3 = VMACHI256(y3, u, p1);
    y4 = VMACHI256(y4, u, p2);
    y5 = VMACHI256(y5, u, p3);
    z6 = VMADD256(z6, 0x5, z6, VSHUF256(z2, 0x4E));
    z3 = VMADD256(z3, 0x5, z3, VSRA256(z2, BRADIX));
    z3 = VADD256(z3, VSHL256(y2, BALIGN));

    tb = VSHUF256(a0, 0xEE);
    db = VADD256(tb, tb);
    z4 = VMACLO256(z4, tb, a0);
    z5 = VMACLO256(z5, db, a1);
    z6 = VMACLO256(z6, db, a2);
    z7 = VMACLO256(z7, db, a3);
    y4 = VMACHI256(y4, tb, a0);
    y5 = VMACHI256(y5, db, a1);
    y6 = VMACHI256(y6, db, a2);
    y7 = VMACHI256(y7, db, a3);

    u = VSHUF256(VAND256(VMACLO256(zero, z3, montw), bmask), 0x44);
    z3 = VMACLO256(z3, u, p0);
    z4 = VMACLO256(z4, u, p1);
    z5 = VMACLO256(z5, u, p2);
    z6 = VMACLO256(z6, u, p3);
    y3 = VMACHI256(y3, u, p0);
    y4 = VMACHI256(y4, u, p1);
    y5 = VMACHI256(y5, u, p2);
    y6 = VMACHI256(y6, u, p3);
    z7 = VMADD256(z7, 0x5, z7, VSHUF256(z3, 0x4E));
    z4 = VMADD256(z4, 0x5, z4, VSRA256(z3, BRADIX));
    z4 = VADD256(z4, VSHL256(y3, BALIGN));

    tb = VSHUF256(a1, 0xEE);
    db = VADD256(tb, tb);
    z6 = VMACLO256(z6, tb, a1);
    z7 = VMACLO256(z7, db, a2);
    z8 = VMACLO256(z8, db, a3);
    y6 = VMACHI256(y6, tb, a1);
    y7 = VMACHI256(y7, db, a2);
    y8 = VMACHI256(y8, db, a3);

    u = VSHUF256(VAND256(VMACLO256(zero, z4, montw), bmask), 0x44);
    z4 = VMACLO256(z4, u, p0);
    z5 = VMACLO256(z5, u, p1);
    z6 = VMACLO256(z6, u, p2);
    z7 = VMACLO256(z7, u, p3);
    y4 = VMACHI256(y4, u, p0);
    y5 = VMACHI256(y5, u, p1);
    y6 = VMACHI256(y6, u, p2);
    y7 = VMACHI256(y7, u, p3);
    z8 = VMADD256(z8, 0x5, z8, VSHUF256(z4, 0x4E));
    z5 = VMADD256(z5, 0x5, z5, VSRA256(z4, BRADIX));
    z5 = VADD256(z5, VSHL256(y4, BALIGN));

    tb = VSHUF256(a2, 0xEE);
    db = VADD256(tb, tb);
    z8 = VMACLO256(z8, tb, a2);
    z9 = VMACLO256(z9, db, a3);
    y8 = VMACHI256(y8, tb, a2);
    y9 = VMACHI256(y9, db, a3);

    u = VSHUF256(VAND256(VMACLO256(zero, z5, montw), bmask), 0x44);
    z5 = VMACLO256(z5, u, p0);
    z6 = VMACLO256(z6, u, p1);
    z7 = VMACLO256(z7, u, p2);
    z8 = VMACLO256(z8, u, p3);
    y5 = VMACHI256(y5, u, p0);
    y6 = VMACHI256(y6, u, p1);
    y7 = VMACHI256(y7, u, p2);
    y8 = VMACHI256(y8, u, p3);
    z9 = VMADD256(z9, 0x5, z9, VSHUF256(z5, 0x4E));
    z6 = VMADD256(z6, 0x5, z6, VSRA256(z5, BRADIX));
    z6 = VADD256(z6, VSHL256(y5, BALIGN));

    tb = VSHUF256(a3, 0xEE);
    z10 = VMACLO256(z10, tb, a3);
    y10 = VMACHI256(y10, tb, a3);

    u = VSHUF256(VAND256(VMACLO256(zero, z6, montw), bmask), 0x44);
    z6 = VMACLO256(z6, u, p0);
    z7 = VMACLO256(z7, u, p1);
    z8 = VMACLO256(z8, u, p2);
    z9 = VMACLO256(z9, u, p3);
    y6 = VMACHI256(y6, u, p0);
    y7 = VMACHI256(y7, u, p1);
    y8 = VMACHI256(y8, u, p2);
    y9 = VMACHI256(y9, u, p3);
    z10 = VMADD256(z10, 0x5, z10, VSHUF256(z6, 0x4E));
    z7 = VMADD256(z7, 0x5, z7, VSRA256(z6, BRADIX));
    z7 = VADD256(z7, VSHL256(y6, BALIGN));

    u = VSHUF256(VAND256(VMACLO256(zero, z7, montw), bmask), 0x44);
    z7 = VMACLO256(z7, u, p0);
    z8 = VMACLO256(z8, u, p1);
    z9 = VMACLO256(z9, u, p2);
    z10 = VMACLO256(z10, u, p3);
    y7 = VMACHI256(y7, u, p0);
    y8 = VMACHI256(y8, u, p1);
    y9 = VMACHI256(y9, u, p2);
    y10 = VMACHI256(y10, u, p3);
    z11 = VMADD256(z11, 0x5, z11, VSHUF256(z7, 0x4E));
    z8 = VMADD256(z8, 0x5, z8, VSRA256(z7, BRADIX));
    z8 = VADD256(z8, VSHL256(y7, BALIGN));

    z9 = VADD256(z9, VSHL256(y8, BALIGN));
    z10 = VADD256(z10, VSHL256(y9, BALIGN));
    z11 = VADD256(z11, VSHL256(y10, BALIGN));

    // final subtraction
    r0 = z8;
    r1 = z9;
    r2 = z10;
    r3 = z11;

    // r = r - p
    r0 = VSUB256(r0, p0);
    r1 = VSUB256(r1, p1);
    r2 = VSUB256(r2, p2);
    r3 = VSUB256(r3, p3);

    // // get sign mask
    t0 = VMADD256(r1, 0x5, r1, VSRA256(r0, BRADIX));
    t0 = VMADD256(r2, 0x5, r2, VSRA256(t0, BRADIX));
    t0 = VMADD256(r3, 0x5, r3, VSRA256(t0, BRADIX));
    t0 = VMADD256(r0, 0xA, r0, VZSHUF256(0xCC, VSRA256(t0, BRADIX), 0x4E));
    t0 = VMADD256(r1, 0xA, r1, VSRA256(t0, BRADIX));
    t0 = VMADD256(r2, 0xA, r2, VSRA256(t0, BRADIX));
    t0 = VMADD256(r3, 0xA, r3, VSRA256(t0, BRADIX));

    // if r is non-negative, smask = all-0
    // if r is     negative, smask = all-1
    smask = VSRA256(t0, 63);
    smask = VSHUF256(smask, 0xEE);

    // r = r + (p & smask)
    r0 = VADD256(r0, VAND256(p0, smask));
    r1 = VADD256(r1, VAND256(p1, smask));
    r2 = VADD256(r2, VAND256(p2, smask));
    r3 = VADD256(r3, VAND256(p3, smask));

    // carry propagation

    r1 = VMADD256(r1, 0x5, r1, VSRA256(r0, BRADIX));
    r2 = VMADD256(r2, 0x5, r2, VSRA256(r1, BRADIX));
    r3 = VMADD256(r3, 0x5, r3, VSRA256(r2, BRADIX));
    r0 = VMADD256(r0, 0xA, r0, VZSHUF256(0xCC, VSRA256(r3, BRADIX), 0x4E));
    r1 = VMADD256(r1, 0xA, r1, VSRA256(r0, BRADIX));
    r0 = VAND256(r0, bmask);
    r2 = VMADD256(r2, 0xA, r2, VSRA256(r1, BRADIX));
    r1 = VAND256(r1, bmask);
    r3 = VMADD256(r3, 0xA, r3, VSRA256(r2, BRADIX));
    r2 = VAND256(r2, bmask);
    r3 = VAND256(r3, bmask);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
}
