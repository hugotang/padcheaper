// Serialization and explanatory text only. Uses supplied snapshots, never
// engine reads, action authorization, or persistent copies of live state.
NSString *SessionPhaseText(PHOrbSessionPhase phase) { return @(PHOrbSessionPhaseName(phase)); }
#include "PHOrbObservationPresentation.inc"
NSString *MultiplayerModeName(PHOrbMultiplayerKind kind) {
    switch (kind) {
        case PHOrbMultiplayerNone: return @"單人";
        case PHOrbMultiplayerThree: return @"3 人協力";
        case PHOrbMultiplayerThreeSolo: return @"3 人協力・單人續玩";
        case PHOrbMultiplayerFour: return @"4 人對戰";
        case PHOrbMultiplayerEight: return @"8 人對戰";
        case PHOrbMultiplayerUnsupported: return @"未支援的多人模式";
    }
    return @"未知模式";
}
NSString *MultiplayerWaitMessage(const PHOrbSnapshot &state) {
    // Presentation only. PHOrbCanPreview and the final canOnce gate remain
    // authoritative; no message can grant input permission.
    if (PHOrbBattleEnded(&state)) return @"本場已通關或進入結算";
    const auto &m = state.multiplayer;
    const bool continuation = m.kind == PHOrbMultiplayerThreeSolo;
    if (!m.known || !m.teamCount || m.localSeat >= m.teamCount || m.viewTeam >= m.teamCount)
        return @"本機席位或回合資料尚未確認";
    if (m.kind == PHOrbMultiplayerThree && m.turnSerial % m.teamCount != m.localSeat)
        return @"等待自己的回合，再按轉一次";
    if (m.viewTeam != m.localSeat) return @"目前顯示其他玩家，請返回自己的盤面";
    if (!PHOrbMultiplayerLocalReady(&m))
        return continuation ? @"等待原生單人續玩切換完成" : @"等待多人同步或連線恢復";
    if (!continuation && m.kind != PHOrbMultiplayerThree && m.finished) return @"對戰已結束，等待結算";
    if (!continuation && m.kind != PHOrbMultiplayerThree && m.countdownReady != 1) return @"等待對戰開始倒數完成";
    if (m.resolvePending || state.phase != 2) return @"等待本盤結算或下一盤";
    if (continuation && (state.fps < 15 || state.fps > 120 || !state.remainingFrames || state.remainingFrames > 30000))
        return @"單人續玩的轉珠時間尚未確認或已結束";
    if (!continuation && (!m.clockKnown || !std::isfinite(m.remainingSeconds) || m.remainingSeconds > 86400))
        return @"多人操作時間尚未確認";
    if (!continuation && m.remainingSeconds <= 0) return @"多人操作時間已結束";
    if ((m.kind == PHOrbMultiplayerThree && (m.clockFlags & 2u) && !state.dragged) ||
        (!continuation && m.kind != PHOrbMultiplayerThree && (m.clockFlags & 0x36u) != 4u))
        return @"多人計時暫停或已結束";
    if (state.boardTransition || !state.settled) return @"等待盤面穩定，再按轉一次";
    if (state.dragged || !PHInputIsQuiet(&state.input)) return @"請先放開手指，再按轉一次";
    if (!PHOrbCanPreview(&state)) return @"盤面尚未通過校驗，暫不能轉一次";
    if (TimeAvailable(state) <= ArmDelay + TimeMargin + StepDuration(state))
        return @"剩餘時間不足，暫不能轉一次";
    return @"目前不可轉一次，請稍後重試";
}
NSDictionary *MultiplayerTrace(const PHOrbSnapshot &state) {
    const auto &m = state.multiplayer;
    return @{@"mode":MultiplayerModeName(m.kind), @"kind":@(m.kind),
        @"entryMode":@(state.identity.entryMode), @"selector":@(state.identity.multiplayer), @"sourceMode":@(state.identity.sourceMode),
        @"known":@(m.known), @"disabled":@(state.multiplayerDisabled), @"window":@(PHOrbMultiplayerWindow(&state)),
        @"turnSerial":@(m.turnSerial), @"teamCount":@(m.teamCount), @"localSeat":@(m.localSeat), @"viewTeam":@(m.viewTeam),
        @"localStatus":@(m.localStatus), @"networkFlags":@(m.networkFlags), @"syncState":@(m.syncState),
        @"syncStep":@(m.syncStep), @"localReady":@(PHOrbMultiplayerLocalReady(&m)),
        @"disconnectKnown":@(m.disconnectKnown), @"disconnectSeat":@(m.disconnectKnown ? int(m.disconnectSeat) : -1),
        @"disconnectStatus":@(m.disconnectStatus),
        @"continuation":@(m.kind == PHOrbMultiplayerThreeSolo), @"continuationOwnerKnown":@(m.continuationOwnerKnown),
        @"continuationOwnerFlags":@(m.continuationOwnerFlags),
        @"continuationDialog":@(m.continuationDialog), @"recoverySource":@(m.recoverySource), @"recoveryFlags":@(m.recoveryFlags),
        @"timeSource":m.kind == PHOrbMultiplayerThreeSolo ? @"move-timer" : m.kind == PHOrbMultiplayerNone ? @"none" : @"multiplayer-clock",
        @"networkReady":@(PHOrbMultiplayerNetworkReady(&m)),
        @"networkRequired":@(m.kind != PHOrbMultiplayerNone && m.kind != PHOrbMultiplayerThreeSolo),
        @"connectionState":@(m.connectionState), @"countdownReady":@(m.countdownReady),
        @"finished":@(m.finished), @"resolvePending":@(m.resolvePending), @"clockFlags":@(m.clockFlags),
        @"clockKnown":@(m.clockKnown), @"clockStart":@(m.clockStart),
        @"remainingSeconds":@(std::isfinite(m.remainingSeconds) ? m.remainingSeconds : 0)};
}
NSDictionary *MoveTimingTrace(const PHOrbSnapshot &state, double elapsed = -1) {
    NSMutableDictionary *timing = [@{@"fps":@(state.fps), @"remainingFrames":@(state.remainingFrames),
        @"moveBudgetFrames":@(PHOrbAvailableMoveFrames(&state)), @"spinnerPeriodFrames":@(state.spinnerPeriodFrames),
        @"spinnerCountdownKnown":@(state.spinnerCountdownKnown), @"spinnerCountdown":@(state.spinnerCountdown)} mutableCopy];
    if (state.multiplayer.kind == PHOrbMultiplayerNone) {
        timing[@"firstSwapModifierTenths"] = @(state.firstSwapModifierTenths);
        timing[@"firstSwapPending"] = @(state.firstSwapPending);
    }
    if (elapsed >= 0) timing[@"elapsedMS"] = @(unsigned(elapsed * 1000));
    return [timing copy];
}
NSDictionary *ReadIssueTrace(const PHOrbSnapshot &state, NSString *reason, NSUInteger openingStep,
    bool automatic, PHOrbSessionPhase phase, NSNumber *generation, bool multiplayer) {
    NSMutableDictionary *trace = [@{@"reason":reason, @"phase":@(state.phase),
        @"valid":@(state.valid), @"automationValid":@(state.automation.valid),
        @"width":@(state.board.width), @"height":@(state.board.height),
        @"resizeProgress":@(state.resizeProgress), @"resizeTarget":@(state.resizeTarget),
        @"openingStep":@(openingStep), @"duringAutomatic":@(automatic),
        @"sessionPhase":SessionPhaseText(phase), @"capturedSearchGeneration":generation} mutableCopy];
    if (multiplayer) trace[@"multiplayer"] = MultiplayerTrace(state);
    return [trace copy];
}
NSDictionary *LeaderReadTrace(const PHOrbSnapshot &state) {
    const auto &d = state.leaderRead;
    // These are failed-check observations, never a partially trusted pair.
    return @{@"status":@(PHOrbLeaderReadStatusName(d.status)), @"pass":@(d.pass),
        @"visibleSlot":@(d.pass == 1 || d.pass == 2 ? int(d.visibleSlot) : -1),
        @"catalogCount":@(d.catalogCount), @"catalogRecords":@(d.catalogRecords), @"skillCount":@(d.skillCount),
        @"catalogIndex":@(d.catalogIndex), @"catalogID":@(d.catalogID), @"parameterID":@(d.parameterID),
        @"skillID":@(d.skillID), @"sourceSlot":@(d.sourceSlot), @"sourceCatalogID":@(d.sourceCatalogID),
        @"formID":@(d.formID), @"temporaryID":@(d.temporaryID), @"temporaryTurns":@(d.temporaryTurns),
        @"activeFlags":@(d.activeFlags), @"extraFlags":@(d.extraFlags),
        @"extraCount":@(d.extraCount), @"extraSelection":@(d.extraSelection),
        @"extraRecord":@(d.extraRecord), @"extraSkill":@(d.extraSkill),
        @"ownerFlags":@(d.ownerFlags), @"ownerBusy":@(d.ownerBusy),
        @"ownerBankMatches":@(d.ownerBankMatches), @"parameterMatches":@(d.parameterMatches)};
}
NSDictionary *EightTeamTrace(const PHOrbSnapshot &state) {
    NSMutableArray *members = [NSMutableArray array];
    if (state.eight.valid) for (unsigned slot = 0; slot < 6; ++slot) {
        const auto &m = state.eight.members[slot]; const auto &a = state.automation.members[slot];
        NSMutableArray *convert = [NSMutableArray array], *generate = [NSMutableArray array];
        for (unsigned c = 0; c < 6; ++c) { [convert addObject:@(m.convert[c])]; [generate addObject:@(m.generate[c])]; }
        [members addObject:@{@"slot":@(slot + 1),@"number":@(a.number),@"catalogID":@(m.catalogID),
            @"sourceSlot":@(m.sourceSlot),@"activeSkill":@(m.activeSkill),@"rootSkill":@(m.rootSkill),
            @"leaderSkill":@(m.leaderSkill),@"cooldown":@(m.cooldown),@"charge":@(a.charge),@"limitedUses":@(a.skillUses[0]),
            @"active":@(a.active),@"bound":@(a.bound),@"state":@(a.state),
            @"skillKnown":@(m.skillKnown),@"leaderKnown":@(m.leaderKnown),@"convert":convert,@"generate":generate,
            @"boardColors":@(m.boardColors),@"unlock":@(m.unlock),@"noSkyfall":@(m.noSkyfall),
            @"attackColors":@(m.attackColors),@"attackLength":@(m.attackLength),@"attackPercent":@(m.attackPercent),
            @"comboColors":@(m.comboColors),@"comboLength":@(m.comboLength),@"addedCombos":@(m.addedCombos),
            @"skillSignature":[NSString stringWithFormat:@"%016llx",(unsigned long long)m.skillSignature],
            @"leaderSignature":[NSString stringWithFormat:@"%016llx",(unsigned long long)m.leaderSignature]}];
    }
    return @{@"valid":@(state.eight.valid),@"members":members};
}
NSDictionary *LeaderTrace(const PHOrbSnapshot &state) {
    const auto &c = state.leaderContext;
    // Deliberately omit process pointers. Sources use zero-based native slots.
    return @{@"known":@(c.known), @"ready":@(PHOrbLeaderContextReady(&state)),
        @"catalogIDs":@[@(c.catalogIDs[0]), @(c.catalogIDs[1])],
        @"skillIDs":@[@(c.skillIDs[0]), @(c.skillIDs[1])],
        @"sourceSlots":@[@(c.sourceSlots[0]), @(c.sourceSlots[1])],
        @"sourceCatalogIDs":@[@(c.sourceCatalogIDs[0]), @(c.sourceCatalogIDs[1])],
        @"formIDs":@[@(c.formIDs[0]), @(c.formIDs[1])],
        @"temporaryIDs":@[@(c.temporaryIDs[0]), @(c.temporaryIDs[1])],
        @"temporaryTurns":@[@(c.temporaryTurns[0]), @(c.temporaryTurns[1])],
        @"activeFlags":@[@(c.activeFlags[0]), @(c.activeFlags[1])],
        @"extraFlags":@[@(c.extraFlags[0]), @(c.extraFlags[1])],
        @"extraHelper":@(c.extraHelper), @"extraSelection":@(c.extraSelection), @"extraRecord":@(c.extraRecord),
        @"extraSkill":@(c.extraSkill), @"read":LeaderReadTrace(state)};
}
NSDictionary *BoardJSON(const PHOrbBoard &board) {
    NSMutableArray *types = [NSMutableArray array], *enhanced = [NSMutableArray array], *locked = [NSMutableArray array];
    NSMutableArray *spinners = [NSMutableArray array], *effects = [NSMutableArray array], *blindTurns = [NSMutableArray array];
    NSMutableArray *weakened = [NSMutableArray array], *thornDamage = [NSMutableArray array];
    const uint64_t blocked = PHOrbBlockedCells(&board);
    NSMutableArray *tape = [NSMutableArray array], *cloud = [NSMutableArray array], *blockedCells = [NSMutableArray array];
    const unsigned size = std::min(unsigned(PHOrbMaxCells), unsigned(board.width) * board.height);
    for (unsigned i = 0; i < size; ++i) {
        float enhancement = 0; std::memcpy(&enhancement, &board.enhancement[i], sizeof(enhancement));
        [types addObject:@(board.types[i])]; [enhanced addObject:@(enhancement > 0)];
        [weakened addObject:@(enhancement < 0)]; [effects addObject:@(board.flags[i])];
        [blindTurns addObject:@(board.blindTurns[i])]; [thornDamage addObject:@(board.thornDamage[i])];
        [locked addObject:@((board.flags[i] & PHOrbFlagLocked) != 0)];
        [spinners addObject:@((board.spinnerMask & (UINT64_C(1) << i)) != 0)];
        [tape addObject:@((board.tapeMask & (UINT64_C(1) << i)) != 0)];
        [cloud addObject:@((board.cloudMask & (UINT64_C(1) << i)) != 0)];
        [blockedCells addObject:@((blocked & (UINT64_C(1) << i)) != 0)];
    }
    return @{@"width":@(board.width), @"height":@(board.height), @"types":types, @"enhanced":enhanced, @"locked":locked,
        @"spinners":spinners, @"weakened":weakened, @"effects":effects, @"blindTurns":blindTurns, @"thornDamage":thornDamage,
        @"tape":tape, @"cloud":cloud, @"blocked":blockedCells, @"fixedStart":@(board.fixedStart),
        @"unmatchableColors":@(board.unmatchableColors), @"minErase":@(board.minErase ?: 3), @"minMatch":@(board.minMatch)};
}
NSDictionary *BoardTrace(const PHOrbBoard &board) {
    NSMutableArray *types = [NSMutableArray array], *flags = [NSMutableArray array], *enhancement = [NSMutableArray array];
    NSMutableArray *thorns = [NSMutableArray array], *blind = [NSMutableArray array];
    const unsigned size = std::min(unsigned(PHOrbMaxCells), unsigned(board.width) * board.height);
    for (unsigned i = 0; i < size; ++i) {
        [types addObject:@(board.types[i])]; [flags addObject:@(board.flags[i])];
        [enhancement addObject:@(board.enhancement[i])]; [thorns addObject:@(board.thornDamage[i])];
        [blind addObject:@(board.blindTurns[i])];
    }
    // Row-major zero-based cells, with no process pointers or account data.
    return @{@"width":@(board.width), @"height":@(board.height), @"types":types, @"flags":flags,
        @"enhancementBits":enhancement, @"thornPercent":thorns, @"blindTurns":blind,
        @"spinnerMask":@(board.spinnerMask), @"spinnerColors":@(board.spinnerColors),
        @"tapeMask":@(board.tapeMask), @"cloudMask":@(board.cloudMask), @"fixedStart":@(board.fixedStart),
        @"unmatchableColors":@(board.unmatchableColors), @"minErase":@(board.minErase ?: 3), @"minMatch":@(board.minMatch)};
}
bool HasBoardObservation(const PHOrbSnapshot &state) {
    if (!state.valid || !state.present || state.phase != 2 || state.boardTransition ||
        !PHOrbDimensionsSupported(state.board.width, state.board.height)) return false;
    // Metadata-only reads retain dimensions, including phase-2 multiplayer
    // release acknowledgements. Only a complete token table proves that the
    // orb values were actually read; zero values alone are valid fire orbs.
    for (unsigned i = 0; i < state.board.width * state.board.height; ++i)
        if (!state.board.tokens[i]) return false;
    return true;
}
NSArray *RouteCells(const PHOrbRoute &route) {
    NSMutableArray *cells = [NSMutableArray array];
    for (unsigned i = 0; i < route.count; ++i) [cells addObject:@(route.cells[i])];
    return cells;
}
NSDictionary *BeamSelectionTrace(const PHOrbBeamDiagnostics &d) {
    NSMutableArray *samples=[NSMutableArray array];
    const unsigned count=std::min(unsigned(PHOrbBeamSampleLimit),d.rounds);
    for (unsigned i=d.rounds-count;i<d.rounds;++i) {
        const auto &s=d.samples[i%PHOrbBeamSampleLimit];
        [samples addObject:@{@"round":@(i+1),@"pass":@(s.pass),@"depth":@(s.depth),
            @"candidates":@(s.candidates),@"kept":@(s.kept),@"elite":@(s.elite),
            @"repairKept":@(s.repairs),@"repairGoals":@(s.repairGoals),@"deepestRepairRank":@(s.repairRank)}];
    }
    return @{@"known":@(d.rounds!=0),@"scope":@"generic-beam-pruning-only",@"indexSorting":@YES,
        @"rounds":@(d.rounds),@"candidates":@(d.candidates),@"kept":@(d.kept),@"nodeCopies":@(d.nodeCopies),
        @"selectionMicros":@(d.selectionMicros),@"repairKept":@(d.repairKept),@"samples":samples,
        @"omittedRounds":@(d.rounds-count),@"repairIsGoalProof":@NO};
}
NSDictionary *FiveGroupTrace(const PHOrbFiveGroupDiagnostics &guide) {
    return @{@"targetCombos":@(guide.targetCombos), @"passes":@(guide.passes),
        @"candidates":@(guide.candidates), @"improved":@(guide.improved)};
}

