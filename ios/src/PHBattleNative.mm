#import "PHBattleSession.h"
#import "PHMemory.h"
#import "PHInput.h"
#import "PHTarget.h"
#include "PHTargetGenerated.h"
#include "PHBattleGenerated.h"
#include "PHBattleMemberReader.h"
#include "PHNativeCatalogDecoder.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdexcept>
#include <vector>
#include <utility>

namespace {
struct NativeCalls {
    uint64_t (*set16)(uintptr_t, uint64_t);
    uintptr_t (*rebuildMember)(uintptr_t, uintptr_t, uint64_t);
    uint64_t (*refreshTeam)(uintptr_t, uint64_t);
    uint64_t (*digest)(uintptr_t);
    uint64_t (*maxCharge)(uintptr_t, uint64_t);
    float (*radius)(void);
    uint64_t (*setByte)(uintptr_t, uint64_t);
    uintptr_t (*allocate)(uint64_t, uint64_t, uint64_t);
    void (*release)(uintptr_t, int, int);
    uint64_t (*set32)(uintptr_t, uint64_t);
    int32_t (*teamAwakening)(uintptr_t, uint64_t, uint8_t *, uint64_t, uint64_t);
    int32_t (*teamLatent)(uintptr_t, uint64_t, uint8_t *);
    uint64_t (*currentBadge)(uintptr_t);
    int32_t (*badgeBoost)(int32_t);
    uint64_t (*advanceTeam)(uintptr_t, int, int);
    uint64_t (*advanceMember)(uintptr_t, int);
    int32_t (*memberHasSkill)(uintptr_t);
    uint64_t (*teamSize)(void);
    uint64_t (*soloRules)(uint64_t);
    uint64_t (*sharedHelper)(uintptr_t);
    uint64_t (*sharedLeader)(uintptr_t);
    void (*switchTeam)(uintptr_t, uint32_t, int);
    uint64_t (*maximumHP)(uintptr_t);
    uint64_t (*adjustHP)(uintptr_t, int32_t, uint8_t);
};

#ifdef PH_BATTLE_NATIVE_TESTS
// Only the standalone test translation unit supplies native call doubles.
// Memory decoding, target fingerprints and transaction checks remain real.
static NativeCalls PHTestNativeCalls;
#endif

static NativeCalls Calls(uintptr_t header) {
#ifdef PH_BATTLE_NATIVE_TESTS
    (void)header;
    return PHTestNativeCalls;
#else
    return {
        reinterpret_cast<uint64_t (*)(uintptr_t, uint64_t)>(header + PHBattleSet16RVA),
        reinterpret_cast<uintptr_t (*)(uintptr_t, uintptr_t, uint64_t)>(header + PHBattleRebuildMemberRVA),
        reinterpret_cast<uint64_t (*)(uintptr_t, uint64_t)>(header + PHBattleRefreshTeamRVA),
        reinterpret_cast<uint64_t (*)(uintptr_t)>(header + PHBattleDigestRVA),
        reinterpret_cast<uint64_t (*)(uintptr_t, uint64_t)>(header + PHBattleMaxChargeRVA),
        reinterpret_cast<float (*)(void)>(header + PHBattleRadiusRVA),
        reinterpret_cast<uint64_t (*)(uintptr_t, uint64_t)>(header + PHBattleSetByteRVA),
        reinterpret_cast<uintptr_t (*)(uint64_t, uint64_t, uint64_t)>(header + PHBattleAllocateRVA),
        reinterpret_cast<void (*)(uintptr_t, int, int)>(header + PHBattleReleaseRVA),
        reinterpret_cast<uint64_t (*)(uintptr_t, uint64_t)>(header + PHBattleSet32RVA),
        reinterpret_cast<int32_t (*)(uintptr_t, uint64_t, uint8_t *, uint64_t, uint64_t)>(header + PHBattleTeamAwakeningRVA),
        reinterpret_cast<int32_t (*)(uintptr_t, uint64_t, uint8_t *)>(header + PHBattleTeamLatentRVA),
        reinterpret_cast<uint64_t (*)(uintptr_t)>(header + PHBattleCurrentBadgeRVA),
        reinterpret_cast<int32_t (*)(int32_t)>(header + PHBattleBadgeBoostRVA),
        reinterpret_cast<uint64_t (*)(uintptr_t, int, int)>(header + PHBattleAdvanceTeamRVA),
        reinterpret_cast<uint64_t (*)(uintptr_t, int)>(header + PHBattleAdvanceMemberRVA),
        reinterpret_cast<int32_t (*)(uintptr_t)>(header + PHBattleMemberHasSkillRVA),
        reinterpret_cast<uint64_t (*)(void)>(header + PHBattleTeamSizeRVA),
        reinterpret_cast<uint64_t (*)(uint64_t)>(header + PHBattleSoloRulesRVA),
        reinterpret_cast<uint64_t (*)(uintptr_t)>(header + PHBattleSharedHelperRVA),
        reinterpret_cast<uint64_t (*)(uintptr_t)>(header + PHBattleSharedLeaderRVA),
        reinterpret_cast<void (*)(uintptr_t, uint32_t, int)>(header + PHBattleSwitchTeamRVA),
        reinterpret_cast<uint64_t (*)(uintptr_t)>(header + PHBattleMaximumHPRVA),
        reinterpret_cast<uint64_t (*)(uintptr_t, int32_t, uint8_t)>(header + PHBattleAdjustHPRVA)
    };
#endif
}

static BOOL CheckCode(uintptr_t header, NSString **reason) {
    if (!PHValidateGuest(reinterpret_cast<const mach_header_64 *>(header), reason)) return NO;
    for (size_t i = 0; i < PHBattleTextGuardCount; ++i) {
        const PHBattleTextGuard &guard = PHBattleTextGuards[i];
        uint8_t bytes[64];
        if (!PHAddressIsGuestCode(header + guard.rva, reinterpret_cast<const mach_header_64 *>(header)) ||
            !PHReadMemory(header + guard.rva, bytes, sizeof(bytes)) ||
            std::memcmp(bytes, guard.bytes, sizeof(bytes))) {
            if (reason) *reason = [NSString stringWithFormat:@"戰鬥原生函式校驗第 %zu 項不符", i + 1];
            return NO;
        }
    }
    return YES;
}

static BOOL DecodeAt(uintptr_t address, uint32_t key1, uint32_t key2, uint32_t salt, uint32_t *value) {
    uint32_t raw[4];
    return PHReadMemory(address, raw, sizeof(raw)) && PHBattleDecodeProtected(raw, key1, key2, salt, value);
}

static BOOL Decode16(const uint8_t *bytes, uintptr_t offset, uint32_t key1, uint32_t key2, uint16_t *value) {
    uint32_t raw[4], decoded;
    std::memcpy(raw, bytes + offset, sizeof(raw));
    if (!PHBattleDecodeProtected(raw, key1, key2, 0x6a875a8bu, &decoded) || decoded > UINT16_MAX) return NO;
    *value = static_cast<uint16_t>(decoded);
    return YES;
}

static BOOL DecodeByte(const uint8_t *bytes, uintptr_t offset, uint32_t key1, uint32_t key2, int8_t *value) {
    uint32_t raw[4], decoded;
    std::memcpy(raw, bytes + offset, sizeof(raw));
    if (!PHBattleDecodeProtected(raw, key1, key2, 0x6a875a8bu, &decoded)) return NO;
    // sub_100570E50 stores an unsigned byte; sub_100570DD8 casts
    // the unanimous result back to signed char (255 means -1).
    if (decoded > UINT8_MAX) return NO;
    *value = static_cast<int8_t>(static_cast<uint8_t>(decoded));
    return YES;
}

static BOOL CatalogValid(uint32_t target, const PHBattleState *state) {
    if (!target || target >= state->catalogCount || target > UINT16_MAX || (target >= 9900 && target <= 9999)) return NO;
    uint32_t recordID = 0;
    return PHReadU32(state->catalog + target * PHBattleCatalogStride, &recordID) && recordID == target;
}

static BOOL ReadMember(uintptr_t address, const PHBattleState *state, uint32_t key1, uint32_t key2,
                       PHBattleMember *member, BOOL *chargeValid) {
    uint8_t bytes[PHBattleMemberStride];
    *member = {};
    *chargeValid = YES;
    if (!PHReadMemory(address, bytes, sizeof(bytes))) return NO;
    member->active = (bytes[0] & 1u) != 0;
    if (!member->active) { member->readable = true; return YES; }
    PHBattleMemberIdentity identity{};
    if (!PHReadBattleMemberIdentityBytes(bytes, sizeof(bytes), key1, key2, identity)) {
        *chargeValid = NO; return NO;
    }
    member->baseID = identity.sourceBodyID; member->assistID = identity.sourceAssistID;
    member->catalogID = identity.currentCatalogID; member->formID = identity.persistentFormID;
    member->temporaryID = identity.temporaryFormID; member->temporaryTurns = identity.temporaryTurns;
    std::memcpy(&member->previousID, bytes + 64, sizeof(member->previousID));
    member->flags = bytes[56]; member->radius = bytes[63];
    std::memcpy(&member->level, bytes + 0x510, sizeof(member->level));
    std::memcpy(&member->skillLevel, bytes + 0x512, sizeof(member->skillLevel));
    std::memcpy(member->extra, bytes + 0x4f0, sizeof(member->extra));
    std::memcpy(member->assist, bytes + PHBattleEffectiveAssistOffset, sizeof(member->assist));
    PHBattleNormalizeAssistDescriptor(member->assist);
    uintptr_t parameter = 0;
    std::memcpy(&parameter, bytes + PHBattleCardParamOffset, sizeof(parameter));
    member->readable = DecodeByte(bytes, PHBattleSourceSlotOffset, key1, key2, &member->sourceSlot) &&
        DecodeByte(bytes, PHBattleScriptSlotOffset, key1, key2, &member->scriptSlot) &&
        Decode16(bytes, PHBattleChargeOffset, key1, key2, &member->charge) &&
        member->scriptSlot <= PHBattleParameterSlots && CatalogValid(member->baseID, state) &&
        CatalogValid(member->catalogID, state) && (!member->assistID || CatalogValid(member->assistID, state)) &&
        (!member->formID || CatalogValid(member->formID, state)) &&
        parameter == state->catalog + member->catalogID * PHBattleCatalogStride;
    uint32_t shadow = 0;
    std::memcpy(&shadow, bytes + PHBattleChargeShadowOffset, sizeof(shadow));
    *chargeValid = member->readable && (member->charge ^ shadow) == 0x68fb65ceu;
    return member->readable;
}

#include "PHBattleTeams.inc"

static BOOL CanReadNative(const PHBattleState *state) {
    // Solo diagnostics and rollback remain available when a GUI filter is
    // disabled. Multiplayer must never enter these native functions.
    return state->present && !state->multiplayerDisabled && PHBattleIsSinglePlayer(state->mode, state->multiplayer) &&
           state->protectedValuesValid && PHBattleTeamLayoutValid(state) &&
           (state->phase == 2 || state->entryWindow) &&
           PHInputIsQuiet(&state->input) && !state->dragActive;
}

static BOOL SinglePlayerSelectorsMatch(const PHBattleState *state) {
    uint16_t mode = 0;
    uint32_t multiplayer = UINT32_MAX;
    return state && !state->multiplayerDisabled && PHBattleIsSinglePlayer(state->mode, state->multiplayer) &&
        PHReadU16(state->identity.header + PHBattleModeRVA, &mode) &&
        PHReadU32(state->identity.header + PHBattleMultiplayerRVA, &multiplayer) &&
        mode == static_cast<uint16_t>(state->mode) && multiplayer == state->multiplayer;
}

static BOOL ReadLive(PHBattleState *state, PHBattleFrame frame, NSString **reason,
                     const PHBattleState *inFlight = nullptr, NSUInteger changingSlot = 6, BOOL metadataOnly = NO) {
    *state = {};
    state->identity.header = frame.header;
    state->identity.player = frame.player;
    state->identity.epoch = frame.epoch;
    state->policy = frame.policy;
    if (!frame.ready || !frame.header || frame.header > UINTPTR_MAX - 0x3000000u || !NSThread.isMainThread) {
        if (reason) *reason = @"戰鬥檢查需要已校驗的遊戲主執行緒";
        return NO;
    }
    uintptr_t save = frame.header + PHSaveRVA, game = frame.header + PHGameMainRVA;
    uint8_t scene = 0, requested = 0;
    uint32_t player = 0;
    if (!PHReadU8(save, &scene) || !PHReadU8(save + 1, &requested) ||
        !PHReadU32(save + PHPlayerIDOffset, &player) || player != frame.player || !player) {
        if (reason) *reason = @"玩家或場景資料未就緒";
        return NO;
    }
    if (scene != 1) return YES;
    if (requested != scene) {
        if (reason) *reason = @"場景切換中，暫停戰鬥操作";
        return NO;
    }
    uintptr_t object = 0, impl = 0, activeImpl = 0, dungeon = 0;
    if (!PHReadPointer(frame.header + PHSceneTableRVA + 24, &object) || object != game ||
        !PHReadPointer(game + 0x70, &impl) || !impl || impl > UINTPTR_MAX - 0xc4000u || (impl & 7u) ||
        !PHReadPointer(frame.header + PHBattleImplRVA, &activeImpl) || activeImpl != impl ||
        !PHMemoryHasProtection(impl + 0x92000, 0x2c000, VM_PROT_READ | VM_PROT_WRITE, VM_PROT_EXECUTE) ||
        !PHReadPointer(impl + PHBattleDungeonPointerOffset, &dungeon) || !dungeon ||
        !PHMemoryHasProtection(dungeon, 128, VM_PROT_READ, 0)) {
        if (reason) *reason = @"作用中的戰鬥物件或參數範圍未通過檢查";
        return NO;
    }
    state->present = true;
    state->identity.game = game;
    state->identity.impl = impl;
    uint32_t key1 = 0, key2 = 0, phase = 0, hp = 0, shadow = 0;
    uintptr_t draggedOrb = 0;
    uint16_t mode = 0, ids[2] = {};
    if (!PHReadMemory(save + PHBattleDungeonOffset, ids, sizeof(ids)) || !ids[0] || !ids[1] ||
        !PHReadMemory(frame.header + PHBattleEntryHashRVA, state->identity.entryHash, sizeof(state->identity.entryHash)) ||
        !PHReadU16(frame.header + PHBattleModeRVA, &mode) ||
        !PHReadU16(save + PHBattleSourceModeOffset, &state->sourceMode) ||
        !PHReadU32(frame.header + PHBattleMultiplayerRVA, &state->multiplayer) ||
        !PHReadU32(save + PHBattleAuditOffset, &state->auditFlags) ||
        !PHReadU32(frame.header + PHBattleKey1RVA, &key1) || !PHReadU32(frame.header + PHBattleKey2RVA, &key2)) {
        if (reason) *reason = @"戰鬥身分、圖鑑或保護值金鑰無法讀取";
        return NO;
    }
    if (!PHReadPointer(impl + PHBattleDragPointerOffset, &draggedOrb)) {
        if (reason) *reason = @"拖珠狀態無法讀取，暫停替換";
        return NO;
    }
    bool hasHash = false;
    for (uint8_t byte : state->identity.entryHash) hasHash |= byte != 0;
    if (!hasHash) { if (reason) *reason = @"入場資料尚未就緒"; return NO; }
    state->identity.dungeon = ids[0];
    state->identity.floor = ids[1];
    state->mode = static_cast<int16_t>(mode);
    state->identity.entryMode = state->mode;
    state->identity.sourceMode = state->sourceMode;
    state->identity.multiplayer = state->multiplayer;
    PHReadGameInput(frame.header, &state->input);
    state->dragActive = draggedOrb != 0;
    state->protectedValuesValid = DecodeAt(impl + PHBattlePhaseOffset, key1, key2, 0x766cfc6du, &phase) &&
        DecodeAt(impl + PHBattleHPOffset, key1, key2, 0x766cfc6du, &hp);
    state->phase = phase;
    state->hp = hp;
    state->hpMatches = PHReadU32(impl + PHBattleHPShadowOffset, &shadow) && (hp ^ shadow) == 0x8085a6beu;
    state->multiplayerDisabled = metadataOnly || !PHBattleIsSinglePlayer(state->mode, state->multiplayer);
    // Native bank getters and digest can update game state. In multiplayer,
    // expose only metadata decoded from memory; do not call into the game.
    if (state->multiplayerDisabled) return YES;
    if (!PHReadU32(save + PHBattleCatalogCountOffset, &state->catalogCount) ||
        state->catalogCount < 2 || state->catalogCount > 100000 ||
        !PHReadPointer(save + PHBattleCatalogPointerOffset, &state->catalog) || !state->catalog ||
        state->catalog > UINTPTR_MAX - state->catalogCount * PHBattleCatalogStride ||
        !PHMemoryHasProtection(state->catalog, state->catalogCount * PHBattleCatalogStride, VM_PROT_READ, 0)) {
        if (reason) *reason = @"遊戲圖鑑尚未就緒";
        return NO;
    }
    uint8_t intro = 0;
    uint32_t resume = UINT32_MAX, wave = UINT32_MAX, waveCopy = UINT32_MAX, waveBackup = UINT32_MAX;
    // The constructor has finished its initial SB pass, but its opening
    // animation still blocks the enemy/player state
    // machine. Resumes and later waves must never get a new initial charge.
    state->entryWindow = state->protectedValuesValid && PHBattleIsEntryPhase(state) &&
        PHReadU8(impl + PHBattleIntroOffset, &intro) && intro == 1 &&
        PHReadU32(save + PHBattleResumeFlagsOffset, &resume) && !(resume & 0x80000000u) &&
        DecodeAt(impl + PHBattleWaveOffset, key1, key2, 0x766cfc6du, &wave) && wave == 0 &&
        DecodeAt(impl + PHBattleWaveCopyOffset, key1, key2, 0x766cfc6du, &waveCopy) && waveCopy == wave &&
        DecodeAt(impl + PHBattleWaveBackupOffset, key1, key2, 0x766cfc6du, &waveBackup) && waveBackup == wave;
    state->entryChargesValid = true;
    for (NSUInteger slot = 0; slot < 6; ++slot) {
        BOOL chargeValid = NO;
        state->protectedValuesValid &= ReadMember(impl + PHBattleMemberOffset + slot * PHBattleMemberStride,
            state, key1, key2, &state->members[slot], &chargeValid);
        state->entryChargesValid &= chargeValid;
    }
    if (!PHBattleUsesPrimaryTeam(state->multiplayer)) ReadTeamBanks(state, key1, key2, inFlight, changingSlot);
    if (inFlight && (!PHBattleSameIdentity(&inFlight->identity, &state->identity) || !PHBattleSameTeamView(inFlight, state))) return NO;
    if (PHBattleIsThreePlayer(state) && state->turnInfoValid && state->turnSerial != 0) state->entryWindow = false;
    uint32_t lastKey1 = 0, lastKey2 = 0;
    state->protectedValuesValid &= PHReadU32(frame.header + PHBattleKey1RVA, &lastKey1) && lastKey1 == key1 &&
                                  PHReadU32(frame.header + PHBattleKey2RVA, &lastKey2) && lastKey2 == key2;
    if (CanReadNative(state)) {
        if (!SinglePlayerSelectorsMatch(state)) return NO;
        try {
            uint32_t digest = static_cast<uint32_t>(Calls(frame.header).digest(game));
            state->digestKnown = PHReadU32(impl + PHBattleDigestShadowOffset, &shadow);
            state->digestMatches = state->digestKnown && (digest ^ shadow) == 0x689d8b5cu;
        } catch (...) {
            if (reason) *reason = @"原生隊員摘要讀取發生例外，停止操作";
            return NO;
        }
    }
    return YES;
}

static void RequireWrite(uintptr_t address, const void *data, size_t length) {
    if (!PHWriteData(address, data, length)) throw std::runtime_error("Battle data write failed");
}

static void RequireSinglePlayer(const PHBattleState *state) {
    if (!SinglePlayerSelectorsMatch(state)) throw std::runtime_error("Multiplayer battle writes disabled");
}

// One synchronous native transformation transaction, also used for rollback.
// It never restores resource pointers or clears the game's audit flags.
static BOOL Perform(const PHBattleState *state, NSUInteger slot, uint16_t form, uint32_t catalog,
                    const PHBattleMember *presentation, uint16_t charge, BOOL capCharge,
                    BOOL *didMutate, uint16_t *finalCharge, NSString **reason,
                    const PHBattleMember *sourceExpected = nullptr, BOOL entry = NO) {
    uintptr_t header = state->identity.header, game = state->identity.game, impl = state->identity.impl;
    uintptr_t member = impl + PHBattleMemberOffset + slot * PHBattleMemberStride;
    NativeCalls native = Calls(header);
    try {
        @try {
            RequireSinglePlayer(state);
            uint8_t flags = state->members[slot].flags & static_cast<uint8_t>(~2u);
            uint8_t radius = 0;
            uint16_t previous = static_cast<uint16_t>(state->members[slot].catalogID);
            if (presentation) {
                flags |= presentation->flags & 2u;
                radius = presentation->radius;
                previous = presentation->previousID;
            } else {
                uint8_t scale = 0;
                float factor = native.radius();
                if (!PHReadU8(header + PHBattleScaleRVA, &scale) || !scale || !std::isfinite(factor) || factor <= 0 || factor > 1) {
                    throw std::runtime_error("Invalid transformation presentation");
                }
                radius = static_cast<uint8_t>(factor * 0.5f * scale + 0.5f);
            }
            RequireSinglePlayer(state);
            *didMutate = YES;
            native.set16(member + PHBattleFormOffset, form);
            RequireWrite(member + 56, &flags, sizeof(flags));
            RequireWrite(member + 63, &radius, sizeof(radius));
            RequireWrite(member + 64, &previous, sizeof(previous));
            if (!native.rebuildMember(game, member, UINT32_MAX)) throw std::runtime_error("Member rebuild failed");
            RequireSinglePlayer(state);
            uint64_t maximum = native.maxCharge(member, 0);
            if (maximum > UINT16_MAX) throw std::runtime_error("Invalid skill charge bound");
            uint16_t nextCharge = capCharge ? static_cast<uint16_t>(std::min<uint64_t>(charge, maximum)) : charge;
            native.set16(member + PHBattleChargeOffset, nextCharge);
            if (entry) {
                uint32_t chargeShadow = nextCharge ^ 0x68fb65ceu;
                RequireWrite(member + PHBattleChargeShadowOffset, &chargeShadow, sizeof(chargeShadow));
            }
            // Match ordinary transformation case 236: rebuild this member once,
            // cap its existing charge, then refresh team totals. Rebuilding all
            // six members here could consume unrelated pending member state.
            RequireSinglePlayer(state);
            native.refreshTeam(game, 0);
            RequireSinglePlayer(state);
            uint32_t digestShadow = static_cast<uint32_t>(native.digest(game)) ^ 0x689d8b5cu;
            RequireWrite(impl + PHBattleDigestShadowOffset, &digestShadow, sizeof(digestShadow));
            uint32_t key1 = 0, key2 = 0, hp = 0;
            if (!PHReadU32(header + PHBattleKey1RVA, &key1) || !PHReadU32(header + PHBattleKey2RVA, &key2) ||
                !DecodeAt(impl + PHBattleHPOffset, key1, key2, 0x766cfc6du, &hp)) throw std::runtime_error("HP decode failed");
            uint32_t hpShadow = hp ^ 0x8085a6beu;
            RequireWrite(impl + PHBattleHPShadowOffset, &hpShadow, sizeof(hpShadow));
            PHBattleFrame frame = {header, state->identity.player, state->identity.epoch, true, true, state->policy, false};
            PHBattleState after = {};
            if (!ReadLive(&after, frame, reason) || !CanReadNative(&after) || !after.hpMatches || !after.digestMatches ||
                !PHBattleSameIdentity(&state->identity, &after.identity) || !PHBattleSameTeamView(state, &after))
                throw std::runtime_error("Post-mutation battle check failed");
            const PHBattleMember &changed = after.members[slot];
            const PHBattleMember *source = sourceExpected ? sourceExpected : &state->members[slot];
            if (!PHBattleSameSource(source, &changed) || changed.formID != form || changed.catalogID != catalog ||
                changed.charge != nextCharge || changed.previousID != previous || changed.radius != radius ||
                (changed.flags & 2u) != (flags & 2u)) throw std::runtime_error("Post-mutation member check failed");
            for (NSUInteger i = 0; i < 6; ++i) {
                if (i == slot) continue;
                const PHBattleMember &old = state->members[i], &current = after.members[i];
                if (old.active != current.active || (old.active && (!PHBattleSameSource(&old, &current) ||
                    old.formID != current.formID || old.catalogID != current.catalogID || old.charge != current.charge ||
                    old.level != current.level || old.skillLevel != current.skillLevel ||
                    std::memcmp(old.extra, current.extra, sizeof(old.extra)) ||
                    std::memcmp(old.assist, current.assist, sizeof(old.assist))))) throw std::runtime_error("Other member changed");
            }
            if (!StoredTeamsUnchanged(state, &after, &state->members[slot])) throw std::runtime_error("Other stored team changed");
            *finalCharge = nextCharge;
            return YES;
        } @catch (NSException *exception) {
            (void)exception;
            if (reason) *reason = @"原生重建發生 Objective-C 例外";
        }
    } catch (const std::exception &error) {
        if (reason) *reason = [NSString stringWithFormat:@"原生重建或操作後校驗未通過（%s）", error.what()];
    } catch (...) {
        if (reason) *reason = @"原生重建發生未知例外";
    }
    return NO;
}
#include "PHBattleProvider.inc"
#include "PHBattleEntry.inc"
}

