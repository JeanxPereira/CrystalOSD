#include <algorithm>
#include <stdexcept>
#include <string>

#include "Audio/Driver/State.hpp"

namespace audio::driver {

namespace {

constexpr int kSeqCore = 1;

int32_t div48000(int64_t x) {
    const int32_t v = i32(x);
    return (mulHi(v, 0x057619f1) >> 10) - (v >> 31);
}

int32_t imul(int64_t a, int64_t b) { return i32(int64_t(uint32_t(uint64_t(a)) * uint64_t(uint32_t(uint64_t(b))))); }

int32_t sequencerPitch(const Tables& tables, uint32_t root, uint32_t key, int32_t fine, uint32_t bend, uint32_t range) {
    const auto table = [&](int64_t index) { return tables.pitch.at(index & 0xffff); };
    const int32_t bendTerm = imul(int64_t(bend) - 0x40, range) >> 2;
    if (key >= root) {
        const int64_t d = (int64_t(key) - int64_t(root)) & 0xffff;
        const int64_t octave = d / 12;
        const int64_t semitone = d - 12 * octave;
        const int64_t index = (semitone << 4) + (bendTerm + 0xd0) + s16(fine);
        const int32_t x = imul(table(index), 44100);
        return div48000(i32(int64_t(uint32_t(x) << (octave & 31)))) & 0xffff;
    }
    const int64_t d = (int64_t(root) - int64_t(key)) & 0xffff;
    const int64_t octave = d / 12;
    const int64_t semitone = d - 12 * octave;
    const int64_t index = ((12 - semitone) << 4) + (bendTerm + 0xd0) + s16(fine);
    const int32_t x = imul(table(index), 44100);
    return div48000(x >> ((octave + 1) & 31)) & 0xffff;
}

class Sequencer {
public:
    explicit Sequencer(Driver::State& state) : s(state), ctx(state.ctx) {}

    void run() {
        releaseFinished();
        int changed = 0;
        for (int i = 0; i < kSlotCount; ++i) {
            Slot& slot = s.slots[i];
            if (slot.allocated && slot.playing) {
                selectBank(i);
                while (int32_t(slot.wait) <= 0) {
                    readEvent(i);
                    const int r = prepareEvent(i);
                    if (r == 1) {
                        changed = 1;
                        const uint32_t status = slot.status & 0xf0;
                        if (status == 0xb0) {
                            controller(i);
                        } else if (status == 0x90) {
                            noteOn(i);
                        } else if (status == 0x80) {
                            noteOff(i);
                        } else if (status == 0xa0) {
                        } else if (status == 0xe0) {
                            throw std::runtime_error("pitch bend is not modelled (SNDCLOKS does not use it)");
                        } else if (status == 0xc0) {
                            programChange(i);
                        } else if (status == 0xf0) {
                            const uint32_t type = slot.data1;
                            if (type == 0x2f) {
                                endOfSequence(i);
                                break;
                            }
                            if (type == 0x51) tempo(i);
                        }
                    } else {
                        changed = 0;
                    }
                    readDelta(i);
                }
                if (changed == 1) {
                    ctx.on |= slot.on;
                    ctx.off |= slot.off;
                    slot.off = 0;
                    slot.on = 0;
                    changed = 0;
                }
                if (slot.tempo != 0) slot.wait -= slot.step;
                if (slot.loopBack) {
                    slot.status = slot.loopStatus;
                    slot.running = slot.loopStatus;
                    slot.position = slot.loopStart;
                    slot.loopBack = false;
                    slot.playing = true;
                    slot.wait = 0;
                }
            }
        }
        if (ctx.off != 0) s.setSwitch(kSeqCore, reg::Koff0, ctx.off);
        if (ctx.on != 0) s.setSwitch(kSeqCore, reg::Kon0, ctx.on);
        ctx.on = 0;
        ctx.off = 0;
        voiceUpdates();
    }

private:
    Driver::State& s;
    Context& ctx;
    const SoundFile* hd = nullptr;
    Sequence* sq = nullptr;
    Channel* chan = nullptr;
    int64_t programTable = 0;
    int64_t velocityTable = 0;
    int64_t programHeader = 0;