NSDictionary *FourSupplyTrace(const PHOrbFourSupply &supply, bool providersKnown, NSDictionary *before) {
    NSMutableDictionary *trace = [@{@"hearts":@(supply.hearts), @"largestColorCount":@(supply.largest),
        @"firstWaveComboUpper":@(supply.firstWaveUpper), @"leaderComboUpper":@(supply.leaderUpper),
        @"heartGroupAvailable":@(supply.hearts >= 3), @"heartFourCompatible":@(supply.fourCompatible),
        @"effectiveHeartFour":providersKnown ? @(supply.effectiveFour) : (id)NSNull.null} mutableCopy];
    if (before) {
        trace[@"lostHeartGroup"] = @([before[@"heartGroupAvailable"] boolValue] && supply.hearts < 3);
        trace[@"lostEffectiveHeartFour"] = providersKnown ?
            @([before[@"effectiveHeartFour"] boolValue] && !supply.effectiveFour) : (id)NSNull.null;
    }
    return [trace copy];
}

void AppendAttackDirections(NSMutableArray *directions, const PHOrbRoute &route, NSUInteger attemptIndex) {
    for (unsigned i = 0; i < route.attackAlternativePasses; ++i) {
        const auto &direction = route.attackDirections[i];
        PHOrbGoalSet focus{};
        focus.count = 1;
        focus.items[0] = direction.goal;
        [directions addObject:@{@"attemptIndex":@(attemptIndex), @"goal":PHOrbGoalsJSON(&focus).firstObject,
            @"linkRescue":@(direction.linkRescue), @"candidates":@(direction.candidates),
            @"skippedRescores":@(direction.skippedRescores), @"improved":@(direction.improved),
            @"pastOneStallStop":@(direction.pastOneStallStop),
            @"elapsedMS":direction.linkRescue ? (id)NSNull.null : @(direction.elapsedMicros / 1000.0)}];
    }
}

