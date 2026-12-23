#pragma once
// Fixed-width names, tiny helpers and logging shared by every layer.

#include <cstddef>
#include <cstdint>

namespace rv {

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using u64 = std::uint64_t;
using i8 = std::int8_t;
using i16 = std::int16_t;
using i32 = std::int32_t;
using i64 = std::int64_t;

template <typename T, size_t N>
constexpr int countOf(const T (&)[N]) { return int(N); }
// Always inline, like the maths in core/math.h: libraries built with other rules of arithmetic must not lend each other a copy.
#define RV_INLINE [[gnu::always_inline]] inline
template <typename T>
RV_INLINE constexpr T clampv(T v, T lo, T hi) { return v < lo ? lo : (v > hi ? hi : v); }
template <typename T>
RV_INLINE constexpr T minv(T a, T b) { return a < b ? a : b; }
template <typename T>
RV_INLINE constexpr T maxv(T a, T b) { return a > b ? a : b; }

enum class Log { Info, Warn, Error };
void logf(Log level, const char* fmt, ...) __attribute__((format(printf, 2, 3)));
int logErrorCount();
[[noreturn]] void fatal(const char* fmt, ...) __attribute__((format(printf, 1, 2)));

double nowSeconds();        // monotonic wall clock
double threadCpuSeconds();  // CPU time of the calling thread

}  // namespace rv

#define RV_LOG(...) ::rv::logf(::rv::Log::Info, __VA_ARGS__)
#define RV_WARN(...) ::rv::logf(::rv::Log::Warn, __VA_ARGS__)
#define RV_ERR(...) ::rv::logf(::rv::Log::Error, __VA_ARGS__)
