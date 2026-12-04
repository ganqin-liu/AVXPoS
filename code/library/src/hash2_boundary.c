#include "hash2_internal.h"
#include <string.h>

void avxpos4_r52_g2_hash_to_field2(uint64_t u0[32],uint64_t u1[32],
    const unsigned char *const msg[2],const size_t msg_len[2],const unsigned char *dst,size_t dst_len,
    const unsigned char *const aug[2],const size_t aug_len[2])
{
    unsigned char uniform[2][256];
    for (unsigned lane=0;lane<2;++lane) {
        const unsigned char *a=aug?aug[lane]:NULL,*m=msg?msg[lane]:NULL;
        size_t al=a&&aug_len?aug_len[lane]:0,ml=m&&msg_len?msg_len[lane]:0;
        expand_message_xmd(uniform[lane],256,a,al,m,ml,dst,dst?dst_len:0);
    }
    avxpos4_r52_g2_reduce_uniform2(u0,u1,(const unsigned char (*)[256])uniform);
}

void avxpos4_hash_to_g2_2x(blst_p2 out[2],const unsigned char *const msg[2],const size_t msg_len[2],
    const unsigned char *dst,size_t dst_len,const unsigned char *const aug[2],const size_t aug_len[2])
{
    uint64_t u0[32],u1[32];avxpos4_g2_jac2 point;
    avxpos4_r52_g2_hash_to_field2(u0,u1,msg,msg_len,dst,dst_len,aug,aug_len);
    avxpos4_r52_g2_map2(&point,u0,u1);
    (void)avxpos4_point2_to_mont384((uint64_t *)out,(const uint64_t *)&point,avxpos4_point2_select(2,"jacobian","add"));
}
