#include "point8_oracle.h"
#include <inttypes.h>
static uint64_t checks;
static void check(const avxpos4_point8_kernel *k,const uint64_t *out,const p8_oracle want[8],unsigned trial,const char *test)
{
    p8_oracle actual[8];
    if (!p8_range(out,k->radix,k->words)||!p8_unpack(actual,out,k->group,k->radix)) {
        fprintf(stderr,"FAIL %s %s trial=%u output range/infinity\n",k->name,test,trial);exit(1);
    }
    for (unsigned lane=0;lane<8;++lane) {
        if (!p8_on_curve(&actual[lane],k->group)||!p8_equal(&actual[lane],&want[lane],k->group)) {
            fprintf(stderr,"FAIL %s %s trial=%u lane=%u\n",k->name,test,trial,lane);exit(1);
        }
        ++checks;
    }
}
int main(void)
{
    if (!avxpos4_cpu_supports_ifma()) return 77;
    p8_oracle pool[2][16][2][8];
    for (unsigned g=1;g<=2;++g) for (unsigned t=0;t<16;++t) for (unsigned lane=0;lane<8;++lane) {
        p8_oracle *p=&pool[g-1][t][0][lane],*q=&pool[g-1][t][1][lane];
        p8_seed(p,g,UINT64_C(0x913170)+t*37+lane,t%4==0);
        p8_seed(q,g,UINT64_C(0x823760)+t*41+lane,t%4==0);
        switch ((lane+t)%8) {
        case 1: *q=*p;break;
        case 2: *q=*p;p8_negate(q,g);break;
        case 3: memset(p,0,sizeof(*p));break;
        case 4: memset(q,0,sizeof(*q));break;
        case 5: memset(p,0,sizeof(*p));memset(q,0,sizeof(*q));break;
        default: break;
        }
        /* Non-subgroup order-three point in G1, exercises full-curve domain. */
        if (g==1 && t==0 && lane==0) {
            blst_p1_affine torsion;p8_small(&torsion.x,0);p8_small(&torsion.y,2);
            blst_p1_from_affine(&p->p1,&torsion);*q=*p;
        }
    }
    for (size_t ki=0;ki<avxpos4_point8_kernel_count;++ki) {
        const avxpos4_point8_kernel *k=&avxpos4_point8_kernels[ki];
        int add=!strcmp(k->operation,"add");
        uint64_t a[384],b[384],aa[384],bb[384],guard[386];
        p8_oracle want[8],doubled[8];
        for (unsigned trial=0;trial<16;++trial) {
            p8_oracle *p=pool[k->group-1][trial][0],*q=pool[k->group-1][trial][1];
            p8_pack(a,p,k->group,k->radix,trial+1);p8_pack(b,q,k->group,k->radix,trial+43);
            for (unsigned lane=0;lane<8;++lane) {
                if (add) p8_add(&want[lane],&p[lane],&q[lane],k->group);
                else p8_double(&want[lane],&p[lane],k->group);
                p8_double(&doubled[lane],&p[lane],k->group);
            }
            guard[0]=UINT64_C(0xbadc0ffeeeeeeeee);guard[k->words+1]=guard[0];
            k->run(guard+1,a,add?b:NULL);check(k,guard+1,want,trial,"unaligned");
            if (guard[0]!=UINT64_C(0xbadc0ffeeeeeeeee)||guard[k->words+1]!=guard[0]) abort();
            memcpy(aa,a,sizeof(aa));memcpy(bb,b,sizeof(bb));
            k->run(aa,aa,bb);check(k,aa,want,trial,"out=a");
            memcpy(aa,a,sizeof(aa));memcpy(bb,b,sizeof(bb));
            k->run(bb,aa,bb);check(k,bb,want,trial,"out=b");
            memcpy(aa,a,sizeof(aa));
            k->run(aa,aa,aa);check(k,aa,doubled,trial,"all aliases");
        }
        p8_oracle state[8],constant[8];
        for (unsigned lane=0;lane<8;++lane) {
            state[lane]=pool[k->group-1][15][0][lane];constant[lane]=pool[k->group-1][15][1][lane];
        }
        p8_pack(a,state,k->group,k->radix,17);p8_pack(b,constant,k->group,k->radix,79);
        for (unsigned step=0;step<64;++step) {
            k->run(a,a,b);
            for (unsigned lane=0;lane<8;++lane) {
                if (add) p8_add(&state[lane],&state[lane],&constant[lane],k->group);
                else p8_double(&state[lane],&state[lane],k->group);
            }
            check(k,a,state,step,"chain");
        }
        printf("PASS %s\n",k->name);
    }
    for (unsigned group=1;group<=2;++group) for (unsigned w=51;w<=52;++w) {
        const avxpos4_point8_kernel *selected=avxpos4_point8_select(group,w,"add");
        p8_oracle state[8],constant[8];
        avxpos4_g1_8 a1,b1;
        avxpos4_g2_8 a2,b2;
        uint64_t *a=group==1?(uint64_t *)&a1:(uint64_t *)&a2;
        uint64_t *b=group==1?(uint64_t *)&b1:(uint64_t *)&b2;
        if (!selected||!avxpos4_point8_select(group,w,"double")) abort();
        for (unsigned lane=0;lane<8;++lane) {
            state[lane]=pool[group-1][0][0][lane];constant[lane]=pool[group-1][0][1][lane];
        }
        p8_pack(a,state,group,w,101);p8_pack(b,constant,group,w,173);
        for (unsigned step=0;step<64;++step) {
            int rc;
            if (group==1) rc=avxpos4_g1_8_add(&a1,&a1,&b1,w);
            else rc=avxpos4_g2_8_add(&a2,&a2,&b2,w);
            if (rc) abort();
            for (unsigned lane=0;lane<8;++lane) p8_add(&state[lane],&state[lane],&constant[lane],group);
            check(selected,a,state,step,"selected API add");
            if (group==1) rc=avxpos4_g1_8_double(&a1,&a1,w);
            else rc=avxpos4_g2_8_double(&a2,&a2,w);
            if (rc) abort();
            for (unsigned lane=0;lane<8;++lane) p8_double(&state[lane],&state[lane],group);
            check(selected,a,state,step,"selected API double");
        }
    }
    if (avxpos4_point8_select(0,52,"add")||avxpos4_point8_select(1,50,"add")||
        avxpos4_point8_select(1,52,NULL)||avxpos4_point8_select(1,52,"unknown")||
        avxpos4_g1_8_add(NULL,NULL,NULL,50)!=-1||avxpos4_g1_8_double(NULL,NULL,50)!=-1||
        avxpos4_g2_8_add(NULL,NULL,NULL,50)!=-1||avxpos4_g2_8_double(NULL,NULL,50)!=-1) abort();
    printf("PASS point8 BLST: %zu kernels; %" PRIu64 " lane checks; exceptions, full curve, aliases, scales, lazy representatives, chains\n",avxpos4_point8_kernel_count,checks);
    return 0;
}
