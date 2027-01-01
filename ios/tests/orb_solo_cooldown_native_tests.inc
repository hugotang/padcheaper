// Use the ordinary skill engine's can-use, source selection and phase-22 receipts.
// The native setter changes only the protected word. The production code owns
// the independent bookkeeping copy and must restore both before native start.
static uint32_t FixtureCharge(uintptr_t member) {
    uint32_t value = UINT32_MAX;
    Check(SmallProtected(member + PHBattleChargeOffset, 17, 42, UINT16_MAX, value), "valid protected skill charge");
    return value;
}
static uint32_t FixtureChargeCopy(uintptr_t member) {
    return Load<uint32_t>(reinterpret_cast<uint8_t *>(member + PHBattleChargeShadowOffset)) ^ 0x68fb65ceu;
}

enum class CooldownFault {
    None, IgnoreCharge, IgnoreRestore, ThrowOnCharge, ThrowOnRestore, ThrowOnCheck, ReuseAddress,
    ChangeCD, ChangeCopyBeforeWrite, ChangeCopyOnCheck, ChangeChargeOnCheck, ChangeCopyAfterSelection, ChangeIDOnRestore,
    ChangeStageOnRestore, LoseTableOnCharge
};

@interface SoloCooldownEngine : FixtureSkillEngine {
@public
    std::vector<uint16_t> chargeWrites;
    uint32_t chargeAtCheck, chargeAtStart, copyAtStart;
    int32_t refreshedBodyCooldown;
    CooldownFault fault;
}
@end
@implementation SoloCooldownEngine
- (void)nativeSetSkillCharge:(uint16_t)charge member:(uintptr_t)member header:(uintptr_t)header {
    if (!chargeWriteMember || member != chargeWriteMember || header != Header) {
        Check(false,"only the selected solo caster can change charge");
        return;
    }
    chargeWrites.push_back(charge);
    const bool first = chargeWrites.size() == 1;
    if ((first && fault == CooldownFault::IgnoreCharge) || (!first && fault == CooldownFault::IgnoreRestore)) {
        fault = CooldownFault::None;
        return;
    }
    if (!first && fault == CooldownFault::ThrowOnRestore) {
        fault = CooldownFault::None;
        @throw @"transient native restoration failure";
    }
    Protected(member + PHBattleChargeOffset, charge, 0x6a875a8b);
    if (first && fault == CooldownFault::ThrowOnCharge) @throw @"native setter failed after changing charge";
    if (first && fault == CooldownFault::LoseTableOnCharge) Put<uintptr_t>(Header + PHSaveRVA + PHBattleSkillPointerOffset,0);
    if (!first && fault == CooldownFault::ChangeIDOnRestore) ++readinessFixture.assistSkill;
    if (!first && fault == CooldownFault::ChangeStageOnRestore) Put<uint8_t>(member + 1291,1);
}
- (BOOL)nativeSkillReadiness:(NativeSkillReadiness *)out member:(uintptr_t)member header:(uintptr_t)header {
    const BOOL known = [super nativeSkillReadiness:out member:member header:header];
    if (readinessCalls == 1 && fault == CooldownFault::ChangeCopyBeforeWrite)
        Put<uint32_t>(member + PHBattleChargeShadowOffset,4u ^ 0x68fb65ceu);
    if (readinessCalls == 3 && fault == CooldownFault::ChangeCopyAfterSelection)
        Put<uint32_t>(member + PHBattleChargeShadowOffset,6u ^ 0x68fb65ceu);
    return known;
}
- (BOOL)nativeCanUseGame:(uintptr_t)game member:(uintptr_t)member selector:(int)selector header:(uintptr_t)header {
    chargeAtCheck = FixtureCharge(member);
    // The native gate sees the cached threshold before refreshing the stage.
    if (refreshedBodyCooldown && chargeAtCheck >= unsigned(readinessFixture.baseCooldown)) {
        Put<uint8_t>(member + 1290,1);
        readinessFixture.baseSkill = 67884;
        readinessFixture.totalCooldown += refreshedBodyCooldown - readinessFixture.baseCooldown;
        readinessFixture.baseCooldown = refreshedBodyCooldown;
        refreshedBodyCooldown = 0;
    }
    const BOOL available = [super nativeCanUseGame:game member:member selector:selector header:header];
    if (!chargeWrites.empty()) {
        if (fault == CooldownFault::ThrowOnCheck) @throw @"native condition check failed";
        if (fault == CooldownFault::ChangeCD) ++readinessFixture.baseCooldown;
        if (fault == CooldownFault::ReuseAddress) Put<uint8_t>(header + PHBattleEntryHashRVA,2);
        if (fault == CooldownFault::ChangeCopyOnCheck) Put<uint32_t>(member + PHBattleChargeShadowOffset,7u ^ 0x68fb65ceu);
        if (fault == CooldownFault::ChangeChargeOnCheck) Protected(member + PHBattleChargeOffset,2,0x6a875a8b);
    }
    return available;
}
- (void)nativeStartGame:(uintptr_t)game member:(uintptr_t)member header:(uintptr_t)header {
    chargeAtStart = FixtureCharge(member);
    copyAtStart = FixtureChargeCopy(member);
    [super nativeStartGame:game member:member header:header];
}
@end

