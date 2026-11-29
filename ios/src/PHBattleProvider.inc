// Included inside PHBattleNative's private namespace. A native script with
// events may share its empty parameter records only after every entry has
// been checked for #party commands. Account-owned records are never written.
struct ProviderContext {
    uintptr_t program, pool, runner;
    uint32_t sourceLength;
    uint32_t events[PHBattleEventCount];
    uint16_t eventCount;
};
struct ProviderLease {
    bool active;
    uint8_t parameter;
    uint64_t token;
    PHBattleMember original;
    PHBattleProfile previous, installed;
};
struct BattleProvider {
    PHBattleIdentity identity;
    ProviderContext context;
    std::vector<uint8_t> bytecode;
    bool allocatedProgram;
    ProviderLease leases[6];
};

static uint16_t Profile16(const PHBattleProfile &p, size_t offset) {
    return static_cast<uint16_t>(p.bytes[offset] | (p.bytes[offset + 1] << 8));
}

static BOOL ReadCardInfo(uint16_t id, const PHBattleState *state, PHBattleCardInfo *info) {
    if (!CatalogValid(id, state)) return NO;
    uintptr_t record = state->catalog + id * PHBattleCatalogStride;
    uint16_t baseLevel = 0, limit = 0, flags = 0, superCount = 0;
    uint32_t skill = 0;
    *info = {};
    info->catalogID = id;
    if (!PHReadU16(record + 20, &baseLevel) || !baseLevel || baseLevel > 120 ||
        !PHReadU16(record + 832, &limit) || !PHReadU16(record + 826, &flags) || !(flags & 2u) ||
        !PHReadU32(record + 84, &skill) || skill > 500000 || !PHReadU16(record + 782, &superCount) ||
        superCount > sizeof(info->supers) || !PHReadU16(record + 788, &info->syncAwakening)) return NO;
    info->maxLevel = static_cast<int16_t>(limit) > 0 ? 120 : baseLevel;
    info->maxSkillLevel = 1;
    info->canAssist = (flags & 1u) != 0;
    info->latentSlots = (flags & 0x20u) ? 8 : 6;
    if (skill) {
        uintptr_t table = 0;
        if (!PHReadPointer(state->identity.header + PHSaveRVA + PHBattleSkillPointerOffset, &table) || !table ||
            table > UINTPTR_MAX - static_cast<uintptr_t>(skill) * 52u - 52u ||
            !PHReadU16(table + skill * 52u + 14, &info->maxSkillLevel) ||
            !info->maxSkillLevel || info->maxSkillLevel > 999) return NO;
    }
    for (unsigned i = 0; i < 10; ++i) {
        uint16_t raw = 0;
        if (!PHReadU16(record + 748 + i * 2, &raw)) return NO;
        int awakening = static_cast<int16_t>(raw);
        if (awakening >= 116 && awakening <= 120) awakening -= 94;
        if (awakening < 1) break;
        info->awakeningCount++;
    }
    info->superCount = static_cast<uint8_t>(superCount);
    if (superCount) {
        uintptr_t object = 0, pool = 0;
        uint32_t offset = 0;
        if (!PHReadPointer(state->identity.header + PHSaveRVA + PHBattleCardPoolOffset, &object) || !object ||
            object > UINTPTR_MAX - 24 || !PHReadPointer(object + 16, &pool) || !pool ||
            !PHReadU32(record + 784, &offset) || pool > UINTPTR_MAX - offset - superCount ||
            !PHReadMemory(pool + offset, info->supers, superCount)) return NO;
        for (unsigned i = 0; i < superCount; ++i) if (!info->supers[i]) return NO;
    }
    return YES;
}

static BOOL PrepareProfile(const PHBattleLoadout *loadout, const PHBattleState *state,
                           PHBattleProfile *profile, NSString **reason) {
    PHBattleCardInfo body = {}, assist = {};
    uint16_t bodyID = 0, assistID = 0;
    if (!loadout || !state || !PHBattleCatalogIDForNumber(loadout->bodyNumber, &bodyID) ||
        !ReadCardInfo(bodyID, state, &body)) {
        if (reason) *reason = @"本體編號或遊戲內角色資料尚未就緒";
        return NO;
    }
    if (loadout->assistNumber && (!PHBattleCatalogIDForNumber(loadout->assistNumber, &assistID) ||
        assistID > INT16_MAX || !ReadCardInfo(assistID, state, &assist) || !assist.canAssist)) {
        if (reason) *reason = @"武裝編號無效，或該角色不能作為繼承武裝";
        return NO;
    }
    if (!PHBattleBuildProfile(loadout, &body, loadout->assistNumber ? &assist : nullptr, profile)) {
        if (reason) *reason = @"等級、技能等級、加值、覺醒或潛覺超出該角色的可用範圍";
        return NO;
    }
    return YES;
}