    void voiceParam(int voice, uint32_t param, int64_t value) { s.setParam(kSeqCore, voice, param, value); }

    void selectBank(int i) {
        const Slot& slot = s.slots[i];
        sq = slot.sequence;
        hd = s.banks[slot.bank].file;
        programTable = hd->u32(0x10);
        velocityTable = hd->u32(0x14);
    }

    void readEvent(int i) {
        Slot& slot = s.slots[i];
        const uint32_t first = sq->file.u8(slot.position);
        if (first & 0x80) {
            slot.running = uint8_t(first);
            slot.status = uint8_t(first);
        } else {
            slot.position -= 1;
            slot.status = slot.running;
        }
        slot.data1 = sq->file.u8(int64_t(slot.position) + 1);
        slot.data2 = sq->file.u8(int64_t(slot.position) + 2);
    }

    int prepareEvent(int i) {
        Slot& slot = s.slots[i];
        Channel& channel = sq->channels[slot.status & 0xf];
        const uint32_t program = channel.program;
        const uint32_t entry = hd->u16(programTable + 2 * int64_t(program) + 2);
        if (slot.status < 0xa0) {
            const bool bad = entry == 0xffff || hd->u16(programTable) < program;
            if (bad) {
                slot.position += 3;
                return 0;
            }
        }
        programHeader = programTable + entry;
        chan = &channel;
        return 1;
    }

    void readDelta(int i) {
        Slot& slot = s.slots[i];
        uint32_t delta = 0;
        uint32_t b;
        do {
            b = sq->file.u8(slot.position);
            slot.position += 1;
            delta = (delta << 7) | (b & 0x7f);
        } while (b & 0x80);
        if (slot.tempo != 0) slot.wait += delta << 12;
    }

    int allocateVoice() {
        for (int j = 0; j < kVoiceCount; ++j) {
            const Voice& v = s.voices[j];
            if (!v.active && v.key == 0) return j;
        }
        int best = kVoiceCount;
        uint32_t age = 0x18;
        for (int j = 0; j < kVoiceCount; ++j) {
            const Voice& v = s.voices[j];
            if (v.released && v.age < age) {
                age = v.age;
                best = j;
            }
        }
        if (best == kVoiceCount) return -1;
        for (Voice& v : s.voices)
            if (age < v.age) v.age = uint16_t(v.age - 1);
        return best;
    }

    bool toneMatches(uint32_t head, int64_t t, uint32_t key) const {
        if (head == 0xff) return true;
        const int64_t tone = programHeader + 8 + (t << 4);
        return key >= hd->u8(tone) && key <= hd->u8(tone + 1);
    }

    void noteOff(int i) {
        Slot& slot = s.slots[i];
        for (int j = 0; j < kVoiceCount; ++j) {
            Voice& v = s.voices[j];
            if (v.active && v.slot == uint32_t(i) && v.key == slot.data1 && v.bank == slot.bank && v.channel == (slot.status & 0xfu)) {
                v.released = true;
                slot.off |= uint32_t(1) << j;
            }
        }
        slot.position += 3;
    }

