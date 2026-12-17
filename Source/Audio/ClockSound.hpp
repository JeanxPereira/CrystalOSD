#pragma once
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <utility>
#include <vector>

#include "Assets/Bytes.hpp"
#include "Assets/Resources.hpp"
#include "Audio/SpuWrite.hpp"
#include "Audio/Driver/Driver.hpp"
#include "Audio/Spu2/Spu2.hpp"

namespace audio {

enum class Video { Ntsc, Pal };

struct ClockSoundSources {
    driver::Sources driver;
    assets::Bytes spuRam;
    uint32_t spuTicks = 0;
};

ClockSoundSources clockSoundSources(const std::filesystem::path& resources);
ClockSoundSources clockSoundSources(const assets::AssetSet& decoded);

struct ClockSoundOptions {
    Video video = Video::Ntsc;
    uint64_t preRollSamples = 0;
};

struct LoggedCommand {
    uint64_t sample = 0;
    DriverCommand command;
};

class ClockSound {
public:
    explicit ClockSound(ClockSoundSources sources, ClockSoundOptions options = {});
    ClockSound(const ClockSound&) = delete;
    ClockSound& operator=(const ClockSound&) = delete;

    void queue(const DriverCommand& command);
    void setInterpolation(audio::spu2::Interpolation interpolation);
    void render(int16_t* interleavedStereo, size_t frames);
    uint64_t position() const;
    std::vector<LoggedCommand> commandLog() const;

private:
    struct Event {
        bool tick = false;
        bool automatic = false;
        uint32_t frame = 0;
        DriverCommand command;
    };
    struct Pending {
        uint32_t address;
        uint16_t value;
    };

    uint32_t frameOf(uint64_t sample) const;
    void enqueue(uint64_t sample, const DriverCommand& command);
    void scheduleAutoTick();
    void run(uint64_t sample, const Event& event);

    mutable std::mutex m_lock;
    ClockSoundOptions m_options;
    audio::spu2::Spu2 m_spu;
    std::unique_ptr<driver::Driver> m_driver;
    std::multimap<std::pair<uint64_t, int>, Event> m_events;
    std::vector<LoggedCommand> m_log;
    std::multimap<uint64_t, Pending> m_pending;
    uint64_t m_mixed = 0;
    uint64_t m_nextTickCycle = 0;
    uint32_t m_tickIndex = 0;
};

}
