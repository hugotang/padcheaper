// Only the explicit solo Auto entry creates an attempt. All temporary writes
// and their readbacks run on the same native frame, before starting a skill.
bool SameSkillReadiness(const NativeSkillReadiness &a, const NativeSkillReadiness &b) {
    return a.baseSkill == b.baseSkill && a.assistSkill == b.assistSkill &&
        a.baseCooldown == b.baseCooldown && a.totalCooldown == b.totalCooldown;
}

bool SkillStagesCurrent(const PHOrbSkillMember &member) {
    return member.skillStage[0] == member.cachedSkillStage[0] &&
        (!member.assistCatalogID || member.skillStage[1] == member.cachedSkillStage[1]);
}

bool CheckSkillChargeSetter(uintptr_t header) {
    if (!PHMemoryHasProtection(header + PHBattlePRNGRVA, 4, VM_PROT_READ | VM_PROT_WRITE, VM_PROT_EXECUTE)) return false;
    for (const auto &guard : PHBattleTextGuards) {
        if (guard.rva != PHBattleSet16RVA) continue;
        uint8_t bytes[sizeof(guard.bytes)];
        return PHAddressIsGuestCode(header + guard.rva, reinterpret_cast<const mach_header_64 *>(header)) &&
            PHReadMemory(header + guard.rva, bytes, sizeof(bytes)) && !std::memcmp(bytes, guard.bytes, sizeof(bytes));
    }
    return false;
}

struct SoloCooldownAttempt {
    PHNativeOrbEngine *engine;
    NSMutableDictionary *trace = [@{@"applied":@NO, @"restored":@YES, @"selectionRestored":@YES} mutableCopy];
    PHBattleIdentity entry{};
    PHBattleMemberIdentity caster{};
    ObservationTables tables{};
    uintptr_t address = 0;
    unsigned slot = 0;
    uint32_t skillIDs[2]{};
    uint32_t key1 = 0, key2 = 0, team = 0, sourceSlot = 0, wave = 0, moves = 0;
    uint32_t originalCharge = 0, originalCopy = 0, targetCharge = 0, refreshCharge = 0;
    uint32_t originalSelection = 0, pendingSelection = 0;
    bool selectionWritten = false, nativeStartCalled = false;

    // Rollback must still be able to identify the idle caster when a partial
    // charge write prevents a full automation read.
    bool sameIdleCaster() const {
        PHBattleMemberIdentity current{};
        uint32_t first = 0, second = 0, currentTeam = 0, source = 0, phase = 0, floor = 0, serial = 0, state = 0;
        uint8_t flags = 0, busy = 0;
        return ConfirmOrbEntryIdentity(entry) &&
            PHReadU32(entry.header + PHBattleKey1RVA, &first) && first == key1 &&
            PHReadU32(entry.header + PHBattleKey2RVA, &second) && second == key2 &&
            Decode(entry.impl + PHBattlePhaseOffset, key1, key2, 0x766cfc6du, phase) && phase == 2 &&
            Decode(entry.impl + PHBattleWaveOffset, key1, key2, 0x766cfc6du, floor) && floor == wave &&
            PHReadU32(entry.impl + PHOrbMoveSerialOffset, &serial) && serial == moves &&
            PHReadU8(entry.impl + PHBattleTeamBusyOffset, &busy) && !(busy & 8u) &&
            PHReadU32(entry.impl + PHBattleCurrentTeamOffset, &currentTeam) && currentTeam == team &&
            PHReadU8(address, &flags) && (flags & 1u) &&
            PHReadU32(address + PHOrbSkillMemberStateOffset, &state) && !state &&
            SmallProtected(address + PHBattleSourceSlotOffset, key1, key2, 5, source) && source == sourceSlot &&
            PHReadBattleMemberIdentity(address, key1, key2, current) && PHBattleSameMemberIdentity(&caster, &current);
    }

    bool readPair(uint32_t &charge, uint32_t &copy) const {
        return sameIdleCaster() && ReadSkillCharge(address, key1, key2, charge, copy) && ConfirmOrbEntryIdentity(entry);
    }

    bool matches(uint32_t charge, uint32_t copy) const {
        uint32_t actual = 0, recorded = 0;
        return readPair(actual, recorded) && actual == charge && recorded == copy;
    }

    bool sameTables() const {
        ObservationTables current{};
        return ReadObservationTables(entry.header, current) && current.skills == tables.skills &&
            current.skillCount == tables.skillCount && current.catalog == tables.catalog &&
            current.catalogCount == tables.catalogCount && current.catalogRecords == tables.catalogRecords;
    }

