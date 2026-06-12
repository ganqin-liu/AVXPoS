#include "fp12_avx.h"

void conv_64to48_fp(uint64_t *r, const uint64_t *a)
{
  r[0] = a[0] & BMASK;
  r[1] = ((a[0] >> 48) | (a[1] << 16)) & BMASK;
  r[2] = ((a[1] >> 32) | (a[2] << 32)) & BMASK;
  r[3] = (a[2] >> 16) & BMASK;
  r[4] = a[3] & BMASK;
  r[5] = ((a[3] >> 48) | (a[4] << 16)) & BMASK;
  r[6] = ((a[4] >> 32) | (a[5] << 32)) & BMASK;
  r[7] = (a[5] >> 16) & BMASK;
}

void conv_64to48_fp_8x1w(__m512i *r, const __m512i *a)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2];
  const __m512i a3 = a[3], a4 = a[4], a5 = a[5];
  const __m512i bmask = VSET1(BMASK);
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;

  r0 = VAND(a0, bmask);
  r1 = VAND(VOR(VSHR(a0, 48), VSHL(a1, 16)), bmask);
  r2 = VAND(VOR(VSHR(a1, 32), VSHL(a2, 32)), bmask);
  r3 = VAND(VSHR(a2, 16), bmask);
  r4 = VAND(a3, bmask);
  r5 = VAND(VOR(VSHR(a3, 48), VSHL(a4, 16)), bmask);
  r6 = VAND(VOR(VSHR(a4, 32), VSHL(a5, 32)), bmask);
  r7 = VAND(VSHR(a5, 16), bmask);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  r[5] = r5;
  r[6] = r6;
  r[7] = r7;
}

void conv_64to48_fp_4x2w(__m512i *r, const __m512i *a)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2];
  const __m512i bmask = VSET1(BMASK);
  __m512i r0, r1, r2, r3;

  r0 = VAND(a0, bmask);
  r1 = VAND(VOR(VSHR(a0, 48), VSHL(a1, 16)), bmask);
  r2 = VAND(VOR(VSHR(a1, 32), VSHL(a2, 32)), bmask);
  r3 = VAND(VSHR(a2, 16), bmask);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
}

void conv_64to48_fp_2x2w(__m256i *r, const __m256i *a)
{
  const __m256i a0 = a[0], a1 = a[1], a2 = a[2];
  const __m256i bmask = VSET1256(BMASK);
  __m256i r0, r1, r2, r3;

  r0 = VAND256(a0, bmask);
  r1 = VAND256(VOR256(VSHR256(a0, 48), VSHL256(a1, 16)), bmask);
  r2 = VAND256(VOR256(VSHR256(a1, 32), VSHL256(a2, 32)), bmask);
  r3 = VAND256(VSHR256(a2, 16), bmask);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
}

void conv_64to48_mpi(uint64_t *r, const uint64_t *a, int rlen, int alen)
{
  int i, j, shr_pos, shl_pos;
  uint64_t word, temp;

  i = j = 0;
  shr_pos = 64;
  shl_pos = 0;
  temp = 0;
  while ((i < rlen) && (j < alen))
  {
    word = ((temp >> shr_pos) | (a[j] << shl_pos));
    r[i] = (word & BMASK);
    shr_pos -= 16, shl_pos += 16;
    if ((shr_pos > 0) && (shl_pos < 64))
      temp = a[j++];
    if (shr_pos <= 0)
      shr_pos += 64;
    if (shl_pos >= 64)
      shl_pos -= 64;
    // Any shift past 63 is undefined!
    if (shr_pos == 64)
      temp = 0;
    i++;
  }
  if (i < rlen)
    r[i++] = ((temp >> shr_pos) & BMASK);
  for (; i < rlen; i++)
    r[i] = 0;
}

void conv_48to64_fp(uint64_t *r, const uint64_t *a)
{
  r[0] = (a[1] << 48) | a[0];
  r[1] = (a[2] << 32) | a[1] >> 16;
  r[2] = (a[3] << 16) | a[2] >> 32;
  r[3] = (a[5] << 48) | a[4];
  r[4] = (a[6] << 32) | a[5] >> 16;
  r[5] = (a[7] << 16) | a[6] >> 32;
}