NSDictionary *BeamExpansionTrace(const PHOrbRoute &route) {
    const auto &d = route.beamExpansion;
    if (!d.peakWorkers) return @{@"known":@NO};
    return @{@"known":@YES, @"workerLimit":@(d.workerLimit), @"peakWorkers":@(d.peakWorkers), @"poolBusy":@(d.poolBusy),
        @"parallelLayers":@(d.parallelLayers), @"resumedLayers":@(d.resumedLayers), @"parallelMicros":@(d.parallelMicros),
        @"duplicateCandidates":@(d.duplicateCandidates), @"extraEvaluationCalls":@(d.extraEvaluationCalls),
        @"extraCacheHits":@(d.extraCacheHits), @"evaluationCallsIncludingExtras":@(uint64_t(route.evaluationCalls) + d.extraEvaluationCalls),
        @"cacheHitsIncludingExtras":@(uint64_t(route.evaluationCacheHits) + d.extraCacheHits)};
}
NSArray *FishingWaitsTrace(const uint32_t *waits, unsigned count) {
    NSMutableArray *frames = [NSMutableArray array];
    for (unsigned i = 0; i < count; ++i) [frames addObject:@(waits[i])];
    return [frames copy];
}

NSString *FishingWaitModel(const PHOrbTimedFishingTiming &timing) {
    return timing.allowDonorWindow && timing.minimumTakeCountdown ? @"donor-safe-window" : @"stable-source-safe-window";
}

