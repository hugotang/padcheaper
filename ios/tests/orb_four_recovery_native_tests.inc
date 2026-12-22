@interface FourNativeSkillEngine : FixtureSkillEngine {
@public
    bool changeLeaderDuringCanUse;
    bool changeComboDuringCanUse;
    bool changeHPDuringCanUse;
    bool enemyDueDuringCanUse;
    bool replaceExtraDuringCanUse;
}
@end
@implementation FourNativeSkillEngine
- (BOOL)nativeCanUseGame:(uintptr_t)game member:(uintptr_t)member selector:(int)selector header:(uintptr_t)header {
    const BOOL result=[super nativeCanUseGame:game member:member selector:selector header:header];
    if (changeLeaderDuringCanUse) SetSkillRecord(902,170,{31,5,100,25});
    if (changeComboDuringCanUse) {
        Put<uint16_t>(Impl+PHOrbEnemyComboAdjustmentOffset+16,0x401);
        Protected(Impl+PHOrbEnemyComboAdjustmentOffset,4,0x6a875a8b);
    }
    if (changeHPDuringCanUse) SetSurvivalHP(900,1000);
    if (enemyDueDuringCanUse) Protected(Impl+PHOrbEnemyOffset+296,0,0x766cfc6d);
    if (replaceExtraDuringCanUse) Put<uint32_t>(Header+PHSaveRVA+PHOrbLeaderExtraSelectionOffset,42);
    return result;
}
@end
static void FourRecoveryNativeFixture() {
    SmartMultiplayerNativeFixture(4);
    Protected(Impl+PHOrbEnemyOffset+296,1,0x766cfc6d);
    Put<uint8_t>(Impl+601616,0);
    for (const auto &guard:PHOrbEnemyDispatchTextGuards) std::memcpy(reinterpret_cast<void *>(Header+guard.rva),guard.bytes,64);
    for (const auto &guard:FourConversionGuards) std::memcpy(reinterpret_cast<void *>(Header+guard.rva),guard.bytes,64);
    for (const auto &guard:FourRevivalGuards) std::memcpy(reinterpret_cast<void *>(Header+guard.rva),guard.bytes,64);
    Put<uint32_t>(Header+FourRevivalSerialRVA,4^FourRevivalSerialKey);
    const uintptr_t catalog=reinterpret_cast<uintptr_t>(catalogBytes.data());
    for (unsigned slot=0;slot<5;++slot) {
        const uintptr_t address=Impl+PHBattleMemberOffset+slot*PHBattleMemberStride;
        SetNativeLeader(slot,uint16_t(100+slot),900,slot);
        const uintptr_t ordinary=Load<uintptr_t>(reinterpret_cast<uint8_t *>(address+PHBattleCardParamOffset));
        const uintptr_t parameter=catalog+(14600+slot)*PHBattleCatalogStride;
        std::memcpy(reinterpret_cast<void *>(parameter),reinterpret_cast<void *>(ordinary),PHBattleCatalogStride);
        Put<uint32_t>(ordinary+PHOrbLeaderCatalogNextOffset,14600+slot);
        Put<uint32_t>(parameter,10000100+slot); Put<uintptr_t>(address+PHBattleCardParamOffset,parameter);
        Put<uint32_t>(address+PHBattleCatalogIDOffset,10000100+slot);
        Put<uint32_t>(parameter+PHOrbLeaderCatalogNextOffset,0);
        Put<uint16_t>(address+PHBattleAssistIDOffset,0); Put<uint16_t>(address+PHBattleEffectiveAssistOffset,0);
        Protected(address+PHBattleAssistStateOffset,0,0x6a875a8b);
        Put<uint32_t>(parameter+84,slot ? 1001 : 0); Put<uint16_t>(address+1298,1);
        // Native member construction zeroes this field. Do not inherit the
        // generic solo fixture's prepared -1 and hide the first-use path.
        Put<uint32_t>(address+PHOrbSkillOverrideOffset,0);
        Put<uint8_t>(parameter+12,slot); Put<int8_t>(parameter+204,-1); Put<int8_t>(parameter+216,-1);
        ObservationSetCharge(slot,10);
    }
    // SetNativeLeader resets the ordinary catalog bounds for every member.
    // Publish the appended fixed-variant range only after all five are built.
    Put<uint32_t>(Header+PHSaveRVA+PHOrbLeaderCatalogRecordsOffset,14610);
    SetSkillRecord(900,138,{901,902}); SetSkillRecord(901,194,{31,3,2000,1}); SetSkillRecord(902,170,{31,4,100,25});
    SetSkillRecord(1001,71,{0,1,2,3,4,5,-1,-1}); ObservationSetCooldown(1001,1,4,0);
    for (unsigned row=0;row<5;++row) for (unsigned col=0;col<6;++col) {
        const uintptr_t token=Load<uintptr_t>(reinterpret_cast<uint8_t *>(Impl+PHOrbTableOffset+(row*16+col)*8));
        Put<uint8_t>(token,(row*6+col)<13 ? 0 : 4);
    }
    readinessFixture={1001,0,4,4};
    Put<uint32_t>(Impl+PHOrbEightReceiptSkillOffset,0); Put<uint32_t>(Impl+PHOrbEightReceiptCatalogOffset,0);
    Put<uint16_t>(Impl+PHOrbEightReceiptSlotOffset,UINT16_MAX); Put<uint8_t>(Impl+PHOrbSkillSelectedSourceOffset,0);
}
static void FourLeaderAndExtraNativeTests() {
    for (unsigned slot:{0u,5u}) for (unsigned fault=0;fault<5;++fault) {
        FourRecoveryNativeFixture(); auto engine=[FourNativeSkillEngine new]; PHOrbSnapshot state{};
        const uintptr_t address=Impl+PHBattleMemberOffset+slot*PHBattleMemberStride;
        const uintptr_t parameter=Load<uintptr_t>(reinterpret_cast<uint8_t *>(address+PHBattleCardParamOffset));
        const uint32_t skill=slot ? 45539 : 43628;
        const uint16_t cd=slot ? 12 : 6;
        if (slot) {
            Put<uint32_t>(Header+PHSaveRVA+PHOrbLeaderExtraSelectionOffset,10000041);
            Put<uint32_t>(parameter-8,10000041);
            Put<uint32_t>(parameter,1); // Private row ID differs from the member's receipt catalog.
            SetSkillRecord(skill,71,{0,4,5,-1});
        } else {
            SetSkillRecord(skill,116,{43629,43630}); SetSkillRecord(43629,173,{1,1}); SetSkillRecord(43630,141,{9,4,4});
        }
        // A minimum wood link for the leader, a heart link for the avatar.
        SetSkillRecord(900,182,{slot ? 32 : 4,3,2000,0});
        Put<uint32_t>(parameter+84,skill); Put<uint16_t>(address+1298,1);
        ObservationSetCooldown(skill,1,cd,0); ObservationSetCharge(slot,cd-unsigned(fault==1));
        readinessFixture={int32_t(skill),0,cd,cd};
        if (fault==2) Put<uint32_t>(address+PHOrbSkillOverrideOffset,123);
        if (fault==3) engine->replaceExtraDuringCanUse=true;
        const bool read=[engine readSmartOnce:&state frame:Frame() reason:nil] &&
            [engine armFourRecovery:&state afterSearchFailure:NO] && [engine readFourRecovery:&state frame:Frame() reason:nil] &&
            [engine readAssistRecovery:&state frame:Frame() reason:nil];
        const auto &m=state.fourSkills.members[slot];
        Check(read && m.known && m.activeSkill==skill && m.cooldown==cd && m.parameter==parameter &&
            m.sourceSlot==slot && !state.automation.members[5].active && !state.leaderContext.skillIDs[1],
            "the fixed leader and inactive avatar retain separate native active skills");
        if (!read) continue;
        NSDictionary *trace=nil;
        const auto result=[engine useFourConversion:slot expected:&state frame:Frame() diagnostics:&trace reason:nil];
        if (fault==1 || fault==2) {
            Check(result==PHOrbSkillUnavailable && !canUseCalls && !skillStartCalls &&
                [trace[@"reasonCode"] isEqual:fault==1 ? @"no-benefit" : @"selection-override"],
                "uncharged or overridden leader/extra sources never start the native attempt");
        } else if (fault==3) {
            Check(result==PHOrbSkillRejected && canUseCalls==1 && !skillStartCalls,
                "replacing the private skill selection during eligibility cancels either dispatch");
        } else {
            Check(result==PHOrbSkillStarted && canUseCalls==1 && skillStartCalls==1 && effectiveStartedSkill==skill && !writes,
                "the normal native dispatcher accepts slot zero and slot five once");
            Check([engine useFourConversion:1 expected:&state frame:Frame() diagnostics:nil reason:nil]==PHOrbSkillRejected &&
                canUseCalls==1,"one attempt is shared by all six sources");
            Protected(Impl+PHOrbSkillUsesOffset,1,0x6a875a8b);
            Put<uint16_t>(Impl+PHOrbEightReceiptSlotOffset,uint16_t(slot));
            Put<uint32_t>(Impl+PHOrbEightReceiptCatalogOffset,m.catalogID);
            Put<uint32_t>(Impl+PHOrbEightReceiptSkillOffset,skill);
            if (fault==4) Put<uint32_t>(Header+PHSaveRVA+PHOrbLeaderExtraSelectionOffset,42);
            PHOrbSnapshot pending{};
            const BOOL observed=[engine readFourRecovery:&pending frame:Frame() reason:nil];
            Check(fault==4 ? !observed : observed && pending.phase==22 && !pending.automation.window && !pending.leadersValid &&
                pending.fourReceipt.valid && pending.fourReceipt.slot==slot && pending.fourReceipt.skill==skill &&
                pending.fourReceipt.catalogID==m.catalogID && pending.automation.skillUses==1,
                "metadata-only phase 22 checks the same private row and exact slot receipt without granting input");
        }
        [engine armFourRecovery:nullptr afterSearchFailure:NO];
    }
    for (unsigned fault=0;fault<3;++fault) {
        FourRecoveryNativeFixture(); auto engine=[FourNativeSkillEngine new]; PHOrbSnapshot state{};
        const uintptr_t extra=Impl+PHBattleMemberOffset+5*PHBattleMemberStride;
        SetSkillRecord(36861,71,{0,2,3,-1}); ObservationSetCooldown(36861,1,12,0); ObservationSetCharge(5,12);
        if (fault==0) Put<uint32_t>(extra+PHBattleChargeShadowOffset,11u^0x68fb65ceu);
        if (fault==1) Put<uint32_t>(extra+344,0);
        if (fault==2) ObservationSetCooldown(36861,0,0,0);
        Check([engine readSmartOnce:&state frame:Frame() reason:nil] && state.automation.valid &&
            [engine armFourRecovery:&state afterSearchFailure:NO] && [engine readFourRecovery:&state frame:Frame() reason:nil] &&
            [engine readAssistRecovery:&state frame:Frame() reason:nil] && PHOrbCanPreview(&state) &&
            !PHOrbFourReadyMember(state,5) && state.fourSkills.members[5].activeSkill==36861 &&
            PHOrbFourConversionBenefit(state,1)==2 && !canUseCalls && !skillStartCalls,
            "invalid avatar charge, stage or cooldown excludes only that skill while a member can still repair the board");
        [engine armFourRecovery:nullptr afterSearchFailure:NO];
    }
}
static void FourRecoveryNativeTests() {
    FourLeaderAndExtraNativeTests();
    {
        FourRecoveryNativeFixture(); auto engine=[FourNativeSkillEngine new]; PHOrbSnapshot state{};
        const uintptr_t first=Impl+PHOrbEnemyOffset,second=first+PHOrbEnemyStride;
        Protected(Impl+PHOrbEnemyCountOffset,2,0x766cfc6d);
        std::memcpy(reinterpret_cast<void *>(second),reinterpret_cast<const void *>(first),PHOrbEnemyStride);
        Put<uint32_t>(first+296,0); // Invalid countdown on the first enemy.
        Protected(second+296,0,0x766cfc6d);
        Check([engine readSmartOnce:&state frame:Frame() reason:nil] && !state.automation.fourEnemyTimingKnown &&
            state.automation.fourEnemyDueMask==2 && PHFourEnemyPending(state),
            "an unreadable countdown cannot hide another enemy's pending action");
        Protected(first+296,2,0x766cfc6d); Protected(second+64,0,0x766cfc6d);
        Put<uint16_t>(second+532,2); Put<uint8_t>(second+60,1);
        Check([engine readSmartOnce:&state frame:Frame() reason:nil] && state.automation.fourEnemyTimingKnown &&
            state.automation.fourEnemyDueMask==2,"the native survival pair can keep a zero-HP enemy in the scheduler");
        Put<uint8_t>(second+60,0);
        Check([engine readSmartOnce:&state frame:Frame() reason:nil] && state.automation.fourEnemyTimingKnown &&
            !PHFourEnemyPending(state) && !canUseCalls && !skillStartCalls && !writes,
            "an inactive enemy can no longer hold the next skill or puzzle");
    }
    for (unsigned scenario=0;scenario<8;++scenario) {
        FourRecoveryNativeFixture(); auto engine=[FourNativeSkillEngine new]; PHOrbSnapshot state{};
        const uintptr_t enemy=Impl+PHOrbEnemyOffset;
        if (scenario<3) Protected(enemy+296,scenario==1 ? UINT32_MAX : 0,0x766cfc6d);
        if (scenario==2) Put<uint16_t>(enemy+532,8); // Scheduler skips this enemy.
        if (scenario==3) Put<uint8_t>(Impl+601616,1);
        if (scenario==4) Put<uint8_t>(Impl+601616,2);
        if (scenario==5 || scenario==7) engine->enemyDueDuringCanUse=true;
        if (scenario==7) { SetSurvivalHP(200,1000); engine->changeHPDuringCanUse=true; }
        if (scenario==6) Put<uint8_t>(Header+PHOrbEnemyDispatchTextGuards[0].rva,
            uint8_t(PHOrbEnemyDispatchTextGuards[0].bytes[0]^1u));
        Check([engine readSmartOnce:&state frame:Frame() reason:nil] && PHOrbCanPreview(&state) &&
            [engine armFourRecovery:&state afterSearchFailure:NO] && [engine readFourRecovery:&state frame:Frame() reason:nil] &&
            [engine readAssistRecovery:&state frame:Frame() reason:nil] && PHOrbFourConversionBenefit(state,1)==2,
            "an ordinary preview can have a charged conversion while native enemy actions are still due");
        Check(state.automation.fourEnemyTimingKnown==(scenario!=4) &&
            PHFourEnemyPending(state)==(scenario<2 || scenario==3),
            "zero or negative countdown and pending completion block preparation, flag 8 suppresses dispatch");
        NSDictionary *trace=nil;
        const auto result=[engine useFourConversion:1 expected:&state frame:Frame() diagnostics:&trace reason:nil];
        Check(result==(scenario==2 ? PHOrbSkillStarted : scenario==7 ? PHOrbSkillRejected : PHOrbSkillUnavailable) && !writes &&
            canUseCalls==unsigned(scenario==2 || scenario==5 || scenario==7) && skillStartCalls==unsigned(scenario==2),
            "uncertain or pending enemy effects cannot reach native start, including a change during can-use");
        if (scenario==7) Check([trace[@"reasonCode"] isEqual:@"source-changed-after-can-use"],
            "a simultaneous HP change remains a rejection when the scheduler becomes pending");
        if (scenario==5) Check([trace[@"reasonCode"] isEqual:@"enemy-not-clear-after-can-use"] &&
            [trace[@"afterCanUse"][@"enemyDueMask"] unsignedIntValue]==1 &&
            [engine useFourConversion:1 expected:&state frame:Frame() diagnostics:nil reason:nil]==PHOrbSkillRejected && canUseCalls==1,
            "a native eligibility check still spends the single attempt if the scheduler changes");
        [engine armFourRecovery:nullptr afterSearchFailure:NO];
    }
    for (unsigned fault=0;fault<7;++fault) {
        FourRecoveryNativeFixture(); auto engine=[FourNativeSkillEngine new]; PHOrbSnapshot state{};
        SetSurvivalHP(fault==1 ? 1000 : 200,1000);
        SetSkillRecord(1001,117,{0,0,0,50}); ObservationSetCooldown(1001,1,4,0);
        SetSurvivalOptions(fault==2 ? "regendn:0" : fault==3 ? "regendn:bad" : "ReGeNdN:5000|regendn:10000");
        if (fault==4) engine->changeHPDuringCanUse=true;
        if (fault==5) skillAvailable=false;
        if (fault==6) Put<uint8_t>(Header+PHOrbFourHealGuardRVA,0);
        Check([engine readSmartOnce:&state frame:Frame() reason:nil] &&
            [engine armFourRecovery:&state afterSearchFailure:NO] && [engine readFourRecovery:&state frame:Frame() reason:nil] &&
            [engine readAssistRecovery:&state frame:Frame() reason:nil],"native healing reads the fixed roster and protected HP");
        NSDictionary *trace=nil;
        const auto result=[engine useFourHealing:1 expected:&state frame:Frame() diagnostics:&trace reason:nil];
        Check(result==(!fault ? PHOrbSkillStarted : fault==4 ? PHOrbSkillRejected : PHOrbSkillUnavailable) &&
            skillStartCalls==unsigned(!fault) && !writes,
            "full HP, suppressed/unknown healing, source mutation, native refusal and code mismatch never start healing");
        if (!fault) Check(state.fourSkills.healRate==5000 && PHOrbFourHealingBenefit(state,1)==250 &&
            [trace[@"purpose"] isEqual:@"hp-recovery"],"first native regendn option and HP purpose are retained");
        if (fault==5) Check([engine useFourHealing:1 expected:&state frame:Frame() diagnostics:nil reason:nil]==PHOrbSkillRejected &&
            canUseCalls==1,"one native refusal cannot be retried as a second healing attempt");
        [engine armFourRecovery:nullptr afterSearchFailure:NO];
    }
    for (uint32_t selection:{0u,UINT32_MAX,123u,UINT32_MAX-1}) {
        FourRecoveryNativeFixture(); auto engine=[FourNativeSkillEngine new]; PHOrbSnapshot state{};
        const uintptr_t member=Impl+PHBattleMemberOffset+PHBattleMemberStride;
        Put<uint32_t>(member+PHOrbSkillOverrideOffset,selection);
        const bool ready=[engine readSmartOnce:&state frame:Frame() reason:nil] &&
            [engine armFourRecovery:&state afterSearchFailure:NO] && [engine readFourRecovery:&state frame:Frame() reason:nil] &&
            [engine readAssistRecovery:&state frame:Frame() reason:nil];
        Check(ready,"4P first-use selection fixture reads an unmodified body-only member");
        NSDictionary *attempt=nil; NSString *reason=nil;
        const auto result=[engine useFourConversion:1 expected:&state frame:Frame() diagnostics:&attempt reason:&reason];
        const bool allowed=selection==0 || selection==UINT32_MAX;
        Check(result==(allowed ? PHOrbSkillStarted : PHOrbSkillUnavailable) &&
            canUseCalls==unsigned(allowed) && skillStartCalls==unsigned(allowed) && !writes &&
            Load<uint32_t>(reinterpret_cast<uint8_t *>(member+PHOrbSkillOverrideOffset))==selection,
            "zero and -1 reach native body dispatch without writes; explicit/unknown overrides never do");
        if (allowed) Check(selectionAtCanUse==selection && selectionAtStart==selection && sourceAtStart==0 &&
            effectiveStartedSkill==state.fourSkills.members[1].activeSkill && effectsStartedSkill==effectiveStartedSkill,
            "native resolution and composite effect source agree on the fixed body for either default selection");
        Check([attempt[@"reasonCode"] isEqual:allowed ? @"started" : @"selection-override"] &&
            [attempt[@"nativeCanUseCalled"] boolValue]==allowed && [attempt[@"nativeStartCalled"] boolValue]==allowed &&
            [attempt[@"before"][@"selection"] intValue]==int32_t(selection) &&
            [NSJSONSerialization isValidJSONObject:attempt] && (allowed ? !reason : reason.length>0),
            "skill diagnostics distinguish a local gate from an actual native can-use call");
        [engine armFourRecovery:nullptr afterSearchFailure:NO];
    }
    for (unsigned fault=0;fault<4;++fault) {
        FourRecoveryNativeFixture(); auto engine=[FourNativeSkillEngine new]; PHOrbSnapshot state{};
        SetSkillRecord(900,169,{6,2000,25});
        SetSkillRecord(1001,71,{4,5,-1}); ObservationSetCooldown(1001,1,4,0);
        const bool shortage=fault==3;
        const unsigned counts[6]={3,2,1,shortage ? 20u : 17u,shortage ? 2u : 5u,2}; unsigned cell=0;
        for (unsigned c=0;c<6;++c) for (unsigned i=0;i<counts[c];++i,++cell) {
            const uintptr_t token=Load<uintptr_t>(reinterpret_cast<uint8_t *>(Impl+PHOrbTableOffset+(cell/6*16+cell%6)*8));
            Put<uint8_t>(token,uint8_t(c));
        }
        Check([engine readSmartOnce:&state frame:Frame() reason:nil] &&
            [engine armFourRecovery:&state afterSearchFailure:!shortage && fault!=1],"spatial recovery arms the exact observed board and trigger");
        if (fault==2) {
            const uintptr_t token=Load<uintptr_t>(reinterpret_cast<uint8_t *>(Impl+PHOrbTableOffset));
            Put<uint8_t>(token,1); // A fresh read must not move failed-search authority to a different board.
        }
        Check([engine readFourRecovery:&state frame:Frame() reason:nil] && [engine readAssistRecovery:&state frame:Frame() reason:nil] &&
            [engine readEnemyCombo:&state frame:Frame() reason:nil],"spatial recovery reads current native leader and Combo evidence");
        NSDictionary *attempt=nil;
        const auto result=[engine useFourConversion:1 expected:&state frame:Frame() diagnostics:&attempt reason:nil];
        const bool allowed=!fault || shortage;
        Check(result==(allowed ? PHOrbSkillStarted : fault==1 ? PHOrbSkillUnavailable : PHOrbSkillRejected) &&
            canUseCalls==unsigned(allowed) && skillStartCalls==unsigned(allowed) && !writes &&
            [attempt[@"reasonCode"] isEqual:allowed ? @"started" : fault==1 ? @"no-benefit" : @"board-or-source-changed"],
            "only proven shortage or failed search on the same board can justify this conversion");
        [engine armFourRecovery:nullptr afterSearchFailure:NO];
    }
    for (unsigned fault=0;fault<4;++fault) {
        FourRecoveryNativeFixture(); auto engine=[FourNativeSkillEngine new]; PHOrbSnapshot state{};
        Protected(Impl+PHBattlePhaseOffset,33,0x766cfc6d);
        if (fault==1) Put<uint8_t>(Header+FourRevivalGuards[0].rva,0);
        if (fault==2) changeFourRevivalDuringRead=true;
        if (fault==3) Put<uint32_t>(Header+FourRevivalSerialRVA,UINT32_MAX^FourRevivalSerialKey);
        Check([engine read:&state frame:Frame() reason:nil] && state.valid && state.fourRevivalKnown==(fault==0) &&
            (fault || state.fourRevivalSerial==4) && !writes,
            "revival serial requires matching code, a stable paired protected value and the current metadata identity");
    }
    for (bool changed:{false,true}) {
        FourRecoveryNativeFixture(); auto engine=[FourNativeSkillEngine new]; PHOrbSnapshot state{};
        SetSkillRecord(900,169,{8,2000,25});
        SetSkillRecord(1001,116,{1002,1003}); SetSkillRecord(1002,71,{1,5,-1}); SetSkillRecord(1003,160,{1,3});
        ObservationSetCooldown(1001,1,4,0);
        const unsigned counts[6]={6,8,8,1,2,5}; unsigned cell=0;
        for (unsigned c=0;c<6;++c) for (unsigned i=0;i<counts[c];++i,++cell) {
            const uintptr_t token=Load<uintptr_t>(reinterpret_cast<uint8_t *>(Impl+PHOrbTableOffset+(cell/6*16+cell%6)*8));
            Put<uint8_t>(token,uint8_t(c));
        }
        const bool ready=[engine readSmartOnce:&state frame:Frame() reason:nil] && [engine armFourRecovery:&state afterSearchFailure:NO] &&
            [engine readFourRecovery:&state frame:Frame() reason:nil] && [engine readAssistRecovery:&state frame:Frame() reason:nil] &&
            [engine readEnemyCombo:&state frame:Frame() reason:nil];
        Check(ready && state.fourSkills.members[1].known && PHOrbFourConversionBenefit(state,1)==2,
            "native fixed-source compound plus-three conversion is readable under only the dedicated capability");
        engine->changeComboDuringCanUse=changed;
        Check([engine useFourConversion:1 expected:&state frame:Frame() diagnostics:nil reason:nil]==(changed ? PHOrbSkillRejected : PHOrbSkillStarted) &&
            skillStartCalls==(changed ? 0u : 1u) && !writes,"native Combo evidence must survive can-use before one skill dispatch");
        [engine armFourRecovery:nullptr afterSearchFailure:NO];
    }
    for (unsigned blocker=0;blocker<3;++blocker) {
        FourRecoveryNativeFixture(); auto engine=[FourNativeSkillEngine new]; PHOrbSnapshot state{};
        Protected(Impl+PHBattlePhaseOffset,8,0x766cfc6d);
        if (blocker==1) Put<uintptr_t>(Impl+PHOrbDialogOffset,Impl+64);
        if (blocker==2) Put<uint8_t>(Impl+PHOrbMoveBlockedOffset,1);
        Check([engine read:&state frame:Frame() reason:nil] && state.valid &&
            state.fourWaitReady==(blocker==0) && !PHOrbCanPreview(&state),
            "phase8 raw blocker evidence permits only passive waiting and never preview/input");
    }
    for (unsigned mutation:{1u,2u}) {
        FourRecoveryNativeFixture(); auto engine=[FourNativeSkillEngine new]; PHOrbSnapshot state{};
        Protected(Impl+PHBattlePhaseOffset,8,0x766cfc6d); changeFourWaitDuringRead=mutation;
        Check(![engine read:&state frame:Frame() reason:nil],
            "a blocker or move appearing during phase8 metadata capture cannot authorize passive waiting");
    }
    for (unsigned fault=0;fault<8;++fault) {
        FourRecoveryNativeFixture(); auto engine=[FourNativeSkillEngine new]; PHOrbSnapshot state{};
        NSString *reason=nil;
        const bool captured=[engine readSmartOnce:&state frame:Frame() reason:&reason] && PHOrbCanPreview(&state) && state.automation.valid;
        Check(captured,"4P conversion fixture captures all five fixed variants with valid catalog bounds");
        const bool armed=captured && [engine armFourRecovery:&state afterSearchFailure:NO];
        Check(armed && ![engine armFourRecovery:&state afterSearchFailure:NO],"4P conversion capability binds once to the captured local board");
        const bool observed=armed && [engine readFourRecovery:&state frame:Frame() reason:&reason];
        Check(observed,"dedicated 4P capability reads exact fixed skills and independent extra helper");
        const bool benefit=observed && [engine readAssistRecovery:&state frame:Frame() reason:&reason] && PHOrbFourConversionBenefit(state,1)==2;
        Check(benefit,"ready member conversion repairs the fixed leader's missing colour inventory");
        if (!benefit) std::fprintf(stderr,"4P conversion fixture fault=%u captured=%u armed=%u observed=%u reason=%s\n",
            fault,unsigned(captured),unsigned(armed),unsigned(observed),reason.UTF8String ?: "none");
        if (fault==1) engine->changeLeaderDuringCanUse=true;
        if (fault==2) changeChargeInCanUse=true;
        if (fault==3) changeSelectionInCanUse=true;
        if (fault==4) skillAvailable=false;
        if (fault==5) SetSkillRecord(1001,999,{});
        if (fault==6) [engine armFourRecovery:nullptr afterSearchFailure:NO];
        if (fault==7) Put<uint8_t>(Header+FourConversionGuards[0].rva,0);
        NSDictionary *attempt=nil;
        const auto result=[engine useFourConversion:1 expected:&state frame:Frame() diagnostics:&attempt reason:nil];
        Check([attempt[@"reasonCode"] length]>0 && [NSJSONSerialization isValidJSONObject:attempt],
            "every native conversion outcome preserves a serializable reason and call boundary");
        if (fault==4 || fault==7) Check([attempt[@"reasonCode"] isEqual:fault==4 ? @"native-can-use-false" : @"code-mismatch"] &&
            [attempt[@"nativeCanUseCalled"] boolValue]==(fault==4) && ![attempt[@"nativeStartCalled"] boolValue],
            "native refusal and code rejection no longer collapse into an unexplained unavailable outcome");
        if (fault==4) Check([engine useFourConversion:1 expected:&state frame:Frame() diagnostics:nil reason:nil]==PHOrbSkillRejected &&
            canUseCalls==1 && !skillStartCalls,"a native refusal also consumes this board's single native attempt");
        if (!fault) {
            Check(result==PHOrbSkillStarted && skillStartCalls==1 && canUseCalls==1 && !writes,
                "ready 4P body conversion uses the normal native dispatcher without override or packet writes");
            Check([engine useFourConversion:1 expected:&state frame:Frame() diagnostics:nil reason:nil]==PHOrbSkillRejected && skillStartCalls==1,
                "an acknowledged or ambiguous native start is never resent");
            PHOrbSnapshot pending{};
            Check([engine readFourRecovery:&pending frame:Frame() reason:nil] && pending.phase==22 && !pending.automation.window,
                "skill animation stays observable without granting a puzzle window");
            Protected(Impl+PHOrbSkillUsesOffset,1,0x6a875a8b);
            Put<uint32_t>(Impl+PHOrbEightReceiptSkillOffset,1001);
            Put<uint32_t>(Impl+PHOrbEightReceiptCatalogOffset,state.fourSkills.members[1].catalogID);
            Put<uint16_t>(Impl+PHOrbEightReceiptSlotOffset,1);
            Check([engine readFourRecovery:&pending frame:Frame() reason:nil] && pending.fourReceipt.valid &&
                pending.automation.skillUses==1 && pending.fourReceipt.slot==1,"native receipt binds exact member, root and use counter");
            // A local disconnect during animation revokes the read capability.
            Put<uint32_t>(Impl+PHOrbMultiNetworkFlagsOffset,0);
            Check(![engine readFourRecovery:&pending frame:Frame() reason:nil],"conversion waiting cannot outlive the local network window");
        } else Check(result==((fault==4 || fault==7) ? PHOrbSkillUnavailable : PHOrbSkillRejected) && !skillStartCalls && !writes,
            "changed leader semantics, charge, selection, skill or revoked intent cannot start a conversion");
        [engine armFourRecovery:nullptr afterSearchFailure:NO];
    }
    FourRecoveryNativeFixture(); auto engine=[FourNativeSkillEngine new]; PHOrbSnapshot state{};
    Put<uint8_t>(Header+FourConversionGuards[0].rva,0);
    Check([engine readSmartOnce:&state frame:Frame() reason:nil] && [engine armFourRecovery:&state afterSearchFailure:NO] &&
        [engine readFourRecovery:&state frame:Frame() reason:nil] && !state.fourSkills.members[1].known &&
        !PHOrbFourConversionBenefit(state,1) && !skillStartCalls && !writes,
        "unsupported effect code declines conversion without disabling safe board observation");
    [engine armFourRecovery:nullptr afterSearchFailure:NO];
}
