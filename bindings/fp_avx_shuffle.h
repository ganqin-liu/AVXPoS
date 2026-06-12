#ifndef _FP_AVX_SHUFFLE_H
#define _FP_AVX_SHUFFLE_H

// a = < H | G | F | E | D | C | B | A >
// r = < F | E | H | G | B | A | D | C >
static inline void perm_1032(__m512i *r, const __m512i *a)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;

  r0 = VPERM(a0, 0x4E);
  r1 = VPERM(a1, 0x4E);
  r2 = VPERM(a2, 0x4E);
  r3 = VPERM(a3, 0x4E);
  r4 = VPERM(a4, 0x4E);
  r5 = VPERM(a5, 0x4E);
  r6 = VPERM(a6, 0x4E);
  r7 = VPERM(a7, 0x4E);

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
// r = < F | E | H | G | B | A | D | C >
static inline void perm_1032_hl(__m512i *r, const __m512i *a)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];

  __m512i r0, r1, r2, r3;

  r0 = VPERM(a0, 0x4E);
  r1 = VPERM(a1, 0x4E);
  r2 = VPERM(a2, 0x4E);
  r3 = VPERM(a3, 0x4E);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
}
// a = < H | G | F | E  >
// r = < F | E | H | G  >
static inline void perm256_1032_hl(__m256i *r, const __m256i *a)
{
  const __m256i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];

  __m256i r0, r1, r2, r3;

  r0 = VPERM256(a0, 0x4E);
  r1 = VPERM256(a1, 0x4E);
  r2 = VPERM256(a2, 0x4E);
  r3 = VPERM256(a3, 0x4E);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
}
// a = < H | G | F | E  >
// r = < F | E | F | E  >
static inline void perm256_1010_hl(__m256i *r, const __m256i *a)
{
  const __m256i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];

  __m256i r0, r1, r2, r3;

  r0 = VPERM256(a0, 0x44);
  r1 = VPERM256(a1, 0x44);
  r2 = VPERM256(a2, 0x44);
  r3 = VPERM256(a3, 0x44);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
}

static inline void perm256_3232_hl(__m256i *r, const __m256i *a)
{
  const __m256i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];

  __m256i r0, r1, r2, r3;

  r0 = VPERM256(a0, 0xEE);
  r1 = VPERM256(a1, 0xEE);
  r2 = VPERM256(a2, 0xEE);
  r3 = VPERM256(a3, 0xEE);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
}
// a = < H | G | F | E | D | C | B | A >
// b = < P | O | N | M | L | K | J | I >
// r = < H | G | N | M | D | C | J | I >
static inline void blend_0x33_hl(__m512i *r, const __m512i *a, const __m512i *b)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
  __m512i r0, r1, r2, r3;

  r0 = VMBLEND(0x33, a0, b0);
  r1 = VMBLEND(0x33, a1, b1);
  r2 = VMBLEND(0x33, a2, b2);
  r3 = VMBLEND(0x33, a3, b3);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
}

