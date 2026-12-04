// Included inside PHOrbNative's anonymous namespace. No native getters/writes.
bool CheckAssistRecoveryCode(uintptr_t header) {
    if (!CheckObservationCode(header)) return false;
    for (const auto &guard : PHOrbAssistRecoveryTextGuards) {
        uint8_t bytes[64];
        if (!PHAddressIsGuestCode(header + guard.rva, reinterpret_cast<const mach_header_64 *>(header)) ||
            !PHReadMemory(header + guard.rva, bytes, sizeof(bytes)) || std::memcmp(bytes, guard.bytes, sizeof(bytes))) return false;
    }
    return true;
}

bool CheckUnmatchableRecoveryCode(uintptr_t header) {
    if (!CheckAssistRecoveryCode(header) || !PHOrbUnmatchableRecoveryTextGuards[0].rva) return false;
    for (const auto &guard : PHOrbUnmatchableRecoveryTextGuards) {
        uint8_t bytes[64];
        if (!PHAddressIsGuestCode(header + guard.rva, reinterpret_cast<const mach_header_64 *>(header)) ||
            !PHReadMemory(header + guard.rva, bytes, sizeof(bytes)) || std::memcmp(bytes, guard.bytes, sizeof(bytes))) return false;
    }
    return true;
}

#include "PHOrbHealingNative.inc"
#include "PHOrbAttackNative.inc"
#include "PHOrbAssistLeader.inc"

