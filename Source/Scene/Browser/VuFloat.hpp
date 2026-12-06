#pragma once
#include <cmath>
#include <cstdint>

#include "Scene/Math/Numeric.hpp"

namespace scene::browser {

inline float vuSat(float value) {
    if (std::isinf(value)) return value < 0 ? -kMaxFloat : kMaxFloat;
    return value;
}

// HDD OSD 0x002A6B10: a denormal operand reads as a signed zero, an infinity or NaN as the largest single of its sign.
inline float vuRead(uint32_t bits) {
    if ((bits & 0x7f800000u) == 0x7f800000u) return (bits >> 31) != 0 ? -kMaxFloat : kMaxFloat;
    if ((bits & 0x7f800000u) == 0) return (bits >> 31) != 0 ? -0.0f : 0.0f;
    return asFloat(bits);
}

}
