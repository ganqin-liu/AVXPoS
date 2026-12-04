#include "hash8_internal.h"
#include <string.h>

/* Both SHA implementations already exist in the reference. The scalar
 * SHA path is faster on the measured Ice Lake/GCC host and is the default.
 * Keep vector b1..b8 expansion as an explicit test/measurement control.
 * Field and point arithmetic is R52 in both cases. */
extern void bench_expand_message_xmd_8x(size_t,unsigned char [8][256],
    const unsigned char *const [8],const size_t [8],const unsigned char *const [8],const size_t [8],
    const unsigned char *,size_t);

void avxpos4_r52_g2_hash_to_field8_mode(uint64_t u0[128],uint64_t u1[128],
    const unsigned char *const msg[8],const size_t msg_len[8],const unsigned char *dst,size_t dst_len,
    const unsigned char *const aug[8],const size_t aug_len[8],unsigned xmd8)
{
    unsigned char uniform[8][256];
    if (xmd8) bench_expand_message_xmd_8x(256,uniform,aug,aug_len,msg,msg_len,dst,dst_len);
    else for (unsigned lane=0;lane<8;++lane) {
        const unsigned char *a=aug?aug[lane]:NULL,*m=msg?msg[lane]:NULL;
        size_t al=a&&aug_len?aug_len[lane]:0,ml=m&&msg_len?msg_len[lane]:0;
        expand_message_xmd(uniform[lane],256,a,al,m,ml,dst,dst?dst_len:0);
    }
    avxpos4_r52_g2_reduce_uniform8(u0,u1,uniform);
}

void avxpos4_r52_g2_hash_to_field8(uint64_t u0[128],uint64_t u1[128],
    const unsigned char *const msg[8],const size_t msg_len[8],const unsigned char *dst,size_t dst_len,
    const unsigned char *const aug[8],const size_t aug_len[8])
{ avxpos4_r52_g2_hash_to_field8_mode(u0,u1,msg,msg_len,dst,dst_len,aug,aug_len,0); }

void avxpos4_hash_to_g2_8x_mode(blst_p2 out[8],
    const unsigned char *const msg[8],const size_t msg_len[8],const unsigned char *dst,size_t dst_len,
    const unsigned char *const aug[8],const size_t aug_len[8],unsigned xmd8)
{
    uint64_t u0[128],u1[128],mont[8][6];avxpos4_g2_jac8 point;
    avxpos4_r52_g2_hash_to_field8_mode(u0,u1,msg,msg_len,dst,dst_len,aug,aug_len,xmd8);
    avxpos4_r52_g2_map8(&point,u0,u1);
    for (unsigned xyz=0;xyz<3;++xyz) for (unsigned c=0;c<2;++c) {
        const uint64_t *source=(xyz==0?point.x:xyz==1?point.y:point.z)+64*c;
        (void)avxpos4_to_mont384(mont,source,52);
        for (unsigned lane=0;lane<8;++lane) {
            blst_fp2 *target=xyz==0?&out[lane].x:xyz==1?&out[lane].y:&out[lane].z;
            memcpy(target->fp[c].l,mont[lane],sizeof(mont[lane]));
        }
    }
}

void avxpos4_hash_to_g2_8x(blst_p2 out[8],
    const unsigned char *const msg[8],const size_t msg_len[8],const unsigned char *dst,size_t dst_len,
    const unsigned char *const aug[8],const size_t aug_len[8])
{ avxpos4_hash_to_g2_8x_mode(out,msg,msg_len,dst,dst_len,aug,aug_len,0); }
