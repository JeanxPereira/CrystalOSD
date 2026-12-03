#pragma once
#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "Scene/Browser/IconDraw.hpp"
#include "Scene/Browser/IconMesh.hpp"
#include "Scene/Math/Arithmetic.hpp"

namespace scene::browser {

constexpr int32_t kIconVuMemory = 1024;
constexpr int32_t kIconBufferBase = 28, kIconBufferOffset = 498;

template <class A>
class IconVu {
public:
    IconVu();

    void beginDraw(int32_t shapes, const std::array<Vec4, kIconVuQuads>& memory);
    const std::vector<IconQuad>& runChunk(std::span<const IconQuad> chunk);

private:
    struct Fmac {
        int32_t target = 0;
        uint8_t dest = 0;
        IconQuad value{};
    };
    enum class Fn { ADD, SUB, MADD, MSUB, MAX, MINI, MUL };
    enum class Second { Lane, Vf, Q, I };
    struct Written {
        int32_t reg = -1;
        int32_t old = 0;
        bool flags = false;
    };
    static constexpr int32_t kAcc = -1;

    void program(int32_t shapes, int32_t pc);
    void program1(int32_t pc);
    void program2(int32_t pc);
    void program4(int32_t pc);
    void program6(int32_t pc);
    void program8(int32_t pc);

    static float read(uint32_t bits);
    static uint32_t result(float value);
    Fmac fmac(Fn fn, Second second, uint8_t dest, int32_t fs, int32_t ft, int32_t lane, int32_t target) const;
    Fmac ftoi(uint8_t dest, int32_t fs, int32_t target, float scale) const;
    Fmac cross(bool subtract, uint8_t dest, int32_t fs, int32_t ft, int32_t target) const;
    void commit(const Fmac& u, bool flags);
    void begin();
    void setInt(int32_t reg, int32_t value, bool flags);
    int32_t branchRead(int32_t reg) const;
    void load(uint8_t dest, int32_t reg, int32_t address);
    void store(uint8_t dest, int32_t reg, int32_t address);
    void storeInt(uint8_t dest, int32_t value, int32_t address);
    int32_t loadInt(int32_t address, uint8_t dest);
    void move(uint8_t dest, int32_t to, int32_t from);
    void divide(int32_t fs, int32_t fsf, int32_t ft, int32_t ftf);
    void kick(int32_t address);

    std::array<IconQuad, 32> m_vf{};
    IconQuad m_acc{};
    std::array<int32_t, 16> m_vi{};
    std::array<IconQuad, kIconVuMemory> m_mem{};
    uint32_t m_q = 0, m_i = 0;
    int32_t m_mac = 0;
    int32_t m_top = 0, m_tpc = 0;
    int32_t m_tops = 0, m_flip = 0;
    int32_t m_shapes = 0;
    Written m_written, m_before;
    std::vector<IconQuad> m_packet;
};

extern template class IconVu<EeArithmetic>;
extern template class IconVu<NativeArithmetic>;

}