#ifdef PH_ORB_RUST_SHADOW
id RustReportForGeneration(NSDictionary *report, NSNumber *generation) {
    if (![report isKindOfClass:NSDictionary.class] || ![report[@"generation"] isEqual:generation]) return NSNull.null;
    return report;
}

NSDictionary *RustFishingTimingTrace(uint16_t table, const PHOrbRoute &route,
    const PHOrbTimedFishingTiming &timing, NSNumber *generation) {
    const auto start = std::chrono::steady_clock::now();
    const auto report = PHOrbCompareRustFishingTiming(table,route,timing);
    const auto micros = std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now() - start).count();
    const auto &value = report.reservation;
    const bool valid = value.requiredFrames != 0;
    return @{@"generation":generation, @"abiVersion":@1,
        @"scope":route.hazardTakeColors[0] ? @"selected-hazard-return-route" : @"selected-exchange-route",
        @"status":@(report.status), @"reason":@(report.reason), @"mismatchExchange":@(report.exchange),
        @"comparisonMicros":@(micros), @"summarySource":valid ? (report.usedRust ? @"rust" : @"cpp") : (id)NSNull.null,
        @"waitFramesByTake":FishingWaitsTrace(value.waits,valid ? route.fishingExchangeCount : 0),
        @"takeWaitFrames":@(value.takeWaitFrames), @"moveFrames":@(value.moveFrames), @"settleFrames":@(value.settleFrames),
        @"requiredFrames":@(value.requiredFrames), @"availableFrames":@(timing.remainingFrames), @"fits":@(value.fits != 0)};
}

// Inventory belongs to the starting board and the assembled planning goals,
// including attempts blocked before search. Keep it separate from route replay.
NSDictionary *RustInventoryTrace(const PHOrbBoard &board, const PHOrbGoalSet &goals, NSNumber *generation) {
    const auto start = std::chrono::steady_clock::now();
    const auto report = PHOrbCompareRustInventory(board,goals);
    const auto micros = std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now() - start).count();
    const bool valid = std::strcmp(report.status,"error") != 0;
    NSMutableArray *colors = [NSMutableArray array];
    if (valid) for (unsigned c = 0; c < PHOrbBasicTypes; ++c) {
        const auto &entry = report.colors[c];
        const unsigned missing = entry.orbs > entry.minimum ? entry.orbs - entry.minimum : 0;
        [colors addObject:@{@"color":@(c), @"minimum":@(entry.minimum), @"maximum":@(entry.maximum),
            @"shapeOrbs":@(entry.shapeOrbs), @"groups":@(entry.groups), @"orbs":@(entry.orbs), @"missing":@(missing)}];
    }
    return @{@"generation":generation, @"abiVersion":@1, @"scope":@"start-board-fixed-color-lower-bounds",
        @"status":@(report.status), @"reason":@(report.reason), @"mismatchColor":@(report.color),
        @"comparisonMicros":@(micros), @"summarySource":valid ? (report.usedRust ? @"rust" : @"cpp") : (id)NSNull.null,
        @"sharedPhases":@(PHOrbSpinnerVariants(&board)), @"goals":PHOrbGoalsJSON(&goals),
        @"bonusFirstWave":@(goals.bonusFirstWave), @"colors":[colors copy]};
}
#endif