@interface PHBattleNative : NSObject <PHBattleEngine>
@end

@implementation PHBattleNative {
    uintptr_t _verifiedHeader;
    BOOL _busy, _faulted;
    BattleProvider _provider;
    uint64_t _nextToken;
    PHBattleIdentity _entryIdentity;
    PHBattleIdentity _faultIdentity;
    BOOL _entryAttempted;
    BOOL _multiplayerDisabled;
    PHBattleFrame _lastFrame;
}

- (BOOL)readState:(PHBattleState *)state frame:(PHBattleFrame)frame reason:(NSString **)reason {
    if (!state || !frame.ready || !NSThread.isMainThread) return NO;
    if (_verifiedHeader != frame.header) {
        if (!CheckCode(frame.header, reason)) return NO;
        _verifiedHeader = frame.header;
    }
    if (_lastFrame.header != frame.header || _lastFrame.player != frame.player || _lastFrame.epoch != frame.epoch)
        _multiplayerDisabled = NO;
    _lastFrame = frame;
    if (!ReadLive(state, frame, reason, nullptr, 6, _multiplayerDisabled)) return NO;
    if (_faulted && (!state->present || (state->protectedValuesValid &&
        !PHBattleSameIdentity(&_faultIdentity, &state->identity)))) _faulted = NO;
    _multiplayerDisabled = state->present && state->multiplayerDisabled;
    TagProviderMembers(&_provider, state);
    ReadProviderDiagnostics(state);
    if (!state->present || !PHBattleSameIdentity(&_entryIdentity, &state->identity)) _entryAttempted = NO;
    return YES;
}

