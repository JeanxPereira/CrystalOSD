#include "Scene/Browser/IconVu.hpp"

#include <cmath>

namespace scene::browser {

namespace {

template <class A>
float sat(float value) {
    if (std::isinf(value)) return value < 0 ? -kMaxFloat : kMaxFloat;
    return value;
}

}

template <class A>
IconVu<A>::IconVu() {
    m_vf[0] = {0, 0, 0, 0x3f800000u};
}

// HDD OSD 0x002A6B10: a denormal operand reads as a signed zero, an infinity or NaN as the largest single of its sign.
template <class A>
float IconVu<A>::read(uint32_t bits) {
    if ((bits & 0x7f800000u) == 0x7f800000u) return (bits >> 31) != 0 ? -kMaxFloat : kMaxFloat;
    if ((bits & 0x7f800000u) == 0) return (bits >> 31) != 0 ? -0.0f : 0.0f;
    return asFloat(bits);
}

template <class A>
uint32_t IconVu<A>::result(float value) {
    return floatBits(sat<A>(value));
}

// HDD OSD 0x002A6B10: an FMAC result is the EE's operation, cut toward zero; a multiply-add is the product cut, then the sum cut.
template <class A>
typename IconVu<A>::Fmac IconVu<A>::fmac(Fn fn, Second second, uint8_t dest, int32_t fs, int32_t ft, int32_t lane, int32_t target) const {
    Fmac out;
    out.target = target;
    out.dest = dest;
    for (int32_t k = 0; k < 4; ++k) {
        if (((dest >> (3 - k)) & 1) == 0) continue;
        const float x = read(m_vf[static_cast<size_t>(fs)][static_cast<size_t>(k)]);
        float y = 0;
        switch (second) {
        case Second::Lane: y = read(m_vf[static_cast<size_t>(ft)][static_cast<size_t>(lane)]); break;
        case Second::Vf: y = read(m_vf[static_cast<size_t>(ft)][static_cast<size_t>(k)]); break;
        case Second::Q: y = read(m_q); break;
        case Second::I: y = read(m_i); break;
        }
        const float accumulated = read(m_acc[static_cast<size_t>(k)]);
        float r = 0;
        switch (fn) {
        case Fn::ADD: r = A::add(x, y); break;
        case Fn::SUB: r = A::sub(x, y); break;
        case Fn::MUL: r = A::mul(x, y); break;
        case Fn::MADD: r = A::add(accumulated, sat<A>(A::mul(x, y))); break;
        case Fn::MSUB: r = A::sub(accumulated, sat<A>(A::mul(x, y))); break;
        case Fn::MAX: r = x > y ? x : y; break;
        case Fn::MINI: r = x < y ? x : y; break;
        }
        out.value[static_cast<size_t>(k)] = result(r);
    }
    return out;
}

template <class A>
typename IconVu<A>::Fmac IconVu<A>::ftoi(uint8_t dest, int32_t fs, int32_t target, float scale) const {
    Fmac out;
    out.target = target;
    out.dest = dest;
    for (int32_t k = 0; k < 4; ++k) {
        if (((dest >> (3 - k)) & 1) == 0) continue;
        out.value[static_cast<size_t>(k)] = static_cast<uint32_t>(A::toInt(sat<A>(A::mul(read(m_vf[static_cast<size_t>(fs)][static_cast<size_t>(k)]), scale))));
    }
    return out;
}

template <class A>
typename IconVu<A>::Fmac IconVu<A>::cross(bool subtract, uint8_t dest, int32_t fs, int32_t ft, int32_t target) const {
    Fmac out;
    out.target = target;
    out.dest = dest;
    const auto a = [&](int32_t k) { return read(m_vf[static_cast<size_t>(fs)][static_cast<size_t>(k)]); };
    const auto b = [&](int32_t k) { return read(m_vf[static_cast<size_t>(ft)][static_cast<size_t>(k)]); };
    const float product[3] = {sat<A>(A::mul(a(1), b(2))), sat<A>(A::mul(a(2), b(0))), sat<A>(A::mul(a(0), b(1)))};
    for (int32_t k = 0; k < 3; ++k) {
        if (((dest >> (3 - k)) & 1) == 0) continue;
        out.value[static_cast<size_t>(k)] = result(subtract ? A::sub(read(m_acc[static_cast<size_t>(k)]), product[k]) : product[k]);
    }
    return out;
}

template <class A>
void IconVu<A>::commit(const Fmac& u, bool flags) {
    int32_t mac = 0;
    for (int32_t k = 0; k < 4; ++k) {
        if (((u.dest >> (3 - k)) & 1) == 0) continue;
        const uint32_t bits = u.value[static_cast<size_t>(k)];
        if ((bits & 0x7fffffffu) == 0) mac |= 1 << (3 - k);
        if ((bits >> 31) != 0) mac |= 1 << (7 - k);
        if (u.target == kAcc) m_acc[static_cast<size_t>(k)] = bits;
        else if (u.target != 0) m_vf[static_cast<size_t>(u.target)][static_cast<size_t>(k)] = bits;
    }
    if (flags) m_mac = mac;
}

template <class A>
void IconVu<A>::begin() {
    m_before = m_written;
    m_written = {};
}

template <class A>
void IconVu<A>::setInt(int32_t reg, int32_t value, bool flags) {
    if (reg == 0) return;
    m_written = {reg, m_vi[static_cast<size_t>(reg)], flags};
    m_vi[static_cast<size_t>(reg)] = value & 0xffff;
}

template <class A>
int32_t IconVu<A>::branchRead(int32_t reg) const {
    return m_before.reg == reg && !m_before.flags ? m_before.old : m_vi[static_cast<size_t>(reg)];
}

template <class A>
void IconVu<A>::load(uint8_t dest, int32_t reg, int32_t address) {
    for (int32_t k = 0; k < 4; ++k)
        if (((dest >> (3 - k)) & 1) != 0) m_vf[static_cast<size_t>(reg)][static_cast<size_t>(k)] = m_mem[static_cast<size_t>(address & (kIconVuMemory - 1))][static_cast<size_t>(k)];
}

template <class A>
void IconVu<A>::store(uint8_t dest, int32_t reg, int32_t address) {
    for (int32_t k = 0; k < 4; ++k)
        if (((dest >> (3 - k)) & 1) != 0) m_mem[static_cast<size_t>(address & (kIconVuMemory - 1))][static_cast<size_t>(k)] = m_vf[static_cast<size_t>(reg)][static_cast<size_t>(k)];
}

template <class A>
void IconVu<A>::storeInt(uint8_t dest, int32_t value, int32_t address) {
    for (int32_t k = 0; k < 4; ++k)
        if (((dest >> (3 - k)) & 1) != 0) m_mem[static_cast<size_t>(address & (kIconVuMemory - 1))][static_cast<size_t>(k)] = static_cast<uint32_t>(value);
}

template <class A>
int32_t IconVu<A>::loadInt(int32_t address, uint8_t dest) {
    int32_t value = 0;
    for (int32_t k = 0; k < 4; ++k)
        if (((dest >> (3 - k)) & 1) != 0) value = static_cast<int32_t>(m_mem[static_cast<size_t>(address & (kIconVuMemory - 1))][static_cast<size_t>(k)]);
    return value;
}

template <class A>
void IconVu<A>::move(uint8_t dest, int32_t to, int32_t from) {
    for (int32_t k = 0; k < 4; ++k)
        if (((dest >> (3 - k)) & 1) != 0) m_vf[static_cast<size_t>(to)][static_cast<size_t>(k)] = m_vf[static_cast<size_t>(from)][static_cast<size_t>(k)];
}

// HDD OSD 0x002A6B10: DIV is the quotient cut toward zero, a zero divisor giving the largest single of the sign.
template <class A>
void IconVu<A>::divide(int32_t fs, int32_t fsf, int32_t ft, int32_t ftf) {
    m_q = result(A::quotientExact(read(m_vf[static_cast<size_t>(fs)][static_cast<size_t>(fsf)]), read(m_vf[static_cast<size_t>(ft)][static_cast<size_t>(ftf)])));
}

template <class A>
void IconVu<A>::kick(int32_t address) {
    m_packet.clear();
    int32_t at = address & (kIconVuMemory - 1);
    for (int32_t guard = 0; guard < kIconVuMemory; ++guard) {
        const IconQuad& tag = m_mem[static_cast<size_t>(at & (kIconVuMemory - 1))];
        const uint32_t loops = tag[0] & 0x7fffu, end = (tag[0] >> 15) & 1u, flag = (tag[1] >> 26) & 3u;
        const uint32_t registers = (tag[1] >> 28) != 0 ? (tag[1] >> 28) : 16u;
        const uint32_t data = flag == 0 ? loops * registers : flag == 1 ? (loops * registers + 1) / 2 : loops;
        for (uint32_t k = 0; k < 1 + data; ++k) {
            const int32_t quad = at + static_cast<int32_t>(k);
            m_packet.push_back(quad < kIconVuMemory ? m_mem[static_cast<size_t>(quad)] : IconQuad{});
        }
        at += 1 + static_cast<int32_t>(data);
        if (end == 1) break;
    }
}

template <class A>
void IconVu<A>::program(int32_t shapes, int32_t pc) {
    switch (shapes) {
    case 1: program1(pc); break;
    case 2: program2(pc); break;
    case 4: program4(pc); break;
    case 6: program6(pc); break;
    case 8: program8(pc); break;
    default: break;
    }
}

template <class A>
void IconVu<A>::beginDraw(int32_t shapes, const std::array<Vec4, kIconVuQuads>& memory) {
    m_shapes = shapes;
    for (int32_t q = 0; q < kIconVuQuads; ++q) {
        if (q >= kIconVuP && q < kIconVuWeights) continue;
        for (int32_t k = 0; k < 4; ++k) m_mem[static_cast<size_t>(q)][static_cast<size_t>(k)] = floatBits(memory[static_cast<size_t>(q)][static_cast<size_t>(k)]);
    }
    m_top = m_tops;
    m_tops = m_flip == 0 ? kIconBufferBase + kIconBufferOffset : kIconBufferBase;
    m_flip ^= 1;
    program(shapes, 0);
    m_flip = 0;
    m_tops = kIconBufferBase;
}

template <class A>
const std::vector<IconQuad>& IconVu<A>::runChunk(std::span<const IconQuad> chunk) {
    m_top = m_tops;
    for (size_t i = 0; i < chunk.size(); ++i) m_mem[(static_cast<size_t>(m_top) + i) & (kIconVuMemory - 1)] = chunk[i];
    m_tops = m_flip == 0 ? kIconBufferBase + kIconBufferOffset : kIconBufferBase;
    m_flip ^= 1;
    program(m_shapes, m_tpc);
    return m_packet;
}

#include "Scene/Browser/IconPrograms.inc"

#ifndef SCENE_NATIVE_ONLY
template class IconVu<EeArithmetic>;
#endif
template class IconVu<NativeArithmetic>;

}
