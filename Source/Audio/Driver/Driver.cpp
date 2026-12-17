#include "Audio/Driver/Driver.hpp"

#include <stdexcept>
#include <string>

#include "Audio/Driver/State.hpp"

namespace audio::driver {

Driver::State::State(const Snapshot& snapshot, assets::Bytes libsdImage, EnvxFeed envx, bool coldStart) : lib(std::move(libsdImage)), feed(std::move(envx)) {
    if (coldStart)
        for (int core : {0, 1})
            for (int at : {0x24, 0x2c, 0x30}) lib.write32(kLibsdState + at + 20 * core, 0);
    mem.load(kOsdsndBase, snapshot.osdsnd);
    mem.load(kSoundIopBase, snapshot.iop);
}

uint32_t Driver::State::getSwitch(int64_t core, uint32_t offset0) const {
    return uint32_t(regs.read(reg::core(core, offset0))) | uint32_t(regs.read(reg::core(core, offset0 + 2))) << 16;
}

void Driver::State::setSwitch(int64_t core, uint32_t offset0, uint32_t bits) {
    regs.write(reg::core(core, offset0), bits & 0xffff);
    regs.write(reg::core(core, offset0 + 2), (bits >> 16) & 0xffff);
}

void Driver::State::setAddr(int64_t core, int64_t voice, uint32_t byteAddress) {
    const uint32_t half = byteAddress >> 1;
    regs.write(reg::voiceStart(core, voice, false), half >> 16);
    regs.write(reg::voiceStart(core, voice, true), half & 0xffff);
}

Driver::Driver(const Snapshot& snapshot, assets::Bytes libsd, EnvxFeed feed, bool coldStart)
    : m_state(std::make_unique<State>(snapshot, std::move(libsd), std::move(feed), coldStart)) {}

Driver::~Driver() = default;

void Driver::beginFrame(uint32_t frame) { m_state->regs.frame = frame; }

namespace {

constexpr uint32_t kHandlerEntryCycles = 3000;
constexpr uint32_t kCyclesPerWrite = 56;
constexpr uint64_t kClearCycles = 420750;
constexpr uint64_t kClearBytes = 28640;

// IOP cycles from the handler's entry: the mean cost of one register write, and the reverb clear's DMA wait (28640 bytes in 420750
// cycles), at the write the transfer stands before. These are the means the libsd code gave when it ran on an IOP interpreter.
void time(Driver::State& s, size_t firstWrite, size_t firstFill) {
    auto& log = s.regs.log;
    uint64_t dma = 0;
    size_t fill = firstFill;
    for (size_t k = 0; k < log.size() - firstWrite; ++k) {
        for (; fill < s.fills.size() && s.fills[fill].at - firstWrite <= k; ++fill) dma += s.fills[fill].bytes * kClearCycles / kClearBytes;
        log[firstWrite + k].cycle = uint32_t(kHandlerEntryCycles + k * kCyclesPerWrite + dma);
    }
}

}

void Driver::command(const DriverCommand& command) {
    State& s = *m_state;
    const size_t firstWrite = s.regs.log.size(), firstFill = s.fills.size();
    if (command.id == 0x6300) s.effect(command);
    else if (command.id == 0x60d0 || command.id == 0x6120) s.ramp(command);
    else s.init(command);
    time(s, firstWrite, firstFill);
}

void Driver::tick() {
    State& s = *m_state;
    const size_t firstWrite = s.regs.log.size(), firstFill = s.fills.size();
    s.tick();
    time(s, firstWrite, firstFill);
}

WriteStream Driver::takeWrites() {
    WriteStream out;
    out.swap(m_state->regs.log);
    return out;
}

std::vector<FillEvent> Driver::takeFills() {
    std::vector<FillEvent> out;
    out.swap(m_state->fills);
    return out;
}

}
