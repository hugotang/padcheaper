// Session-owned diagnostic histories and public snapshot assembly.
// Snapshot retains bounded readiness, failed-search and mechanism-success
// evidence. These in-memory records add no native reads or actions.
- (void)recordReadIssue:(const PHOrbSnapshot *)state reason:(NSString *)reason multiplayer:(BOOL)multiplayer {
    _lastReadIssue = ReadIssueTrace(*state, reason, _openingStep + (_openingInFlight ? 1 : 0),
        _auto.active(), _phase, _searchTrace[@"generation"] ?: @0, multiplayer);
}
- (NSDictionary *)eightProgressTrace {
    const auto &r = _eightLastObserved.eightReceipt;
    return @{@"sameMatch":@(PHOrbSameEightMatch(&_eightHistory,&_live)),@"resumes":@(_eightResumes),
        @"skillPending":@(_eightSkillPending),@"skillStarted":@(_eightSkillStarted),
        @"skillAcknowledged":@(_eightSkillAcknowledged),@"skillSettled":@(_eightSkillSettled),
        @"pendingSlot":@(_eightSkillPending ? _eightSlot + 1 : 0),
        @"beforeTotalUses":@(_eightSkillBefore.automation.skillUses),
        @"confirmedTotalUses":@(_eightSkillAfter.automation.skillUses),
        @"latestTotalUses":@(_eightLastObserved.automation.skillUses),
        @"receipt":@{@"valid":@(r.valid),@"skill":@(r.skill),@"catalogID":@(r.catalogID),
            @"slot":@(r.valid ? r.slot + 1 : 0),@"source":@(r.source)},
        @"floor":@(_live.wave + 1),@"sequence":_eightPlan.sequence ?: @[],
        @"sequenceStep":@(_eightPlan.step),@"sequenceCount":@(_eightPlan.sequence.count),@"recoveryCursor":@(_eightPlan.cursor),
        @"attemptedSlots":@(_eightTurn.attemptedSlots),@"boardSubmitted":@(_eightBoardSubmitted),
        @"guideEnabled":@(PHOrbEightGuideEnabled(_activeProfile[@"activity"])),@"guidePrepared":@(_eightPlan.guidePrepared),
        @"guideSequence":@(_eightPlan.guide),@"floorSkillMask":@(_live.wave < _eightFloorSkillMask.size() ? _eightFloorSkillMask[_live.wave] : 0),
        @"firstPuzzle":_eightFirstPuzzle ?: @{},
        @"firstBlocked":_eightFirstBlocked ?: @{},@"lastBlocked":_eightLastBlocked ?: @{},@"preparation":_eightPrep.trace ?: @{},
        @"preparationUsed":@(_eightPrep.used),@"preparationAwaiting":@(_eightPrep.awaiting),
        @"preparationDeclined":@(_eightTurn.preparationDeclined),
        @"lastStop":_eightLastStop ?: @{}};
}

