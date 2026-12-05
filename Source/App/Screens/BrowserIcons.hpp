#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "Assets/IconImage.hpp"
#include "Scene/Browser/Devices.hpp"
#include "Scene/Browser/IconRender.hpp"
#include "Scene/Program/ProgramImage.hpp"

namespace app {

struct IconUpload {
    int32_t number = 0;
    std::vector<uint8_t> rgba;
};

using SaveIconReader = std::function<std::optional<std::vector<uint8_t>>(const std::string& save, const std::string& file)>;

class BrowserIcons {
public:
    BrowserIcons(std::shared_ptr<const scene::ProgramImage> program, std::shared_ptr<const assets::IconImage> image, bool pal);

    void beginFrame();
    void setPage(const scene::Mat4& page) { m_pageMatrix = page; }
    void drawDevice(scene::Frame& frame, const scene::browser::DeviceIcon& icon, const scene::browser::PageLayout& layout, int32_t device);
    void drawSave(scene::Frame& frame, const scene::browser::SaveItem& item, const scene::browser::PageLayout& layout, int32_t card, const SaveIconReader& reader);
    std::vector<IconUpload> takeUploads() { return std::exchange(m_uploads, {}); }

private:
    struct Pose {
        scene::browser::IconItem item;
        scene::browser::IconRoot root;
    };
    Pose pose(float x, float y, const std::array<float, 3>& angles, const scene::browser::PageLayout& layout, int32_t mode, int32_t stamp, float scale) const;
    scene::browser::IconSlotData slotData(const assets::Ico& ico) const;
    void queueTexture(int32_t slot, const assets::Ico& ico);
    void drawHeader(scene::Frame& frame, const scene::browser::DeviceIcon& icon, const scene::browser::PageLayout& layout, int32_t device);
    void drawSlot(scene::Frame& frame, int32_t slot, float x, float y, const std::array<float, 3>& angles, const scene::browser::PageLayout& layout, int32_t mode, int32_t device, int32_t stamp, float scale);

    std::shared_ptr<const scene::ProgramImage> m_program;
    std::shared_ptr<const assets::IconImage> m_image;
    bool m_pal;
    scene::browser::IconRenderer<scene::NativeArithmetic> m_renderer;
    scene::browser::IconLightTables m_tables;
    scene::Mat4 m_vp;
    scene::Mat4 m_pageMatrix = scene::Matrix<scene::EeArithmetic>::identity();
    std::array<float, 3> m_saveAngles{};
    int64_t m_counter = 0;
    std::vector<IconUpload> m_uploads;
};

}