static SoloCooldownEngine *SoloCooldownFixture(unsigned slot = 2, unsigned charge = 1) {
    SkillFixture();
    SetLeader(slot,14512,14730); // JP #14512 uses catalog row 14612.
    chargeWriteMember = Impl + PHBattleMemberOffset + slot * PHBattleMemberStride;
    Protected(chargeWriteMember + PHBattleSourceSlotOffset,slot,0x6a875a8b);
    const uintptr_t body = Load<uintptr_t>(reinterpret_cast<uint8_t *>(chargeWriteMember + PHBattleCardParamOffset));
    const auto bodyID = Load<uint32_t>(reinterpret_cast<uint8_t *>(body));
    Put<uint16_t>(chargeWriteMember + PHBattleBaseIDOffset,uint16_t(bodyID));
    Put<uint32_t>(body + PHOrbSkillFamilyOffset,bodyID);
    // Synthetic unrelated assist with a 32-bit skill ID and a higher threshold.
    const uintptr_t equip = reinterpret_cast<uintptr_t>(catalogBytes.data()) + 300 * PHBattleCatalogStride;
    Put<uint32_t>(equip,300); Put<uint32_t>(equip + PHOrbSkillFamilyOffset,300);
    Put<uint16_t>(chargeWriteMember + PHBattleAssistIDOffset,300);
    Put<uint16_t>(chargeWriteMember + PHBattleEffectiveAssistOffset,300);
    Protected(chargeWriteMember + PHBattleAssistStateOffset,172,0x6a875a8b);
    Put<uint32_t>(body + 84,67884); Put<uint16_t>(chargeWriteMember + 1298,1);
    Put<uint32_t>(equip + 84,66859);
    Put<uint8_t>(chargeWriteMember + PHBattleEffectiveAssistOffset + PHBattleAssistSkillLevelByte,1);
    SetSkillRecord(67884,0,{}); ObservationSetCooldown(67884,1,4,0);
    SetSkillRecord(66859,0,{}); ObservationSetCooldown(66859,1,14,0);
    Protected(Impl + PHOrbObservationCooldownOffset,0,0x766cfc6d);
    Put<uint16_t>(Impl + PHBattleAwakeningStateOffset,3);
    ObservationSetCharge(slot,charge);
    readinessFixture = {67884,66859,4,18};
    return [SoloCooldownEngine new];
}

static SoloCooldownEngine *EvolvingCooldownFixture(uint16_t previous, uint16_t current) {
    auto engine = SoloCooldownFixture();
    const uintptr_t body = Load<uintptr_t>(reinterpret_cast<uint8_t *>(chargeWriteMember + PHBattleCardParamOffset));
    // A synthetic type-232 root uses its level-adjusted CD at stage zero and
    // the second child's base CD at stage one. The assist contributes 14.
    Put<uint32_t>(body + 84,67076); Put<uint16_t>(chargeWriteMember + 1298,5);
    SetSkillRecord(67076,232,{67077,67884}); ObservationSetCooldown(67076,5,previous + 4,-1);
    SetSkillRecord(67077,0,{}); ObservationSetCooldown(67077,1,previous,0);
    SetSkillRecord(67884,0,{}); ObservationSetCooldown(67884,5,current,-1);
    Put<uint8_t>(chargeWriteMember + PHBattleEffectiveAssistOffset + PHBattleAssistSkillLevelByte,2);
    SetSkillRecord(66859,0,{}); ObservationSetCooldown(66859,5,15,-1);
    Protected(chargeWriteMember + 344,1,0x6a875a8b);
    readinessFixture = {67077,66859,previous,previous + 14};
    engine->refreshedBodyCooldown = current;
    return engine;
}

