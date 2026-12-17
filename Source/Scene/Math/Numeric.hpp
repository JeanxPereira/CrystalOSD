#pragma once
#include <bit>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <utility>

namespace scene {

inline float asFloat(uint32_t bits) { return std::bit_cast<float>(bits); }
inline int32_t s16(int32_t x) { return static_cast<int16_t>(static_cast<uint16_t>(x)); }
inline int32_t u16(int32_t x) { return x & 0xffff; }

constexpr float kMaxFloat = 3.4028234663852886e38f;

// Saturates, NaN gives 0.
inline int32_t toInt(float x) {
    if (std::isnan(x)) return 0;
    if (x >= 2147483647.0f) return INT32_MAX;
    if (x <= -2147483648.0f) return INT32_MIN;
    return static_cast<int32_t>(x);
}

inline uint32_t toUnsigned(float x) { return x > 0.0f && x < 4294967296.0f ? static_cast<uint32_t>(x) : 0u; }

// A turn is 0x10000.
inline float sin16(int32_t angle) { return std::sin(static_cast<float>(s16(angle)) * (2.0f * std::numbers::pi_v<float> / 65536.0f)); }

inline float cos16(int32_t angle) { return std::cos(static_cast<float>(s16(angle)) * (2.0f * std::numbers::pi_v<float> / 65536.0f)); }

// Division by zero gives the largest float of the quotient's sign.
inline float quotientOrMax(float a, float b) {
    if (b == 0.0f) return (a < 0.0f || (a == 0.0f && std::signbit(a))) != std::signbit(b) ? -kMaxFloat : kMaxFloat;
    return a / b;
}

inline std::pair<float, float> sineCosine(float radians) { return {std::sin(radians), std::cos(radians)}; }

}