    void noteOn(int i) {
        Slot& slot = s.slots[i];
        if (slot.data2 == 0) {
            noteOff(i);
            return;
        }
        const int64_t tone0 = programHeader;
        const uint32_t head = hd->u8(tone0);
        int64_t first;
        int64_t last;
        bool single;
        if (head == 0xff) {
            last = int64_t(slot.data1) - hd->u8(tone0 + 6);
            first = last;
            single = false;
        } else if (head & 0x80) {
            last = int64_t(head) - 0x80;
            single = false;
            first = 0;
        } else {
            last = head;
            single = true;
            first = 0;
        }
        for (int64_t t = first; t < last + 1; ++t) {
            if (!toneMatches(head, t, slot.data1)) continue;
            const int voice = allocateVoice();
            if (voice == -1) break;
            Voice& v = s.voices[voice];
            const int64_t tone = programHeader + 8 + (t << 4);
            const uint32_t flags = hd->u8(tone + 0xf);
            v.released = !(flags & 1);
            v.active = true;
            v.key = slot.data1;
            v.channel = slot.status & 0xf;
            v.slot = uint16_t(i);
            v.age = ctx.age;
            v.bank = slot.bank;
            v.programVolume = hd->u8(programHeader + 1);
            v.velocity = hd->u8(int64_t(slot.data2) + velocityTable + 2);
            v.toneVolume = hd->u8(tone + 0xb);
            const int32_t pan = std::max(0, std::min(0x7f, s16(int64_t(chan->pan) + hd->u8(tone + 0xc) - 0x40)));
            v.panLeft = s.tables.pan[pan >> 2][0];
            v.panRight = s.tables.pan[pan >> 2][1];
            v.channelVolume = chan->volume;
            v.sequenceVolume = sq->volume;
            const uint32_t fine = hd->u8(tone + 3);
            const uint32_t finePitch = fine | ((fine & 0x80) ? 0xff00u : 0u);
            v.volumeMode = hd->u8(tone + 0xa);
            v.channelPan = chan->pan;
            v.tonePan = hd->u8(tone + 0xc);
            v.lfo = (flags & 0x20) && chan->lfoDepth != 0;
            const uint32_t bit = uint32_t(1) << voice;
            const int32_t pitch = sequencerPitch(s.tables, hd->u8(tone + 2), slot.data1, s16(finePitch), chan->bend, hd->u8(tone + 0xd));
            const int32_t left = voiceVolumeOf(v, 0);
            const int32_t right = voiceVolumeOf(v, 1);
            const uint32_t address = uint32_t(int64_t(hd->u16(tone + 4)) + s.banks[slot.bank].bd) << 3;
            voiceParam(voice, reg::Voll, left);
            voiceParam(voice, reg::Volr, right);
            voiceParam(voice, reg::Pitch, pitch);
            s.setAddr(kSeqCore, voice, address);
            voiceParam(voice, reg::Adsr1, hd->u16(tone + 6));
            voiceParam(voice, reg::Adsr2, hd->u16(tone + 8));
            if (flags & 0x80) {
                s.setSwitch(kSeqCore, reg::Vmixel0, s.getSwitch(kSeqCore, reg::Vmixel0) | bit);
                s.setSwitch(kSeqCore, reg::Vmixer0, s.getSwitch(kSeqCore, reg::Vmixer0) | bit);
            } else {
                s.setSwitch(kSeqCore, reg::Vmixel0, s.getSwitch(kSeqCore, reg::Vmixel0) ^ bit);
                s.setSwitch(kSeqCore, reg::Vmixer0, s.getSwitch(kSeqCore, reg::Vmixer0) ^ bit);
            }
            slot.on |= bit;
            ctx.age = uint16_t(ctx.age + (ctx.age < 0x18 ? 1 : 0));
            if (single) break;
        }
        slot.position += 3;
    }

    void endOfSequence(int i) {
        Slot& slot = s.slots[i];
        slot.position = 0x110;
        slot.playing = false;
        for (Voice& v : s.voices)
            if (v.slot == uint32_t(i)) v.lfo = false;
        slot.running = slot.status;
    }

    void tempo(int i) {
        Slot& slot = s.slots[i];
        slot.tempo = uint16_t((sq->file.u8(int64_t(slot.position) + 3) << 8) | sq->file.u8(int64_t(slot.position) + 2));
        const int32_t product = int32_t((uint32_t(slot.division) * uint32_t(slot.tempo)) << 12);
        const uint32_t hz = ctx.tickRate;
        if (hz == 0) throw std::runtime_error("tick rate 0");
        const int32_t divided = product / int32_t(hz);
        slot.step = uint32_t(div60(divided));
        slot.position += 4;
    }

    void programChange(int i) {
        Slot& slot = s.slots[i];
        chan->program = sq->file.u8(int64_t(slot.position) + 1);
        chan->bend = 0x40;
        slot.position += 2;
    }

    void controllerVolume(int i) {
        Slot& slot = s.slots[i];
        const uint32_t value = sq->file.u8(int64_t(slot.position) + 2);
        chan->volume = uint8_t(value);
        for (int j = 0; j < kVoiceCount; ++j) {
            Voice& v = s.voices[j];
            if (v.active && !v.released && v.slot == uint32_t(i) && v.bank == slot.bank && v.channel == (slot.status & 0xfu)) {
                v.channelVolume = uint16_t(value);
                voiceParam(j, reg::Voll, voiceVolumeOf(v, 0));
                voiceParam(j, reg::Volr, voiceVolumeOf(v, 1));
            }
        }
        slot.position += 3;
    }

