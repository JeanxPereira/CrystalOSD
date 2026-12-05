#pragma once
#include <array>
#include <cstdint>

#include "Scene/Frame.hpp"
#include "Scene/Math/Arithmetic.hpp"
#include "Scene/Math/Matrix.hpp"
#include "Scene/Browser/Transition.hpp"
#include "Scene/Program/ProgramImage.hpp"

namespace scene::browser {

struct FlareConstants {
    float step = 0;
    float size = 0;
    float factor = 0;
    float limit = 0;
    float focusStep = 0;
    float angleStep = 0;
    float rootAngle = 0;
    float rootY = 0;
    std::array<int32_t, 4> blend{0, 2, 0, 1};
    TransitionConstants transition;
    static FlareConstants load(const ProgramImage& program);
};

struct FlareView {
    int32_t pageIn = 0;
    bool pal = false;
};

struct FlareGrid {
    bool flagged = false;
    int32_t count = 0;
    int32_t cursor = 0;
    int32_t first = 0;
    int32_t cols = 1;
    int32_t rows = 1;
    float f0 = 0, f4 = 0;
    Vec4 item{};
    int32_t slide = 0;
    float slideFloat = 0;
    int32_t appear = 0;
    Mat4 page = Matrix<EeArithmetic>::identity();
};

struct FlareState {
    int32_t mode = 0;
    bool drawing = false;
    bool emptyPage = false;
    float d8 = 0, dc = 0;
    int32_t m = 0, appear = 0;
    float e8 = 0, ec = 0, f0 = 0, f4 = 0;
    float angle = 0;
    Vec4 position{}, previous{}, current{};
    Mat4 page = Matrix<EeArithmetic>::identity();
    std::array<int32_t, 4> colour{}, target{};
};

constexpr int32_t kFlareGrid = 0;
constexpr int32_t kFlareDeviceRow = 2;

template <class A>
class Flare {
public:
    explicit Flare(const FlareConstants& constants = {}, bool aspectOne = false);

    static Mat4 pageMatrix(const FlareConstants& constants, float depth);
    static float slideFloat(int32_t slide, bool pal);

    void pageChange(int32_t mode, const Mat4& page);
    void enterPage(const Mat4& page, bool empty);
    void tick(const FlareView& view, const FlareGrid& grid);
    void advanceAngle();
    void draw(Frame& frame, const Mat4& viewProjection) const;

    int32_t mode() const { return m_s.mode; }
    const FlareState& state() const { return m_s; }
    void restore(const FlareState& state) { m_s = state; }

private:
    void resetPosition();
    void counter(const FlareView& view);
    void deviceRow(const FlareView& view);
    void gridPosition(const FlareView& view, const FlareGrid& grid);
    void pageInRamp(const FlareView& view);

    FlareConstants m_constants;
    bool m_aspectOne;
    FlareState m_s;
};

extern template class Flare<EeArithmetic>;
extern template class Flare<NativeArithmetic>;

}
