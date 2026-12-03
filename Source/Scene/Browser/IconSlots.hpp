#pragma once
#include <array>
#include <cstdint>
#include <algorithm>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "Scene/Browser/IconMesh.hpp"
#include "Scene/Math/Matrix.hpp"

namespace scene::browser {

constexpr int32_t kIconSlots = 44;
constexpr uint32_t kIconReadLimit = 0x130000;
constexpr int32_t kIconWeightWords = 56;
constexpr int32_t kIconHeaderWeight = 16;
constexpr int32_t kIconBoxCorners = 8;

struct IconKeyTrack {
    uint32_t shape = 0;
    std::vector<std::array<uint32_t, 2>> keys;
};

struct IconTrack {
    uint32_t length = 0, speedBits = 0;
    int32_t offset = 0;
    std::vector<IconKeyTrack> shapes;
};

struct IconBox {
    Vec4 min{10.0f, 0.0f, 10.0f, 1.0f};
    Vec4 max{-10.0f, -20.0f, -10.0f, 1.0f};
};

struct IconSlotData {
    uint32_t shapes = 0;
    float headerFloat = 0;
    IconBox box;
    IconTrack track;
    std::vector<std::vector<IconQuad>> chunks;
    bool textured = false;
};

enum class IconLoad { Hit, Loaded, Failed };

struct IconLoadResult {
    IconLoad result = IconLoad::Failed;
    int32_t slot = 0;
    int32_t pictureSlot = -1;
};

class IconSlots {
public:
    struct Entry {
        std::string path;
        uint64_t stamp = 0;
        bool inUse = false;
    };
    struct Allocation {
        int32_t slot = 0;
        bool hit = false;
    };
    struct Slot {
        bool loaded = false;
        IconSlotData data;
        std::array<float, kIconWeightWords> weights{};
    };

    void clear();
    Allocation allocate(const std::string& path) const;
    void touch(int32_t slot, bool inUse, int64_t counter);
    void release(int32_t slot);
    IconLoadResult load(int32_t card, const std::string& path, uint32_t fileSize, int64_t counter, const std::function<std::optional<IconSlotData>()>& parse);
    int32_t loadPicture(int32_t index, int64_t counter);
    std::span<const uint8_t> receive(std::span<const uint8_t> file);
    void install(int32_t slot, const std::string& path, IconSlotData data, int64_t counter);

    const Entry& entry(int32_t slot) const { return m_entries[slot]; }
    const Slot& slot(int32_t slot) const { return m_slots[slot]; }
    Slot& slot(int32_t slot) { return m_slots[slot]; }
    bool loaded(int32_t slot) const { return slot >= 0 && slot < kIconSlots && m_slots[slot].loaded; }

private:
    void clearEntry(int32_t slot);

    std::array<Entry, kIconSlots> m_entries{};
    std::array<Slot, kIconSlots> m_slots{};
    std::vector<uint8_t> m_read;
};

}
