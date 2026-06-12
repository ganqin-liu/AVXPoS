#ifndef _FP12_AVX_LOCAL_H
#define _FP12_AVX_LOCAL_H

// ----------------------------------------------------------------------------
// vector single-length transform

// a = < H | G | F | E | D | C | B | A >
// r = < G | G | E | E | C | C | A | A >
static inline void shuf_00(__m512i *r, const __m512i *a)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;

  r0 = VSHUF(a0, 0x44);
  r1 = VSHUF(a1, 0x44);
  r2 = VSHUF(a2, 0x44);
  r3 = VSHUF(a3, 0x44);
  r4 = VSHUF(a4, 0x44);
  r5 = VSHUF(a5, 0x44);
  r6 = VSHUF(a6, 0x44);
  r7 = VSHUF(a7, 0x44);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  r[5] = r5;
  r[6] = r6;
  r[7] = r7;
}

// a = < H | G | F | E | D | C | B | A >
// r = < G | H | E | F | C | D | A | B >
static inline void shuf_01(__m512i *r, const __m512i *a)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;

  r0 = VSHUF(a0, 0x4E);
  r1 = VSHUF(a1, 0x4E);
  r2 = VSHUF(a2, 0x4E);
  r3 = VSHUF(a3, 0x4E);
  r4 = VSHUF(a4, 0x4E);
  r5 = VSHUF(a5, 0x4E);
  r6 = VSHUF(a6, 0x4E);
  r7 = VSHUF(a7, 0x4E);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  r[5] = r5;
  r[6] = r6;
  r[7] = r7;
}

static inline void shuf_01_fp2_8x1x1w(fp2_8x1x1w r, const fp2_8x1x1w a)
{
  shuf_01(r[0], a[0]);
  shuf_01(r[1], a[1]);
}

// a = < H | G | F | E | D | C | B | A >
// r = < H | H | F | F | D | D | B | B >
static inline void shuf_11(__m512i *r, const __m512i *a)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;

  r0 = VSHUF(a0, 0xEE);
  r1 = VSHUF(a1, 0xEE);
  r2 = VSHUF(a2, 0xEE);
  r3 = VSHUF(a3, 0xEE);
  r4 = VSHUF(a4, 0xEE);
  r5 = VSHUF(a5, 0xEE);
  r6 = VSHUF(a6, 0xEE);
  r7 = VSHUF(a7, 0xEE);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  r[5] = r5;
  r[6] = r6;
  r[7] = r7;
}

// a = < H | G | F | E | D | C | B | A >
// r = < 0 | H | 0 | F | 0 | D | 0 | B >
static inline void shuf_z1(__m512i *r, const __m512i *a)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;

  r0 = VZSHUF(0x3333, a0, 0xEE);
  r1 = VZSHUF(0x3333, a1, 0xEE);
  r2 = VZSHUF(0x3333, a2, 0xEE);
  r3 = VZSHUF(0x3333, a3, 0xEE);
  r4 = VZSHUF(0x3333, a4, 0xEE);
  r5 = VZSHUF(0x3333, a5, 0xEE);
  r6 = VZSHUF(0x3333, a6, 0xEE);
  r7 = VZSHUF(0x3333, a7, 0xEE);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  r[5] = r5;
  r[6] = r6;
  r[7] = r7;
}

// a = < H | G | F | E | D | C | B | A >
// r = < E | F | G | H | A | B | C | D >
static inline void perm_0123(__m512i *r, const __m512i *a)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;

  r0 = VPERM(a0, 0x1B);
  r1 = VPERM(a1, 0x1B);
  r2 = VPERM(a2, 0x1B);
  r3 = VPERM(a3, 0x1B);
  r4 = VPERM(a4, 0x1B);
  r5 = VPERM(a5, 0x1B);
  r6 = VPERM(a6, 0x1B);
  r7 = VPERM(a7, 0x1B);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  r[5] = r5;
  r[6] = r6;
  r[7] = r7;
}

static inline void perm_0123_fp2_8x1x1w(fp2_8x1x1w r, const fp2_8x1x1w a)
{
  perm_0123(r[0], a[0]);
  perm_0123(r[1], a[1]);
}

// a = < H | G | F | E | D | C | B | A >
// r = < E | H | E | E | A | D | A | A >
static inline void perm_0300(__m512i *r, const __m512i *a)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;

  r0 = VPERM(a0, 0x30);
  r1 = VPERM(a1, 0x30);
  r2 = VPERM(a2, 0x30);
  r3 = VPERM(a3, 0x30);
  r4 = VPERM(a4, 0x30);
  r5 = VPERM(a5, 0x30);
  r6 = VPERM(a6, 0x30);
  r7 = VPERM(a7, 0x30);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  r[5] = r5;
  r[6] = r6;
  r[7] = r7;
}

static inline void perm_0300_fp2_8x1x1w(fp2_8x1x1w r, const fp2_8x1x1w a)
{
  perm_0300(r[0], a[0]);
  perm_0300(r[1], a[1]);
}

// a = < H | G | F | E | D | C | B | A >
// r = < F | E | F | E | D | C | D | C >
static inline void perm_1010(__m512i *r, const __m512i *a)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;

  r0 = VPERM(a0, 0x44);
  r1 = VPERM(a1, 0x44);
  r2 = VPERM(a2, 0x44);
  r3 = VPERM(a3, 0x44);
  r4 = VPERM(a4, 0x44);
  r5 = VPERM(a5, 0x44);
  r6 = VPERM(a6, 0x44);
  r7 = VPERM(a7, 0x44);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  r[5] = r5;
  r[6] = r6;
  r[7] = r7;
}

static inline void perm_1032_fp2_8x1x1w(fp2_8x1x1w r, const fp2_8x1x1w a)
{
  perm_1032(r[0], a[0]);
  perm_1032(r[1], a[1]);
}

// a = < H | G | F | E | D | C | B | A >
// r = < F | G | E | E | B | C | A | A >
static inline void perm_1200(__m512i *r, const __m512i *a)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;

  r0 = VPERM(a0, 0x60);
  r1 = VPERM(a1, 0x60);
  r2 = VPERM(a2, 0x60);
  r3 = VPERM(a3, 0x60);
  r4 = VPERM(a4, 0x60);
  r5 = VPERM(a5, 0x60);
  r6 = VPERM(a6, 0x60);
  r7 = VPERM(a7, 0x60);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  r[5] = r5;
  r[6] = r6;
  r[7] = r7;
}

static inline void perm_1200_fp2_8x1x1w(fp2_8x1x1w r, const fp2_8x1x1w a)
{
  perm_1200(r[0], a[0]);
  perm_1200(r[1], a[1]);
}

