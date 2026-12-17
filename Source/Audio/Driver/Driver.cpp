#include "Audio/Driver/Driver.hpp"

#include <stdexcept>
#include <string>

#include "Audio/Driver/State.hpp"

namespace audio::driver {

Driver::State::State(Sources sources, EnvxFeed envx) : tables(std::move(sources.tables)), feed(std::move(envx)) {
    for (SoundFile& file : sources.files) {
        const uint32_t magic = file.u32(0xc);
        if (magic == kBankMagic) bankFiles.push_back(std::move(file));
        else if (magic == kSequenceMagic) sequences.emplace_back(std::move(file));
    }
}

Sequence::Sequence(SoundFile data) : file(std::move(data)), volume(file.u8(0)) {
    for (size_t k = 0; k < channels.size(); ++k) {
        const int64_t at = 0x10 + 16 * int64_t(k);
        channels[k] = {file.u8(at + 2), file.u8(at + 3), file.u8(at + 4), file.u8(at + 9), file.u8(at + 0xa)};
    }
}

SoundFile* Driver::State::bankFileAt(int64_t address) {
    for (SoundFile& file : bankFiles)
        if (file.address() == address) return &file;
    return nullptr;
}

Sequence* Driver::State::sequenceAt(int64_t address) {
    for (Sequence& sequence : sequences)
        if (sequence.file.address() == address) return &sequence;
    return nullptr;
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

Driver::Driver(Sources sources, EnvxFeed feed) : m_state(std::make_unique<State>(std::move(sources), std::move(feed))) {}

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