- (BOOL)canMutateState:(const PHBattleState *)expected reason:(NSString **)reason {
    if (!expected || expected->multiplayerDisabled || !PHBattleIsSinglePlayer(expected->mode, expected->multiplayer)) {
        if (reason) *reason = @"多人戰鬥已停用套隊、還原及數值寫入";
        return NO;
    }
    if (_lastFrame.header != expected->identity.header || _lastFrame.player != expected->identity.player ||
        _lastFrame.epoch != expected->identity.epoch) {
        if (reason) *reason = @"戰鬥檢查的帳號或影像已變更，已取消操作";
        return NO;
    }
    PHBattleFrame frame = {expected->identity.header, expected->identity.player, expected->identity.epoch, true, true, expected->policy, false};
    PHBattleState live = {};
    if (![self readState:&live frame:frame reason:reason]) return NO;
    if (live.multiplayerDisabled) {
        if (reason) *reason = @"多人戰鬥已停用套隊、還原及數值寫入；離開本場後才恢復單人功能";
        return NO;
    }
    return live.present && PHBattleSameIdentity(&expected->identity, &live.identity);
}

- (BOOL)validateLoadout:(const PHBattleLoadout *)loadout state:(const PHBattleState *)state reason:(NSString **)reason {
    PHBattleProfile profile = {};
    return PrepareProfile(loadout, state, &profile, reason) && ProviderAvailable(&_provider, state, reason);
}