bool CollectAssistRecovery(const PHOrbSnapshot &state, uint32_t key1, uint32_t key2,
    PHOrbAssistRecoveryState &out, bool unmatchable = false) {
    std::memset(&out, 0, sizeof(out));
    const uintptr_t impl = state.identity.impl;
    uint16_t duration = 0; uint32_t queueCount = 0, dispatchMode = 0; uintptr_t queue = 0;
    ObservationTables tables{}; PHBattleDungeonMemberRules rules{};
    if (!PHReadU16(impl + (unmatchable ? PHOrbUnmatchableDurationOffset : PHOrbObservationAssistVoidOffset), &duration) || !PHReadBattleDungeonMemberRules(state.identity.impl, rules) ||
        !PHReadU32(impl + PHOrbAssistRecoveryDispatchOffset, &dispatchMode) || dispatchMode == 525190 ||
        !PHReadU32(impl + PHOrbAssistRecoveryQueueCountOffset, &queueCount) || queueCount != 0 ||
        !PHReadPointer(impl + PHOrbAssistRecoveryQueueOffset, &queue) || queue ||
        !ReadObservationCatalog(state.identity.header, tables) || !state.automation.statusKnown) return false;
    const int turns = int16_t(uint16_t(duration << 6)) / 64;
    if (turns < 0) return false;
    if (unmatchable) {
        uint32_t colors = 0;
        if (!state.unmatchableKnown || turns != state.unmatchableTurns ||
            !Decode(impl + PHOrbUnmatchableColorsOffset, key1, key2, 0x6a875a8bu, colors) ||
            (turns ? colors : 0) != state.board.unmatchableColors) return false;
    }
    const auto weight = unmatchable ? ObservationTPAWeight : ObservationLWeight;
    out.turns = uint16_t(turns); out.fresh = (duration & 0x400u) != 0; out.dungeonFlags = rules.flags;
    uintptr_t parameters[6]{}, profiles[6]{};
    unsigned profilesKnown=0;
    // One profile pointer per member/pass, shared by leader providers, heart
    // and output awakenings, and latents. Reading it inside each consumer can
    // absorb a mid-capture mutation and make both collections look identical.
    for (unsigned slot=0;slot<6;++slot)
        if (PHReadPointer(impl+PHBattleMemberOffset+slot*PHBattleMemberStride+PHOrbObservationProfileOffset,&profiles[slot]))
            profilesKnown|=1u<<slot;
    unsigned heartCounts[6]{}, teamRCVCounts[6]{};
    const bool attackCodeKnown=!unmatchable && CheckAttackCode(state.identity.header);
    uint8_t dynamic[24]{};
    const bool grantsKnown = PHReadMemory(impl + PHOrbObservationAwakeningGrantsOffset, dynamic, sizeof(dynamic));
    bool dynamicL = false;
    for (unsigned group = 0; grantsKnown && group < 2; ++group)
        for (unsigned i = 0; i < 6; ++i) dynamicL |= weight(dynamic[group * 12 + 4 + i]) != 0;
    if (!unmatchable) {
        out.turnEndTickKnown = true; // The policy guards include 0x100607898.
        out.heartFourKnown = grantsKnown;
        out.attackAwakeningsKnown=grantsKnown;
        for (unsigned group = 0; grantsKnown && group < 2; ++group)
            for (unsigned i = 0; i < 6; ++i)
                if (dynamic[group * 12 + 4 + i]) {
                    out.attackAwakeningsKnown=false;
                    if (dynamic[group * 12 + 4 + i] == 29 || dynamic[group * 12 + 4 + i] == 104) out.heartFourKnown=false;
                }
        CollectAssistLeaderGoals(state,key1,key2,out,profiles,profilesKnown,attackCodeKnown);
    }
    for (unsigned slot = 0; slot < 6; ++slot) {
        const auto &member = state.automation.members[slot];
        const uintptr_t address = impl + PHBattleMemberOffset + slot * PHBattleMemberStride;
        out.numbers[slot] = member.number; out.sourceAssists[slot] = member.sourceCatalogIDs[1];
        out.activeAssists[slot] = member.assistCatalogID; out.assistStates[slot] = member.assistState;
        out.temporaryIDs[slot] = member.temporaryID; out.temporaryTurns[slot] = member.temporaryTurns;
        uint8_t active = 0;
        if (!PHReadU8(address, &active)) return false;
        uint16_t &block = out.blockers[slot];
        if (active != 1) { block = PHOrbLInactive; continue; }
        if (!member.temporaryTurns && member.sourceCatalogIDs[1] && PHBattleAssistIsRetained(member.assistState))
            out.retainedAssists |= 1u << slot;
        if (member.bound) block |= PHOrbLBound;
        if (state.automation.playerEffects & PHOrbPlayerAwokenBind) block |= PHOrbLAwokenBind;
        if (PHBattleDungeonDisables(&rules, PHBattleDungeonAwakeningsDisabled)) block |= PHOrbLAwakeningsDisabled;
        if (PHBattleDungeonDisables(&rules, PHBattleDungeonLatentsDisabled)) block |= PHOrbLLatentsDisabled;
        uintptr_t parameter = 0, actual = 0; const uintptr_t profile=profiles[slot]; uint32_t id = 0;
        const bool cardKnown = PHReadU32(address + PHBattleCatalogIDOffset, &id) && ObservationCard(tables, id, parameter) &&
            PHReadPointer(address + PHBattleCardParamOffset, &actual) && actual == parameter;
        const bool profileKnown = (profilesKnown&(1u<<slot))!=0;
        if (cardKnown) parameters[slot]=parameter;
        uint16_t attackShapes[6]{};
        if (!unmatchable && !(block & (PHOrbLBound | PHOrbLAwokenBind | PHOrbLAwakeningsDisabled))) {
            if (!cardKnown || !profileKnown ||
                !ObservationAwakenings(address,parameter,profile,tables,member,key1,key2,heartCounts[slot],
                    +[](unsigned a){ return a == 29 ? 1u : a == 104 ? 2u : 0u; },&teamRCVCounts[slot],
                    +[](unsigned a){ return unsigned(a==47); },attackShapes)) {
                out.heartFourKnown=false; out.attackAwakeningsKnown=false;
            }
            else if (heartCounts[slot]) out.heartFourProviders |= uint8_t(1u << slot);
        }
        if (!profileKnown || !ObservationLatents(profile, out.latents[slot], unmatchable ? 41 : 48))
            block |= PHOrbLUnknownLatents;
        else if (!out.latents[slot]) block |= PHOrbLNoLatent;
        unsigned count = 0;
        if (!cardKnown || !ObservationAwakenings(address, parameter, profile, tables, member, key1, key2, count, weight) || !grantsKnown)
            block |= PHOrbLUnknownAwakenings;
        else if (dynamicL) block |= PHOrbLDynamicAwakenings;
        else if (!count) block |= PHOrbLNoAwakening;
        else out.awakenings[slot] = uint8_t(count);
        if (!cardKnown || !ObservationAttributes(address, parameter, out.colors[slot])) {
            block |= PHOrbLUnknownAttributes; out.attackAwakeningsKnown=false;
        }
        if (!unmatchable) for (unsigned c=0;c<5;++c) {
            const unsigned fours=out.attackFour[c]+((out.colors[slot]&(1u<<c)) ? attackShapes[0] : 0);
            const unsigned columns=out.attackColumn[c]+((out.colors[slot]&(1u<<c)) ? attackShapes[c+1] : 0);
            if (fours>255 || columns>255) out.attackAwakeningsKnown=false;
            else { out.attackFour[c]=uint8_t(fours); out.attackColumn[c]=uint8_t(columns); }
        }
        const unsigned definitive = PHOrbLInactive | PHOrbLBound | PHOrbLAwokenBind | PHOrbLAwakeningsDisabled |
            PHOrbLLatentsDisabled | PHOrbLNoLatent | PHOrbLNoAwakening;
        if (block && !(block & definitive)) out.unknownMembers |= 1u << slot;
        if (block) continue;
        for (unsigned color = 0; color < 5; ++color) if (out.colors[slot] & (1u << color)) {
            out.perColor[color] += out.awakenings[slot]; out.providers[color] |= 1u << slot;
        }
    }
    if (!unmatchable) {
        if (state.multiplayer.kind!=PHOrbMultiplayerFour)
            CollectHealingBaseline(state,key1,key2,tables,parameters,heartCounts,teamRCVCounts,out);
        if (attackCodeKnown) CollectAttackRoster(state,key1,key2,tables,parameters,profiles,profilesKnown,out);
    }
    out.valid = true;
    return true;
}