static void CooldownRestorationTests() {
    const PHOrbSkillRequest body{PHOrbSkillBody,67884}, assist{PHOrbSkillAssist,66859};
    PHOrbSnapshot state{};
    NSDictionary *trace = nil;
    for (auto fault : {CooldownFault::ChangeCopyBeforeWrite, CooldownFault::ChangeCopyOnCheck}) {
        auto engine = SoloCooldownFixture();
        engine->fault = fault;
        Check([engine readAutomation:&state frame:Frame() reason:nil],"capture before an independent copy update");
        Check([engine soloSkillIgnoringCooldown:2 request:body expected:&state frame:Frame() probe:NO diagnostics:&trace reason:nil]
            == PHOrbSkillRejected && !skillStartCalls && FixtureCharge(chargeWriteMember) == 1,
            "an external copy change always prevents start without retaining the supplied body charge");
        if (fault == CooldownFault::ChangeCopyBeforeWrite) {
            Check(engine->chargeWrites.empty() && !writes && FixtureChargeCopy(chargeWriteMember) == 4 &&
                [trace[@"restored"] isEqual:@YES],"a matching target written by the game before apply is never rolled back");
        } else {
            Check(engine->chargeWrites == std::vector<uint16_t>{4,1} && writes == 1 && FixtureChargeCopy(chargeWriteMember) == 7 &&
                [trace[@"restored"] isEqual:@NO],"restore our charge but preserve a newer copy during can-use");
        }
    }
    for (unsigned copy : {1u,3u}) {
        auto engine = SoloCooldownFixture();
        engine->fault = CooldownFault::ChangeChargeOnCheck;
        Put<uint32_t>(chargeWriteMember + PHBattleChargeShadowOffset,copy ^ 0x68fb65ceu);
        Check([engine readAutomation:&state frame:Frame() reason:nil],"capture before an independent protected charge update");
        Check([engine soloSkillIgnoringCooldown:2 request:body expected:&state frame:Frame() probe:NO diagnostics:&trace reason:nil]
            == PHOrbSkillRejected && !skillStartCalls && FixtureCharge(chargeWriteMember) == 2 &&
            FixtureChargeCopy(chargeWriteMember) == (copy >= 2 ? copy : 4u) && engine->chargeWrites == std::vector<uint16_t>{4} &&
            [trace[@"restored"] isEqual:@NO],"restore only our copy when it can still cover the new game-side charge");
    }
    for (auto fault : {CooldownFault::ChangeIDOnRestore, CooldownFault::ChangeStageOnRestore}) for (bool available : {false,true}) {
        auto engine = SoloCooldownFixture(5,5);
        engine->fault = fault;
        skillAvailable = available;
        Check([engine readAutomation:&state frame:Frame() reason:nil],"capture before a late assist update");
        Check([engine soloSkillIgnoringCooldown:5 request:assist expected:&state frame:Frame() probe:YES diagnostics:&trace reason:nil]
            == PHOrbSkillRejected && !skillStartCalls && engine->chargeWrites == std::vector<uint16_t>{18,5} &&
            FixtureCharge(chargeWriteMember) == 5 && FixtureChargeCopy(chargeWriteMember) == 5 && writes == 2 &&
            [trace[@"selectionRestored"] isEqual:@YES] &&
            Load<uint32_t>(reinterpret_cast<uint8_t *>(chargeWriteMember + PHOrbSkillOverrideOffset)) == UINT32_MAX,
            "both positive and negative probes verify the ID and stage after restoration without writing a selection");
    }
    {
        auto engine = SoloCooldownFixture(5,5);
        engine->fault = CooldownFault::ChangeCopyAfterSelection;
        Check([engine readAutomation:&state frame:Frame() reason:nil],"capture before a copy update after selection");
        Check([engine soloSkillIgnoringCooldown:5 request:assist expected:&state frame:Frame() probe:NO diagnostics:&trace reason:nil]
            == PHOrbSkillRejected && !skillStartCalls && FixtureCharge(chargeWriteMember) == 5 && FixtureChargeCopy(chargeWriteMember) == 6 &&
            writes == 4 && [trace[@"selectionRestored"] isEqual:@YES] &&
            Load<uint32_t>(reinterpret_cast<uint8_t *>(chargeWriteMember + PHOrbSkillOverrideOffset)) == UINT32_MAX,
            "an independent copy update does not prevent restoring our own selection");
    }
    for (auto fault : {CooldownFault::ThrowOnCharge, CooldownFault::ThrowOnCheck, CooldownFault::ThrowOnRestore,
                       CooldownFault::IgnoreRestore, CooldownFault::LoseTableOnCharge}) {
        auto engine = SoloCooldownFixture();
        engine->fault = fault;
        Check([engine readAutomation:&state frame:Frame() reason:nil],"capture before a setter or native condition failure");
        const bool retry = fault == CooldownFault::ThrowOnRestore || fault == CooldownFault::IgnoreRestore;
        Check([engine soloSkillIgnoringCooldown:2 request:body expected:&state frame:Frame() probe:NO diagnostics:&trace reason:nil]
            == PHOrbSkillRejected && !skillStartCalls && engine->chargeWrites.size() == (retry ? 3u : 2u) &&
            FixtureCharge(chargeWriteMember) == 1 && FixtureChargeCopy(chargeWriteMember) == 1 &&
            [trace[@"restored"] isEqual:@YES] && [trace[@"nativeStartCalled"] isEqual:@NO],
            "exceptions, a lost table and a failed first restore recover the original pair and cancel the cast");
        if (fault == CooldownFault::LoseTableOnCharge) Check(canUseCalls == 1 && readinessCalls == 1,
            "only the initial check runs before losing the skill table");
    }
}

