/* Complete eight-way sum, independently selectable from stage fusion. */
#if defined(AVXPOS4_VMS_BACKEND_FINAL) && AVXPOS4_OPT_PMUL_SUM8
    if (ncase >= 7)
    {
        blst_p2_affine padded[8];
        const blst_p2_affine *first = sig;
        if (ncase == 7)
        {
            pad_p2_affines_to_8(padded,sig,ncase);
            fill_scalar_ptrs64_padded(scalar_ptrs,scalars64,ncase,8);
            first = padded;
        }
        (void)avxpos4_p2_affine_pmul_sum8((blst_p2 *)&sum,first,scalar_ptrs,64);
        S = &c->AggrSign.e2;
        if (c->ctrl & AGGR_SIGN_SET)
            p2_add_assign_dadd(S,&sum);
        else
        {
            c->ctrl |= AGGR_SIGN_SET;
            vec_copy(S,&sum,sizeof(*S));
        }
        return BLST_SUCCESS;
    }
#endif