// The original leader predicates and Combo proof belong to this generation.
// A later tier may have dropped a recipe or attack requirement.
NSDictionary *SpinnerPhaseResult(const PHOrbBoard &board, const PHOrbSolveOptions &options,
                                 NSDictionary *leaderProof, const PHOrbGoalSet &leaderGoals,
                                 const PHOrbPhaseSummaries::Entry *entry) {
    PHOrbEvaluation value{};
    if (!PHOrbEvaluateWithOptions(board,options,value)) return nil;
    id leaderMet = leaderProof[@"originalLeaderMet"] ?: NSNull.null;
    if (leaderProof && !leaderProof[@"reason"]) {
        PHOrbEvaluation original{};
        if (value.unmatchableRecovered && !leaderGoals.bonusFirstWave) {
            // Replay the same removal sequence for the original leader. The
            // fixed stage's extra heart and color requirements belong to the tier.
            PHOrbSolveOptions leader;
            leader.goals = leaderGoals;
            leader.fixedBoard = options.fixedBoard;
            if (PHOrbEvaluateWithOptions(board, leader, original))
                leaderMet = @(original.matchedGoals == leaderGoals.count &&
                              original.firstWaveCombos >= leaderGoals.minimumFirstWaveCombos);
        } else if (PHOrbEvaluate(board,leaderGoals,original)) leaderMet = @(original.goalsMet);
    }
    uint8_t columns[PHOrbBasicTypes]{};
    PHOrbPhaseShapes fallback{};
    if (entry) {
        // This evaluation is local to the display. Only activity scoring limits
        // the Combo total. A first-wave goal restricts its own hits separately.
        const auto &summary = entry->stats;
        std::copy_n(summary.colors.pureColumnGroups, PHOrbBasicTypes, columns);
        value.firstWaveCombos = summary.firstWaveCombos;
        value.combos = options.activity.firstWaveOnly ? summary.firstWaveCombos : summary.allWaveCombos;
        value.cascadeWaves = summary.cascadeWaves;
        value.firstWaveFours = summary.firstWaveFours;
        value.firstWaveFourColors = summary.firstWaveFourColors;
        value.firstWaveHeartOrbs = summary.firstWaveHeartOrbs;
        value.heartMatches = summary.heartMatches;
        value.heartFours = summary.heartFours;
        value.heartRecoveryUnits = summary.heartRecoveryUnits;
        std::copy_n(summary.largestGroups, PHOrbBasicTypes, value.largestGroups);
    } else if (!PHOrbEvaluateFirstWaveShapes(board, columns, fallback)) return nil;
    const auto &shapes = entry ? entry->shapes : fallback;
    NSMutableArray *columnGroups = [NSMutableArray array], *goalHits = [NSMutableArray array];
    NSMutableArray *lGroups = [NSMutableArray array], *crossGroups = [NSMutableArray array];
    NSMutableArray *rows = [NSMutableArray array], *squares = [NSMutableArray array], *largest = [NSMutableArray array];
    for (unsigned c = 0; c < PHOrbBasicTypes; ++c) {
        [columnGroups addObject:@(columns[c])];
        [lGroups addObject:@(shapes.lGroups[c])];
        [crossGroups addObject:@(shapes.crossGroups[c])];
        [rows addObject:@(shapes.rowGroups[c])];
        [squares addObject:@(shapes.squareGroups[c])];
        [largest addObject:@(value.largestGroups[c])];
    }
    for (unsigned g = 0; g < options.goals.count; ++g) [goalHits addObject:@(value.goalHits[g])];
    return @{@"originalLeaderMet":leaderMet, @"goalsMet":@(value.goalsMet), @"goalHits":goalHits,
        @"firstWaveCombos":@(value.firstWaveCombos), @"combos":@(value.combos), @"cascadeWaves":@(value.cascadeWaves),
        @"pureColumnGroups":columnGroups, @"lGroups":lGroups, @"crossGroups":crossGroups,
        @"rowGroups":rows, @"squareGroups":squares, @"largestGroups":largest,
        @"firstWaveFourColors":@(value.firstWaveFourColors), @"firstWaveFours":@(value.firstWaveFours),
        @"effectiveAttackFourColors":@(value.attackFourColors), @"resolvedAttackColors":@(value.resolvedAttackColors),
        @"attackShapeHeuristic":@(value.attackShapeValue), @"firstWaveHeartOrbs":@(value.firstWaveHeartOrbs),
        @"heartMatches":@(value.heartMatches), @"heartFours":@(value.heartFours),
        @"heartRecoveryUnits":@(value.heartRecoveryUnits),
        @"baselineHeartHealingEstimate":value.healingTarget ? @(value.healingEstimate) : (id)NSNull.null};
}

