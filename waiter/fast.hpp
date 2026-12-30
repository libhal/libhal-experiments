#include <bit>
#include <cstdint>
using u32 = std::uint32_t; using u64 = std::uint64_t;
struct division_by_u32
{
  u64 num;
  /// Must not be 0
  u32 den;
};

/// The result of `divide_by_u32()`
struct quotient_and_remainder
{
  u64 quotient;
  u32 remainder;
};

/**
 * Division of any 64-bit value by a 32-bit one that isn't known until run time,
 * using only 32-bit divides
 *
 * A Cortex-M3 has an instruction for those. For a 64-bit divide, compilers call
 * a library routine, which can take hundreds of cycles.
 *
 * This is long division with 16-bit digits, algorithm D from Knuth's "The Art
 * of Computer Programming", volume 2.
 */
[[nodiscard]] constexpr quotient_and_remainder divide_by_u32(
  division_by_u32 p_terms)
{
  auto const high = static_cast<u32>(p_terms.num >> 32U);
  auto const low = static_cast<u32>(p_terms.num);
  u32 const high_quotient = high / p_terms.den;
  u32 const high_remainder = high - (high_quotient * p_terms.den);
  auto const upper = static_cast<u64>(high_quotient) << 32U;

  if (high_remainder == 0) {
    u32 const low_quotient = low / p_terms.den;
    return {
      .quotient = upper | low_quotient,
      .remainder = low - (low_quotient * p_terms.den),
    };
  }

  // Shift both so that the denominator's top bit is set, which keeps the guess
  // for each digit below at most 2 too large. The quotient stays the same. The
  // remainder is smaller than the denominator, so no bits are lost.
  auto const shift = static_cast<u32>(std::countl_zero(p_terms.den));
  u32 const denominator = p_terms.den << shift;
  u32 const denominator_high = denominator >> 16U;
  u32 const denominator_low = denominator & 0xFFFFU;
  u64 const rest = ((static_cast<u64>(high_remainder) << 32U) | low) << shift;

  u32 remainder = static_cast<u32>(rest >> 32U);
  auto const next_digit = [&](u32 p_next_16_bits) -> u32 {
    // Guess the digit from the denominator's high half, then lower it until the
    // low half fits as well.
    u32 digit = remainder / denominator_high;
    u32 left = remainder - (digit * denominator_high);
    while ((left <= 0xFFFFU) and
           ((digit > 0xFFFFU) or
            ((digit * denominator_low) > ((left << 16U) | p_next_16_bits)))) {
      digit--;
      left += denominator_high;
    }
    // The bits that overflow here cancel out.
    remainder = ((remainder << 16U) | p_next_16_bits) - (digit * denominator);
    return digit;
  };
  auto const rest_low = static_cast<u32>(rest);
  u32 const first = next_digit(rest_low >> 16U);
  u32 const second = next_digit(rest_low & 0xFFFFU);
  return {
    .quotient = upper | (first << 16U) | second,
    .remainder = remainder >> shift,
  };
}