// a = < H | G | F | E | D | C | B | A >
// r = < F | E | 0 | 0 | B | A | 0 | 0 >
static inline void perm_10zz(__m512i *r, const __m512i *a)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;

  r0 = VZPERM(0xCC, a0, 0x44);
  r1 = VZPERM(0xCC, a1, 0x44);
  r2 = VZPERM(0xCC, a2, 0x44);
  r3 = VZPERM(0xCC, a3, 0x44);
  r4 = VZPERM(0xCC, a4, 0x44);
  r5 = VZPERM(0xCC, a5, 0x44);
  r6 = VZPERM(0xCC, a6, 0x44);
  r7 = VZPERM(0xCC, a7, 0x44);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  r[5] = r5;
  r[6] = r6;
  r[7] = r7;
}

// a = < H | G | F | E | D | C | B | A >
// r = < G | E | E | E | C | A | A | A >
static inline void perm_2000(__m512i *r, const __m512i *a)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;

  r0 = VPERM(a0, 0x80);
  r1 = VPERM(a1, 0x80);
  r2 = VPERM(a2, 0x80);
  r3 = VPERM(a3, 0x80);
  r4 = VPERM(a4, 0x80);
  r5 = VPERM(a5, 0x80);
  r6 = VPERM(a6, 0x80);
  r7 = VPERM(a7, 0x80);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  r[5] = r5;
  r[6] = r6;
  r[7] = r7;
}

static inline void perm_2000_fp2_8x1x1w(fp2_8x1x1w r, const fp2_8x1x1w a)
{
  perm_2000(r[0], a[0]);
  perm_2000(r[1], a[1]);
}

// a = < H | G | F | E | D | C | B | A >
// r = < G | H | H | G | C | D | D | C >
static inline void perm_2332(__m512i *r, const __m512i *a)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;

  r0 = VPERM(a0, 0xBE);
  r1 = VPERM(a1, 0xBE);
  r2 = VPERM(a2, 0xBE);
  r3 = VPERM(a3, 0xBE);
  r4 = VPERM(a4, 0xBE);
  r5 = VPERM(a5, 0xBE);
  r6 = VPERM(a6, 0xBE);
  r7 = VPERM(a7, 0xBE);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  r[5] = r5;
  r[6] = r6;
  r[7] = r7;
}

// a = < H | G | F | E | D | C | B | A >
// r = < H | H | G | G | D | D | C | C >
static inline void perm_3322(__m512i *r, const __m512i *a)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;

  r0 = VPERM(a0, 0xFA);
  r1 = VPERM(a1, 0xFA);
  r2 = VPERM(a2, 0xFA);
  r3 = VPERM(a3, 0xFA);
  r4 = VPERM(a4, 0xFA);
  r5 = VPERM(a5, 0xFA);
  r6 = VPERM(a6, 0xFA);
  r7 = VPERM(a7, 0xFA);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  r[5] = r5;
  r[6] = r6;
  r[7] = r7;
}

// a = < H | G | F | E | D | C | B | A >
// r = < 0 | 0 | H | G | 0 | 0 | D | C >
static inline void perm_zz32(__m512i *r, const __m512i *a)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;

  r0 = VZPERM(0x33, a0, 0xEE);
  r1 = VZPERM(0x33, a1, 0xEE);
  r2 = VZPERM(0x33, a2, 0xEE);
  r3 = VZPERM(0x33, a3, 0xEE);
  r4 = VZPERM(0x33, a4, 0xEE);
  r5 = VZPERM(0x33, a5, 0xEE);
  r6 = VZPERM(0x33, a6, 0xEE);
  r7 = VZPERM(0x33, a7, 0xEE);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  r[5] = r5;
  r[6] = r6;
  r[7] = r7;
}

// a = < H | G | F | E | D | C | B | A >
// b = < P | O | N | M | L | K | J | I >
// r = < H | G | F | M | D | C | B | I >
static inline void blend_0x11(__m512i *r, const __m512i *a, const __m512i *b)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
  const __m512i b4 = b[4], b5 = b[5], b6 = b[6], b7 = b[7];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;

  r0 = VMBLEND(0x11, a0, b0);
  r1 = VMBLEND(0x11, a1, b1);
  r2 = VMBLEND(0x11, a2, b2);
  r3 = VMBLEND(0x11, a3, b3);
  r4 = VMBLEND(0x11, a4, b4);
  r5 = VMBLEND(0x11, a5, b5);
  r6 = VMBLEND(0x11, a6, b6);
  r7 = VMBLEND(0x11, a7, b7);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  r[5] = r5;
  r[6] = r6;
  r[7] = r7;
}

static inline void blend_0x11_fp2_8x1x1w(fp2_8x1x1w r, const fp2_8x1x1w a, const fp2_8x1x1w b)
{
  blend_0x11(r[0], a[0], b[0]);
  blend_0x11(r[1], a[1], b[1]);
}

static inline void blend_0x33_fp2_8x1x1w(fp2_8x1x1w r, const fp2_8x1x1w a, const fp2_8x1x1w b)
{
  blend_0x33(r[0], a[0], b[0]);
  blend_0x33(r[1], a[1], b[1]);
}

// a = < H | G | F | E | D | C | B | A >
// b = < P | O | N | M | L | K | J | I >
// r = < H | O | F | M | D | K | B | I >
static inline void blend_0x55(__m512i *r, const __m512i *a, const __m512i *b)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
  const __m512i b4 = b[4], b5 = b[5], b6 = b[6], b7 = b[7];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;

  r0 = VMBLEND(0x55, a0, b0);
  r1 = VMBLEND(0x55, a1, b1);
  r2 = VMBLEND(0x55, a2, b2);
  r3 = VMBLEND(0x55, a3, b3);
  r4 = VMBLEND(0x55, a4, b4);
  r5 = VMBLEND(0x55, a5, b5);
  r6 = VMBLEND(0x55, a6, b6);
  r7 = VMBLEND(0x55, a7, b7);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  r[5] = r5;
  r[6] = r6;
  r[7] = r7;
}

static inline void blend_0x55_fp2_8x1x1w(fp2_8x1x1w r, const fp2_8x1x1w a, const fp2_8x1x1w b)
{
  blend_0x55(r[0], a[0], b[0]);
  blend_0x55(r[1], a[1], b[1]);
}