void conv_48to64_fp_8x1w(__m512i *r, const __m512i *a)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  __m512i r0, r1, r2, r3, r4, r5;

  r0 = VOR(VSHL(a1, 48), a0);
  r1 = VOR(VSHL(a2, 32), VSHR(a1, 16));
  r2 = VOR(VSHL(a3, 16), VSHR(a2, 32));
  r3 = VOR(VSHL(a5, 48), a4);
  r4 = VOR(VSHL(a6, 32), VSHR(a5, 16));
  r5 = VOR(VSHL(a7, 16), VSHR(a6, 32));

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  r[5] = r5;
}

void conv_48to64_fp_4x2w(__m512i *r, const __m512i *a)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  __m512i r0, r1, r2;

  r0 = VOR(VSHL(a1, 48), a0);
  r1 = VOR(VSHL(a2, 32), VSHR(a1, 16));
  r2 = VOR(VSHL(a3, 16), VSHR(a2, 32));

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
}

void conv_48to64_fp_2x2w(__m256i *r, const __m256i *a)
{
  const __m256i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  __m256i r0, r1, r2;

  r0 = VOR256(VSHL256(a1, 48), a0);
  r1 = VOR256(VSHL256(a2, 32), VSHR256(a1, 16));
  r2 = VOR256(VSHL256(a3, 16), VSHR256(a2, 32));

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
}

void conv_48to64_mpi(uint64_t *r, const uint64_t *a, int rlen, int alen)
{
  int i, j, bits_in_word, bits_to_shift;
  uint64_t word;

  i = j = 0;
  bits_in_word = bits_to_shift = 0;
  word = 0;
  while ((i < rlen) && (j < alen))
  {
    word |= (a[j] << bits_in_word);
    bits_to_shift = (64 - bits_in_word);
    bits_in_word += 48;
    if (bits_in_word >= 64)
    {
      r[i++] = word;
      word = ((bits_to_shift > 0) ? (a[j] >> bits_to_shift) : 0);
      bits_in_word = ((bits_to_shift > 0) ? (48 - bits_to_shift) : 0);
    }
    j++;
  }
  if (i < rlen)
    r[i++] = word;
  for (; i < rlen; i++)
    r[i] = 0;
}

void carryp_mpi48(uint64_t *a)
{
  int i;

  for (i = 0; i < NWORDS - 1; i++)
  {
    a[i + 1] += a[i] >> BRADIX;
    a[i] &= BMASK;
  }
}

void carryp_fp_4x2w(__m512i *a)
{
  __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i bmask = VSET1(BMASK);

  a1 = VADD(a1, VSRA(a0, BRADIX));
  a0 = VAND(a0, bmask);
  a2 = VADD(a2, VSRA(a1, BRADIX));
  a1 = VAND(a1, bmask);
  a3 = VADD(a3, VSRA(a2, BRADIX));
  a2 = VAND(a2, bmask);

  a[0] = a0;
  a[1] = a1;
  a[2] = a2;
  a[3] = a3;
}

void conv_64to52_fp(uint64_t *r, const uint64_t *a)
{
  r[0] = a[0] & 0xFFFFFFFFFFFFFULL;
  r[1] = ((a[0] >> 52) | (a[1] << 12)) & 0xFFFFFFFFFFFFFULL;
  r[2] = ((a[1] >> 40) | (a[2] << 24)) & 0xFFFFFFFFFFFFFULL;
  r[3] = ((a[2] >> 28) | (a[3] << 36)) & 0xFFFFFFFFFFFFFULL;
  r[4] = ((a[3] >> 16) | (a[4] << 48)) & 0xFFFFFFFFFFFFFULL;
  r[5] = (a[4] >> 4) & 0xFFFFFFFFFFFFFULL;
  r[6] = ((a[4] >> 56) | (a[5] << 8)) & 0xFFFFFFFFFFFFFULL;
  r[7] = (a[5] >> 44) & 0xFFFFFFFFFFFFFULL;
}

void conv_64to52_fp_8x1w(__m512i *r, const __m512i *a)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2];
  const __m512i a3 = a[3], a4 = a[4], a5 = a[5];
  const __m512i bmask = VSET1(0xFFFFFFFFFFFFFULL);
  __m512i r0, r1, r2, r3, r4, r5, r6, r7;

  r0 = VAND(a0, bmask);
  r1 = VAND(VOR(VSHR(a0, 52), VSHL(a1, 12)), bmask);
  r2 = VAND(VOR(VSHR(a1, 40), VSHL(a2, 24)), bmask);
  r3 = VAND(VOR(VSHR(a2, 28), VSHL(a3, 36)), bmask);
  r4 = VAND(VOR(VSHR(a3, 16), VSHL(a4, 48)), bmask);
  r5 = VAND(VSHR(a4, 4), bmask);
  r6 = VAND(VOR(VSHR(a4, 56), VSHL(a5, 8)), bmask);
  r7 = VAND(VSHR(a5, 44), bmask);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  r[5] = r5;
  r[6] = r6;
  r[7] = r7;
}

