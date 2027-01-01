#import "PHOrbSession.h"
#import "PHOrbSkillWindow.h"
#import "PHInput.h"
#import "PHTarget.h"
#import <CoreFoundation/CoreFoundation.h>
#include <mach/mach_time.h>
#include "PHTargetGenerated.h"
#include "PHOrbGenerated.h"
#include "PHBattleMemberReader.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <memory>
#include <type_traits>
#include <CommonCrypto/CommonDigest.h>
#include "PHEnemyActions.h"
#include "PHEnemySelector.h"
#include "PHEnemyDispatch.h"
#include "PHEnemyDamage.h"
#include "PHEnemyThreat.h"
#include "PHOrbFishingTiming.h"
#include "PHOrbSessionState.h"
#include "PHOrbFourRecovery.h"

namespace {
static_assert(PHOrbSkillDungeonRulesOffset == PHBattleDungeonPointerOffset, "shared dungeon rule pointer");
constexpr size_t PoolStride = 172, PoolCount = 256;
using Manager = std::array<uint8_t, PHOrbInputBytes>;
struct NativeSkillReadiness { int32_t baseSkill, assistSkill, baseCooldown, totalCooldown; };
template<typename T> T Load(const uint8_t *p) { T value; std::memcpy(&value, p, sizeof(value)); return value; }
template<typename T> void Store(uint8_t *p, T value) { std::memcpy(p, &value, sizeof(value)); }

bool Decode(uintptr_t address, uint32_t key1, uint32_t key2, uint32_t salt, uint32_t &value) {
    uint32_t raw[4];
    return PHReadMemory(address, raw, sizeof(raw)) && PHBattleDecodeProtected(raw, key1, key2, salt, &value);
}

bool CheckCode(uintptr_t header, NSString **reason) {
    if (!PHValidateGuest(reinterpret_cast<const mach_header_64 *>(header), reason)) return false;
    for (const auto &guard : PHOrbTextGuards) {
        uint8_t bytes[64];
        if (!PHAddressIsGuestCode(header + guard.rva, reinterpret_cast<const mach_header_64 *>(header)) ||
            !PHReadMemory(header + guard.rva, bytes, sizeof(bytes)) || std::memcmp(bytes, guard.bytes, sizeof(bytes))) {
            if (reason) *reason = @"本版讀盤／輸入程式校驗不符";
            return false;
        }
    }
    return true;
}

#include "PHOrbLeaders.inc"
#include "PHOrbMasterNative.inc"

bool ReadSpinner(PHOrbSnapshot &state, uintptr_t impl, uint32_t key1, uint32_t key2) {
    auto &count = state.spinnerRawCount, &period = state.spinnerRawPeriod, &colors = state.spinnerRawColors;
    state.spinnerReadStatus = PHOrbSpinnerBadCount;
    if (!Decode(impl + PHOrbSpinnerCountOffset, key1, key2, 0x6a875a8bu, count) || count > PHOrbMaxCells) return false;
    state.spinnerReadStatus = PHOrbSpinnerBadPeriod;
    if (!Decode(impl + PHOrbSpinnerPeriodOffset, key1, key2, 0x6a875a8bu, period) || !period || period > 30000) return false;
    state.spinnerReadStatus = PHOrbSpinnerBadColors;
    if (!Decode(impl + PHOrbSpinnerColorsOffset, key1, key2, 0x6a875a8bu, colors) || colors >= (1u << PHOrbTypes)) return false;
    uint64_t mask = 0;
    state.spinnerReadStatus = PHOrbSpinnerBadRows;
    for (unsigned row = 0; row < 6; ++row) {
        uint32_t columns = 0;
        if (!Decode(impl + PHOrbSpinnerRowsOffset + 16 * row, key1, key2, 0x6a875a8bu, columns) ||
            columns > 127) return false;
        state.spinnerRawRows[row] = uint8_t(columns);
        state.spinnerStoredCells += uint8_t(__builtin_popcount(columns));
        // 23.6.1: 0x1005AB5F4 clips updates to current width/height after resizing.
        // The setter's count and six native row masks retain offscreen cells.
        if (row >= state.board.height) continue;
        for (unsigned column = 0; column < state.board.width; ++column) if (columns & (1u << column)) {
            mask |= UINT64_C(1) << ((state.board.height - 1 - row) * state.board.width + column);
        }
    }
    state.spinnerReadStatus = PHOrbSpinnerCountMismatch;
    if (state.spinnerStoredCells != count) return false;
    state.board.spinnerMask = mask;
    state.board.spinnerColors = mask ? uint16_t(colors ? colors : 63) : 0;
    state.spinnerPeriodFrames = uint16_t(period);
    // The countdown record follows the period record (0x1005AB5F4 copies the
    // 16-byte period record into it on every step); same encoding and salt.
    uint32_t countdown = 0;
    state.spinnerCountdownKnown = Decode(impl + PHOrbSpinnerPeriodOffset + 16, key1, key2, 0x6a875a8bu, countdown) &&
        countdown <= period;
    state.spinnerCountdown = state.spinnerCountdownKnown ? uint16_t(countdown) : 0;
    state.spinnerReadStatus = PHOrbSpinnerSupported(&state.board) ? PHOrbSpinnerReady : PHOrbSpinnerBadPhase;
    return state.spinnerReadStatus == PHOrbSpinnerReady;
}

bool ReadBoardEffects(PHOrbSnapshot &state, uintptr_t impl, uint32_t key1, uint32_t key2, uint32_t fixedX) {
    auto &board = state.board;
    const unsigned width = board.width, height = board.height;
    if (fixedX > 255) return false;
    if (int8_t(fixedX) >= 0) {
        uint32_t fixedY = 0;
        if (!Decode(impl + PHOrbFixedStartYOffset, key1, key2, 0x6a875a8bu, fixedY) || fixedX >= width || fixedY >= height) return false;
        board.fixedStart = uint8_t((height - 1 - fixedY) * width + fixedX + 1);
    } else if (fixedX != 255) return false;
    board.minErase = state.minErase;
    uint16_t connectedA = 0, connectedB = 0;
    if (!PHReadU16(impl + PHOrbMinMatchOffset, &connectedA) || !PHReadU16(impl + PHOrbMinMatchExtraOffset, &connectedB) ||
        connectedA > width * height || connectedB > width * height) return false;
    board.minMatch = uint8_t(std::max(connectedA, connectedB));
    // All durations use signed ten-bit turns. Preserve a nonzero invalid
    // encoding as an explicit blocker; never silently treat it as inactive.
    auto duration = [&](uintptr_t offset, uint16_t &turns, uint32_t obstacle) {
        uint16_t raw = 0;
        if (!PHReadU16(impl + offset, &raw)) return false;
        turns = raw & 0x3ffu;
        if (turns) state.obstacles |= obstacle;
        return turns <= 511;
    };
    if (!duration(PHOrbUnmatchableDurationOffset, state.unmatchableTurns, PHOrbObstacleUnmatchable)) return false;
    if (state.unmatchableTurns) {
        uint32_t colors = 0;
        if (!Decode(impl + PHOrbUnmatchableColorsOffset, key1, key2, 0x6a875a8bu, colors) || !colors || colors >= (1u << PHOrbTypes)) return false;
        board.unmatchableColors = uint16_t(colors);
    }
    state.unmatchableKnown = true;
    if (!duration(PHOrbTapeRowDurationOffset, state.tapeRowTurns, PHOrbObstacleTape) ||
        !duration(PHOrbTapeColumnDurationOffset, state.tapeColumnTurns, PHOrbObstacleTape) ||
        !duration(PHOrbCloudDurationOffset, state.cloudTurns, PHOrbObstacleCloud) ||
        !duration(PHOrbSpinnerDurationOffset, state.spinnerTurns, PHOrbObstacleSpinner)) return false;
    uint32_t rows = 0, columns = 0;
    if (state.tapeRowTurns && (!Decode(impl + PHOrbTapeRowsOffset, key1, key2, 0x6a875a8bu, rows) || !rows || (rows >> height))) return false;
    if (state.tapeColumnTurns && (!Decode(impl + PHOrbTapeColumnsOffset, key1, key2, 0x6a875a8bu, columns) || !columns || (columns >> width))) return false;
    // Tape row bits are top-first (sub_100608DB8), unlike spinner/native Y.
    for (unsigned row = 0; row < height; ++row) for (unsigned column = 0; column < width; ++column)
        if ((rows & (1u << row)) || (columns & (1u << column))) board.tapeMask |= UINT64_C(1) << (row * width + column);
    if (state.cloudTurns) {
        uint32_t x = 0, y = 0, w = 0, h = 0;
        if (!Decode(impl + PHOrbCloudXOffset, key1, key2, 0x6a875a8bu, x) || x >= width ||
            !Decode(impl + PHOrbCloudYOffset, key1, key2, 0x6a875a8bu, y) || y >= height ||
            !Decode(impl + PHOrbCloudWidthOffset, key1, key2, 0x6a875a8bu, w) || !w || w > 7 ||
            !Decode(impl + PHOrbCloudHeightOffset, key1, key2, 0x6a875a8bu, h) || !h || h > 6) return false;
        // Native clouds clip at the current board bounds after a resize.
        for (unsigned nativeY = y; nativeY < std::min(y + h, height); ++nativeY)
            for (unsigned column = x; column < std::min(x + w, width); ++column)
                board.cloudMask |= UINT64_C(1) << ((height - 1 - nativeY) * width + column);
    }
    return !state.spinnerTurns || ReadSpinner(state, impl, key1, key2);
}

#include "PHOrbMultiplayer.inc"

void ReadNoSkyfall(PHOrbSnapshot &state);

// JP 23.7.0 sets the flag on pickup (0x10061A378). The first accepted
// swap (0x100613ABC) applies the signed modifier and clears it. This clock
// also runs on teams without awakening 141.
bool ReadFirstSwapClock(PHOrbSnapshot &state) {
    static_assert(PHOrbFirstSwapModifierOffset + sizeof(int16_t) == PHOrbRemainingOffset);
    int16_t clock[2]{};
    uint8_t pending = 0;
    const uintptr_t impl = state.identity.impl;
    if (!PHReadMemory(impl + PHOrbFirstSwapModifierOffset, clock, sizeof(clock)) ||
        uint16_t(clock[1]) != state.remainingFrames ||
        (state.dragged && (!PHReadU8(impl + PHOrbFirstSwapPendingOffset, &pending) || pending > 1))) return false;
    state.firstSwapModifierTenths = clock[0];
    state.firstSwapPending = !state.dragged || pending == 1;
    return true;
}

// The session names the donor. Only staging its actual exit binds a hold
// while the displaced token (motion 3) settles and waits for a native tick.
struct HazardReturn {
    PHBattleIdentity identity;
    uintptr_t inputManager, donor, held;
    uint64_t spinnerMask;
    uint32_t wave, moves;
    uint16_t colors, period;
    uint8_t spinner, exit, type, heldType, fps, width, height;
    bool acknowledged;
};

bool HazardReturnWindow(const PHOrbSnapshot &state) {
    const auto &board = state.board;
    return state.ordinary && !state.identity.sourceMode && state.multiplayer.kind == PHOrbMultiplayerNone &&
        PHBattleIsSinglePlayer(state.identity.entryMode,state.identity.multiplayer) &&
        state.dragged && !state.firstSwapPending && PHInputIsQuiet(&state.input) &&
        state.orbMotionKnown && state.spinnerCountdownKnown && state.spinnerPeriodFrames >= 10 &&
        state.spinnerCountdown <= state.spinnerPeriodFrames && PHOrbAvailableMoveFrames(&state) &&
        PHOrbDimensionsSupported(board.width,board.height) &&
        std::none_of(board.flags,board.flags + board.width * board.height,
            [](uint32_t flags) { return flags & (PHOrbFlagLocked | PHOrbFlagThorn); });
}

bool PendingHazardReturn(const PHOrbSnapshot &state, const HazardReturn &pending) {
    const auto &board = state.board;
    if (!HazardReturnWindow(state) ||
        !PHBattleSameIdentity(&state.identity,&pending.identity) || state.inputManager != pending.inputManager ||
        state.wave != pending.wave || state.dragged != pending.held ||
        state.fps != pending.fps || state.spinnerPeriodFrames != pending.period ||
        board.width != pending.width || board.height != pending.height ||
        board.spinnerMask != pending.spinnerMask || board.spinnerColors != pending.colors) return false;
    const unsigned size = board.width * board.height;
    if (pending.spinner >= size || pending.exit >= size || pending.donor == pending.held) return false;
    // An unchanged pre-exit read can be retried under a fresh grant. Once
    // the move count advances, the same two tokens must have exchanged.
    if (!pending.acknowledged && state.moves == pending.moves - 1)
        return state.spinnerReadStatus == PHOrbSpinnerReady && PHOrbBoardValid(&board) &&
            board.tokens[pending.spinner] == pending.held && board.types[pending.spinner] == pending.heldType &&
            board.tokens[pending.exit] == pending.donor && board.types[pending.exit] == pending.type &&
            PHOrbCanReturnHazard(&board,pending.exit);
    if (state.moves != pending.moves || board.tokens[pending.exit] != pending.held ||
        board.types[pending.exit] != pending.heldType || board.tokens[pending.spinner] != pending.donor) return false;
    const auto motion = state.orbMotion[pending.spinner];
    if (state.spinnerReadStatus == PHOrbSpinnerReady) {
        // First observe the raw return, then require this same token to take
        // its first enabled color. Session also checks the countdown wrap.
        if (!pending.acknowledged || motion) return false;
        PHOrbBoard projected = board;
        projected.types[pending.spinner] = pending.type;
        return PHOrbProjectHazardReturn(&projected,pending.spinner,&projected) &&
            board.types[pending.spinner] == projected.types[pending.spinner];
    }
    if (state.spinnerReadStatus != PHOrbSpinnerBadPhase || board.types[pending.spinner] != pending.type ||
        (motion != 3 && motion != 0)) return false;
    PHOrbBoard projected{};
    return PHOrbProjectHazardReturn(&board,pending.spinner,&projected);
}

bool Read(PHOrbSnapshot &state, PHBattleFrame frame, NSString **reason,
    PHOrbMultiplayerKind observedKind, bool multiplayerDisabled,
    const PHBattleIdentity *observedEntry, bool &entryConfirmed, const HazardReturn *hazard = nullptr) {
    state = {};
    entryConfirmed = false;
    if (!NSThread.isMainThread || !frame.ready || !frame.header || !frame.player || frame.header > UINTPTR_MAX - 0x3000000u) {
        if (reason) *reason = @"等待已校驗的遊戲與登入";
        return false;
    }
    const uintptr_t header = frame.header, save = header + PHSaveRVA, game = header + PHGameMainRVA;
    uint8_t scene[2]; uint32_t player = 0;
    if (reason) *reason = @"登入或場景資料未通過讀取校驗";
    if (!PHReadMemory(save, scene, sizeof(scene)) || !PHReadU32(save + PHPlayerIDOffset, &player) || player != frame.player) return false;
    if (scene[0] != 1) { if (reason) *reason = @"進入關卡後，在自己的操作窗口讀盤"; return true; }
    if (scene[1] != 1) { if (reason) *reason = @"場景切換中"; return false; }
    uint16_t mode = 0, source = 0, ids[2]{};
    uint32_t multi = 0;
    if (reason) *reason = @"遊戲模式資料未通過讀取校驗";
    if (!PHReadU16(header + PHBattleModeRVA, &mode) || !PHReadU32(header + PHBattleMultiplayerRVA, &multi) ||
        !PHReadU16(save + PHBattleSourceModeOffset, &source)) return false;
    state.present = true;
    state.identity = {header, game, 0, frame.player, frame.epoch, 0, 0, {}, int16_t(mode), source, multi};
    state.multiplayer.kind = PHOrbMultiplayerMode(int16_t(mode), multi);
    uintptr_t object = 0, impl = 0, active = 0;
    if (!PHReadPointer(header + PHSceneTableRVA + 24, &object) || object != game) {
        if (reason) *reason = @"場景表的戰鬥物件未通過讀取校驗"; return false;
    }
    if (!PHReadPointer(game + 0x70, &impl) || !impl || (impl & 7u) || impl > UINTPTR_MAX - 0xc4000) {
        if (reason) *reason = @"戰鬥實作指標未通過讀取校驗"; return false;
    }
    if (!PHReadPointer(header + PHBattleImplRVA, &active) || active != impl) {
        if (reason) *reason = @"目前戰鬥實作與場景物件不一致"; return false;
    }
    // Keep the reviewed battle core protected, but do not require unused
    // allocation tail pages up to +0xC0000. Modal pointers lie outside that
    // core and receive their own exact-range protection check.
    if (!PHMemoryHasProtection(impl + 0x92000, 0x2c000, VM_PROT_READ | VM_PROT_WRITE, VM_PROT_EXECUTE)) {
        if (reason) *reason = @"戰鬥記憶體範圍未通過讀寫保護校驗"; return false;
    }
    if (!PHMemoryHasProtection(impl + PHOrbDialogOffset, sizeof(uintptr_t),
        VM_PROT_READ | VM_PROT_WRITE, VM_PROT_EXECUTE) ||
        (state.multiplayer.kind == PHOrbMultiplayerThreeSolo &&
         !PHMemoryHasProtection(impl + PHOrbMultiDialogOffset, sizeof(uintptr_t),
            VM_PROT_READ | VM_PROT_WRITE, VM_PROT_EXECUTE))) {
        if (reason) *reason = @"戰鬥彈窗記憶體範圍未通過讀寫保護校驗"; return false;
    }
    state.identity.impl = impl;
    if (reason) *reason = @"關卡入場識別未通過讀取校驗";
    if (!PHReadMemory(save + PHBattleDungeonOffset, ids, sizeof(ids)) || !ids[0] || !ids[1] ||
        !PHReadMemory(header + PHBattleEntryHashRVA, state.identity.entryHash, sizeof(state.identity.entryHash))) return false;
    state.identity.dungeon = ids[0]; state.identity.floor = ids[1];
    bool hashPresent = false;
    for (uint8_t byte : state.identity.entryHash) hashPresent |= byte != 0;
    if (!hashPresent) return false;
    if (reason) *reason = @"讀取期間關卡入場識別或場景已改變";
    if (!ConfirmOrbEntryIdentity(state.identity)) return false;
    entryConfirmed = true;
    const bool newEntry = observedEntry && !SameOrbBattleEntry(*observedEntry, state.identity);
    if ((!newEntry && multiplayerDisabled) || state.multiplayer.kind == PHOrbMultiplayerUnsupported ||
        (!newEntry && observedKind != PHOrbMultiplayerNone &&
         !PHOrbMultiplayerTransitionAllowed(observedKind, state.multiplayer.kind))) {
        // A missed menu frame must not carry the previous match's latch into
        // a verified new entry. Keep same-entry selector changes closed before
        // any board/leader access, except the reviewed 3P continuation path.
        state.multiplayerDisabled = true;
        if (reason) *reason = @"此多人模式或連線過渡狀態尚不支援轉一次";
        return true;
    }
    uint32_t key1 = 0, key2 = 0, fixedX = 0, audit = 0;
    uint8_t shape[8]{};
    uintptr_t dialog = 0;
    uint16_t specialDrag = 0;
    uint8_t moveBlocked = 0, intro = 0;
    if (reason) *reason = @"戰鬥身分、受保護階段或輸入資料未通過讀取校驗";
    if (!PHReadU32(header + PHBattleKey1RVA, &key1) || !PHReadU32(header + PHBattleKey2RVA, &key2) ||
        !Decode(impl + PHBattlePhaseOffset, key1, key2, 0x766cfc6du, state.phase) ||
        !Decode(impl + PHBattleWaveOffset, key1, key2, 0x766cfc6du, state.wave) ||
        !Decode(impl + PHOrbFixedStartOffset, key1, key2, 0x6a875a8bu, fixedX) ||
        !PHReadMemory(game + 88, shape, sizeof(shape)) || !PHReadU32(impl + PHOrbMoveSerialOffset, &state.moves) ||
        !PHReadPointer(impl + PHBattleDragPointerOffset, &state.dragged) ||
        !PHReadPointer(header + PHBattleInputRVA, &state.inputManager) || !state.inputManager ||
        !PHReadU16(impl + PHOrbRemainingOffset, &state.remainingFrames) || !PHReadU8(header + PHBattleScaleRVA, &state.fps) ||
        !PHReadU32(save + PHBattleAuditOffset, &audit) || !PHReadPointer(impl + PHOrbDialogOffset, &dialog) ||
        !PHReadU16(impl + PHOrbSpecialDragOffset, &specialDrag) || !PHReadU8(impl + PHOrbMoveBlockedOffset, &moveBlocked) ||
        !PHReadU8(impl + PHBattleIntroOffset, &intro) || !PHReadGameInput(header, &state.input)) return false;
    if (reason) *reason = @"改盤動畫資料未通過讀取校驗";
    float resize[2]{};
    if (!PHReadMemory(impl + PHOrbResizeProgressOffset, resize, sizeof(resize)) ||
        !std::isfinite(resize[0]) || !std::isfinite(resize[1]) ||
        resize[0] < 0 || resize[0] > 1 || resize[1] < 0 || resize[1] > 1) return false;
    state.resizeProgress = resize[0]; state.resizeTarget = resize[1];
    // 0x1005AB350 finalizes dimensions/centers on the frame after progress
    // reaches one, then resets this interpolator to zero. Phase may still be 2.
    state.boardTransition = resize[0] != resize[1] || resize[0] >= 1;
    state.fourWaitReady = state.multiplayer.kind == PHOrbMultiplayerFour &&
        source == 0 && !audit && !dialog && !specialDrag && !moveBlocked && !intro && !state.boardTransition;
    state.minErase = shape[4]; state.freeMovement = shape[5];
    state.board.width = shape[0]; state.board.height = shape[1];
    ReadMasterClock(state); // Optional output evidence; failure never blocks ordinary input.
    if (!ReadMultiplayerFields(state)) {
        if (reason) *reason = @"多人本機席位、回合或連線資料未通過讀取校驗";
        return false;
    }
    PHOrbSnapshot window = state; window.valid = true;
    const bool multiplayerMetadataOnly = state.multiplayer.kind != PHOrbMultiplayerNone && !PHOrbMultiplayerWindow(&window);
    // Skills may remove unmatchable/locked/special orbs. Their window is
    // separate from ordinary drag eligibility, never a relaxation of it.
    state.automation.window = (state.multiplayer.kind == PHOrbMultiplayerNone ||
        (state.multiplayer.kind == PHOrbMultiplayerEight && PHOrbMultiplayerWindow(&window))) &&
        source == 0 && !audit && !dialog && !specialDrag && !moveBlocked && !intro;
    if (!state.automation.window) state.automation.windowBlocks |= PHOrbSkillWindowScene;
    // Release may enter the resolve phase and start removing orb objects in
    // this same native frame. Identity + drag metadata is sufficient to
    // acknowledge release; a resolving board must never be used for a route.
    if (state.phase != 2 || state.boardTransition || multiplayerMetadataOnly) {
        uint32_t lastKey1 = 0, lastKey2 = 0, lastPhase = 0, lastWave = 0;
        uintptr_t lastImpl = 0, lastActive = 0, lastInput = 0;
        uint8_t lastScene[2]{}, lastHash[32]{}; uint16_t lastMode = 0, lastSource = 0, lastIDs[2]{};
        uint32_t lastPlayer = 0, lastMulti = 0;
        if (reason) *reason = @"動畫期間戰鬥身分或階段已改變，未採用快照";
        if (!PHReadMemory(save, lastScene, sizeof(lastScene)) || std::memcmp(scene,lastScene,sizeof(scene)) ||
            !PHReadU32(save + PHPlayerIDOffset, &lastPlayer) || lastPlayer != player ||
            !PHReadMemory(save + PHBattleDungeonOffset, lastIDs, sizeof(lastIDs)) || std::memcmp(ids,lastIDs,sizeof(ids)) ||
            !PHReadU16(header + PHBattleModeRVA, &lastMode) || lastMode != mode ||
            !PHReadU16(save + PHBattleSourceModeOffset, &lastSource) || lastSource != source ||
            !PHReadU32(header + PHBattleMultiplayerRVA, &lastMulti) || lastMulti != multi ||
            !PHReadMemory(header + PHBattleEntryHashRVA, lastHash, sizeof(lastHash)) ||
            std::memcmp(lastHash,state.identity.entryHash,sizeof(lastHash)) ||
            !PHReadPointer(game + 0x70, &lastImpl) || lastImpl != impl ||
            !PHReadPointer(header + PHBattleImplRVA, &lastActive) || lastActive != impl ||
            !PHReadPointer(header + PHBattleInputRVA, &lastInput) || lastInput != state.inputManager ||
            !PHReadU32(header + PHBattleKey1RVA, &lastKey1) || lastKey1 != key1 ||
            !PHReadU32(header + PHBattleKey2RVA, &lastKey2) || lastKey2 != key2 ||
            !Decode(impl + PHBattlePhaseOffset,key1,key2,0x766cfc6du,lastPhase) || lastPhase != state.phase ||
            !Decode(impl + PHBattleWaveOffset,key1,key2,0x766cfc6du,lastWave) || lastWave != state.wave) return false;
        if (state.fourWaitReady) {
            uint32_t lastAudit=0,lastMoves=0; uintptr_t lastDialog=0,lastDrag=0;
            uint16_t lastSpecialDrag=0; uint8_t lastBlocked=0,lastIntro=0; float lastResize[2]{};
            PHInputState lastGameInput{};
            if (!PHReadU32(save+PHBattleAuditOffset,&lastAudit) || lastAudit ||
                !PHReadPointer(impl+PHOrbDialogOffset,&lastDialog) || lastDialog ||
                !PHReadU16(impl+PHOrbSpecialDragOffset,&lastSpecialDrag) || lastSpecialDrag ||
                !PHReadU8(impl+PHOrbMoveBlockedOffset,&lastBlocked) || lastBlocked ||
                !PHReadU8(impl+PHBattleIntroOffset,&lastIntro) || lastIntro ||
                !PHReadMemory(impl+PHOrbResizeProgressOffset,lastResize,sizeof(lastResize)) ||
                std::memcmp(resize,lastResize,sizeof(resize)) ||
                !PHReadU32(impl+PHOrbMoveSerialOffset,&lastMoves) || lastMoves!=state.moves ||
                !PHReadPointer(impl+PHBattleDragPointerOffset,&lastDrag) || lastDrag!=state.dragged ||
                !PHReadGameInput(header,&lastGameInput)) return false;
            // A passive wait must not hide input arriving during this read.
            state.fourWaitReady=PHInputIsQuiet(&state.input) && PHInputIsQuiet(&lastGameInput);
            state.input=lastGameInput;
        }
        state.valid = true;
        if (state.boardTransition) {
            state.automation.window = false; state.automation.busy = true;
            state.automation.windowBlocks |= PHOrbSkillWindowResize;
        }
        if (reason) *reason = multiplayerMetadataOnly ? MultiplayerReason(state) : state.boardTransition ?
            @"等待原生改盤動畫完成；尚未讀取珠子與座標" : @"等待自己的操作階段";
        return true;
    }
    state.ordinary = source == 0 && state.minErase >= 3 && state.minErase <= 7 && state.freeMovement == 1 &&
        !audit && !dialog && !specialDrag && !moveBlocked && !intro;
    if (state.ordinary && state.multiplayer.kind == PHOrbMultiplayerNone)
        state.ordinary = ReadFirstSwapClock(state);
    const unsigned width = state.board.width, height = state.board.height;
    if (!PHOrbDimensionsSupported(width, height)) {
        if (reason) *reason = @"本版支援 6×5、7×6 及 5×4 盤面";
        return true;
    }
    std::array<uint8_t, PoolStride * PoolCount> pool;
    std::array<uintptr_t, PoolCount> table, lastTable;
    if (reason) *reason = @"盤面物件池或索引表無法讀取";
    if (!PHReadMemory(impl + PHOrbPoolOffset, pool.data(), pool.size()) ||
        !PHReadMemory(impl + PHOrbTableOffset, table.data(), sizeof(table))) return false;
    const uintptr_t start = impl + PHOrbPoolOffset, end = start + pool.size();
    state.settled = true; state.orbMotionKnown = true;
    for (unsigned row = 0; row < height; ++row) for (unsigned col = 0; col < width; ++col) {
        const unsigned i = row * width + col;
        const uintptr_t token = table[(height - 1 - row) * 16 + col];
        if (reason) *reason = @"盤面珠子指標不在物件池內或指標重複";
        if (token < start || token >= end || (token - start) % PoolStride) return false;
        for (unsigned previous = 0; previous < i; ++previous) if (state.board.tokens[previous] == token) return false;
        const uint8_t *block = pool.data() + token - start;
        const uint16_t motion = Load<uint16_t>(block + 18);
        state.orbMotionKnown &= motion <= UINT8_MAX;
        state.orbMotion[i] = uint8_t(motion);
        state.board.tokens[i] = token; state.board.types[i] = block[0];
        state.board.flags[i] = Load<uint32_t>(block + 4); state.board.enhancement[i] = Load<uint32_t>(block + 8);
        state.board.blindTurns[i] = block[1] & 0x7fu;
        state.board.thornDamage[i] = block[12] & 0x7fu;
        state.board.x[i] = Load<int16_t>(block + 28); state.board.y[i] = Load<int16_t>(block + 30);
        state.settled &= motion == 0 && Load<int16_t>(block + 24) == state.board.x[i] && Load<int16_t>(block + 26) == state.board.y[i];
        if (motion != 0 && motion != 3 && motion != 4) state.ordinary = false;
        if (state.board.x[i] < 0 || state.board.x[i] > 4096 || state.board.y[i] < 0 || state.board.y[i] > 4096) {
            if (reason) *reason = @"珠子座標超出支援範圍"; return false;
        }
    }
    const int spacing = state.board.x[1] - state.board.x[0];
    if (reason) *reason = @"盤面格心或間距不一致，未採用此盤面";
    if (spacing < 20 || spacing > 160) return false;
    for (unsigned row = 0; row < height; ++row) for (unsigned col = 0; col < width; ++col) {
        unsigned i = row * width + col;
        if (state.board.x[i] != state.board.x[0] + int(col) * spacing ||
            state.board.y[i] != state.board.y[0] + int(row) * spacing) return false;
    }
    bool effectsRead = ReadBoardEffects(state, impl, key1, key2, fixedX);
    // Only the last ReadSpinner phase check can admit an out-of-table donor.
    if (!newEntry && hazard && hazard->held && (effectsRead || state.spinnerReadStatus == PHOrbSpinnerBadPhase))
        effectsRead = PendingHazardReturn(state,*hazard);
    if (!effectsRead) {
        state.ordinary = false; state.obstacles |= PHOrbObstacleBoardEffect;
    }
    uint32_t lastKey1 = 0, lastKey2 = 0; uintptr_t lastImpl = 0;
    if (reason) *reason = @"讀盤期間索引表、戰鬥物件或解碼金鑰已改變";
    if (!PHReadMemory(impl + PHOrbTableOffset, lastTable.data(), sizeof(lastTable)) || table != lastTable ||
        !PHReadPointer(game + 0x70, &lastImpl) || lastImpl != impl ||
        !PHReadU32(header + PHBattleKey1RVA, &lastKey1) || lastKey1 != key1 ||
        !PHReadU32(header + PHBattleKey2RVA, &lastKey2) || lastKey2 != key2) return false;
    state.leadersValid = ReadLeaders(state, save, impl);
    ReadNoSkyfall(state);
    state.valid = true;
    if (state.multiplayer.kind != PHOrbMultiplayerNone && !PHOrbMultiplayerWindow(&state)) {
        state.ordinary = false;
        if (reason) *reason = MultiplayerReason(state);
        return true;
    }
    if (!state.ordinary) { if (reason) *reason = @"盤面效果未通過校驗、特殊操作規則、彈窗或入場動畫尚未結束"; }
    else if (state.spinnerReadStatus == PHOrbSpinnerBadPhase) { if (reason) *reason = @"等待已交還的妨礙珠轉入原生色表"; }
    else if (!PHOrbBoardValid(&state.board)) { if (reason) *reason = @"盤面含未支援的珠型、旗標或轉轉模式"; }
    else if (!state.settled && !state.dragged) { if (reason) *reason = @"等待盤面動畫停止"; }
    else if (!PHInputIsQuiet(&state.input)) { if (reason) *reason = @"請先放開手指"; }
    else if (reason) *reason = state.board.spinnerMask ? @"盤面與轉轉資料已讀取，可依目前操作條件求路" : @"可以讀盤及求路";
    return true;
}

#include "PHOrbSkills.inc"
#include "PHOrbSkillChoice.inc"
#include "PHOrbSkillDiagnostics.inc"
#include "PHOrbObservation.inc"
#include "PHOrbOpeningSkill.inc"
#include "PHOrbEnemyActions.inc"
#include "PHOrbDungeonDump.inc"
#include "PHOrbComboBonus.inc"
#include "PHOrbAssistRecovery.inc"
#include "PHOrbEnemyCombo.inc"

void ReadNoSkyfall(PHOrbSnapshot &state) {
    state.noSkyfall = {};
    if (state.multiplayer.kind != PHOrbMultiplayerNone ||
        !PHBattleIsSinglePlayer(state.identity.entryMode,state.identity.multiplayer) ||
        !CheckEnemyPolicyCode(state.identity.header,PHOrbStageAbsorbTextGuards)) return;
    // The guarded tail of 0x10054835C ORs these two sufficient sources.
    // Other native sources (badge/dungeon rule) are deliberately not inferred.
    uint8_t flag[2]{}; uint16_t turns[2]{};
    for (unsigned i = 0; i < 2; ++i) {
        if (!PHReadU8(state.identity.impl + PHOrbStageNoSkyfallOffset,&flag[i]) ||
            !PHReadU16(state.identity.impl + PHOrbNoSkyfallDurationOffset,&turns[i])) return;
        flag[i] &= 1; turns[i] &= 0x3ffu;
    }
    if (flag[0] != flag[1] || turns[0] != turns[1] || turns[0] > 511) return;
    state.noSkyfall = {turns[0],flag[0],true};
}
#include "PHOrbEnemyTurn.inc"
#include "PHOrbEightNative.inc"
#include "PHFourPolicy.h"
#include "PHOrbFourNative.inc"
#include "PHOrbFixedNative.inc"

void ReadThornBudget(PHOrbSnapshot &state) {
    if (!state.valid || state.boardTransition || state.multiplayerDisabled || state.phase != 2) return;
    bool needed = false;
    for (unsigned i = 0; i < state.board.width * state.board.height; ++i)
        needed |= (state.board.flags[i] & PHOrbFlagThorn) && state.board.thornDamage[i];
    if (!needed) return;
    uint32_t key1 = 0, key2 = 0, hp = 0, shadow = 0, maximum = 0, pending = 0, thornPending = 0;
    uintptr_t dungeon = 0;
    const auto header = state.identity.header, impl = state.identity.impl;
    if (!PHReadU32(header + PHBattleKey1RVA, &key1) || !PHReadU32(header + PHBattleKey2RVA, &key2) ||
        !Decode(impl + PHBattleHPOffset, key1, key2, 0x766cfc6du, hp) ||
        !PHReadU32(impl + PHBattleHPShadowOffset, &shadow) || (shadow ^ hp) != 0x8085a6beu ||
        !PHReadPointer(impl + PHOrbSkillDungeonRulesOffset, &dungeon) ||
        !ReadMaximumHP(state, dungeon, key1, key2, maximum) || !hp || hp > maximum ||
        !PHReadU32(impl + PHOrbPendingDamageOffset, &pending) || pending > INT32_MAX ||
        !PHReadU32(impl + PHOrbPendingThornDamageOffset, &thornPending) || thornPending > pending) return;
    state.thorns = {hp, maximum, pending, true};
}

// sub_10006924C is a pure affine raw-to-frame transform. Invert its measured
// basis; never assume UIKit screen points equal the native 640-wide board.
bool RawPoint(uintptr_t header, float x, float y, float *raw) {
    uint8_t transform = 0;
    if (!PHReadU8(header + PHOrbTransformEnabledRVA, &transform) || transform > 1) return false;
    if (!transform) { raw[0] = x; raw[1] = y; return true; }
    auto convert = reinterpret_cast<uintptr_t (*)(float *, const float *)>(header + PHOrbInputTransformRVA);
    const float zero[2]{}, ex[2]{1, 0}, ey[2]{0, 1};
    float a[2]{}, b[2]{}, c[2]{};
    convert(a, zero); convert(b, ex); convert(c, ey);
    const float bx = b[0] - a[0], by = b[1] - a[1], cx = c[0] - a[0], cy = c[1] - a[1];
    const float det = bx * cy - by * cx;
    if (!std::isfinite(det) || std::fabs(std::fabs(det) - 1) > 0.001f) return false;
    raw[0] = ((x - a[0]) * cy - (y - a[1]) * cx) / det;
    raw[1] = (bx * (y - a[1]) - by * (x - a[0])) / det;
    float check[2]{}; convert(check, raw);
    return std::isfinite(raw[0]) && std::isfinite(raw[1]) && std::fabs(raw[0]) < 8192 && std::fabs(raw[1]) < 8192 &&
        std::fabs(check[0] - x) < 0.01 && std::fabs(check[1] - y) < 0.01;
}
}

