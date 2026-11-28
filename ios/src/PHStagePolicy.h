#pragma once
#include "PHStageSession.h"
#include <cstring>

static inline bool PHStageSameAccount(const PHBattleFrame &a, const PHBattleFrame &b) {
    return a.header == b.header && a.player == b.player && a.epoch == b.epoch;
}
static inline bool PHStageSameDeck(const PHStageState &a, const PHStageState &b) {
    return a.deck == b.deck && a.helper == b.helper &&
        !std::memcmp(a.deckBytes,b.deckBytes,sizeof(a.deckBytes));
}
static inline bool PHStageSamePage(const PHStageState &a, const PHStageState &b) {
    return a.valid && b.valid && a.stable && b.stable && PHStageSameAccount(a.frame,b.frame) &&
        a.scene == b.scene && a.impl == b.impl && a.phase == b.phase && a.result == b.result &&
        a.menu == b.menu && a.window == b.window && a.handler == b.handler &&
        a.category == b.category && a.dungeon == b.dungeon && a.floor == b.floor && PHStageSameDeck(a,b);
}
static inline bool PHStageSameActionInputs(const PHStageState &a, const PHStageState &b) {
    if (!PHStageSamePage(a,b) || a.interactive != b.interactive || a.stamina != b.stamina ||
        a.maxStamina != b.maxStamina || a.entryStamina != b.entryStamina ||
        a.selectedHelperPlayer != b.selectedHelperPlayer || a.selectedHelper != b.selectedHelper || a.floorsKnown != b.floorsKnown ||
        a.floorCount != b.floorCount || a.floorCount > PHStageMaxFloors ||
        a.resultDungeon != b.resultDungeon || a.resultFloor != b.resultFloor ||
        std::memcmp(a.resultEntryHash,b.resultEntryHash,sizeof(a.resultEntryHash))) return false;
    for (unsigned i=0;i<a.floorCount;++i) {
        const auto &x=a.floors[i], &y=b.floors[i];
        if (x.id != y.id || x.action != y.action || x.cleared != y.cleared || x.available != y.available ||
            x.playable != y.playable || x.stamina != y.stamina) return false;
    }
    return true;
}
// Explicitly reviewed normal/technical floor-list routes. Other native menu
// categories (including events with special entry rules) fail closed.
static inline bool PHStageSoloCategory(uint16_t category) { return category == 0 || category == 2; }
static inline bool PHStageFloorPage(const PHStageState &s) {
    return s.valid && s.stable && s.scene == 0 && s.phase == 18 && s.menu == 30 &&
        s.interactive && !s.blocked && s.floorsKnown && PHStageSoloCategory(s.category);
}
static inline bool PHStageReturnPage(const PHStageState &s) {
    // Native 0x100466B18 returns to the parent list when all floors clear.
    return PHStageFloorPage(s) || (s.valid && s.stable && s.scene == 0 && s.phase == 18 &&
        s.floorsKnown && !s.blocked && ((s.category == 0 && s.menu == 23) || (s.category == 2 && s.menu == 81)));
}
// Returns canonical first eligible floor, 0 for all clear, -1 for locked or
// unsupported remaining floors. Available[] is the game's filtered list.
static inline int PHStageNextFloor(const PHStageState &s) {
    if (!s.floorsKnown || !s.floorCount || s.floorCount > PHStageMaxFloors) return -1;
    bool remaining = false;
    for (unsigned i = 0; i < s.floorCount; ++i) if (!s.floors[i].cleared) {
        remaining = true;
        if (s.floors[i].available && s.floors[i].playable) return s.floors[i].id;
    }
    return remaining ? -1 : 0;
}
static inline bool PHStageResultTap(uint16_t subphase) {
    // Result page branches inspected in native 0x10045D86C. Other animation
    // states are waited out; sell/rematch/modal choices never get a tap.
    switch (subphase) {
        case 16: case 20: case 21: case 24: case 33: case 40: case 85: case 88: return true;
        default: return false;
    }
}
