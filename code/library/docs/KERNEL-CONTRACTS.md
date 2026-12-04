# SIMD kernel contracts

The current implementation contains 332 native kernels and 24 explicitly
identified adapters, covering 356 identities in the extended design matrix.
Both radices use eight
digits; `R51` means `R=2^408`, and `R52` means `R=2^416`. The API is in
[`include/avxpos4.h`](../include/avxpos4.h). The generated registry lists actual
symbols in [`experiments/implemented.json`](../experiments/implemented.json).

All arithmetic kernels take normalized digits (`0 <= limb < 2^w`) and field
components in `[0,16p)`. They return normalized digits and components in `[0,2p)`.
The `<2p`, `<4p`, and `<8p` tiers use the same binaries and the same **fixed**
`16p` and `256p²` offsets. Smaller input ranges do not silently change constants.
No final conditional subtraction of `p` is included in an arithmetic kernel.

| Layout | Vector | Useful instances | In-memory order |
|---|---|---:|---|
| `fp_8x1` | ZMM | 8 Fp | `[limb][instance]` |
| `fp_4x1` | YMM | 4 Fp | `[limb][instance]` |
| `fp_2x1` | XMM | 2 Fp | `[limb][instance]` |
| `fp_4x2` | ZMM | 4 Fp | `[limb%4][instance][limb/4]` |
| `fp_2x2` | YMM | 2 Fp | `[limb%4][instance][limb/4]` |
| `fp2_8x1x1` | ZMM | 8 Fp2 | `[component][limb][instance]` |
| `fp2_4x2x1` | ZMM | 4 Fp2 | `[limb][instance][component]` |
| `fp2_2x2x1` | YMM | 2 Fp2 | `[limb][instance][component]` |
| `fp2_2x2x2` | ZMM | 2 Fp2 | `[limb%4][instance][component][limb/4]` |
| `fp2_2x4x1` | ZMM | 2 Fp2 | `[limb][instance][re,ignored,im,ignored]` |
| `fp2_1x4x2` | ZMM | 1 Fp2 | `[limb%4][re_lo,re_hi,ignored,ignored,im_lo,im_hi,ignored,ignored]` |

The paired layouts compute both components in alternating lanes. Their in-kernel
permutations are part of the measured native operation. No padding of two/four
useful instances into an eight-instance arithmetic kernel is used.

The pure-instance Fp layouts `8x1/4x1/2x1` share the same arithmetic schedule
at 512/256/128 bits. Each lane holds one independent Fp, with eight vectors
per operand and no cross-lane carry. All three widths have the full R51/R52
base multiplication and square families. The VL versions use native YMM/XMM
IFMA; their physical word counts are 32 and 16, respectively.

`fp2_2x2x1` is the native AVX-512VL width specialization of `fp2_4x2x1`.
Both use the same paired-component emitter and all 22 schedules per radix
(10 multiplication and 12 square candidates). The VL version uses `__m256i`
and `_mm256_*` intrinsics, including `madd52lo/hi_epu64`, with four words per
digit instead of eight and odd-lane mask `0x0a` instead of `0xaa`. The
`0xa0/0xf5/0xb1` permutation immediates retain the same real/imaginary mapping
within each four-lane block. Its eight vectors hold exactly two Fp2 values,
`[re0,im0,re1,im1]` per digit, with no conversion or backend call.

The four-product control layouts have sparse operand storage, but use every
arithmetic lane for one of the four required real products. Ignored input slots
are never operands and need not be normalized or zero. Ignored output slots
are always zero. `words` includes physical sparse storage; `instances` counts
only useful Fp/Fp2 values. Tests poison ignored inputs to check this distinction.

The `fp2_2x2x2` adapters unpack into the two-instance YMM `fp2_2x2x1` backend,
call that arithmetic kernel, and repack. Their metadata says `adapter`, their
512-bit width describes the interface layout, and the arithmetic backend uses
256-bit vectors. Adapter timings include the complete conversion and call.