    void controllerPan(int i) {
        Slot& slot = s.slots[i];
        const uint32_t value = sq->file.u8(int64_t(slot.position) + 2);
        chan->pan = uint8_t(value);
        for (int j = 0; j < kVoiceCount; ++j) {
            Voice& v = s.voices[j];
            if (v.channel == (slot.status & 0xfu) && v.bank == slot.bank && v.slot == uint32_t(i) && !v.released && v.active) {
                v.channelPan = uint16_t(value);
                const int32_t pan = std::max(0, std::min(0x7f, s16(int64_t(v.channelPan) + v.tonePan + 0xffc0)));
                v.panLeft = s.tables.pan[pan >> 2][0];
                v.panRight = s.tables.pan[pan >> 2][1];
                voiceParam(j, reg::Voll, voiceVolumeOf(v, 0));
                voiceParam(j, reg::Volr, voiceVolumeOf(v, 1));
            }
        }
        slot.position += 3;
    }

    void controllerLoopCount(int i) {
        Slot& slot = s.slots[i];
        slot.loopCount = slot.data2;
        slot.position += 3;
    }

    void controllerLoop(int i) {
        Slot& slot = s.slots[i];
        const uint32_t value = slot.data2;
        if (value == 0x14) {
            slot.loopStatus = slot.status;
            slot.loopStart = slot.position;
        } else if (value == 0x1e) {
            if (slot.loopCount == 0x7f) {
                slot.loopBack = true;
            } else if (slot.loops >= slot.loopCount) {
                slot.loops = 0;
                slot.loopStart = 0;
                slot.loopBack = false;
            } else {
                slot.loops = uint16_t(slot.loops + 1);
                slot.loopBack = true;
            }
        }
        slot.position += 3;
    }

    void controller(int i) {
        const uint32_t cc = s.slots[i].data1;
        if (cc == 7) return controllerVolume(i);
        if (cc == 10) return controllerPan(i);
        if (cc == 6) return controllerLoopCount(i);
        if (cc == 99) return controllerLoop(i);
        throw std::runtime_error("controller " + std::to_string(cc) + " is not modelled (SNDCLOKS does not use it)");
    }

    void releaseFinished() {
        for (int k = 0; k < kVoiceCount; ++k) {
            const uint32_t e = s.feed.tick(kSeqCore, uint32_t(k)) & 0xffffu;
            Voice& v = s.voices[k];
            if ((e & 0x7fff) < 3 && v.released) {
                const uint32_t age = v.age;
                for (Voice& w : s.voices)
                    if (age < w.age && w.age != 0xffff) w.age = uint16_t(w.age - 1);
                v = Voice{};
                v.bank = 0xffff;
                v.age = 0xffff;
                v.slot = 0xffff;
                ctx.age = uint16_t(ctx.age - (ctx.age != 0 ? 1 : 0));
            }
        }
    }

    void voiceUpdates() const {
        for (const Voice& v : s.voices)
            if (v.active && v.lfo && v.slot < 0x18) throw std::runtime_error("voice LFO update is not modelled (SNDCLOKS does not use it)");
    }
};

}

int32_t voiceVolumeOf(const Voice& v, int side) {
    const uint32_t gain = side == 0 ? v.panLeft : v.panRight;
    int32_t t = imul(v.sequenceVolume, v.channelVolume);
    t = imul(t, v.programVolume);
    t = imul(t, v.velocity);
    const int32_t scaled = t >> 14;
    const int32_t pan = imul(v.toneVolume, s16(gain));
    int32_t r = (imul(scaled, pan) >> 14) & 0xffff;
    if (v.volumeMode != 0) r = int32_t((uint32_t(s16(r) >> 7) | (uint32_t(v.volumeMode) << 8)) & 0xffff);
    return r;
}

void Driver::State::tick() { Sequencer(*this).run(); }

}