// a = < H | G | F | E | D | C | B | A >
// b = < P | O | N | M | L | K | J | I >
// r = < H | G | F | E | L | K | J | I >
static inline void blend_0x0F(__m512i *r, const __m512i *a, const __m512i *b)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
  const __m512i b4 = b[4], b5 = b[5], b6 = b[6], b7 = b[7];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;

  r0 = VMBLEND(0x0F, a0, b0);
  r1 = VMBLEND(0x0F, a1, b1);
  r2 = VMBLEND(0x0F, a2, b2);
  r3 = VMBLEND(0x0F, a3, b3);
  r4 = VMBLEND(0x0F, a4, b4);
  r5 = VMBLEND(0x0F, a5, b5);
  r6 = VMBLEND(0x0F, a6, b6);
  r7 = VMBLEND(0x0F, a7, b7);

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
// r = < H | G | F | E | L | K | B | A >
static inline void blend_0x0C(__m512i *r, const __m512i *a, const __m512i *b)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
  const __m512i b4 = b[4], b5 = b[5], b6 = b[6], b7 = b[7];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;

  r0 = VMBLEND(0x0C, a0, b0);
  r1 = VMBLEND(0x0C, a1, b1);
  r2 = VMBLEND(0x0C, a2, b2);
  r3 = VMBLEND(0x0C, a3, b3);
  r4 = VMBLEND(0x0C, a4, b4);
  r5 = VMBLEND(0x0C, a5, b5);
  r6 = VMBLEND(0x0C, a6, b6);
  r7 = VMBLEND(0x0C, a7, b7);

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
// r = < H | G | F | E | D | C | J | I >
static inline void blend_0x03(__m512i *r, const __m512i *a, const __m512i *b)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
  const __m512i b4 = b[4], b5 = b[5], b6 = b[6], b7 = b[7];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;

  r0 = VMBLEND(0x03, a0, b0);
  r1 = VMBLEND(0x03, a1, b1);
  r2 = VMBLEND(0x03, a2, b2);
  r3 = VMBLEND(0x03, a3, b3);
  r4 = VMBLEND(0x03, a4, b4);
  r5 = VMBLEND(0x03, a5, b5);
  r6 = VMBLEND(0x03, a6, b6);
  r7 = VMBLEND(0x03, a7, b7);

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
// r = < H | G | N | M | D | C | J | I >
static inline void blend_0x33(__m512i *r, const __m512i *a, const __m512i *b)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
  const __m512i b4 = b[4], b5 = b[5], b6 = b[6], b7 = b[7];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;

  r0 = VMBLEND(0x33, a0, b0);
  r1 = VMBLEND(0x33, a1, b1);
  r2 = VMBLEND(0x33, a2, b2);
  r3 = VMBLEND(0x33, a3, b3);
  r4 = VMBLEND(0x33, a4, b4);
  r5 = VMBLEND(0x33, a5, b5);
  r6 = VMBLEND(0x33, a6, b6);
  r7 = VMBLEND(0x33, a7, b7);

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
// r = < H | G | N | M | D | C | B | A >
static inline void blend_0x30(__m512i *r, const __m512i *a, const __m512i *b)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
  const __m512i b4 = b[4], b5 = b[5], b6 = b[6], b7 = b[7];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;

  r0 = VMBLEND(0x30, a0, b0);
  r1 = VMBLEND(0x30, a1, b1);
  r2 = VMBLEND(0x30, a2, b2);
  r3 = VMBLEND(0x30, a3, b3);
  r4 = VMBLEND(0x30, a4, b4);
  r5 = VMBLEND(0x30, a5, b5);
  r6 = VMBLEND(0x30, a6, b6);
  r7 = VMBLEND(0x30, a7, b7);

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
// r = < H | O | F | M | D | K | B | I >
static inline void blend_0x55_hl(__m512i *r, const __m512i *a, const __m512i *b)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
  __m512i r0, r1, r2, r3;

  r0 = VMBLEND(0x55, a0, b0);
  r1 = VMBLEND(0x55, a1, b1);
  r2 = VMBLEND(0x55, a2, b2);
  r3 = VMBLEND(0x55, a3, b3);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
}

static inline void blend_0x55_hhl(__m512i *r, const __m512i *a, const __m512i *b)
{
  const __m512i a0 = a[0], a1 = a[1];
  const __m512i b0 = b[0], b1 = b[1];
  __m512i r0, r1;

  r0 = VMBLEND(0x55, a0, b0);
  r1 = VMBLEND(0x55, a1, b1);

  r[0] = r0;
  r[1] = r1;
}

