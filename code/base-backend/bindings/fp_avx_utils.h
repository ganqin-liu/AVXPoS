#ifndef _FP_AVX_UTILS_H
#define _FP_AVX_UTILS_H

void conv_64to48_fp(uint64_t *r, const uint64_t *a);
void conv_64to48_fp_8x1w(__m512i *r, const __m512i *a);
void conv_64to48_fp_4x2w(__m512i *r, const __m512i *a);
void conv_64to48_fp_2x2w(__m256i *r, const __m256i *a);
void conv_64to48_mpi(uint64_t *r, const uint64_t *a, int rlen, int alen);
void conv_48to64_fp(uint64_t *r, const uint64_t *a);
void conv_48to64_fp_8x1w(__m512i *r, const __m512i *a);
void conv_48to64_fp_4x2w(__m512i *r, const __m512i *a);
void conv_48to64_fp_2x2w(__m256i *r, const __m256i *a);
void conv_48to64_mpi(uint64_t *r, const uint64_t *a, int rlen, int alen);
void carryp_mpi48(uint64_t *a);
void carryp_fp_4x2w(__m512i *a);
void conv_64to52_fp(uint64_t *r, const uint64_t *a);
void conv_64to52_fp_8x1w(__m512i *r, const __m512i *a);
void conv_64to52_fp_4x2w(__m512i *r, const __m512i *a);
void conv_52to64_fp(uint64_t *r, const uint64_t *a);
void conv_52to64_fp_8x1w(__m512i *r, const __m512i *a);
void conv_52to64_fp_4x2w(__m512i *r, const __m512i *a);
void get_channel_8x1w(uint64_t *r, const __m512i *a, int ch);
void get_channel_2x2w(uint64_t *r, const __m256i *a, int ch);
void set_channel_2x2w(__m256i *a, const uint64_t *r, int ch);
void get_channel_4x2w(uint64_t *r, const __m512i *a, int ch);
void set_channel_4x2w(__m512i *a, const uint64_t *r, int ch);
void set_channel_8x1w(__m512i *a, const uint64_t *r, int ch);

#endif
