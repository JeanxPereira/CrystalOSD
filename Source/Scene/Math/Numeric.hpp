#pragma once
#include <bit>
#include <cmath>
#include <cstdint>
#include <utility>

#include <xmmintrin.h>

namespace scene {

inline uint32_t floatBits(float x) { return std::bit_cast<uint32_t>(x); }
inline float asFloat(uint32_t bits) { return std::bit_cast<float>(bits); }
inline float down(float x) { return asFloat(floatBits(x) - 1u); }
inline int32_t s16(int32_t x) { return static_cast<int16_t>(static_cast<uint16_t>(x)); }
inline int32_t u16(int32_t x) { return x & 0xffff; }

constexpr float kMaxFloat = 3.4028234663852886e38f;
constexpr float kMinNormal = 1.1754943508222875e-38f;

// Rounds toward zero and flushes denormals while in scope.
class RoundTowardZero {
public:
    RoundTowardZero() : m_saved(_mm_getcsr()) { _mm_setcsr(m_saved | 0x6000u | 0x8000u | 0x40u); }
    ~RoundTowardZero() { _mm_setcsr(m_saved); }
    RoundTowardZero(const RoundTowardZero&) = delete;
    RoundTowardZero& operator=(const RoundTowardZero&) = delete;

private:
    unsigned m_saved;
};

// Saturates, NaN gives 0.
inline int32_t toInt(float x) {
    if (std::isnan(x)) return 0;
    if (x >= 2147483647.0f) return INT32_MAX;
    if (x <= -2147483648.0f) return INT32_MIN;
    return static_cast<int32_t>(x);
}

inline uint32_t toUnsigned(float x) { return x > 0.0f && x < 4294967296.0f ? static_cast<uint32_t>(x) : 0u; }

// A turn is 0x10000; a quarter turn is spread over 16385 steps.
inline float sin16(int32_t angle) {
    const int32_t a = s16(angle);
    int32_t v = a < 0 ? -a : a;
    if (v >= 0x4000) v = 0x8000 - v;
    const float s = std::sin(static_cast<float>(v) * (1.5707963267948966f / 16385.0f));
    return a < 0 ? -s : s;
}

inline float cos16(int32_t angle) { return sin16(s16(angle) + 0x4000); }

// Division by zero gives the largest float of the quotient's sign.
inline float quotientOrMax(float a, float b) {
    if (b == 0.0f) return (a < 0.0f || (a == 0.0f && std::signbit(a))) != std::signbit(b) ? -kMaxFloat : kMaxFloat;
    return a / b;
}

inline std::pair<float, float> sineCosine(float radians) { return {std::sin(radians), std::cos(radians)}; }

}