static BOOL ReadProviderContext(uintptr_t header, ProviderContext *context) {
    *context = {};
    uintptr_t address = header + PHBattleScriptRVA;
    if (!PHMemoryHasProtection(address, 18120, VM_PROT_READ | VM_PROT_WRITE, VM_PROT_EXECUTE) ||
        !PHReadU32(address, &context->sourceLength) || !PHReadPointer(address + 8, &context->program) ||
        !PHReadPointer(address + 16, &context->pool) ||
        !PHReadPointer(address + PHBattleScriptRunnerOffset, &context->runner)) return NO;
    uint8_t events[PHBattleEventCount * 8];
    if (!PHReadMemory(address + PHBattleScriptEventsOffset, events, sizeof(events))) return NO;
    for (unsigned i = 0; i < PHBattleEventCount; ++i) {
        std::memcpy(&context->events[i], events + i * 8, sizeof(uint32_t));
        context->eventCount += context->events[i] != UINT32_MAX;
    }
    return YES;
}

static BOOL ReadScriptBytecode(const ProviderContext &context, std::vector<uint8_t> *bytes, NSString **reason) {
    // 0x10058E5AC returns allocation +56; +4 is the requested size and +8
    // the category/tag. The compiler requests float(sourceLength) * 1.5.
    // Read only this proven allocation, never an inferred readable page tail.
    uint32_t allocation[3] = {};
    BOOL valid = context.program >= 56 && context.sourceLength > 0 && context.sourceLength <= 1024u * 1024u &&
        PHReadMemory(context.program - 56, allocation, sizeof(allocation));
    uint32_t magic = allocation[0] & ~0x2000u;
    valid = valid && (magic == 0x494d0001u || magic == 0x4e690001u) && allocation[2] == 0x0400002cu &&
        allocation[1] == static_cast<uint32_t>(static_cast<float>(context.sourceLength) * 1.5f) &&
        allocation[1] > 0 && allocation[1] <= 1024u * 1024u && context.program <= UINTPTR_MAX - allocation[1] &&
        PHMemoryHasProtection(context.program, allocation[1], VM_PROT_READ, VM_PROT_EXECUTE);
    if (valid) {
        bytes->resize(allocation[1]);
        valid = PHReadMemory(context.program, bytes->data(), bytes->size());
    }
    if (!valid && reason) *reason = @"關卡腳本長度或原生記憶體配置未通過檢查，暫不能套用完整隊伍";
    return valid;
}

static BOOL CompatibleContext(uintptr_t header, ProviderContext *context, std::vector<uint8_t> *bytes, NSString **reason) {
    if (!ReadProviderContext(header, context)) {
        if (reason) *reason = @"關卡腳本狀態暫時無法讀取，等待後重試";
        return NO;
    }
    if (context->runner) {
        if (reason) *reason = @"關卡腳本正在執行，等待演出結束後套用完整隊伍";
        return NO;
    }
    if (!context->program && (context->pool || context->sourceLength || context->eventCount)) {
        if (reason) *reason = @"關卡腳本仍在載入或卸載，暫不能套用完整隊伍";
        return NO;
    }
    if (!context->eventCount && !context->sourceLength) return YES;
    if (!ReadScriptBytecode(*context, bytes, reason)) return NO;
    uint32_t offset = 0;
    PHBattleScriptCheck check = PHBattleCheckScript(bytes->data(), bytes->size(), context->events, &offset);
    if (check != PHBattleScriptCompatible) {
        if (reason) *reason = [NSString stringWithFormat:check == PHBattleScriptPartyCommand ?
            @"關卡含原生編隊指令（party，offset %u），保留關卡參數，未套用完整隊伍" :
            @"關卡腳本格式或事件入口未通過檢查（offset %u），未套用完整隊伍", offset];
        return NO;
    }
    return YES;
}