NSDictionary *ColorPhaseTrace(const PHOrbBoard &released, const PHOrbSolveOptions &options, int independentSpinner,
                              NSDictionary *leaderProof, const PHOrbGoalSet &leaderGoals,
                              const PHOrbPhaseSummaries *summaries) {
    // Evaluate the verified prediction only. Freeze each legal phase without
    // letting a spinner-free copy opt into cascade shape credit.
    if (!PHOrbBoardValid(&released) || !PHOrbGoalsValid(&options.goals)) return @{ @"valid":@NO };
    const unsigned size = released.width * released.height;
    if (independentSpinner >= int(size)) return @{ @"valid":@NO };
    std::vector<unsigned> clauses;
    const unsigned minimum = released.minErase ? released.minErase : 3;
    for (unsigned g = 0; g < options.goals.count; ++g) {
        const auto &goal = options.goals.items[g];
        if (goal.kind == PHOrbGoalColors || (goal.kind == PHOrbGoalMatch && goal.count == 1 &&
            goal.colors && !(goal.colors & (goal.colors - 1)) && goal.length <= minimum)) clauses.push_back(g);
    }
    const bool hasRecovery = options.fixedBoard.unmatchableRecoveryColors != 0;
    if (clauses.empty() && !released.spinnerMask && !hasRecovery)
        return @{ @"valid":@YES,@"applicable":@NO,@"phases":@[] };
    PHOrbSolveOptions probe; probe.fixedBoard = options.fixedBoard;
    probe.goals.count = 6;
    probe.goals.bonusFirstWave = options.goals.bonusFirstWave || options.activity.firstWaveOnly;
    for (unsigned c = 0; c < 6; ++c) probe.goals.items[c] = {PHOrbGoalColors,uint8_t(1u << c),1,0};
    const unsigned variants = PHOrbSpinnerVariants(&released);
    auto frozenOptions = options;
    frozenOptions.allowCascadeShapes = false;
    const bool independent = independentSpinner >= 0 &&
        (released.spinnerMask & (UINT64_C(1) << independentSpinner)) &&
        !(released.flags[independentSpinner] & PHOrbFlagLocked);
    unsigned sharedVariants = variants;
    if (independent) {
        auto others = released;
        others.flags[independentSpinner] |= PHOrbFlagLocked;
        sharedVariants = PHOrbSpinnerVariants(&others);
    }
    const unsigned targetVariants = independent ? variants : 1;
    // Choose one source for the entire grid, including a late mismatch in a
    // multi-take cycle. Actual goals and leader proof are evaluated separately.
    const auto *verified = summaries ? summaries->forGrid(sharedVariants,targetVariants) : nullptr;
    NSArray *names = @[@"火",@"水",@"木",@"光",@"闇",@"心"];
    NSMutableArray *phases = [NSMutableArray array];
    bool leaderFailed = false, leaderUnknown = false;
    unsigned failedUnion = 0;
    for (unsigned shared = 0; shared < sharedVariants; ++shared)
        for (unsigned target = 0; target < targetVariants; ++target) {
            auto board = released;
            for (unsigned i = 0; i < size; ++i) if ((released.spinnerMask & (UINT64_C(1) << i)) &&
                !(released.flags[i] & PHOrbFlagLocked))
                board.types[i] = PHOrbSpinnerType(&released,i,independent && i == unsigned(independentSpinner) ? target : shared);
            board.spinnerMask = 0; board.spinnerColors = 0;
            unsigned matched = 0, firstWaveColors = 0;
            PHOrbPhaseRecovery recovery{};
            const auto *entry = verified ? &verified[shared * targetVariants + target] : nullptr;
            if (entry) {
                firstWaveColors = entry->stats.colors.firstWaveColors;
                matched = probe.goals.bonusFirstWave ? firstWaveColors : entry->stats.colors.allWaveColors;
                recovery = entry->recovery;
            } else {
                PHOrbEvaluation evaluation{};
                if (!PHOrbEvaluateWithOptions(board,probe,evaluation)) return @{ @"valid":@NO };
                firstWaveColors = evaluation.firstWaveColors;
                for (unsigned c = 0; c < PHOrbBasicTypes; ++c) if (evaluation.goalHits[c]) matched |= 1u << c;
                recovery = {uint8_t(evaluation.unmatchableRecovered), evaluation.recoveredColors, evaluation.recoveryHeartFours};
            }
            NSMutableArray *deficits = [NSMutableArray array];
            for (unsigned g : clauses) {
                const auto &goal = options.goals.items[g];
                const bool firstOnly = probe.goals.bonusFirstWave || PHOrbGoalNeedsFirstWaveHearts(&options.goals,&goal);
                const unsigned clauseMatched = firstOnly ? firstWaveColors : matched;
                const unsigned hits = unsigned(__builtin_popcount(clauseMatched & goal.colors));
                if (hits >= goal.count) continue;
                const unsigned missing = goal.colors & ~clauseMatched;
                failedUnion |= missing;
                NSMutableArray *missingNames = [NSMutableArray array];
                for (unsigned c = 0; c < 6; ++c) if (missing & (1u << c)) [missingNames addObject:names[c]];
                [deficits addObject:@{@"goalIndex":@(g),@"firstWaveOnly":@(firstOnly),@"matchedColorCount":@(hits),@"requiredColorCount":@(goal.count),
                    @"additionalColorsNeeded":@(goal.count - hits),@"absentAllowedColors":@(missing),@"absentAllowedColorNames":missingNames}];
            }
            NSMutableDictionary *phase = [@{@"sharedPhase":@(shared),@"independentPhase":independent ? @(target) : @(-1),
                @"matchedColors":@(matched),@"firstWaveColors":@(firstWaveColors),@"deficits":deficits} mutableCopy];
            if (hasRecovery) {
                phase[@"unmatchableRecoveryPredicted"] = @(recovery.unmatchableRecovered != 0);
                phase[@"recoveredColors"] = @(recovery.recoveredColors);
                phase[@"recoveryHeartFours"] = @(recovery.recoveryHeartFours);
            }
            if (released.spinnerMask) {
                NSDictionary *detail = SpinnerPhaseResult(board,frozenOptions,leaderProof,leaderGoals,entry);
                if (!detail) return @{@"valid":@NO};
                id met = detail[@"originalLeaderMet"];
                if (met == NSNull.null) leaderUnknown = true;
                else if (![met boolValue]) leaderFailed = true;
                [phase addEntriesFromDictionary:detail];
            }
            [phases addObject:[phase copy]];
        }
    NSMutableArray *missingNames = [NSMutableArray array];
    for (unsigned c = 0; c < 6; ++c) if (failedUnion & (1u << c)) [missingNames addObject:names[c]];
    id leaderMet = !released.spinnerMask || (leaderUnknown && !leaderFailed) ? (id)NSNull.null : @(!leaderFailed);
    return @{@"valid":@YES,@"applicable":@YES,@"scope":independent ? @"target-independent-other-shared-phases" : @"all-shared-spinner-phases",
        @"source":@"predicted-board", @"colorClauseCount":@(clauses.size()),
#ifdef PH_ORB_RUST_SHADOW
        @"summarySource":verified ? @"rust" : @"cpp",
#endif
        @"originalLeaderMet":leaderMet,
        @"firstWaveOnly":@(probe.goals.bonusFirstWave),@"firstWaveHeartsRequired":@(options.goals.firstWaveHearts),@"phases":phases,@"phaseCount":@(phases.count),
        @"missingInAnyFailedPhase":@(failedUnion),@"missingInAnyFailedPhaseNames":[missingNames componentsJoinedByString:@"／"],
        @"missingSemantics":@"absent allowed alternatives in unmet colour clauses; only additionalColorsNeeded is required"};
}
NSDictionary *ThornBudgetTrace(const PHOrbSolveOptions &options) {
    const auto &t = options.thorns;
    const bool valid = t.known && t.hp > 0 && t.hp <= t.maximumHP && t.maximumHP <= INT32_MAX && t.pendingDamage < t.hp;
    return @{@"known":@(t.known), @"valid":@(valid),
        @"hp":t.known ? @(t.hp) : NSNull.null, @"maximumHP":t.known ? @(t.maximumHP) : NSNull.null,
        @"pendingDamage":t.known ? @(t.pendingDamage) : NSNull.null,
        @"maximumAdditionalDamage":valid ? @(t.hp - t.pendingDamage - 1) : NSNull.null,
        @"recoveryPolicy":options.allowThornsWithHeartMatch ? @"first-wave-heart-match" : @"first-wave-heart-four",
        @"healingEstimated":@(PHOrbHealingValid(options.healing)), @"healingCreditedToBudget":@NO};
}
NSDictionary *EvaluationTrace(const PHOrbEvaluation &value, const PHOrbGoalSet &goals) {
    NSMutableArray *hits = [NSMutableArray array], *retained = [NSMutableArray array];
    for (unsigned g = 0; g < goals.count; ++g) [hits addObject:@(value.goalHits[g])];
    for (unsigned c = 0; c < 6; ++c) [retained addObject:@(value.retainedAfterConversion[c])];
    return @{@"valid":@YES, @"scope":@"all-shared-spinner-phases", @"goalsMet":@(value.goalsMet), @"goalHits":hits, @"combos":@(value.combos),
        @"firstWaveCombos":@(value.firstWaveCombos), @"comboFirstWaveRequired":@(goals.comboFirstWave),
        @"minimumFirstWaveCombos":@(goals.minimumFirstWaveCombos),
        @"firstWaveColors":@(value.firstWaveColors),@"resolvedAttackColors":@(value.resolvedAttackColors),@"firstWaveFours":@(value.firstWaveFours),
        @"firstWaveFourColors":@(value.firstWaveFourColors),
        @"effectiveAttackFourColors":@(value.attackFourColors),
        @"resolvedFours":@(value.resolvedFours),@"fixedBoardSatisfied":@(value.fixedBoardSatisfied),
        @"unmatchableRecoveryPredicted":@(value.unmatchableRecovered),@"recoveredColors":@(value.recoveredColors),
        @"recoveryHeartFours":@(value.recoveryHeartFours),@"nativeUnmatchableRecoveryConfirmed":@NO,
        @"bonusTriggersFirstWaveRequired":@(goals.bonusFirstWave),@"firstWaveHeartsRequired":@(goals.firstWaveHearts),
        @"cascadeShapes":@(value.cascadeShapes), @"cascadeWaves":@(value.cascadeWaves), @"cascadeWavesScope":@"maximum-across-phases",
        @"cascadeGoalHits":@[@(value.cascadeGoalHits[0]),@(value.cascadeGoalHits[1]),@(value.cascadeGoalHits[2]),
            @(value.cascadeGoalHits[3]),@(value.cascadeGoalHits[4]),@(value.cascadeGoalHits[5])],
        @"activityHeuristic":@(value.activityValue), @"nativeScoreKnown":@NO,
        @"preparationReady":@(value.preparationReady),@"retainedAfterConversion":retained,
        @"rowGroups":@[@(value.rowGroups[0]),@(value.rowGroups[1]),@(value.rowGroups[2]),@(value.rowGroups[3]),@(value.rowGroups[4]),@(value.rowGroups[5])],
        @"squareGroups":@[@(value.squareGroups[0]),@(value.squareGroups[1]),@(value.squareGroups[2]),@(value.squareGroups[3]),@(value.squareGroups[4]),@(value.squareGroups[5])],
        @"largestGroups":@[@(value.largestGroups[0]),@(value.largestGroups[1]),@(value.largestGroups[2]),@(value.largestGroups[3]),@(value.largestGroups[4]),@(value.largestGroups[5])],
        @"shapeGroupsScope":@"first-wave-all-modes-minimum-across-phases",
        @"linkGroups":@[@(value.linkGroups[0]),@(value.linkGroups[1]),@(value.linkGroups[2]),@(value.linkGroups[3]),@(value.linkGroups[4]),@(value.linkGroups[5])],
        @"hazardsSafe":@(value.hazardsSafe), @"poisonErased":@(value.poisonErased),
        @"mortalPoisonErased":@(value.mortalPoisonErased),
        @"baselineHeartHealingEstimate":@(value.healingEstimate), @"healingPreferenceProgress":@(value.healingProgress),
        @"healingPreferenceTarget":@(value.healingTarget), @"healingPreferenceActive":@(value.healingTarget!=0),
        @"healingIsSurvivalBound":@NO,
        @"firstWaveHeartOrbs":@(value.firstWaveHeartOrbs),@"heartRecoveryUnits":@(value.heartRecoveryUnits),
        @"heartRecoveryScope":@"16x-first-wave-ordinary-group-and-combo-factor-no-rcv-or-enhancement",
        @"attackShapeHeuristic":@(value.attackShapeValue), @"memberAttackBaseline":@(value.attackBaseline),
        @"memberAttackBaselineActive":@(value.attackBaselineKnown),
        @"masterRainbow":@{@"awakening":@141,@"effectiveCount":@(value.masterAwakenings),
            @"status":!value.masterAwakenings ? @"no-effective-awakening" : !value.masterTimingKnown ? @"clock-unavailable" :
                value.masterColors<4 ? @"missing-attack-colors" : !value.masterActive ? @"over-time" : @"predicted-active",
            @"minimumAttackColors":@(value.masterColors),@"timingKnown":@(value.masterTimingKnown),
            @"requiredFrames":@(value.masterRequiredFrames),@"limitFrames":@(value.masterLimitFrames),
            @"predictedActive":@(value.masterActive),@"followUpBasisPoints":@(value.masterFollowUpBasisPoints),
            @"untimedAttackBaseline":@(value.attackUntimedBaseline),@"nativeActivationVerified":@NO,
            @"colorScope":@"existing-orbs-per-phase-no-random-refill",@"damageVerified":@NO},
        @"minimalRecoveryRoute":@(value.minimalRoute),
        @"unmatchedBombs":@(value.unmatchedBombs), @"remainingHazards":@(value.remainingHazards),
        @"heartFours":@(value.heartFours), @"heartMatches":@(value.heartMatches)};
}
NSDictionary *FixedConstraintTrace(const PHOrbEvaluation &value, const PHOrbFixedBoardPolicy &policy,
    const PHOrbBoard &board, NSString *scope) {
    // Report the already checked evaluation. These fields never authorize a
    // route; generic colorPhases retains its separate saved-goal semantics.
    NSString *mode=@"normal";
    switch (policy.mode) {
        case PHOrbFixedBoardMode::Normal: break;
        case PHOrbFixedBoardMode::OneCombo: mode=@"one_combo"; break;
        case PHOrbFixedBoardMode::SixColorStall: mode=@"six_colors_no_fours"; break;
        case PHOrbFixedBoardMode::FourAttack: mode=@"six_colors_fours"; break;
        case PHOrbFixedBoardMode::LOnly: mode=@"l_only"; break;
    }
    const unsigned recoveryColor=policy.unmatchableRecoveryColors ? board.unmatchableColors & 63u : 0;
    const unsigned firstRequired=policy.firstColors & ~recoveryColor;
    const unsigned missing=firstRequired & ~value.firstWaveColors & 63u;
    const unsigned recoveryMissing=recoveryColor & policy.firstColors & ~value.recoveredColors;
    const unsigned exact=policy.mode==PHOrbFixedBoardMode::OneCombo ? 3 : policy.mode==PHOrbFixedBoardMode::LOnly ? 5 : 0;
    NSArray *colorNames=@[@"火",@"水",@"木",@"光",@"闇",@"心"];
    NSMutableArray *missingNames=[NSMutableArray array];
    for (unsigned c=0;c<6;++c) if (missing&(1u<<c)) [missingNames addObject:colorNames[c]];
    NSString *missingColorNames=[missingNames componentsJoinedByString:@"／"];
    const unsigned missingFours=policy.requireSixColorFours ? 63u & ~value.firstWaveFourColors : 0;
    NSMutableArray *missingFourNames=[NSMutableArray array];
    for (unsigned c=0;c<6;++c) if (missingFours&(1u<<c)) [missingFourNames addObject:colorNames[c]];
    NSString *missingFourColorNames=[missingFourNames componentsJoinedByString:@"／"];
    NSMutableArray *deficits=[NSMutableArray array];
    if (missingFours) [deficits addObject:@{@"kind":@"six-color-fours",@"missingColors":@(missingFours),
        @"missingColorNames":missingFourColorNames,@"observedMinimum":@(value.firstWaveFours)}];
    if (missing) [deficits addObject:@{@"kind":@"first-colors",@"missingColors":@(missing),
        @"missingColorNames":missingColorNames}];
    if (policy.requireHeartFour && !value.heartFours && !(recoveryColor && value.recoveryHeartFours))
        [deficits addObject:@{@"kind":recoveryColor==32 ? @"recovery-heart-four" : @"heart-four",@"required":@1,@"observedMinimum":@(value.heartFours)}];
    if (recoveryColor && (!value.unmatchableRecovered || recoveryMissing))
        [deficits addObject:@{@"kind":@"unmatchable-recovery",@"missingColors":@(recoveryMissing),@"firstGroupRecovers":@(value.unmatchableRecovered)}];
    if (policy.mode==PHOrbFixedBoardMode::SixColorStall && value.resolvedFours)
        [deficits addObject:@{@"kind":@"forbidden-fours",@"observedMaximum":@(value.resolvedFours)}];
    if (exact && !value.fixedBoardSatisfied) [deficits addObject:@{@"kind":@"single-removal",@"requiredOrbs":@(exact)}];
    if (value.resolvedAttackColors & policy.forbiddenMatchColors)
        [deficits addObject:@{@"kind":@"absorbed-colors",@"matchedMask":@(value.resolvedAttackColors & policy.forbiddenMatchColors)}];
    if (!value.fixedBoardSatisfied && !deficits.count)
        [deficits addObject:@{@"kind":@"phase-constraint"}];
    return @{@"valid":@YES,@"applicable":@(policy.mode!=PHOrbFixedBoardMode::Normal || policy.firstColors || policy.requireHeartFour || policy.forbiddenMatchColors || policy.unmatchableRecoveryColors),
        @"generalUnmatchableRecovery":@(policy.generalUnmatchableRecovery),
        @"scope":scope ?: @"all-shared-spinner-phases",@"mode":mode,@"satisfied":@(value.fixedBoardSatisfied),
        @"requiredColors":@(policy.firstColors),@"requiredFirstColors":@(firstRequired),@"firstColorsInEveryPhase":@(value.firstWaveColors),
        @"unmatchableRecoveryColors":@(policy.unmatchableRecoveryColors),@"requiredRecoveryColor":@(recoveryColor),
        @"recoveredColorsInEveryPhase":@(value.recoveredColors),@"recoveryHeartFoursMinimum":@(value.recoveryHeartFours),
        @"unmatchableRecoveryPredicted":@(value.unmatchableRecovered),
        @"missingFirstColors":@(missing),@"missingFirstColorNames":missingColorNames,
        @"requireHeartFour":@(policy.requireHeartFour),@"firstWaveHeartFoursMinimum":@(value.heartFours),
        @"requireSixColorFours":@(policy.requireSixColorFours),@"firstWaveFourColorsInEveryPhase":@(value.firstWaveFourColors),
        @"missingFirstFourColors":@(missingFours),@"missingFirstFourColorNames":missingFourColorNames,
        @"forbidFours":@(policy.mode==PHOrbFixedBoardMode::SixColorStall),@"resolvedFoursMaximum":@(value.resolvedFours),
        @"exactRemovalOrbs":@(exact),@"firstWaveCombosMinimum":@(value.firstWaveCombos),
        @"resolvedCombosMinimum":@(value.combos),@"erasedMinimum":@(value.erased),
        @"countSemantics":@"per-phase minima; separate minima need not describe the same phase",@"deficits":deficits};
}
NSString *SolveStatusName(PHOrbSolveStatus status) {
    switch (status) {
        case PHOrbSolveStatus::Solved: return @"solved";
        case PHOrbSolveStatus::GoalsUnmet: return @"goals-unmet";
        case PHOrbSolveStatus::Unsafe: return @"unsafe";
        case PHOrbSolveStatus::InsufficientOrbs: return @"insufficient-orbs";
        case PHOrbSolveStatus::IncompatibleGoals: return @"incompatible-goals";
        case PHOrbSolveStatus::NoRoute: return @"no-route";
        case PHOrbSolveStatus::Cancelled: return @"cancelled";
        case PHOrbSolveStatus::Invalid: return @"invalid";
        case PHOrbSolveStatus::Failed: return @"failed";
    }
    return @"unknown";
}
NSString *PoisonFailureContext(const PHOrbEvaluation &evaluation, const PHOrbSolveOptions &options) {
    if (!evaluation.poisonErased) return @"";
    if (!options.allowPoisonWithHeartFour) return [NSString stringWithFormat:
        @"候選路徑會消除毒／猛毒共 %u 顆；目前策略設定為避毒。\n", evaluation.poisonErased];
    return !evaluation.heartFours ? @"候選路徑會消毒／猛毒，但未在全部轉轉相位達成首消心四連；未開放執行。\n" : @"";
}
#include "PHOrbFailurePresentation.inc"
NSDictionary *SkillDecisionContext(const PHOrbSnapshot &state, NSUInteger slot, bool attempted = false) {
    const auto &member = state.automation.members[slot];
    unsigned counts[PHOrbTypes]{};
    bool known = state.automation.boardKnown && PHOrbDimensionsSupported(state.board.width, state.board.height);
    if (known) for (unsigned i = 0; i < state.board.width * state.board.height; ++i) {
        if (state.board.types[i] >= PHOrbTypes) known = false;
        else ++counts[state.board.types[i]];
    }
    NSMutableArray *orbCounts = [NSMutableArray array];
    if (known) for (unsigned count : counts) [orbCounts addObject:@(count)];
    return @{@"number":@(member.number), @"state":@(member.state), @"charge":@(member.charge),
        @"identityNumber":@(member.identityNumber), @"identityAssist":@(member.identityAssist),
        @"temporaryKnown":@(member.temporaryKnown), @"temporaryID":@(member.temporaryID), @"temporaryTurns":@(member.temporaryTurns),
        @"selection":@(member.selection), @"active":@(member.active), @"bound":@(member.bound),
        @"skillStages":@[@(member.skillStage[0]), @(member.skillStage[1])],
        @"cachedSkillStages":@[@(member.cachedSkillStage[0]), @(member.cachedSkillStage[1])],
        @"skillLevels":@[@(member.skillLevel[0]), @(member.skillLevel[1])],
        @"memberSkillUses":@[@(member.skillUses[0]), @(member.skillUses[1])],
        @"assistCatalogID":@(member.assistCatalogID), @"assistState":@(member.assistState), @"orbCounts":orbCounts,
        @"boardWidth":@(state.board.width), @"boardHeight":@(state.board.height),
        @"spinnerMask":@(state.board.spinnerMask), @"observedPhase":@(state.phase),
        @"observedWave":@(state.wave), @"observedSkillUses":@(state.automation.skillUses), @"nativeAttempt":@(attempted),
        @"skillWindow":@(state.automation.window), @"skillBusy":@(state.automation.busy),
        @"skillWindowBlocks":@(state.automation.windowBlocks), @"skillWindowBlocksKnown":@(state.automation.windowBlocksKnown),
        @"skillWindowReason":PHOrbSkillWindowDescription(&state.automation)};
}
