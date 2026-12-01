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
static inline bool PHStageSamePresentationItem(const PHStagePresentation &a, const PHStagePresentation &b) {
    return a.known == b.known && a.returnPhase == b.returnPhase && a.dropCount == b.dropCount &&
        a.dropIndex == b.dropIndex && a.instance == b.instance && a.catalog == b.catalog && a.actor == b.actor;
}
static inline bool PHStagePresentationPhase(uint16_t phase) {
    return phase == 116 || phase == 117 || phase == 87;
}
static inline bool PHStageBoundResultPhase(uint16_t phase) {
    return phase == 81 || phase == 83 || PHStagePresentationPhase(phase);
}
static inline bool PHStageRankSkipPhase(uint16_t result) {
    // Only the ordinary rank sequence calls 0x1004640F0 here. Other users
    // of the same top-right rectangle (including sale) are separate actions.
    return result == 15 || result == 16 || result == 17 || result == 21 || result == 24;
}
static inline bool PHStageRewardHoldPage(const PHStageState &s) {
    // 0x10045D86C: reward count6, count entrance8, reward count9 and EXP10.
    // These consume held input without a button/item hit test. Rank Skip,
    // acquisition details, sale and Next have independent input leases.
    return s.valid && s.stable && s.scene == 0 && s.phase == 81 && !s.blocked &&
        (s.result == 6 || s.result == 8 || s.result == 9 || s.result == 10);
}
static inline bool PHStageMonsterHoldPage(const PHStageState &s) {
    const auto &p=s.presentation;
    return s.valid && s.stable && s.scene == 0 && s.phase == 117 && s.result == 1 && !s.blocked &&
        p.known && p.returnPhase == 87 && p.actor && p.revealHoldReady && !p.revealStarted;
}
static inline bool PHStageHoldAction(PHStageAction action) {
    return action == PHStageRewardHold || action == PHStageMonsterHold;
}
static inline bool PHStagePresentationAction(PHStageAction action) {
    return action == PHStageRankSkip || action == PHStageMonsterReveal || action == PHStageMonsterDismiss;
}
static inline bool PHStageSamePage(const PHStageState &a, const PHStageState &b) {
    return a.valid && b.valid && a.stable && b.stable && PHStageSameAccount(a.frame,b.frame) &&
        a.scene == b.scene && a.impl == b.impl && a.phase == b.phase && a.result == b.result &&
        a.menu == b.menu && a.window == b.window && a.handler == b.handler &&
        a.category == b.category && a.dungeon == b.dungeon && a.floor == b.floor &&
        a.plannedEntryMode == b.plannedEntryMode && a.entrySource == b.entrySource &&
        a.listFilter == b.listFilter && PHStageSameDeck(a,b) &&
        PHStageSamePresentationItem(a.presentation,b.presentation) &&
        (a.scene != 1 || (a.battleKnown && b.battleKnown && a.battlePhase == b.battlePhase &&
            a.battleResult == b.battleResult && a.clearTips == b.clearTips &&
            a.clearWindowSerial == b.clearWindowSerial && PHBattleSameIdentity(&a.battleIdentity,&b.battleIdentity)));
}
static inline bool PHStageClearTipsPage(const PHStageState &s) {
    return s.valid && s.stable && s.scene == 1 && s.battleKnown && s.battlePhase == 29 &&
        s.battleResult == 14 && s.clearTips && s.window && !s.blocked &&
        !s.battleIdentity.sourceMode && PHBattleIsSinglePlayer(s.battleIdentity.entryMode,s.battleIdentity.multiplayer);
}
static inline bool PHStageSaleAction(PHStageAction action) {
    return action == PHStageSaleOpen || action == PHStageSaleSelect || action == PHStageSaleConfirm;
}
static inline bool PHStageSameDrops(const PHStageSale &a, const PHStageSale &b, bool receipt = false) {
    if (!a.known || !b.known || a.count != b.count || a.count > PHStageMaxDrops ||
        a.keptEvolution != b.keptEvolution || a.keptStackable != b.keptStackable) return false;
    for (unsigned i=0;i<a.count;++i) {
        const auto &x=a.drops[i], &y=b.drops[i];
        if (x.instance != y.instance || x.catalog != y.catalog ||
            (receipt ? ((x.flags ^ y.flags) & ~1u) != 0 : x.flags != y.flags) ||
            (!receipt && x.locked != y.locked)) return false;
    }
    return receipt || a.eligible == b.eligible;
}
static inline uint32_t PHStageNextSaleBit(const PHStageSale &sale) {
    const uint32_t remaining=sale.eligible & ~sale.selected;
    return remaining & (~remaining + 1u);
}
static inline bool PHStageSameSale(const PHStageSale &a, const PHStageSale &b) {
    if (!a.known && !b.known) return true;
    return PHStageSameDrops(a,b) && a.selected == b.selected && a.sold == b.sold &&
        a.dialog == b.dialog && a.serial == b.serial && a.openReady == b.openReady;
}
static inline bool PHStageSameActionInputs(const PHStageState &a, const PHStageState &b) {
    if (!PHStageSamePage(a,b) || a.interactive != b.interactive || a.stamina != b.stamina ||
        a.maxStamina != b.maxStamina || a.entryStamina != b.entryStamina ||
        a.selectedHelperPlayer != b.selectedHelperPlayer || a.selectedHelper != b.selectedHelper || a.floorsKnown != b.floorsKnown ||
        a.floorCount != b.floorCount || a.floorCount > PHStageMaxFloors ||
        a.stageRouteKnown != b.stageRouteKnown || a.stageGroup != b.stageGroup || a.stageIndex != b.stageIndex ||
        a.dungeonsKnown != b.dungeonsKnown || a.dungeonCount != b.dungeonCount || a.dungeonCount > PHStageMaxDungeons ||
        a.resultDungeon != b.resultDungeon || a.resultFloor != b.resultFloor ||
        std::memcmp(a.resultEntryHash,b.resultEntryHash,sizeof(a.resultEntryHash)) ||
        a.presentation.rankSkipVisible != b.presentation.rankSkipVisible ||
        a.presentation.rankSkipDone != b.presentation.rankSkipDone ||
        a.presentation.revealReady != b.presentation.revealReady ||
        a.presentation.revealHoldReady != b.presentation.revealHoldReady ||
        a.presentation.revealStarted != b.presentation.revealStarted ||
        a.presentation.detailReady != b.presentation.detailReady ||
        a.presentation.detailPhase != b.presentation.detailPhase ||
        !PHStageSameSale(a.sale,b.sale)) return false;
    for (unsigned i=0;i<a.floorCount;++i) {
        const auto &x=a.floors[i], &y=b.floors[i];
        if (x.id != y.id || x.action != y.action || x.cleared != y.cleared || x.available != y.available ||
            x.playable != y.playable || x.stamina != y.stamina) return false;
    }
    for (unsigned i=0;i<a.dungeonCount;++i) {
        const auto &x=a.dungeons[i], &y=b.dungeons[i];
        if (x.id != y.id || x.action != y.action || x.unclearedFloors != y.unclearedFloors || x.eligible != y.eligible) return false;
    }
    return true;
}
static constexpr uint16_t PHStageSpecialCategory = 1;
static inline bool PHStageSoloCategory(uint16_t category) {
    return category == 0 || category == PHStageSpecialCategory || category == 2 || category == 12;
}
static inline bool PHStageEntryMode(uint16_t category, uint16_t mode) {
    return PHStageSoloCategory(category) && PHStageSoloCategory(mode) &&
        ((category == PHStageSpecialCategory) == (mode == PHStageSpecialCategory));
}
static inline bool PHStageParentKind(uint16_t category, uint8_t kind, uint16_t dungeon) {
    // 0x10028379C places ordinary kind0 IDs1..5 into category12 and
    // technical kind5 in category2 as well as category5.
    return (category == 0 && kind == 0) || (category == PHStageSpecialCategory && (kind == 1 || kind == 3)) ||
        (category == 2 && (kind == 2 || kind == 5)) ||
        (category == 12 && (kind == 12 || (kind == 0 && dungeon < 6)));
}
static inline bool PHStageDungeonMenu(const PHStageState &s) {
    return (s.category == 0 && (s.menu == 23 || s.menu == 289)) ||
        (s.category == PHStageSpecialCategory && s.menu == 29) ||
        (s.category == 2 && s.menu == 81) || (s.category == 12 && s.menu == 289);
}
static inline bool PHStageDungeonPage(const PHStageState &s) {
    return s.valid && s.stable && s.scene == 0 && s.phase == 18 && s.interactive &&
        !s.blocked && s.dungeonsKnown && PHStageDungeonMenu(s);
}
static inline int PHStageNextDungeon(const PHStageState &s) {
    if (!s.dungeonsKnown || s.dungeonCount > PHStageMaxDungeons) return -1;
    for (unsigned i = 0; i < s.dungeonCount; ++i)
        if (s.dungeons[i].eligible && s.dungeons[i].unclearedFloors) return s.dungeons[i].id;
    return 0;
}
static inline bool PHStageRepeatDungeonAvailable(const PHStageState &s, uint16_t dungeon) {
    if (s.category != PHStageSpecialCategory || !PHStageDungeonPage(s) || !dungeon || s.dungeonCount > PHStageMaxDungeons) return false;
    for (unsigned i=0;i<s.dungeonCount;++i) if (s.dungeons[i].id == dungeon)
        return s.dungeons[i].eligible && s.dungeons[i].action;
    return false;
}
static inline bool PHStageFloorPage(const PHStageState &s) {
    return s.valid && s.stable && s.scene == 0 && s.phase == 18 && s.menu == 30 &&
        s.interactive && !s.blocked && s.floorsKnown && PHStageSoloCategory(s.category);
}
static inline bool PHStageReturnPage(const PHStageState &s) {
    // Native 0x100466B18 returns to the parent list when all floors clear.
    return PHStageFloorPage(s) || (s.valid && s.stable && s.scene == 0 && s.phase == 18 &&
        s.floorsKnown && !s.blocked && PHStageDungeonMenu(s));
}
// Returns canonical first eligible floor, 0 for all clear, -1 for locked or
// unsupported remaining floors. A starting ID bounds the canonical suffix;
// Available[] is the game's filtered list, not the order used for progression.
static inline int PHStageNextFloor(const PHStageState &s, uint16_t startFloor = 0) {
    if (!s.floorsKnown || !s.floorCount || s.floorCount > PHStageMaxFloors) return -1;
    unsigned first = 0;
    if (startFloor) {
        while (first < s.floorCount && s.floors[first].id != startFloor) ++first;
        if (first == s.floorCount) return -1;
    }
    bool remaining = false;
    for (unsigned i = first; i < s.floorCount; ++i) if (!s.floors[i].cleared) {
        remaining = true;
        if (s.floors[i].available && s.floors[i].playable) return s.floors[i].id;
    }
    return remaining ? -1 : 0;
}
static inline bool PHStageChosenFloorAvailable(const PHStageState &s, uint16_t floor, bool repeat = false) {
    if (s.category != PHStageSpecialCategory || !PHStageFloorPage(s) || !floor || s.floorCount > PHStageMaxFloors) return false;
    for (unsigned i=0;i<s.floorCount;++i) if (s.floors[i].id == floor) {
        const auto &f=s.floors[i];
        return (repeat || !f.cleared) && f.available && f.playable && f.action && f.stamina >= 0 &&
            f.stamina <= s.stamina && f.stamina <= s.maxStamina;
    }
    return false;
}
static inline bool PHStageSameFloorOrder(const PHStageState &a, const PHStageState &b) {
    if (!a.floorsKnown || !b.floorsKnown || a.dungeon != b.dungeon || a.category != b.category ||
        a.floorCount != b.floorCount || !a.floorCount || a.floorCount > PHStageMaxFloors) return false;
    for (unsigned i=0;i<a.floorCount;++i) if (a.floors[i].id != b.floors[i].id) return false;
    return true;
}
static inline unsigned PHStageFloorOrdinal(const PHStageState &s, uint16_t floor) {
    if (!s.floorsKnown || s.floorCount > PHStageMaxFloors) return 0;
    for (unsigned i=0;i<s.floorCount;++i) if (s.floors[i].id == floor) return i+1;
    return 0;
}
static inline bool PHStageResultTap(uint16_t subphase) {
    // Result page branches inspected in native 0x10045D86C. Reward counting
    // has a separate bounded hold; sale has its explicitly enabled transaction.
    switch (subphase) {
        case 16: case 20: case 21: case 24: case 33: case 40: case 85: case 88: return true;
        default: return false;
    }
}