static void CooldownEvolvedSourceTests() {
    const PHOrbSkillRequest body{PHOrbSkillBody,67884}, assist{PHOrbSkillAssist,66859};
    const PHOrbSkillRequest preferBody{PHOrbSkillBodyOrAssist,body.skill};
    struct SourceCase { PHOrbSkillRequest request; bool sameFamily; PHOrbSkillResult result; uint32_t skill; };
    const SourceCase cases[] = {
        {{PHOrbSkillAutomatic,0},false,PHOrbSkillStarted,assist.skill},
        {{PHOrbSkillAutomatic,assist.skill},false,PHOrbSkillStarted,assist.skill},
        {{PHOrbSkillAutomatic,body.skill},false,PHOrbSkillUnavailable,0},
        {assist,false,PHOrbSkillStarted,assist.skill},
        {preferBody,false,PHOrbSkillAssistFallbackStarted,assist.skill},
        {preferBody,true,PHOrbSkillStarted,body.skill},
        {body,true,PHOrbSkillStarted,body.skill},
        {body,false,PHOrbSkillUnavailable,0},
        {{PHOrbSkillBodyOrAssist,assist.skill},false,PHOrbSkillUnavailable,0}
    };
    for (const auto &test : cases) {
        auto engine = EvolvingCooldownFixture(24,4);
        ObservationSetCharge(2,18); // The new total is already covered by the real charge.
        if (test.sameFamily) {
            const uintptr_t equip = reinterpret_cast<uintptr_t>(catalogBytes.data()) + 300 * PHBattleCatalogStride;
            Put<uint32_t>(equip + PHOrbSkillFamilyOffset,Load<uint16_t>(reinterpret_cast<uint8_t *>(chargeWriteMember + PHBattleBaseIDOffset)));
        }
        PHOrbSnapshot state{};
        NSDictionary *trace = nil;
        Check([engine readAutomation:&state frame:Frame() reason:nil],"charged assist with stale stage-zero CD");
        Check([engine soloSkillIgnoringCooldown:2 request:test.request expected:&state frame:Frame() probe:NO diagnostics:&trace reason:nil]
            == test.result && skillStartCalls == unsigned(test.skill != 0) && effectiveStartedSkill == test.skill &&
            effectsStartedSkill == test.skill && FixtureCharge(chargeWriteMember) == 18 && FixtureChargeCopy(chargeWriteMember) == 18,
            "a naturally charged evolved assist respects auto ID, strict body, family choice and distinct fallback receipts");
        if (test.skill) Check(engine->chargeWrites == std::vector<uint16_t>{24,18} && engine->chargeAtCheck == 18 &&
            engine->chargeAtStart == 18 && [trace[@"stageRefreshCharge"] isEqual:@24] && [trace[@"targetCharge"] isEqual:@18] &&
            selectionAtStart == (test.skill == body.skill ? body.skill : UINT32_MAX),
            "only the old stage cache needs a temporary charge, source selection uses the real charge");
    }
}