// a = < H | G | F | E | D | C | B | A >
// b = < P | O | N | M | L | K | J | I >
// r = < H | O | N | M | D | K | J | I >
static inline void blend_0x77(__m512i *r, const __m512i *a, const __m512i *b)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
  const __m512i b4 = b[4], b5 = b[5], b6 = b[6], b7 = b[7];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;

  r0 = VMBLEND(0x77, a0, b0);
  r1 = VMBLEND(0x77, a1, b1);
  r2 = VMBLEND(0x77, a2, b2);
  r3 = VMBLEND(0x77, a3, b3);
  r4 = VMBLEND(0x77, a4, b4);
  r5 = VMBLEND(0x77, a5, b5);
  r6 = VMBLEND(0x77, a6, b6);
  r7 = VMBLEND(0x77, a7, b7);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  r[5] = r5;
  r[6] = r6;
  r[7] = r7;
}

static inline void blend_0x77_fp2_8x1x1w(fp2_8x1x1w r, const fp2_8x1x1w a, const fp2_8x1x1w b)
{
  blend_0x77(r[0], a[0], b[0]);
  blend_0x77(r[1], a[1], b[1]);
}

// ----------------------------------------------------------------------------
// vector double-length transform

// a = < H | G | F | E | D | C | B | A >
// r = < G | G | E | E | C | C | A | A >
static inline void shuf_00_dl(__m512i *r, const __m512i *a)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  const __m512i a8 = a[8], a9 = a[9], a10 = a[10], a11 = a[11];
  const __m512i a12 = a[12], a13 = a[13], a14 = a[14], a15 = a[15];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;
  __m512i r8, r9, r10, r11, r12, r13, r14, r15;

  r0 = VSHUF(a0, 0x44);
  r1 = VSHUF(a1, 0x44);
  r2 = VSHUF(a2, 0x44);
  r3 = VSHUF(a3, 0x44);
  r4 = VSHUF(a4, 0x44);
  r5 = VSHUF(a5, 0x44);
  r6 = VSHUF(a6, 0x44);
  r7 = VSHUF(a7, 0x44);
  r8 = VSHUF(a8, 0x44);
  r9 = VSHUF(a9, 0x44);
  r10 = VSHUF(a10, 0x44);
  r11 = VSHUF(a11, 0x44);
  r12 = VSHUF(a12, 0x44);
  r13 = VSHUF(a13, 0x44);
  r14 = VSHUF(a14, 0x44);
  r15 = VSHUF(a15, 0x44);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  r[5] = r5;
  r[6] = r6;
  r[7] = r7;
  r[8] = r8;
  r[9] = r9;
  r[10] = r10;
  r[11] = r11;
  r[12] = r12;
  r[13] = r13;
  r[14] = r14;
  r[15] = r15;
}

static inline void shuf_00_fp2x2_8x1x1w(fp2x2_8x1x1w r, const fp2x2_8x1x1w a)
{
  shuf_00_dl(r[0], a[0]);
  shuf_00_dl(r[1], a[1]);
}

// a = < H | G | F | E | D | C | B | A >
// r = < G | H | E | F | C | D | A | B >
static inline void shuf_01_dl(__m512i *r, const __m512i *a)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  const __m512i a8 = a[8], a9 = a[9], a10 = a[10], a11 = a[11];
  const __m512i a12 = a[12], a13 = a[13], a14 = a[14], a15 = a[15];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;
  __m512i r8, r9, r10, r11, r12, r13, r14, r15;

  r0 = VSHUF(a0, 0x4E);
  r1 = VSHUF(a1, 0x4E);
  r2 = VSHUF(a2, 0x4E);
  r3 = VSHUF(a3, 0x4E);
  r4 = VSHUF(a4, 0x4E);
  r5 = VSHUF(a5, 0x4E);
  r6 = VSHUF(a6, 0x4E);
  r7 = VSHUF(a7, 0x4E);
  r8 = VSHUF(a8, 0x4E);
  r9 = VSHUF(a9, 0x4E);
  r10 = VSHUF(a10, 0x4E);
  r11 = VSHUF(a11, 0x4E);
  r12 = VSHUF(a12, 0x4E);
  r13 = VSHUF(a13, 0x4E);
  r14 = VSHUF(a14, 0x4E);
  r15 = VSHUF(a15, 0x4E);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  r[5] = r5;
  r[6] = r6;
  r[7] = r7;
  r[8] = r8;
  r[9] = r9;
  r[10] = r10;
  r[11] = r11;
  r[12] = r12;
  r[13] = r13;
  r[14] = r14;
  r[15] = r15;
}

static inline void shuf_01_fp2x2_8x1x1w(fp2x2_8x1x1w r, const fp2x2_8x1x1w a)
{
  shuf_01_dl(r[0], a[0]);
  shuf_01_dl(r[1], a[1]);
}

// a = < H | G | F | E | D | C | B | A >
// r = < H | H | F | F | D | D | B | B >
static inline void shuf_11_dl(__m512i *r, const __m512i *a)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  const __m512i a8 = a[8], a9 = a[9], a10 = a[10], a11 = a[11];
  const __m512i a12 = a[12], a13 = a[13], a14 = a[14], a15 = a[15];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;
  __m512i r8, r9, r10, r11, r12, r13, r14, r15;

  r0 = VSHUF(a0, 0xEE);
  r1 = VSHUF(a1, 0xEE);
  r2 = VSHUF(a2, 0xEE);
  r3 = VSHUF(a3, 0xEE);
  r4 = VSHUF(a4, 0xEE);
  r5 = VSHUF(a5, 0xEE);
  r6 = VSHUF(a6, 0xEE);
  r7 = VSHUF(a7, 0xEE);
  r8 = VSHUF(a8, 0xEE);
  r9 = VSHUF(a9, 0xEE);
  r10 = VSHUF(a10, 0xEE);
  r11 = VSHUF(a11, 0xEE);
  r12 = VSHUF(a12, 0xEE);
  r13 = VSHUF(a13, 0xEE);
  r14 = VSHUF(a14, 0xEE);
  r15 = VSHUF(a15, 0xEE);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  r[5] = r5;
  r[6] = r6;
  r[7] = r7;
  r[8] = r8;
  r[9] = r9;
  r[10] = r10;
  r[11] = r11;
  r[12] = r12;
  r[13] = r13;
  r[14] = r14;
  r[15] = r15;
}

static inline void shuf_11_fp2x2_8x1x1w(fp2x2_8x1x1w r, const fp2x2_8x1x1w a)
{
  shuf_11_dl(r[0], a[0]);
  shuf_11_dl(r[1], a[1]);
}