// a = < H | G | F | E | D | C | B | A >
// b = < P | O | N | M | L | K | J | I >
// r = < P | O | F | E | D | C | B | A >
static inline void blend_0xC0(__m512i *r, const __m512i *a, const __m512i *b)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
  const __m512i b4 = b[4], b5 = b[5], b6 = b[6], b7 = b[7];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;

  r0 = VMBLEND(0xC0, a0, b0);
  r1 = VMBLEND(0xC0, a1, b1);
  r2 = VMBLEND(0xC0, a2, b2);
  r3 = VMBLEND(0xC0, a3, b3);
  r4 = VMBLEND(0xC0, a4, b4);
  r5 = VMBLEND(0xC0, a5, b5);
  r6 = VMBLEND(0xC0, a6, b6);
  r7 = VMBLEND(0xC0, a7, b7);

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
// r = < P | O | F | E | D | C | J | I >
static inline void blend_0xC3(__m512i *r, const __m512i *a, const __m512i *b)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
  const __m512i b4 = b[4], b5 = b[5], b6 = b[6], b7 = b[7];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;

  r0 = VMBLEND(0xC3, a0, b0);
  r1 = VMBLEND(0xC3, a1, b1);
  r2 = VMBLEND(0xC3, a2, b2);
  r3 = VMBLEND(0xC3, a3, b3);
  r4 = VMBLEND(0xC3, a4, b4);
  r5 = VMBLEND(0xC3, a5, b5);
  r6 = VMBLEND(0xC3, a6, b6);
  r7 = VMBLEND(0xC3, a7, b7);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  r[5] = r5;
  r[6] = r6;
  r[7] = r7;
}

static inline void perm_var(__m512i *r, const __m512i *a, const __m512i mask)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;

  r0 = VPERMV(mask, a0);
  r1 = VPERMV(mask, a1);
  r2 = VPERMV(mask, a2);
  r3 = VPERMV(mask, a3);
  r4 = VPERMV(mask, a4);
  r5 = VPERMV(mask, a5);
  r6 = VPERMV(mask, a6);
  r7 = VPERMV(mask, a7);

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
// r = < H | G | F | E | L | K | J | I >
static inline void blend_0x0F_hl(__m512i *r, const __m512i *a, const __m512i *b)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
  __m512i r0, r1, r2, r3;

  r0 = VMBLEND(0x0F, a0, b0);
  r1 = VMBLEND(0x0F, a1, b1);
  r2 = VMBLEND(0x0F, a2, b2);
  r3 = VMBLEND(0x0F, a3, b3);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
}
// a = < H | G | F | E >
// b = < P | O | N | M >
// r = < H | G | n | m >
static inline void blend256_0x0F_hl(__m256i *r, const __m256i *a, const __m256i *b)
{
  const __m256i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m256i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
  __m256i r0, r1, r2, r3;

  r0 = VMBLEND256(0x0F, a0, b0);
  r1 = VMBLEND256(0x0F, a1, b1);
  r2 = VMBLEND256(0x0F, a2, b2);
  r3 = VMBLEND256(0x0F, a3, b3);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
}
static inline void blend_0x0F_hhl(__m512i *r, const __m512i *a, const __m512i *b)
{
  const __m512i a0 = a[0], a1 = a[1];
  const __m512i b0 = b[0], b1 = b[1];
  __m512i r0, r1;

  r0 = VMBLEND(0x0F, a0, b0);
  r1 = VMBLEND(0x0F, a1, b1);

  r[0] = r0;
  r[1] = r1;
}
static inline void blend_m_hl(__m512i *r, const __m512i *a, const __m512i *b, uint8_t m)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
  __m512i r0, r1, r2, r3;

  r0 = VMBLEND(m, a0, b0);
  r1 = VMBLEND(m, a1, b1);
  r2 = VMBLEND(m, a2, b2);
  r3 = VMBLEND(m, a3, b3);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
}
static inline void blend256_m_hl(__m256i *r, const __m256i *a, const __m256i *b, uint8_t m)
{
  const __m256i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m256i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
  __m256i r0, r1, r2, r3;

  r0 = VMBLEND256(m, a0, b0);
  r1 = VMBLEND256(m, a1, b1);
  r2 = VMBLEND256(m, a2, b2);
  r3 = VMBLEND256(m, a3, b3);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
}
static inline void perm_var_hl(__m512i *r, const __m512i *a, const __m512i mask)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  __m512i r0, r1, r2, r3;

  r0 = VPERMV(mask, a0);
  r1 = VPERMV(mask, a1);
  r2 = VPERMV(mask, a2);
  r3 = VPERMV(mask, a3);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
}

static inline void perm_var_hhl(__m512i *r, const __m512i *a, const __m512i mask)
{
  const __m512i a0 = a[0], a1 = a[1];
  __m512i r0, r1;

  r0 = VPERMV(mask, a0);
  r1 = VPERMV(mask, a1);

  r[0] = r0;
  r[1] = r1;
}

#endif