static BOOL ContextMatches(const BattleProvider *provider, uintptr_t header, BOOL idle = YES) {
    ProviderContext live = {};
    if (!provider->context.program || !ReadProviderContext(header, &live) || (idle && live.runner)) return NO;
    BOOL matches = live.program == provider->context.program && live.pool == provider->context.pool &&
                   live.sourceLength == provider->context.sourceLength &&
                   !std::memcmp(live.events, provider->context.events, sizeof(live.events));
    if (matches && !provider->bytecode.empty()) {
        std::vector<uint8_t> current;
        matches = ReadScriptBytecode(live, &current, nullptr) && current == provider->bytecode;
    }
    if (matches && provider->allocatedProgram) {
        uint8_t program[16] = {}, empty[16] = {};
        matches = PHReadMemory(live.program, program, sizeof(program)) && !std::memcmp(program, empty, sizeof(program));
    }
    return matches;
}

static uintptr_t ParameterAddress(uintptr_t header, unsigned index) {
    return header + PHBattleScriptRVA + PHBattleParameterOffset + index * PHBattleProfileSize;
}

static BOOL ProfileOwned(const BattleProvider *provider, const ProviderLease &lease, uintptr_t header) {
    PHBattleProfile live = {};
    return lease.active && ContextMatches(provider, header) &&
        PHReadMemory(ParameterAddress(header, lease.parameter), &live, sizeof(live)) &&
        !std::memcmp(&live, &lease.installed, sizeof(live));
}

static void TagProviderMembers(BattleProvider *provider, PHBattleState *state) {
    if (!provider->context.program) return;
    // The game's native scene cleanup owns any still-attached native allocation.
    // Never free a cached pointer after the battle/context identity changes.
    if (!state->present || state->multiplayerDisabled || !PHBattleIsSinglePlayer(state->mode, state->multiplayer) ||
        !PHBattleSameIdentity(&provider->identity, &state->identity)) { *provider = {}; return; }
    BOOL contextMatches = ContextMatches(provider, state->identity.header, NO);
    for (const ProviderLease &lease : provider->leases) {
        if (!lease.active) continue;
        PHBattleProfile live = {};
        BOOL readable = PHReadMemory(ParameterAddress(state->identity.header, lease.parameter), &live, sizeof(live));
        // Different record contents prove that ownership was lost. A failed
        // read/context check proves only that ownership is not yet confirmed.
        if (readable && std::memcmp(&live, &lease.installed, sizeof(live))) continue;
        auto tag = [&](PHBattleMember *members) {
            int matches = 0, position = -1;
            for (unsigned i = 0; i < 6; ++i) {
                PHBattleMember &m = members[i];
                if (PHBattleSameOrigin(&m, &lease.original) && m.scriptSlot == lease.parameter + 1 &&
                    m.baseID == Profile16(lease.installed, 4) && m.assistID == Profile16(lease.installed, 14)) {
                    ++matches; position = i;
                }
            }
            if (matches == 1) {
                if (contextMatches && readable) members[position].providerToken = lease.token;
                else members[position].providerUncertain = true;
            }
        };
        tag(state->members);
        for (unsigned team = 0; team < state->teamCount; ++team) tag(state->storedMembers[team]);
    }
}

static int FreeParameter(const PHBattleState *state) {
    PHBattleProfile empty = {};
    for (unsigned index = 0; index < PHBattleParameterSlots; ++index) {
        BOOL inUse = ParameterReferenced(state, static_cast<int>(index + 1));
        PHBattleProfile live = {};
        if (!inUse && PHReadMemory(ParameterAddress(state->identity.header, index), &live, sizeof(live)) &&
            !std::memcmp(&live, &empty, sizeof(live))) return static_cast<int>(index);
    }
    return -1;
}

static void ReadProviderDiagnostics(PHBattleState *state) {
    if (!state->present || state->multiplayerDisabled || !PHBattleIsSinglePlayer(state->mode, state->multiplayer)) return;
    ProviderContext context = {};
    state->scriptReadable = ReadProviderContext(state->identity.header, &context);
    if (!state->scriptReadable) return;
    state->scriptProgram = context.program != 0;
    state->scriptRunning = context.runner != 0;
    state->scriptEventCount = context.eventCount;
    state->scriptSourceBytes = context.sourceLength;
    PHBattleProfile empty = {}, live = {};
    for (unsigned i = 0; i < PHBattleParameterSlots; ++i) {
        if (!ParameterReferenced(state, static_cast<int>(i + 1)) &&
            PHReadMemory(ParameterAddress(state->identity.header, i), &live, sizeof(live)) &&
            !std::memcmp(&live, &empty, sizeof(live))) state->parameterEmptyMask |= static_cast<uint16_t>(1u << i);
    }
}

