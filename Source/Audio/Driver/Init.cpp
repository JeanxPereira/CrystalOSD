#include <cstdio>
#include <stdexcept>
#include <string>

#include "Audio/Driver/State.hpp"

namespace audio::driver {

namespace {

uint32_t paramAddress(const Tables& tables, uint32_t entry) {
    const uint32_t core = entry & 1;
    const uint32_t stride = (entry & 0x80) != 0 ? 0x28 : 0x400;
    const uint32_t base = tables.registerBases.at((entry >> 8) & 0xff);
    return (base + core * stride + ((entry & 0x3e) << 3)) & 0x1fffffff;
}

}

void Driver::State::init(const DriverCommand& command) {
    const uint32_t a = command.words[0];
    const uint32_t b = command.words[1];
    const uint32_t c = command.words[2];
    const auto w = [&](uint32_t address, int64_t value) { regs.write(address, value); };
    const auto sdInit = [&] {
        using namespace reg;
        w(kSpdifMode, 0x900);
        w(kSpdifMedia, 0x200);
        w(kSpdif7ca, 0x8);
        w(kSpdifOut, 0);
        w(kSpdifOut, 0x8000);
        for (int core : {0, 1}) { w(volume(core, Mvoll), 0); w(volume(core, Mvolr), 0); }
        for (int core : {0, 1}) w(reg::core(core, Admas), 0);
        for (int core : {0, 1}) w(reg::core(core, Attr), 0);
        for (int core : {0, 1}) w(reg::core(core, Attr), 0x8000);
        for (int core : {0, 1}) { w(volume(core, Mvoll), 0); w(volume(core, Mvolr), 0); }
        for (int core : {0, 1}) { w(reg::core(core, Koff0), 0xffff); w(reg::core(core, Koff1), 0xff); }
        for (uint32_t base : {uint32_t(Pmon0), uint32_t(Non0)})
            for (int core : {0, 1}) { w(reg::core(core, base), 0); w(reg::core(core, base + 2), 0); }
        w(reg::core(0, Esah), 0xe); w(reg::core(0, Esal), 0xfff8); w(reg::core(1, Esah), 0xf); w(reg::core(1, Esal), 0xfff8);
        w(reg::core(0, Tsah), 0); w(reg::core(0, Tsal), 0x2800);
        for (int value : {0x707, 0}) for (int k = 0; k < 8; ++k) w(reg::core(0, Data), value);
        w(reg::core(0, Attr), 0x8010);
        w(reg::core(0, Attr), 0x8000);
        for (int v = 0; v < 24; ++v) {
            const std::pair<uint32_t, int> params[5] = {{Voll, 0}, {Volr, 0}, {Pitch, 0x3fff}, {Adsr1, 0}, {Adsr2, 0}};
            for (const auto& [param, value] : params) for (int core : {1, 0}) w(voice(core, v, param), value);
            for (bool low : {false, true}) for (int core : {1, 0}) w(voiceStart(core, v, low), low ? 0x2800 : 0);
        }
        for (int core : {1, 0}) w(reg::core(core, Kon0), 0xffff);
        for (int core : {1, 0}) w(reg::core(core, Kon1), 0xff);
        for (int core : {1, 0}) w(reg::core(core, Koff0), 0xffff);
        for (int core : {1, 0}) w(reg::core(core, Koff1), 0xff);
        w(reg::core(0, Endx1), 0);
        w(reg::core(0, Endx0), 0);
        w(kSpdifOut, 0xc032);
        w(reg::core(0, Attr), 0xc000);
        w(reg::core(1, Attr), 0xc001);
        for (int core : {0, 1})
            for (uint32_t base : {uint32_t(Vmixl0), uint32_t(Vmixr0), uint32_t(Vmixel0), uint32_t(Vmixer0)}) {
                w(reg::core(core, base), 0xffff);
                w(reg::core(core, base + 2), 0xff);
            }
        w(reg::core(0, Mmix), 0xff0);
        w(reg::core(1, Mmix), 0xffc);
        for (int core : {0, 1}) { w(volume(core, Mvoll), 0); w(volume(core, Mvolr), 0); }
        for (int core : {0, 1}) { w(volume(core, Evoll), 0); w(volume(core, Evolr), 0); }
        w(reg::core(0, Eea), 0xe);
        w(reg::core(1, Eea), 0xf);
        w(volume(0, Avoll), 0); w(volume(0, Avolr), 0); w(volume(1, Avoll), 0x7fff); w(volume(1, Avolr), 0x7fff);
        w(volume(0, Bvoll), 0); w(volume(0, Bvolr), 0); w(volume(1, Bvoll), 0); w(volume(1, Bvolr), 0);
    };

    switch (command.id) {
        case 0x6010: {
            banks = {};
            slots.fill(Slot{});
            ctx = Context{};
            for (Voice& v : voices) {
                v = Voice{};
                v.slot = 0xffff;
            }
            sdInit();
            for (int core : {0, 1}) {
                regs.write(reg::core(core, reg::Eea), ((0x1fffffu - (uint32_t(core) << 17)) >> 17) & 0xffff);
                EffectAttr attr = getEffectAttr(core);
                attr.depthL = 0;
                attr.depthR = 0;
                attr.mode |= 0x100;
                setEffectAttr(attr);
            }
            break;
        }
        case 0x6060: {
            SoundFile* file = bankFileAt(a);
            if (!file) return;
            for (int k = 0; k < 0x7f; ++k) {
                if (!banks[k].file) {
                    banks[k] = {file, b >> 3};
                    return;
                }
            }
            return;
        }
        case 0x6090: {
            const int64_t bank = s16(a);
            Sequence* sequence = sequenceAt(b);
            if (bank < 0 || bank >= kBankCount || !sequence) return;
            if (!banks[bank].file) return;
            for (Slot& slot : slots) {
                if (slot.allocated || slot.playing) continue;
                slot.allocated = true;
                slot.playing = false;
                slot.wait = 0;
                slot.sequence = sequence;
                slot.position = 0x110;
                slot.status = sequence->file.u8(0x110);
                slot.data1 = sequence->file.u8(0x111);
                slot.data2 = sequence->file.u8(0x112);
                slot.running = slot.status;
                slot.bank = uint16_t(bank);
                slot.division = sequence->file.u16(2);
                slot.tempo = sequence->file.u16(4);
                const int32_t product = int32_t((uint32_t(slot.division) * uint32_t(slot.tempo)) << 12);
                const uint32_t hz = ctx.tickRate;
                const int32_t divided = hz == 0 ? 0 : product / int32_t(hz);
                slot.step = uint32_t(div60(divided));
                return;
            }
            return;
        }
        case 0x60a0:
            ctx.tickRate = uint16_t(u16(a));
            break;
        case 0x60c0: {
            EffectAttr attr = getEffectAttr(s16(a));
            attr.mode = int32_t(u16(b) | 0x100);
            setEffectAttr(attr);
            break;
        }
        case 0x6130: {
            const int32_t index = s16(a);
            if (index < 0 || index >= kSlotCount) break;
            const Slot& slot = slots[index];
            if (s16(b) < 0x80 && slot.allocated) {
                slot.sequence->volume = uint8_t(b);
                for (int j = 0; j < kVoiceCount; ++j) {
                    Voice& v = voices[j];
                    if (v.active && v.slot == uint32_t(index) && v.bank == slot.bank) {
                        v.sequenceVolume = slot.sequence->volume;
                        setParam(1, j, reg::Voll, voiceVolumeOf(v, 0));
                        setParam(1, j, reg::Volr, voiceVolumeOf(v, 1));
                    }
                }
            }
            break;
        }
        case 0x6140: {
            const int32_t index = s16(a);
            if (index < 0 || index >= kSlotCount) break;
            Slot& slot = slots[index];
            if (slot.allocated && bankUsable(slot.bank)) slot.playing = true;
            slot.stopped = false;
            break;
        }
        case 0x6150: {
            const int32_t index = s16(a);
            if (index < 0 || index >= kSlotCount) break;
            Slot& slot = slots[index];
            const int32_t mode = s16(b);
            if (!(slot.allocated && bankUsable(slot.bank))) break;
            int silence = 0;
            bool proceed = true;
            if (mode == 0 || mode == 1) {
                slot.position = 0x110;
                slot.playing = false;
                slot.stopped = true;
                slot.loops = 0;
                slot.wait = 0;
                if (mode == 1) silence = 1;
            } else if (mode == 2 || mode == 3) {
                if (slot.playing) {
                    slot.playing = false;
                    if (mode == 3) proceed = false;
                } else if (!slot.stopped) {
                    slot.playing = true;
                    proceed = false;
                } else if (mode == 3) {
                    proceed = false;
                }
            } else {
                proceed = false;
            }
            if (!proceed) break;
            for (int j = 0; j < kVoiceCount; ++j) {
                Voice& v = voices[j];
                if (v.slot != uint32_t(index)) continue;
                v.active = false;
                v.released = true;
                v.lfo = false;
                slot.off |= uint32_t(1) << j;
                if (silence == 1) {
                    setParam(1, j, reg::Adsr1, 0);
                    setParam(1, j, reg::Adsr2, 0);
                } else if (c != 0) {
                    const uint16_t adsr2 = regs.read(reg::voice(1, j, reg::Adsr2));
                    setParam(1, j, reg::Adsr2, (adsr2 & 0xffc0) | u16(c));
                }
            }
            for (Channel& channel : slot.sequence->channels) channel.lfoDepth = 0;
            setSwitch(1, reg::Koff0, slot.off);
            slot.off = 0;
            break;
        }
        case 0x8010:
            regs.write(paramAddress(tables, u16(a)), u16(b));
            break;
        case 0x8070: {
            const uint32_t entry = u16(a);
            const uint32_t value = u16(b);
            const int core = int(entry & 1);
            const uint32_t attrAddress = reg::core(core, reg::Attr);
            const uint32_t attr = regs.read(attrAddress);
            const uint32_t kind = entry & ~1u;
            if (kind == 0xa) {
                if (value != 0) throw std::runtime_error("SPDIF mode " + std::to_string(value) + " is not modelled");
                regs.write(reg::kSpdifMedia, 0x200);
                regs.write(reg::kSpdifOut, 0xc032);
                regs.write(reg::kSpdifMode, 0x900);
            } else if (kind == 8) {
                regs.write(attrAddress, (attr & 0xc0ff) | ((value & 0x3f) << 8));
            } else {
                const uint32_t bit = tables.attrBits[(entry & 0xe) >> 1] & 31;
                regs.write(attrAddress, ((attr & ~(uint32_t(1) << bit)) | ((value & 1) << bit)) & 0xffff);
            }
            break;
        }
        case 0x61a0:
        case 0x6070:
        case 0x6200:
        case 0x6310:
            if (command.id == 0x6310) {
                const int64_t bank = s16(a);
                if (bank < 0 || bank >= kBankCount || !banks[bank].file) break;
                SoundFile& hd = *banks[bank].file;
                hd.write32(hd.u32(0x2c), uint32_t(s16(b)));
            }
            break;
        default: {
            char text[48];
            std::snprintf(text, sizeof text, "command 0x%x is not modelled", command.id);
            throw std::runtime_error(text);
        }
    }
}

}