// a = < H | G | F | E | D | C | B | A >
// r = < F | E | F | E | D | C | D | C >
static inline void perm_1010_dl(__m512i *r, const __m512i *a)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  const __m512i a8 = a[8], a9 = a[9], a10 = a[10], a11 = a[11];
  const __m512i a12 = a[12], a13 = a[13], a14 = a[14], a15 = a[15];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;
  __m512i r8, r9, r10, r11, r12, r13, r14, r15;

  r0 = VPERM(a0, 0x44);
  r1 = VPERM(a1, 0x44);
  r2 = VPERM(a2, 0x44);
  r3 = VPERM(a3, 0x44);
  r4 = VPERM(a4, 0x44);
  r5 = VPERM(a5, 0x44);
  r6 = VPERM(a6, 0x44);
  r7 = VPERM(a7, 0x44);
  r8 = VPERM(a8, 0x44);
  r9 = VPERM(a9, 0x44);
  r10 = VPERM(a10, 0x44);
  r11 = VPERM(a11, 0x44);
  r12 = VPERM(a12, 0x44);
  r13 = VPERM(a13, 0x44);
  r14 = VPERM(a14, 0x44);
  r15 = VPERM(a15, 0x44);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  r[5] = r5;
  r[6] = r6;
  r[7] = r7;
  r[8] = r8;
  r[9] = r9;
  r[10] = r10;
  r[11] = r11;
  r[12] = r12;
  r[13] = r13;
  r[14] = r14;
  r[15] = r15;
}

static inline void perm_1010_fp2x2_8x1x1w(fp2x2_8x1x1w r, const fp2x2_8x1x1w a)
{
  perm_1010_dl(r[0], a[0]);
  perm_1010_dl(r[1], a[1]);
}

// a = < H | G | F | E | D | C | B | A >
// r = < F | E | H | G | B | A | D | C >
static inline void perm_1032_dl(__m512i *r, const __m512i *a)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  const __m512i a8 = a[8], a9 = a[9], a10 = a[10], a11 = a[11];
  const __m512i a12 = a[12], a13 = a[13], a14 = a[14], a15 = a[15];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;
  __m512i r8, r9, r10, r11, r12, r13, r14, r15;

  r0 = VPERM(a0, 0x4E);
  r1 = VPERM(a1, 0x4E);
  r2 = VPERM(a2, 0x4E);
  r3 = VPERM(a3, 0x4E);
  r4 = VPERM(a4, 0x4E);
  r5 = VPERM(a5, 0x4E);
  r6 = VPERM(a6, 0x4E);
  r7 = VPERM(a7, 0x4E);
  r8 = VPERM(a8, 0x4E);
  r9 = VPERM(a9, 0x4E);
  r10 = VPERM(a10, 0x4E);
  r11 = VPERM(a11, 0x4E);
  r12 = VPERM(a12, 0x4E);
  r13 = VPERM(a13, 0x4E);
  r14 = VPERM(a14, 0x4E);
  r15 = VPERM(a15, 0x4E);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  r[5] = r5;
  r[6] = r6;
  r[7] = r7;
  r[8] = r8;
  r[9] = r9;
  r[10] = r10;
  r[11] = r11;
  r[12] = r12;
  r[13] = r13;
  r[14] = r14;
  r[15] = r15;
}

static inline void perm_1032_fp2x2_8x1x1w(fp2x2_8x1x1w r, const fp2x2_8x1x1w a)
{
  perm_1032_dl(r[0], a[0]);
  perm_1032_dl(r[1], a[1]);
}

// a = < H | G | F | E | D | C | B | A >
// r = < F | F | E | E | B | B | A | A >
static inline void perm_1100_dl(__m512i *r, const __m512i *a)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  const __m512i a8 = a[8], a9 = a[9], a10 = a[10], a11 = a[11];
  const __m512i a12 = a[12], a13 = a[13], a14 = a[14], a15 = a[15];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;
  __m512i r8, r9, r10, r11, r12, r13, r14, r15;

  r0 = VPERM(a0, 0x50);
  r1 = VPERM(a1, 0x50);
  r2 = VPERM(a2, 0x50);
  r3 = VPERM(a3, 0x50);
  r4 = VPERM(a4, 0x50);
  r5 = VPERM(a5, 0x50);
  r6 = VPERM(a6, 0x50);
  r7 = VPERM(a7, 0x50);
  r8 = VPERM(a8, 0x50);
  r9 = VPERM(a9, 0x50);
  r10 = VPERM(a10, 0x50);
  r11 = VPERM(a11, 0x50);
  r12 = VPERM(a12, 0x50);
  r13 = VPERM(a13, 0x50);
  r14 = VPERM(a14, 0x50);
  r15 = VPERM(a15, 0x50);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  r[5] = r5;
  r[6] = r6;
  r[7] = r7;
  r[8] = r8;
  r[9] = r9;
  r[10] = r10;
  r[11] = r11;
  r[12] = r12;
  r[13] = r13;
  r[14] = r14;
  r[15] = r15;
}

// a = < H | G | F | E | D | C | B | A >
// r = < F | E | 0 | 0 | B | A | 0 | 0 >
static inline void perm_10zz_dl(__m512i *r, const __m512i *a)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  const __m512i a8 = a[8], a9 = a[9], a10 = a[10], a11 = a[11];
  const __m512i a12 = a[12], a13 = a[13], a14 = a[14], a15 = a[15];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;
  __m512i r8, r9, r10, r11, r12, r13, r14, r15;

  r0 = VZPERM(0xCC, a0, 0x44);
  r1 = VZPERM(0xCC, a1, 0x44);
  r2 = VZPERM(0xCC, a2, 0x44);
  r3 = VZPERM(0xCC, a3, 0x44);
  r4 = VZPERM(0xCC, a4, 0x44);
  r5 = VZPERM(0xCC, a5, 0x44);
  r6 = VZPERM(0xCC, a6, 0x44);
  r7 = VZPERM(0xCC, a7, 0x44);
  r8 = VZPERM(0xCC, a8, 0x44);
  r9 = VZPERM(0xCC, a9, 0x44);
  r10 = VZPERM(0xCC, a10, 0x44);
  r11 = VZPERM(0xCC, a11, 0x44);
  r12 = VZPERM(0xCC, a12, 0x44);
  r13 = VZPERM(0xCC, a13, 0x44);
  r14 = VZPERM(0xCC, a14, 0x44);
  r15 = VZPERM(0xCC, a15, 0x44);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  r[5] = r5;
  r[6] = r6;
  r[7] = r7;
  r[8] = r8;
  r[9] = r9;
  r[10] = r10;
  r[11] = r11;
  r[12] = r12;
  r[13] = r13;
  r[14] = r14;
  r[15] = r15;
}