static BOOL ProviderAvailable(const BattleProvider *provider, const PHBattleState *state, NSString **reason) {
    ProviderContext context = {};
    std::vector<uint8_t> bytecode;
    if (!state || !CompatibleContext(state->identity.header, &context, &bytecode, reason)) return NO;
    if (provider->context.program && (!PHBattleSameIdentity(&provider->identity, &state->identity) ||
        !ContextMatches(provider, state->identity.header))) {
        if (reason) *reason = @"既有隊伍的參數來源已變更，暫停完整隊伍寫入";
        return NO;
    }
    if (FreeParameter(state) < 0) {
        if (reason) *reason = @"十個原生編隊參數槽均非空閒，無法再套用隊員";
        return NO;
    }
    if (!context.program) {
        uint32_t key1 = 0, key2 = 0, enemies = 0;
        BOOL available = PHReadU32(state->identity.header + PHBattleKey1RVA, &key1) &&
            PHReadU32(state->identity.header + PHBattleKey2RVA, &key2) &&
            DecodeAt(state->identity.impl + PHBattleEnemyCountOffset, key1, key2, 0x766cfc6du, &enemies) && enemies <= 8;
        for (unsigned i = 0; available && i < enemies; ++i) {
            uint16_t flags = 0;
            available = PHReadU16(state->identity.impl + PHBattleEnemyFlagsOffset + i * PHBattleEnemyStride, &flags) && !(flags & 0x40u);
        }
        if (!available) {
            if (reason) *reason = @"敵人腳本狀態不相容或未通過檢查，未建立完整隊伍參數來源";
            return NO;
        }
    }
    return YES;
}

static void EnsureProvider(BattleProvider *provider, const PHBattleState *state, BOOL *touched) {
    RequireSinglePlayer(state);
    if (provider->context.program) return;
    ProviderContext context = {};
    std::vector<uint8_t> bytecode;
    if (!CompatibleContext(state->identity.header, &context, &bytecode, nullptr)) throw std::runtime_error("Script context changed");
    provider->identity = state->identity;
    provider->context = context;
    provider->bytecode = std::move(bytecode);
    if (context.program) return;
    // Zero is the real compiler's end-of-program opcode (0x100595098).
    // Use the matching native allocator/tag, so native scene cleanup can free
    // this valid, empty bytecode buffer. Do not run the compiler/destructor over
    // the live controller, fabricate a pointer, or create any event entry.
    uintptr_t program = Calls(state->identity.header).allocate(16, 4, 44);
    if (!program) throw std::runtime_error("Native script allocation failed");
    uint8_t contents[16], empty[16] = {};
    if (!PHReadMemory(program, contents, sizeof(contents)) || std::memcmp(contents, empty, sizeof(contents))) {
        Calls(state->identity.header).release(program, 4, 44);
        *provider = {};
        throw std::runtime_error("Empty program initialization failed");
    }
    provider->context.program = program;
    provider->allocatedProgram = true;
    *touched = YES;
    BOOL written = PHWriteData(state->identity.header + PHBattleScriptRVA + 8, &program, sizeof(program));
    uintptr_t live = UINTPTR_MAX;
    BOOL readable = PHReadPointer(state->identity.header + PHBattleScriptRVA + 8, &live);
    if (!written || !readable || live != program || !ContextMatches(provider, state->identity.header)) {
        // Never free a buffer which might still be published in the controller.
        if (readable && !live) {
            Calls(state->identity.header).release(program, 4, 44);
            *provider = {};
            *touched = NO;
        }
        throw std::runtime_error("Empty program publication failed");
    }
}

static BOOL ReleaseIdleProvider(BattleProvider *provider, const PHBattleState *state) {
    if (!SinglePlayerSelectorsMatch(state)) return NO;
    uintptr_t header = state->identity.header;
    for (const ProviderLease &other : provider->leases) if (other.active) return YES;
    if (!provider->context.program) { *provider = {}; return YES; }
    if (!PHBattleSameIdentity(&provider->identity, &state->identity) || !ContextMatches(provider, header)) return NO;
    if (provider->allocatedProgram) {
        for (unsigned i = 0; i < PHBattleParameterSlots; ++i) if (ParameterReferenced(state, static_cast<int>(i + 1))) return YES;
        // Native code may have acquired another, not-yet-bound record. Leave a
        // still-attached program to the native scene cleanup in that case.
        PHBattleProfile record = {}, zero = {};
        for (unsigned i = 0; i < PHBattleParameterSlots; ++i) {
            if (!PHReadMemory(ParameterAddress(header, i), &record, sizeof(record))) return NO;
            if (std::memcmp(&record, &zero, sizeof(record))) return YES;
        }
        uintptr_t empty = 0, program = provider->context.program;
        uintptr_t live = UINTPTR_MAX;
        PHWriteData(header + PHBattleScriptRVA + 8, &empty, sizeof(empty));
        if (!PHReadPointer(header + PHBattleScriptRVA + 8, &live) || live) return NO;
        Calls(header).release(program, 4, 44);
    }
    *provider = {};
    return YES;
}

