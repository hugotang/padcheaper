// Synthetic native records exercise the shared reader without invoking game
// functions. Recorded card IDs are deliberately not needed by the policy.
static void AssistLeaderFixture(unsigned pair = 0) {
    ObservationFixture();
    SetSkillRecord(900,138,{901,902});
    SetSkillRecord(901,271,{int32_t(1u << (22 + pair)),15000,82,3,22000000});
    SetSkillRecord(902,129,{3,0,0,0,300});
    for (unsigned slot : {0u,5u}) {
        const uintptr_t member = Impl + PHBattleMemberOffset + slot * PHBattleMemberStride;
        const uintptr_t row = Load<uintptr_t>(reinterpret_cast<uint8_t *>(member + PHBattleCardParamOffset));
        Put<uint32_t>(row + PHOrbLeaderSkillOffset,900);
        Protected(member + PHBattleSourceSlotOffset,slot,0x6a875a8b);
    }
    const uintptr_t member = Impl + PHBattleMemberOffset;
    const uintptr_t row = Load<uintptr_t>(reinterpret_cast<uint8_t *>(member + PHBattleCardParamOffset));
    Put<uint8_t>(row + 12,0); Put<int8_t>(row + 204,1); Put<int8_t>(row + 216,2);
    Put<uint8_t>(member + 1286,3);
    Put<uint16_t>(row + 748,108); Put<uint16_t>(row + 750,uint16_t(133 + pair)); Put<uint16_t>(row + 752,104);
    Put<uint16_t>(Impl + PHOrbObservationAssistVoidOffset,5);
}
static void AssistRecoveryTurnNativeTests() {
    for (unsigned pair = 0; pair < 3; ++pair) {
        AssistLeaderFixture(pair); FixtureSkillEngine *engine = [FixtureSkillEngine new];
        auto state = CaptureAssist(engine); const auto &e = state.assistRecovery;
        const unsigned masks[] = {3,6,5}; unsigned colors = 0;
        for (unsigned i = 0; i < e.leaderGoals.count; ++i) colors |= e.leaderGoals.items[i].colors;
        Check(e.leaderGoalsKnown && e.leaderSignature && e.leaderGoals.count == 2 && colors == masks[pair] &&
            e.leaderShieldKnown && e.leaderShieldGoals.count == 2 && e.leaderAttackFloorKnown &&
            e.heartFourKnown && e.heartFourProviders == 1 && e.turnEndTickKnown && !e.fresh &&
            PHOrbAssistRecoveryTargetTurns(&e) == 4 && !writes && !readinessCalls,
            "current pair leaders, effective heart-plus and non-fresh native tick work without any template/card ID");
        auto before = e; const auto original = state;
        SetSkillRecord(901,271,{int32_t(1u << (22 + pair)),16000,82,3,22000000});
        state = CaptureAssist(engine);
        Check(!PHOrbSameAssistRecovery(&before,&state.assistRecovery),
            "a skill-record change revokes the source proof even when its orb conditions are unchanged");
        Check(![engine stageCell:0 down:YES beginning:YES expected:&original frame:Frame() reason:nil] && !writes,
            "changed current leader records fail the final native input boundary");
    }
    for (unsigned scenario = 0; scenario < 12; ++scenario) {
        AssistLeaderFixture(); FixtureSkillEngine *engine = [FixtureSkillEngine new];
        const uintptr_t member = Impl + PHBattleMemberOffset;
        const uintptr_t row = Load<uintptr_t>(reinterpret_cast<uint8_t *>(member + PHBattleCardParamOffset));
        if (scenario == 0) SetSkillRecord(902,270,{3,20000,400});
        if (scenario == 1) SetSkillRecord(902,198,{100000,100,80});
        if (scenario == 2) SetSkillRecord(902,177,{3,0,0,0,0,3,200,100});
        if (scenario == 3) SetSkillRecord(902,138,{900});
        if (scenario == 4) Put<uint16_t>(row + 750,0);
        if (scenario == 5) Put<uint16_t>(Impl + PHBattleAwakeningStateOffset,3);
        if (scenario == 6) Protected(member + PHOrbSkillBindOffset,1,0x6a875a8b);
        if (scenario == 7) Put<uint8_t>(SurvivalDungeon + 32,0x80);
        if (scenario == 8) Put<uint8_t>(Header + PHOrbComboBonusPairTriggerRVA,0);
        if (scenario == 9) Put<uint16_t>(row + 752,0);
        if (scenario == 10) Put<uint8_t>(Impl + PHOrbObservationAwakeningGrantsOffset + 4,104);
        if (scenario == 11) Put<uint16_t>(Impl + PHOrbObservationAssistVoidOffset,0x405);
        auto state = CaptureAssist(engine); const auto &e = state.assistRecovery;
        if (scenario <= 2) Check(!e.leaderGoalsKnown && e.leaderGoalsPartial && e.leaderSignature &&
            e.leaderGoals.count == 2 && !e.healing.known,
            "an unmet skill-use threshold or an unsupported sibling preserves both proven attack colors without authorizing relaxation");
        else if (scenario == 4 || scenario == 5) Check(e.leaderGoalsPartial && e.leaderSignature &&
            e.leaderShieldUnavailable && !e.leaderShieldKnown,
            "missing paired providers and awoken bind cannot authorize a generic damage-reduction route");
        else if (scenario < 9) Check(!e.leaderGoalsKnown && !e.leaderGoalsPartial && !e.leaderSignature,
            "a cyclic record, no evidenced orb predicate, invalid leader or guard mismatch supplies no partial proof");
        if (scenario == 5 || scenario == 6 || scenario == 9)
            Check(e.heartFourKnown && !e.heartFourProviders,"suppressed or absent heart awakenings are not healing providers");
        if (scenario == 10) Check(!e.heartFourKnown,"unsupported dynamic heart grants cannot prove heart-four eligibility");
        if (scenario == 11) Check(e.fresh && PHOrbAssistRecoveryTargetTurns(&e) == 5,"fresh effect gets no normal-tick credit");
        Check(!writes && !canUseCalls && !skillStartCalls,"assist leader and healing capture remains read-only");
    }
    AssistLeaderFixture(); FixtureSkillEngine *engine = [FixtureSkillEngine new];
    SetSkillRecord(900,138,{901,902,903}); SetSkillRecord(901,182,{20,5,100,82});
    SetSkillRecord(902,219,{20,5,3}); SetSkillRecord(903,285,{4,10000,0,0,0,400});
    const uintptr_t member = Impl + PHBattleMemberOffset;
    const uintptr_t row = Load<uintptr_t>(reinterpret_cast<uint8_t *>(member + PHBattleCardParamOffset));
    Put<uint16_t>(row + 750,151);
    auto state = CaptureAssist(engine);
    Check(state.assistRecovery.leaderGoalsKnown && state.assistRecovery.leaderGoals.count == 2 &&
        state.assistRecovery.leaderGoals.items[1].kind == PHOrbGoalPureColumn &&
        state.assistRecovery.leaderGoals.items[1].colors == 4,
        "a different leader requires its actual wood-column awakening even without a Combo bonus on that clause");
    // All five current attacking attributes. The holder initially has the
    // stronger five-color awakening, then loses it while the shield stays.
    const uintptr_t helper = member + 5 * PHBattleMemberStride;
    const uintptr_t helperRow = Load<uintptr_t>(reinterpret_cast<uint8_t *>(helper + PHBattleCardParamOffset));
    Put<int8_t>(helperRow+204,4); Put<uint16_t>(row+750,114);
    SetSkillRecord(900,138,{901,902}); SetSkillRecord(901,271,{4096,25000,0,5,0,600});
    SetSkillRecord(902,170,{31,4,100,82});
    state = CaptureAssist(engine);
    Check(state.assistRecovery.leaderGoalsKnown && state.assistRecovery.leaderGoals.count == 1 &&
        state.assistRecovery.leaderGoals.items[0].kind == PHOrbGoalColors && state.assistRecovery.leaderGoals.items[0].count == 5 &&
        state.assistRecovery.leaderShieldKnown && state.assistRecovery.leaderShieldGoals.items[0].count == 4,
        "Himmel-style five-color offense implies the four-color shield in one goal");
    Put<uint16_t>(row+750,0);
    state = CaptureAssist(engine);
    Check(!state.assistRecovery.leaderGoalsKnown && state.assistRecovery.leaderGoalsPartial &&
        state.assistRecovery.leaderGoals.count == 1 && state.assistRecovery.leaderGoals.items[0].count == 4 &&
        state.assistRecovery.leaderShieldKnown && state.assistRecovery.leaderAttackUnavailable,
        "a missing rainbow provider keeps the later independent four-color shield");
    SetSkillRecord(901,271,{(1<<12)|1,15000,0,0}); Put<uint16_t>(row+750,96);
    state = CaptureAssist(engine);
    Check(state.assistRecovery.leaderGoalsPartial && state.assistRecovery.leaderGoals.count == 1 &&
        state.assistRecovery.leaderGoals.items[0].kind == PHOrbGoalColors,
        "a TPA alone cannot satisfy the joint TPA and five-color trigger");
    SetSkillRecord(901,271,{1<<19,0,82,5}); SetSkillRecord(902,270,{3,20000,400});
    Put<uint16_t>(row+750,125); Protected(Impl + PHOrbSkillUsesOffset,2,0x6a875a8b);
    state = CaptureAssist(engine);
    const auto beforeThirdUse = state.assistRecovery;
    Check(beforeThirdUse.leaderGoalsPartial && beforeThirdUse.leaderMinimumSkillUses == 3 &&
        beforeThirdUse.leaderAttackUnavailable && beforeThirdUse.leaderShieldKnown &&
        beforeThirdUse.leaderGoals.count == 1 && beforeThirdUse.leaderGoals.items[0].kind == PHOrbGoalMatch &&
        beforeThirdUse.leaderGoals.items[0].count == 2 && beforeThirdUse.leaderGoals.items[0].colors == 16,
        "CIEL's effective dark-combo-plus still activates its shield at two skill uses");
    Protected(Impl + PHOrbSkillUsesOffset,3,0x6a875a8b); state = CaptureAssist(engine);
    Check(state.assistRecovery.leaderGoalsKnown && !state.assistRecovery.leaderGoalsPartial && !state.assistRecovery.leaderAttackUnavailable &&
        !PHOrbSameAssistRecovery(&beforeThirdUse,&state.assistRecovery),
        "the third native skill use satisfies the separate attack gate and invalidates the previous proof");
    SetSkillRecord(900,138,{903,901,902}); SetSkillRecord(903,213,{0,256,52});
    SetSkillRecord(901,285,{16,0,83,5}); SetSkillRecord(902,66,{15,15000});
    Put<uint8_t>(helper+1286,1); Put<uint16_t>(helperRow+748,153);
    state = CaptureAssist(engine);
    Check(state.assistRecovery.leaderGoalsPartial && state.assistRecovery.leaderMinimumTotalCombo == 15 &&
        state.assistRecovery.leaderShieldKnown && state.assistRecovery.leaderShieldMinimumCombo == 0 &&
        state.assistRecovery.leaderAttackFloorKnown &&
        state.assistRecovery.leaderGoals.count == 1 && state.assistRecovery.leaderGoals.items[0].kind == PHOrbGoalPureColumn &&
        state.assistRecovery.leaderGoals.items[0].colors == 16,
        "an unmodelled grant before Nosferado's Dark-column shield and total-15 attack keeps both conditions");
    // Actual leaf layouts for #14038 and #14065, with unrelated fixture skill IDs.
    SetSkillRecord(900,138,{901,902,903}); SetSkillRecord(901,171,{8,32,0,0,2,100,82});
    SetSkillRecord(902,165,{40,2,100,500}); SetSkillRecord(903,271,{16,25000,0,2,32000000});
    SetSkillRecord(904,138,{901,905,906}); SetSkillRecord(905,206,{8,32,0,0,0,2,4});
    SetSkillRecord(906,271,{16,13000,0,0,0,200}); Put<uint32_t>(helperRow+PHOrbLeaderSkillOffset,904);
    Put<uint8_t>(row+12,3); Put<uint16_t>(row+750,126);
    state=CaptureAssist(engine);
    const auto &uryu=state.assistRecovery;
    Check(uryu.leaderGoalsKnown && uryu.leaderGoals.count==3 && uryu.leaderGoals.items[2].kind==PHOrbGoalT &&
        uryu.leaderShieldKnown && uryu.leaderShieldGoals.count==2 && uryu.leaderShieldGoals.items[0].colors==8 &&
        uryu.leaderShieldGoals.items[1].colors==32 && uryu.leaderShieldGoals.items[1].length==3,
        "both actual light/heart shields require one match per color while only the attack needs an effective T");
    Put<uint16_t>(Impl+PHBattleAwakeningStateOffset,3);
    state=CaptureAssist(engine);
    Check((state.automation.playerEffects & PHOrbPlayerAwokenBind) && state.assistRecovery.leaderShieldKnown &&
        !state.assistRecovery.leaderShieldUnavailable && state.assistRecovery.leaderShieldGoals.count==2 &&
        state.assistRecovery.leaderShieldGoals.items[0].kind==PHOrbGoalMatch &&
        state.assistRecovery.leaderShieldGoals.items[0].colors==8 && state.assistRecovery.leaderShieldGoals.items[0].length==3 &&
        state.assistRecovery.leaderShieldGoals.items[1].kind==PHOrbGoalMatch &&
        state.assistRecovery.leaderShieldGoals.items[1].colors==32 && state.assistRecovery.leaderShieldGoals.items[1].length==3 &&
        state.assistRecovery.leaderAttackUnavailable && !state.assistRecovery.heartFourProviders,
        "Uryu light-and-heart triple shields remain under awoken bind while T offense and heart-four providers do not");
    Put<uint16_t>(Impl+PHBattleAwakeningStateOffset,0);
    // JP 23.7.0 #14501 / #14510, leader skills 67851 and 67881. The two
    // RCV thresholds are independent of both column attacks and both shields.
    SetSkillRecord(900,138,{901,902,903});
    SetSkillRecord(901,170,{40,2,100,83});
    SetSkillRecord(902,285,{8,15000,0,4});
    SetSkillRecord(903,164,{8,8,0,0,2,100,200});
    SetSkillRecord(904,138,{905,906,907});
    SetSkillRecord(905,169,{6,100,82});
    SetSkillRecord(906,285,{8,15000,0,3});
    SetSkillRecord(907,270,{2,0,500});
    Put<uint16_t>(row+750,152);
    PHOrbAssistRecoveryState previous{};
    for (unsigned uses : {0u,1u,2u,3u}) {
        Protected(Impl+PHOrbSkillUsesOffset,uses,0x6a875a8b);
        state = CaptureAssist(engine);
        const auto &pair = state.assistRecovery;
        Check(pair.leaderSkillIDs[0] == 900 && pair.leaderSkillIDs[1] == 904 &&
            pair.leaderGoalsKnown && !pair.leaderGoalsPartial && pair.leaderAttackFloorKnown &&
            pair.leaderAttackGoalsKnown && !pair.leaderAttackUnavailable && pair.leaderAttackGoals.count == 1 &&
            pair.leaderAttackGoals.items[0].kind == PHOrbGoalPureColumn && pair.leaderAttackGoals.items[0].colors == 8 &&
            pair.leaderAttackGoals.items[0].count == 1 && pair.leaderMinimumSkillUses == 0 && pair.leaderMinimumTotalCombo == 6 &&
            pair.leaderShieldKnown && pair.leaderShieldMinimumCombo == 6 && pair.leaderShieldGoals.count == 2 &&
            pair.leaderShieldGoals.items[0].colors == 8 && pair.leaderShieldGoals.items[0].count == 1 &&
            pair.leaderShieldGoals.items[1].colors == 32 && pair.leaderShieldGoals.items[1].count == 1,
            "one effective light column activates both attacks, while light, hearts and total six cover both shields");
        Check(pair.leaderRecoveryGoals.count == 1 && pair.leaderRecoveryGoals.items[0].kind == PHOrbGoalMatch &&
            pair.leaderRecoveryGoals.items[0].colors == 8 && pair.leaderRecoveryGoals.items[0].count == 2 &&
            pair.leaderRecoverySkillUses == 2 && !pair.healing.known && state.automation.skillUses == uses &&
            (!uses || !PHOrbSameAssistRecovery(&previous,&pair)),
            "RCV-only clauses track two light groups and fresh skill uses without granting a numerical healing proof");
        previous = pair;
    }
    Put<uint16_t>(row+750,0);
    state = CaptureAssist(engine);
    Check(!state.assistRecovery.leaderGoalsKnown && state.assistRecovery.leaderAttackUnavailable &&
        state.assistRecovery.leaderShieldKnown && state.assistRecovery.leaderShieldMinimumCombo == 6,
        "losing awakening 152 removes the column attack and keeps the two independent shields");
    Put<uint16_t>(row+750,152);
    SetSkillRecord(903,164,{8,8,0,0,2,1500,200});
    state = CaptureAssist(engine);
    Check(state.assistRecovery.leaderAttackGoalsKnown && state.assistRecovery.leaderAttackGoals.count == 2 &&
        state.assistRecovery.leaderAttackGoals.items[1].count == 2 && !state.assistRecovery.leaderRecoveryGoals.count,
        "an offensive type 164 still requires the second group for the attack");
    SetSkillRecord(903,164,{8,32,0,0,1,100,200});
    state = CaptureAssist(engine);
    Check(state.assistRecovery.leaderGoalsPartial && !state.assistRecovery.leaderGoalsKnown &&
        !state.assistRecovery.leaderRecoveryGoals.count, "an alternative group clause cannot become two mandatory groups");
    SetSkillRecord(903,164,{8,8,0,0,2,100,200,20});
    state = CaptureAssist(engine);
    Check(!state.assistRecovery.leaderGoalsKnown && !state.assistRecovery.leaderRecoveryGoals.count,
        "an unmodelled type 164 scaling tail cannot certify a complete leader pair");
    Put<uint32_t>(helperRow+PHOrbLeaderSkillOffset,900);
    SetSkillRecord(900,138,{901,902}); SetSkillRecord(901,169,{7,100,75}); SetSkillRecord(902,66,{15,15000});
    state=CaptureAssist(engine);
    Check(state.assistRecovery.leaderShieldKnown && !state.assistRecovery.leaderShieldGoals.count &&
        state.assistRecovery.leaderShieldMinimumCombo==7 && state.assistRecovery.leaderMinimumTotalCombo==15,
        "a shield may depend only on total Combo and can have a lower threshold than the attack");
    SetSkillRecord(901,169,{6,100,75});
    Put<uint16_t>(Impl+PHBattleAwakeningStateOffset,3);
    state=CaptureAssist(engine);
    Check((state.automation.playerEffects & PHOrbPlayerAwokenBind) && state.assistRecovery.leaderShieldKnown &&
        !state.assistRecovery.leaderShieldUnavailable && state.assistRecovery.leaderShieldMinimumCombo==6 &&
        !state.assistRecovery.heartFourProviders,
        "awoken bind suppresses awakening providers while preserving an independent native six-Combo shield");
    Put<uint16_t>(Impl+PHBattleAwakeningStateOffset,0);
    SetSkillRecord(900,138,{901,902,903,904,905,906,907});
    for (unsigned i=0;i<7;++i) SetSkillRecord(901+i,235,{1<<int(i%6),0,i<6 ? 4 : 5,100});
    state = CaptureAssist(engine);
    Check(state.assistRecovery.leaderGoalOverflow && !state.assistRecovery.leaderGoalsKnown,
        "seven independent exact matches report capacity instead of authorizing the first six");
    ObservationVariantFixture(); engine = [FixtureSkillEngine new];
    SetSkillRecord(900,182,{8,5,10000,82});
    for (unsigned slot : {0u,5u}) {
        const uintptr_t m = Impl + PHBattleMemberOffset + slot * PHBattleMemberStride;
        const uintptr_t r = Load<uintptr_t>(reinterpret_cast<uint8_t *>(m + PHBattleCardParamOffset));
        Put<uint32_t>(r + PHOrbLeaderSkillOffset,900);
        Protected(m + PHBattleSourceSlotOffset,slot,0x6a875a8b);
    }
    state = CaptureAssist(engine);
    Check(state.assistRecovery.leaderGoalsKnown && state.assistRecovery.leaderGoals.count == 1 &&
        state.assistRecovery.leaderGoals.items[0].colors == 8 && state.assistRecovery.leaderGoals.items[0].length == 5,
        "fixed native variants resolve their current leader record rather than borrowing the displayed base-card skill");
    SetSkillRecord(900,138,{901,902,903});
    SetSkillRecord(901,182,{8,5,10000,82});
    SetSkillRecord(902,164,{8,8,0,0,2,100,200});
    SetSkillRecord(903,270,{2,0,500});
    state = CaptureAssist(engine);
    Check(state.leaderContext.known && state.assistRecovery.leaderGoalsPartial &&
        !state.assistRecovery.leaderRecoveryGoals.count && !state.assistRecovery.leaderRecoverySkillUses &&
        state.assistRecovery.leaderMinimumSkillUses == 2,
        "fixed variants keep their own policy when they share ordinary solo RCV record layouts");
}