// a = < H | G | F | E | D | C | B | A >
// r = < G | H | G | H | C | D | C | D >
static inline void perm_2323_dl(__m512i *r, const __m512i *a)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  const __m512i a8 = a[8], a9 = a[9], a10 = a[10], a11 = a[11];
  const __m512i a12 = a[12], a13 = a[13], a14 = a[14], a15 = a[15];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;
  __m512i r8, r9, r10, r11, r12, r13, r14, r15;

  r0 = VPERM(a0, 0xBB);
  r1 = VPERM(a1, 0xBB);
  r2 = VPERM(a2, 0xBB);
  r3 = VPERM(a3, 0xBB);
  r4 = VPERM(a4, 0xBB);
  r5 = VPERM(a5, 0xBB);
  r6 = VPERM(a6, 0xBB);
  r7 = VPERM(a7, 0xBB);
  r8 = VPERM(a8, 0xBB);
  r9 = VPERM(a9, 0xBB);
  r10 = VPERM(a10, 0xBB);
  r11 = VPERM(a11, 0xBB);
  r12 = VPERM(a12, 0xBB);
  r13 = VPERM(a13, 0xBB);
  r14 = VPERM(a14, 0xBB);
  r15 = VPERM(a15, 0xBB);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  r[5] = r5;
  r[6] = r6;
  r[7] = r7;
  r[8] = r8;
  r[9] = r9;
  r[10] = r10;
  r[11] = r11;
  r[12] = r12;
  r[13] = r13;
  r[14] = r14;
  r[15] = r15;
}

static inline void perm_2323_fp2x2_8x1x1w(fp2x2_8x1x1w r, const fp2x2_8x1x1w a)
{
  perm_2323_dl(r[0], a[0]);
  perm_2323_dl(r[1], a[1]);
}

// a = < H | G | F | E | D | C | B | A >
// r = < H | E | E | E | D | A | A | A >
static inline void perm_3000_dl(__m512i *r, const __m512i *a)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  const __m512i a8 = a[8], a9 = a[9], a10 = a[10], a11 = a[11];
  const __m512i a12 = a[12], a13 = a[13], a14 = a[14], a15 = a[15];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;
  __m512i r8, r9, r10, r11, r12, r13, r14, r15;

  r0 = VPERM(a0, 0xC0);
  r1 = VPERM(a1, 0xC0);
  r2 = VPERM(a2, 0xC0);
  r3 = VPERM(a3, 0xC0);
  r4 = VPERM(a4, 0xC0);
  r5 = VPERM(a5, 0xC0);
  r6 = VPERM(a6, 0xC0);
  r7 = VPERM(a7, 0xC0);
  r8 = VPERM(a8, 0xC0);
  r9 = VPERM(a9, 0xC0);
  r10 = VPERM(a10, 0xC0);
  r11 = VPERM(a11, 0xC0);
  r12 = VPERM(a12, 0xC0);
  r13 = VPERM(a13, 0xC0);
  r14 = VPERM(a14, 0xC0);
  r15 = VPERM(a15, 0xC0);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  r[5] = r5;
  r[6] = r6;
  r[7] = r7;
  r[8] = r8;
  r[9] = r9;
  r[10] = r10;
  r[11] = r11;
  r[12] = r12;
  r[13] = r13;
  r[14] = r14;
  r[15] = r15;
}

static inline void perm_3000_fp2x2_8x1x1w(fp2x2_8x1x1w r, const fp2x2_8x1x1w a)
{
  perm_3000_dl(r[0], a[0]);
  perm_3000_dl(r[1], a[1]);
}

// a = < H | G | F | E | D | C | B | A >
// r = < H | G | H | G | D | C | D | C >
static inline void perm_3232_dl(__m512i *r, const __m512i *a)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  const __m512i a8 = a[8], a9 = a[9], a10 = a[10], a11 = a[11];
  const __m512i a12 = a[12], a13 = a[13], a14 = a[14], a15 = a[15];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;
  __m512i r8, r9, r10, r11, r12, r13, r14, r15;

  r0 = VPERM(a0, 0xEE);
  r1 = VPERM(a1, 0xEE);
  r2 = VPERM(a2, 0xEE);
  r3 = VPERM(a3, 0xEE);
  r4 = VPERM(a4, 0xEE);
  r5 = VPERM(a5, 0xEE);
  r6 = VPERM(a6, 0xEE);
  r7 = VPERM(a7, 0xEE);
  r8 = VPERM(a8, 0xEE);
  r9 = VPERM(a9, 0xEE);
  r10 = VPERM(a10, 0xEE);
  r11 = VPERM(a11, 0xEE);
  r12 = VPERM(a12, 0xEE);
  r13 = VPERM(a13, 0xEE);
  r14 = VPERM(a14, 0xEE);
  r15 = VPERM(a15, 0xEE);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  r[5] = r5;
  r[6] = r6;
  r[7] = r7;
  r[8] = r8;
  r[9] = r9;
  r[10] = r10;
  r[11] = r11;
  r[12] = r12;
  r[13] = r13;
  r[14] = r14;
  r[15] = r15;
}

static inline void perm_3232_fp2x2_8x1x1w(fp2x2_8x1x1w r, const fp2x2_8x1x1w a)
{
  perm_3232_dl(r[0], a[0]);
  perm_3232_dl(r[1], a[1]);
}

// a = < H | G | F | E | D | C | B | A >
// r = < 0 | 0 | H | G | 0 | 0 | D | C >
static inline void perm_zz32_dl(__m512i *r, const __m512i *a)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  const __m512i a8 = a[8], a9 = a[9], a10 = a[10], a11 = a[11];
  const __m512i a12 = a[12], a13 = a[13], a14 = a[14], a15 = a[15];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;
  __m512i r8, r9, r10, r11, r12, r13, r14, r15;

  r0 = VZPERM(0x33, a0, 0xEE);
  r1 = VZPERM(0x33, a1, 0xEE);
  r2 = VZPERM(0x33, a2, 0xEE);
  r3 = VZPERM(0x33, a3, 0xEE);
  r4 = VZPERM(0x33, a4, 0xEE);
  r5 = VZPERM(0x33, a5, 0xEE);
  r6 = VZPERM(0x33, a6, 0xEE);
  r7 = VZPERM(0x33, a7, 0xEE);
  r8 = VZPERM(0x33, a8, 0xEE);
  r9 = VZPERM(0x33, a9, 0xEE);
  r10 = VZPERM(0x33, a10, 0xEE);
  r11 = VZPERM(0x33, a11, 0xEE);
  r12 = VZPERM(0x33, a12, 0xEE);
  r13 = VZPERM(0x33, a13, 0xEE);
  r14 = VZPERM(0x33, a14, 0xEE);
  r15 = VZPERM(0x33, a15, 0xEE);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  r[5] = r5;
  r[6] = r6;
  r[7] = r7;
  r[8] = r8;
  r[9] = r9;
  r[10] = r10;
  r[11] = r11;
  r[12] = r12;
  r[13] = r13;
  r[14] = r14;
  r[15] = r15;
}

