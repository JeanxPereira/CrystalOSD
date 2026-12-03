#include "Scene/Browser/IconSlots.hpp"

namespace scene::browser {

// HDD OSD 0x0025AFE8: the in-use word of the 44 entries of 0x002DA620 is cleared; path and stamp stay.
void IconSlots::clear() {
    for (Entry& entry : m_entries) entry.inUse = false;
}

// HDD OSD 0x0025A810: an entry whose string equals the path is a hit; otherwise the entry with in-use 0 and the
// smallest stamp, the running minimum starting at 2^64 - 1 and the first winning a tie; slot 0 when none is free.
IconSlots::Allocation IconSlots::allocate(const std::string& path) const {
    for (int32_t i = 0; i < kIconSlots; ++i)
        if (m_entries[i].path == path) return {i, true};
    int32_t best = 0;
    uint64_t minimum = ~uint64_t{0};
    for (int32_t i = 0; i < kIconSlots; ++i) {
        if (m_entries[i].inUse) continue;
        if (m_entries[i].stamp < minimum) {
            minimum = m_entries[i].stamp;
            best = i;
        }
    }
    return {best, false};
}

// HDD OSD 0x0025AB58: the in-use word := a1; when a1 is nonzero the stamp := the frame counter + 1.
void IconSlots::touch(int32_t slot, bool inUse, int64_t counter) {
    m_entries[slot].inUse = inUse;
    if (inUse) m_entries[slot].stamp = static_cast<uint64_t>(counter + 1);
}

// HDD OSD 0x00256788: the slot's flag and shape word cleared when the flag is 1.
void IconSlots::release(int32_t slot) {
    if (m_slots[slot].loaded) {
        m_slots[slot].loaded = false;
        m_slots[slot].data.shapes = 0;
    }
}

// HDD OSD 0x0025B050: the entry's 1024 bytes zeroed.
void IconSlots::clearEntry(int32_t slot) { m_entries[slot] = Entry{}; }

// HDD OSD 0x0023E368: the string is "mc%d:%s"; a hit starts no read; a miss copies the path into the entry, frees the slot,
// and the read of 0x130000 bytes or more (a count above 0x12FFFF, 0x0023C960) or a rejected file gives -4 and clears the entry;
// the failed request then loads OSDPIC11 (0x0023F970). A valid file sets the flag (0x00256770), the header float at
// weights[16] (0x0023B130) and 0x0025AB58(slot, 1).
IconLoadResult IconSlots::load(int32_t card, const std::string& path, uint32_t fileSize, int64_t counter, const std::function<std::optional<IconSlotData>()>& parse) {
    const std::string full = "mc" + std::to_string(card) + ":" + path;
    const Allocation found = allocate(full);
    IconLoadResult out;
    out.slot = found.slot;
    if (found.hit) {
        touch(found.slot, true, counter);
        out.result = IconLoad::Hit;
        return out;
    }
    m_entries[found.slot].path = full;
    release(found.slot);
    std::optional<IconSlotData> parsed;
    if (fileSize < kIconReadLimit) parsed = parse();
    if (!parsed) {
        clearEntry(found.slot);
        out.result = IconLoad::Failed;
        out.pictureSlot = loadPicture(11, counter);
        return out;
    }
    Slot& target = m_slots[found.slot];
    target.data = *parsed;
    target.loaded = true;
    target.weights[kIconHeaderWeight] = parsed->headerFloat;
    touch(found.slot, true, counter);
    out.result = IconLoad::Loaded;
    return out;
}

// HDD OSD 0x0023F970: "OSDPIC%d" through the same table and allocator.
int32_t IconSlots::loadPicture(int32_t index, int64_t counter) {
    const std::string name = "OSDPIC" + std::to_string(index);
    const Allocation found = allocate(name);
    if (found.hit) {
        touch(found.slot, true, counter);
        return found.slot;
    }
    m_entries[found.slot].path = name;
    release(found.slot);
    touch(found.slot, true, counter);
    return found.slot;
}

// HDD OSD 0x23C880: every card file is read to 0x017C0000, asked for 0x130000 bytes, into one buffer that keeps what earlier reads
// left past a file's end; its contents before the first read are taken as zero.
std::span<const uint8_t> IconSlots::receive(std::span<const uint8_t> file) {
    if (m_read.empty()) m_read.assign(kIconReadLimit, 0);
    std::copy_n(file.begin(), std::min<size_t>(file.size(), m_read.size()), m_read.begin());
    return m_read;
}

// A slot filled outside the file path (the console's own icon files): the entry holds the name, the slot is loaded and in use.
void IconSlots::install(int32_t slot, const std::string& path, IconSlotData data, int64_t counter) {
    m_entries[slot].path = path;
    Slot& target = m_slots[slot];
    target.data = std::move(data);
    target.loaded = true;
    target.weights[kIconHeaderWeight] = target.data.headerFloat;
    touch(slot, true, counter);
}

}
