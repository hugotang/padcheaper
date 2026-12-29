@interface PHOrbSession (SpinnerFailureDiagnosticsTests)
- (void)rememberFailedSearch;
@end

static void ColorPhaseDiagnosticSessionTests() {
    // Keep only an equal-colour adjacent pair movable: preview returns the
    // same known failed layout, independent of search beam or route length.
    FakeOrbEngine *engine = [FakeOrbEngine new];
    const uint8_t failed[] = {4,2,2,2,0,3, 4,3,3,1,0,3, 0,0,0,3,0,3,
        1,1,1,1,0,4, 3,5,5,5,2,2};
    auto &board = engine->live.board;
    std::copy(std::begin(failed),std::end(failed),board.types);
    board.spinnerMask = UINT64_C(1) << 28; board.spinnerColors = 63;
    board.fixedStart = 19;
    board.tapeMask = ((UINT64_C(1) << 30) - 1) & ~((UINT64_C(1) << 18) | (UINT64_C(1) << 19));
    for (unsigned i = 0; i < 30; ++i) board.flags[i] = board.tapeMask & (UINT64_C(1) << i) ? PHOrbFlagTape : 0;
    PHOrbSession *session = [[PHOrbSession alloc] initWithEngine:engine];
    Check(![session.snapshot[@"spinnerHistory"] count] && ![session.snapshot[@"lastSpinnerSuccess"] count] &&
        ![session.snapshot[@"lastSpinnerFailure"] count] && ![session.snapshot[@"slowestSpinnerFailure"] count],
        "a new session starts without spinner evidence");
    NSDictionary *fiveColors = @{@"quality":@"fast",@"mode":@"manual",@"rules":@[],
        @"goals":@[@{@"kind":@"colors",@"colors":@31,@"count":@5},
            @{@"kind":@"match",@"colors":@32,@"count":@1,@"length":@3}]};
    Check([session configureSettings:fiveColors],"missing-colour diagnostic fixture accepts original goals");
    Check(Preview(session,engine),"known unmet layout remains available as a checked preview");
    NSDictionary *trace = session.snapshot[@"searchTrace"];
    NSDictionary *phases = trace[@"colorPhases"];
#ifdef PH_ORB_RUST_SHADOW
    NSDictionary *failureRust = trace[@"rustSimulation"];
    Check([failureRust[@"status"] isEqual:@"match"] && [failureRust[@"generation"] isEqual:trace[@"generation"]] &&
        [failureRust[@"matchedPhases"] isEqual:@6] && [failureRust[@"usedPhases"] isEqual:@6] &&
        [failureRust[@"comparisonMicros"] isKindOfClass:NSNumber.class] && [failureRust[@"comparisonMicros"] doubleValue] >= 0 &&
        [failureRust[@"summarySource"] isEqual:@"rust"] && [phases[@"summarySource"] isEqual:@"rust"] &&
        [[session.snapshot[@"spinnerHistory"] lastObject][@"rustSimulation"] isEqual:failureRust],
        "an unmet preview uses six matched diagnostic phases and retains its comparison time");
#else
    Check(!trace[@"rustSimulation"] && !phases[@"summarySource"] && ![session.snapshot[@"spinnerHistory"] lastObject][@"rustSimulation"],
        "the standard build retains its original diagnostics");
#endif
    Check([phases[@"valid"] boolValue] && [phases[@"phaseCount"] isEqual:@6] &&
        [phases[@"missingInAnyFailedPhase"] isEqual:@16] &&
        [phases[@"missingInAnyFailedPhaseNames"] isEqual:@"闇"] &&
        ![session.snapshot[@"canExecute"] boolValue] && !engine->stages,
        "six-phase diagnostics name the missing dark colour without authorizing a failed preview");
    for (NSDictionary *phase in phases[@"phases"]) {
        NSArray *deficits = phase[@"deficits"];
        Check(deficits.count == 1 && [deficits[0][@"goalIndex"] isEqual:@0] &&
            [deficits[0][@"additionalColorsNeeded"] isEqual:@1] &&
            [deficits[0][@"absentAllowedColors"] isEqual:@16],
            "each failed shared phase preserves the original colour count and exact absent alternatives");
        Check([phase[@"goalsMet"] isEqual:@NO] && phase[@"originalLeaderMet"] == NSNull.null &&
            [phase[@"firstWaveCombos"] unsignedIntValue] >= 5 && [phase[@"firstWaveHeartOrbs"] unsignedIntValue] >= 3 &&
            phase[@"baselineHeartHealingEstimate"] == NSNull.null && [phase[@"pureColumnGroups"] count] == 6,
            "a manual failure keeps phase evidence without inferring leader or RCV data");
        Check([phase[@"firstWaveColors"] isEqual:@47] && [phase[@"matchedColors"] isEqual:@47] &&
            [phase[@"pureColumnGroups"][0] unsignedIntValue] == ([phase[@"sharedPhase"] unsignedIntValue] == 4),
            "the fire column reaches full height only when spinner 28 turns from wood to fire");
    }
    Check([trace[@"spinnerLeaderProof"][@"reason"] isEqual:@"leader-evidence-unavailable"] &&
        [session.snapshot[@"lastSpinnerFailure"] isEqual:trace] && [session.snapshot[@"spinnerHistory"] count] == 1 &&
        [NSJSONSerialization isValidJSONObject:trace],"repeated diagnostics of the same failure keep a single generation");
    Check([trace[@"stageTiming"][@"ordinaryMS"] isKindOfClass:NSNumber.class] &&
        [[session.snapshot[@"spinnerHistory"] lastObject][@"stageTiming"] isEqual:trace[@"stageTiming"]] &&
        ([trace[@"totalElapsedMS"] unsignedLongLongValue] ? [session.snapshot[@"slowestSpinnerFailure"] isEqual:trace] :
            ![session.snapshot[@"slowestSpinnerFailure"] count]),
        "only a positive completed search enters the maximum and its stage timing stays with that generation");

    // Give the real fixture deterministic wall times, independent of host speed.
    // Only the durations model the 5,550 ms and 2 ms failures from 0.5.107.
    auto recordDuration = [&](unsigned milliseconds) {
        NSMutableDictionary *timed = [session.snapshot[@"searchTrace"] mutableCopy];
        timed[@"totalElapsedMS"] = @(milliseconds);
        [session setValue:[timed copy] forKey:@"searchTrace"];
        [session rememberFailedSearch];
    };
    recordDuration(5550);
    trace = session.snapshot[@"searchTrace"];
    Check([session.snapshot[@"slowestSpinnerFailure"] isEqual:trace] && [trace[@"board"][@"types"] count] == 30 &&
        [trace[@"candidateAttempts"] count] && [trace[@"colorPhases"] isEqual:phases],
        "the slow failure keeps its original board, attempts and phase evidence");

    // The same layout already contains four attack colours. Requiring any
    // four-of-five must not list absent dark as an unmet mandatory colour.
    Check([session configureSettings:@{@"quality":@"fast",@"mode":@"manual",@"rules":@[],
        @"goals":@[@{@"kind":@"colors",@"colors":@31,@"count":@4}]}] && Preview(session,engine),
        "optional-colour diagnostic fixture produces a preview");
    phases = session.snapshot[@"searchTrace"][@"colorPhases"];
    Check([phases[@"valid"] boolValue] && [phases[@"missingInAnyFailedPhase"] isEqual:@0],
        "a satisfied subset does not demand every allowed colour");
    for (NSDictionary *phase in phases[@"phases"])
        Check([phase[@"deficits"] count] == 0,"satisfied phase has no invented missing-colour clause");
    Check(![session.snapshot[@"lastSpinnerSuccess"] count] && [session.snapshot[@"spinnerHistory"] count] == 2,
        "a solved preview is not a confirmed spinner release");
    NSDictionary *solved = session.snapshot[@"searchTrace"];
    Execute(session);
    Check(UntilPhase(session,engine,@"complete"),"ordinary spinner avoidance completes a native release");
    NSDictionary *success = session.snapshot[@"lastSpinnerSuccess"];
    NSDictionary *summary = [session.snapshot[@"spinnerHistory"] lastObject];
#ifdef PH_ORB_RUST_SHADOW
    NSDictionary *successRust = solved[@"rustSimulation"];
    Check([successRust[@"generation"] isEqual:success[@"generation"]] && ![successRust isEqual:failureRust] &&
        [successRust[@"usedPhases"] isEqual:@6] && [summary[@"rustSimulation"] isEqual:successRust] &&
        [[session.snapshot[@"executionHistory"] lastObject][@"search"][@"rustSimulation"] isEqual:successRust] &&
        [session.snapshot[@"spinnerHistory"][0][@"rustSimulation"] isEqual:failureRust],
        "release replaces the preview with the same comparison while preserving the earlier failure");
#endif
    Check([success[@"capturedSearch"] isEqual:solved] && [success[@"releaseConfirmed"] boolValue] &&
        [success[@"search"][@"totalElapsedMS"] isEqual:solved[@"totalElapsedMS"]] &&
        [summary[@"stageTiming"] isEqual:solved[@"stageTiming"]] && [success[@"search"][@"stageTiming"] isEqual:solved[@"stageTiming"]] &&
        [success[@"releaseEvaluation"][@"goalsMet"] boolValue] && [success[@"colorPhases"] isEqual:phases] &&
        [summary[@"generation"] isEqual:success[@"generation"]] && [summary[@"status"] isEqual:@"released"] &&
        [summary[@"spinnerCount"] isEqual:@1] && [summary[@"fishing"] isEqual:@NO] && [summary[@"plannedTakes"] isEqual:@0] &&
        [summary[@"firstWaveColors"] isEqual:success[@"releaseEvaluation"][@"firstWaveColors"]] && [session.snapshot[@"spinnerHistory"] count] == 2,
        "the acknowledgement replaces its preview and keeps the matching search and actual release check");
    board.spinnerMask = board.spinnerColors = 0;
    for (unsigned later = 0; later < 3; ++later) {
        engine->live.phase = 2; engine->live.moves = 0;
        Check(Preview(session,engine),"the next non-spinner board has a legal two-cell preview");
        Execute(session);
        Check(UntilPhase(session,engine,@"complete"),"a later non-spinner board releases");
#ifdef PH_ORB_RUST_SHADOW
        NSDictionary *execution = [session.snapshot[@"executionHistory"] lastObject];
        NSDictionary *rust = execution[@"search"][@"rustSimulation"];
        Check([rust[@"generation"] isEqual:execution[@"generation"]] && [rust[@"usedPhases"] isEqual:@1] &&
            [rust isEqual:session.snapshot[@"searchTrace"][@"rustSimulation"]],
            "an ordinary color goal retains its own single-phase comparison");
#endif
    }
    [session queueStop:@"retention fixture finished"];
    Check([session configureQuality:@"balanced"] && [session.snapshot[@"executionHistory"] count] == 3 &&
        ![[session.snapshot[@"executionHistory"] valueForKey:@"generation"] containsObject:success[@"generation"]] &&
        [session.snapshot[@"lastSpinnerSuccess"] isEqual:success] && [session.snapshot[@"lastSpinnerFailure"] isEqual:trace] &&
        [session.snapshot[@"spinnerHistory"] count] == 2 && ![session.snapshot[@"lastFishingSuccess"] count] &&
        [NSJSONSerialization isValidJSONObject:session.snapshot],
        "ordinary releases, eviction, stop and settings changes preserve both spinner records independently of fishing");
    engine->live.phase = 2; engine->live.moves = 0;
    board.spinnerMask = UINT64_C(1) << 28; board.spinnerColors = 63;
    for (unsigned i = 0; i < 17; ++i) {
        [session queueRead];
        Check(UntilSolveStarts(session,engine),"the cancellation fixture catches a fresh generation before completion");
        [session queueStop:@"interrupted before preview"];
    }
    NSArray *history = session.snapshot[@"spinnerHistory"];
#ifdef PH_ORB_RUST_SHADOW
    for (NSDictionary *entry in history)
        Check(entry[@"rustSimulation"] == NSNull.null, "an interrupted search cannot borrow an earlier comparison");
#endif
    Check(history.count == 16 && [NSSet setWithArray:[history valueForKey:@"generation"]].count == 16 &&
        [[history lastObject][@"generation"] isEqual:session.snapshot[@"lastSpinnerFailure"][@"generation"]] &&
        [[history lastObject][@"status"] isEqual:@"cancelled"] && [history lastObject][@"deadline"] == NSNull.null &&
        [history lastObject][@"steps"] == NSNull.null && [history lastObject][@"plannedTakes"] == NSNull.null &&
        ![[history lastObject][@"stageTiming"] count] && [session.snapshot[@"slowestSpinnerFailure"] isEqual:trace] &&
        [session.snapshot[@"lastSpinnerSuccess"] isEqual:success],
        "the summary ring evicts old generations without losing a release or inventing interrupted solver results");

    [session monitorReadiness];
    engine->live.present = engine->live.valid = false;
    Tick(session,engine,Frame(),0.3);
    [session stopReadinessMonitoring];
    Check(![session.snapshot[@"skillEvidenceContext"][@"current"] boolValue] && [session.snapshot[@"slowestSpinnerFailure"] isEqual:trace],
        "leaving the scene preserves the slowest failure for a stopped diagnostic export");
    engine->live.present = engine->live.valid = true;
    Check([session configureSettings:fiveColors] && Preview(session,engine),"the same entry can bind again after observation pauses");
    recordDuration(2);
    NSDictionary *recent = session.snapshot[@"lastSpinnerFailure"];
    Check([recent[@"totalElapsedMS"] isEqual:@2] && ![recent[@"generation"] isEqual:trace[@"generation"]] &&
        [session.snapshot[@"slowestSpinnerFailure"] isEqual:trace],"a brief later failure updates the latest trace without evicting the slow one");
    ++engine->live.identity.entryHash[0];
    Tick(session,engine,Frame(),0.3);
    [session rememberFailedSearch]; // The retained trace still belongs to the preceding battle.
    Check(![session.snapshot[@"slowestSpinnerFailure"] count] && [session.snapshot[@"lastSpinnerFailure"] isEqual:recent],
        "a distinct solo entry in the same dungeon starts a fresh maximum and preserves the latest historical failure");
}
