#pragma once
#import "PHMemory.h"
#include "PHTargetGenerated.h"
#include <array>
#include <cstring>

// Native Clear hash, shared by music selection and stage navigation. Unknown
// or corrupt chains never mean "uncleared". This performs no native writes.
static inline bool PHReadClearRecord(uintptr_t save, uint16_t dungeon, uint16_t floor, bool &cleared) {
    cleared = false; uint16_t next = 0;
    if (!PHReadU16(save + PHMusicClearBucketsOffset + 2u * uint8_t(unsigned(dungeon) * floor), &next)) return false;
    std::array<bool,20480> seen{};
    for (unsigned n = 0; next != 0xffff; ++n) {
        if (next >= seen.size() || n >= seen.size() || seen[next]) return false;
        seen[next] = true;
        uint8_t bytes[12];
        if (!PHReadMemory(save + PHMusicClearRecordsOffset + 12u * next, bytes, sizeof(bytes))) return false;
        uint16_t ids[3]; std::memcpy(ids, bytes, sizeof(ids));
        if (ids[1] == dungeon && ids[2] == floor) { cleared = (bytes[8] & 2u) != 0; return true; }
        next = ids[0];
    }
    return true;
}