static void SoloCooldownNativeTests() {
    CooldownRestorationTests();
    CooldownEvolvedSourceTests();
    const PHOrbSkillRequest body{PHOrbSkillBody,67884}, assist{PHOrbSkillAssist,66859};
    PHOrbSnapshot state{};
    NSDictionary *trace = nil;
    for (PHOrbSkillSource source : {PHOrbSkillBody,PHOrbSkillAutomatic,PHOrbSkillBodyOrAssist}) {
        auto engine = SoloCooldownFixture();
        // A prior assist clamp can leave a copy higher than both cooldowns.
        const unsigned copy = source == PHOrbSkillBodyOrAssist ? 20 : 1;
        Put<uint32_t>(chargeWriteMember + PHBattleChargeShadowOffset,copy ^ 0x68fb65ceu);
        Check([engine readAutomation:&state frame:Frame() reason:nil] && state.automation.window &&
            state.automation.members[2].number == 14512 && state.automation.members[2].charge == 1 &&
            (state.automation.playerEffects & PHOrbPlayerAwokenBind),"G30 slot 3 has a 1/4 body during awoken bind");
        const PHOrbSkillRequest request{source,source == PHOrbSkillAutomatic ? 0u : body.skill};
        Check([engine useSkill:2 request:request expected:&state frame:Frame() reason:nil] == PHOrbSkillUnavailable &&
            !skillStartCalls && !writes && engine->chargeWrites.empty(),"ordinary native entry still observes cooldown");
        const auto before = implBytes;
        Check([engine soloSkillIgnoringCooldown:2 request:request expected:&state frame:Frame() probe:NO diagnostics:&trace reason:nil]
            == PHOrbSkillStarted && skillStartCalls == 1 && !sourceAtStart && selectionAtStart == UINT32_MAX &&
            effectiveStartedSkill == body.skill &&
            effectsStartedSkill == body.skill && engine->chargeWrites == std::vector<uint16_t>{4,1} &&
            engine->chargeAtCheck == 4 && engine->chargeAtStart == 1 && engine->copyAtStart == copy,
            "only the body threshold is supplied to can-use and the original charge pair reaches native start");
        Check([trace[@"applied"] isEqual:@YES] && [trace[@"originalCharge"] isEqual:@1] &&
            [trace[@"targetCharge"] isEqual:@4] && [trace[@"restored"] isEqual:@YES] && [trace[@"nativeStartCalled"] isEqual:@YES],
            "the solo attempt records temporary charge, restoration and one actual start");
        for (unsigned slot = 0; slot < 6; ++slot) if (slot != 2) {
            const auto offset = PHBattleMemberOffset + slot * PHBattleMemberStride;
            Check(!std::memcmp(before.data() + offset,implBytes.data() + offset,PHBattleMemberStride),
                "debug activation leaves every other slot byte-for-byte intact");
        }
    }
    {
        auto engine = SoloCooldownFixture(2,0);
        Put<uint16_t>(chargeWriteMember + PHBattleEffectiveAssistOffset,0);
        Protected(chargeWriteMember + PHBattleAssistStateOffset,0,0x6a875a8b);
        readinessFixture = {67884,0,4,4};
        Check([engine readAutomation:&state frame:Frame() reason:nil] && !state.automation.members[2].assistCatalogID,
            "a consumed assist leaves the original source on a zero-charge member");
        Check([engine soloSkillIgnoringCooldown:2 request:assist expected:&state frame:Frame() probe:NO diagnostics:nil reason:nil]
            == PHOrbSkillUnavailable && !skillStartCalls && !writes && engine->chargeWrites.empty(),
            "the original loadout cannot restore or select a missing assist");
        Check([engine soloSkillIgnoringCooldown:2 request:body expected:&state frame:Frame() probe:NO diagnostics:&trace reason:nil]
            == PHOrbSkillStarted && engine->chargeWrites == std::vector<uint16_t>{4,0} && !engine->chargeAtStart &&
            !engine->copyAtStart && !sourceAtStart && effectiveStartedSkill == body.skill && effectsStartedSkill == body.skill &&
            [trace[@"restored"] isEqual:@YES],"the remaining body can cast from zero and restores both zero values before start");
    }
    {
        auto engine = SoloCooldownFixture(2,18);
        Put<uint8_t>(SurvivalDungeon + PHBattleDungeonMemberFlagsOffset,PHBattleDungeonAssistsDisabled);
        Check([engine readAutomation:&state frame:Frame() reason:nil] && state.automation.members[2].assistCatalogID,
            "the dungeon disables an assist whose descriptor and full charge are still present");
        // The native effect ID getter would see a full assist at a negative
        // selection, even though the independent source byte selects the body.
        Check([engine soloSkillIgnoringCooldown:2 request:body expected:&state frame:Frame() probe:NO diagnostics:&trace reason:nil]
            == PHOrbSkillStarted && skillStartCalls == 1 && !sourceAtStart && selectionAtStart == body.skill &&
            effectiveStartedSkill == body.skill && effectsStartedSkill == body.skill && engine->chargeWrites.empty() &&
            [trace[@"applied"] isEqual:@NO],"a disabled assist cannot replace the verified body during effect resolution");
    }
    for (bool probe : {true,false}) {
        auto engine = SoloCooldownFixture(5,5); // The body is already usable.
        Check([engine readAutomation:&state frame:Frame() reason:nil],"helper assist fixture");
        Check([engine soloSkillIgnoringCooldown:5 request:assist expected:&state frame:Frame() probe:probe diagnostics:&trace reason:nil]
            == PHOrbSkillStarted && engine->chargeAtCheck == 18 && engine->chargeWrites == std::vector<uint16_t>{18,5} &&
            FixtureCharge(chargeWriteMember) == 5 && FixtureChargeCopy(chargeWriteMember) == 5 &&
            [trace[@"restored"] isEqual:@YES] && [trace[@"nativeStartCalled"] isEqual:@(!probe)],
            "an explicitly selected helper assist checks total CD and restores even for a readiness probe");
        if (probe) Check(!skillStartCalls && Load<uint32_t>(reinterpret_cast<uint8_t *>(chargeWriteMember + PHOrbSkillOverrideOffset)) == UINT32_MAX,
            "the probe never retains an override or starts a skill");
        else Check(skillStartCalls == 1 && engine->chargeAtStart == 5 && engine->copyAtStart == 5 &&
            sourceAtStart == 1 && selectionAtStart == assist.skill && effectiveStartedSkill == assist.skill &&
            effectsStartedSkill == assist.skill,"a restored helper retains the verified 32-bit assist through state 2");
    }
    for (unsigned charge : {4u,18u}) {
        auto engine = SoloCooldownFixture(2,charge);
        Check([engine readAutomation:&state frame:Frame() reason:nil],"charged solo source fixture");
        const auto result = [engine soloSkillIgnoringCooldown:2 request:body expected:&state frame:Frame() probe:NO diagnostics:nil reason:nil];
        Check(result == (charge == 4 ? PHOrbSkillStarted : PHOrbSkillUnavailable) &&
            skillStartCalls == unsigned(charge == 4) && engine->chargeWrites.empty() && !writes,
            "a ready body needs no charge change and a full unrelated assist still blocks a strict body");
    }
    struct Evolution { uint16_t previous, current; PHOrbSkillRequest request; };
    const Evolution stages[] = {{4,4,body},{4,9,body},{9,4,body},{4,9,assist}};
    for (const auto &stage : stages) {
        auto engine = EvolvingCooldownFixture(stage.previous,stage.current);
        state = CaptureObservation(engine);
        const auto &observed = state.observation.members[2];
        Check(state.observation.status == PHOrbObservationReady && observed.stage[0] == 1 && !observed.cachedStage[0] &&
            observed.skillIDs[0] == body.skill && observed.skillIDs[1] == assist.skill && observed.thresholdsKnown &&
            observed.bodyCooldown == stage.current && observed.totalCooldown == stage.current + 14,
            "the live skill table resolves evolved body and assist thresholds despite the stale derived stage");
        state.observation = {};
        const bool useAssist = stage.request.source == PHOrbSkillAssist;
        const unsigned target = stage.current + (useAssist ? 14u : 0u);
        Check([engine soloSkillIgnoringCooldown:2 request:stage.request expected:&state frame:Frame() probe:NO diagnostics:&trace reason:nil]
            == PHOrbSkillStarted && !engine->refreshedBodyCooldown && engine->chargeAtCheck == target &&
            engine->chargeAtStart == 1 && engine->copyAtStart == 1 && skillStartCalls == 1 && sourceAtStart == useAssist &&
            effectiveStartedSkill == stage.request.skill && effectsStartedSkill == stage.request.skill,
            "after the cache refresh the final native check uses the current CD and starts the correct restored source");
    }
    for (const auto &request : {assist, PHOrbSkillRequest{PHOrbSkillAutomatic,0}, PHOrbSkillRequest{PHOrbSkillBodyOrAssist,body.skill}}) {
        auto engine = SoloCooldownFixture(2,18);
        Protected(chargeWriteMember + PHBattleAssistStateOffset,0,0x6a875a8b);
        Check([engine readAutomation:&state frame:Frame() reason:nil],"stale active assist descriptor after consumption");
        Check([engine soloSkillIgnoringCooldown:2 request:request expected:&state frame:Frame() probe:NO diagnostics:nil reason:nil]
            == PHOrbSkillRejected && !skillStartCalls && !writes && engine->chargeWrites.empty(),
            "a consumed assist cannot be selected by a charged assist rule, automatic source or fallback");
    }
    for (bool staleStage : {false,true}) {
        auto engine = staleStage ? EvolvingCooldownFixture(4,9) : SoloCooldownFixture();
        Check([engine readAutomation:&state frame:Frame() reason:nil],"capture before truncating the live skill table");
        // Both roots still fit in the evolving case. Its second child does not.
        Put<uint32_t>(Header + PHSaveRVA + PHOrbSkillCountOffset,staleStage ? 67500 : 1000);
        Check([engine soloSkillIgnoringCooldown:2 request:body expected:&state frame:Frame() probe:NO diagnostics:nil reason:nil]
            == PHOrbSkillRejected && !canUseCalls && !readinessCalls && !skillStartCalls && !writes && engine->chargeWrites.empty(),
            "out-of-range native skill roots and evolving children reject before can-use");
    }
    for (bool loseTable : {false,true}) {
        auto engine = EvolvingCooldownFixture(4,9);
        state = CaptureObservation(engine);
        Check(state.observation.members[2].thresholdsKnown,"a previously valid observation is available before the fault");
        if (loseTable) Put<uintptr_t>(Header + PHSaveRVA + PHBattleSkillPointerOffset,0);
        const PHOrbSkillRequest request{PHOrbSkillBody,loseTable ? body.skill : 67077u};
        const auto result = [engine soloSkillIgnoringCooldown:2 request:request expected:&state frame:Frame() probe:NO diagnostics:nil reason:nil];
        Check((result == PHOrbSkillUnavailable || result == PHOrbSkillRejected) && !skillStartCalls &&
            engine->chargeWrites.empty() && !writes,"a stale requested ID or missing skill table cannot borrow cached diagnostics");
        if (loseTable) Check(!canUseCalls && !readinessCalls,"unreadable tables stop before native getters or can-use");
    }
    for (auto wrong : {body,assist}) {
        auto engine = SoloCooldownFixture(2,0);
        ++wrong.skill;
        Check([engine readAutomation:&state frame:Frame() reason:nil],"empty charge and stable native stages");
        const auto result = [engine soloSkillIgnoringCooldown:2 request:wrong expected:&state frame:Frame() probe:NO diagnostics:nil reason:nil];
        Check((result == PHOrbSkillUnavailable || result == PHOrbSkillRejected) && !skillStartCalls &&
            engine->chargeWrites.empty() && !writes,"a mismatched skill ID rejects before any temporary charge or selection write");
    }
    enum Failure { OrbCondition, SetterIgnored, ShadowWrite, RestoreCopy, ChangedID, ChangedCD, ChangedSource,
        WrongCode, UnwritablePRNG, SkillSeal, BoundMember, SkillLimit, AssistDisabled, AssistConsumed, ModeChange };
    for (Failure fault : {OrbCondition,SetterIgnored,ShadowWrite,RestoreCopy,ChangedID,ChangedCD,ChangedSource,
                          WrongCode,UnwritablePRNG,SkillSeal,BoundMember,SkillLimit,AssistDisabled,AssistConsumed,ModeChange}) {
        auto engine = SoloCooldownFixture();
        // The original bookkeeping value differs from both the actual charge and the target.
        Put<uint32_t>(chargeWriteMember + PHBattleChargeShadowOffset,3u ^ 0x68fb65ceu);
        if (fault == SkillSeal) Put<uint16_t>(Impl + PHOrbSkillSealOffset,1);
        if (fault == BoundMember) Protected(chargeWriteMember + PHOrbSkillBindOffset,1,0x6a875a8b);
        if (fault == SkillLimit) Protected(Impl + PHOrbSkillUsesOffset,255,0x6a875a8b);
        if (fault == AssistDisabled) Put<uint8_t>(SurvivalDungeon + PHBattleDungeonMemberFlagsOffset,PHBattleDungeonAssistsDisabled);
        if (fault == AssistConsumed) Protected(chargeWriteMember + PHBattleAssistStateOffset,0,0x6a875a8b);
        if (fault == ChangedSource) Put<uint32_t>(chargeWriteMember + PHOrbSkillOverrideOffset,65063);
        Check([engine readAutomation:&state frame:Frame() reason:nil],"native cooldown refusal fixture");
        if (fault == OrbCondition) checkOrbCountInCanUse = true; // Five light orbs, requires nine.
        if (fault == SetterIgnored) engine->fault = CooldownFault::IgnoreCharge;
        if (fault == ShadowWrite) failWrite = 1;
        if (fault == RestoreCopy) failWrite = 2;
        if (fault == ChangedID) changeBodySkillInReadiness = true;
        if (fault == ChangedCD) engine->fault = CooldownFault::ChangeCD;
        if (fault == ChangedSource) changeSourceInSelectionWrite = true;
        if (fault == WrongCode) guest[PHBattleSet16RVA] ^= 1;
        if (fault == UnwritablePRNG) rejectSkillPRNGWrite = true;
        if (fault == ModeChange) switchMultiInReadiness = true;
        const auto request = fault == ChangedSource || fault == AssistDisabled || fault == AssistConsumed ? assist : body;
        const auto result = [engine soloSkillIgnoringCooldown:2 request:request expected:&state frame:Frame() probe:NO diagnostics:&trace reason:nil];
        Check(result != PHOrbSkillStarted && result != PHOrbSkillAssistFallbackStarted && !skillStartCalls &&
            FixtureCharge(chargeWriteMember) == 1 && FixtureChargeCopy(chargeWriteMember) == 3,
            "native refusal, failed copy write or a source race cannot retain charge or launch a skill");
        if (fault == SetterIgnored) Check(!engine->chargeWrites.empty() && engine->chargeAtCheck == 1,
            "a setter that reports no error but has no effect is detected by readback");
        if (fault == RestoreCopy) Check(writes >= 3 && engine->chargeAtCheck == 4 && [trace[@"restored"] isEqual:@YES],
            "a transient restore failure retries the bookkeeping write but cancels the cast");
        if (fault == ChangedSource) Check(writes >= 4 && [trace[@"selectionRestored"] isEqual:@YES] &&
            Load<uint32_t>(reinterpret_cast<uint8_t *>(chargeWriteMember + PHOrbSkillOverrideOffset)) == 65063,
            "a source race after the assist selection restores the original retained skill ID");
        if (fault == OrbCondition) Check(result == PHOrbSkillUnavailable && engine->chargeAtCheck == 4 &&
            [trace[@"restored"] isEqual:@YES] && [trace[@"nativeStartCalled"] isEqual:@NO],
            "a real orb requirement still denies the charged body and restores both fields");
        if (fault == WrongCode || fault == UnwritablePRNG || fault == SkillSeal || fault == BoundMember ||
            fault == SkillLimit || fault == AssistDisabled || fault == AssistConsumed || fault == ModeChange)
            Check(engine->chargeWrites.empty() && !writes,"setter, window, member, equipment and mode checks precede charge changes");
    }
    {
        auto engine = SoloCooldownFixture();
        Check([engine readAutomation:&state frame:Frame() reason:nil],"capture the original solo entry");
        // The next entry can reuse the actor pointer and happen to have the same charge pair.
        engine->fault = CooldownFault::ReuseAddress;
        Check([engine soloSkillIgnoringCooldown:2 request:body expected:&state frame:Frame() probe:NO diagnostics:&trace reason:nil]
            == PHOrbSkillRejected && !skillStartCalls && guest[PHBattleEntryHashRVA] == 2 &&
            engine->chargeWrites == std::vector<uint16_t>{4} && writes == 1 &&
            FixtureCharge(chargeWriteMember) == 4 && FixtureChargeCopy(chargeWriteMember) == 4,
            "a new entry at the same address never receives a rollback from the original entry");
    }
    for (PHOrbMultiplayerKind mode : {PHOrbMultiplayerThree,PHOrbMultiplayerThreeSolo,PHOrbMultiplayerFour,PHOrbMultiplayerEight}) {
        auto engine = [SoloCooldownEngine new];
        if (mode == PHOrbMultiplayerEight) {
            EightNativeFixture(1); ObservationSetCharge(1,1);
            Check([engine read:&state frame:Frame() reason:nil] && [engine armEightPlayerAuto:&state] &&
                [engine readAutomation:&state frame:Frame() reason:nil] && state.automation.window,"armed local 8P skill window");
        } else {
            SmartMultiplayerNativeFixture(mode == PHOrbMultiplayerFour ? 4 : 3,mode == PHOrbMultiplayerThreeSolo);
            Check([engine readSmartOnce:&state frame:Frame() reason:nil] && state.automation.valid,"local multiplayer team fixture");
        }
        Check(state.multiplayer.kind == mode && [engine soloSkillIgnoringCooldown:1 request:PHOrbSkillRequest{PHOrbSkillBody,1001}
            expected:&state frame:Frame() probe:NO diagnostics:nil reason:nil] == PHOrbSkillRejected &&
            !canUseCalls && !readinessCalls && !skillStartCalls && engine->chargeWrites.empty() && !writes,
            "3P including solo continuation, 4P and armed 8P reject the debug entry before native calls");
    }
}