Exact aliases `out==a`, `out==b`, and `out==a==b` are supported. Other partial
overlaps are outside the API. Buffers need only `uint64_t` alignment. Square
ignores `b`, which may be null. All kernel inputs are loaded before their output
stores. Generated kernels have fixed instruction schedules and public addresses;
source review and disassembly checks are recorded separately from correctness.

## Product organizations

OS schedules products by operand row. Comba accumulates each diagonal's IFMA low
and high halves separately. For R51, the high accumulator is doubled once per
column; R52 uses the high accumulator directly. The symmetric Fp square emits
36 unique digit products and doubles off-diagonal accumulators before diagonal
terms. Multiplication-reuse square controls remain distinct candidates.

LK uses three half-products with OS; KC uses Comba half-products. R51's four
half-sum digits are less than `2^52`. R52 normalizes the half-sums into **five**
digits, preserving the carry. All Fp2 prepared operands are normalized before
these half-sums. Signed Karatsuba recombination uses arithmetic carry propagation
before entering the unsigned reducer. The top wide digit is never masked to
conceal overflow; the integer bound proves it fits.

The R52-only `lk_carry` and `kc_carry` variants retain the same multiplication
identity and separated reduction, but specialize the middle product's fifth
digit. For `Q=beta^4`, normalized four-digit halves satisfy
`L+H=S+c*Q`, with `0<=S<Q` and `c` either zero or one. Thus

```text
(SA+cA*Q)(SB+cB*Q) = SA*SB + (cA*SB+cB*SA)*Q + (cA AND cB)*Q^2.
```

The generator computes the four-by-four low product with OS or Comba. It
forms each binary cross term using `(0-c) AND digit`, adds these terms at
middle-product digits 4 through 7, and adds `cA AND cB` at digit 8. The
ten-digit middle-product buffer keeps every term; later signed normalization
propagates their carries. The same helper works on the duplicated half-sums
in the native split layouts. The original five-by-five variants remain
independent controls; multiplication-reuse squares are still identified as
such, with no claim of specialized Karatsuba squaring.

These variants are registered for all five Fp layouts. Their added middle
coefficients fit the existing five-limb coefficient bound, checked in
`scripts/check_bounds.py`; the exact integer product and inverse-radix output
bound are unchanged. Deterministic GMP cases cover all four `(cA,cB)` pairs,
zero and dense low residues, mixed carry bits across lanes, and aliases.

For `a=a0+i*a1`, `b=b0+i*b1`, `i²=-1`:

| Organization | Real numerator | Imaginary numerator |
|---|---|---|
| outer Karatsuba | `a0*b0 - a1*b1 + 256p²` | `(a0+a1)(b0+b1) - a0*b0 - a1*b1` |
| paired signed four-product | `a0*b0 - a1*b1 + 256p²` | `a0*b1 + a1*b0` |
| Longa fused | `a0*b0 + (16p-a1)*b1` | `a0*b1 + a1*b0` |
| two-product square | `(a0+a1)(a0+16p-a1)` | `2*a0*a1` |

All offsets are zero modulo `p`. Longa sums products into shared wide
accumulators and performs one reduction per component. Input-double squares
normalize `2*a0` before multiplication; accumulator-double squares double only
the imaginary product contributions, before reduction. Neither approach doubles
a result after a Montgomery correction has already been added.

## Inverse-radix reduction and bounds

A design decision on 2026-10-03 removes standard Montgomery from SIMD candidates.
The implementation uses seven folds

```text
c <- floor(c/beta) + (c mod beta)*rho,  rho=beta^-1 mod p
```

and one final Montgomery step. Product/reduction separation and OS/Comba
interleaving implement the same recurrence. In the interleaved schedules a
column is folded only after every product contribution to that column exists.
R51 explicitly masks fold digits and the final coefficient to 51 bits; R52 can
use IFMA's low-52-bit operand semantics. Every R51 IFMA high half is aligned by
a factor of two.

For nonnegative numerator `T`, the result satisfies `U < T/R + rho + p`.
The largest final numerator occurs in the square real component:

