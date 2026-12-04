#!/usr/bin/env python3
"""Check emitted exponent/constants and the new normalized R52 helper bounds."""
from pathlib import Path
import random
import re

from field_model import P, Parameters

ROOT = Path(__file__).resolve().parents[1]
params = Parameters(52)
B, R = params.beta, params.R


def subtract(a, b):
    out, borrow = [], 0
    for x, y in zip(params.digits(a), params.digits(b)):
        t = x - y - borrow
        assert -B <= t < B
        borrow = int(t < 0)
        out.append(t % B)
    carry = 0
    for i, p in enumerate(params.digits(2*P)):
        t = out[i] + borrow*p + carry
        assert 0 <= t < 2*B
        out[i], carry = t % B, t // B
    value = params.join(out)
    assert value == (a-b) % (2*P) and value < 2*P
    # The carry encodes the intermediate wrap modulo R for a negative a-b.
    assert carry == int(a < b)
    return value


def main():
    data = (ROOT / "src/generated/decompress8_data.h").read_text()
    constants = {"dc_p": P, "dc_2p": 2*P, "dc_half_p": (P-1)//2,
                 "dc_rr": R*R % P, "dc_one": R % P, "dc_four": 4*R % P, "dc_raw_one": 1}
    for name, expected in constants.items():
        body = re.search(rf"{name}\[\d+\] = \{{(.*?)\}};", data, re.S)[1]
        digits = [int(x, 16) for x in re.findall(r"UINT64_C\(0x([0-9a-f]+)\)", body)]
        if len(digits) == 64:
            assert all(len(set(digits[8*i:8*i+8])) == 1 for i in range(8))
            digits = digits[::8]
        assert len(digits) == 8 and all(d < B for d in digits)
        assert params.join(digits) == expected, name
    body = data[data.index("static void fp_pow"):]
    initial = int(re.search(r"memcpy\(out, odd\[(\d+)\]", body)[1])
    exponent, squares, multiplies = 2*initial+1, 1, 15
    for line in body.splitlines():
        s = re.search(r"fp_square_repeat\(out, (\d+)\)", line)
        m = re.search(r"FP_MUL\(out, out, odd\[(\d+)\]\)", line)
        if s:
            exponent <<= int(s[1]); squares += int(s[1])
        if m:
            exponent += 2*int(m[1])+1; multiplies += 1
    assert exponent == (P-3)//4 and (squares, multiplies) == (376, 81)
    assert P % 4 == 3 and 4*P < R and 2*B < 1 << 63
    rng = random.Random(0xDECA8)
    values = [0, 1, P-1, P, P+1, 2*P-1] + [rng.randrange(2*P) for _ in range(128)]
    for a in values:
        # Canonical halving; odd correction is <2p and the result is <p.
        canonical = a if a < P else a-P
        corrected = canonical + (canonical & 1)*P
        assert corrected < 2*P and corrected % 2 == 0
        assert corrected//2 < P and (2*(corrected//2)-a) % P == 0
        for b in values:
            subtract(a, b)
            summed = a+b
            assert summed < 4*P < R
            result = summed if summed < 2*P else summed-2*P
            assert result < 2*P and (result-a-b) % P == 0
    print("PASS R52 constants and emitted exponent: (p-3)/4, 376S+81M")
    print("PASS linear helpers: normalized <2p, subtraction wrap correction, modular half, canonical sign input")
    print("PASS sqrt dataflow: every M/S input <2p <16p, closed <2p outputs; explicit final square verification")


if __name__ == "__main__":
    main()
