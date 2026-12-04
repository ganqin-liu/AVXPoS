#!/usr/bin/env python3
"""Conservative analytic coefficient bounds for the generated kernel families.

This checks inequalities for all supported inputs, not sampled output ranges.
It is a proof of the documented schedules, not a verifier of compiler output.
GMP tests and independent source review complement these inequalities.
"""
from fractions import Fraction
from field_model import P, Parameters


def main():
    H = 1 << 52  # Each IFMA half is strictly smaller, even for redundant R51 digits.
    # At most two products, eight terms in a column; an R51 high half weighs 2.
    raw = 2 * 8 * 3 * H
    scaled_raw = 2 * raw
    # LK/KC: half-size <=5, two terms, five signed recombination contributions.
    half = 2 * 5 * 3 * H
    # Carry-specialized R52 middle product: a 4x4 column, two binary
    # cross terms per product, and the carry*carry bit. The existing
    # five-limb middle bound also covers this representation.
    carry_middle = 2 * 4 * 3 * H + 2 * 2 * (H - 1) + 2
    assert carry_middle < half
    signed_kara = 5 * half
    # Fp2 outer combination has at most three raw products and one offset digit.
    signed_outer = 3 * raw + H
    assert max(scaled_raw, signed_kara, signed_outer) < 1 << 60
    for w in (51, 52):
        par = Parameters(w)
        # Normalization carry recurrence, including negative floor carries.
        cap = max(signed_kara, signed_outer)
        carry = 0
        for _ in range(16):
            local = cap + carry
            assert local < 1 << 61
            carry = (local + par.beta - 1) // par.beta
        # Unsigned REDC begins with nonnegative redundant coefficients. Signed
        # families are normalized first; positive raw products may stay redundant.
        # A coefficient receives <=8 low + <=8 weighted high IFMA halves.
        cap = scaled_raw + 8 * 3 * H
        carry = 0
        for _ in range(16):
            local = cap + carry
            assert local < 1 << 61
            carry = local // par.beta
        assert 64 * P < par.R
        assert 2 * ((1 << 51) - 1) < H
        if w == 52:
            q = par.beta**4
            half_sum = 2 * (q - 1)
            assert half_sum < 2 * q and half_sum // q == 1
            assert len(par.digits(half_sum, 5)) == 5
            assert par.digits(half_sum, 5)[4] == 1
        bounds = {
            "Fp product": 256 * P * P,
            "Fp2 Longa real/imag": 512 * P * P,
            "Fp2 offset real": 512 * P * P,
            "Fp2 Karatsuba imag": 512 * P * P,
            "Fp2 square real": 576 * P * P,
            "Fp2 square imag": 512 * P * P,
        }
        # Raw outer Karatsuba middle product is not reduced in isolation.
        assert (32 * P)**2 < par.R**2
        for name, t in bounds.items():
            assert 0 < t < (P - par.rho) * par.R, (w, name)
            upper = Fraction(t, par.R) + par.rho + P
            assert upper < 2 * P
        # Post-reduction four-product controls: x,y in [0,2p).
        # real x-y lies in (-2p,2p); imag x+y-2p in [-2p,2p).
        # Adding 2p exactly when negative gives [0,2p), including 0-0=0.
        for x in (0,1,P-1,P,2*P-1):
            for y in (0,1,P-1,P,2*P-1):
                for t in (x-y,x+y-2*P):
                    assert -2*P <= t < 2*P
                    corrected=t+2*P if t<0 else t
                    assert 0 <= corrected < 2*P and (corrected-t)%P==0
        print(f"r{w}: IFMA inputs <2^52; signed/unsigned temporaries <2^61; "
              "all final numerators imply output <2p PASS")
    print("PASS: normalized input components <16p, fixed 16p/256p^2 offsets, "
          "post-reduction mixed add/sub; top-digit fit follows from integer bounds.")


if __name__ == "__main__":
    main()
