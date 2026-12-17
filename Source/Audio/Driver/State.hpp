#pragma once
#include <array>
#include <cstdint>

#include "Audio/Driver/Driver.hpp"
#include "Audio/Driver/Registers.hpp"

namespace audio::driver {

inline constexpr int kSlotCount = 24;
inline constexpr int kVoiceCount = 24;
inline constexpr int kBankCount = 0x80;
inline constexpr uint32_t kBankMagic = 0x64685353;
inline constexpr uint32_t kSequenceMagic = 0x71735353;

inline int32_t s16(int64_t v) { return int32_t(int16_t(uint16_t(uint64_t(v)))); }
inline uint32_t u16(int64_t v) { return uint32_t(uint16_t(uint64_t(v))); }
inline int32_t i32(int64_t v) { return int32_t(uint32_t(uint64_t(v))); }
inline int32_t mulHi(int64_t a, int64_t b) { return int32_t((int64_t(i32(a)) * int64_t(i32(b))) >> 32); }
inline int32_t div60(int64_t x) {
    const int32_t v = i32(x);
    const int32_t hi = mulHi(v, 0x88888889);
    return ((hi + v) >> 5) - (v >> 31);
}

struct Voice {
    bool active = false;
    bool released = false;
    bool lfo = false;
    uint16_t key = 0;
    uint16_t channel = 0;
    uint16_t slot = 0;
    uint16_t age = 0;
    uint16_t bank = 0;
    uint16_t programVolume = 0;
    uint16_t velocity = 0;
    uint16_t toneVolume = 0;
    uint16_t panLeft = 0;
    uint16_t panRight = 0;
    uint16_t channelVolume = 0;
    uint16_t sequenceVolume = 0;
    uint16_t volumeMode = 0;
    uint16_t channelPan = 0;
    uint16_t tonePan = 0;
};

struct Sequence;

struct Slot {
    uint8_t status = 0;
    uint8_t running = 0;
    uint8_t data1 = 0;
    uint8_t data2 = 0;
    uint32_t wait = 0;
    uint32_t step = 0;
    uint32_t on = 0;
    uint32_t off = 0;
    uint32_t position = 0;
    Sequence* sequence = nullptr;
    bool stopped = false;
    uint16_t bank = 0;
    bool allocated = false;
    bool playing = false;
    uint16_t loops = 0;
    bool loopBack = false;
    uint8_t loopStatus = 0;
    uint16_t loopCount = 0;
    uint32_t loopStart = 0;
    uint16_t tempo = 0;
    uint16_t division = 0;
};

struct Channel {
    uint8_t program = 0;
    uint8_t volume = 0;
    uint8_t pan = 0;
    uint8_t lfoDepth = 0;
    uint8_t bend = 0;
};

struct Sequence {
    explicit Sequence(SoundFile data);
    SoundFile file;
    uint8_t volume = 0;
    std::array<Channel, 16> channels{};
};

struct Bank {
    SoundFile* file = nullptr;
    uint32_t bd = 0;
};

struct Context {
    uint32_t on = 0;
    uint32_t off = 0;
    uint16_t age = 0;
    uint16_t tickRate = 0;
};

int32_t voiceVolumeOf(const Voice& voice, int side);

struct EffectAttr {
    uint32_t core = 0;
    int32_t mode = 0;
    uint16_t depthL = 0;
    uint16_t depthR = 0;
};

struct Driver::State {
    State(Sources sources, EnvxFeed envx);
    Tables tables;
    Registers regs;
    EnvxFeed feed;
    std::vector<FillEvent> fills;

    std::array<Voice, kVoiceCount> voices{};
    std::array<Slot, kSlotCount> slots{};
    Context ctx;
    uint32_t busyMask = 0;
    std::array<uint32_t, 2> effectMode{};
    std::vector<SoundFile> bankFiles;
    std::vector<Sequence> sequences;
    std::array<Bank, kBankCount> banks{};

    bool bankUsable(int index) const { return banks[index].file && banks[index].file->u32(0x10) != 0xffffffffu; }
    SoundFile* bankFileAt(int64_t address);
    Sequence* sequenceAt(int64_t address);

    uint32_t getSwitch(int64_t core, uint32_t offset0) const;
    void setSwitch(int64_t core, uint32_t offset0, uint32_t bits);
    void setParam(int64_t core, int64_t voice, uint32_t param, int64_t value) { regs.write(reg::voice(core, voice, param), value); }
    void setAddr(int64_t core, int64_t voice, uint32_t byteAddress);

    EffectAttr getEffectAttr(int64_t core) const;
    int setEffectAttr(const EffectAttr& attr);

    void init(const DriverCommand& command);
    void effect(const DriverCommand& command);
    void ramp(const DriverCommand& command);
    void tick();
};

}