void conv_64to52_fp_4x2w(__m512i *r, const __m512i *a)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2];
  const __m512i bmask = VSET1(0xFFFFFFFFFFFFFULL);
  __m512i r0, r1, r2, r3;

  r0 = VAND(a0, bmask);
  r1 = VAND(VOR(VSHR(a0, 52), VSHL(a1, 12)), bmask);
  r2 = VAND(VOR(VSHR(a1, 40), VSHL(a2, 24)), bmask);
  r3 = VAND(VSHR(a2, 28), bmask);

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
}

void conv_52to64_fp(uint64_t *r, const uint64_t *a)
{
  r[0] = (a[1] << 52) | a[0];
  r[1] = (a[2] << 40) | (a[1] >> 12);
  r[2] = (a[3] << 28) | (a[2] >> 24);
  r[3] = (a[4] << 16) | (a[3] >> 36);
  r[4] = (a[6] << 56) | (a[5] << 4) | (a[4] >> 48);
  r[5] = (a[7] << 44) | (a[6] >> 8);
}

void conv_52to64_fp_8x1w(__m512i *r, const __m512i *a)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
  __m512i r0, r1, r2, r3, r4, r5;

  r0 = VOR(VSHL(a1, 52), a0);
  r1 = VOR(VSHL(a2, 40), VSHR(a1, 12));
  r2 = VOR(VSHL(a3, 28), VSHR(a2, 24));
  r3 = VOR(VSHL(a4, 16), VSHR(a3, 36));
  r4 = VOR(VSHL(a6, 56), VOR(VSHL(a5, 4), VSHR(a4, 48)));
  r5 = VOR(VSHL(a7, 44), VSHR(a6, 8));

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  r[5] = r5;
}

void conv_52to64_fp_4x2w(__m512i *r, const __m512i *a)
{
  const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
  __m512i r0, r1, r2;

  r0 = VOR(VSHL(a1, 52), a0);
  r1 = VOR(VSHL(a2, 40), VSHR(a1, 12));
  r2 = VOR(VSHL(a3, 28), VSHR(a2, 24));

  r[0] = r0;
  r[1] = r1;
  r[2] = r2;
}

void get_channel_8x1w(uint64_t *r, const __m512i *a, const int ch)
{
  int i;

  for (i = 0; i < NWORDS; i++)
  {
    r[i] = ((uint64_t *)&a[i])[ch];
  }
}
void get_channel_2x2w(uint64_t *r, const __m256i *a, const int ch)
{
  int i;

  for (i = 0; i < VWORDS; i++)
  {
    r[i] = ((uint64_t *)&a[i])[ch];
    r[i + VWORDS] = ((uint64_t *)&a[i])[ch + 1];
  }
}
void set_channel_2x2w(__m256i *a, const uint64_t *r, const int ch)
{
  int i;
  for (i = 0; i < VWORDS; i++)
  {
    ((uint64_t *)&a[i])[ch] = r[i];
    ((uint64_t *)&a[i])[ch + 1] = r[i + VWORDS];
  }
}
void get_channel_4x2w(uint64_t *r, const __m512i *a, const int ch)
{
  int i;

  for (i = 0; i < VWORDS; i++)
  {
    r[i] = ((uint64_t *)&a[i])[ch];
    r[i + VWORDS] = ((uint64_t *)&a[i])[ch + 1];
  }
}
void set_channel_4x2w(__m512i *a, const uint64_t *r, const int ch)
{
  int i;
  for (i = 0; i < VWORDS; i++)
  {
    ((uint64_t *)&a[i])[ch] = r[i];
    ((uint64_t *)&a[i])[ch + 1] = r[i + VWORDS];
  }
}
void set_channel_8x1w(__m512i *a, const uint64_t *r, const int ch)
{
  int i;
  for (i = 0; i < NWORDS; i++)
  {
    ((uint64_t *)&a[i])[ch] = r[i];
  }
}