    bool capture(const PHOrbSnapshot &live, unsigned position) {
        entry = live.identity;
        wave = live.wave; moves = live.moves; slot = position;
        address = entry.impl + PHBattleMemberOffset + slot * PHBattleMemberStride;
        const auto &member = live.automation.members[slot];
        originalSelection = member.selection;
        // Both can-use and the native ID getters index the skill table, even
        // on a low-charge refusal before the stage cache is refreshed.
        if (!ReadObservationTables(entry.header, tables) ||
            !PHMemoryHasProtection(tables.skills, size_t(tables.skillCount) * sizeof(SkillDiagnosticRecord), VM_PROT_READ, VM_PROT_EXECUTE) ||
            !PHReadU32(entry.header + PHBattleKey1RVA, &key1) || !PHReadU32(entry.header + PHBattleKey2RVA, &key2) ||
            !PHReadU32(entry.impl + PHBattleCurrentTeamOffset, &team) ||
            !SmallProtected(address + PHBattleSourceSlotOffset, key1, key2, 5, sourceSlot) ||
            !PHReadBattleMemberIdentity(address, key1, key2, caster) || caster.currentCatalogID != member.nativeCatalogIDs[0] ||
            caster.sourceBodyID != member.sourceCatalogIDs[0] || caster.sourceAssistID != member.sourceCatalogIDs[1] ||
            caster.effectiveAssistID != member.assistCatalogID || caster.temporaryFormID != member.temporaryID ||
            caster.temporaryTurns != member.temporaryTurns || !readPair(originalCharge, originalCopy) ||
            originalCharge != member.charge || originalCopy < originalCharge || originalCopy > 9999) return false;
        // Bound both roots and every evolving child before the native code
        // indexes them. The getters must later report the authoritative IDs.
        for (unsigned i = 0; i < (member.assistCatalogID ? 2u : 1u); ++i) {
            uintptr_t parameter = 0;
            uint32_t root = 0;
            uint16_t catalogCD = 0;
            bool cdKnown = false;
            if (!ObservationCard(tables, member.nativeCatalogIDs[i], parameter) ||
                !ObservationSkill(tables, parameter, member.skillStage[i], member.skillLevel[i],
                    root, skillIDs[i], catalogCD, cdKnown)) return false;
        }
        trace[@"originalCharge"] = @(originalCharge);
        trace[@"originalCopy"] = @(originalCopy);
        return true;
    }

    // Can-use checks the cached CD *before* it synchronizes the two derived
    // stages. Resolve a stale stage from the live skill table, then require
    // the native getters to agree after the refresh. A previous observation
    // or a skill ID supplied by the rule cannot establish the current CD.
    bool plan(PHOrbSnapshot &checked, const PHBattleDungeonMemberRules &rules, PHOrbSkillSource source,
              NativeSkillReadiness &readiness) {
        const auto &member = checked.automation.members[slot];
        if (unsigned(readiness.baseSkill) >= tables.skillCount || unsigned(readiness.assistSkill) >= tables.skillCount) return false;
        if (!SkillStagesCurrent(member)) {
            [engine observeBattle:&checked];
            const auto &observed = checked.observation.members[slot];
            if (checked.observation.status != PHOrbObservationReady || !observed.active ||
                !observed.thresholdsKnown || !observed.skillKnown[0] || !observed.skillKnown[1] ||
                checked.observation.dungeonFlags != rules.flags || observed.charge != originalCharge ||
                std::memcmp(observed.catalogIDs, member.nativeCatalogIDs, sizeof(observed.catalogIDs)) ||
                std::memcmp(observed.stage, member.skillStage, sizeof(observed.stage))) return false;
            refreshCharge = member.assistCatalogID ? readiness.baseCooldown : readiness.totalCooldown;
            readiness = {int32_t(observed.skillIDs[0]), int32_t(observed.skillIDs[1]),
                         observed.bodyCooldown, observed.totalCooldown};
        }
        const bool assist = source == PHOrbSkillAssist;
        const uint32_t threshold = assist ? readiness.totalCooldown : readiness.baseCooldown;
        targetCharge = std::max(originalCharge, threshold);
        trace[@"bodySkill"] = @(readiness.baseSkill);
        trace[@"assistSkill"] = @(readiness.assistSkill);
        trace[@"bodyCooldown"] = @(readiness.baseCooldown);
        trace[@"totalCooldown"] = @(readiness.totalCooldown);
        trace[@"targetCharge"] = @(targetCharge);
        if (refreshCharge > targetCharge) trace[@"stageRefreshCharge"] = @(refreshCharge);
        return unsigned(readiness.baseSkill) == skillIDs[0] && unsigned(readiness.assistSkill) == skillIDs[1] &&
            targetCharge <= 9999 && refreshCharge <= 9999;
    }