bool ReadAssistRecoveryFields(PHOrbSnapshot &state, bool unmatchable = false, bool smartOnce = false) {
    auto &result = unmatchable ? state.unmatchableRecovery : state.assistRecovery;
    result = {};
    if (!state.valid || !state.present || !state.automation.valid || state.automation.busy ||
        state.phase != 2 || state.boardTransition || (!state.settled && !state.dragged) || !PHInputIsQuiet(&state.input) ||
        !PHOrbSmartPlanningMode(&state) ||
        (state.multiplayer.kind!=PHOrbMultiplayerNone && (!smartOnce || unmatchable || !PHOrbMultiplayerWindow(&state)))) return false;
    PHOrbSnapshot first = state, second = state;
    first.automation = {}; second.automation = {};
    first.automation.window = second.automation.window = true;
    const uintptr_t header = state.identity.header, impl = state.identity.impl;
    uint32_t key1 = 0, key2 = 0, lastKey1 = 0, lastKey2 = 0, phase = 0, wave = 0, moves = 0;
    uintptr_t dragged = 0;
    ObservationTables tables{}, lastTables{};
    if (!ConfirmOrbEntryIdentity(state.identity) ||
        !PHReadU32(header + PHBattleKey1RVA, &key1) || !PHReadU32(header + PHBattleKey2RVA, &key2) ||
        !ReadObservationCatalog(header, tables) ||
        !ReadAutomationFields(first) || first.automation.busy || !PHOrbSameAutomationExceptWindow(&state, &first) ||
        !CollectAssistRecovery(first, key1, key2, first.assistRecovery, unmatchable) ||
        !ReadAutomationFields(second) || second.automation.busy || !PHOrbSameAutomation(&first, &second) ||
        !CollectAssistRecovery(second, key1, key2, second.assistRecovery, unmatchable) ||
        !PHOrbSameAssistRecovery(&first.assistRecovery, &second.assistRecovery) ||
        !ReadObservationCatalog(header, lastTables) || tables.catalog != lastTables.catalog ||
        tables.catalogCount != lastTables.catalogCount || tables.catalogRecords != lastTables.catalogRecords ||
        !ConfirmOrbEntryIdentity(state.identity) ||
        !PHReadU32(header + PHBattleKey1RVA, &lastKey1) || lastKey1 != key1 ||
        !PHReadU32(header + PHBattleKey2RVA, &lastKey2) || lastKey2 != key2 ||
        !Decode(impl + PHBattlePhaseOffset, key1, key2, 0x766cfc6du, phase) || phase != state.phase ||
        !Decode(impl + PHBattleWaveOffset, key1, key2, 0x766cfc6du, wave) || wave != state.wave ||
        !PHReadU32(impl + PHOrbMoveSerialOffset, &moves) || moves != state.moves ||
        !PHReadPointer(impl + PHBattleDragPointerOffset, &dragged) || dragged != state.dragged) return false;
    result = first.assistRecovery;
    return true;
}
