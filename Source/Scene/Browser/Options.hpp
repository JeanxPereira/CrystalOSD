#pragma once
#include <cstdint>
#include <functional>
#include <vector>

#include "Scene/Browser/Saves.hpp"

namespace scene::browser {

constexpr int32_t kOptionCopy = 0, kOptionDelete = 1, kOptionMove = 6, kOptionRename = 7;
constexpr int32_t kEntryDirectory = 0x20;

struct OptionProbe {
    int32_t freeKb = 0;
    bool exists = false;
    int32_t existingKb = 0;
    bool full = false;
};

struct OptionHost {
    std::function<int32_t(int32_t slot, const SaveRecord& record)> sizeKb;
    std::function<std::vector<int32_t>(int32_t slot)> targets;
    std::function<OptionProbe(int32_t target, const SaveRecord& record)> probe;
    std::function<bool(int32_t slot, int32_t target, const SaveRecord& record)> copy;
    std::function<bool(int32_t slot, const SaveRecord& record)> remove;
};

struct OptionEvents {
    int32_t size = -1;
    bool removed = false;
    int32_t reloadTarget = -1;
};

int32_t saveSizeKb(const std::vector<SaveEntry>& listing);
int32_t moveHint(int32_t id);

}
