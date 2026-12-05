#include <algorithm>

#include "Scene/Browser/DetailInput.hpp"
#include "Scene/Browser/Dialog.hpp"

namespace scene::browser {

namespace {

constexpr uint16_t kSoundMove = 6, kSoundEnter = 4, kSoundClose = 10, kSoundDone = 9, kSoundFail = 11;
constexpr int32_t kNoTarget = -1;
constexpr int32_t kBrowseWait = 60;
constexpr int32_t kSlideFull = 30;
constexpr int32_t kSlideFullPal = 25;
constexpr int32_t kDoneWait = 40;
constexpr int32_t kDoneWaitPal = 33;
constexpr int32_t kJobFrames = 2;
constexpr int32_t kHintNone = 1;

enum CopySub {
    CopyInit = 0, CopyRefused = 1, CopyPick = 2, CopyBrowse = 3, CopyNone = 4, CopySlide = 5, CopyProbe = 6, CopySpace = 7, CopyFailed = 8,
    CopyBack = 9, CopyAsk = 10, CopyOverwrite = 12, CopyRemoveOld = 14, CopyRemoveWait = 15, CopyStart = 25, CopyWait = 26,
    CopyRemoveSource = 27, CopyRemoveSourceWait = 28, CopyDoneWait = 30, CopyDone = 31
};

enum DeleteSub { DeleteInit = 0, DeleteRefused = 1, DeleteIdle = 2, DeleteAsk = 3, DeleteRun = 5, DeleteWait = 6, DeleteCount = 8, DeleteDone = 9 };

enum Answer { Pending = 0, Yes = 1, No = 2, Cancel = 3 };

}

// HDD OSD 0x23D910: each entry that is not a directory adds (size + 1023) >> 10 KB, then (N + 1) / 2 for the N entries listed.
int32_t saveSizeKb(const std::vector<SaveEntry>& listing) {
    int32_t total = 0;
    for (const SaveEntry& e : listing)
        if ((e.mode & kEntryDirectory) == 0) total += static_cast<int32_t>((e.size + 1023) >> 10);
    return total + (static_cast<int32_t>(listing.size()) + 1) / 2;
}

// HDD OSD 0x246728: the hint of a Move, where a Copy keeps its id.
int32_t moveHint(int32_t id) {
    switch (id) {
        case 23: return 371;
        case 31: return 374;
        case 32: return 378;
        case 34: return 372;
        case 35: return 379;
        case 37: return 440;
        case 38: return 375;
        case 39: return 442;
        case 40: return 441;
        case 42: return 380;
        case 357: return 376;
        case 362: return 381;
        case 407: return 408;
        case 465: return 467;
        case 466: return 468;
        default: return id;
    }
}

// HDD OSD 0x241F60: the ids 0, 1, 6 and 7 of a card save's table open their menu, sub-state 0; id 2 is left inert.
void DetailFlow::begin(int32_t option, GuideRamp& guide) {
    if (option != kOptionCopy && option != kOptionDelete && option != kOptionMove && option != kOptionRename) return;
    m_state = option;
    m_sub = 0;
    m_hint = -1;
    m_wait = 0;
    m_answer = 0;
    m_target = kNoTarget;
    m_job = 0;
    m_jobOk = true;
    m_overwrite = false;
    m_chime = false;
    guide.reset();
}

// HDD OSD 0x2454C8 and 0x245A98: the hint and the option state back to -1, the guide cleared.
void DetailFlow::idle(GuideRamp& guide) {
    m_hint = -1;
    m_state = kOptionIdle;
    m_sub = 0;
    m_target = kNoTarget;
    guide.reset();
}

void DetailFlow::setHint(int32_t id) {
    m_hint = m_state == kOptionCopy ? id : m_state == kOptionMove ? moveHint(id) : id;
}

void DetailFlow::startJob(bool ok) {
    m_job = kJobFrames;
    m_jobOk = ok;
}

bool DetailFlow::jobDone() {
    if (m_job > 0) {
        --m_job;
        return false;
    }
    return true;
}

// HDD OSD 0x2432D0's answers and 0x245B40 sub-states 10..12: Left answers Yes, Right No, Cross takes the answer, Circle cancels.
bool DetailFlow::confirm(const PadWords& pad, uint32_t moves, std::vector<SoundCommand>& sounds) {
    if (moves & browserpad::Left) {
        if (m_answer == 0) browserSend(sounds, kSoundMove);
        m_answer = 1;
        return false;
    }
    if (moves & browserpad::Right) {
        if (m_answer == 1) browserSend(sounds, kSoundMove);
        m_answer = 0;
        return false;
    }
    if (pad.pressed & browserpad::Cross) {
        browserSend(sounds, kSoundEnter);
        m_chosen = m_answer == 1 ? Yes : No;
        return true;
    }
    if (pad.pressed & browserpad::Circle) {
        browserSend(sounds, kSoundClose);
        m_chosen = Cancel;
        return true;
    }
    return false;
}

// HDD OSD 0x245B40 (Copy with 0, Move with 1): browse the target card, test it, ask, copy, and for Move remove the source.
DetailFlow::Step DetailFlow::copyMove(const PadWords& pad, bool pal, GuideRamp& guide, std::vector<SoundCommand>& sounds) {
    Step out;
    const bool move = m_state == kOptionMove;
    const OptionHost* host = m_host;
    const std::vector<int32_t> targets = host && host->targets ? host->targets(m_slot) : std::vector<int32_t>{};
    const auto circleBack = [&] {
        if (pad.pressed & browserpad::Circle) out.back = true;
    };
    switch (m_sub) {
        case CopyInit:
            if (m_page->enabled[move ? 6 : 0] == 0) {
                setHint(35);
                m_sub = CopyRefused;
            } else {
                m_sub = CopyPick;
            }
            break;
        case CopyRefused:
        case CopyFailed:
            guide.enable(kGuideBack);
            circleBack();
            break;
        case CopyPick:
            m_target = targets.empty() ? kNoTarget : targets.front();
            m_wait = 0;
            m_sub = m_target == kNoTarget ? CopyNone : CopyBrowse;
            break;
        case CopyBrowse: {
            const auto at = std::find(targets.begin(), targets.end(), m_target);
            if (at == targets.end()) {
                m_target = kNoTarget;
                m_wait = 0;
                m_sub = CopyNone;
                break;
            }
            setHint(34);
            guide.enable(kGuideBack);
            guide.enable(kGuideEnter);
            const auto index = static_cast<int32_t>(at - targets.begin());
            const auto count = static_cast<int32_t>(targets.size());
            const auto go = [&](int32_t by) {
                const int32_t next = targets[static_cast<size_t>((index + by + count) % count)];
                if (next == m_target) return;
                browserSend(sounds, kSoundMove);
                m_target = next;
                m_wait = 0;
                m_sub = CopySlide;
            };
            if (pad.held & browserpad::Left) {
                go(-1);
            } else if (pad.held & browserpad::Right) {
                go(1);
            } else if (pad.pressed & browserpad::Cross) {
                browserSend(sounds, kSoundEnter);
                m_probe = host && host->probe ? host->probe(m_target, m_record) : OptionProbe{};
                startJob(true);
                m_hint = -1;
                m_sub = CopyProbe;
            } else if (pad.pressed & browserpad::Circle) {
                browserSend(sounds, kSoundClose);
                out.back = true;
            }
            break;
        }
        case CopyNone:
            if (++m_wait >= kBrowseWait) {
                guide.disable(kGuideEnter);
                guide.enable(kGuideBack);
                if (targets.empty()) {
                    setHint(362);
                    circleBack();
                } else {
                    m_target = targets.front();
                    m_wait = 0;
                    m_sub = CopySlide;
                }
            }
            break;
        case CopySlide:
            if (++m_wait >= (pal ? kSlideFullPal : kSlideFull)) m_sub = CopyBrowse;
            break;
        case CopyProbe:
            if (!jobDone()) break;
            if (m_probe.full) {
                setHint(357);
                m_sub = CopyBack;
            } else {
                m_sub = CopySpace;
            }
            break;
        case CopySpace: {
            const int32_t size = m_page->size >= 0 ? m_page->size : (host && host->sizeKb ? host->sizeKb(m_slot, m_record) : 0);
            if (m_probe.freeKb + (m_probe.exists ? m_probe.existingKb : 0) < size) {
                setHint(32);
                m_sub = CopyBack;
            } else {
                m_answer = 1;
                m_overwrite = m_probe.exists;
                m_sub = CopyAsk;
            }
            break;
        }
        case CopyBack:
            guide.disable(kGuideEnter);
            guide.enable(kGuideBack);
            if (pad.pressed & browserpad::Circle) m_sub = CopyBrowse;
            break;
        case CopyAsk:
        case CopyOverwrite:
            guide.enable(kGuideBack);
            guide.enable(kGuideEnter);
            setHint(m_sub == CopyOverwrite ? 37 : kHintNone);
            if (!confirm(pad, pad.pressed, sounds)) break;
            if (m_chosen == Yes) {
                guide.reset();
                if (m_sub == CopyOverwrite) {
                    m_sub = CopyRemoveOld;
                } else if (m_overwrite) {
                    m_sub = CopyOverwrite;
                    m_answer = 0;
                } else {
                    m_sub = CopyStart;
                }
            } else {
                m_sub = CopyBrowse;
            }
            break;
        case CopyRemoveOld:
            setHint(465);
            m_wait = 1;
            startJob(host && host->remove ? host->remove(m_target, m_record) : false);
            m_sub = CopyRemoveWait;
            break;
        case CopyRemoveWait:
            if (!jobDone()) break;
            if (m_jobOk) {
                m_sub = CopyStart;
            } else {
                browserSend(sounds, kSoundFail);
                setHint(38);
                m_sub = CopyFailed;
            }
            break;
        case CopyStart:
            setHint(465);
            m_wait = 1;
            startJob(host && host->copy ? host->copy(m_slot, m_target, m_record) : false);
            if (m_jobOk) m_events.reloadTarget = m_target;
            m_sub = CopyWait;
            break;
        case CopyWait:
            if (!jobDone()) break;
            if (!m_jobOk) {
                browserSend(sounds, kSoundFail);
                setHint(38);
                m_sub = CopyFailed;
            } else if (move) {
                m_sub = CopyRemoveSource;
            } else {
                m_chime = true;
                m_sub = CopyDoneWait;
            }
            break;
        case CopyRemoveSource:
            startJob(host && host->remove ? host->remove(m_slot, m_record) : false);
            m_sub = CopyRemoveSourceWait;
            break;
        case CopyRemoveSourceWait:
            if (!jobDone()) break;
            if (m_jobOk) {
                m_chime = true;
                m_sub = CopyDoneWait;
            } else {
                browserSend(sounds, kSoundFail);
                setHint(38);
                m_sub = CopyFailed;
            }
            break;
        case CopyDoneWait:
            if (++m_wait == (pal ? kDoneWaitPal : kDoneWait)) {
                setHint(31);
                guide.enable(kGuideBack);
                m_sub = CopyDone;
            }
            break;
        case CopyDone:
            if (m_chime) {
                browserSend(sounds, kSoundDone);
                m_chime = false;
            }
            if (pad.pressed & browserpad::Circle) {
                if (move) {
                    m_sizeZero = true;
                    m_events.removed = true;
                }
                out.close = true;
            }
            break;
        default:
            break;
    }
    return out;
}

// HDD OSD 0x2455F0: ask, delete, wait the 40 frames (33 on PAL), hint 28, and on Circle the record leaves the grid.
DetailFlow::Step DetailFlow::remove(const PadWords& pad, bool pal, GuideRamp& guide, std::vector<SoundCommand>& sounds) {
    Step out;
    const OptionHost* host = m_host;
    switch (m_sub) {
        case DeleteInit:
            m_wait = 0;
            if (m_page->enabled[1] == 0) {
                setHint(36);
                m_sub = DeleteRefused;
            } else {
                guide.reset();
                m_sub = DeleteIdle;
            }
            break;
        case DeleteRefused:
            guide.enable(kGuideBack);
            if (pad.pressed & browserpad::Circle) out.back = true;
            break;
        case DeleteIdle:
            if (!jobDone()) break;
            m_answer = 0;
            m_sub = DeleteAsk;
            break;
        case DeleteAsk:
            guide.enable(kGuideBack);
            guide.enable(kGuideEnter);
            m_hint = kHintNone;
            if (!confirm(pad, pad.repeating, sounds)) break;
            if (m_chosen == Yes) {
                guide.reset();
                m_sub = DeleteRun;
            } else {
                out.back = true;
            }
            break;
        case DeleteRun:
            setHint(463);
            startJob(host && host->remove ? host->remove(m_slot, m_record) : false);
            m_sub = DeleteWait;
            break;
        case DeleteWait:
            if (!jobDone()) break;
            if (m_jobOk) {
                m_wait = 0;
                m_sub = DeleteCount;
            } else {
                browserSend(sounds, kSoundFail);
                setHint(43);
                m_sub = DeleteRefused;
            }
            break;
        case DeleteCount:
            if (++m_wait == (pal ? kDoneWaitPal : kDoneWait)) {
                browserSend(sounds, kSoundDone);
                guide.enable(kGuideBack);
                m_sub = DeleteDone;
            }
            break;
        case DeleteDone:
            setHint(28);
            if (pad.pressed & browserpad::Circle) {
                m_sizeZero = true;
                m_events.removed = true;
                out.close = true;
            }
            break;
        default:
            break;
    }
    return out;
}

// HDD OSD 0x245138: the rename of a card save is refused with hint 399 until Circle.
DetailFlow::Step DetailFlow::rename(const PadWords& pad, GuideRamp& guide) {
    Step out;
    if (m_sub == 0) {
        if (m_page->enabled[7] != 0) {
            out.back = true;
        } else {
            setHint(399);
            m_sub = 1;
        }
    } else {
        guide.enable(kGuideBack);
        if (pad.pressed & browserpad::Circle) out.back = true;
    }
    return out;
}

}