static BOOL ReturnRecord(BattleProvider *provider, ProviderLease *lease, const PHBattleState *state) {
    if (!SinglePlayerSelectorsMatch(state)) return NO;
    PHBattleProfile live = {};
    uintptr_t address = ParameterAddress(state->identity.header, lease->parameter);
    PHWriteData(address, &lease->previous, sizeof(lease->previous));
    if (!PHReadMemory(address, &live, sizeof(live)) || std::memcmp(&live, &lease->previous, sizeof(live))) return NO;
    lease->active = false;
    return ReleaseIdleProvider(provider, state);
}

static BOOL ReleaseProfile(BattleProvider *provider, ProviderLease *lease, const PHBattleState *state) {
    return ProfileOwned(provider, *lease, state->identity.header) && ReturnRecord(provider, lease, state);
}

struct ProfileLevelContext {
    uint16_t dungeonType = 0, expectedLevel = 0;
};

static BOOL ReadProfileLevelContext(const PHBattleProfile &profile, const PHBattleState &state,
    NSUInteger slot, const PHBattleDungeonMemberRules &rules, BOOL entry, ProfileLevelContext *context) {
    *context = {};
    if (!rules.known || !rules.address || rules.address > UINTPTR_MAX - PHBattleDungeonTypeOffset - sizeof(uint16_t) ||
        !PHReadU16(rules.address + PHBattleDungeonTypeOffset, &context->dungeonType)) return NO;
    context->expectedLevel = Profile16(profile, 6);
    if (context->dungeonType != 11) return YES;
    // 23.6.1 rebuild: dungeon type 11, no temporary form -> derive the
    // effective level from protected member EXP. Support the fresh zero-EXP
    // entry only; the configured level remains in the native profile as cap.
    const auto &member = state.members[slot];
    uint32_t key1 = 0, key2 = 0, experience = UINT32_MAX, baseExperience = 0;
    float exponent = 0;
    const uintptr_t card = state.catalog + Profile16(profile, 4) * PHBattleCatalogStride;
    if (!entry || !state.entryWindow || member.temporaryID || member.temporaryTurns ||
        !PHReadU32(state.identity.header + PHBattleKey1RVA, &key1) ||
        !PHReadU32(state.identity.header + PHBattleKey2RVA, &key2) ||
        !DecodeAt(state.identity.impl + PHBattleMemberOffset + slot * PHBattleMemberStride +
            PHBattleMemberExperienceOffset, key1, key2, 0x6a875a8bu, &experience) || experience ||
        !PHReadU32(card + PHBattleCatalogExperienceOffset, &baseExperience) ||
        !PHReadMemory(card + PHBattleCatalogExperienceCurveOffset, &exponent, sizeof(exponent))) return NO;
    // Native level-2 threshold must be positive. Do not assume every catalog
    // curve rounds to a positive value, or reimplement later level progression.
    const double next = std::pow(1.0 / 98.0, double(exponent)) * double(baseExperience) + 0.5;
    if (!std::isfinite(exponent) || !std::isfinite(next) || next < 1 || next > INT32_MAX) return NO;
    context->expectedLevel = 1;
    return YES;
}

static BOOL ProfileMatchesMember(const PHBattleProfile &profile, const PHBattleMember &member,
                                 const PHBattleDungeonMemberRules &rules, uint16_t expectedLevel) {
    return member.level == expectedLevel && member.skillLevel == Profile16(profile, 8) &&
        !std::memcmp(member.extra, profile.bytes + 24, sizeof(member.extra)) &&
        PHBattleEffectiveAssistMatches(member.assist, profile.bytes + 14, &rules);
}