- (PHBattleMutationResult)applyLoadout:(const PHBattleLoadout *)loadout state:(const PHBattleState *)expected
    slot:(NSUInteger)slot member:(PHBattleMember *)member reason:(NSString **)reason {
    if (_busy || _faulted || !expected || !member || slot >= 6 || !NSThread.isMainThread) return PHBattleMutationRejected;
    if (![self canMutateState:expected reason:reason]) return PHBattleMutationRejected;
    _busy = YES;
    PHBattleMutationResult result = MutateProfile(&_provider, &_nextToken, expected, slot, loadout, nullptr, member, reason);
    _busy = NO;
    _faulted |= result == PHBattleMutationUncertain;
    if (result == PHBattleMutationUncertain) _faultIdentity = expected->identity;
    return result;
}

- (PHBattleMutationResult)restoreLoadout:(const PHBattleMember *)original state:(const PHBattleState *)expected
    slot:(NSUInteger)slot reason:(NSString **)reason {
    if (_busy || _faulted || !expected || !original || slot >= 6 || !NSThread.isMainThread) return PHBattleMutationRejected;
    if (![self canMutateState:expected reason:reason]) return PHBattleMutationRejected;
    _busy = YES;
    PHBattleMutationResult result = MutateProfile(&_provider, &_nextToken, expected, slot, nullptr, original, nullptr, reason);
    _busy = NO;
    _faulted |= result == PHBattleMutationUncertain;
    if (result == PHBattleMutationUncertain) _faultIdentity = expected->identity;
    return result;
}

