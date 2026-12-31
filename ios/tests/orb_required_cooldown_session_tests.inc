static void RecordedBlockedCooldownTest() {
    // 0.5.111-rust 7854/1 B4 G49 (72ab2dc0fdae). Isolate the last
    // required body check on the actual post-skill board.
    auto engine=[[FixedTestEngine alloc] initWithWidth:7 height:6];
    auto &state=engine->live;
    state.identity.dungeon=7854; state.identity.floor=1; state.wave=3;
    state.automation.hp=225468; state.automation.maximumHP=594833;
    state.thorns={225468,594833,0,true};
    state.remainingFrames=420; state.fps=30;
    state.spinnerCountdownKnown=true; state.spinnerCountdown=26; state.spinnerPeriodFrames=30;
    state.unmatchableTurns=4;
    auto &board=state.board;
    board.minErase=3; board.unmatchableColors=24; board.spinnerMask=512; board.spinnerColors=63;
    const char *colors="523252333415353332335553553533223055222523";
    for (unsigned i=0;i<42;++i) {
        board.types[i]=uint8_t(colors[i]-'0');
        if (UINT64_C(3022314765309)&(UINT64_C(1)<<i)) board.enhancement[i]=1031127695;
    }
    for (unsigned i : {17u,33u,38u}) {
        board.flags[i]=PHOrbFlagThorn;
        board.thornDamage[i]=4;
    }
    state.leadersValid=true; state.automation.skillUses=2;
    state.leaderNumbers[0]=state.automation.members[0].number=14501;
    state.leaderNumbers[1]=state.automation.members[5].number=14510;
    state.automation.members[0].nativeCatalogIDs[0]=14601;
    state.automation.members[5].nativeCatalogIDs[0]=14610;
    auto &leader=state.assistRecovery;
    leader.leaderSignature=77;
    leader.leaderSkillIDs[0]=67851; leader.leaderSkillIDs[1]=67881;
    leader.leaderGoalsKnown=leader.leaderShieldKnown=leader.leaderAttackGoalsKnown=leader.leaderAttackFloorKnown=true;
    leader.heartFourKnown=leader.attackAwakeningsKnown=true; leader.heartFourProviders=8;
    leader.leaderShieldMinimumCombo=leader.leaderMinimumTotalCombo=6;
    leader.leaderShieldGoals.count=2;
    leader.leaderShieldGoals.items[0]={PHOrbGoalMatch,8,1,3};
    leader.leaderShieldGoals.items[1]={PHOrbGoalMatch,32,1,3};
    leader.leaderGoals=leader.leaderShieldGoals;
    leader.leaderAttackGoals.count=1; leader.leaderAttackGoals.items[0]={PHOrbGoalPureColumn,8,1,0};
    leader.leaderGoals.items[leader.leaderGoals.count++]=leader.leaderAttackGoals.items[0];
    leader.leaderRecoveryGoals.count=1; leader.leaderRecoveryGoals.items[0]={PHOrbGoalMatch,8,2,3};
    leader.leaderRecoverySkillUses=2;
    state.automation.members[3].number=14512; state.automation.members[3].charge=3;
    engine->minimumSkillCharge[3]=4; engine->chosenSource[3]=PHOrbSkillBody; engine->chosenSkill[3]=67884;
    NSMutableDictionary *rule=CommonRescueRule();
    rule[@"slot"]=@4; rule[@"monster"]=@14512; rule[@"skill"]=@67884; rule[@"group"]=@2;
    NSMutableDictionary *settings=[AssistSettings(YES,@[],@[rule]) mutableCopy];
    settings[@"mode"]=@"leaders"; settings[@"waitRequiredSkill"]=@YES; settings[@"quality"]=@"thorough";
    settings[@"allowThornFishing"]=@YES; settings[@"allowThornsWithHeartMatch"]=@YES;
    auto session=AssistSession(engine,settings);
    Check(UntilPhase(session,engine,@"stopped") && engine->skillAttempts==1 && engine->skillOrder.empty() &&
        !engine->stages && !engine->releases && !engine->unmatchableReads && !engine->enemyComboReads,
        "G49 retains the cooldown refusal and stops before any gesture on the thorn board");
    NSDictionary *snapshot=session.snapshot, *search=snapshot[@"searchTrace"];
    NSDictionary *wait=snapshot[@"requiredSkillWait"][@"lastPlan"];
    Check([wait[@"status"] isEqual:@"blocked"] && ![wait[@"deferred"] boolValue] &&
        [wait[@"blocker"] isEqual:@"unmatchable-goal"] && [wait[@"tier"] isEqual:@"shield"] &&
        [wait[@"unmatchableColors"] isEqual:@24] && [wait[@"unmatchableTurns"] isEqual:@4] &&
        [wait[@"blockedGoal"][@"colors"] isEqual:@8] && [wait isEqual:search[@"turnObjectives"][@"skillCooldownWaitTrace"]] &&
        [search[@"goalMode"] isEqual:@"leaders"] && [search[@"turnObjectives"][@"teamTurnLeaderMinimumCombo"] isEqual:@6] &&
        [search[@"goals"] isEqual:PHOrbGoalsJSON(&leader.leaderShieldGoals)],
        "G49 records the required light clause and the full blocked mask in the same planning attempt");
    Check([search[@"status"] isEqual:@"planning-blocked"] && ![search[@"solverStarted"] boolValue] &&
        ![search[@"planAvailable"] boolValue] && !search[@"multiFishingAttempts"] && !search[@"rustSimulation"] &&
        [snapshot[@"lastSpinnerFailure"] isEqual:search] && [snapshot[@"requiredSkillStop"][@"slot"] isEqual:@4] &&
        [search[@"reason"] containsString:@"第 4 格 #14512 本體冷卻中（充能 3/4）"] &&
        [search[@"reason"] containsString:@"光／暗不可消剩 4 回合"] && [search[@"reason"] containsString:@"隊長減傷"] &&
        [snapshot[@"message"] isEqual:search[@"reason"]],
        "G49 explains the impossible shield before solver, fishing or phase comparison");
}