@interface PHNativeOrbEngine : NSObject <PHOrbEngine>
- (BOOL)nativeCanUseGame:(uintptr_t)game member:(uintptr_t)member selector:(int)selector header:(uintptr_t)header;
- (BOOL)nativeCanChooseSkill:(uintptr_t)member header:(uintptr_t)header;
- (BOOL)nativeSkillReadiness:(NativeSkillReadiness *)out member:(uintptr_t)member header:(uintptr_t)header;
- (void)nativeSetSkillCharge:(uint16_t)charge member:(uintptr_t)member header:(uintptr_t)header;
- (void)nativeStartGame:(uintptr_t)game member:(uintptr_t)member header:(uintptr_t)header;
- (PHOrbSkillResult)useFourRecovery:(NSUInteger)slot healing:(BOOL)healing expected:(const PHOrbSnapshot *)expected
    frame:(PHBattleFrame)frame diagnostics:(NSDictionary **)diagnostics reason:(NSString **)reason;
@end

namespace {
#include "PHOrbSoloCooldown.inc"
}

@implementation PHNativeOrbEngine {
    Manager _manager;
    uintptr_t _header, _realManager, _verifiedHeader;
    bool _staged, _multiplayerDisabled, _sawMultiplayer, _multiplayerOnce;
    uint64_t _allowedSpinnerCell;
    uintptr_t _allowedHazardToken;
    HazardReturn _hazardReturn;
    bool _multiplayerBegan, _multiplayerReleaseSent;
    bool _multiplayerEntryKnown;
    PHBattleIdentity _multiplayerEntry;
    PHOrbMultiplayerKind _multiplayerKind;
    uintptr_t _multiplayerOwnedOrb, _multiplayerStartOrb;
    NSUInteger _multiplayerStartCell;
    PHOrbSnapshot _multiplayerGesture, _multiplayerArmCandidate;
    bool _eightAuto;
    PHOrbSnapshot _eightMatch;
    bool _fourRecoveryArmed,_fourRecoverySpent,_fourRecoveryAfterSearch;
    PHOrbSnapshot _fourRecoveryMatch;
}
- (void)forgetMultiplayerGesture {
    _multiplayerOnce = _multiplayerBegan = _multiplayerReleaseSent = false;
    _multiplayerOwnedOrb = _multiplayerStartOrb = 0;
    _multiplayerStartCell = 0; _multiplayerGesture = {};
}
// The session opens one spinner cell for a solo or explicitly armed 3P/
// native continuation route.
// A cell flag alone never grants a multiplayer gesture; -1 closes the cell.
// stageCell: still requires the cell to be a spinner on the live board.
- (void)allowSpinnerEntry:(NSInteger)cell {
    _allowedHazardToken = 0; _hazardReturn = {};
    _allowedSpinnerCell = cell >= 0 && cell < NSInteger(PHOrbMaxCells) ? UINT64_C(1) << cell : 0;
}
- (void)allowHazardReturn:(uintptr_t)token {
    if (token && (_staged || _hazardReturn.held)) return;
    _allowedHazardToken = _allowedSpinnerCell ? token : 0;
    _hazardReturn = {};
}
- (void)armMultiplayerOnce:(BOOL)armed {
    if (!armed) { _multiplayerOnce = false; return; }
    // Repeated taps cannot reset an outstanding began/hold/release lease.
    // Revocation preserves only its possible acknowledgement and release.
    if (!_staged && !_multiplayerDisabled && !_multiplayerBegan && !_multiplayerOnce &&
        _multiplayerArmCandidate.multiplayer.kind != PHOrbMultiplayerNone && PHOrbCanPreview(&_multiplayerArmCandidate)) {
        _multiplayerGesture = _multiplayerArmCandidate;
        _multiplayerOnce = true;
    }
}
- (BOOL)armEightPlayerAuto:(const PHOrbSnapshot *)state {
    if (!state) { _eightAuto = false; _multiplayerOnce = false; return YES; }
    if (_staged || _multiplayerBegan || _multiplayerDisabled || !PHOrbEightMatchReady(state) ||
        !PHOrbCanPreview(state) || !PHOrbSameEightMatch(state,&_multiplayerArmCandidate) ||
        !PHOrbSameTurn(state,&_multiplayerArmCandidate) || !PHOrbSamePlanBoard(&state->board,&_multiplayerArmCandidate.board)) return NO;
    _eightAuto = true; _eightMatch = *state;
    return YES;
}
- (BOOL)read:(PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason {
    if (!state || _staged) return NO;
    // Only the immediate stage attempt can consume a grant. A new snapshot
    // requires the session to confirm the donor again.
    _allowedHazardToken = 0;
    _multiplayerArmCandidate = {};
    bool entryConfirmed = false;
    BOOL read = Read(*state, frame, reason,
        _sawMultiplayer ? _multiplayerKind : PHOrbMultiplayerNone, _multiplayerDisabled,
        _multiplayerEntryKnown ? &_multiplayerEntry : nullptr, entryConfirmed, &_hazardReturn);
    if (read && state->valid && !state->multiplayerDisabled && _verifiedHeader != frame.header) {
        if (!CheckCode(frame.header, reason)) { state->valid = false; read = NO; }
        else _verifiedHeader = frame.header;
    }
    if (read && state->valid && !state->multiplayerDisabled && state->multiplayer.kind != PHOrbMultiplayerNone) {
        PHOrbSnapshot confirmed{}; confirmed.identity = state->identity; confirmed.multiplayer.kind = state->multiplayer.kind;
        if (!ConfirmMultiplayerIdentity(*state) ||
            !ReadMultiplayerFields(confirmed) || !SameMultiplayerRead(state->multiplayer, confirmed.multiplayer)) {
            state->valid = false; read = NO;
            if (reason) *reason = @"讀盤期間多人席位、回合或連線狀態已改變";
        } else {
            state->multiplayer = confirmed.multiplayer;
            const bool window = PHOrbMultiplayerWindow(state);
            state->ordinary &= window;
            if (!window && reason) *reason = MultiplayerReason(*state);
        }
    }
    // Publish the new entry only after the entire read agrees. An interrupted
    // read must not retire an old latch or grant a new gesture candidate.
    if (read && entryConfirmed && !ConfirmOrbEntryIdentity(state->identity)) {
        state->valid = false; read = NO;
        if (reason) *reason = @"讀取期間關卡入場識別或場景已改變";
    }
    const bool exited = read && !state->present;
    const bool newEntry = read && entryConfirmed && _multiplayerEntryKnown &&
        !SameOrbBattleEntry(_multiplayerEntry, state->identity);
    if (exited || newEntry) {
        _multiplayerDisabled = _sawMultiplayer = false;
        _multiplayerKind = PHOrbMultiplayerNone;
        [self forgetMultiplayerGesture];
        _eightAuto = false; _eightMatch = {};
        _fourRecoveryArmed=_fourRecoveryAfterSearch=false; _fourRecoveryMatch={};
    }
    if (exited) { _multiplayerEntryKnown = false; _multiplayerEntry = {}; }
    else if (read && entryConfirmed) { _multiplayerEntryKnown = true; _multiplayerEntry = state->identity; }
    if (read && entryConfirmed && state->multiplayerDisabled) _multiplayerDisabled = true;
    if (read && entryConfirmed && state->present) {
        const auto kind = state->multiplayer.kind;
        if (kind != PHOrbMultiplayerNone) {
            if (_sawMultiplayer && kind != _multiplayerKind) {
                if (!PHOrbMultiplayerTransitionAllowed(_multiplayerKind, kind)) _multiplayerDisabled = true;
                else { _multiplayerKind = kind; [self forgetMultiplayerGesture]; }
            }
            if (!_sawMultiplayer) { _sawMultiplayer = true; _multiplayerKind = kind; }
        } else if (_sawMultiplayer) _multiplayerDisabled = true;
    }
    state->multiplayerDisabled |= _multiplayerDisabled;
    // The exception ends with the first successful tick, any broken read,
    // or a swap that was not accepted. A retry needs a fresh exit grant.
    if (_hazardReturn.held) {
        if (!read || !state->valid || newEntry || state->multiplayerDisabled ||
            state->multiplayer.kind != PHOrbMultiplayerNone || !state->ordinary) {
            _hazardReturn = {};
        } else if (state->spinnerReadStatus == PHOrbSpinnerBadPhase) _hazardReturn.acknowledged = true;
        else _hazardReturn = {};
    }
    if (_eightAuto && (!read || !PHOrbSameEightMatch(&_eightMatch,state) || !PHOrbEightMatchReady(state)))
        _eightAuto = false;
    if (!read) {
        // Preserve only the observed mode for unavailable-state UI. A read
        // failure before mode capture must not make a known multiplayer game
        // appear eligible for continuous input. This is never a valid board.
        if (_sawMultiplayer && state->multiplayer.kind == PHOrbMultiplayerNone)
            state->multiplayer.kind = _multiplayerKind;
        [self forgetMultiplayerGesture]; return NO;
    }
    if (_multiplayerBegan) {
        if (!state->valid || state->multiplayerDisabled || !PHOrbSameTurn(&_multiplayerGesture, state) ||
            !PHOrbMultiplayerWindow(state)) {
            // A different turn, disconnect or native resolve owns its own
            // cleanup. Never carry an old private gesture into that context.
            [self forgetMultiplayerGesture];
        } else if (_multiplayerOwnedOrb) {
            if (state->dragged != _multiplayerOwnedOrb) [self forgetMultiplayerGesture];
        } else if (state->dragged) {
            if (state->dragged == _multiplayerStartOrb && PHInputIsQuiet(&state->input) &&
                state->moves == _multiplayerGesture.moves &&
                PHOrbSamePlanBoard(&state->board, &_multiplayerGesture.board))
                _multiplayerOwnedOrb = state->dragged;
            else [self forgetMultiplayerGesture];
        } else if (!_multiplayerOnce || !PHInputIsQuiet(&state->input) ||
            state->moves != _multiplayerGesture.moves ||
            !PHOrbSamePlanBoard(&state->board, &_multiplayerGesture.board)) {
            [self forgetMultiplayerGesture];
        }
    }
    else if (_multiplayerOnce && (!PHOrbCanPreview(state) || !PHOrbSameTurn(&_multiplayerGesture, state) ||
        !PHOrbSameLeaders(&_multiplayerGesture, state) ||
        state->moves != _multiplayerGesture.moves || !PHOrbSamePlanBoard(&_multiplayerGesture.board, &state->board))) {
        [self forgetMultiplayerGesture];
    }
    if (_multiplayerDisabled) [self forgetMultiplayerGesture];
    if (PHOrbCanPreview(state)) _multiplayerArmCandidate = *state;
    // HP derivation for multiplayer thorn damage needs its own validation.
    // Unknown thorn budgets make the solver avoid contacts in this first batch.
    if (state->valid && !state->multiplayerDisabled && state->multiplayer.kind == PHOrbMultiplayerNone)
        ReadThornBudget(*state);
    if (state->multiplayer.kind == PHOrbMultiplayerEight && !_eightAuto) state->automation.window = false;
    if (PHOrbBattleEnded(state)) {
        state->automation.window = false;
        if (reason) *reason = @"本場已通關或進入結算";
    }
    if (_multiplayerDisabled && reason) *reason = @"本場多人模式或連線狀態已改變；離開關卡後才可重新操作";
    if (read && entryConfirmed && !_multiplayerDisabled) ReadFourRevivalFields(*state);
    return YES;
}
- (BOOL)readAutomation:(PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason {
    if (![self read:state frame:frame reason:reason]) return NO;
    if (!state->present || !state->valid || state->multiplayerDisabled) return YES;
    // Clear/result metadata is sufficient to stop. Team/skill objects may
    // already be retiring, so do not require them to recognize completion.
    if (PHOrbBattleEnded(state)) {
        state->automation.window = false;
        if (reason) *reason = @"本場已通關或進入結算";
        return YES;
    }
    if (state->multiplayer.kind == PHOrbMultiplayerEight && _eightAuto && PHOrbSameEightMatch(&_eightMatch,state)) {
        if (!ReadEightAutomation(*state)) {
            _eightAuto = false;
            if (reason) *reason = @"8 人固定隊伍、技能或敵方資料未通過核對，已停止";
            return NO;
        }
        return YES;
    }
    if (!PHBattleIsSinglePlayer(state->identity.entryMode, state->identity.multiplayer)) {
        if (reason) *reason = @"多人僅支援轉一次；連續轉珠、開場及技能規則仍限單人";
        return YES;
    }
    if (!ReadAutomationFields(*state, false, reason)) {
        return NO;
    }
    return YES;
}
- (BOOL)readSmartOnce:(PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason {
    if (![self read:state frame:frame reason:reason]) return NO;
    if (!state->present || !state->valid || PHOrbBattleEnded(state)) return YES;
    if (!PHOrbSmartPlanningMode(state)) {
        if (reason) *reason=@"智慧攻守：目前模式或本機操作窗口不支援";
        return NO;
    }
    // Preserve raw release/transition receipts even after team objects or the
    // local window retire. This snapshot grants no further policy input.
    if (state->phase!=2 || state->boardTransition || !state->ordinary ||
        (!state->dragged && !PHOrbCanPreview(state)) ||
        (state->multiplayer.kind!=PHOrbMultiplayerNone && !PHOrbMultiplayerWindow(state))) return YES;
    PHOrbSnapshot origin=*state;
    if (!ReadAutomationFields(*state,false,reason)) {
        // Keep raw ownership available for cancelling an already-held orb.
        // An empty team snapshot cannot authorize another hold or start.
        *state=origin; state->automation={}; return YES;
    }
    if (state->multiplayer.kind!=PHOrbMultiplayerNone) {
        PHOrbSnapshot after{};
        if (![self read:&after frame:frame reason:reason]) return NO;
        if (!after.valid || !after.present || after.phase!=origin.phase || after.boardTransition ||
            !after.ordinary || !PHOrbSameTurn(&origin,&after) ||
            !PHOrbSameLeaders(&origin,&after) || origin.moves!=after.moves || origin.dragged!=after.dragged ||
            !PHOrbSamePlanBoard(&origin.board,&after.board) || !PHOrbMultiplayerWindow(&after)) {
            *state=after; state->automation={}; return YES;
        }
        // Use the refreshed raw clocks and spinner phase after the team read.
        // Only the team fields belong to the captured policy evidence.
        const PHOrbAutomationState team=state->automation;
        *state=after; state->automation=team;
    }
    // This read grants neither Auto nor skills, even if native skill data is ready.
    state->automation.window=false;
    return YES;
}
#include "PHOrbFourNativeMethods.inc"
#include "PHOrbFixedNativeMethods.inc"
- (BOOL)readEightProgress:(PHOrbSnapshot *)state expected:(const PHOrbSnapshot *)expected
    frame:(PHBattleFrame)frame reason:(NSString **)reason {
    if (![self read:state frame:frame reason:reason]) return NO;
    if (!frame.enabled || !PHOrbSameEightMatch(expected,state) || PHOrbBattleEnded(state)) return YES;
    if (!ReadEightAutomation(*state)) {
        if (reason) *reason = @"8 人暫停期間的技能進度未通過核對";
        return NO;
    }
    state->automation.window = false; // Observation never grants skill authority.
    return YES;
}
- (void)observeBattle:(PHOrbSnapshot *)state {
    if (!state) return;
    state->observation = {};
    if (!NSThread.isMainThread || _staged || _multiplayerDisabled || !state->identity.header ||
        _verifiedHeader != state->identity.header) {
        state->observation.status = PHOrbObservationUnavailable;
        return;
    }
    // Optional fingerprints do not participate in the existing input/skill
    // gate. An unrecognized diagnostic layout only removes its observation.
    if (state->multiplayer.kind == PHOrbMultiplayerNone && !CheckObservationCode(state->identity.header)) {
        state->observation.status = PHOrbObservationUnavailable;
        return;
    }
    ReadBattleObservation(*state);
}
- (NSDictionary *)observeEnemyActions:(const PHOrbSnapshot *)state {
    if (!state || !NSThread.isMainThread || _staged || _multiplayerDisabled || !state->identity.header ||
        _verifiedHeader != state->identity.header) return EnemyActionStatus(@"unavailable");
    return ReadEnemyActions(*state);
}
- (NSDictionary *)observeDungeon:(const PHOrbSnapshot *)state waveIndex:(NSUInteger)index {
    if (!state || !NSThread.isMainThread || _staged || _multiplayerDisabled || !state->identity.header ||
        _verifiedHeader != state->identity.header || index >= DungeonDumpMaxWaves) return DungeonDumpStatus(@"unavailable");
    return ReadDungeonDump(*state,unsigned(index));
}
- (BOOL)readAssistRecovery:(PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason {
    if (!state) return NO;
    state->assistRecovery = {};
    if (!NSThread.isMainThread || _staged || _multiplayerDisabled || !frame.ready || !frame.enabled ||
        !state->identity.header || frame.header != state->identity.header || _verifiedHeader != state->identity.header ||
        !CheckAssistRecoveryCode(state->identity.header) ||
        !ReadAssistRecoveryFields(*state,false,(_multiplayerOnce || (_fourRecoveryArmed && PHFourSameMatch(_fourRecoveryMatch,*state))) && PHOrbSmartPlanningMode(state))) {
        if (reason) *reason = @"武裝回復 L：原生資料或前後一致性未確認，已停止";
        return NO;
    }
    return YES;
}
- (BOOL)readEnemyTurnBound:(PHOrbSnapshot *)state frame:(PHBattleFrame)frame {
    if (!state) return NO;
    state->enemyTurn={};
    return NSThread.isMainThread && !_staged && !_multiplayerDisabled && frame.ready && frame.enabled &&
        frame.header && frame.header==state->identity.header && _verifiedHeader==frame.header && ReadEnemyTurnBound(*state);
}
- (BOOL)readUnmatchableRecovery:(PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason {
    if (!state) return NO;
    state->unmatchableRecovery = {};
    if (!NSThread.isMainThread || _staged || _multiplayerDisabled || !frame.ready || !frame.enabled ||
        !state->identity.header || frame.header != state->identity.header || _verifiedHeader != state->identity.header ||
        !CheckUnmatchableRecoveryCode(state->identity.header) || !ReadAssistRecoveryFields(*state,true)) {
        if (reason) *reason = @"不可消回復：原生潛覺／二體攻擊提供者或前後一致性未確認";
        return NO;
    }
    return YES;
}
- (BOOL)readEnemyCombo:(PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason {
    return [self readEnemyCombo:state avoidingAttributeColors:0 frame:frame reason:reason];
}
- (BOOL)readEnemyCombo:(PHOrbSnapshot *)state avoidingAttributeColors:(uint8_t)colors frame:(PHBattleFrame)frame reason:(NSString **)reason {
    if (!state) return NO;
    state->enemyCombo = {};
    if (!NSThread.isMainThread || _staged || _multiplayerDisabled || !frame.ready || !frame.enabled ||
        !state->identity.header || frame.header != state->identity.header || _verifiedHeader != state->identity.header ||
        !CheckEnemyComboCode(frame.header) ||
        (colors && !CheckEnemyPolicyCode(frame.header,PHOrbStageAbsorbTextGuards)) ||
        !ReadEnemyComboFields(*state,colors,(_multiplayerOnce ||
            (_fourRecoveryArmed && PHFourSameMatch(_fourRecoveryMatch,*state))) && PHOrbSmartPlanningMode(state))) {
        if (reason) *reason = colors ? @"無法確認無天降、普通盤面及當前吸收顏色，不能以光 L 代替解吸收" : @"敵人對策：Combo 吸收資料或前後一致性未確認，已停止";
        return NO;
    }
    return YES;
}
- (BOOL)readOpeningBodySkill:(NSUInteger)slot skill:(uint32_t *)skill
    expected:(const PHOrbSnapshot *)expected frame:(PHBattleFrame)frame reason:(NSString **)reason {
    if (skill) *skill = 0;
    if (reason) *reason = @"開場本體技能的角色、階段或原生資料未確認；未施放";
    if (!skill || !expected || slot >= 6 || !NSThread.isMainThread || _staged || _multiplayerDisabled ||
        !frame.ready || !frame.enabled || !frame.header || frame.header != expected->identity.header) return NO;
    PHOrbSnapshot live{};
    if (![self readAutomation:&live frame:frame reason:reason] || !live.valid || !live.present || !live.automation.valid ||
        live.multiplayerDisabled || live.multiplayer.kind != PHOrbMultiplayerNone || live.identity.sourceMode != 0 ||
        !PHBattleIsSinglePlayer(live.identity.entryMode, live.identity.multiplayer) ||
        !PHOrbSameAutomation(expected, &live) || live.phase != 2 || !live.settled || live.boardTransition ||
        !live.automation.window || live.automation.busy || live.dragged || !PHInputIsQuiet(&live.input) ||
        _verifiedHeader != frame.header || !CheckCode(frame.header, reason) || !CheckObservationCode(frame.header)) return NO;
    OpeningBodySkillBinding first{}, second{};
    if (!ReadOpeningBodySkillBinding(live, unsigned(slot), first)) return NO;
    PHOrbSnapshot after{};
    if (![self readAutomation:&after frame:frame reason:reason] || !PHOrbSameAutomation(&live, &after) ||
        after.multiplayerDisabled || after.multiplayer.kind != PHOrbMultiplayerNone || after.identity.sourceMode != 0 ||
        !PHBattleIsSinglePlayer(after.identity.entryMode, after.identity.multiplayer) ||
        !after.automation.window || after.automation.busy || after.boardTransition || after.dragged || !after.settled ||
        !PHInputIsQuiet(&after.input) || !ReadOpeningBodySkillBinding(after, unsigned(slot), second) || !(first == second)) return NO;
    *skill = first.skill;
    if (reason) *reason = nil;
    return YES;
}
- (BOOL)nativeCanUseGame:(uintptr_t)game member:(uintptr_t)member selector:(int)selector header:(uintptr_t)header {
    return (reinterpret_cast<int (*)(uintptr_t, uintptr_t, int)>(header + PHOrbCanUseSkillRVA)(game, member, selector) & 1) != 0;
}
- (BOOL)nativeCanChooseSkill:(uintptr_t)member header:(uintptr_t)header {
    return (reinterpret_cast<int (*)(uintptr_t)>(header + PHOrbCanChooseSkillRVA)(member) & 1) != 0;
}
- (BOOL)nativeSkillReadiness:(NativeSkillReadiness *)out member:(uintptr_t)member header:(uintptr_t)header {
    // These getters may update a native cooldown cache. Call only during a
    // guarded skill attempt (diagnosis or source/ID constraint), never polling.
    uint16_t assist = 0;
    if (!out || !PHReadU16(member + PHBattleEffectiveAssistOffset, &assist)) return NO;
    out->baseSkill = reinterpret_cast<int32_t (*)(uintptr_t)>(header + PHOrbBaseSkillRVA)(member + 1248);
    out->assistSkill = int16_t(assist) > 0 ? reinterpret_cast<int32_t (*)(uintptr_t)>(header + PHOrbAssistSkillRVA)(member + 1248) : 0;
    out->baseCooldown = reinterpret_cast<int32_t (*)(uintptr_t, int)>(header + PHOrbBaseCooldownRVA)(member, 0);
    out->totalCooldown = reinterpret_cast<int32_t (*)(uintptr_t, int)>(header + PHOrbTotalCooldownRVA)(member, 0);
    return out->baseSkill >= 0 && out->baseSkill <= 500000 && out->assistSkill >= 0 && out->assistSkill <= 500000 &&
        out->baseCooldown >= 0 && out->baseCooldown <= UINT16_MAX &&
        out->totalCooldown >= out->baseCooldown && out->totalCooldown <= UINT16_MAX;
}
- (void)nativeSetSkillCharge:(uint16_t)charge member:(uintptr_t)member header:(uintptr_t)header {
    reinterpret_cast<uint64_t (*)(uintptr_t, uint64_t)>(header + PHBattleSet16RVA)(member + PHBattleChargeOffset, charge);
}
- (void)nativeStartGame:(uintptr_t)game member:(uintptr_t)member header:(uintptr_t)header {
    reinterpret_cast<void (*)(uintptr_t, uintptr_t)>(header + PHOrbStartSkillRVA)(game, member);
}
- (PHOrbSkillResult)useSkill:(NSUInteger)slot expected:(const PHOrbSnapshot *)expected
    frame:(PHBattleFrame)frame reason:(NSString **)reason {
    return [self useSkill:slot request:PHOrbSkillRequest{PHOrbSkillAutomatic, 0}
        expected:expected frame:frame reason:reason];
}
- (PHOrbSkillResult)useSkill:(NSUInteger)slot request:(PHOrbSkillRequest)request expected:(const PHOrbSnapshot *)expected
    frame:(PHBattleFrame)frame reason:(NSString **)reason {
    return [self fixedSkill:slot request:request expected:expected frame:frame probe:NO
        bodyChargeDeficit:nullptr cooldown:nullptr reason:reason];
}
- (PHOrbSkillResult)useSkill:(NSUInteger)slot request:(PHOrbSkillRequest)request expected:(const PHOrbSnapshot *)expected
    frame:(PHBattleFrame)frame bodyChargeDeficit:(NSUInteger *)deficit reason:(NSString **)reason {
    return [self fixedSkill:slot request:request expected:expected frame:frame probe:NO
        bodyChargeDeficit:deficit cooldown:nullptr reason:reason];
}
- (PHOrbSkillResult)fixedSkillReadiness:(NSUInteger)slot request:(PHOrbSkillRequest)request expected:(const PHOrbSnapshot *)expected
    frame:(PHBattleFrame)frame reason:(NSString **)reason {
    if (!expected || !PHBattleIsSinglePlayer(expected->identity.entryMode,expected->identity.multiplayer) ||
        (request.source!=PHOrbSkillBody && request.source!=PHOrbSkillAssist) || !request.skill) return PHOrbSkillRejected;
    return [self fixedSkill:slot request:request expected:expected frame:frame probe:YES
        bodyChargeDeficit:nullptr cooldown:nullptr reason:reason];
}
- (PHOrbSkillResult)soloSkillIgnoringCooldown:(NSUInteger)slot request:(PHOrbSkillRequest)request
    expected:(const PHOrbSnapshot *)expected frame:(PHBattleFrame)frame probe:(BOOL)probe
    diagnostics:(NSDictionary **)diagnostics reason:(NSString **)reason {
    SoloCooldownAttempt attempt{self};
    attempt.trace[@"slot"] = @(slot + 1);
    attempt.trace[@"probe"] = @(probe);
    attempt.trace[@"requestedSkill"] = @(request.skill);
    PHOrbSkillResult result = PHOrbSkillRejected;
    NSString *message = nil;
    @try {
        if (!NSThread.isMainThread || _sawMultiplayer || _multiplayerOnce || _multiplayerBegan || _eightAuto ||
            _fourRecoveryArmed || !expected || !expected->present || !expected->valid || !expected->automation.valid ||
            !PHOrbSoloSkillMode(*expected) || (probe && (!request.skill ||
            (request.source != PHOrbSkillBody && request.source != PHOrbSkillAssist)))) {
            message = @"忽略 CD 需要已核對的單人戰鬥與技能來源";
        } else {
            result = [self fixedSkill:slot request:request expected:expected frame:frame probe:probe
                bodyChargeDeficit:nullptr cooldown:&attempt reason:&message];
        }
    } @catch (...) {
        message = @"單人技能檢查或啟動發生例外，已停止";
    } @finally {
        // Once start was invoked the game owns the selection, even when its
        // phase-22 acknowledgement cannot be read back.
        if (attempt.selectionWritten && !attempt.nativeStartCalled) {
            const bool restored = attempt.restoreSelection() || attempt.restoreSelection();
            attempt.trace[@"selectionRestored"] = @(restored);
            if (!restored) message = @"無法確認原技能選擇已還原，已停止";
        }
        attempt.trace[@"nativeStartCalled"] = @(attempt.nativeStartCalled);
        attempt.trace[@"result"] = @(result);
        if (result != PHOrbSkillStarted && message.length) attempt.trace[@"reason"] = message;
        if (diagnostics) *diagnostics = [attempt.trace copy];
        if (reason) *reason = result == PHOrbSkillStarted ? nil : message;
    }
    return result;
}
- (PHOrbSkillResult)fixedSkill:(NSUInteger)slot request:(PHOrbSkillRequest)request expected:(const PHOrbSnapshot *)expected
    frame:(PHBattleFrame)frame probe:(BOOL)probe bodyChargeDeficit:(NSUInteger *)deficit
    cooldown:(SoloCooldownAttempt *)cooldown reason:(NSString **)reason {
    if (deficit) *deficit = 0;
    if (!NSThread.isMainThread || _staged || _multiplayerDisabled || !expected || slot >= 6 || !frame.ready || !frame.enabled)
        return PHOrbSkillRejected;
    if (request.source < PHOrbSkillAutomatic || request.source > PHOrbSkillBodyOrAssist || request.skill >= 0x20000)
        return PHOrbSkillRejected;
    PHOrbSnapshot live{};
    if (![self readAutomation:&live frame:frame reason:reason] || !live.valid || live.multiplayerDisabled) return PHOrbSkillRejected;
    if (cooldown && !PHOrbSoloSkillMode(live)) {
        if (reason) *reason = @"已離開單人戰鬥，未啟動技能";
        return PHOrbSkillRejected;
    }
    if (expected->fixedPlan.valid && (![self readFixedPlan:&live frame:frame reason:reason] ||
        !PHOrbSameFixedPlan(&expected->fixedPlan,&live.fixedPlan))) return PHOrbSkillRejected;
    const bool eight = _eightAuto && live.multiplayer.kind == PHOrbMultiplayerEight &&
        PHOrbSameEightMatch(&_eightMatch,&live) && PHOrbEightMatchReady(&live) && live.eight.valid &&
        live.eight.members[slot].skillKnown && live.eight.members[slot].sourceSlot == slot &&
        request.source == PHOrbSkillBody && request.skill && request.skill == live.eight.members[slot].activeSkill;
    if (live.multiplayer.kind == PHOrbMultiplayerEight && !eight) {
        if (reason) *reason = @"8 人技能需要本場 Auto 及已核對的本機技能意圖";
        return PHOrbSkillRejected;
    }
    if (!live.automation.window && live.phase == 2 && live.settled && !live.dragged && PHInputIsQuiet(&live.input) &&
        (eight || PHBattleIsSinglePlayer(live.identity.entryMode, live.identity.multiplayer)) &&
        PHOrbSameAutomationExceptWindow(expected, &live)) {
        if (reason) *reason = PHOrbSkillWindowDescription(&live.automation);
        return PHOrbSkillWindowClosed;
    }
    if ((!eight && !PHBattleIsSinglePlayer(live.identity.entryMode, live.identity.multiplayer)) ||
        (eight && !PHOrbSameEnemyCombo(&expected->enemyCombo,&live.enemyCombo)) ||
        !PHOrbSameAutomation(expected, &live) || live.phase != 2 || !live.settled || live.dragged ||
        !PHInputIsQuiet(&live.input)) {
        if (reason) *reason = @"施放前盤面、隊員或戰鬥狀態已改變，已停止";
        return PHOrbSkillRejected;
    }
    if (!CheckCode(frame.header, reason)) return PHOrbSkillRejected;
    const auto &member = live.automation.members[slot];
    if (!live.automation.window) {
        if (reason) *reason = PHOrbSkillWindowDescription(&live.automation);
        return PHOrbSkillWindowClosed;
    }
    if (live.automation.busy || !member.active || member.bound || member.state ||
        live.automation.skillUses >= 255) {
        if (reason) *reason = @"技能目前不可使用";
        return PHOrbSkillUnavailable;
    }
    const uintptr_t address = live.identity.impl + PHBattleMemberOffset + slot * PHBattleMemberStride;
    PHBattleDungeonMemberRules source{};
    if (!PHReadBattleDungeonMemberRules(live.identity.impl, source)) return PHOrbSkillRejected;
    if (cooldown && !cooldown->capture(live, unsigned(slot))) {
        if (reason) *reason = @"無法確認單人隊員、技能表、充能或副本，未啟動技能";
        return PHOrbSkillRejected;
    }
    PHOrbSnapshot checked = live;
    auto recheck = [&](NSString *message) {
        PHOrbSnapshot next{}; PHBattleDungeonMemberRules current{};
        if (![self readAutomation:&next frame:frame reason:reason] || !next.valid || next.multiplayerDisabled ||
            (cooldown && (!PHOrbSoloSkillMode(next) || !cooldown->sameTables())) ||
            (expected->fixedPlan.valid && (![self readFixedPlan:&next frame:frame reason:reason] ||
             !PHOrbSameFixedPlan(&expected->fixedPlan,&next.fixedPlan))) ||
            (eight && (!_eightAuto || !PHOrbSameEightMatch(&_eightMatch,&next) || !PHOrbEightMatchReady(&next))) ||
            (eight && !PHOrbSameEnemyCombo(&checked.enemyCombo,&next.enemyCombo)) ||
            !next.automation.window || next.automation.busy || next.dragged || !next.settled ||
            !PHInputIsQuiet(&next.input) || !PHOrbSameAutomation(&checked, &next) ||
            !PHReadBattleDungeonMemberRules(next.identity.impl, current) || !PHBattleSameDungeonMemberRules(&source, &current)) {
            if (reason) *reason = message;
            return false;
        }
        checked = next;
        return true;
    };
    // Like the dialog, first refresh the native stages with selector -1.
    // Its refusal must not suppress a separately permitted body choice.
    BOOL available = [self nativeCanUseGame:live.identity.game member:address selector:-1 header:frame.header];
    if (!recheck(@"技能檢查後狀態已改變，未啟動技能")) return PHOrbSkillRejected;
    const bool constrained = cooldown || request.source != PHOrbSkillAutomatic || request.skill;
    NativeSkillReadiness readiness{};
    BOOL known = NO;
    if (constrained || !available) {
        known = [self nativeSkillReadiness:&readiness member:address header:frame.header];
        if (!recheck(@"核對技能與冷卻後狀態已改變，未施放")) return PHOrbSkillRejected;
        if (constrained && !known) {
            if (reason) *reason = @"無法核對指定的本體／武裝技能，未施放";
            return PHOrbSkillRejected;
        }
    }
    const bool assistEnabled = PHBattleEffectiveAssistAvailable(&source, member.assistCatalogID);
    if (cooldown) {
        cooldown->trace[@"nativeCanUseResult"] = @(available);
        if (!cooldown->plan(checked, source, request.source, readiness)) {
            if (reason) *reason = @"無法從目前的技能階段核對單人冷卻，已停止";
            return PHOrbSkillRejected;
        }
    }
    const uint32_t checkedCharge = cooldown ? cooldown->targetCharge : member.charge;
    const bool supplied = checkedCharge > member.charge;
    bool chosenAssist = known && assistEnabled && readiness.totalCooldown > 0 && checkedCharge >= unsigned(readiness.totalCooldown);
    if (cooldown && (supplied || cooldown->refreshCharge)) {
        // After a stage change the real charge can already cover both CDs.
        // Auto then binds the native assist. Both body policies still bind
        // the body before asking the ordinary same-family dialog below.
        const bool wantAssist = request.source == PHOrbSkillAssist ||
            (!supplied && chosenAssist && request.source == PHOrbSkillAutomatic);
        const int32_t wanted = wantAssist ? readiness.assistSkill : readiness.baseSkill;
        if (wanted <= 0 || wanted >= 0x20000 || (request.skill && request.skill != unsigned(wanted))) {
            if (reason) *reason = [NSString stringWithFormat:@"第 %lu 格%@技能不符，預期 %u，實際 %d",
                (unsigned long)slot + 1, wantAssist ? @"武裝" : @"本體", request.skill, wanted];
            return probe ? PHOrbSkillRejected : PHOrbSkillUnavailable;
        }
        if (!readiness.baseSkill || !readiness.totalCooldown || (supplied && chosenAssist && !wantAssist) ||
            (wantAssist && (!chosenAssist || !PHBattleAssistIsRetained(member.assistState)))) {
            if (reason) *reason = @"目前沒有可供提前施放的指定技能來源";
            return PHOrbSkillUnavailable;
        }
        // A lower CD after evolution needs one pass at the old threshold to
        // refresh the cache. Only the check at the actual new CD can authorize.
        if (cooldown->refreshCharge > checkedCharge &&
            !cooldown->checkAt(cooldown->refreshCharge, checked, readiness, recheck, available, reason)) return PHOrbSkillRejected;
        if (!cooldown->checkAt(checkedCharge, checked, readiness, recheck, available, reason)) return PHOrbSkillRejected;
    }
    if (probe) {
        // Validate the requested source even if an overcharged assist hides
        // the body or the requested assist is still charging. A known correct
        // but unready source may be skipped; a different skill may not.
        const int32_t requestedSkill=request.source==PHOrbSkillAssist ? readiness.assistSkill : readiness.baseSkill;
        if (!known || requestedSkill<=0 || requestedSkill>=0x20000 || uint32_t(requestedSkill)!=request.skill) {
            const auto &current = checked.automation.members[slot];
            if (reason) *reason=[NSString stringWithFormat:
                @"固定計畫指定的原生技能階段不符：位置 %lu，預期%@ %u，實際 %d；本體 %d／武裝 %d，階段 %u／%u，快取 %u／%u，充能 %u，CD %d／%d，圖鑑 %u／%u",
                (unsigned long)slot+1, request.source==PHOrbSkillAssist ? @"武裝" : @"本體", request.skill, requestedSkill,
                readiness.baseSkill, readiness.assistSkill, current.skillStage[0], current.skillStage[1],
                current.cachedSkillStage[0], current.cachedSkillStage[1], current.charge, readiness.baseCooldown, readiness.totalCooldown,
                current.nativeCatalogIDs[0], current.nativeCatalogIDs[1]];
            return PHOrbSkillRejected;
        }
        if (request.source==PHOrbSkillAssist && !chosenAssist) {
            if (reason) *reason=[NSString stringWithFormat:@"固定計畫位置 %lu 武裝技能 %u 尚不可用（充能 %u／合計 CD %d；關卡允許 %d）",
                (unsigned long)slot+1, request.skill, member.charge, readiness.totalCooldown,
                int(PHBattleEffectiveAssistAvailable(&source,member.assistCatalogID))];
            return PHOrbSkillUnavailable;
        }
    }
    const bool preferBody = request.source == PHOrbSkillBodyOrAssist;
    // An overcharged assist must not hide a stale/mismatched body identity.
    if (preferBody && (!readiness.baseSkill || readiness.baseSkill >= 0x20000 ||
        (request.skill && request.skill != unsigned(readiness.baseSkill)))) {
        if (reason) *reason = @"指定本體技能不符，未改用武裝";
        return PHOrbSkillUnavailable;
    }
    bool chooseBody = false, assistFallback = false;
    SkillChoiceState choice;
    if ((request.source == PHOrbSkillBody || preferBody) && chosenAssist) {
        if (!ReadSkillChoice(checked, unsigned(slot), choice)) {
            if (reason) *reason = @"無法確認本體／武裝二選一資格，未施放";
            return PHOrbSkillRejected;
        }
        const BOOL allowed = [self nativeCanChooseSkill:address header:frame.header];
        SkillChoiceState current;
        if (!recheck(@"核對二選一資格後狀態已改變，未施放") ||
            !ReadSkillChoice(checked, unsigned(slot), current) || !(choice == current)) {
            if (reason) *reason = @"本體／武裝二選一資料已改變，未施放";
            return PHOrbSkillRejected;
        }
        if (!allowed || choice.family[0] != choice.family[1]) {
            if (!preferBody) {
                if (reason) *reason = [NSString stringWithFormat:@"%@（充能 %u；本體技能 %d／CD %d，武裝技能 %d／合計 CD %d）",
                    choice.family[0] != choice.family[1] ?
                    @"武裝已蓄滿且與本體不同進化鏈，只能使用武裝；本規則指定本體，已略過" :
                    @"遊戲未提供本體／武裝二選一；本規則指定本體，已略過",
                    member.charge, readiness.baseSkill, readiness.baseCooldown, readiness.assistSkill, readiness.totalCooldown];
                return PHOrbSkillUnavailable;
            }
            assistFallback = true;
        } else {
            chooseBody = true;
            chosenAssist = false;
        }
    }
    const uint32_t chosenSkill = chosenAssist ? readiness.assistSkill : readiness.baseSkill;
    if (cooldown && chosenAssist && !PHBattleAssistIsRetained(member.assistState)) {
        if (reason) *reason = @"無法確認目前武裝仍可使用，未施放";
        return PHOrbSkillRejected;
    }
    if (constrained && (!chosenSkill || chosenSkill >= 0x20000 ||
        (request.source == PHOrbSkillAssist && !chosenAssist) || (!assistFallback && request.skill && request.skill != chosenSkill))) {
        if (reason) *reason = [NSString stringWithFormat:@"指定技能不符：目前為%@技能 %u；未施放其他技能",
            chosenAssist ? @"武裝" : @"本體", chosenSkill];
        return probe ? PHOrbSkillRejected : PHOrbSkillUnavailable;
    }
    if (chooseBody) {
        // Only the native same-family dialog offers this choice. Selector 0
        // still checks body cooldown, orb requirements and all native effects.
        available = [self nativeCanUseGame:live.identity.game member:address selector:0 header:frame.header];
        if (!recheck(@"選擇本體後狀態已改變，未啟動技能")) return PHOrbSkillRejected;
    }
    if (chooseBody || assistFallback) {
        NativeSkillReadiness current{}; SkillChoiceState currentChoice;
        const BOOL currentKnown = [self nativeSkillReadiness:&current member:address header:frame.header];
        if (!recheck(@"確認本體技能後狀態已改變，未啟動技能") || !currentKnown ||
            !SameSkillReadiness(readiness, current) ||
            !ReadSkillChoice(checked, unsigned(slot), currentChoice) || !(choice == currentChoice)) {
            if (reason) *reason = @"二選一的當前技能或進化鏈已改變，未啟動技能";
            return PHOrbSkillRejected;
        }
    }
    if (cooldown) {
        cooldown->trace[@"nativeCanUseResult"] = @(available);
        cooldown->trace[@"source"] = chosenAssist ? @"assist" : @"body";
        cooldown->trace[@"skill"] = @(chosenSkill);
    }
    // A negative probe can also advance a fixed plan. It must distinguish a
    // stable native refusal from a source or stage change during restoration.
    auto confirmCooldown = [&]() {
        NativeSkillReadiness current{};
        if (![self nativeSkillReadiness:&current member:address header:frame.header] || !SameSkillReadiness(current, readiness) ||
            !recheck(@"原生技能判定後狀態已改變") || !SkillStagesCurrent(checked.automation.members[slot]) ||
            !cooldown->matches(member.charge, cooldown->originalCopy)) {
            if (reason) *reason = @"技能、冷卻或盤面已改變，未啟動技能";
            return false;
        }
        return true;
    };
    if (!available) {
        if (cooldown && !confirmCooldown()) return PHOrbSkillRejected;
        const auto &observed = checked.automation.members[slot];
        // A below-body-CD member may still have an equipped, uncharged
        // assist. Body rules with skill==0 bind the current native body above,
        // just like ordinary activation; automatic/assist sources do not gain
        // a body deficit. Callers retain their fallback eligibility rules.
        if (deficit && known && request.source == PHOrbSkillBody && !chosenAssist &&
            readiness.baseSkill > 0 && readiness.baseSkill < 0x20000 &&
            (!request.skill || readiness.baseSkill == int32_t(request.skill)) &&
            observed.charge < readiness.baseCooldown) *deficit = NSUInteger(readiness.baseCooldown - observed.charge);
        NSString *cause = !known ? @"遊戲判定技能不可用，冷卻明細未取得" :
            !readiness.baseSkill || !readiness.totalCooldown ? @"未取得可使用的本體技能" :
            supplied ? @"暫時補足 CD 後，遊戲仍判定技能不可用" :
            observed.charge < readiness.baseCooldown ? @"冷卻尚未完成" : @"冷卻已足，遊戲仍判定技能不可用";
        if (known && readiness.baseSkill > 0 && readiness.totalCooldown > 0 && checkedCharge >= unsigned(readiness.baseCooldown)) {
            NSString *condition = SkillOrbCondition(checked, unsigned(slot), readiness,
                PHOrbSameBoard(&live.board, &checked.board), cooldown ? int(chosenAssist) : chooseBody ? 0 : -1);
            if (condition) cause = condition;
        }
        NSString *details = known ? [NSString stringWithFormat:@"；本體技能 %d／CD %d，武裝技能 %d／合計 CD %d",
            readiness.baseSkill, readiness.baseCooldown, readiness.assistSkill, readiness.totalCooldown] : @"";
        if (reason) *reason = [NSString stringWithFormat:@"%@（充能 %u%@；階段 %u／%u，快取 %u／%u）", cause,
            observed.charge, details, observed.skillStage[0], observed.skillStage[1],
            observed.cachedSkillStage[0], observed.cachedSkillStage[1]];
        return PHOrbSkillUnavailable;
    }
    if (probe && !cooldown) return PHOrbSkillStarted;
    // can-use writes this source byte itself. Confirm it instead of forcing
    // it; effects use it independently of the retained skill ID.
    uint8_t selectedSource = 0;
    if (!PHReadU8(live.identity.impl + PHOrbSkillSelectedSourceOffset, &selectedSource) || selectedSource > 1 ||
        (constrained && selectedSource != unsigned(chosenAssist))) {
        if (reason) *reason = @"遊戲的本體／武裝選擇未能確認，未啟動技能";
        return PHOrbSkillRejected;
    }
    // For a negative selection, 0x1005AA168 resolves the ID from the restored
    // charge and the assist descriptor alone. It does not check dungeon rules.
    // Retain the native ID if that default would disagree with can-use.
    const bool defaultAssist = int16_t(member.assistCatalogID) > 0 && member.charge >= unsigned(readiness.totalCooldown);
    const bool retainSkill = chooseBody || (cooldown && defaultAssist != chosenAssist);
    const uint32_t selection = retainSkill ? chosenSkill : UINT32_MAX;
    if (cooldown && !cooldown->matches(member.charge, cooldown->originalCopy)) {
        if (reason) *reason = @"原充能或副本已改變，未啟動技能";
        return PHOrbSkillRejected;
    }
    if (!probe && member.selection != selection) {
        if (cooldown) {
            uint32_t current = 0;
            if (!PHReadU32(address + PHOrbSkillOverrideOffset, &current) || current != member.selection) {
                if (reason) *reason = @"原技能選擇已改變，未啟動技能";
                return PHOrbSkillRejected;
            }
            cooldown->pendingSelection = selection;
            cooldown->selectionWritten = true;
            cooldown->trace[@"selectionRestored"] = @NO;
        }
        uint32_t written = 0;
        if (!PHWriteData(address + PHOrbSkillOverrideOffset, &selection, sizeof(selection)) ||
            !PHReadU32(address + PHOrbSkillOverrideOffset, &written) || written != selection) {
            if (reason) *reason = @"技能選擇未能設定或確認，未啟動技能";
            return PHOrbSkillRejected;
        }
        checked.automation.members[slot].selection = selection;
        if (!recheck(@"準備技能選擇後狀態已改變，未啟動技能")) return PHOrbSkillRejected;
    }
    if (cooldown && !confirmCooldown()) return PHOrbSkillRejected;
    uint8_t finalSource = 0;
    PHBattleDungeonMemberRules finalRules{};
    SkillChoiceState finalChoice;
    if (!PHReadBattleDungeonMemberRules(checked.identity.impl, finalRules) || !PHBattleSameDungeonMemberRules(&source, &finalRules) ||
        !PHReadU8(live.identity.impl + PHOrbSkillSelectedSourceOffset, &finalSource) || finalSource != selectedSource ||
        ((chooseBody || assistFallback) && (!ReadSkillChoice(checked, unsigned(slot), finalChoice) || !(choice == finalChoice)))) {
        if (reason) *reason = @"啟動前本體／武裝選擇已改變，未啟動技能";
        return PHOrbSkillRejected;
    }
    if (probe) return PHOrbSkillStarted;
    if (cooldown) cooldown->nativeStartCalled = true;
    [self nativeStartGame:live.identity.game member:address header:frame.header];
    PHOrbSnapshot accepted{};
    if (![self readAutomation:&accepted frame:frame reason:reason] || accepted.multiplayerDisabled ||
        (cooldown && (!PHOrbSoloSkillMode(accepted) || !accepted.automation.valid ||
            accepted.automation.members[slot].selection != selection ||
            !PHReadU8(live.identity.impl + PHOrbSkillSelectedSourceOffset, &finalSource) || finalSource != selectedSource)) ||
        (eight && (!_eightAuto || !PHOrbSameEightMatch(&_eightMatch,&accepted) || !PHOrbSameEightTeam(&live.eight,&accepted.eight))) ||
        !PHBattleSameIdentity(&live.identity, &accepted.identity) || accepted.phase != 22 ||
        accepted.automation.members[slot].state != 2) {
        if (reason) *reason = @"遊戲未確認技能啟動，已停止；請檢查遊戲畫面";
        return PHOrbSkillRejected;
    }
    if (assistFallback) {
        if (reason) *reason = [NSString stringWithFormat:@"武裝滿蓄：已啟動武裝技能 %u（本體 %d；充能 %u／合計 CD %d），等待完成後重查本體規則",
            chosenSkill, readiness.baseSkill, member.charge, readiness.totalCooldown];
        return PHOrbSkillAssistFallbackStarted;
    }
    return PHOrbSkillStarted;
}
- (BOOL)stageCell:(NSUInteger)cell down:(BOOL)down beginning:(BOOL)beginning
    expected:(const PHOrbSnapshot *)expected frame:(PHBattleFrame)frame reason:(NSString **)reason {
    if (!NSThread.isMainThread) return NO;
    // Consume a single exit attempt even if its first guard or write fails.
    const uintptr_t hazardToken = _allowedHazardToken;
    _allowedHazardToken = 0;
    if (_staged || _multiplayerDisabled || !expected || (beginning && !down) ||
        (hazardToken && (!down || beginning || !PHBattleSameIdentity(&_multiplayerEntry,&expected->identity))) ||
        (expected->enemyCombo.avoidAttributeColors && !expected->enemyCombo.valid) ||
        cell >= PHOrbMaxCells || !frame.ready || (down && !frame.enabled) ||
        (beginning && !CheckCode(frame.header, reason))) return NO;
    PHOrbSnapshot live{}; NSString *readReason = nil;
    if (![self read:&live frame:frame reason:&readReason] || !live.valid || live.multiplayerDisabled) {
        if (reason) *reason = readReason ?: @"輸入前狀態無法確認";
        return NO;
    }
    const bool multiplayer = live.multiplayer.kind != PHOrbMultiplayerNone;
    const bool badPhase = live.spinnerReadStatus == PHOrbSpinnerBadPhase;
    const bool hazardHold = down && badPhase && !beginning &&
        expected->spinnerReadStatus == PHOrbSpinnerBadPhase && _hazardReturn.held && cell == _hazardReturn.exit;
    const bool soloFishing = !multiplayer && _allowedSpinnerCell;
    if (soloFishing && !frame.enabled) return NO;
    // A bad phase cannot turn a completed release into cleanup. The session
    // closes the spinner before it submits a cancelled drag for release.
    if (!down && badPhase && (soloFishing || _hazardReturn.held || !live.dragged || live.board.tokens[cell] != live.dragged ||
        expected->verifyTeamRelease || expected->verifyFixedRelease || expected->verifyCascadeShapes ||
        expected->enemyCombo.avoidAttributeColors)) return NO;
    if (expected->verifyCascadeShapes && !PHOrbSameNoSkyfall(expected,&live)) {
        if (reason) *reason = @"盤內掉落形狀：無天降來源已改變，未繼續輸入";
        return NO;
    }
    if (multiplayer) {
        const bool sameGesture = _multiplayerOwnedOrb && live.dragged == _multiplayerOwnedOrb &&
            PHOrbSameTurn(&_multiplayerGesture, &live);
        const bool deferredStart = _multiplayerBegan && !_multiplayerOwnedOrb && !live.dragged &&
            cell == _multiplayerStartCell && PHOrbSameTurn(&_multiplayerGesture, &live) &&
            live.moves == _multiplayerGesture.moves && PHOrbSamePlanBoard(&_multiplayerGesture.board, &live.board);
        if (!PHOrbMultiplayerWindow(&live) ||
            (down && (!_multiplayerOnce || _multiplayerReleaseSent)) ||
            (down && !PHOrbSameLeaders(&_multiplayerGesture, &live)) ||
            (!down && (!sameGesture || live.board.tokens[cell] != _multiplayerOwnedOrb)) ||
            (down && beginning && (_multiplayerBegan || live.dragged ||
                !PHOrbSameTurn(&_multiplayerGesture, &live) || live.moves != _multiplayerGesture.moves ||
                !PHOrbSamePlanBoard(&_multiplayerGesture.board, &live.board))) ||
            (down && !beginning && !sameGesture && !deferredStart)) {
            if (reason) *reason = @"多人輸入僅限本次轉一次及同一個本機操作窗口";
            return NO;
        }
    }
    const bool fishingLease = !multiplayer ||
        ((live.multiplayer.kind == PHOrbMultiplayerThree || live.multiplayer.kind == PHOrbMultiplayerThreeSolo) &&
            _multiplayerOnce && !_eightAuto &&
            PHOrbSameTurn(&_multiplayerGesture,&live));
    const uint64_t spinnerEntry = fishingLease ? _allowedSpinnerCell & live.board.spinnerMask & ~live.board.tapeMask : 0;
    const uint64_t blocked = PHOrbBlockedCells(&live.board);
    // These checks apply to holds as well as swaps: waiting must not retain a
    // private touch after either native clock, phase evidence or table changes.
    // An open solo spinner also gates a completed release. Cancellation
    // closes the cell first and leaves the owned token available for cleanup.
    const auto fishingInputReady = [&](const PHOrbSnapshot &state) {
        if (!down && !soloFishing) return true;
        if (!_allowedSpinnerCell) return !spinnerEntry && !hazardToken && !hazardHold;
        const unsigned frames = PHOrbAvailableMoveFrames(&state);
        if (!fishingLease || !expected->ordinary || !frames || (soloFishing && beginning && !state.settled)) return false;
        const double seconds = double(frames) / state.fps;
        if ((down ? seconds <= PHOrbTiming::TimeMargin : seconds < PHOrbTiming::TimeMargin) || !state.spinnerCountdownKnown ||
            state.spinnerPeriodFrames < 10 || state.spinnerCountdown > state.spinnerPeriodFrames ||
            state.spinnerPeriodFrames != expected->spinnerPeriodFrames || state.fps != expected->fps ||
            state.board.spinnerMask != expected->board.spinnerMask || state.board.spinnerColors != expected->board.spinnerColors ||
            !spinnerEntry || spinnerEntry != _allowedSpinnerCell || (state.board.spinnerColors & ~63u)) return false;
        const unsigned spinner = unsigned(__builtin_ctzll(spinnerEntry));
        if (soloFishing && (state.firstSwapPending != expected->firstSwapPending ||
            frames < PHOrbAvailableMoveFrames(expected) || (state.dragged && state.board.tokens[spinner] == state.dragged &&
                state.board.types[spinner] != expected->board.types[spinner]))) return false;
        if (multiplayer && (!PHOrbMultiplayerWindow(&state) ||
            (state.multiplayer.kind != PHOrbMultiplayerThreeSolo &&
                (!state.multiplayer.clockKnown || state.multiplayer.remainingSeconds <= PHOrbTiming::TimeMargin)))) return false;
        if (!down) {
            if (!state.ordinary || !PHInputIsQuiet(&state.input) || !state.dragged ||
                state.board.tokens[cell] != state.dragged || state.spinnerReadStatus != PHOrbSpinnerReady ||
                !PHOrbBoardValid(&state.board)) return false;
            // A single take can finish with its displaced orb still moving.
            // Preserve the settled non-held cells used by the release check.
            for (unsigned i = 0; i < state.board.width * state.board.height; ++i)
                if (i != cell && !expected->orbMotion[i] && state.orbMotion[i]) return false;
            return true;
        }
        if (hazardHold || state.spinnerReadStatus == PHOrbSpinnerBadPhase) {
            return hazardHold && state.spinnerReadStatus == PHOrbSpinnerBadPhase &&
                _hazardReturn.held == state.dragged && _hazardReturn.exit == cell &&
                _hazardReturn.spinner == spinner &&
                (expected->orbMotion[spinner] == 3 || (!expected->orbMotion[spinner] &&
                    !state.orbMotion[spinner] && state.spinnerCountdown <= expected->spinnerCountdown));
        }
        if (hazardToken) {
            return expected->spinnerReadStatus == PHOrbSpinnerReady &&
                HazardReturnWindow(state) && state.moves != UINT32_MAX &&
                state.board.tokens[spinner] == state.dragged && state.board.tokens[cell] == hazardToken &&
                (state.orbMotion[cell] == 0 || state.orbMotion[cell] == 3) &&
                PHOrbSpinnerVariants(&state.board) >= 2 && PHOrbCanReturnHazard(&state.board,unsigned(cell));
        }
        const bool taking = (_allowedSpinnerCell & (UINT64_C(1) << cell)) &&
            state.dragged && state.board.tokens[cell] != state.dragged;
        return !taking || (state.orbMotionKnown && state.orbMotion[cell] == 0 && !(state.board.flags[cell] & PHOrbFlagLocked) &&
            state.spinnerCountdown >= PHOrbFishingMinimumCountdown &&
            state.board.types[cell] == expected->board.types[cell] && state.board.types[cell] < 6 &&
            (state.board.spinnerColors & (1u << state.board.types[cell])));
    };
    if (!PHOrbSameTurn(expected, &live) || live.boardTransition || live.phase != 2 || live.moves != expected->moves ||
        cell >= live.board.width * live.board.height || !PHOrbSamePlanBoard(&live.board, &expected->board) ||
        (down && (blocked & ~spinnerEntry & (UINT64_C(1) << cell))) ||
        (down && !live.dragged && !PHOrbCanStartAt(&live.board, unsigned(cell))) ||
        ((down || soloFishing) && !PHOrbSameLeaders(expected, &live)) ||
        (down && (!live.ordinary || (!hazardHold && !PHOrbBoardValid(&live.board)) || !PHInputIsQuiet(&live.input))) ||
        (beginning && (live.dragged || !live.settled)) || (!beginning && live.dragged != expected->dragged) ||
        !fishingInputReady(live)) {
        if (reason) *reason = @"輸入前盤面或操作條件已改變";
        return NO;
    }
    if (down && !PHOrbCanEnterThorn(&live, unsigned(cell))) {
        if (reason) *reason = @"目前 HP 或荊棘傷害無法確認，或這一步會超過可承受傷害";
        return NO;
    }
    unsigned from = 0;
    if (down && live.dragged) {
        const unsigned size = live.board.width * live.board.height;
        for (; from < size; ++from) if (live.board.tokens[from] == live.dragged) break;
        if (from == size || (from != cell && !PHOrbMoveAdjacent(from, unsigned(cell),
            live.board.width, live.board.height, live.freeMovement == 1))) {
            if (reason) *reason = @"輸入目標不是持珠的相鄰格，未交換"; return NO;
        }
        if (from != cell && (spinnerEntry & (UINT64_C(1) << cell)) &&
            ((live.board.flags[from] & PHOrbFlagLocked) || !(live.board.spinnerColors & (1u << live.board.types[from])))) {
            if (reason) *reason = @"持珠無法進入目前轉轉色表，未交換"; return NO;
        }
        // A closed spinner cannot be used as an unguarded exit. Fully locked
        // ordinary boards have no dynamic spinner cells in the blocked mask.
        if (from != cell && (live.board.spinnerMask & blocked & (UINT64_C(1) << from)) &&
            live.board.types[cell] >= PHOrbJammer && !hazardToken) {
            if (reason) *reason = @"轉轉出口缺少已確認的妨礙珠，未交換"; return NO;
        }
    }
    uintptr_t real = 0;
    if (!PHReadPointer(frame.header + PHBattleInputRVA, &real) || real != live.inputManager || (real & 7u) ||
        !PHMemoryHasProtection(real, PHOrbInputBytes, VM_PROT_READ | VM_PROT_WRITE, VM_PROT_EXECUTE)) return NO;
    float raw[2];
    if (!RawPoint(frame.header, live.board.x[cell], live.board.y[cell], raw)) {
        if (reason) *reason = @"觸控座標轉換未通過校驗"; return NO;
    }
    // A cancelled spinner gesture still needs its original input manager
    // and held cell after coordinate conversion, even after a color tick.
    const bool closedSpinnerRelease = !down && !multiplayer && !soloFishing && live.board.spinnerMask;
    if (multiplayer || closedSpinnerRelease) {
        PHOrbSnapshot final{};
        if (![self read:&final frame:frame reason:reason] || !final.valid || final.multiplayerDisabled ||
            !PHOrbSameTurn(&live, &final) || final.phase != 2 || final.dragged != live.dragged ||
            final.moves != live.moves || !PHOrbSamePlanBoard(&live.board, &final.board) ||
            (closedSpinnerRelease && (!final.dragged || final.board.tokens[cell] != final.dragged)) ||
            (multiplayer && !PHOrbMultiplayerWindow(&final)) || !fishingInputReady(final) ||
            (down && !PHOrbSameLeaders(&live, &final)) ||
            (down && ((multiplayer && !_multiplayerOnce) || !final.ordinary || !PHInputIsQuiet(&final.input))) ||
            (!down && multiplayer && (!_multiplayerOwnedOrb || final.dragged != _multiplayerOwnedOrb))) return NO;
        live = final;
    }
    // Revalidate the policy evidence after coordinate conversion, at the
    // last boundary before input. Cleanup releases remain possible on failure.
    if ((down && (expected->assistRecovery.valid || expected->unmatchableRecovery.valid || expected->enemyCombo.valid || expected->fixedPlan.valid)) ||
        (!down && (expected->enemyCombo.avoidAttributeColors || expected->verifyFixedRelease || expected->verifyTeamRelease ||
            (soloFishing && expected->enemyCombo.valid)))) {
        PHOrbSnapshot final{};
        NSString *finalReason = nil;
        const bool eight = multiplayer && _eightAuto && expected->eight.valid && PHOrbSameEightMatch(&_eightMatch,expected);
        const bool smartMulti=multiplayer && _multiplayerOnce && PHOrbSmartPlanningMode(expected) && expected->assistRecovery.valid;
        const BOOL readFinal = smartMulti ? [self readSmartOnce:&final frame:frame reason:&finalReason] :
            (!multiplayer || eight) && [self readAutomation:&final frame:frame reason:&finalReason];
        if (!readFinal || (expected->verifyFixedRelease && (!expected->fixedPlan.valid || multiplayer)) ||
            (expected->verifyTeamRelease && ((multiplayer && !smartMulti) || (!expected->assistRecovery.valid && !expected->unmatchableRecovery.valid))) ||
            !PHOrbSameTurn(&live, &final) || final.phase != 2 || final.dragged != live.dragged ||
            final.moves != live.moves || !PHOrbSamePlanBoard(&live.board, &final.board) ||
            !final.ordinary || final.boardTransition || !PHOrbSameLeaders(&live, &final) ||
            !PHOrbSameAutomationExceptWindow(expected, &final) || !PHInputIsQuiet(&final.input) || !fishingInputReady(final) ||
            (smartMulti && !PHOrbMultiplayerWindow(&final)) ||
            ((down || expected->enemyCombo.avoidAttributeColors) && !PHOrbCanEnterThorn(&final, unsigned(cell)))) {
            if (reason) *reason = !readFinal && finalReason.length ? finalReason :
                @"敵人對策／武裝回復 L：輸入前盤面、隊員或操作條件已改變，未繼續輸入";
            return NO;
        }
        if (expected->assistRecovery.valid && ![self readAssistRecovery:&final frame:frame reason:&finalReason]) {
            if (reason) *reason = finalReason ?: @"武裝回復 L：輸入前資料無法確認，未繼續輸入";
            return NO;
        }
        if (expected->assistRecovery.valid && !PHOrbSameAssistRecovery(&expected->assistRecovery, &final.assistRecovery)) {
            if (reason) *reason = @"武裝無效、有效 L 或提供隊員已改變，未繼續輸入";
            return NO;
        }
        if (expected->unmatchableRecovery.valid &&
            (![self readUnmatchableRecovery:&final frame:frame reason:&finalReason] ||
             !PHOrbSameAssistRecovery(&expected->unmatchableRecovery,&final.unmatchableRecovery))) {
            if (reason) *reason = finalReason ?: @"不可消回復：輸入前提供者或效果已改變";
            return NO;
        }
        if (expected->enemyTurn.known && (![self readEnemyTurnBound:&final frame:frame] ||
            !PHOrbSameEnemyTurnBound(&expected->enemyTurn,&final.enemyTurn))) {
            if (reason) *reason = @"輸入前的敵傷或回血來源已改變，已撤下無盾進攻";
            return NO;
        }
        if (expected->enemyCombo.valid && !eight && ![self readEnemyCombo:&final avoidingAttributeColors:expected->enemyCombo.avoidAttributeColors frame:frame reason:&finalReason]) {
            if (reason) *reason = finalReason ?: @"敵人對策：輸入前資料未確認，未繼續輸入";
            return NO;
        }
        if (expected->enemyCombo.valid && !PHOrbSameEnemyCombo(&expected->enemyCombo, &final.enemyCombo)) {
            if (reason) *reason = @"Combo 吸收、解吸收或加減 Combo 來源已改變，未繼續輸入";
            return NO;
        }
        if (expected->fixedPlan.valid && (![self readFixedPlan:&final frame:frame reason:&finalReason] ||
            !PHOrbSameFixedPlan(&expected->fixedPlan,&final.fixedPlan))) {
            if (reason) *reason=finalReason ?: @"固定計畫輸入前敵人／目標已改變";
            return NO;
        }
        live = final;
    }
    // A solo spinner can tick or lose its reserved move time during team
    // capture. Read the final raw window after all coordinate and policy work.
    const bool multiplayerTeam = multiplayer && expected->assistRecovery.valid && (down || expected->verifyTeamRelease);
    if (soloFishing || multiplayerTeam || expected->verifyCascadeShapes) {
        PHOrbSnapshot last{};
        const BOOL refreshed = [self read:&last frame:frame reason:reason];
        if (!refreshed || !last.valid || last.multiplayerDisabled ||
            (multiplayer && !PHOrbMultiplayerWindow(&last)) ||
            (expected->verifyCascadeShapes && !PHOrbSameNoSkyfall(expected,&last)) ||
            !PHOrbSameTurn(&live,&last) || !PHOrbSameLeaders(&live,&last) || last.phase!=2 ||
            !last.ordinary || last.boardTransition || last.moves!=live.moves || last.dragged!=live.dragged ||
            !PHOrbSamePlanBoard(&live.board,&last.board) || !PHInputIsQuiet(&last.input) ||
            !fishingInputReady(last) || (soloFishing && down && !PHOrbCanEnterThorn(&last,unsigned(cell)))) {
            if (reason && expected->verifyCascadeShapes)
                *reason = @"盤內掉落形狀：座標轉換後無天降或盤面已改變，未繼續輸入";
            else if (reason && refreshed && soloFishing)
                *reason = @"輸入前轉轉、持珠或操作時間已改變，已停止";
            return NO;
        }
        if (soloFishing) live = last;
    }
    if (beginning) {
        _manager.fill(0);
        // Only immutable timing settings are copied. No real touch is copied.
        if (!PHReadMemory(real + 2664, _manager.data() + 2664, 8)) return NO;
        Store<float>(_manager.data() + 2648, -1); Store<float>(_manager.data() + 2652, -1);
        Store<double>(_manager.data() + 232, CFAbsoluteTimeGetCurrent());
        Store<double>(_manager.data() + 240, CFAbsoluteTimeGetCurrent() + 3600);
        Store<float>(_manager.data() + 224, raw[0]); Store<float>(_manager.data() + 228, raw[1]);
        Store<float>(_manager.data() + 36, live.board.x[cell]); Store<float>(_manager.data() + 40, live.board.y[cell]);
        Store<float>(_manager.data() + 176, live.board.x[cell]); Store<float>(_manager.data() + 180, live.board.y[cell]);
        Store<uint32_t>(_manager.data() + 208, 4);
    }
    Store<float>(_manager.data() + 4, raw[0]); Store<float>(_manager.data() + 8, raw[1]);
    _manager[213] = beginning; _manager[214] = down; _manager[215] = !down; _manager[216] = 0;
    _manager[2640] = down ? 1 : 0;
    // Keep the frame bank between native frames so held/release tracking is
    // performed by the game's own update. No UIKit object is fabricated.
    _header = frame.header; _realManager = real;
    uintptr_t privateManager = reinterpret_cast<uintptr_t>(_manager.data());
    if (!PHWriteData(frame.header + PHBattleInputRVA, &privateManager, sizeof(privateManager))) return NO;
    _staged = true;
    if (down && hazardToken) {
        auto &pending = _hazardReturn;
        pending.identity = live.identity; pending.inputManager = live.inputManager;
        pending.wave = live.wave; pending.moves = live.moves + 1;
        pending.donor = hazardToken; pending.held = live.dragged;
        pending.spinner = uint8_t(from); pending.exit = uint8_t(cell);
        pending.type = live.board.types[cell]; pending.heldType = live.board.types[from];
        pending.width = live.board.width; pending.height = live.board.height;
        pending.spinnerMask = live.board.spinnerMask; pending.colors = live.board.spinnerColors;
        pending.period = live.spinnerPeriodFrames; pending.fps = live.fps;
        pending.acknowledged = false;
    }
    if (multiplayer && beginning) {
        _multiplayerGesture = live; _multiplayerStartCell = cell;
        _multiplayerStartOrb = live.board.tokens[cell]; _multiplayerBegan = true;
    }
    if (multiplayer && !down) {
        _multiplayerOnce = false; _multiplayerReleaseSent = true;
        // Retain ownership until read observes release or a context change,
        // so a refused release can be retried without permitting another hold.
    }
    return YES;
}
- (BOOL)finishInput:(NSString **)reason {
    if (!_staged) return YES;
    uintptr_t current = 0;
    if (!PHReadPointer(_header + PHBattleInputRVA, &current)) {
        _hazardReturn = {};
        if (reason) *reason = @"輸入指標無法讀取；停止自動操作";
        return NO;
    }
    if (current != reinterpret_cast<uintptr_t>(_manager.data())) {
        _hazardReturn = {};
        _staged = false;
        if (reason) *reason = @"遊戲已更換輸入管理器；停止自動操作";
        return NO; // Never overwrite a manager created by the game.
    }
    if (!PHWriteData(_header + PHBattleInputRVA, &_realManager, sizeof(_realManager))) {
        _hazardReturn = {};
        // Retain the allocation and lease; subsequent frames retry restoration.
        // If the game runs before recovery it sees a release, never a stuck hold.
        _manager[213] = _manager[214] = 0; _manager[215] = 1; _manager[2640] = 0;
        if (reason) *reason = @"無法恢復原本輸入；已停止並等待恢復";
        return NO;
    }
    _staged = false;
    return YES;
}
@end

id<PHOrbEngine> PHCreateOrbEngine(void) { return [PHNativeOrbEngine new]; }