| Numerator | Strict upper bound for inputs `<16p` |
|---|---:|
| Fp multiplication/square | `256p²` |
| Fp2 multiplication real/imaginary | `512p²` |
| Fp2 square imaginary | `512p²` |
| Fp2 square real | `576p²` |

Both radices satisfy `576p² < (p-rho)R`; therefore every output is `<2p`.
The ordinary Montgomery condition `T<pR` is not used to certify this reducer.
The unreduced outer Karatsuba middle product may be as large as `1024p²`; it is
combined with the other products before reduction and is not certified under
the smaller final-numerator bound.

Let `L=2^52`. Each IFMA half is `<L`; R51 aligned high halves are `<2L`.
At most two product terms and one doubling give raw coefficients `<96L`.
Eight reduction steps add at most `24L` to a coefficient; a conservative carry
induction keeps unsigned temporaries below `2^61`. Signed LK/KC recombination
and Fp2 recombination, including their arithmetic carries, also stay below
`2^61` in absolute value. Thus no signed interpretation or 64-bit accumulator
overflow is needed. [`check_bounds.py`](../scripts/check_bounds.py) checks these
inequalities. This mathematical schedule check complements, and does not replace,
tests of the generated machine code.

## Native split limbs and four-product correction

In a split-limb field value, vector `j` stores digit `j` in each even lane and
digit `j+4` in the corresponding odd lane. A wide value consists of two such
blocks. Carries at 3→4, 7→8 and 11→12 change parity by a lane swap and masked
addition. Other carries preserve parity. Fold digits are duplicated within
each field element's pair; the reducer stays in this layout and returns the
block containing digits 8–15. No narrower field call is hidden in a native path.

OS interleaving completes row `i` before folding digit `i`. Comba generates
low/high half-product columns and cross columns soon enough to complete each
digit before its fold. Later columns affect only the unreduced output. LK/KC
uses the same half-product identity as the main layout, with paired LL/HH
products and duplicated middle products. Native symmetric square counts
cross-half diagonal terms in one lane before summation, so the resulting
cross product is `2LH`, including its diagonal exactly twice.

For four-product controls, all four Fp products are first reduced to `[0,2p)`.
The real recombination is `x-y` in `(-2p,2p)`; the imaginary recombination is
`x+y-2p` in `[-2p,2p)`. Signed normalization exposes the sign, and adding `2p`
only to negative values gives `[0,2p)`. This is a separate post-reduction lemma,
not the fused numerator bound. After signed normalization the low seven digits
are nonnegative; the final unsigned carry never right-shifts the possibly
negative top digit. The all-components-`p` fixture checks exact zero from both
`p-p` and `p+p-2p`.

An independent review checked the packed lane transport, fold order,
cross-product mapping, sparse permutations and correction. The scalar bounds
alone do not certify these lane mappings.

## Boundaries and verification

`avxpos4_from_mont384` converts eight canonical six-word Montgomery-384 inputs.
It repacks the digits, then multiplies by `R²/2^384 mod p` with an R51/R52
kernel. `avxpos4_to_mont384` multiplies by `2^384 mod p`, canonically subtracts
`p` if needed, and repacks six words. These are reference boundary routines;
their fixed Comba choice is not a production-kernel selection. Boundary buffers
must be disjoint. Invalid radices return `-1`.

GMP independently evaluates products modulo `p` with `R^-1`. Tests check every
lane/component's range and digits, different lane inputs, four input tiers,
fixed boundary patterns, exact aliases, unaligned outputs, canaries, and 512-step
dependent chains. Joint fixtures explicitly include `(16p-1,8p)` for square,
complete Fp2 zero, maximal lazy inputs, and all multiplication components equal
to `beta^7-1` for nested half-sum carries. Separate BLST checks enter and leave
through the Montgomery-384 boundary for every registered kernel.

The independent verifier found no arithmetic issue under this contract. Its
review identified the fixed-offset distinction for lower input tiers and the
joint fixtures above; the model and tests were updated accordingly. Verification
of final compiled binaries is recorded in `experiments/status.json` with source
and binary hashes. This is experimental field code; higher-level pairing paths
have not yet been integrated.