// Capture differences before rollback replaces the failed member. Use the
// same effective-assist normalization as the gate, including dungeon bans;
// native padding and an unused no-assist skill word are never false alarms.
static NSString *ProfileMismatchDescription(const PHBattleProfile &profile, const PHBattleMember &member,
    const PHBattleDungeonMemberRules &rules, NSUInteger slot, const ProfileLevelContext &level) {
    NSMutableArray<NSString *> *details = [NSMutableArray array];
    if (member.level != level.expectedLevel) [details addObject:[NSString stringWithFormat:
        @"等級 %u→%u（配方 %u、關卡類型 %u）",level.expectedLevel,member.level,Profile16(profile,6),level.dungeonType]];
    if (member.skillLevel != Profile16(profile,8)) [details addObject:[NSString stringWithFormat:
        @"技能等級 %u→%u",Profile16(profile,8),member.skillLevel]];
    const auto differences = [&](const uint8_t *expected, const uint8_t *actual, unsigned start,
        unsigned end, NSString *label) {
        NSMutableArray<NSString *> *bytes = [NSMutableArray array];
        for (unsigned i = start; i < end; ++i) if (expected[i] != actual[i])
            [bytes addObject:[NSString stringWithFormat:@"%u:%02x→%02x",i,expected[i],actual[i]]];
        if (bytes.count) [details addObject:[NSString stringWithFormat:@"%@ [%@]",label,[bytes componentsJoinedByString:@","]]];
    };
    differences(profile.bytes + 24,member.extra,0,3,@"加值");
    differences(profile.bytes + 24,member.extra,3,4,@"覺醒");
    differences(profile.bytes + 24,member.extra,4,12,@"潛覺");
    differences(profile.bytes + 24,member.extra,12,16,@"培養保留欄位");
    differences(profile.bytes + 24,member.extra,16,20,@"超覺醒／同步覺醒");
    uint8_t expected[PHBattleAssistDescriptorSize]{}, actual[PHBattleAssistDescriptorSize];
    std::memcpy(actual,member.assist,sizeof(actual));
    if (PHBattleDungeonDisables(&rules,PHBattleDungeonAssistsDisabled)) expected[PHBattleAssistLevelByte] = 1;
    else std::memcpy(expected,profile.bytes + 14,sizeof(expected));
    PHBattleNormalizeAssistDescriptor(expected); PHBattleNormalizeAssistDescriptor(actual);
    differences(expected,actual,0,2,@"有效武裝編號");
    differences(expected,actual,2,3,@"有效武裝覺醒／加值");
    differences(expected,actual,3,4,@"有效武裝等級");
    differences(expected,actual,4,6,@"有效武裝技能等級");
    differences(expected,actual,6,7,@"有效武裝變體");
    return [NSString stringWithFormat:@"套用後的培養或有效武裝欄位不符：位置 %lu（預期→實際）；%@；關卡限制 0x%02x",
        (unsigned long)slot + 1,[details componentsJoinedByString:@"；"],rules.flags];
}