- (PHBattleMutationResult)applyEntryLoadouts:(const PHBattleLoadout *)loadouts mask:(uint8_t)mask
    state:(const PHBattleState *)expected members:(PHBattleMember *)members initialBoost:(uint16_t *)boost
    reason:(NSString **)reason {
    if (_busy || _faulted || !expected || !members || !boost || !NSThread.isMainThread ||
        (_entryAttempted && PHBattleSameIdentity(&_entryIdentity, &expected->identity))) {
        if (reason) *reason = @"本次入場已處理，或原生操作已停止";
        return PHBattleMutationRejected;
    }
    if (![self canMutateState:expected reason:reason]) return PHBattleMutationRejected;
    _busy = YES;
    _entryIdentity = expected->identity;
    _entryAttempted = YES;
    PHBattleMutationResult result = ApplyEntryTeam(&_provider, &_nextToken, loadouts, mask, expected, members, boost, reason);
    _busy = NO;
    _faulted |= result == PHBattleMutationUncertain;
    if (result == PHBattleMutationUncertain) _faultIdentity = expected->identity;
    return result;
}

- (PHBattleMutationResult)rebindEntryMembers:(uint8_t)mask state:(const PHBattleState *)expected
    members:(PHBattleMember *)members reason:(NSString **)reason {
    if (reason) *reason = @"多人同步後補回已停用";
    return PHBattleMutationRejected;
}