static inline void perm_var_dl(__m512i *r, const __m512i *a, const __m512i mask)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  const __m512i a8 = a[8], a9 = a[9], a10 = a[10], a11 = a[11];
  const __m512i a12 = a[12], a13 = a[13], a14 = a[14], a15 = a[15];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;
  __m512i r8, r9, r10, r11, r12, r13, r14, r15;

  r0 = VPERMV(mask, a0);
  r1 = VPERMV(mask, a1);
  r2 = VPERMV(mask, a2);
  r3 = VPERMV(mask, a3);
  r4 = VPERMV(mask, a4);
  r5 = VPERMV(mask, a5);
  r6 = VPERMV(mask, a6);
  r7 = VPERMV(mask, a7);
  r8 = VPERMV(mask, a8);
  r9 = VPERMV(mask, a9);
  r10 = VPERMV(mask, a10);
  r11 = VPERMV(mask, a11);
  r12 = VPERMV(mask, a12);
  r13 = VPERMV(mask, a13);
  r14 = VPERMV(mask, a14);
  r15 = VPERMV(mask, a15);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  r[5] = r5;
  r[6] = r6;
  r[7] = r7;
  r[8] = r8;
  r[9] = r9;
  r[10] = r10;
  r[11] = r11;
  r[12] = r12;
  r[13] = r13;
  r[14] = r14;
  r[15] = r15;
}

static inline void perm_var_fp2x2_8x1x1w(fp2x2_8x1x1w r, const fp2x2_8x1x1w a, const __m512i mask)
{
  perm_var_dl(r[0], a[0], mask);
  perm_var_dl(r[1], a[1], mask);
}

// a = < H | G | F | E | D | C | B | A >
// b = < P | O | N | M | L | K | J | I >
// r = < H | G | F | E | D | C | B | I >
static inline void blend_0x01_dl(__m512i *r, const __m512i *a, const __m512i *b)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  const __m512i a8 = a[8], a9 = a[9], a10 = a[10], a11 = a[11];
  const __m512i a12 = a[12], a13 = a[13], a14 = a[14], a15 = a[15];
  const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
  const __m512i b4 = b[4], b5 = b[5], b6 = b[6], b7 = b[7];
  const __m512i b8 = b[8], b9 = b[9], b10 = b[10], b11 = b[11];
  const __m512i b12 = b[12], b13 = b[13], b14 = b[14], b15 = b[15];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;
  __m512i r8, r9, r10, r11, r12, r13, r14, r15;

  r0 = VMBLEND(0x01, a0, b0);
  r1 = VMBLEND(0x01, a1, b1);
  r2 = VMBLEND(0x01, a2, b2);
  r3 = VMBLEND(0x01, a3, b3);
  r4 = VMBLEND(0x01, a4, b4);
  r5 = VMBLEND(0x01, a5, b5);
  r6 = VMBLEND(0x01, a6, b6);
  r7 = VMBLEND(0x01, a7, b7);
  r8 = VMBLEND(0x01, a8, b8);
  r9 = VMBLEND(0x01, a9, b9);
  r10 = VMBLEND(0x01, a10, b10);
  r11 = VMBLEND(0x01, a11, b11);
  r12 = VMBLEND(0x01, a12, b12);
  r13 = VMBLEND(0x01, a13, b13);
  r14 = VMBLEND(0x01, a14, b14);
  r15 = VMBLEND(0x01, a15, b15);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  r[5] = r5;
  r[6] = r6;
  r[7] = r7;
  r[8] = r8;
  r[9] = r9;
  r[10] = r10;
  r[11] = r11;
  r[12] = r12;
  r[13] = r13;
  r[14] = r14;
  r[15] = r15;
}

static inline void blend_0x01_fp2x2_8x1x1w(fp2x2_8x1x1w r, const fp2x2_8x1x1w a, const fp2x2_8x1x1w b)
{
  blend_0x01_dl(r[0], a[0], b[0]);
  blend_0x01_dl(r[1], a[1], b[1]);
}

// a = < H | G | F | E | D | C | B | A >
// b = < P | O | N | M | L | K | J | I >
// r = < H | G | F | E | D | C | J | I >
static inline void blend_0x03_dl(__m512i *r, const __m512i *a, const __m512i *b)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  const __m512i a8 = a[8], a9 = a[9], a10 = a[10], a11 = a[11];
  const __m512i a12 = a[12], a13 = a[13], a14 = a[14], a15 = a[15];
  const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
  const __m512i b4 = b[4], b5 = b[5], b6 = b[6], b7 = b[7];
  const __m512i b8 = b[8], b9 = b[9], b10 = b[10], b11 = b[11];
  const __m512i b12 = b[12], b13 = b[13], b14 = b[14], b15 = b[15];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;
  __m512i r8, r9, r10, r11, r12, r13, r14, r15;

  r0 = VMBLEND(0x03, a0, b0);
  r1 = VMBLEND(0x03, a1, b1);
  r2 = VMBLEND(0x03, a2, b2);
  r3 = VMBLEND(0x03, a3, b3);
  r4 = VMBLEND(0x03, a4, b4);
  r5 = VMBLEND(0x03, a5, b5);
  r6 = VMBLEND(0x03, a6, b6);
  r7 = VMBLEND(0x03, a7, b7);
  r8 = VMBLEND(0x03, a8, b8);
  r9 = VMBLEND(0x03, a9, b9);
  r10 = VMBLEND(0x03, a10, b10);
  r11 = VMBLEND(0x03, a11, b11);
  r12 = VMBLEND(0x03, a12, b12);
  r13 = VMBLEND(0x03, a13, b13);
  r14 = VMBLEND(0x03, a14, b14);
  r15 = VMBLEND(0x03, a15, b15);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  r[5] = r5;
  r[6] = r6;
  r[7] = r7;
  r[8] = r8;
  r[9] = r9;
  r[10] = r10;
  r[11] = r11;
  r[12] = r12;
  r[13] = r13;
  r[14] = r14;
  r[15] = r15;
}

static inline void blend_0x03_fp2x2_8x1x1w(fp2x2_8x1x1w r, const fp2x2_8x1x1w a, const fp2x2_8x1x1w b)
{
  blend_0x03_dl(r[0], a[0], b[0]);
  blend_0x03_dl(r[1], a[1], b[1]);
}