static PHBattleMutationResult MutateProfile(BattleProvider *provider, uint64_t *nextToken,
    const PHBattleState *expected, NSUInteger slot, const PHBattleLoadout *loadout,
    const PHBattleMember *original, PHBattleMember *output, NSString **reason, BOOL entry = NO) {
    PHBattleFrame frame = {expected->identity.header, expected->identity.player, expected->identity.epoch, true, true, expected->policy, false};
    PHBattleState before = {};
    if (!CheckCode(frame.header, reason) || !ReadLive(&before, frame, reason)) return PHBattleMutationRejected;
    TagProviderMembers(provider, &before);
    const PHBattleMember &old = before.members[slot];
    // Immediate entry rollback may follow a new audit flag from our failed
    // operation. Restore owned sources while keeping that flag in the game.
    BOOL phaseAllowed = entry && original ? before.entryWindow && CanReadNative(&before) &&
        before.hpMatches && before.digestKnown && before.digestMatches :
        (entry ? PHBattleEntryGate(&before) : PHBattleStateGate(&before)) == PHBattleGateReady;
    if (!SinglePlayerSelectorsMatch(&before) || !phaseAllowed ||
        !PHBattleSameIdentity(&expected->identity, &before.identity) || !PHBattleSameTeamView(expected, &before) ||
        expected->catalog != before.catalog || expected->catalogCount != before.catalogCount ||
        !PHBattleSameSource(&expected->members[slot], &old) || expected->members[slot].formID != old.formID ||
        expected->members[slot].catalogID != old.catalogID || expected->members[slot].providerToken != old.providerToken ||
        old.sourceSlot < 0 || old.sourceSlot > 5 || old.temporaryID || old.temporaryTurns ||
        !PHMemoryHasProtection(frame.header + PHBattlePRNGRVA, 4, VM_PROT_READ | VM_PROT_WRITE, VM_PROT_EXECUTE)) {
        if (reason) *reason = @"執行前的戰鬥或隊員已變更，已取消操作";
        return PHBattleMutationRejected;
    }
    ProviderLease *lease = nullptr;
    PHBattleProfile profile = {};
    int parameter = -1;
    PHBattleDungeonMemberRules dungeonRules{};
    ProfileLevelContext levelContext{};
    if (loadout) {
        if (!PHReadBattleDungeonMemberRules(before.identity.impl, dungeonRules) || !dungeonRules.address) {
            if (reason) *reason = @"關卡武裝限制尚未確認，未套用隊伍";
            return PHBattleMutationRejected;
        }
        if (old.scriptSlot > 0 || old.providerToken || old.rebindToken || !PrepareProfile(loadout, &before, &profile, reason) ||
            !ProviderAvailable(provider, &before, reason)) return PHBattleMutationRejected;
        if (!ReadProfileLevelContext(profile,before,slot,dungeonRules,entry,&levelContext) ||
            (levelContext.dungeonType == 11 && old.level != 1)) {
            if (reason) *reason = @"關卡等級規則無法確認；特殊等級僅支援首次入場、Lv.1 且場內經驗為零時套隊";
            return PHBattleMutationRejected;
        }
        for (ProviderLease &candidate : provider->leases) if (!candidate.active) { lease = &candidate; break; }
        parameter = FreeParameter(&before);
        if (!lease || parameter < 0) return PHBattleMutationRejected;
    } else {
        uint64_t token = old.providerToken ? old.providerToken : old.rebindToken;
        for (ProviderLease &candidate : provider->leases) if (candidate.active && candidate.token == token) { lease = &candidate; break; }
        if (!lease) {
            if (reason) *reason = @"目前隊員的套用記錄未能確認，保留原始還原記錄";
            return PHBattleMutationRejected;
        }
        if (!original || !PHBattleSameSource(&lease->original, original) || original->formID != lease->original.formID ||
            original->catalogID != lease->original.catalogID) {
            if (reason) *reason = @"原始隊員與還原記錄不符，未寫入";
            return PHBattleMutationRejected;
        }
        if (!ProfileOwned(provider, *lease, frame.header)) {
            if (reason) *reason = @"已套用的原生參數未能確認，保留原始還原記錄";
            return PHBattleMutationRejected;
        }
    }
    uintptr_t address = before.identity.impl + PHBattleMemberOffset + slot * PHBattleMemberStride;
    BOOL changed = NO, touched = NO, bound = NO;
    uint16_t charge = 0;
    PHBattleState after = {};
    PHBattleMember wanted = loadout ? old : *original;
    NSString *failure = nil;
    try {
        @try {
            if (loadout) {
                EnsureProvider(provider, &before, &touched);
                // EnsureProvider does not move the inline lease array.
                *lease = {};
                lease->parameter = static_cast<uint8_t>(parameter);
                lease->original = old;
                lease->installed = profile;
                lease->token = ++*nextToken;
                if (!PHReadMemory(ParameterAddress(frame.header, parameter), &lease->previous, sizeof(lease->previous)))
                    throw std::runtime_error("Parameter snapshot failed");
                touched = YES;
                lease->active = true;
                RequireWrite(ParameterAddress(frame.header, parameter), &profile, sizeof(profile));
                if (!ProfileOwned(provider, *lease, frame.header)) throw std::runtime_error("Parameter publication failed");
                wanted.scriptSlot = static_cast<int8_t>(parameter + 1);
                wanted.baseID = Profile16(profile, 4);
                wanted.assistID = Profile16(profile, 14);
                wanted.formID = 0;
                wanted.catalogID = wanted.baseID;
            }
            RequireSinglePlayer(&before);
            touched = YES;
            bound = YES;
            Calls(frame.header).setByte(address + PHBattleScriptSlotOffset, static_cast<uint8_t>(wanted.scriptSlot));
            BOOL success = Perform(&before, slot, wanted.formID, wanted.catalogID, loadout ? nullptr : original,
                old.charge, YES, &changed, &charge, &failure, &wanted, entry);
            uint32_t audit = UINT32_MAX;
            success = success && ReadLive(&after, frame, &failure) &&
                PHReadU32(frame.header + PHSaveRVA + PHBattleAuditOffset, &audit) && !(audit & ~before.auditFlags);
            if (success && loadout) {
                PHBattleDungeonMemberRules liveRules{};
                ProfileLevelContext liveLevel{};
                success = PHReadBattleDungeonMemberRules(after.identity.impl, liveRules) &&
                    PHBattleSameDungeonMemberRules(&dungeonRules, &liveRules) &&
                    ReadProfileLevelContext(profile,after,slot,liveRules,entry,&liveLevel) &&
                    liveLevel.dungeonType == levelContext.dungeonType && liveLevel.expectedLevel == levelContext.expectedLevel;
                if (!success) failure = @"套用期間關卡等級或武裝限制已改變或無法確認";
            }
            if (success && !(loadout ? ProfileMatchesMember(profile, after.members[slot], dungeonRules,levelContext.expectedLevel) :
                 after.members[slot].level == original->level && after.members[slot].skillLevel == original->skillLevel &&
                 !std::memcmp(after.members[slot].extra, original->extra, sizeof(original->extra)) &&
                 !std::memcmp(after.members[slot].assist, original->assist, 7))) {
                const PHBattleMember &m = after.members[slot];
                failure = loadout ? ProfileMismatchDescription(profile,m,dungeonRules,slot,levelContext) : [NSString stringWithFormat:
                    @"還原培養不符：Lv %u→%u、技能等級 %u→%u、加值／覺醒／潛覺 %@、武裝 %@",
                    original->level, m.level, original->skillLevel, m.skillLevel,
                    std::memcmp(m.extra, original->extra, sizeof(m.extra)) ? @"不同" : @"相同",
                    std::memcmp(m.assist, original->assist, 7) ? @"不同" : @"相同"];
                success = NO;
            }
            if (success) {
                if (loadout) {
                    TagProviderMembers(provider, &after);
                    if (after.members[slot].providerToken != lease->token) throw std::runtime_error("Provider ownership lost");
                    *output = after.members[slot];
                } else if (!ReleaseProfile(provider, lease, &after)) {
                    if (reason) *reason = @"隊員已重建，但參數釋放未能確認；停止後續寫入";
                    return PHBattleMutationUncertain;
                }
                return PHBattleMutationApplied;
            }
        } @catch (NSException *exception) { failure = exception.name; }
    } catch (const std::exception &error) { failure = [NSString stringWithUTF8String:error.what()]; }
      catch (...) { failure = @"原生操作發生未知例外"; }
    if (!touched) {
        if (reason) *reason = @"完整隊伍設定在寫入前被取消";
        return PHBattleMutationRejected;
    }
    BOOL restored = NO;
    try {
        @try {
            PHBattleState current = {};
            // No native member has been bound yet. A failed/partial record
            // write is ours to return while the idle context and source match;
            // it must not strand an otherwise untouched team in a fault state.
            if (loadout && !bound && ReadLive(&current, frame, nullptr) && SinglePlayerSelectorsMatch(&current) &&
                PHBattleSameIdentity(&before.identity, &current.identity) &&
                PHBattleSameSource(&old, &current.members[slot]) && ContextMatches(provider, frame.header)) {
                BOOL referenced = ParameterReferenced(&current, parameter + 1);
                restored = !referenced && (lease->active ? ReturnRecord(provider, lease, &current) :
                                                           ReleaseIdleProvider(provider, &current));
            }
            if (bound && ReadLive(&current, frame, nullptr, &before, slot) && CanReadNative(&current) &&
                PHBattleSameIdentity(&before.identity, &current.identity) &&
                PHBattleSameTeamView(&before, &current) && PHBattleSameOrigin(&current.members[slot], &old) &&
                ProfileOwned(provider, *lease, frame.header)) {
                Calls(frame.header).setByte(address + PHBattleScriptSlotOffset, static_cast<uint8_t>(old.scriptSlot));
                restored = Perform(&current, slot, old.formID, old.catalogID, &old, old.charge, NO,
                    &changed, &charge, nullptr, &old, entry) && ReadLive(&after, frame, nullptr) &&
                    StoredTeamsUnchanged(&before, &after);
                if (restored && loadout) restored = ReleaseProfile(provider, lease, &after);
                if (restored && !loadout) {
                    TagProviderMembers(provider, &after);
                    restored = after.members[slot].providerToken == lease->token;
                }
            }
        } @catch (NSException *exception) { (void)exception; }
    } catch (...) { restored = NO; }
    if (reason) *reason = [NSString stringWithFormat:@"%@；%@", failure ?: @"設定未通過原生校驗",
        restored ? @"本次操作已回復，可重試還原" : @"未能確認回復，已停止後續寫入；請複製診斷"];
    return restored ? PHBattleMutationRolledBack : PHBattleMutationUncertain;
}