    bool writeCopy(uint32_t copy) const {
        const uint32_t encoded = copy ^ SkillChargeCopyMask;
        return PHWriteData(address + PHBattleChargeShadowOffset, &encoded, sizeof(encoded));
    }

    // Only increases are written. Zero denotes a field we never touched or
    // have already recovered. Each check (including a cache refresh) owns its
    // writes separately, starting immediately before the corresponding call.
    struct ChargeWrites {
        uint32_t charge = 0, copy = 0;
    };

    bool restore(ChargeWrites &writes) const {
        uint32_t actual = 0, recorded = 0;
        if (!readPair(actual, recorded)) return false;
        if (writes.charge && actual == writes.charge) {
            @try {
                [engine nativeSetSkillCharge:uint16_t(originalCharge) member:address header:entry.header];
            } @catch (...) {
                return false;
            }
            if (!readPair(actual, recorded) || actual == writes.charge) return false;
        }
        writes.charge = 0;
        // A game-side copy change must not strand the supplied charge or be
        // overwritten by a retry. A new charge can keep its original copy
        // only when that copy still covers the actual value.
        if (recorded == originalCopy) return actual == originalCharge;
        if (!writes.copy || recorded != writes.copy) {
            writes.copy = 0;
            return false;
        }
        if (actual > originalCopy || !writeCopy(originalCopy) || !matches(actual, originalCopy)) return false;
        writes.copy = 0;
        return actual == originalCharge;
    }

    template<class Recheck>
    bool checkAt(uint32_t target, PHOrbSnapshot &checked, const NativeSkillReadiness &expected,
                 Recheck &recheck, BOOL &available, NSString **reason) {
        const bool supply = target > originalCharge;
        if (supply && !CheckSkillChargeSetter(entry.header)) {
            if (reason) *reason = @"單人技能充能函式校驗不符，已停止";
            return false;
        }
        if (!matches(originalCharge, originalCopy) || !sameTables()) {
            if (reason) *reason = @"單人技能檢查前充能、副本或技能表已改變，已停止";
            return false;
        }
        // A legitimate assist clamp can leave the copy higher than actual
        // charge. Raise the copy first and restore it last, preserving that gap.
        const uint32_t copy = std::max(originalCopy, target);
        ChargeWrites writes;
        bool clean = true;
        @try {
            if (supply) {
                trace[@"restored"] = @NO;
                if (copy != originalCopy) {
                    writes.copy = copy;
                    if (!writeCopy(copy) || !matches(originalCharge, copy)) {
                        if (reason) *reason = @"暫時充能副本的寫入或讀回失敗，已停止";
                        return false;
                    }
                }
                writes.charge = target;
                [engine nativeSetSkillCharge:uint16_t(target) member:address header:entry.header];
                if (!matches(target, copy)) {
                    if (reason) *reason = @"暫時充能的寫入或讀回失敗，已停止";
                    return false;
                }
                trace[@"applied"] = @YES;
                checked.automation.members[slot].charge = uint16_t(target);
            }
            if (!recheck(@"單人技能判定前盤面、隊員或充能已改變")) return false;
            available = [engine nativeCanUseGame:entry.game member:address selector:-1 header:entry.header];
            trace[@"nativeCanUseResult"] = @(available);
            if (!recheck(@"單人技能判定後狀態已改變，已停止")) return false;
            NativeSkillReadiness current{};
            if (![engine nativeSkillReadiness:&current member:address header:entry.header] ||
                !SameSkillReadiness(expected, current) || !SkillStagesCurrent(checked.automation.members[slot]) ||
                !matches(target, copy)) {
                if (reason) *reason = @"技能階段、ID 或冷卻與判定前不符，已停止";
                return false;
            }
        } @finally {
            if (supply) {
                checked.automation.members[slot].charge = uint16_t(originalCharge);
                clean = restore(writes);
                const bool restored = clean || restore(writes);
                trace[@"restored"] = @(restored);
                if (!clean && reason) *reason = restored ? @"已重試還原充能，本次停止施放" : @"無法確認原充能與副本已還原，已停止";
            }
        }
        return clean && recheck(@"核對原充能後盤面或隊員已改變，已停止");
    }

    bool restoreSelection() const {
        uint32_t current = 0;
        const uintptr_t field = address + PHOrbSkillOverrideOffset;
        if (!sameIdleCaster() || !PHReadU32(field, &current) || !ConfirmOrbEntryIdentity(entry)) return false;
        if (current == originalSelection) return true;
        return current == pendingSelection && PHWriteData(field, &originalSelection, sizeof(originalSelection)) &&
            PHReadU32(field, &current) && current == originalSelection;
    }
};
