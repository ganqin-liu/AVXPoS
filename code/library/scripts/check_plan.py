#!/usr/bin/env python3
"""Check plan consistency and integer models, not generated SIMD kernels."""
from fractions import Fraction
import random

from field_model import (P, Parameters, convert_montgomery,
                         inverse_output_upper, inverse_radix_reduce,
                         montgomery_reduce, numerator_upper)
from matrix import candidates, read_matrix


def require(condition, message):
    if not condition:
        raise AssertionError(message)


def check_matrix(spec):
    require(spec["radices"] == [51, 52], "Both radices are required")
    require(spec["limbs"] == 8, "Both representations use eight limbs")
    require(spec["status"] == "planned", "Manifest is not an implementation registry")
    rows = list(candidates(spec))
    keys = [r["candidate"] for r in rows]
    require(len(keys) == len(set(keys)), "Duplicate candidate/contract case")
    require(all(r["state"] == "planned" for r in rows), "Design rows precede the implementation overlay")
    require(spec["reducers"] == ["inverse_radix"], "standard Montgomery SIMD candidates are excluded by design")
    for row in rows:
        require(row["vector_bits"] in (128, 256, 512), "Invalid SIMD width")
        require(row["instances"] <= row["vector_bits"] // 64, "Invalid instance count")
        if row["inner_schedule"].endswith("_carry"):
            require(row["radix"] == 52 and row["reduction_placement"] == "separate",
                    "Binary-carry specialization is an R52 separated Karatsuba schedule")
        if row["organization"] == "outer_karatsuba":
            require(row["layout"] == "fp2_8x1x1", "Outer mapping needs its own layout")
        if row["organization"] == "signed_four_product":
            require(row["layout"] in ("fp2_4x2x1", "fp2_2x2x1"), "Invalid paired mapping")
    return len(rows)


def check_radix(params, multiples):
    require(P.bit_length() == 381, "Incorrect BLS12-381 modulus")
    require(params.beta * params.rho % P == 1, "Invalid inverse-base constant")
    require((P * params.mu + 1) % params.beta == 0, "Invalid Montgomery digit constant")
    for value in (0, 1, P, 2 * P, 16 * P, params.R - 1):
        require(params.join(params.digits(value)) == value, "Digit conversion lost bits")
    try:
        params.digits(params.R)
    except ValueError:
        pass
    else:
        raise AssertionError("An overflowing top digit must be rejected")

    rng = random.Random(20261003 + params.radix)
    r_inv = pow(params.R, -1, P)
    # Include inputs around the differing sufficient output bounds.
    threshold = (P - params.rho) * params.R
    values = [0, 1, P - 1, P, params.R - 1, P * P - 1,
              threshold - 1, threshold, P * params.R - 1]
    values += [rng.randrange(P * params.R) for _ in range(256)]
    for value in values:
        normal = montgomery_reduce(value, params)
        folded = inverse_radix_reduce(value, params)
        expected = value * r_inv % P
        require(normal % P == folded % P == expected, "Reduction residue mismatch")
        require(normal < Fraction(value, params.R) + P, "Standard REDC bound")
        require(folded < inverse_output_upper(value, params), "Inverse-base REDC bound")
        if value < threshold:
            require(folded < 2 * P, "Sufficient inverse-base output bound")

    for multiple in multiples:
        require((multiple + 16) * P < params.R, "Prepared operands must fit eight digits")
        for operation in ("fp_mul", "fp2_fused", "fp2_sqr", "signed_with_offset"):
            upper = numerator_upper(operation, multiple)
            require(upper < P * params.R, "Standard reduction input bound")
            require(upper < threshold, "Inverse-base reduction input bound")
        # Correlated square factors and signed-to-positive real numerator.
        points = [0, 1, multiple * P // 2, multiple * P - 1]
        points += [rng.randrange(multiple * P) for _ in range(32)]
        for i, u in enumerate(points):
            v = points[-1 - i]
            tr = (u + v) * (u + 16 * P - v)
            ti = 2 * u * v
            require(0 <= tr < numerator_upper("fp2_sqr", multiple), "Square real bound")
            require(0 <= ti < numerator_upper("fp2_fused", multiple), "Square imaginary bound")
            real = u * u - v * v + 256 * P * P
            require(0 <= real < numerator_upper("signed_with_offset", multiple), "Signed offset bound")

    for value in (0, 1, P - 1, rng.randrange(P)):
        old = value * pow(2, 384, P) % P
        new = convert_montgomery(old, 384, params.radix * params.limbs)
        require(new == value * params.R % P, "Montgomery boundary conversion")
        require(convert_montgomery(new, params.radix * params.limbs, 384) == old,
                "Montgomery boundary round trip")
    print(f"r{params.radix}: constants, residues, boundaries, lazy integer bounds PASS")


def check_digit_distinction():
    ifma_limit = 1 << 52
    require(2 * ((1 << 51) - 1) < ifma_limit, "One R51 half-sum fits IFMA")
    require(4 * ((1 << 51) - 1) >= ifma_limit, "Nested R51 sums require care")
    require(2 * ((1 << 52) - 1) >= ifma_limit, "R52 half-sum needs its carry")
    p52 = Parameters(52)
    half_sum = 2 * (p52.beta ** 4 - 1)
    digits = p52.digits(half_sum, count=5)
    require(digits[4] == 1 and p52.join(digits) == half_sum,
            "R52 4+4 Karatsuba half-sum needs the fifth digit")


def check_nontransferable_bound():
    # This is an integer counterexample to importing the standard REDC bound.
    params = Parameters(51)
    beta = params.beta
    q = 0x797c0fa3ffa41
    value = (P - 1) * params.R + q * beta ** 7 + (beta - 1) * beta ** 6
    require(value < P * params.R, "Counterexample input must satisfy standard condition")
    result = inverse_radix_reduce(value, params)
    require(result >= 2 * P, "Standard condition alone must not certify inverse-base output")
    require(result % P == value * pow(params.R, -1, P) % P, "Counterexample residue")


def main():
    spec = read_matrix()
    count = check_matrix(spec)
    for radix in spec["radices"]:
        check_radix(Parameters(radix), spec["input_multiples"])
    check_digit_distinction()
    check_nontransferable_bound()
    print(f"PASS: {count} design candidate/contract cases; integer-model checks only.")
    print("This command does not test SIMD. See make test, check-bounds, and results evidence.")


if __name__ == "__main__":
    main()
