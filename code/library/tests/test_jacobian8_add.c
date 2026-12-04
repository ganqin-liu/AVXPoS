#include "jacobian8_oracle.h"
#include <inttypes.h>

static uint64_t checks;
static void check(const avxpos4_jacobian8_kernel *k,const uint64_t *out,const p8_oracle want[8],unsigned trial,const char *test)
{
    p8_oracle actual[8];
    if (!p8_range(out,k->radix,k->words)||!j8_unpack(actual,out,k->group,k->radix)) abort();
    for (unsigned lane=0;lane<8;++lane) {
        if (!p8_on_curve(&actual[lane],k->group)||!p8_equal(&actual[lane],&want[lane],k->group)) {
            fprintf(stderr,"FAIL %s %s trial=%u lane=%u\n",k->name,test,trial,lane);exit(1);
        }
        ++checks;
    }
}
static void avoid_equal(p8_oracle *p,p8_oracle *q,unsigned group)
{
    if (!p8_inf(p,group)&&!p8_inf(q,group)&&p8_equal(p,q,group)) p8_negate(q,group);
    if (!p8_inf(p,group)&&!p8_inf(q,group)&&p8_equal(p,q,group)) abort();
}
static void cases(p8_oracle p[8],p8_oracle q[8],unsigned g,unsigned trial)
{
    for (unsigned lane=0;lane<8;++lane) {
        p8_seed(&p[lane],g,UINT64_C(0x671430)+trial*37+lane,trial%4==0);
        p8_seed(&q[lane],g,UINT64_C(0x126530)+trial*41+lane,trial%4==0);
        switch ((trial+lane)%8) {
        case 1: q[lane]=p[lane];p8_double(&q[lane],&q[lane],g);break;
        case 2: q[lane]=p[lane];p8_negate(&q[lane],g);break;
        case 3: memset(&p[lane],0,sizeof(p[lane]));break;
        case 4: memset(&q[lane],0,sizeof(q[lane]));break;
        case 5: memset(&p[lane],0,sizeof(p[lane]));memset(&q[lane],0,sizeof(q[lane]));break;
        default: break;
        }
        if (g==1&&trial==0&&lane==0) {
            blst_p1_affine t;p8_small(&t.x,0);p8_small(&t.y,2);
            blst_p1_from_affine(&p[lane].p1,&t);q[lane]=p[lane];p8_negate(&q[lane],g);
        }
        avoid_equal(&p[lane],&q[lane],g);
    }
}
#define WRAPPER(g,w) \
static void selected_g##g##_r##w(uint64_t *out,const uint64_t *a,const uint64_t *b) \
{ if (avxpos4_g##g##_jac8_add_unequal((avxpos4_g##g##_jac8 *)out,(const avxpos4_g##g##_jac8 *)a,(const avxpos4_g##g##_jac8 *)b,w)) abort(); }
WRAPPER(1,51)
WRAPPER(1,52)
WRAPPER(2,51)
WRAPPER(2,52)
int main(void)
{
    if (!avxpos4_cpu_supports_ifma()) return 77;
    avxpos4_fn wrappers[]={selected_g1_r51,selected_g1_r52,selected_g2_r51,selected_g2_r52};
    for (size_t ki=0;ki<avxpos4_jacobian8_add_kernel_count+4;++ki) {
        avxpos4_jacobian8_kernel api;
        const avxpos4_jacobian8_kernel *k;
        if (ki<avxpos4_jacobian8_add_kernel_count) k=&avxpos4_jacobian8_add_kernels[ki];
        else {
            unsigned i=(unsigned)(ki-avxpos4_jacobian8_add_kernel_count);
            api=*avxpos4_jacobian8_add_select(1+i/2,51+i%2);api.run=wrappers[i];k=&api;
        }
        _Alignas(64) uint64_t a[386],b[386],out[386],alias[386];
        p8_oracle p[8],q[8],want[8];
        for (unsigned trial=0;trial<16;++trial) {
            cases(p,q,k->group,trial);
            j8_pack(a+1,p,k->group,k->radix,trial+1);j8_pack(b+1,q,k->group,k->radix,trial+73);
            for (unsigned lane=0;lane<8;++lane) p8_add(&want[lane],&p[lane],&q[lane],k->group);
            out[0]=out[k->words+1]=UINT64_C(0x123456789abcdef0);
            k->run(out+1,a+1,b+1);check(k,out+1,want,trial,"unaligned");
            if (out[0]!=UINT64_C(0x123456789abcdef0)||out[k->words+1]!=out[0]) abort();
            memcpy(alias,a,sizeof(a));k->run(alias+1,alias+1,b+1);check(k,alias+1,want,trial,"out=a");
            memcpy(alias,b,sizeof(b));k->run(alias+1,a+1,alias+1);check(k,alias+1,want,trial,"out=b");
        }
        /* Same-buffer alias is permitted when every lane is infinity. */
        memset(p,0,sizeof(p));j8_pack(a+1,p,k->group,k->radix,91);
        k->run(a+1,a+1,a+1);check(k,a+1,p,0,"all-infinity alias");
        cases(p,q,k->group,0);
        j8_pack(a+1,p,k->group,k->radix,31);
        for (unsigned step=0;step<64;++step) {
            for (unsigned lane=0;lane<8;++lane) avoid_equal(&p[lane],&q[lane],k->group);
            j8_pack(b+1,q,k->group,k->radix,step+19);
            k->run(a+1,a+1,b+1);
            for (unsigned lane=0;lane<8;++lane) p8_add(&p[lane],&p[lane],&q[lane],k->group);
            check(k,a+1,p,step,"full-curve dependency chain");
        }
        printf("PASS %s%s\n",k->name,ki<avxpos4_jacobian8_add_kernel_count?"":" typed API");
    }
    if (avxpos4_jacobian8_add_select(0,51)||avxpos4_jacobian8_add_select(1,50)||
        avxpos4_g1_jac8_add_unequal(NULL,NULL,NULL,50)!=-1||
        avxpos4_g2_jac8_add_unequal(NULL,NULL,NULL,50)!=-1) abort();
    printf("PASS unequal-ADD BLST: %zu kernels + 4 typed APIs; %" PRIu64 " lane checks; opposite/infinity/full-curve/scales/aliases/lazy/chains\n",avxpos4_jacobian8_add_kernel_count,checks);
    return 0;
}
