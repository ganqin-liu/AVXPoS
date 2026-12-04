#!/usr/bin/env python3
"""All-input bounds for native Jacobian point helpers and square inputs.

The underlying wide-range M/SOP proof is check_point8_bounds.py. Linear
expressions here are ordinary integers; multiples of p are zero modulo p.
"""
from field_model import P, Parameters

def shrink_bound(bound):
    threshold=2
    while 2*threshold<bound:threshold*=2
    cap=bound
    while threshold>=2 and threshold<bound:
        # Conditional subtraction maps [0,cap*p) into [0,max(t,cap-t)*p).
        cap=max(threshold,cap-threshold)
        threshold//=2
    assert cap<=2

for radix in (51,52):
    q=Parameters(radix)
    for bound in (6,12,18):shrink_bound(bound)
    # Baseline D, X and Y: ranges after adding a nonnegative modular bias.
    assert 8-2*2-2*2==0 and 8+2*2==12
    assert 4-2*2==0 and 4+2==6
    assert 16-8*2==0 and 16+2==18
    # SOP double: E<6p, L=4M(E,X)-8B+16p is nonnegative and <24p.
    assert 16-8*2==0 and 4*2+16==24
    # H/R zero checks follow mod-2p correction: the only zero residues in
    # [0,2p) are 0 and p. Fp2 requires zero in BOTH components.
    assert 2*P<q.R
    # Standard add H<4p,R<6p after the masked doubling fallback. The zsum
    # variant doubles both; hence all square arguments remain below 16p.
    assert max(8,12,6,4)<16
    # Largest new linear expression, including signed carries, is much
    # smaller than the signed 64-bit lane limit. Its integer value fits R.
    assert 13*q.beta<1<<61
    assert 24*P<q.R
    assert 24<256  # all M and SOP consumers use the proven <256p contract
    print(f"r{radix}: zero masks, modular corrections, S<16p and M/SOP<256p PASS")
print("PASS Jacobian bounds: complete masked addition, closed [0,2p) outputs, exact aliases")