// a = < H | G | F | E | D | C | B | A >
// b = < P | O | N | M | L | K | J | I >
// r = < H | G | F | E | L | K | J | I >
static inline void blend_0x0F_dl(__m512i *r, const __m512i *a, const __m512i *b)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  const __m512i a8 = a[8], a9 = a[9], a10 = a[10], a11 = a[11];
  const __m512i a12 = a[12], a13 = a[13], a14 = a[14], a15 = a[15];
  const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
  const __m512i b4 = b[4], b5 = b[5], b6 = b[6], b7 = b[7];
  const __m512i b8 = b[8], b9 = b[9], b10 = b[10], b11 = b[11];
  const __m512i b12 = b[12], b13 = b[13], b14 = b[14], b15 = b[15];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;
  __m512i r8, r9, r10, r11, r12, r13, r14, r15;

  r0 = VMBLEND(0x0F, a0, b0);
  r1 = VMBLEND(0x0F, a1, b1);
  r2 = VMBLEND(0x0F, a2, b2);
  r3 = VMBLEND(0x0F, a3, b3);
  r4 = VMBLEND(0x0F, a4, b4);
  r5 = VMBLEND(0x0F, a5, b5);
  r6 = VMBLEND(0x0F, a6, b6);
  r7 = VMBLEND(0x0F, a7, b7);
  r8 = VMBLEND(0x0F, a8, b8);
  r9 = VMBLEND(0x0F, a9, b9);
  r10 = VMBLEND(0x0F, a10, b10);
  r11 = VMBLEND(0x0F, a11, b11);
  r12 = VMBLEND(0x0F, a12, b12);
  r13 = VMBLEND(0x0F, a13, b13);
  r14 = VMBLEND(0x0F, a14, b14);
  r15 = VMBLEND(0x0F, a15, b15);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  r[5] = r5;
  r[6] = r6;
  r[7] = r7;
  r[8] = r8;
  r[9] = r9;
  r[10] = r10;
  r[11] = r11;
  r[12] = r12;
  r[13] = r13;
  r[14] = r14;
  r[15] = r15;
}

// a = < H | G | F | E | D | C | B | A >
// b = < P | O | N | M | L | K | J | I >
// r = < H | G | N | M | D | C | J | I >
static inline void blend_0x33_dl(__m512i *r, const __m512i *a, const __m512i *b)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  const __m512i a8 = a[8], a9 = a[9], a10 = a[10], a11 = a[11];
  const __m512i a12 = a[12], a13 = a[13], a14 = a[14], a15 = a[15];
  const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
  const __m512i b4 = b[4], b5 = b[5], b6 = b[6], b7 = b[7];
  const __m512i b8 = b[8], b9 = b[9], b10 = b[10], b11 = b[11];
  const __m512i b12 = b[12], b13 = b[13], b14 = b[14], b15 = b[15];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;
  __m512i r8, r9, r10, r11, r12, r13, r14, r15;

  r0 = VMBLEND(0x33, a0, b0);
  r1 = VMBLEND(0x33, a1, b1);
  r2 = VMBLEND(0x33, a2, b2);
  r3 = VMBLEND(0x33, a3, b3);
  r4 = VMBLEND(0x33, a4, b4);
  r5 = VMBLEND(0x33, a5, b5);
  r6 = VMBLEND(0x33, a6, b6);
  r7 = VMBLEND(0x33, a7, b7);
  r8 = VMBLEND(0x33, a8, b8);
  r9 = VMBLEND(0x33, a9, b9);
  r10 = VMBLEND(0x33, a10, b10);
  r11 = VMBLEND(0x33, a11, b11);
  r12 = VMBLEND(0x33, a12, b12);
  r13 = VMBLEND(0x33, a13, b13);
  r14 = VMBLEND(0x33, a14, b14);
  r15 = VMBLEND(0x33, a15, b15);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  r[5] = r5;
  r[6] = r6;
  r[7] = r7;
  r[8] = r8;
  r[9] = r9;
  r[10] = r10;
  r[11] = r11;
  r[12] = r12;
  r[13] = r13;
  r[14] = r14;
  r[15] = r15;
}

static inline void blend_0x33_fp2x2_8x1x1w(fp2x2_8x1x1w r, const fp2x2_8x1x1w a, const fp2x2_8x1x1w b)
{
  blend_0x33_dl(r[0], a[0], b[0]);
  blend_0x33_dl(r[1], a[1], b[1]);
}

// a = < H | G | F | E | D | C | B | A >
// b = < P | O | N | M | L | K | J | I >
// r = < H | O | F | M | D | K | B | I >
static inline void blend_0x55_dl(__m512i *r, const __m512i *a, const __m512i *b)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  const __m512i a8 = a[8], a9 = a[9], a10 = a[10], a11 = a[11];
  const __m512i a12 = a[12], a13 = a[13], a14 = a[14], a15 = a[15];
  const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
  const __m512i b4 = b[4], b5 = b[5], b6 = b[6], b7 = b[7];
  const __m512i b8 = b[8], b9 = b[9], b10 = b[10], b11 = b[11];
  const __m512i b12 = b[12], b13 = b[13], b14 = b[14], b15 = b[15];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;
  __m512i r8, r9, r10, r11, r12, r13, r14, r15;

  r0 = VMBLEND(0x55, a0, b0);
  r1 = VMBLEND(0x55, a1, b1);
  r2 = VMBLEND(0x55, a2, b2);
  r3 = VMBLEND(0x55, a3, b3);
  r4 = VMBLEND(0x55, a4, b4);
  r5 = VMBLEND(0x55, a5, b5);
  r6 = VMBLEND(0x55, a6, b6);
  r7 = VMBLEND(0x55, a7, b7);
  r8 = VMBLEND(0x55, a8, b8);
  r9 = VMBLEND(0x55, a9, b9);
  r10 = VMBLEND(0x55, a10, b10);
  r11 = VMBLEND(0x55, a11, b11);
  r12 = VMBLEND(0x55, a12, b12);
  r13 = VMBLEND(0x55, a13, b13);
  r14 = VMBLEND(0x55, a14, b14);
  r15 = VMBLEND(0x55, a15, b15);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  r[5] = r5;
  r[6] = r6;
  r[7] = r7;
  r[8] = r8;
  r[9] = r9;
  r[10] = r10;
  r[11] = r11;
  r[12] = r12;
  r[13] = r13;
  r[14] = r14;
  r[15] = r15;
}

static inline void blend_0x55_fp2x2_8x1x1w(fp2x2_8x1x1w r, const fp2x2_8x1x1w a, const fp2x2_8x1x1w b)
{
  blend_0x55_dl(r[0], a[0], b[0]);
  blend_0x55_dl(r[1], a[1], b[1]);
}

