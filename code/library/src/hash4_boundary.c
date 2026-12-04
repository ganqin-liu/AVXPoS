#include "hash4_internal.h"
#include <string.h>

void avxpos4_r52_g2_hash_to_field4(uint64_t u0[64],uint64_t u1[64],
    const unsigned char *const msg[4],const size_t msg_len[4],const unsigned char *dst,size_t dst_len,
    const unsigned char *const aug[4],const size_t aug_len[4])
{
    unsigned char uniform[4][256];
    for (unsigned lane=0;lane<4;++lane) {
        const unsigned char *a=aug?aug[lane]:NULL,*m=msg?msg[lane]:NULL;
        size_t al=a&&aug_len?aug_len[lane]:0,ml=m&&msg_len?msg_len[lane]:0;
        expand_message_xmd(uniform[lane],256,a,al,m,ml,dst,dst?dst_len:0);
    }
    avxpos4_r52_g2_reduce_uniform4(u0,u1,(const unsigned char (*)[256])uniform);
}

void avxpos4_hash_to_g2_4x(blst_p2 out[4],const unsigned char *const msg[4],const size_t msg_len[4],
    const unsigned char *dst,size_t dst_len,const unsigned char *const aug[4],const size_t aug_len[4])
{
    uint64_t u0[64],u1[64],mont[8][6];avxpos4_g2_jac4 point;
    avxpos4_r52_g2_hash_to_field4(u0,u1,msg,msg_len,dst,dst_len,aug,aug_len);
    avxpos4_r52_g2_map4(&point,u0,u1);
    for (unsigned xyz=0;xyz<3;++xyz) {
        const uint64_t *source=xyz==0?point.x:xyz==1?point.y:point.z;
        (void)avxpos4_to_mont384(mont,source,52);
        for (unsigned lane=0;lane<4;++lane) {
            blst_fp2 *target=xyz==0?&out[lane].x:xyz==1?&out[lane].y:&out[lane].z;
            memcpy(target,mont+2*lane,sizeof(*target));
        }
    }
}