- (void)recordSpinnerSummary:(NSDictionary *)record {
    NSDictionary *board = record[@"startBoard"] ?: record[@"board"];
    const uint64_t mask = [board[@"spinnerMask"] unsignedLongLongValue];
    if (!mask) return;
    NSDictionary *search = record[@"capturedSearch"] ?: record[@"search"] ?: record;
    NSDictionary *evaluation = record[@"startBoard"] ? record[@"releaseEvaluation"] : record[@"evaluation"];
    NSDictionary *phases = record[@"colorPhases"];
    NSArray *path = record[@"path"];
    // colorPhases covers the entire predicted path. An acknowledged cleanup
    // can release a prefix that never reached those leader conditions.
    // The phase detail table uses the representative take colors. A route
    // with several allowed takes proves the selected goals for every take,
    // but a relaxed tier may satisfy the original leader only by chance.
    const bool representativeOnly = [phases[@"takeCombinationCount"] unsignedIntValue] > 1;
    id predictedLeader = representativeOnly ? NSNull.null : phases[@"originalLeaderMet"] ?: NSNull.null;
    const bool usePrediction = record[@"startBoard"] ? [record[@"status"] isEqual:@"released"] &&
        [record[@"releaseConfirmed"] boolValue] && [record[@"confirmedSteps"] unsignedIntegerValue] + 1 == path.count &&
        evaluation.count : ![record[@"status"] isEqual:@"cancelled"];
    // A single take is encoded by fishCell/fishColor, without an exchange list.
    const NSUInteger takes = [record[@"fishing"] boolValue] ? std::max<NSUInteger>(1,[record[@"fishingExchanges"] count]) : 0;
    id deadline = [search[@"deadlineKnown"] boolValue] ? search[@"deadline"] : nil;
    NSDictionary *summary = @{@"generation":record[@"generation"], @"dungeon":record[@"dungeon"], @"floor":record[@"floor"],
        @"wave":record[@"wave"], @"turn":record[@"turn"], @"observedTurn":record[@"observedTurn"] ?: NSNull.null,
        @"scope":record[@"scope"], @"tier":search[@"turnObjectives"][@"teamTurnTier"] ?: NSNull.null,
        @"teamTurnFallback":search[@"turnObjectives"][@"teamTurnFallback"] ?: NSNull.null,
        @"recoveryInventory":search[@"turnObjectives"][@"recoveryInventory"] ?: NSNull.null,
        @"width":board[@"width"], @"height":board[@"height"], @"spinnerMask":@(mask), @"spinnerColors":board[@"spinnerColors"],
        @"spinnerCount":@(__builtin_popcountll(mask)), @"phaseCount":phases[@"phaseCount"] ?: NSNull.null,
        @"phaseScope":phases[@"scope"] ?: NSNull.null, @"evaluationScope":evaluation[@"scope"] ?: NSNull.null,
        @"takeCombinationCount":phases[@"takeCombinationCount"] ?: NSNull.null,
        @"cppVerifiedPhaseCount":search[@"cppVerifiedPhaseCount"] ?: NSNull.null,
        @"hazardFishingSelected":search[@"hazardFishingSelected"] ?: @NO,
        @"status":record[@"status"], @"reason":record[@"reason"] ?: @"", @"releaseConfirmed":record[@"releaseConfirmed"] ?: @NO,
        @"fishing":record[@"fishing"] ?: NSNull.null, @"plannedTakes":path.count ? @(takes) : (id)NSNull.null,
        @"steps":path.count ? @(path.count-1) : (id)NSNull.null, @"confirmedSteps":record[@"confirmedSteps"] ?: NSNull.null,
        @"peakWorkers":search[@"beamExpansion"][@"peakWorkers"] ?: NSNull.null, @"spinnerGuide":search[@"spinnerGuide"] ?: @{},
        @"elapsedMS":search[@"elapsedMS"] ?: NSNull.null, @"totalElapsedMS":search[@"totalElapsedMS"] ?: NSNull.null,
        @"stageTiming":search[@"stageTiming"] ?: @{},
#ifdef PH_ORB_RUST_SHADOW
        @"rustSimulation":RustReportForGeneration(search[@"rustSimulation"],record[@"generation"]),
        @"rustInventory":RustReportForGeneration(search[@"rustInventory"],record[@"generation"]),
        @"rustFishingTiming":RustReportForGeneration(search[@"rustFishingTiming"],record[@"generation"]),
#endif
        @"budgetMS":search[@"budgetMS"] ?: NSNull.null, @"selectedBudgetMS":search[@"selectedBudgetMS"] ?: NSNull.null,
        @"deadline":deadline ?: NSNull.null, @"predictedOriginalLeaderMet":predictedLeader,
        @"originalLeaderMet":usePrediction ? predictedLeader : NSNull.null,
        @"originalLeaderSource":usePrediction && predictedLeader != NSNull.null ? (phases[@"source"] ?: NSNull.null) : NSNull.null,
        @"goalsMet":evaluation[@"goalsMet"] ?: NSNull.null, @"combos":evaluation[@"combos"] ?: NSNull.null,
        @"firstWaveCombos":evaluation[@"firstWaveCombos"] ?: NSNull.null, @"firstWaveColors":evaluation[@"firstWaveColors"] ?: NSNull.null,
        @"firstWaveFourColors":evaluation[@"firstWaveFourColors"] ?: NSNull.null,
        @"firstWaveHeartOrbs":evaluation[@"firstWaveHeartOrbs"] ?: NSNull.null, @"heartFours":evaluation[@"heartFours"] ?: NSNull.null};
    // Replace a preview with its acknowledgement. A tier retry gets a new
    // generation, so its failure and the subsequent release stay distinct.
    if ([_spinnerHistory.lastObject[@"generation"] isEqual:record[@"generation"]]) [_spinnerHistory removeLastObject];
    if (_spinnerHistory.count >= 16) [_spinnerHistory removeObjectAtIndex:0];
    [_spinnerHistory addObject:summary];
}
// Commit the acknowledgement and any same-turn follow-up evidence together.
// Intermediate drag samples stay in the short execution history only.
- (void)storeExecutionOutcome:(NSDictionary *)execution {
    _executionHistory[_executionHistory.count - 1] = [execution copy];
    if (![execution[@"startBoard"][@"spinnerMask"] unsignedLongLongValue]) return;
    NSMutableDictionary *record = [execution mutableCopy];
    if ([_searchTrace[@"generation"] isEqual:record[@"generation"]]) record[@"capturedSearch"] = _searchTrace;
    if ([record[@"status"] isEqual:@"released"] && [record[@"releaseConfirmed"] boolValue])
        _lastSpinnerSuccess = [record copy];
    else _lastSpinnerFailure = [record copy];
    [self recordSpinnerSummary:record];
}
- (void)rememberFailedSearch {
    if (![@[@"planning-blocked", @"assist-unavailable", @"enemy-counter-unavailable", @"window-closed",
        @"unmatchable-recovery-unavailable", @"unmatchable-recovery-bonus-unsupported", @"total-combo-unavailable",
        @"insufficient-orbs", @"incompatible-goals", @"goals-unmet", @"unsafe", @"no-route", @"invalid", @"failed",
        @"replay-failed", @"insufficient-release-hp", @"team-evidence-unavailable", @"leader-source-changed"] containsObject:_searchTrace[@"status"]]) return;
    // Diagnostic evidence only. Later successful searches and config reloads
    // must not erase the most recent failed attempt in this session.
    _lastFailedSearch = _searchTrace;
    if ([_searchTrace[@"board"][@"spinnerMask"] unsignedLongLongValue]) {
        _lastSpinnerFailure = _searchTrace;
        // Rank the entire search, including failed retries before a tier handoff.
        // The same generation can publish a more precise reason after replay.
        const uint64_t elapsed = [_searchTrace[@"totalElapsedMS"] unsignedLongLongValue];
        const uint64_t longest = [_slowestSpinnerFailure[@"totalElapsedMS"] unsignedLongLongValue];
        const bool sameSearch = [_slowestSpinnerFailure[@"generation"] isEqual:_searchTrace[@"generation"]];
        const bool soloBattle = _skillEvidenceBound && !_traceOrigin.multiplayerDisabled &&
            _traceOrigin.multiplayer.kind == PHOrbMultiplayerNone &&
            PHBattleIsSinglePlayer(_traceOrigin.identity.entryMode, _traceOrigin.identity.multiplayer) &&
            PHBattleSameIdentity(&_skillEvidenceIdentity, &_traceOrigin.identity);
        if (soloBattle && [_searchTrace[@"solverStarted"] boolValue] && elapsed &&
            (elapsed > longest || (elapsed == longest && sameSearch))) {
            _slowestSpinnerFailure = _searchTrace;
        }
        [self recordSpinnerSummary:_searchTrace];
    }
}
- (void)recordPlanningStatus:(NSString *)status reason:(NSString *)reason {
    // The capture is created before mechanism reads or plan validation. A
    // blocked attempt must not borrow a previous route, evaluation or board.
    NSMutableDictionary *trace = [_searchTrace mutableCopy];
    trace[@"thorns"] = ThornBudgetTrace(_solveOptions);
    PHOrbGoalSet goals{};
    const BOOL goalsKnown = PHOrbReadGoals(_goalPlan[@"goals"], &goals);
    if (goalsKnown) ApplyPlannedGoalScope(_goalPlan,goals);
    trace[@"status"] = status; trace[@"solverStarted"] = @([status isEqual:@"searching"]);
    trace[@"reason"] = reason ?: @""; trace[@"planAvailable"] = _goalPlan[@"available"] ?: @NO;
    if (_goalPlan[@"leaderSource"]) trace[@"leaderSource"] = _goalPlan[@"leaderSource"];
    const auto &leader = _preview.assistRecovery;
    if (leader.valid && leader.leaderSkillIDs[0] && leader.leaderSkillIDs[1])
        trace[@"leaderSkillIDs"] = @[@(leader.leaderSkillIDs[0]),@(leader.leaderSkillIDs[1])];
    if (leader.valid && (leader.leaderRecoveryGoals.count || leader.leaderRecoverySkillUses)) {
        trace[@"leaderRecovery"] = @{@"goals":PHOrbGoalsJSON(&leader.leaderRecoveryGoals),
            @"skillUsesRequired":@(leader.leaderRecoverySkillUses), @"observedSkillUses":@(_preview.automation.skillUses)};
    }
    trace[@"goalsKnown"] = @(goalsKnown); trace[@"goals"] = PHOrbGoalsJSON(&goals);
    trace[@"minimumFirstWaveCombos"] = @(goals.minimumFirstWaveCombos);
    trace[@"comboFirstWaveRequired"] = @(goals.comboFirstWave);
    trace[@"goalCount"] = @(goals.count);
#ifdef PH_ORB_RUST_SHADOW
    if (goalsKnown) trace[@"rustInventory"] = RustInventoryTrace(_preview.board,goals,trace[@"generation"]);
    else [trace removeObjectForKey:@"rustInventory"];
#endif
    const unsigned requiredHeartTakes = [_goalPlan[@"recoveryInventory"][@"requiredTakes"] unsignedIntValue];
    if (requiredHeartTakes && [status isEqual:@"searching"])
        trace[@"ordinarySearchSkipped"] = @"recovery-heart-exchange-required";
    if (_preview.multiplayer.kind==PHOrbMultiplayerFour) {
        trace[@"fourSkillRecovery"]=_fourPuzzle ? (_fourRecoveryTrace ?: @{}) : @{@"status":@"manual-no-skills"};
        trace[@"fourComboBeforeAttack"]=@(_solveOptions.activity.comboBeforeAttack);
        trace[@"fourPreferFirstWaveCombos"]=@(_solveOptions.activity.preferFirstWaveCombos);
        trace[@"fourPreferHeartFour"]=@(_solveOptions.activity.preferHeartFour);
        trace[@"fourPreferHeartThree"]=@(_solveOptions.activity.preferHeartThree);
        trace[@"fourPreferHeartRecovery"]=@(_solveOptions.activity.preferHeartRecovery);
        trace[@"fourPreferLongMatchAttack"]=@(_solveOptions.activity.preferLongMatchAttack);
        trace[@"fourSharedDeadline"]=@(_fourSolveDeadline);
    }
    trace[@"cascadeShapes"] = @{@"requested":@(_allowCascadeShapes), @"effective":@(_solveOptions.allowCascadeShapes),
        @"refillPossible":@(_solveOptions.cascadeRefillPossible),
        @"scope":!_solveOptions.allowCascadeShapes ? @"first-wave-only" :
            _solveOptions.cascadeRefillPossible ? @"existing-orbs-prediction" : @"native-no-skyfall",
        @"reason":_cascadeShapeReason ?: @"awaiting-board", @"noSkyfallKnown":@(_preview.noSkyfall.known),
        @"stageFlag":@(_preview.noSkyfall.stageFlag), @"skillTurns":@(_preview.noSkyfall.skillTurns),
        @"randomDropsPredicted":@NO};
    trace[@"turnObjectives"]=[_goalPlan dictionaryWithValuesForKeys:@[@"goalPriorityOrder",@"fourLongMatchAttackPreference",@"teamTurnActive",@"teamTurnRecovery",
        @"teamTurnOriginalGoals",@"teamTurnPreserveRequiredGoals",@"teamTurnLeaderGoals",@"teamTurnLeaderRequired",@"teamTurnLeaderReduced",@"teamTurnLeaderPartial",
        @"teamTurnLeaderMinimumCombo",@"teamTurnLeaderSkillUsesRequired",@"teamTurnObservedSkillUses",
        @"teamTurnReason",@"teamTurnLeaderShieldGoals",@"teamTurnTier",@"teamTurnThreat",@"teamTurnNeedsFirstHearts",
        @"teamTurnFallback",@"recoveryInventory",
        @"teamTurnAttackStatus",@"teamTurnAttackGoals",@"skillCooldownWait",@"skillCooldownWaitTrace",@"healingPreferenceActive",@"healingEstimateReason",
        @"healingTarget",@"healingNormalRCV",@"healingFourRCV",@"healingEstimateScope",@"healingSurvivalAuthorized"]];
    NSMutableArray *fours=[NSMutableArray array], *columns=[NSMutableArray array];
    NSMutableArray *members=[NSMutableArray array], *scales=[NSMutableArray array];
    const auto &roster=_solveOptions.attack.roster;
    if (roster.known) for (unsigned i=0;i<6;++i) {
        const auto &m=roster.members[i];
        if (!m.number) continue;
        [members addObject:@{@"slot":@(i+1),@"number":@(m.number),
            @"attributeATK":@[@(m.attribute[0]),@(m.attribute[1]),@(m.attribute[2]),@(m.attribute[3]),@(m.attribute[4])],
            @"four":@(m.four),@"l":@(m.ell),@"t":@(m.tee),@"cross":@(m.cross),@"square":@(m.square),
            @"combo7":@(m.combo7),@"combo10":@(m.combo10),@"combo14":@(m.combo14),@"combo15":@(m.combo15),
            @"link12":@(m.link12),@"rainbow":@[@(m.rainbow[0]),@(m.rainbow[1]),@(m.rainbow[2])],
            @"masterRainbow":@(m.masterRainbow),
            @"paired":@[@(m.paired[0]),@(m.paired[1]),@(m.paired[2])],
            @"columns":@[@(m.column[0]),@(m.column[1]),@(m.column[2]),@(m.column[3]),@(m.column[4])]}];
    }
    if (roster.known) for (unsigned i=0;i<roster.scaleCount;++i) {
        const auto &s=roster.scales[i];
        [scales addObject:@{@"colors":@(s.colors),@"minimum":@(s.minimum),@"maximum":@(s.maximum),@"base":@(s.base),@"step":@(s.step)}];
    }
    for (unsigned c=0;c<5;++c) { [fours addObject:@(_solveOptions.attack.four[c])]; [columns addObject:@(_solveOptions.attack.column[c])]; }
    trace[@"attackPreference"]=@{@"fourWeights":fours,@"columnWeights":columns,@"minimal":@(_solveOptions.attack.minimal),
        @"baselineKnown":@(roster.known),@"members":members,@"leaderScaling":scales,
        @"teamRowBonus":@[@(roster.rowBonus[0]),@(roster.rowBonus[1]),@(roster.rowBonus[2]),@(roster.rowBonus[3]),@(roster.rowBonus[4])],
        @"baselineSignature":@(_solveOptions.attack.roster.signature),@"comboAdjustment":@(_solveOptions.attack.comboAdjustment),
        @"baselineScope":@"first-wave-member-atk-awakenings-supported-leader-scaling-no-final-damage",
        @"masterRainbowPolicy":@"native-effective-holders-route-time-existing-orb-colors-follow-up-tiebreak",
        @"masterTiming":@{@"known":@(_solveOptions.attack.masterTiming.known),
            @"limitFrames":@(_solveOptions.attack.masterTiming.limitFrames),
            @"elapsedFrames":@(_solveOptions.attack.masterTiming.elapsedFrames),
            @"framesPerMove":@(_solveOptions.attack.masterTiming.framesPerMove),
            @"releaseFrames":@(_solveOptions.attack.masterTiming.releaseFrames),
            @"singleWaitFrames":@(_solveOptions.attack.masterTiming.singleWaitFrames),
            @"multiWaitFrames":@(_solveOptions.attack.masterTiming.multiWaitFrames),
            @"settleFrames":@(_solveOptions.attack.masterTiming.settleFrames)},
        @"nativeFourPlayerScoreKnown":@NO,@"damageEstimated":@NO};
    const bool fishingOnce = _oneShot && _oneShotBound && PHOrbSameTurn(&_oneShotOrigin,&_preview);
    NSString *multi = _solveOptions.fixedBoard.unmatchableRecoveryColors ? @"unmatchable-recovery-ordinary-only" :
        MultiFishingEligibilityReason(_preview,fishingOnce,_auto.active(),_solveOptions.allowThornFishing,requiredHeartTakes);
    trace[@"multiFishingEligibilityReason"] = multi;
    NSString *hazard = [self hazardFishingEligibility:&_preview requiredHearts:requiredHeartTakes steps:_solveOptions.steps];
    trace[@"hazardFishingEligibilityReason"] = hazard;
    trace[@"fishingEligibilityReason"] = [hazard isEqual:@"eligible"] ? hazard :
        _solveOptions.fixedBoard.unmatchableRecoveryColors || requiredHeartTakes > 1 || [multi isEqual:@"eligible"] ? multi :
            FishingEligibilityReason(_preview,fishingOnce,_auto.active());
    if ([status isEqual:@"searching"] && [hazard isEqual:@"eligible"] && RequiredBombReturns(_preview.board))
        trace[@"ordinarySearchSkipped"] = @"bomb-return-required";
    trace[@"fishingNotAttemptedReason"] = [status isEqual:@"searching"] ? @"search-pending" : @"planning-blocked";
    trace[@"soloRetrySkipped"] = PHBattleIsSinglePlayer(_preview.identity.entryMode,_preview.identity.multiplayer) ?
        @"search-not-completed" : @"not-single-player";
    PHOrbSolveOptions colorOptions = _solveOptions; colorOptions.goals = goals;
    trace[@"colorRecoveryEligibilityReason"] = @(PHOrbColorRecoveryEligibilityReason(_preview.board,colorOptions));
    trace[@"colorRecoveryConfiguredPasses"] = @(colorOptions.recoveryPasses);
    trace[@"baseGoals"] = _goalPlan[@"enemyCounterBaseGoals"] ?: _goalPlan[@"assistRecoveryBaseGoals"] ?: trace[@"goals"];
    const bool relaxedTotal = ![_goalPlan[@"teamTurnPreserveRequiredGoals"] boolValue] &&
        ([_goalPlan[@"teamTurnTier"] isEqual:@"shield"] || [_goalPlan[@"teamTurnTier"] isEqual:@"leader-attack"] ||
         [_goalPlan[@"teamTurnTier"] isEqual:@"unshielded-attack"]);
    trace[@"totalCombo"] = @{ @"target":_goalPlan[@"totalComboTarget"] ?: @(_fixedOnceActive || _fourPuzzle || relaxedTotal ? 0 : _minimumTotalCombo),
        @"minimumActual":_goalPlan[@"totalComboRequired"] ?: @0, @"debit":_goalPlan[@"totalComboDebit"] ?: @0,
        @"bonusSources":_goalPlan[@"totalComboBonusSources"] ?: @[], @"bonusEvidence":_goalPlan[@"totalComboBonusEvidence"] ?: @{},
        @"message":_goalPlan[@"totalComboMessage"] ?: @"", @"blocker":_goalPlan[@"totalComboBlocker"] ?: @""};
    trace[@"enemyCountermeasure"] = @{@"comboActive":_goalPlan[@"enemyComboActive"] ?: @NO,
        @"ignoredBySetting":_goalPlan[@"enemyComboIgnored"] ?: @NO,
        @"minimumCombo":_goalPlan[@"enemyComboRequired"] ?: @0,
        @"bonusCombo":_goalPlan[@"enemyComboBonus"] ?: @0,
        @"bonusSources":_goalPlan[@"enemyComboBonusSources"] ?: @[],
        @"bonusStateKnown":_goalPlan[@"enemyComboBonusKnown"] ?: @NO,
        @"bonusEvidence":_goalPlan[@"enemyComboBonusEvidence"] ?: @{},
        @"beforeBonus":_goalPlan[@"enemyComboBeforeBonus"] ?: @0,
        @"bonusTriggersFirstRemovalOnly":_goalPlan[@"enemyComboBonusFirstWave"] ?: @NO,
        @"firstRemovalOnly":_goalPlan[@"enemyComboFirstWave"] ?: @NO,
        @"message":_goalPlan[@"enemyCounterMessage"] ?: @"", @"blocker":_goalPlan[@"enemyCounterBlocker"] ?: @"",
        @"stateKnown":@(_preview.enemyCombo.valid), @"survivalKnown":@NO};
    trace[@"stepLimit"] = @(_solveOptions.steps); trace[@"budgetMS"] = @(_solveOptions.milliseconds);
    trace[@"stageLightSearch"] = @{@"scoped":@(_stageLightQuick),
        @"stopAtFirstSolution":@(_solveOptions.stopAtFirstSolution),
        @"forbiddenMatchColors":@(_solveOptions.fixedBoard.forbiddenMatchColors),
        @"noSkyfallConfirmedForAvoidance":@(_preview.enemyCombo.avoidAttributeColors != 0)};
    if (_auto.eight()) trace[@"eightPolicy"] = @{@"guideSkills":@(PHOrbEightGuideEnabled(_activeProfile[@"activity"])),
        @"comboPriority":@(_solveOptions.activity.comboPriority),@"firstRemovalOnly":@YES,
        @"leaderAddedCombos":_goalPlan[@"leaderAddedCombos"] ?: @0,@"damageKnown":@NO,
        @"linkRewardLimit":@(_solveOptions.activity.linkRewardLimit),@"preparation":@(_eightPrep.active),
        @"attackRanking":_activeProfile[@"activity"][@"floors"] && _preview.wave < [_activeProfile[@"activity"][@"floors"] count] ?
            _activeProfile[@"activity"][@"floors"][_preview.wave][@"attack"] ?: @{} : @{},
        @"preparationPlan":_eightPrep.active ? _eightPrep.plan ?: @{} : @{}};
    trace[@"assistRecovery"] = _assistTrace;
    trace[@"unmatchableRecovery"] = _unmatchableTrace;
    trace[@"assistRecoveryL"] = _goalPlan[@"assistRecoveryActive"] ?: @NO;
    trace[@"assistRecoveryInventory"] = _goalPlan[@"assistRecoveryInventory"] ?: @[];
    trace[@"assistRecoveryBlocker"] = _goalPlan[@"assistRecoveryBlocker"] ?: @"";
    _searchTrace = [trace copy];
    [self rememberFailedSearch];
}
- (void)recordFishingTimeFailure:(FishingTimeCheck)check state:(const PHOrbSnapshot *)state limit:(double)limit {
    // Store the rejecting sample before queueStop advances the generation.
    // A later release acknowledgement may already have a reset move clock.
    NSDictionary *execution = _executionHistory.lastObject;
    if (!_recordingExecution || ![execution[@"generation"] isEqual:@(_generation)] || execution[@"fishingTimeFailure"]) return;
    NSMutableDictionary *failure = [MoveTimingTrace(*state,_executionElapsed) mutableCopy];
    failure[@"confirmedSteps"] = @(_confirmed);
    failure[@"remainingSteps"] = @(_route.count - 1 - _confirmed);
    failure[@"pendingTakes"] = check.requiredFrames ? @(check.pendingTakes) : NSNull.null;
    failure[@"observedWait"] = check.requiredFrames ? @(check.observedWait) : NSNull.null;
    if (_route.fishingExchangeCount && check.pendingTakes) failure[@"nextWaitFrames"] = @(check.nextWaitFrames);
    failure[@"requiredFrames"] = check.requiredFrames ? @(check.requiredFrames) : NSNull.null;
    failure[@"availableFrames"] = @(MultiFishingTiming(*state).remainingFrames);
    if (_route.hazardTakeColors[0] && _donorExitFrames) {
        const auto timing = MultiFishingTiming(*state);
        failure[@"conversionPending"] = @YES;
        failure[@"exitAvailableFrames"] = @(_donorExitFrames);
        failure[@"conversionWindowFrames"] = @(timing.settleFramesPerWait + timing.spinnerPeriodFrames + 1);
        failure[@"donorColor"] = @(state->board.types[_route.fishCell]);
        failure[@"donorMotion"] = @(state->orbMotion[_route.fishCell]);
        failure[@"spinnerCountdown"] = @(state->spinnerCountdown);
    }
    failure[@"executionRemainingMS"] = @(unsigned(std::max(0.0,limit - _executionElapsed) * 1000));
    NSMutableDictionary *record = [execution mutableCopy];
    record[@"fishingTimeFailure"] = [failure copy];
    _executionHistory[_executionHistory.count - 1] = [record copy];
}
- (void)recordExecution:(NSString *)status state:(const PHOrbSnapshot *)state evaluation:(NSDictionary *)evaluation {
    if (!_recordingExecution || !_executionHistory.count) return;
    NSMutableDictionary *record = [_executionHistory.lastObject mutableCopy];
    record[@"status"] = status; record[@"confirmedSteps"] = @(_confirmed);
    if (state) {
        record[@"observedPhase"] = @(state->phase);
        record[@"observedMultiplayer"] = MultiplayerTrace(*state);
        const bool sameTurn = PHOrbSameTurn(&_preview, state);
        if (sameTurn && _route.fishing && _confirmed == 1 && [status isEqual:@"dragging"])
            record[@"firstSwapClock"] = MoveTimingTrace(*state,_now - _startedAt);
        if (sameTurn) record[@"masterClock"]=@{@"known":@(state->masterClock.known),
            @"elapsedFrames":@(state->masterClock.elapsedFrames),@"limitFrames":@(state->masterClock.limitFrames),
            @"finalized":@(state->masterClock.finalized),@"nativeActivationVerified":@NO};
        if (sameTurn && record[@"fixedPlanBeforeMove"] && [status isEqual:@"release-check"])
            record[@"fixedPlanBeforeRelease"]=FixedEffectTrace(*state,record[@"fixedPlanBeforeMove"][@"stage"],@"before-release");
        const bool boardRead = HasBoardObservation(*state) && sameTurn;
        record[@"observedRead"] = !state->valid || !state->present ? @"unreadable" :
            !sameTurn ? @"different-turn" : boardRead ? @"board" : @"metadata-only";
        record[@"observedBoardPreserved"] = @(!boardRead);
        if (boardRead) {
            record[@"observedBoard"] = BoardTrace(state->board);
            record[@"observedBoardMoves"] = @(state->moves);
            if (_route.fishing && _route.allowThornFishing) {
                auto options = _solveOptions; options.thorns = state->thorns;
                record[@"observedThorns"] = ThornBudgetTrace(options);
                uint32_t damage = 0; uint8_t contacts = 0;
                const bool budget = PHOrbRemainingThornBudget(&state->board,&_route,unsigned(_confirmed),
                    &state->thorns,&damage,&contacts);
                record[@"remainingThornDamage"] = state->thorns.known ? @(damage) : NSNull.null;
                record[@"remainingThornContacts"] = @(contacts);
                record[@"remainingThornBudgetFits"] = @(budget && RemainingFishingThornBudget(*state,_route,unsigned(_confirmed)));
            }
        }
    }
    if (evaluation) record[@"releaseEvaluation"] = evaluation;
    record[@"elapsedMS"] = @(unsigned(_executionElapsed * 1000));
    _executionHistory[_executionHistory.count - 1] = [record copy];
}
- (void)beginExecutionRecord:(const PHOrbSnapshot *)state {
    PHOrbBoard predicted{};
    if (!PHOrbReplay(&_preview.board, &_route, _route.count - 1, &predicted)) return;
    NSMutableDictionary *timing = [MoveTimingTrace(_preview) mutableCopy];
    const unsigned limitMS = unsigned(RouteExecutionLimit(_preview,_route) * 1000);
    timing[@"executionLimitMS"] = @(_fixedGestureMS ? std::min(_fixedGestureMS,limitMS) : limitMS);
    NSDictionary *record = @{@"schema":@1, @"generation":@(_generation),
        @"turn":@(_auto.active() ? _auto.turn : 0), @"wave":@(_preview.wave),
        @"dungeon":@(_preview.identity.dungeon), @"floor":@(_preview.identity.floor),
        @"status":@"drag-accepted", @"goals":PHOrbGoalsJSON(&_solveOptions.goals),
        @"goalMode":_goalMode, @"leadersValid":@(_preview.leadersValid),
        @"leaderNumbers":@[@(_preview.leaderNumbers[0]), @(_preview.leaderNumbers[1])],
        @"leaderContext":LeaderTrace(_preview),
        @"scope":_auto.active() ? @"continuous" : _oneShot ? @"once" : @"preview-execute",
        @"multiplayer":MultiplayerTrace(_preview),
        @"startBoard":BoardTrace(_preview.board), @"path":RouteCells(_route),
        @"fishing":@(_route.fishing), @"fishingExchanges":FishingExchangesTrace(_route),
        @"fishCell":@(_route.fishCell), @"fishColor":@(_route.fishColor),
        @"geometryExtraExchanges":_searchTrace[@"geometryExtraExchanges"] ?: @0,
        @"evaluationScope":_route.hazardTakeColors[0] ? HazardReleaseScope :
            _route.fishingExchangeCount ? @"target-independent-other-shared-phases" : @"all-shared-spinner-phases",
        @"timing":[timing copy],
        @"search":@{@"quality":_searchTrace[@"quality"] ?: _quality, @"elapsedMS":@(_route.elapsedMS), @"budgetMS":@(_solveOptions.milliseconds),
            @"onceFollowsTemplate":@(_fixedOnceActive), @"onceSmartPlanning":@(_smartOnceActive), @"fixedStage":_fixedOnceActive ? _fixedStage[@"id"] : @"",
            @"totalCombo":_searchTrace[@"totalCombo"] ?: @{},
            @"turnObjectives":_searchTrace[@"turnObjectives"] ?: @{},
            @"attackPreference":_searchTrace[@"attackPreference"] ?: @{},
            @"fourPreferFirstWaveCombos":@(_solveOptions.activity.preferFirstWaveCombos),
            @"fourPreferHeartFour":@(_solveOptions.activity.preferHeartFour),
            @"fourPreferHeartThree":@(_solveOptions.activity.preferHeartThree),
            @"fourPreferHeartRecovery":@(_solveOptions.activity.preferHeartRecovery),
            @"fourPreferLongMatchAttack":@(_solveOptions.activity.preferLongMatchAttack),
            @"fourComboBeforeAttack":@(_solveOptions.activity.comboBeforeAttack),
            @"beamSelection":_searchTrace[@"beamSelection"] ?: @{},
            @"beamExpansion":_searchTrace[@"beamExpansion"] ?: @{},
            @"fiveGroupGuide":_searchTrace[@"fiveGroupGuide"] ?: @{},
            @"spinnerGuide":_searchTrace[@"spinnerGuide"] ?: @{},
            @"fourLeaderOutcome":_searchTrace[@"fourLeaderOutcome"] ?: @{},
            @"solveWindow":_searchTrace[@"solveWindow"] ?: @{},
            @"totalElapsedMS":_searchTrace[@"totalElapsedMS"] ?: (id)NSNull.null,
            @"stageTiming":_searchTrace[@"stageTiming"] ?: @{},
            @"hazardFishingSelected":@(_route.hazardTakeColors[0] != 0),
            @"cppVerifiedPhaseCount":_searchTrace[@"cppVerifiedPhaseCount"] ?: NSNull.null,
            @"evaluationScope":_searchTrace[@"evaluation"][@"scope"] ?: NSNull.null,
#ifdef PH_ORB_RUST_SHADOW
            @"rustSimulation":RustReportForGeneration(_searchTrace[@"rustSimulation"],@(_generation)),
            @"rustInventory":RustReportForGeneration(_searchTrace[@"rustInventory"],@(_generation)),
            @"rustFishingTiming":RustReportForGeneration(_searchTrace[@"rustFishingTiming"],@(_generation)),
#endif
            @"ignoreComboAbsorb":_searchTrace[@"ignoreComboAbsorb"] ?: @NO,
            @"enemyCountermeasure":_searchTrace[@"enemyCountermeasure"] ?: @{},
            @"stageLightSearch":_searchTrace[@"stageLightSearch"] ?: @{},
            @"selectedBudgetMS":_searchTrace[@"selectedBudgetMS"] ?: (id)NSNull.null,
            @"thornComboPriority":@(_solveOptions.thornComboPriority),
            @"allowThornsWithHeartMatch":@(_solveOptions.allowThornsWithHeartMatch), @"allowThornFishing":@(_solveOptions.allowThornFishing), @"thorns":ThornBudgetTrace(_solveOptions),
            @"allowPoisonWithHeartFour":@(_solveOptions.allowPoisonWithHeartFour),
            @"diagonal":@(_route.diagonal),
            @"evaluated":@(_route.evaluated), @"deadline":@(_route.deadlineReached), @"stepLimit":@(_solveOptions.steps),
            @"evaluationCalls":@(_route.evaluationCalls), @"evaluationCacheHits":@(_route.evaluationCacheHits),
            @"evaluationBreakdownKnown":_searchTrace[@"evaluationBreakdownKnown"] ?: @NO,
            @"searchPasses":@(_route.searchPasses), @"backtracks":@(_route.backtracks), @"exploredDepth":@(_route.exploredDepth),
            @"firstWaveCombos":@(_route.firstWaveCombos), @"comboDiversityPasses":@(_route.comboDiversityPasses),
            @"comboDiversityCandidates":@(_route.comboDiversityCandidates), @"comboDiversityRounds":@(_route.comboDiversityRounds),
            @"squareRecoveryPasses":@(_route.squareRecoveryPasses),
            @"cascadeRecoveryPasses":@(_route.cascadeRecoveryPasses),
            @"heartThreeGuidePasses":@(_route.heartThreeGuidePasses),
            @"heartFourGuidePasses":@(_route.heartFourGuidePasses),
            @"heartRecoveryGuidePasses":@(_route.heartRecoveryGuidePasses),
            @"attackAlternativePasses":@(_route.attackAlternativePasses),
            @"attackAlternativeCandidates":@(_route.attackAlternativeCandidates),
            @"attackAlternativeImprovements":@(_route.attackAlternativeImprovements),
            @"sixFourRepairPasses":@(_route.sixFourRepairPasses),
            @"sixFourRepairCandidates":@(_route.sixFourRepairCandidates),
            @"sixFourGuidePasses":@(_route.sixFourGuidePasses),
            @"sixFourGuideCandidates":@(_route.sixFourGuideCandidates),
            @"thornContacts":@(_route.thornContacts), @"thornDamage":@(_route.thornDamage)},
        @"predictedBoard":BoardTrace(predicted), @"observedBoard":BoardTrace(state->board),
        @"observedRead":@"board", @"observedBoardPreserved":@NO, @"observedBoardMoves":@(state->moves),
        @"observedPhase":@(state->phase), @"observedMultiplayer":MultiplayerTrace(*state),
        @"confirmedSteps":@0, @"releaseEvaluation":@{}, @"releaseConfirmed":@NO};
    NSMutableDictionary *withMechanic = [record mutableCopy];
    if ((_preview.board.spinnerMask || _solveOptions.fixedBoard.unmatchableRecoveryColors) &&
        [_searchTrace[@"generation"] isEqual:@(_generation)]) {
        withMechanic[@"colorPhases"] = _searchTrace[@"colorPhases"];
        withMechanic[@"observedTurn"] = _searchTrace[@"observedTurn"];
    }
    withMechanic[@"assistRecovery"] = _assistTrace;
    withMechanic[@"unmatchableRecovery"] = _unmatchableTrace;
    if (_route.fishing) withMechanic[@"dragClock"] = MoveTimingTrace(*state,_now - _startedAt);
    if (_route.hazardTakeColors[0]) {
        withMechanic[@"predictedBoardSource"] = @"representative-takes";
        withMechanic[@"fishingTiming"] = HazardFishingTimingTrace(state->board.spinnerColors,_route,MultiFishingTiming(*state));
    } else if (_route.fishingExchangeCount) {
        const auto timing = MultiFishingTiming(*state);
        const auto reserved = RouteFishingReservation(*state,_route);
        withMechanic[@"fishingTiming"] = @{@"model":FishingWaitModel(timing),
            @"minimumTakeCountdown":@(timing.minimumTakeCountdown),@"availableFrames":@(timing.remainingFrames),
            @"waitPerTakeFrames":@(PHOrbFishingWaitUpperFrames(state->board.spinnerColors,timing)),
            @"waitFramesByTake":FishingWaitsTrace(reserved.waitFramesByTake,reserved.valid ? _route.fishingExchangeCount : 0),
            @"reservationKnown":@(reserved.valid),@"requiredFrames":@(reserved.requiredFrames),
            @"takeWaitFrames":@(reserved.takeWaitFrames),@"moveFrames":@(reserved.moveFrames),
            @"settleFrames":@(reserved.settleFrames)};
    }
    if (_fixedOnceActive || (_auto.active() && _activeProfile[@"fixedPlan"]))
        withMechanic[@"fixedPlanBeforeMove"]=FixedEffectTrace(_preview,_fixedStage[@"id"],@"settled-before-search");
    record = [withMechanic copy];
    if (_executionHistory.count >= 3) [_executionHistory removeObjectAtIndex:0];
    [_executionHistory addObject:record]; _recordingExecution = true;
}
- (void)recordFixedTurnResult:(const PHOrbSnapshot *)state {
    // Only the settled native acknowledgement of this released puzzle can
    // finish its record. Idle reads, a stopped/restarted run and later turns
    // cannot fill or overwrite a historical result.
    NSDictionary *last=_executionHistory.lastObject;
    if (!state || _phase!=PHOrbSessionPhase::TurnWaiting || !_auto.sawResolve ||
        !state->valid || !state->settled || state->phase!=2 || state->moves || !state->fixedPlan.valid ||
        !PHBattleSameIdentity(&_preview.identity,&state->identity) ||
        state->wave<_preview.wave || state->wave>_preview.wave+1 ||
        !last[@"fixedPlanBeforeMove"] || last[@"fixedPlanAfterTurn"] ||
        ![last[@"releaseConfirmed"] boolValue] || ![last[@"status"] isEqual:@"released"] ||
        ![last[@"generation"] isEqual:@(_generation)] || ![last[@"turn"] isEqual:@(_auto.turn)] ||
        ![last[@"wave"] isEqual:@(_preview.wave)]) return;
    NSMutableDictionary *record=[last mutableCopy];
    record[@"fixedPlanAfterTurn"]=FixedEffectTrace(*state,last[@"fixedPlanBeforeMove"][@"stage"],@"settled-after-turn");
    [self storeExecutionOutcome:record];
}
- (NSDictionary *)snapshot {
    NSMutableArray *path = [NSMutableArray array], *goalHits = [NSMutableArray array];
    NSMutableArray *ruleUses = [NSMutableArray array], *groupUses = [NSMutableArray array];
    for (NSUInteger turn : _ruleLastUseTurns) [ruleUses addObject:@(turn)];
    for (NSUInteger turn : _groupLastUseTurns) [groupUses addObject:@(turn)];
    NSMutableArray *decisionDetails = [NSMutableArray array];
    // A retained native refusal must keep its own observation, even when a
    // later scan sees another spinner phase or charge. Unattempted decisions
    // use the current scan; successful attempts keep their pre-cast context.
    for (NSUInteger i = 0; i < _ruleDecisions.count && i < _decisionRules.count; ++i) {
        NSUInteger slot = [_decisionRules[i][@"slot"] unsignedIntegerValue] - 1;
        if (slot >= 6) continue;
        NSMutableDictionary *detail = [(i < _decisionContexts.count ? _decisionContexts[i] :
            SkillDecisionContext(_decisionState, slot)) mutableCopy];
        [detail addEntriesFromDictionary:@{@"rule":@(i + 1), @"slot":@(slot + 1),
            @"decision":_ruleDecisions[i]}];
        [decisionDetails addObject:detail];
    }
    for (unsigned i = 0; i < _route.count; ++i) [path addObject:@(_route.cells[i])];
    for (unsigned i = 0; i < _route.goalCount && i < PHOrbMaxGoals; ++i) [goalHits addObject:@(_route.goalHits[i])];
    BOOL preview = (_phase == PHOrbSessionPhase::Preview);
    const bool liveReadable = _hasLive && _live.valid && _live.present && !_live.multiplayerDisabled;
    const bool liveEffectsKnown = _hasLive && EffectMasksKnown(_live);
    const bool multiplayer = _live.multiplayer.kind != PHOrbMultiplayerNone || _live.multiplayerDisabled || (_live.present &&
        !PHBattleIsSinglePlayer(_live.identity.entryMode, _live.identity.multiplayer));
    NSDictionary *liveLeaderPlan = multiplayer && [_goalMode isEqual:@"leaders"] ?
        PHOrbPlanForLeaders(&_live) : @{};
    const bool leaderReady = ![_goalMode isEqual:@"leaders"] || [liveLeaderPlan[@"available"] boolValue] ||
        ([_profileLibrary[@"onceSmartPlanning"] boolValue] && PHOrbSmartPlanningMode(&_live) && PHOrbLeaderContextReady(&_live));
    const bool previewReady = PHOrbCanPreview(&_live);
    const bool timeReady = TimeAvailable(_live) > ArmDelay + TimeMargin + StepDuration(_live);
    const bool multiplayerOnceReady = liveReadable && previewReady && leaderReady && timeReady;
    const bool busy = _auto.active() || _oneShot || _fourRecoveryPending || [self executing];
    const bool battleEnded = PHOrbBattleEnded(&_live);
    // Idle reads stay lightweight. Only a fresh queueOnce read grants the
    // team evidence; a known unsupported mode can already disable the button.
    const bool smartModeUnsupported = [_profileLibrary[@"onceSmartPlanning"] boolValue] &&
        _live.present && !PHOrbSmartPlanningMode(&_live);
    const bool canOnce = _frame.ready && _frame.enabled && !battleEnded && (!multiplayer || multiplayerOnceReady) &&
        !smartModeUnsupported && !busy && !_inputFault && !_openingInFlight;
    const auto &multi = _live.multiplayer;
    NSMutableArray *onceBlockers = [NSMutableArray array];
    if (!_frame.ready) [onceBlockers addObject:@"frame-not-ready"];
    if (!_frame.enabled) [onceBlockers addObject:@"feature-disabled"];
    if (battleEnded) [onceBlockers addObject:@"battle-ended"];
    if (busy) [onceBlockers addObject:@"busy"];
    if (_inputFault) [onceBlockers addObject:@"input-fault"];
    if (_openingInFlight) [onceBlockers addObject:@"opening-in-flight"];
    if (smartModeUnsupported) [onceBlockers addObject:@"smart-once-mode-unsupported"];
    if (multiplayer) {
        if (!liveReadable) [onceBlockers addObject:@"live-unreadable"];
        if (!previewReady) [onceBlockers addObject:@"board-not-ready"];
        if (!leaderReady) [onceBlockers addObject:@"leaders-unavailable"];
        if (!timeReady) [onceBlockers addObject:@"time-unavailable"];
    }
    const double uptime = NSProcessInfo.processInfo.systemUptime;
    const double observationAge = _observationUptime > 0 ? std::max(0.0, uptime - _observationUptime) * 1000 : -1;
    const bool observationCurrent = liveReadable && _frame.ready && _frame.enabled && !_inputFault && ![self executing] &&
        !_oneShot && observationAge >= 0 && observationAge <= 1500 &&
        _observationState.observation.status == PHOrbObservationReady && ObservationContextMatches(_observationState, _live);
    NSDictionary *observation = BattleObservationTrace(_observationState, observationCurrent, observationAge, _observationDurationMS,
        _enemyActionObservation);
    NSDictionary *onceReadiness = @{@"canOnce":@(canOnce), @"blockers":onceBlockers,
        @"source":[_profileLibrary[@"onceFollowsTemplate"] boolValue] ? @"fixed-step" :
            [_profileLibrary[@"onceSmartPlanning"] boolValue] ? @"smart" : @"panel", @"capturedFixedStep":_fixedOnceStep[@"id"] ?: @"",
        @"frameReady":@(_frame.ready), @"frameEnabled":@(_frame.enabled), @"monitoring":@([self hasBoardRequest] || _watchNextBoard),
        @"readinessMonitoring":@(_uiReadiness || _countdownReadiness),
        @"progressMonitoring":@([self observingBattleProgress]), @"dungeonCaptureRequested":@(_dungeonCaptureRequested),
        @"readSucceeded":@(_hasLive), @"liveReadable":@(liveReadable), @"present":@(_live.present),
        @"boardRead":@(HasBoardObservation(_live)), @"previewReady":@(previewReady),
        @"settled":@(_live.settled), @"ordinary":@(_live.ordinary), @"boardTransition":@(_live.boardTransition),
        @"dragActive":@(_live.dragged != 0), @"inputQuiet":@(PHInputIsQuiet(&_live.input)),
        @"remainingFrames":@(_live.remainingFrames), @"fps":@(_live.fps),
        @"leaderReady":@(!multiplayer || leaderReady), @"timeReady":@(timeReady),
        @"leaderRead":LeaderReadTrace(_live),
        @"busy":@(busy), @"inputFault":@(_inputFault), @"openingInFlight":@(_openingInFlight),
        @"sessionPhase":SessionPhaseText(_phase), @"nativePhase":@(_live.phase), @"generation":@(_generation),
        @"completed":@(_completed), @"readReason":_liveReadReason, @"fourPlayerBoard":@(_fourPuzzle),
        @"fourBoardProgress":[self fourBoardProgress],
        @"fourSkillRecovery":_fourRecoveryTrace ?: @{},@"fourSkillPending":@(_fourRecoveryPending),
        @"fourRecoveryRequested":@(_fourRecoveryRequested),
        @"uptimeMS":@(uint64_t(uptime * 1000)),
        @"readAgeMS":@(_lastReadUptime > 0 ? std::max(0.0, uptime - _lastReadUptime) * 1000 : -1),
        @"multiplayer":MultiplayerTrace(_live)};
    // Retain changes seen by the overlay even if diagnostics are copied after
    // leaving the match. Clock ticks and route swaps do not fill the history.
    NSDictionary *readinessKey = @{@"blockers":onceBlockers, @"sessionPhase":SessionPhaseText(_phase),
        @"nativePhase":@(_live.phase), @"generation":@(_generation), @"kind":@(multi.kind),
        @"turn":@(multi.turnSerial), @"seat":@(multi.localSeat), @"view":@(multi.viewTeam),
        @"dungeon":@(_live.identity.dungeon), @"floor":@(_live.identity.floor), @"wave":@(_live.wave),
        @"readReason":_liveReadReason, @"clockFlags":@(multi.clockFlags),
        @"leaderReadStatus":@(PHOrbLeaderReadStatusName(_live.leaderRead.status)),
        @"leaderReadPass":@(_live.leaderRead.pass), @"leaderReadSlot":@(_live.leaderRead.visibleSlot),
        @"networkFlags":@(multi.networkFlags), @"syncState":@(multi.syncState),
        @"syncStep":@(multi.syncStep), @"disconnectKnown":@(multi.disconnectKnown),
        @"continuationOwnerKnown":@(multi.continuationOwnerKnown), @"continuationDialog":@(multi.continuationDialog),
        @"continuationOwnerFlags":@(multi.continuationOwnerFlags),
        @"recoverySource":@(multi.recoverySource), @"recoveryFlags":@(multi.recoveryFlags),
        @"disconnectSeat":@(multi.disconnectSeat), @"disconnectStatus":@(multi.disconnectStatus),
        @"connectionState":@(multi.connectionState), @"localStatus":@(multi.localStatus),
        @"countdownReady":@(multi.countdownReady), @"finished":@(multi.finished),
        @"resolvePending":@(multi.resolvePending)};
    if (multiplayer && ![_onceReadinessKey isEqual:readinessKey]) {
        if (_onceReadinessHistory.count >= 16) [_onceReadinessHistory removeObjectAtIndex:0];
        [_onceReadinessHistory addObject:onceReadiness];
    }
    _onceReadinessKey = multiplayer ? readinessKey : nil;
    NSString *multiplayerMessage = @"";
    if (multiplayer) {
        if (_inputFault) multiplayerMessage = @"輸入狀態異常，請檢查診斷";
        else if (_auto.eight()) multiplayerMessage = _message;
        else if (busy) multiplayerMessage = (_phase == PHOrbSessionPhase::Releasing) ?
            @"正在放開珠子，等待遊戲確認" : @"本次轉珠執行中，可按停止";
        else if (!_frame.ready) multiplayerMessage = @"遊戲校驗或前景尚未就緒";
        else if (!_frame.enabled) multiplayerMessage = @"轉珠功能未啟用，請檢查設定";
        else if (smartModeUnsupported) multiplayerMessage = @"智慧單次支援一般單人與 3／4 人；8 人請使用嚴格設定";
        else if (!liveReadable || !multi.known) multiplayerMessage = @"多人資料未確認，暫不能轉一次";
        else if (_openingInFlight) multiplayerMessage = @"等待已啟動的技能結束";
        else if (!PHOrbCanPreview(&_live)) multiplayerMessage = MultiplayerWaitMessage(_live);
        else if (!leaderReady) multiplayerMessage = liveLeaderPlan[@"message"] ?: @"本機隊長／助人資料尚未確認";
        else multiplayerMessage = canOnce ? (multi.kind == PHOrbMultiplayerEight ?
            @"可轉一次，或按 Auto 連續處理本場" : @"可轉一次；完成後停止") : MultiplayerWaitMessage(_live);
        if (liveReadable && multi.known && multi.teamCount >= 2 && multi.teamCount <= 8 && multi.localSeat < multi.teamCount) {
            NSString *clock = multi.clockKnown && std::isfinite(multi.remainingSeconds) &&
                multi.remainingSeconds >= 0 && multi.remainingSeconds <= 86400 ?
                [NSString stringWithFormat:@"%.1f 秒", multi.remainingSeconds] : @"時間未確認";
            if (multi.kind == PHOrbMultiplayerThreeSolo)
                multiplayerMessage = [multiplayerMessage stringByAppendingFormat:@"\n%@ · 本機 %u／%u · 轉珠 %.1f 秒",
                    MultiplayerModeName(multi.kind), multi.localSeat + 1, multi.teamCount, TimeAvailable(_live)];
            else multiplayerMessage = [multiplayerMessage stringByAppendingFormat:@"\n%@ · 本機 %u／%u · 回合 %u · 剩餘 %@",
                MultiplayerModeName(multi.kind), multi.localSeat + 1, multi.teamCount, multi.turnSerial, clock];
        }
    }
    NSString *traceRelation = !_searchTrace.count ? @"none" : !liveReadable ? @"current-unreadable" :
        !PHBattleSameIdentity(&_traceOrigin.identity, &_live.identity) ? @"captured-in-earlier-battle" :
        !PHOrbSameTurn(&_traceOrigin, &_live) ? @"captured-in-different-turn-context" :
        ([_searchTrace[@"observedTurn"] unsignedIntegerValue] && _observedTurn &&
            [_searchTrace[@"observedTurn"] unsignedIntegerValue] != _observedTurn) ? @"captured-in-earlier-turn" :
        !HasBoardObservation(_live) ? @"current-board-unreadable" :
        SamePosition(_traceOrigin, _live) ? @"captured-at-current-position" : @"captured-at-earlier-position";
    const bool decisionCurrent = liveReadable && _decisionTurn &&
        PHBattleSameIdentity(&_decisionState.identity, &_live.identity) && PHOrbSameLeaders(&_decisionState, &_live);
    BOOL canExecute = !multiplayer && preview && _route.goalsMet && _route.hazardsSafe && _frame.enabled && !_inputFault && _hasLive && PHOrbCanPreview(&_live) &&
        SamePosition(_live, _preview) && HasRouteTime(_live, _route) && [self hasThornBudget:&_live];
    return @{@"phase":SessionPhaseText(_phase), @"message":_message, @"generation":@(_generation),
        @"canRead":@(_frame.ready && !_auto.active() && !_oneShot && !_fourRecoveryPending && ![self executing] && !_inputFault && !_openingInFlight), @"canExecute":@(canExecute && !_auto.active() && !_oneShot && !_fourRecoveryPending),
        @"canStart":@(_frame.ready && _frame.enabled && !battleEnded && (!multiplayer ||
            (PHOrbEightMatchReady(&_live) && PHOrbCanPreview(&_live) && !_live.moves && timeReady)) &&
            !_auto.active() && !_oneShot && !_fourRecoveryPending && ![self executing] && !_inputFault),
        @"canOnce":@(canOnce),
        @"onceReadiness":onceReadiness, @"onceReadinessHistory":[_onceReadinessHistory copy],
        @"multiplayer":MultiplayerTrace(_live), @"multiplayerActive":@(multiplayer), @"multiplayerMessage":multiplayerMessage,
        @"liveLeaderPlan":liveLeaderPlan,
        @"once":@(_oneShot),
        @"busy":@(busy), @"canStop":@(busy || _readQueued || preview || (_phase == PHOrbSessionPhase::Solving)),
        @"automatic":@(_auto.active()), @"autoTurn":@(_auto.turn), @"autoMoves":@(_auto.moves), @"autoSkills":@(_auto.skills),
        @"eightAutoAvailable":@(PHOrbEightMatchReady(&_live)),
        @"battleEnded":@(battleEnded),
        @"eightAutomatic":@(_auto.eight()), @"eightSkillPending":@(_eightSkillPending),
        @"fourBoardProgress":[self fourBoardProgress],
        @"fourSkillRecovery":_fourRecoveryTrace ?: @{},@"fourSkillPending":@(_fourRecoveryPending),
        @"fourRecoveryRequested":@(_fourRecoveryRequested),
        @"watchPlayerState":@(_watchPlayerState),
        @"eightTeam":EightTeamTrace(_live.eight.valid ? _live : _eightLastObserved),
        @"eightProgress":[self eightProgressTrace],
        @"fixedPlanProgress":[self fixedProgressTrace],
        @"rules":_skillRules, @"automationLog":[_automationLog copy], @"liveEffectsKnown":@(liveEffectsKnown),
        @"enemyEffects":liveEffectsKnown ? @(_live.automation.enemyEffects) : (id)NSNull.null,
        @"ruleDecisions":[_ruleDecisions copy], @"decisionTurn":@(_decisionTurn),
        @"decisionObservedTurn":@(_decisionObservedTurn),
        @"ruleTiming":@{@"observedTurn":@(_observedTurn), @"profileID":_historyTimingProfile[@"id"] ?: @"",
            @"ruleLastUseTurns":ruleUses, @"groupLastUseTurns":groupUses},
        @"ruleDecisionDetails":decisionDetails, @"decisionPhase":@(_decisionState.phase),
        @"skillUseHistory":[_skillUseHistory copy],@"requiredSkillStop":_requiredSkillStop ?: @{},
        @"requiredSkillWait":@{@"active":@(_requiredWaitRules!=0),@"lastPlan":_requiredWaitTrace ?: @{}},
        @"skillEvidenceContext":@{@"battle":@(_skillEvidenceBattle),@"timingEpoch":@(_skillEvidenceTimingEpoch),
            @"current":@(_skillEvidenceBound && liveReadable && PHBattleSameIdentity(&_skillEvidenceIdentity,&_live.identity)),
            @"lastStopMatchesBattle":@(_skillEvidenceBound && liveReadable &&
                PHBattleSameIdentity(&_skillEvidenceIdentity,&_live.identity) &&
                [_requiredSkillStop[@"battle"] isEqual:@(_skillEvidenceBattle)])},
        @"executionElapsedMS":@(unsigned(_executionElapsed * 1000)),
        @"executionLimitMS":@(_fixedGestureMS ? std::min(_fixedGestureMS,unsigned(RouteExecutionLimit(_preview,_route) * 1000)) : unsigned(RouteExecutionLimit(_preview,_route) * 1000)),
        @"decisionSkillWindow":@(_decisionState.automation.window), @"decisionSkillBusy":@(_decisionState.automation.busy),
        @"decisionSkillWindowReason":PHOrbSkillWindowDescription(&_decisionState.automation),
        @"decisionContextCurrent":@(decisionCurrent),
        @"decisionLeaderNumbers":@[@(_decisionState.leaderNumbers[0]), @(_decisionState.leaderNumbers[1])],
        @"decisionDungeon":@(_decisionState.identity.dungeon), @"decisionFloor":@(_decisionState.identity.floor),
        @"decisionWave":@(_decisionState.wave),
        @"playerStatus":PHOrbSurvivalDescription(&_live), @"confirmedSkillRules":@(_confirmedRules),
        @"battleObservation":observation,
        @"dungeonReport":[self dungeonReportSummary],
        @"battleObservationDescription":multiplayer ? @"" : BattleObservationDescription(_observationState.observation, observationCurrent,
            _enemyActionObservation),
        @"obstacles":PHOrbObstacleDescription(&_live), @"usedSkillGroups":@(_usedGroups),
        @"activeProfile":_activeProfile,
        @"opening":@{@"profile":_openingProfile[@"id"] ?: @"", @"completed":@(_openingStep),
            @"count":@([_openingProfile[@"opening"] count]), @"inFlight":@(_openingInFlight),
            @"puzzlePending":@(_openingPuzzlePending), @"boundBodySkill":@(_openingBoundSkill),
            @"lastCooldownDebug":_openingCooldownDebug ?: @{}, @"steps":[_openingLog copy]},
        @"searchTrace":_searchTrace, @"lastFailedSearch":_lastFailedSearch, @"executionHistory":[_executionHistory copy],
        @"lastFishingSuccess":_lastFishingSuccess ?: @{},
        @"lastSpinnerSuccess":_lastSpinnerSuccess, @"lastSpinnerFailure":_lastSpinnerFailure,
        @"slowestSpinnerFailure":_slowestSpinnerFailure,
        @"spinnerHistory":[_spinnerHistory copy],
        @"lastAssistRecoverySuccess":_lastAssistRecoverySuccess ?: @{},
        @"lastUnmatchableRecoverySuccess":_lastUnmatchableRecoverySuccess ?: @{},
        @"liveReadValid":@(liveReadable), @"searchTraceRelation":traceRelation,
        @"boardTransition":@(_live.boardTransition), @"boardTransitionFrames":@(_boardTransitionFrames),
        @"resizeProgress":@(_live.resizeProgress), @"resizeTarget":@(_live.resizeTarget), @"lastReadIssue":_lastReadIssue,
        @"profileContext":@{@"known":@(_hasLive && _live.valid && _live.present && !_live.multiplayerDisabled),
            @"dungeon":@(_live.identity.dungeon), @"floor":@(_live.identity.floor)},
        @"playerBypass":liveEffectsKnown ? @(_live.automation.playerBypass) : (id)NSNull.null, @"skillWindow":@(_live.automation.window),
        @"enabled":@(_frame.ready && _frame.enabled), @"board":BoardJSON(_route.count ? _preview.board : _live.board), @"path":path,
        @"quality":_quality, @"searchSteps":@(_solveOptions.steps), @"searchBeam":@(_solveOptions.beam),
        @"solverThreads":@(_solverThreads), @"canSetSolverThreads":@(![self stageBusy]),
        @"ignoreSkillCooldown":@(_ignoreSkillCooldown), @"canSetIgnoreSkillCooldown":@([self canSetIgnoreSkillCooldown]),
        @"thornComboPriority":@(_thornComboPriority),
        @"allowThornsWithHeartMatch":@(_allowThornsWithHeartMatch), @"allowThornFishing":@(_allowThornFishing),
        @"allowPoisonWithHeartFour":@(_allowPoisonWithHeartFour),
        @"diagonal":@(_diagonal), @"routeDiagonal":@(_route.diagonal), @"allowCascadeShapes":@(_allowCascadeShapes),
        @"cascadeShapesEffective":@(_solveOptions.allowCascadeShapes), @"cascadeShapesReason":_cascadeShapeReason ?: @"awaiting-board",
        @"cascadeRefillPossible":@(_solveOptions.cascadeRefillPossible),
        @"assistRecoveryL":@(_assistRecoveryL), @"assistRecoveryTrace":_assistTrace, @"unmatchableRecoveryTrace":_unmatchableTrace,
        @"ignoreComboAbsorb":@(_ignoreComboAbsorb),
        @"waitRequiredSkill":@(_waitRequiredSkill),
        @"minimumTotalCombo":@(_minimumTotalCombo),
        @"assistRecoveryStatus":_goalPlan[@"assistRecoveryMessage"] ?: @"",
        @"enemyCounterStatus":_goalPlan[@"enemyCounterMessage"] ?: @"",
        @"recovery":_recovery, @"recoveryActive":_goalPlan[@"recoveryActive"] ?: @NO,
        @"recoveryStatus":_goalPlan[@"recoveryMessage"] ?: @"", @"recoveryTurn":@(_recoveryTurn),
        @"goalMode":_goalMode, @"goals":_manualGoals, @"goalPlan":_goalPlan,
        @"plannedGoalCount":_searchTrace[@"goalCount"] ?: @0, @"goalEvaluationAvailable":@(_route.count > 1),
        @"goalCount":@(_route.goalCount), @"matchedGoals":@(_route.matchedGoals), @"goalsMet":@(_route.goalsMet),
        @"hazardsSafe":@(_route.hazardsSafe), @"poisonErased":@(_route.poisonErased), @"unmatchedBombs":@(_route.unmatchedBombs),
        @"mortalPoisonErased":@(_route.mortalPoisonErased),
        @"thornContacts":@(_route.thornContacts), @"thornDamage":@(_route.thornDamage), @"heartFours":@(_route.heartFours),
        @"heartMatches":@(_route.heartMatches),
        @"thornHPKnown":@(_live.thorns.known), @"thornHP":@(_live.thorns.hp), @"thornMaximumHP":@(_live.thorns.maximumHP),
        @"pendingOrbDamage":@(_live.thorns.pendingDamage),
        @"spinnerMask":@(_live.board.spinnerMask), @"spinnerColors":@(_live.board.spinnerColors),
        @"spinnerTurns":@(_live.spinnerTurns), @"spinnerPeriodFrames":@(_live.spinnerPeriodFrames),
        @"spinnerCountdownKnown":@(_live.spinnerCountdownKnown), @"spinnerCountdown":@(_live.spinnerCountdown),
        @"spinnerReadStatus":PHOrbSpinnerReadDescription(&_live),
        @"spinnerRawCount":@(_live.spinnerRawCount), @"spinnerRawPeriod":@(_live.spinnerRawPeriod),
        @"spinnerRawColors":@(_live.spinnerRawColors), @"spinnerStoredCells":@(_live.spinnerStoredCells),
        @"spinnerRawRows":@[@(_live.spinnerRawRows[0]), @(_live.spinnerRawRows[1]), @(_live.spinnerRawRows[2]),
            @(_live.spinnerRawRows[3]), @(_live.spinnerRawRows[4]), @(_live.spinnerRawRows[5])],
        @"spinnerVariants":@(PHOrbSpinnerVariants(&_live.board)), @"blockedMask":@(PHOrbBlockedCells(&_live.board)),
        @"tapeMask":@(_live.board.tapeMask), @"cloudMask":@(_live.board.cloudMask), @"fixedStart":@(_live.board.fixedStart),
        @"unmatchableColors":@(_live.board.unmatchableColors), @"unmatchableTurns":@(_live.unmatchableTurns),
        @"unmatchableKnown":@(_live.unmatchableKnown),
        @"tapeRowTurns":@(_live.tapeRowTurns), @"tapeColumnTurns":@(_live.tapeColumnTurns), @"cloudTurns":@(_live.cloudTurns),
        @"minErase":@(_live.minErase), @"minMatch":@(_live.board.minMatch),
        @"goalHits":goalHits,
        @"leadersValid":@(_live.leadersValid), @"leaderNumbers":@[@(_live.leaderNumbers[0]), @(_live.leaderNumbers[1])],
        @"leaderContext":LeaderTrace(_live),
        @"searchBudgetMS":@(_solveOptions.milliseconds),
        @"combos":@(_route.combos), @"steps":@(_route.count ? _route.count - 1 : 0), @"confirmed":@(_confirmed),
        @"elapsedMS":@(_route.elapsedMS), @"evaluated":@(_route.evaluated), @"deadline":@(_route.deadlineReached),
        @"evaluationCalls":@(_route.evaluationCalls), @"evaluationCacheHits":@(_route.evaluationCacheHits),
        @"evaluationBreakdownKnown":@(_route.count && [_searchTrace[@"evaluationBreakdownKnown"] boolValue]),
        @"beamExpansion":_route.count ? _searchTrace[@"beamExpansion"] ?: @{} : @{},
        @"searchPasses":@(_route.searchPasses), @"backtracks":@(_route.backtracks), @"exploredDepth":@(_route.exploredDepth),
        @"firstWaveCombos":@(_route.firstWaveCombos), @"comboDiversityPasses":@(_route.comboDiversityPasses),
        @"comboDiversityCandidates":@(_route.comboDiversityCandidates), @"comboDiversityRounds":@(_route.comboDiversityRounds),
        @"squareRecoveryPasses":@(_route.squareRecoveryPasses),
        @"cascadeRecoveryPasses":@(_route.cascadeRecoveryPasses),
        @"heartThreeGuidePasses":@(_route.heartThreeGuidePasses),
        @"heartFourGuidePasses":@(_route.heartFourGuidePasses),
        @"heartRecoveryGuidePasses":@(_route.heartRecoveryGuidePasses),
        @"attackAlternativePasses":@(_route.attackAlternativePasses),
        @"attackAlternativeCandidates":@(_route.attackAlternativeCandidates),
        @"attackAlternativeImprovements":@(_route.attackAlternativeImprovements),
        @"sixFourRepairPasses":@(_route.sixFourRepairPasses),
        @"sixFourRepairCandidates":@(_route.sixFourRepairCandidates),
        @"sixFourGuidePasses":@(_route.sixFourGuidePasses),
        @"sixFourGuideCandidates":@(_route.sixFourGuideCandidates),
        @"completed":@(_completed), @"cancelled":@(_cancelled), @"inputFrames":@(_sentFrames), @"inputFault":@(_inputFault),
        @"startSent":@(_startSent), @"startAccepted":@(_startSent && !_awaitingStart),
        @"multiplayerDisabled":@(_live.multiplayerDisabled), @"nativePhase":@(_live.phase), @"wave":@(_live.wave),
        @"moves":@(_live.moves), @"remainingFrames":@(_live.remainingFrames), @"fps":@(_live.fps),
        @"settled":@(_live.settled), @"ordinary":@(_live.ordinary), @"deviceVerified":@NO};
}
