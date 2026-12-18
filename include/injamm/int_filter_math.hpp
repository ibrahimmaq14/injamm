#pragma once
#include <limits>

namespace injamm::detail {

/** @brief 64bit 符号付き整数の飽和加算（オーバーフロー時は LLONG_MAX / LLONG_MIN にクランプ） */
inline constexpr long long int_filter_saturating_add(long long val, int arg) noexcept {
  constexpr auto max = std::numeric_limits<long long>::max();
  constexpr auto min = std::numeric_limits<long long>::min();
  if (arg > 0 && val > max - arg) return max;
  if (arg < 0 && val < min - arg) return min;
  return val + arg;
}

/** @brief 64bit 符号付き整数の飽和減算（オーバーフロー時は LLONG_MAX / LLONG_MIN にクランプ） */
inline constexpr long long int_filter_saturating_sub(long long val, int arg) noexcept {
  constexpr auto max = std::numeric_limits<long long>::max();
  constexpr auto min = std::numeric_limits<long long>::min();
  if (arg < 0 && val > max + arg) return max;
  if (arg > 0 && val < min + arg) return min;
  return val - arg;
}

/** @brief 64bit 符号付き整数の飽和乗算（オーバーフロー時は LLONG_MAX / LLONG_MIN にクランプ） */
inline constexpr long long int_filter_saturating_mul(long long val, int arg) noexcept {
  constexpr auto max = std::numeric_limits<long long>::max();
  constexpr auto min = std::numeric_limits<long long>::min();
  if (val == 0 || arg == 0) return 0;
  if (arg == 1) return val;
  if (arg == -1) {
    if (val == min) return max;
    return -val;
  }
  bool const neg = (val < 0) != (arg < 0);
  unsigned long long const aval = val < 0 ? 0ULL - static_cast<unsigned long long>(val) : static_cast<unsigned long long>(val);
  unsigned long long const aarg = arg < 0 ? 0ULL - static_cast<unsigned long long>(static_cast<long long>(arg))
                                          : static_cast<unsigned long long>(arg);
  unsigned long long const limit = neg ? static_cast<unsigned long long>(max) + 1ULL : static_cast<unsigned long long>(max);
  if (aval > limit / aarg) return neg ? min : max;
  unsigned long long const prod = aval * aarg;
  if (neg && prod == static_cast<unsigned long long>(max) + 1ULL) return min;
  if (neg) return -static_cast<long long>(prod);
  return static_cast<long long>(prod);
}

} // namespace injamm::detail
