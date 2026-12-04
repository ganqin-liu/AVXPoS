# R52 pairing contracts (stage 4)

This implementation provides a native R52 tower, the BLST-compatible final
exponent, a shared-accumulator narrow Miller loop, and 2/4/8-instance wide
Miller loops. Worker-state multiplication and merging retain BLST/R384.
These stages establish correctness baselines; no performance claim follows.

## Representation and bounds

The tower is `Fp2 = Fp[u]/(u²+1)`, `Fp6 = Fp2[v]/(v³−u−1)`,
`Fp12 = Fp6[w]/(w²−v)`. A native `r52_fp2` contains eight radix-52 digits,
each with interleaved real and imaginary components. The Montgomery factor is
`2^416`. `r52_fp12.c[h].c[j]` is the coefficient of `w^(h+2j)`.

Each input/output component is normalized and lies in `[0,2p)`. Addition reduces
modulo `2p`; subtraction conditionally adds `2p`. Multiplication and square use
the existing width/layout-specific R52 kernels, whose outputs satisfy the same invariant.
Since `4p < 2^416`, normalized addition cannot overflow the representation.
No unreduced tower sum is passed to a kernel, and no new delayed-reduction or
sum-of-products bound is assumed. The underlying kernel bounds remain those in
`KERNEL-CONTRACTS.md` and the field helper headers. Wide loops use the selected
two-/four-instance packed Fp2 kernels and the eight-instance SoA Fp2 kernel;
they preserve the same normalized `[0,2p)` invariant at every operation.

Single-Fp2 import/export uses `avxpos4_fp2lane_from/to_mont384`; full Fp12
transport packs its twelve Fp coefficients into eight- and four-Fp calls.
Both change the radix and Montgomery scale; export is canonical modulo p.
The BLST coefficient order is preserved. Arithmetic permits exact aliases; boundary objects must be
disjoint. Partial overlaps are not supported. Line storage must not overlap
point storage; line point output may alias its input.

## Tower and exponent

Fp6/Fp12 multiplication, general square, inverse, sparse multiplication and
cyclotomic square follow the tower formulas in the pinned BLST source.
Sparse `(x,y,z)` denotes coefficients `[x,y,0 | 0,z,0]`, not a dense Fp6.
The inverse descends to Fp2 as in the submitted R48 `inverse_fp12`/`inverse_fp6`
and, like R48, calls BLST's `blst_fp2_inverse` (constant-time
`ct_inverse_mod_384`) on the canonical R384 value: one export and one import
per Fp12 inverse. The former fixed-window Fermat `p−2` routine remains as
`r52_fp2_inv_control`. Inverse and final exponent map zero to zero.

