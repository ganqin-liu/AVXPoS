"""Integer-level specification only; this is not a SIMD implementation.

No production-code, per-instruction accumulator, or constant-time property is
proved by executing this model. The sequential inverse-radix recurrence and
its output bound are deliberately separate from ordinary Montgomery REDC.
"""
from dataclasses import dataclass
from fractions import Fraction

P = int(
    "1a0111ea397fe69a4b1ba7b6434bacd7"
    "64774b84f38512bf6730d2a0f6b0f624"
    "1eabfffeb153ffffb9feffffffffaaab", 16
)


@dataclass(frozen=True)
class Parameters:
    radix: int
    limbs: int = 8

    def __post_init__(self):
        if self.radix not in (51, 52) or self.limbs != 8:
            raise ValueError("This project models eight-limb R51/R52 BLS12-381")

    @property
    def beta(self):
        return 1 << self.radix

    @property
    def R(self):
        return self.beta ** self.limbs

    @property
    def rho(self):
        return pow(self.beta, -1, P)

    @property
    def mu(self):
        return -pow(P, -1, self.beta) % self.beta

    def digits(self, value, count=None):
        count = self.limbs if count is None else count
        if not 0 <= value < self.beta ** count:
            raise ValueError("Integer does not fit; top carry must not be discarded")
        return [(value >> (self.radix * i)) & (self.beta - 1)
                for i in range(count)]

    def join(self, digits):
        return sum(value * self.beta ** i for i, value in enumerate(digits))


def montgomery_reduce(value, params):
    """Textbook integer REDC, without canonicalization."""
    if value < 0:
        raise ValueError("Unsigned REDC model takes a nonnegative integer")
    q = (-value * pow(P, -1, params.R)) % params.R
    return (value + q * P) // params.R


def inverse_radix_reduce(value, params):
    """Seven inverse-beta folds and one standard Montgomery round."""
    if value < 0:
        raise ValueError("Signed inputs require a separate algorithm or offset")
    beta, rho = params.beta, params.rho
    c = value
    for _ in range(params.limbs - 1):
        high, low = divmod(c, beta)
        c = high + low * rho
    q = (c * params.mu) % beta
    if (c + q * P) % beta:
        raise ArithmeticError("The final Montgomery numerator must be divisible")
    return (c + q * P) // beta


def inverse_output_upper(value, params):
    """Strict rational upper bound; no floating-point range decision."""
    return Fraction(value, params.R) + params.rho + P


def numerator_upper(operation, multiple, offset_multiple=16):
    """Strict supremum for normalized components < multiple*p.

    The implemented kernels always use K=16, even for smaller input tiers.
    `signed_with_offset` uses K^2*p^2 on the real component. These are
    integer bounds only; instruction-level widths are checked separately.
    """
    if not 0 < multiple <= offset_multiple:
        raise ValueError("Input tier must fit the fixed modular offset")
    A, K = multiple, offset_multiple
    if operation == "fp_mul":
        return Fraction(multiple * multiple * P * P)
    if operation == "fp2_fused":
        return Fraction(A * (A + K) * P * P)
    if operation == "signed_with_offset":
        return Fraction((A * A + K * K) * P * P)
    if operation == "fp2_sqr":
        # (u+v)*(u+K*p-v) increases in u; v peaks at min(A,K/2)*p.
        v = min(Fraction(A), Fraction(K, 2))
        return (Fraction(A*A + K*A) + K*v - v*v) * P * P
    raise ValueError(operation)


def convert_montgomery(value, source_bits, target_bits):
    """Integer oracle for a boundary conversion; not a proposed hot path."""
    return value * pow(2, target_bits, P) * pow(pow(2, source_bits, P), -1, P) % P