- (BOOL)validateTarget:(uint16_t)target state:(const PHBattleState *)state reason:(NSString **)reason {
    BOOL valid = state && CatalogValid(target, state);
    if (!valid && reason) *reason = @"目標不在目前有效圖鑑中，或角色參數尚未載入";
    return valid;
}

- (PHBattleMutationResult)changeState:(const PHBattleState *)expected slot:(NSUInteger)slot
    form:(uint16_t)form catalog:(uint32_t)catalog presentation:(const PHBattleMember *)presentation
    reason:(NSString **)reason {
    if (_busy || _faulted || !expected || slot >= 6 || !NSThread.isMainThread) {
        if (reason) *reason = @"原生戰鬥操作已停止或正在執行";
        return PHBattleMutationUncertain;
    }
    if (![self canMutateState:expected reason:reason]) return PHBattleMutationRejected;
    PHBattleFrame frame = {expected->identity.header, expected->identity.player, expected->identity.epoch, true, true, expected->policy, false};
    PHBattleState before = {};
    if (!CheckCode(frame.header, reason) || !ReadLive(&before, frame, reason) ||
        PHBattleStateGate(&before) != PHBattleGateReady || !PHBattleSameIdentity(&expected->identity, &before.identity) ||
        !PHBattleSameTeamView(expected, &before) ||
        expected->catalog != before.catalog || expected->catalogCount != before.catalogCount ||
        !PHBattleSameSource(&expected->members[slot], &before.members[slot]) ||
        expected->members[slot].formID != before.members[slot].formID ||
        expected->members[slot].catalogID != before.members[slot].catalogID ||
        before.members[slot].sourceSlot < 0 || before.members[slot].sourceSlot > 5 || before.members[slot].scriptSlot > 0 ||
        before.members[slot].temporaryID || before.members[slot].temporaryTurns ||
        !CatalogValid(catalog, &before) || (form && !CatalogValid(form, &before)) ||
        !PHMemoryHasProtection(frame.header + PHBattlePRNGRVA, 4, VM_PROT_READ | VM_PROT_WRITE, VM_PROT_EXECUTE)) {
        if (reason && !*reason) *reason = @"執行前的戰鬥身分或狀態已變更，已取消操作";
        return PHBattleMutationRejected;
    }
    _busy = YES;
    BOOL mutated = NO;
    uint16_t charge = 0;
    NSString *failure = nil;
    BOOL success = Perform(&before, slot, form, catalog, presentation, before.members[slot].charge, YES,
                           &mutated, &charge, &failure);
    uint32_t audit = UINT32_MAX;
    success &= PHReadU32(frame.header + PHSaveRVA + PHBattleAuditOffset, &audit) && !(audit & ~before.auditFlags);
    if (success) {
        _busy = NO;
        NSLog(@"[PADCheaper] Battle member %lu -> #%u, charge %u; native checks passed", (unsigned long)slot + 1, catalog, charge);
        return PHBattleMutationApplied;
    }
    if (!mutated) {
        _busy = NO;
        if (reason) *reason = failure ?: @"替換在寫入前被取消";
        return PHBattleMutationRejected;
    }
    PHBattleState current = {};
    BOOL canRollback = ReadLive(&current, frame, NULL) && CanReadNative(&current) &&
        PHBattleSameIdentity(&before.identity, &current.identity) &&
        PHBattleSameTeamView(&before, &current) &&
        PHBattleSameSource(&before.members[slot], &current.members[slot]) &&
        (current.members[slot].formID == form || current.members[slot].formID == before.members[slot].formID);
    BOOL rollbackMutation = NO;
    BOOL restored = canRollback && Perform(&current, slot, before.members[slot].formID, before.members[slot].catalogID,
        &before.members[slot], before.members[slot].charge, NO, &rollbackMutation, &charge, NULL);
    PHBattleState rolledBack = {};
    restored = restored && ReadLive(&rolledBack, frame, NULL) && StoredTeamsUnchanged(&before, &rolledBack);
    _busy = NO;
    _faulted = !restored;
    if (_faulted) _faultIdentity = before.identity;
    if (reason) *reason = restored ? @"替換未通過校驗；已還原原有形態與技能充能" :
                                     @"原生操作未能確認還原，已停止後續寫入；請複製診斷";
    NSLog(@"[PADCheaper] Battle mutation failed; rollback %@", restored ? @"verified" : @"unconfirmed");
    return restored ? PHBattleMutationRolledBack : PHBattleMutationUncertain;
}
@end