static void RequiredCooldownSessionTests() {
    RecordedBlockedCooldownTest();
    enum Case { WaitReady, Attribute, MissingShield, MissingHP, MissingHearts, CascadeHearts, OtherRequired,
        WrongSkill, NoDeficit, ChargeChanged, AbsorbChanged, HeldChargeChanged, StopRestart,
        KnownBound, LethalBound, SavedCombo, UpperCombo, DamageVoid, Combo, Disabled, AwokenCombo,
        AwokenProvider, UnmatchableIrrelevant, UnmatchableShield, UnmatchableLatent, ReappliedUnmatchable,
        UnmatchableHeldChange, BothDebuffs, AwokenLatentBlocked, AwokenLightHeart,
        AwokenLightBlocked, AwokenHeartBlocked, AllCases };
    for (unsigned scenario=0;scenario<AllCases;++scenario) {
        const unsigned previousFailures=failures;
        auto e=[FixedTestEngine new]; CommonTeamBoard(e,false);
        auto &s=e->live; auto &leader=s.assistRecovery;
        leader.leaderShieldKnown=leader.leaderAttackFloorKnown=leader.leaderAttackGoalsKnown=true;
        leader.leaderShieldGoals.count=1; leader.leaderShieldGoals.items[0]={PHOrbGoalMatch,2,1,3};
        leader.leaderAttackGoals=leader.leaderShieldGoals;
        s.automation.enemyEffects=scenario==Attribute ? PHOrbEnemyAttributeAbsorb : PHOrbEnemyDamageAbsorb;
        s.automation.attributeAbsorbColors=scenario==Attribute ? 2 : 0;
        s.automation.members[0].charge=2; e->minimumSkillCharge[0]=5;
        e->chosenSource[0]=PHOrbSkillBody; e->chosenSkill[0]=123;
        e->bypassAfterSkillSlotPlusOne=1;
        NSMutableDictionary *rule=[PHOrbDefaultSkillRule() mutableCopy];
        rule[@"source"]=@"body"; rule[@"skill"]=@123; rule[@"required"]=@YES;
        rule[@"enemy"]=scenario==Attribute ? @"attribute_absorb" : @"damage_absorb";
        if (scenario==DamageVoid) { rule[@"enemy"]=@"damage_void"; s.automation.enemyEffects=PHOrbEnemyDamageVoid; }
        if (scenario==Combo) {
            rule[@"enemy"]=@"combo_absorb"; s.automation.enemyEffects=PHOrbEnemyComboAbsorb;
            s.enemyCombo.turns[0]=3; s.enemyCombo.thresholds[0]=14;
        }
        if (scenario==AwokenCombo || scenario==AwokenProvider || scenario==BothDebuffs || scenario==AwokenLatentBlocked ||
            scenario>=AwokenLightHeart) {
            rule[@"enemy"]=@"none"; rule[@"status"]=@"awoken_bind";
            s.automation.enemyEffects=0; s.automation.playerEffects=PHOrbPlayerAwokenBind;
            leader.heartFourProviders=0; std::fill_n(leader.attackFour,5,0); std::fill_n(leader.attackColumn,5,0);
            if (scenario>=AwokenLightHeart) {
                leader.leaderShieldGoals.count=2;
                leader.leaderShieldGoals.items[0]={PHOrbGoalMatch,8,1,3};
                leader.leaderShieldGoals.items[1]={PHOrbGoalMatch,32,1,3};
                leader.leaderAttackUnavailable=true;
                s.board.types[6]=s.board.types[7]=s.board.types[8]=3;
                s.board.types[15]=4;
            } else if (scenario!=BothDebuffs && scenario!=AwokenLatentBlocked) {
                leader.leaderShieldGoals={}; leader.leaderShieldMinimumCombo=6;
                // Six actual groups, with a harmless equal-colour swap.
                const uint8_t cells[]={0,0,0,1,1,1, 2,2,2,3,3,3, 4,4,4,5,5,5,
                    2,3,2,3,2,3, 0,0,0,0,3,2};
                std::copy(std::begin(cells),std::end(cells),s.board.types);
                s.enemyCombo.bonus={}; s.enemyCombo.bonus.valid=true;
            }
            if (scenario==AwokenProvider) { leader.leaderShieldKnown=false; leader.leaderShieldUnavailable=true; }
        }
        if (scenario>=UnmatchableIrrelevant && scenario!=AwokenLightHeart) {
            rule[@"enemy"]=@"none"; rule[@"obstacle"]=@"unmatchable"; rule[@"unmatchableColors"]=@63;
            s.automation.enemyEffects=0; s.unmatchableTurns=3;
            s.board.unmatchableColors=scenario==UnmatchableIrrelevant || scenario==BothDebuffs ? 16 : 2;
            if (scenario==AwokenLightBlocked) s.board.unmatchableColors=8;
            if (scenario==AwokenHeartBlocked) s.board.unmatchableColors=32;
            s.unmatchableRecovery={}; s.unmatchableRecovery.valid=true; s.unmatchableRecovery.turns=3;
            if (scenario==UnmatchableLatent || scenario==ReappliedUnmatchable || scenario==UnmatchableHeldChange) {
                s.unmatchableRecovery.providers[0]=1; s.unmatchableRecovery.perColor[0]=3;
                s.unmatchableRecovery.colors[0]=1; s.unmatchableRecovery.awakenings[0]=3; s.unmatchableRecovery.latents[0]=1;
            }
        }
        NSMutableArray *rules=[NSMutableArray arrayWithObject:rule];
        if (scenario==MissingShield || scenario==KnownBound || scenario==LethalBound) {
            leader.leaderShieldKnown=false; leader.leaderShieldUnavailable=true;
        }
        if (scenario==KnownBound || scenario==LethalBound) {
            s.enemyTurn.known=true; s.enemyTurn.enemies=1; s.enemyTurn.source[0]=8;
            s.enemyTurn.damageUpper=scenario==KnownBound ? 600 : 1000; s.enemyTurn.oneHeartHealLower=200;
        }
        if (scenario==MissingHP) s.automation.hpKnown=false;
        if (scenario==MissingHearts) for (unsigned i=0;i<30;++i) if (s.board.types[i]==5) s.board.types[i]=3;
        if (scenario==CascadeHearts) {
            // Only the equal pair at 24/25 can move. The fire clears first,
            // then hearts and water each fall into their own bottom triple.
            std::fill_n(s.board.types,30,0);
            for (unsigned i:{0u,7u,14u}) s.board.types[i]=5;
            for (unsigned i:{3u,10u,17u}) s.board.types[i]=1;
        }
        if (scenario==OtherRequired) {
            NSMutableDictionary *other=[rule mutableCopy]; other[@"slot"]=@2; other[@"enemy"]=@"none"; other[@"status"]=@"member_bind";
            [rules addObject:other]; s.automation.playerEffects=PHOrbPlayerMemberBind; e->unavailableSkills[1]=YES;
        }
        if (scenario==WrongSkill) rule[@"skill"]=@124;
        if (scenario==NoDeficit) { s.automation.members[0].charge=5; e->unavailableSkills[0]=YES; }
        if (scenario==UpperCombo) s.enemyCombo.upperTurns[0]=3;
        NSMutableDictionary *settings=[AssistSettings(NO,@[@{@"kind":@"four",@"colors":@2,@"count":@1,@"length":@0}],rules) mutableCopy];
        if (scenario!=Disabled) settings[@"waitRequiredSkill"]=@YES;
        if (scenario==SavedCombo) settings[@"minimumTotalCombo"]=@20;
        auto session=AssistSession(e,settings);
        const bool blocked=scenario==MissingShield || scenario==MissingHP || scenario==MissingHearts || scenario==CascadeHearts ||
            scenario==OtherRequired || scenario==WrongSkill || scenario==NoDeficit || scenario==LethalBound || scenario==Disabled ||
            scenario==AwokenProvider || scenario==UnmatchableShield || scenario==AwokenLatentBlocked ||
            scenario==AwokenLightBlocked || scenario==AwokenHeartBlocked;
        if (blocked) {
            Check(UntilPhase(session,e,@"stopped") && !e->stages && e->skillOrder.empty(),
                "cooldown wait rejects unknown defense/HP, missing hearts, other rescue requirements and non-CD refusals");
            if (scenario==CascadeHearts) {
                NSDictionary *colors=session.snapshot[@"searchTrace"][@"colorPhases"];
                NSDictionary *phase=[colors[@"phases"] firstObject], *deficit=[phase[@"deficits"] firstObject];
#ifdef PH_ORB_RUST_SHADOW
                Check([colors[@"summarySource"] isEqual:@"rust"] &&
                    [session.snapshot[@"searchTrace"][@"rustSimulation"][@"usedPhases"] isEqual:@1],
                    "the delayed-heart deficit uses both masks from one verified phase");
#endif
                Check([colors[@"firstWaveHeartsRequired"] boolValue] && [colors[@"missingInAnyFailedPhase"] isEqual:@32] &&
                    [phase[@"deficits"] count]==1 && [deficit[@"firstWaveOnly"] boolValue] && [deficit[@"absentAllowedColors"] isEqual:@32] &&
                    [phase[@"firstWaveColors"] isEqual:@1] && [phase[@"matchedColors"] isEqual:@35],
                    "the delayed water satisfies its shield clause while the delayed hearts are reported as missing first-wave healing");
            }
        } else {
            Check(UntilPhase(session,e,@"arming") && !e->stages && e->skillOrder.empty() &&
                [session.snapshot[@"requiredSkillWait"][@"active"] boolValue] &&
                [session.snapshot[@"goalPlan"][@"skillCooldownWait"] boolValue],
                "a native cooling required body reaches the current shield/healing plan without a skill receipt");
            NSDictionary *trace=session.snapshot[@"goalPlan"][@"skillCooldownWaitTrace"];
            Check([trace[@"deferred"] boolValue] && ![trace[@"survivalKnown"] boolValue] &&
                ![trace[@"futureChargeKnown"] boolValue] &&
                [trace[@"rules"][0][@"nativeDecision"][@"bodyChargeDeficit"] isEqual:@3],
                "wait diagnostics retain the actual deficit without guessing future charge or survival");
            if (scenario==HeldChargeChanged || scenario==UnmatchableHeldChange) UntilDragging(session,e);
            if (scenario==ChargeChanged || scenario==HeldChargeChanged) ++s.automation.members[0].charge;
            if (scenario==AbsorbChanged) s.automation.enemyEffects=0;
            if (scenario==UnmatchableHeldChange) { --s.unmatchableTurns; s.unmatchableRecovery.turns=s.unmatchableTurns; }
            if (scenario==StopRestart) [session stopByUser];
            const bool revoked=scenario==ChargeChanged || scenario==HeldChargeChanged || scenario==AbsorbChanged ||
                scenario==StopRestart || scenario==UnmatchableHeldChange;
            Check(UntilPhase(session,e,revoked ? @"stopped" : @"turnWaiting") &&
                [session.snapshot[@"completed"] unsignedIntValue]==unsigned(!revoked) &&
                e->releases==unsigned(!revoked || scenario==HeldChargeChanged || scenario==UnmatchableHeldChange),
                "changed wait evidence cancels before touch or cleans up its owned held orb");
            if (scenario==WaitReady) {
                s.automation.members[0].charge=3;
                Check(NextOrbTurn(session,e) && e->skillOrder.empty() && e->releases==2,
                    "the next observed turn rereads a still-cooling body and waits once more");
                s.automation.members[0].charge=5;
                Check(NextOrbTurn(session,e) && e->skillOrder==std::vector<NSUInteger>{0} && e->releases==3 &&
                    ![session.snapshot[@"requiredSkillWait"][@"active"] boolValue] &&
                    ![session.snapshot[@"goalPlan"][@"skillCooldownWait"] boolValue],
                    "actual native readiness casts absorb bypass first and restores the ordinary attack recipe");
            }
            if (scenario==AwokenCombo)
                Check([session.snapshot[@"searchTrace"][@"totalCombo"][@"target"] isEqual:@6] &&
                    [session.snapshot[@"searchTrace"][@"evaluation"][@"firstWaveCombos"] unsignedIntValue]>=6,
                    "awoken bind keeps a six-Combo shield without crediting suppressed awakenings");
            if (scenario==AwokenLightHeart)
                Check([session.snapshot[@"goalPlan"][@"teamTurnTier"] isEqual:@"shield"] &&
                    [session.snapshot[@"goalPlan"][@"goals"] isEqual:@[
                        @{@"kind":@"match",@"colors":@8,@"count":@1,@"length":@3},
                        @{@"kind":@"match",@"colors":@32,@"count":@1,@"length":@3}]],
                    "awoken-bound light/heart leaders wait with both independent triple shields and no T-attack demand");
            if (scenario==UnmatchableLatent || scenario==ReappliedUnmatchable)
                Check([[session.snapshot[@"executionHistory"] lastObject][@"releaseEvaluation"][@"unmatchableRecoveryPredicted"] boolValue],
                    "a required cooldown wait uses a current effective latent to unlock the shield color");
            if (scenario==UnmatchableLatent) {
                NSDictionary *search=session.snapshot[@"searchTrace"];
                NSDictionary *execution=[session.snapshot[@"executionHistory"] lastObject];
                NSDictionary *phase=[search[@"colorPhases"][@"phases"] firstObject];
                Check([phase[@"unmatchableRecoveryPredicted"] boolValue] && [phase[@"recoveredColors"] isEqual:@2] &&
                    [phase[@"recoveryHeartFours"] isEqual:@0] && !([phase[@"firstWaveColors"] unsignedIntValue] & 2) &&
                    ([phase[@"matchedColors"] unsignedIntValue] & 2) && [execution[@"colorPhases"] isEqual:search[@"colorPhases"]],
                    "the cooldown turn retains the prediction and credits water only after the first removal");
#ifdef PH_ORB_RUST_SHADOW
                NSDictionary *rust=search[@"rustSimulation"];
                Check([rust[@"abiVersion"] isEqual:@5] && [rust[@"status"] isEqual:@"match"] &&
                    [rust[@"matchedPhases"] isEqual:@1] && [rust[@"usedPhases"] isEqual:@1] &&
                    [rust[@"summarySource"] isEqual:@"rust"] && [rust[@"comparisonMicros"] isKindOfClass:NSNumber.class] &&
                    [execution[@"search"][@"rustSimulation"] isEqual:rust],
                    "the verified recovery phase and comparison time belong to this execution");
#endif
            }
            if (scenario==ReappliedUnmatchable) {
                Check(NextOrbTurn(session,e) && e->releases==2 && e->skillOrder.empty(),
                    "known residual or reapplied unmatchable starts a fresh plan rather than interrupting opted-in Auto");
                NSDictionary *prior=session.snapshot[@"executionHistory"][0][@"unmatchableRecovery"];
                Check([prior[@"status"] isEqual:@"replan-required"] && ![prior[@"actualConfirmed"] boolValue],
                    "continued Auto never calls a residual debuff an observed latent success");
            }
            if (scenario==StopRestart) {
                [session queueAutomatic];
                Check(UntilPhase(session,e,@"turnWaiting") && e->releases==1 && e->skillOrder.empty(),
                    "restart requires a fresh native refusal and preserves the unspent skill");
            }
        }
        if (failures!=previousFailures)
            std::fprintf(stderr,"Cooldown scenario %u failed: %s\n",scenario,[session.snapshot.description UTF8String]);
        [session queueStop:@"end required skill cooldown fixture"];
    }
    std::printf("Required skill cooldown wait Session tests: passed (%u scenarios)\n",unsigned(AllCases));
}