Frobenius is exposed internally for `n=1,2,3` with the submitted R48
`frobenius_map_fp6/fp12` graph: conjugate for odd n; in each Fp6, c1 times
`(1+u)^((p^n−1)/3)`, c2 times the real `(1+u)^((2p^n−2)/3)` (one two-lane Fp
product for R48's two `mul_fp`), c0 untouched; then the Fp12 w-part times
`(1+u)^((p^n−1)/6)`. `scripts/gen_pairing_r52.py` derives these in R416 and
checks `w²=v`, `v²=v₂` and that `v₂` is real, plus the exponent identity below.

The final exponent retains the pinned BLST chain. For nonzero f it produces
`f^(3E)`, where `E=(p^12−1)/r`; it does not produce the canonical `f^E` value.
With `x=−0xd201000000010000` and `r=x^4−x²+1`, the hard exponent is

```
(x−1)² [p³ + x p² + (x²−1)p + x³−x] + 3
    = 3(p⁴−p²+1)/r.
```

The easy part is `(p^6−1)(p²+1)`. Their product is `3E`; since 3 is coprime to r,
the identity test is unchanged. Exact output comparisons therefore use BLST or
an independent `3E` oracle. Cyclotomic square is used only after the easy part;
Miller uses general Fp12 square throughout. As in the submitted R48
`final_exp_vec`, every Fp12 multiply is the packed v3 graph, every cyclotomic
square (the ten isolated ones and every run) the packed v1 graph, and
multiply-then-square runs pack D(base,acc,base,acc) as `mul_n_sqr_vector`.

## Miller and context lifecycle

The narrow loop accepts finite, already subgroup-checked affine points and
performs 63 G2 doublings, five additions and 62 general Fp12 squares per shared
accumulator. The line formulas include the point update and the `−2Px/2Py`
evaluation convention. Final conjugation accounts for negative x. As the
submitted R48 `miller_loop_n_vec`, it evaluates each line with four Fp products
on the unpacked line, issued as one four-lane `fp_4x1` R52 product on the
two-Fp2 Y layout (`r52_line_evaluate`; final pass 2026-11-07, previously two
two-lane products), and gathers the packed square and sparse-multiply operands directly from the
Fp12.

The n=1 callers that R48 sent to `miller_loop_vec` (the VMS FinalVerify
signature term, and Single verification with an infinite signature) use the
fused loop `r52_miller_1_fused`, a port of R48 `add_n_dbl_n_vector`: per
add+doubling segment the accumulator (D plus two-Fp2), T and Px2 stay packed;
line add, vector evaluation and sparse multiply, then k×(square, T reassembly,
line doubling, evaluation, sparse multiply) run without unpacking. Evaluation
of the packed doubling line uses the same single four-lane `fp_4x1` product on
the two Px2 multipliers. Infinite Q or P gives one, as R48.

For a finite prime-order subgroup point Q, the nonzero positive scalar prefixes
in this fixed loop stay below `|x| < r`. Every mixed-addition prefix is at least
two and strictly below `r−1`, so T cannot equal ±Q at those steps. A nonidentity
point in this odd-order subgroup cannot have Y=0. These preconditions exclude
the exceptional cases of the incomplete line formulas; arbitrary off-curve or
non-subgroup points are not accepted by this internal interface.

The public adapter filters infinity and partitions the remaining terms into
blocks of at most 64. Every block now uses R52. The grouping table remains the
one from the original main MAV scheduler:

| Finite terms | Grouping |
|---|---|
| 1–3 | One shared narrow accumulator |
| 4 | Four lanes, one group |
| 5/9/13 | Four-lane main block of 4/8/12, then one narrow term |
| 6 | Two lanes, three groups |
| 7/8/10/11/12 | Four lanes, ceil(n/4) groups with padding if needed |
| 14–64 | Eight lanes, ceil(n/8) groups with padding if needed |

Empty products return one. A 65-term finite request combines an R52 64-term
block and an R52 tail at the existing R384 boundary. Raw Miller values need
not match across algorithms; compare after compatible final exponentiation.
The first nonempty public block is assigned rather than multiplied by one.
The buffered context also uses this general scheduler: its former fixed two-
and eight-wide calls are not retained. Single/FAV follows the submitted R48
`core_verify_pk_in_g1_v2`: Q=[H,sig], P=[pk,G1] without negation; the two-way
unmerged loop (two independent resident lane states, no final conjugation),
then lane1·conj(lane0) with the packed v3 multiply, final exponentiation and a
mod-p identity test, all in R416. An infinite signature uses the fused n=1
loop on (H,pk).

## Wide Miller invariants

The generic two-lane control and production four-lane coefficients use
`[limb][lane][real,imaginary]`, with 32/64 words per Fp2. Production two-way
Miller uses the mixed coefficient layouts below. Eight-lane coefficients use `[component][limb][lane]`, with
128 words per Fp2. Imports convert canonical R384 values directly into the
appropriate R416 layout; both the radix and Montgomery factor change.
G1 X/Y are converted together once per input, then arranged in the original
R416 coordinate layout. W4 uses one non-split four-Fp `fp_4x1` array
(`[limb][lane]`, YMM) per coordinate; line evaluation splits real/imaginary
components, performs two native `fp_4x1` products and rejoins. (The original
used the j/j+4 limb-split `fp_4x2`; see the layout substitution below.) W8 stores one eight-Fp plane per coordinate and uses
it for both component products. Independent Fp multiplication applies `−2Px`
or `2Py`; this is not an Fp2 multiplication by `(Px,Px)`.

For width W, group g contains input indices `g*W ... g*W+W−1`. Every lane l
shares one accumulator across groups:

```
F_l <- F_l² * product_g line_(g,l)
```

All points retain their own projective state. There are 62 W-instance Fp12
squares per nonempty wide call, not 62 scalar squares for the entire request.
The direct two-/four-/eight-lane calls accept at most 16/16/64 inputs, matching
the existing bounded group capacities. Public code uses the grouping table
above, so it never exceeds those limits.

An incomplete final group duplicates its first finite point in unused lanes,
preserving the preconditions of the incomplete line formulas. After every
line evaluation, inactive lanes are replaced with sparse `(1,0,0)`. Their
accumulators are not reset: the same lane can already contain contributions
from earlier full groups. `_lanes` diagnostic entries expose exactly W native
R416 lane products, with lane l covering indices `l,l+W,...<n`.

For the original batch/padded four-way and eight-way routes, and the two-way
control, after negative-x conjugation an XOR butterfly multiplies lane l by lane
`l xor stride` for strides 1,2,...,W/2. Each permuted operand is fully formed
before the product is overwritten. After t rounds, each lane holds the
product of `2^t` distinct original lanes; after log2(W) rounds all lanes hold
the full product. This is log2(W) W-instance multiplications, not W−1 scalar
multiplications. Extraction of lane zero retains R416; there is no BLST or
R384 round trip within the wide loop or lane reduction. Production two-way
Miller instead combines its two lane results with the original coefficient
graph `mul_fp12_vec_v3` over R52. The 5/9/13 scheduler combines use this graph too.
For exactly four inputs, the original route uses three coefficient-SIMD
products `(0×1)×(2×3)`; production retains that route, including the four-item
sub-block of n=5. Its products remain R416 instead of round-tripping R384.
The old exact-eight wrapper is not on the MAV route: n=8 uses W4×2.

The generated tower/line formulas are extracted from the already-validated
scalar source by `scripts/gen_pairing_r52_wide.py`, with only type/function
renaming. The generated header records the two source hashes and is checked
by `make check-generated`. The generic two-instance tower remains a control;
the production two-way loop instead uses the original resident coefficient
graphs below. Four/eight-instance tower formulas still use the generated functions.

## Original coefficient SIMD over R52 (stage 4)

`pairing_r52_layout.c` replaces the stage 3 C1/C2 graphs. The submitted
production functions are preserved as exact excerpts with file/function
hashes in `reference/r48_pairing_layout.json`. The generator changes linkage,
alias-safe word access and the reduced concat length; field operations and
storage lengths are supplied by `pairing_r52_layout_field.h`. Permutation
constants and the coefficient graph stay as in the excerpts.

All slot sequences below run from low lane to high lane. D holds four Fp2
values in eight ZMMs, interleaved real/imaginary. Y holds two Fp2 values in
eight YMMs, `[C0.re[d],C0.im[d],C1.re[d],C1.im[d]]` per digit (`fp2_2x2x1`).

**Layout substitution (2026-11-06).** The original graphs held two Fp2 values
in the split S layout (`fp2_2x2x2`, four ZMMs
`[C0.re[j],C0.re[j+4],C0.im[j],C0.im[j+4],C1.re[j],...]`). Following the
the design choice to match two-way scalar multiplication, whose two-Fp2
arithmetic (`avxpos4_p2_g2packed_os_*`) is non-split YMM, every S value is now
Y; slot k of S is slot k of Y, so the coefficient-to-slot placement is
unchanged. Operations that act on S-held data change with it: the four-Fp
product for line evaluation uses `fp_4x1` instead of `fp_4x2`, and the one-Fp2
four-product in the Fp4 square uses one `fp_4x1` product plus post-reduction
recombination instead of `fp2_1x4x2`. The arithmetic schedules are matched:
`longa_fused_comba_separate` multiply, `two_product_accumulator_double_os_separate`
square, `base_comba_separate` four-Fp multiply, and `os` products for the
four-product. Existing i3-1005G1 measurements of these kernels in isolation
(`results/r52-layout-compare-20261106/`, and the 2026-10-03 CSV analysed in
`results/r52-layout-stage4/historical-layout-kernels.json`) favour the
non-split forms; no complete-path measurement of this substitution exists.
The generator applies the substitution mechanically to the pinned graphs
(`Y_NAMES`, `translate_y`): split permutations must move each low/high digit
pair together and are compressed to lane/2; `blend 0x0F` over four ZMMs
becomes `blend 0x03` over eight YMMs; a residue check rejects any remaining
split identifier. Three original adapters addressed split lanes directly
(`sparse_acc_to_sqr_inputs_local`, `sparse_acc_to_mul_inputs_local`,
`line_sparse_to_sparse_acc_2x_local`); their Y versions are hand-written in
the field adapter and must equal the pinned originals bitwise in every D
output lane (`tests/pairing_r52_split_reference.h`). The 4/8-way D and E
graphs are unaffected.

| Operation | Original graph and placement retained |
|---|---|
| Single line doubling | `line_dbl_vec_v2`, D(Y,Z,X,Y); first square D(Y+Z,Z,X,Y); second D(E,E+X,B,X+B) |
| Single line addition | `line_add_vec_v1`; Y(Y1,X1), Y(Y2,Z1), Y(X2,X2) |
| Line evaluation | Doubling D(*,L2,L1,*), addition Y(L1,L2), independent Fp multiplication |
| Fp12 general multiplication | `mul_fp12_vec_v3`; D(a0j,b0j,a1j,b1j), outputs Y(a00,a01), Y(a10,a11), Y(a02,a12) |
| Continuous cyclotomic square | `cyclotomic_sqr_fp12_vec_v1`, Y(a00,a11) plus D(a10,a02,a01,a12); both original Fp4 v1 graphs |
| Dual point coordinates | D(C⁰,C¹,C⁰,C¹); separate original `line_*_2x_impl` graphs |
| Dual resident Fp12 | Per pairing D(a02,a01,a10,a11) plus Y(a00,a12) |
| Dual square SoA | With U=A+vB and V=A+B: [Uj⁰,Vj⁰,Uj¹,Vj¹,Aj⁰,Bj⁰,Aj¹,Bj¹] |
| Dual sparse SoA | Pairing-major: each pairing's four coefficient slots followed by the second pairing's four slots |

The general-square input's duplicated a12 real/imaginary tail is retained:
it constructs xi*a12 and is not zero padding. The two-way loop retains mixed
resident state between steps and the original sparse-to-dense square followed
by dense-to-sparse line multiplication. It does not unpack to the generic
two-instance tower at each operation. Inactive lines retain identity masking.

Repeated-square runs pack once and stay in Y+D throughout. The fused
multiply-and-square-run entry assembles Y+D directly from the three Y
multiply outputs. Isolated final-exponent squares use the same packed v1 graph
(count 1), as the original `cyclotomic_sqr_fp12_vector`; the single-Fp2
`r52_fp12_cyclo_sqr` remains a control. The BLST exponent chain is unchanged.
Count zero for `r52_fp12_cyclo_sqr_n` is an exact copy. Positive counts require
a cyclotomic or zero input for interpretation as ordinary squaring.

The field substitution changes radix, Montgomery factor and reduction policy.
Original double-length products only underwent linear operations before REDC;
the new field kernels reduce each product first, and the graph's REDC becomes
a copy. Equivalence holds modulo p, not bitwise or modulo 2p. Linear helpers
maintain normalized [0,2p). Original 16/12-vector temporaries become 8/4-vector
normalized values. `conv_dtoy` takes one copy of each duplicated D component
per digit; the old product projection and R48 correction constants are not
reused. Y linear operations use the four-lane normalized helpers, as D uses
the eight-lane helpers. Mixed per-lane add/sub (`d_linear`, `y_linear`) and
the W2/W4 xi helpers use the single-pass `r52_mixed8`/`r52_mixed4`
(`src/pairing_r52_linear.h`, final pass 2026-11-07): the submitted R48
`assa_fp2_4x2x1w`/`asx4_fp_8x1w` structure with 2p in place of p, i.e. per lane
`a+b-2p` or `a-b`, one signed sign chain, a masked 2p correction and one carry
chain. On normalized [0,2p) inputs the output is bitwise the normalized [0,2p)
result of the former full add, full subtract and select; `tests/test_pairing_r52.c`
checks this against GMP for all 256 eight-lane masks (96 cases each). Sparse four-real-product
field adapters preserve the original consumed Fp2 slots and clear ignored
outputs; their local real/imag shuffles adapt existing field-kernel interfaces.

`r52_miller_2_control` and `_lanes_control` keep the generic two-instance graph
for exact canonical comparisons before final exponentiation. No new layout
is justified by those comparisons and no complete-path speedup is inferred.

## Retained boundary cleanup

Wide butterfly permutations are fixed SIMD shuffles for XOR strides 1/2/4.
The xi helpers specialize component exchange/add/subtract for each layout.
Full groups skip inactive-line construction using the public active count;
padded groups retain the same line-identity invariant. Boolean verification
uses native mod-p `r52_fp12_is_one`, accepting lazy equivalent representations
without exporting an Fp12. Public final-exponent output remains canonical R384.
Projective aggregate export gathers lane0 X/Y/Z into one four-Fp transport
with a zero fourth slot and retains homogeneous normalization and infinity.

The stage 4 correction restores the original coefficient placements while
retaining the earlier transport cleanup. Frontend fusion, native batch
affine-to-Miller boundaries, delayed reduction and alternative context layouts
remain separate candidates. No performance-based substitution or worker-policy
change was made in this correctness-only phase. This is not a claim that every
part of the old implementation is unchanged: context scheduling and removal
of R384 transport within native reductions are documented above.

## Context lifecycle

Public Miller output, the stored GT in `blst_pairing` and worker merging remain
canonical R384. No R416 object enters that context. As R48 `mul_fp12_vector`,
`avxpos4_fp12_mul` (context GT accumulation) imports both operands, runs the
packed v3 multiply and exports; FinalVerify imports both GT values, conjugates,
multiplies with the packed v3 graph and continues in R416 into the final
exponentiation. Go's `blst_pairing_merge` still uses BLST. More than 64 terms
are combined as R416 block products with the packed v3 multiply and exported
once. Single/FAV's two-term equation remains R52 from import through final
exponentiation.
The VMS commit/merge/finalize ownership and failure transitions are unchanged.
Invalid pointer/size checks occur before output writes. Finalverify rejects
zero inputs. No new mutable global state or dynamic allocation is introduced.

## Validation scope

`tests/test_pairing_r52.c` uses a GMP schoolbook polynomial oracle in
`Fp2[w]/(w^6−(1+u))`, independently of the production Fp6/Fp12 decomposition.
It checks normalized bounds and canonical exports, zero/lazy-zero/p−1/2p−1,
random inputs, exact aliases, ordinary powers for Frobenius and the full 3E
exponent, inverses, and cyclotomic square on easy-part outputs. It compares
all 68 lines and intermediate affine point results for each generated G2 input
against BLST, including non-unit projective Z.
Stage 3 adds all 4096 independent lazy-one representations and continuous
cyclotomic-square counts 0/1/2/3/9/15/32, including aliases and non-cyclotomic
polynomial comparisons against the retained control (not ordinary-square claims).
Stage 4 added 512 independent GMP split-field cases. After the Y
substitution these are 512 GMP cases over all sixteen Y add/sub lane masks,
including normalized bounds and aliases; Y multiply, square, xi and
`conv_dtoy` checks against BLST; and 256 cases requiring the Y adapters to
equal the pinned split originals bitwise. Stage 4 also added 64 sparse-field
poison cases; original-layout general arithmetic versus the polynomial oracle;
and mixed multiply-plus-square runs including both-input aliases.

`tests/test_pairing.c` checks the public adapter against BLST across widths
through 129, infinity filtering, cancellation, wrong equations, pointer/size
errors and guarded boundaries. Link-time counters verify the exact narrow,
two-, four- and eight-lane grouping decisions and final-exponent use; an
R48-entry trap detects accidental fallback from this adapter. Other C and Prysm tests cover context mixing,
Single/FAV/VMS, late rejection, worker disposal and reuse.

`tests/test_pairing_r52_wide.c` checks every n from zero to each direct wide
entry's limit, independently of the scheduler. Four input patterns cover
distinct random points, repetition, adjacent cancellation and cancellation
across groups. Every unmerged lane is compared against its own BLST pairing
product; unused lanes must be raw one. Butterfly output must equal a scalar
product of the same lane values exactly. The test also compares against the
original R48 scheduler after final exponentiation, varies group partitions,
and checks normalized/canonical bounds, guarded tails and unchanged outputs
on pointer/size rejection.
The two-instance production and generic towers are also compared exactly
before final exponentiation. Direct two-instance square/sparse tests compare
against BLST on 128 pairs of distinct arbitrary, lazy and boundary inputs;
production Miller calls exercise exact in-place aliases of the core functions.

Validation records identify the actual source/native profile and binary hashes.
ASan/UBSan covers the new tower, exponent, Miller and adapter translation units;
unchanged arithmetic/assembly kernels and BLST are not fully instrumented.
Go race/cgocheck2 checks the Go/cgo lifecycle and does not make native C code
race-instrumented. Passing these tests is not a complete formal proof.

The formulas and exponent chain retain BLST attribution and Apache-2.0 terms
in each source file and `third_party/blst/LICENSE`. VROOM code is not used.