// a = < H | G | F | E | D | C | B | A >
// b = < P | O | N | M | L | K | J | I >
// r = < H | G | N | M | D | C | J | I >
static inline void blend_0xC0_dl(__m512i *r, const __m512i *a, const __m512i *b)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  const __m512i a8 = a[8], a9 = a[9], a10 = a[10], a11 = a[11];
  const __m512i a12 = a[12], a13 = a[13], a14 = a[14], a15 = a[15];
  const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
  const __m512i b4 = b[4], b5 = b[5], b6 = b[6], b7 = b[7];
  const __m512i b8 = b[8], b9 = b[9], b10 = b[10], b11 = b[11];
  const __m512i b12 = b[12], b13 = b[13], b14 = b[14], b15 = b[15];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;
  __m512i r8, r9, r10, r11, r12, r13, r14, r15;

  r0 = VMBLEND(0xC0, a0, b0);
  r1 = VMBLEND(0xC0, a1, b1);
  r2 = VMBLEND(0xC0, a2, b2);
  r3 = VMBLEND(0xC0, a3, b3);
  r4 = VMBLEND(0xC0, a4, b4);
  r5 = VMBLEND(0xC0, a5, b5);
  r6 = VMBLEND(0xC0, a6, b6);
  r7 = VMBLEND(0xC0, a7, b7);
  r8 = VMBLEND(0xC0, a8, b8);
  r9 = VMBLEND(0xC0, a9, b9);
  r10 = VMBLEND(0xC0, a10, b10);
  r11 = VMBLEND(0xC0, a11, b11);
  r12 = VMBLEND(0xC0, a12, b12);
  r13 = VMBLEND(0xC0, a13, b13);
  r14 = VMBLEND(0xC0, a14, b14);
  r15 = VMBLEND(0xC0, a15, b15);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  r[5] = r5;
  r[6] = r6;
  r[7] = r7;
  r[8] = r8;
  r[9] = r9;
  r[10] = r10;
  r[11] = r11;
  r[12] = r12;
  r[13] = r13;
  r[14] = r14;
  r[15] = r15;
}

// ----------------------------------------------------------------------------
// vector half-length transform

// a = < H | G | F | E | D | C | B | A >
// r = < F | E | F | E | B | A | B | A >
static inline void perm_1010_hl(__m512i *r, const __m512i *a)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  __m512i r0, r1, r2, r3;

  r0 = VPERM(a0, 0x44);
  r1 = VPERM(a1, 0x44);
  r2 = VPERM(a2, 0x44);
  r3 = VPERM(a3, 0x44);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
}

// a = < H | G | F | E | D | C | B | A >
// r = < H | G | H | G | D | C | D | C >
static inline void perm_3232_hl(__m512i *r, const __m512i *a)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  __m512i r0, r1, r2, r3;

  r0 = VPERM(a0, 0xEE);
  r1 = VPERM(a1, 0xEE);
  r2 = VPERM(a2, 0xEE);
  r3 = VPERM(a3, 0xEE);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
}

// a = < H | G | F | E | D | C | B | A >
// r = < 0 | 0 | H | G | 0 | 0 | D | C >
static inline void perm_zz32_hl(__m512i *r, const __m512i *a)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  __m512i r0, r1, r2, r3;

  r0 = VZPERM(0x33, a0, 0xEE);
  r1 = VZPERM(0x33, a1, 0xEE);
  r2 = VZPERM(0x33, a2, 0xEE);
  r3 = VZPERM(0x33, a3, 0xEE);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
}

static inline void conv_sltohl(__m512i *r, const __m512i *a)
{
  int i;

  for (i = 0; i < VWORDS; i++)
    blend_0x55_hl(r, &a[VWORDS], a);
}

// ----------------------------------------------------------------------------
// vector one-and-half-length transform

static inline void perm_var_vl(__m512i *r, const __m512i *a, const __m512i mask)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  const __m512i a8 = a[8], a9 = a[9], a10 = a[10], a11 = a[11];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7, r8, r9, r10, r11;

  r0 = VPERMV(mask, a0);
  r1 = VPERMV(mask, a1);
  r2 = VPERMV(mask, a2);
  r3 = VPERMV(mask, a3);
  r4 = VPERMV(mask, a4);
  r5 = VPERMV(mask, a5);
  r6 = VPERMV(mask, a6);
  r7 = VPERMV(mask, a7);
  r8 = VPERMV(mask, a8);
  r9 = VPERMV(mask, a9);
  r10 = VPERMV(mask, a10);
  r11 = VPERMV(mask, a11);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  r[5] = r5;
  r[6] = r6;
  r[7] = r7;
  r[8] = r8;
  r[9] = r9;
  r[10] = r10;
  r[11] = r11;
}

// a = < H | G | F | E | D | C | B | A >
// b = < P | O | N | M | L | K | J | I >
// r = < P | O | N | M | D | C | B | A >
static inline void blend_0x0F_vl(__m512i *r, const __m512i *a, const __m512i *b)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  const __m512i a8 = a[8], a9 = a[9], a10 = a[10], a11 = a[11];
  const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
  const __m512i b4 = b[4], b5 = b[5], b6 = b[6], b7 = b[7];
  const __m512i b8 = b[8], b9 = b[9], b10 = b[10], b11 = b[11];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7, r8, r9, r10, r11;

  r0 = VMBLEND(0x0F, a0, b0);
  r1 = VMBLEND(0x0F, a1, b1);
  r2 = VMBLEND(0x0F, a2, b2);
  r3 = VMBLEND(0x0F, a3, b3);
  r4 = VMBLEND(0x0F, a4, b4);
  r5 = VMBLEND(0x0F, a5, b5);
  r6 = VMBLEND(0x0F, a6, b6);
  r7 = VMBLEND(0x0F, a7, b7);
  r8 = VMBLEND(0x0F, a8, b8);
  r9 = VMBLEND(0x0F, a9, b9);
  r10 = VMBLEND(0x0F, a10, b10);
  r11 = VMBLEND(0x0F, a11, b11);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  r[5] = r5;
  r[6] = r6;
  r[7] = r7;
  r[8] = r8;
  r[9] = r9;
  r[10] = r10;
  r[11] = r11;
}

static inline void conv_dltovl(__m512i *r, const __m512i *a)
{
  const __m512i m0 = VSET(0, FMASK, 0, FMASK, 0, FMASK, 0, FMASK);
  int i;

  for (i = 0; i < VWORDS * 2; i++)
    r[i] = VAND(a[i], m0);
  blend_0x55_hl(&r[VWORDS * 2], &a[VWORDS * 3], &a[VWORDS * 2]);
}

// ----------------------------------------------------------------------------

#endif