id<PHBattleEngine> PHCreateBattleEngine(void) { return [PHBattleNative new]; }

[[maybe_unused]] static NSDictionary * _Nullable PHReadNativeCatalogDeltaFromHeader(
    uintptr_t header,
    const uint8_t * _Nullable bundledMask,
    size_t bundledMaskBytes,
    NSArray<NSNumber *> * _Nullable refreshNumbers) {
    if (!header || !CheckCode(header, NULL)) return nil;
    const uintptr_t save = header + PHSaveRVA;
    auto readView = [&](ph_native_catalog::MemoryView &view) -> bool {
        uint32_t rawCatVer = 0, rawSkillVer = 0, cardCount = 0, skillCount = 0;
        uintptr_t cardsPtr = 0, cardPoolObj = 0, skillsPtr = 0, skillPoolObj = 0;
        if (!PHReadU32(save + PHBattleCatalogVersionOffset, &rawCatVer) ||
            !PHReadU32(save + PHBattleCatalogCountOffset, &cardCount) ||
            !PHReadPointer(save + PHBattleCatalogPointerOffset, &cardsPtr) ||
            !PHReadPointer(save + PHBattleCardPoolOffset, &cardPoolObj) ||
            !PHReadU32(save + PHBattleSkillVersionOffset, &rawSkillVer) ||
            !PHReadU32(save + PHBattleSkillCountOffset, &skillCount) ||
            !PHReadPointer(save + PHBattleSkillPointerOffset, &skillsPtr) ||
            !PHReadPointer(save + PHBattleSkillPoolOffset, &skillPoolObj)) return false;
        const int32_t catVer = static_cast<int32_t>(rawCatVer);
        const int32_t skillVer = static_cast<int32_t>(rawSkillVer);
        if (catVer < 0 || skillVer < 0 || !cardCount || cardCount > ph_native_catalog::kMaxCatalogCount ||
            !skillCount || skillCount > ph_native_catalog::kMaxSkillCount ||
            !cardsPtr || !cardPoolObj || !skillsPtr || !skillPoolObj ||
            (cardsPtr & 3u) || (skillsPtr & 3u) || (cardPoolObj & 7u) || (skillPoolObj & 7u)) return false;
        uint32_t cardPoolUsed = 0, skillPoolUsed = 0;
        uintptr_t cardPoolBuf = 0, skillPoolBuf = 0;
        if (!PHReadU32(cardPoolObj, &cardPoolUsed) || !PHReadPointer(cardPoolObj + 16, &cardPoolBuf) ||
            !PHReadU32(skillPoolObj, &skillPoolUsed) || !PHReadPointer(skillPoolObj + 16, &skillPoolBuf)) return false;
        if (!cardPoolUsed || cardPoolUsed > ph_native_catalog::kMaxPoolBytes || !cardPoolBuf ||
            !skillPoolUsed || skillPoolUsed > ph_native_catalog::kMaxPoolBytes || !skillPoolBuf) return false;
        const size_t cardBytes = static_cast<size_t>(cardCount) * ph_native_catalog::kCardStride;
        const size_t skillBytes = static_cast<size_t>(skillCount) * ph_native_catalog::kSkillStride;
        if (cardsPtr > UINTPTR_MAX - cardBytes || cardPoolBuf > UINTPTR_MAX - cardPoolUsed ||
            skillsPtr > UINTPTR_MAX - skillBytes || skillPoolBuf > UINTPTR_MAX - skillPoolUsed) return false;
        if (!PHMemoryHasProtection(cardsPtr, cardBytes, VM_PROT_READ, VM_PROT_EXECUTE) ||
            !PHMemoryHasProtection(cardPoolBuf, cardPoolUsed, VM_PROT_READ, VM_PROT_EXECUTE) ||
            !PHMemoryHasProtection(skillsPtr, skillBytes, VM_PROT_READ, VM_PROT_EXECUTE) ||
            !PHMemoryHasProtection(skillPoolBuf, skillPoolUsed, VM_PROT_READ, VM_PROT_EXECUTE)) return false;
        view.catalogVersion = catVer;
        view.skillVersion = skillVer;
        view.cards = reinterpret_cast<const uint8_t *>(cardsPtr);
        view.cardCount = cardCount;
        view.cardPool = reinterpret_cast<const char *>(cardPoolBuf);
        view.cardPoolBytes = cardPoolUsed;
        view.skills = reinterpret_cast<const uint8_t *>(skillsPtr);
        view.skillCount = skillCount;
        view.skillPool = reinterpret_cast<const char *>(skillPoolBuf);
        view.skillPoolBytes = skillPoolUsed;
        return true;
    };

    ph_native_catalog::MemoryView before{};
    if (!readView(before)) return nil;

    std::vector<uint16_t> refresh;
    refresh.reserve(refreshNumbers.count);
    for (NSNumber *num in refreshNumbers) {
        if (![num isKindOfClass:NSNumber.class]) continue;
        const long long v = num.longLongValue;
        if (v > 0 && v <= 65435) refresh.push_back(static_cast<uint16_t>(v));
    }
    std::sort(refresh.begin(), refresh.end());
    refresh.erase(std::unique(refresh.begin(), refresh.end()), refresh.end());

    // Hash cache key (versions + refresh list + bundledMask size) so repeated
    // editor opens in the same session skip rescanning native memory.
    uint64_t keyHash = UINT64_C(14695981039346656037);
    auto mix = [&](uint64_t v) {
        for (unsigned i = 0; i < 8; ++i) {
            keyHash ^= static_cast<uint8_t>(v >> (8 * i));
            keyHash *= UINT64_C(1099511628211);
        }
    };
    mix(static_cast<uint64_t>(before.catalogVersion));
    mix(static_cast<uint64_t>(before.skillVersion));
    mix(static_cast<uint64_t>(before.cardCount));
    mix(static_cast<uint64_t>(before.skillCount));
    mix(static_cast<uint64_t>(bundledMask ? bundledMaskBytes : 0));
    for (uint16_t id : refresh) mix(id);

    static NSLock *cacheLock = [NSLock new];
    static uint64_t cachedKey = 0;
    static NSDictionary *cachedPayload = nil;
    [cacheLock lock];
    if (cachedKey == keyHash && cachedPayload) {
        NSDictionary *hit = cachedPayload;
        [cacheLock unlock];
        return hit;
    }
    [cacheLock unlock];

    ph_native_catalog::Query query{};
    query.bundledMask = bundledMask;
    query.bundledMaskBytes = bundledMaskBytes;
    query.refreshNumbers = refresh.empty() ? nullptr : refresh.data();
    query.refreshCount = refresh.size();

    ph_native_catalog::Delta delta{};
    if (!ph_native_catalog::DecodeDelta(before, query, delta)) return nil;

    // Confirm pointers and versions stayed stable throughout the read.
    ph_native_catalog::MemoryView after{};
    if (!readView(after) || after.catalogVersion != before.catalogVersion || after.skillVersion != before.skillVersion ||
        after.cards != before.cards || after.cardCount != before.cardCount ||
        after.cardPool != before.cardPool || after.cardPoolBytes != before.cardPoolBytes ||
        after.skills != before.skills || after.skillCount != before.skillCount ||
        after.skillPool != before.skillPool || after.skillPoolBytes != before.skillPoolBytes) {
        return nil;
    }

    if (delta.cards.empty()) return nil;

    auto toNSString = [](const std::string &s) -> NSString * {
        NSString *ns = [[NSString alloc] initWithBytes:s.data() length:s.size() encoding:NSUTF8StringEncoding];
        return ns ?: @"";
    };
    auto intArray = [](const std::vector<int> &values) -> NSArray<NSNumber *> * {
        NSMutableArray<NSNumber *> *arr = [NSMutableArray arrayWithCapacity:values.size()];
        for (int v : values) [arr addObject:@(v)];
        return arr;
    };
    auto i32Array = [](const std::vector<int32_t> &values) -> NSArray<NSNumber *> * {
        NSMutableArray<NSNumber *> *arr = [NSMutableArray arrayWithCapacity:values.size()];
        for (int32_t v : values) [arr addObject:@(v)];
        return arr;
    };

    NSMutableArray *editorCards = [NSMutableArray arrayWithCapacity:delta.cards.size()];
    NSMutableArray *teamCards = [NSMutableArray arrayWithCapacity:delta.cards.size()];
    for (const auto &c : delta.cards) {
        NSString *name = toNSString(c.name);
        if (!name.length) continue;
        [editorCards addObject:@[
            @(c.id), name, intArray(c.attrs), @(c.editorMaxLevel), @(c.maxSkill),
            intArray(c.awakenings), intArray(c.superAwakenings), @(c.syncAwakening),
            @(c.canAssist), @(c.latentSlots), toNSString(c.aliases)
        ]];
        NSMutableArray *henshin = [NSMutableArray arrayWithCapacity:c.henshinTo.size()];
        for (uint16_t target : c.henshinTo) [henshin addObject:@(target)];
        [teamCards addObject:@[
            @(c.id), intArray(c.types), @(c.baseMaxLevel), @(c.limitBreakIncr),
            @[@(c.hpMin), @(c.hpMax), @(static_cast<double>(c.hpScale))],
            @[@(c.atkMin), @(c.atkMax), @(static_cast<double>(c.atkScale))],
            @[@(c.rcvMin), @(c.rcvMax), @(static_cast<double>(c.rcvScale))],
            @(c.leaderSkillId), henshin, @(c.rarity), @(c.collabId), @(c.activeSkillId)
        ]];
    }
    if (!editorCards.count) return nil;

    NSMutableArray *leaderSkills = [NSMutableArray arrayWithCapacity:delta.leaderSkills.size()];
    for (const auto &s : delta.leaderSkills) {
        [leaderSkills addObject:@[@(s.id), @(s.type), i32Array(s.params)]];
    }
    NSMutableArray *activeSkills = [NSMutableArray arrayWithCapacity:delta.activeSkills.size()];
    for (const auto &s : delta.activeSkills) {
        [activeSkills addObject:@[
            @(s.id), @(s.type), i32Array(s.params), @(s.maxLevel), @(s.initialCooldown),
            toNSString(s.name), toNSString(s.description)
        ]];
    }

    NSDictionary *payload = @{
        @"schema": @1,
        @"source": @"native-memory",
        @"region": @"ja",
        @"numbering": @"encyclopedia",
        @"catalogVersion": @(delta.catalogVersion),
        @"skillVersion": @(delta.skillVersion),
        @"totalNativeCards": @(delta.totalNativeCards),
        @"truncated": @(delta.truncated),
        @"cards": editorCards,
        @"teamCards": teamCards,
        @"skills": leaderSkills,
        @"activeSkills": activeSkills
    };

    [cacheLock lock];
    cachedKey = keyHash;
    cachedPayload = payload;
    [cacheLock unlock];
    return payload;
}

NSDictionary * _Nullable PHReadNativeCatalogDelta(
    const uint8_t * _Nullable bundledMask,
    size_t bundledMaskBytes,
    NSArray<NSNumber *> * _Nullable refreshNumbers) {
#ifdef PH_BATTLE_NATIVE_TESTS
    (void)bundledMask; (void)bundledMaskBytes; (void)refreshNumbers;
    return nil;
#else
    const struct mach_header_64 *header = PHResolveGuestHeader();
    if (!header) return nil;
    return PHReadNativeCatalogDeltaFromHeader(reinterpret_cast<uintptr_t>(header),
                                              bundledMask, bundledMaskBytes, refreshNumbers);
#endif
}
