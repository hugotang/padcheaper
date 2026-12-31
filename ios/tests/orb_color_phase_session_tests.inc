#include "orb_attack_fixture.h"

@interface PHOrbSession (SpinnerFailureDiagnosticsTests)
- (void)rememberFailedSearch;
@end

static void SpinnerCascadeStatsSessionTests() {
    // Freeze the 0.5.110-rust G11 prediction by allowing only a swap of two
    // light orbs. The second preview applies the 8P first-removal policy to
    // the same solo layout. Neither preview stages input.
    for (bool firstOnly : {false, true}) {
        FakeOrbEngine *engine = [[FakeOrbEngine alloc] initWithWidth:7 height:6];
        if (firstOnly) SetMultiplayer(engine, 8, 7);
        auto &board = engine->live.board;
        const char *predicted = "321235335553503232352325235234523323250304";
        board.spinnerMask = UINT64_C(1) << 29;
        board.spinnerColors = 63;
        board.fixedStart = 1;
        board.tapeMask = ((UINT64_C(1) << 42) - 1) & ~(UINT64_C(1) | (UINT64_C(1) << 7));
        for (unsigned i = 0; i < 42; ++i) {
            board.types[i] = uint8_t(predicted[i] - '0');
            board.flags[i] = board.tapeMask & (UINT64_C(1) << i) ? PHOrbFlagTape : 0;
        }
        PHOrbSession *session = [[PHOrbSession alloc] initWithEngine:engine];
        NSDictionary *settings = @{@"quality":@"fast", @"mode":@"manual", @"rules":@[],
            @"goals":@[@{@"kind":@"match", @"colors":@8, @"count":@1, @"length":@3}]};
        Check([session configureSettings:settings] && Preview(session, engine) && !engine->stages,
            "G11 frozen release reaches preview");
        NSDictionary *trace = session.snapshot[@"searchTrace"];
        NSArray *phases = trace[@"colorPhases"][@"phases"];
        Check(phases.count == 6, "G11 keeps all six spinner offsets");
#ifdef PH_ORB_RUST_SHADOW
        NSDictionary *rust = trace[@"rustSimulation"];
        Check([rust[@"abiVersion"] isEqual:@5] && [rust[@"summarySource"] isEqual:@"rust"] &&
            [rust[@"usedPhases"] isEqual:@6] && [rust[@"groups"] isEqual:@48] && [rust[@"waves"] isEqual:@11],
            "G11 uses the complete v5 grid under both Combo policies");
#endif
        for (NSDictionary *phase in phases) {
            const bool direct = [phase[@"sharedPhase"] isEqual:@4];
            const unsigned first = direct ? 8 : 7;
            Check([phase[@"firstWaveCombos"] isEqual:@(first)] && [phase[@"combos"] isEqual:@(firstOnly ? first : 8u)] &&
                [phase[@"cascadeWaves"] isEqual:@(direct ? 0 : 1)] && [phase[@"goalsMet"] boolValue],
                "only the activity restricts displayed Combos while the underlying cascade stays observable");
            Check([phase[@"firstWaveFours"] isEqual:@(direct ? 2 : 1)] &&
                [phase[@"firstWaveFourColors"] isEqual:@(direct ? 36 : 32)] &&
                [phase[@"largestGroups"] isEqual:@[@0,@0,@(direct ? 4 : 3),@6,@0,@4]] &&
                [phase[@"firstWaveHeartOrbs"] isEqual:@10] && [phase[@"heartMatches"] isEqual:@3] &&
                [phase[@"heartFours"] isEqual:@1] && [phase[@"heartRecoveryUnits"] isEqual:@(direct ? 143 : 130)],
                "G11 sizes, fours and recovery use that offset's first removal");
        }
    }
}

static void SpinnerShapeSessionTests() {
    // Freeze G46's released layout (72ab2dc0fdae) and a second layout where
    // the spinner decides whether a water cross appears beside a fire square.
    for (bool recorded : {true,false}) {
        auto engine=[[FakeOrbEngine alloc] initWithWidth:7 height:6];
        auto &board=engine->live.board;
        const char *layout=recorded ? "053212335324535232333533445255345325533222" :
            "0002415" "0004111" "0005214" "4444444" "2310531" "3121052";
        const unsigned start=recorded ? 28 : 0;
        board.spinnerMask=UINT64_C(1) << (recorded ? 31 : 5);
        board.spinnerColors=recorded ? 63 : 6;
        board.fixedStart=uint8_t(start+1);
        board.tapeMask=((UINT64_C(1)<<42)-1) & ~(UINT64_C(3)<<start);
        for (unsigned i=0;i<42;++i) {
            board.types[i]=uint8_t(layout[i]-'0');
            board.flags[i]=board.tapeMask & (UINT64_C(1)<<i) ? PHOrbFlagTape : 0;
        }
        auto session=[[PHOrbSession alloc] initWithEngine:engine];
        NSDictionary *settings=@{@"mode":@"manual",@"quality":@"fast",@"rules":@[],
            @"goals":@[@{@"kind":@"match",@"colors":@(recorded ? 8 : 1),@"count":@1,@"length":@3}]};
        Check([session configureSettings:settings] && Preview(session,engine) && !engine->stages,
            "frozen shape preview does not stage input");
        NSDictionary *trace=session.snapshot[@"searchTrace"];
        NSArray *phases=trace[@"colorPhases"][@"phases"];
        Check(phases.count==(recorded ? 6u : 2u),"shape previews retain every spinner offset");
#ifdef PH_ORB_RUST_SHADOW
        Check([trace[@"rustSimulation"][@"abiVersion"] isEqual:@5] &&
            [trace[@"rustSimulation"][@"summarySource"] isEqual:@"rust"] &&
            [trace[@"rustSimulation"][@"usedPhases"] isEqual:@(phases.count)],
            "the full v5 shape grid is adopted for this preview");
#endif
        for (NSDictionary *phase in phases) {
            if (recorded) {
                Check([phase[@"lGroups"] isEqual:@[@0,@0,@1,@1,@0,@0]] && [phase[@"goalHits"] isEqual:@[@2]],
                    "G46 retains both L groups and evaluates the requested light goal separately");
            } else {
                const BOOL cross=[phase[@"sharedPhase"] isEqual:@0];
                Check([phase[@"crossGroups"] isEqual:@[@0,@(cross ? 1 : 0),@0,@0,@0,@0]] &&
                    [phase[@"rowGroups"] isEqual:@[@0,@0,@0,@0,@1,@0]] &&
                    [phase[@"squareGroups"] isEqual:@[@1,@0,@0,@0,@0,@0]],
                    "only the cross changes when its top cell rotates");
            }
        }
        if (recorded) {
            // G46's frozen board can only repeat the same swap. Supply three
            // missing optional shapes to observe the stop without a time race.
            auto &team=engine->live.assistRecovery;
            team.attackAwakeningsKnown=true;
            team.attackRoster=AttackRosterFixture();
            team.attackRoster.colors=8;
            team.attackRoster.members[1]={};
            auto &light=team.attackRoster.members[0];
            light.attribute[0]=0; light.attribute[3]=1000;
            light.four=light.tee=light.cross=4;
            engine->live.enemyCombo.bonus.valid=true;
            auto automatic=AssistSession(engine,settings);
            Check(UntilPhase(automatic,engine,@"arming"),"the frozen release has a legal solo attack plan");
            NSDictionary *attempt=automatic.snapshot[@"searchTrace"];
            CheckSearchAttemptTrace(attempt);
            NSArray *directions=attempt[@"stageTiming"][@"attackDirections"];
            Check(directions.count==2 && ![directions[0][@"pastOneStallStop"] boolValue] &&
                [directions[1][@"pastOneStallStop"] boolValue] && [attempt[@"stageTiming"][@"attackAlternativesStoppedEarly"] boolValue],
                "the second unproductive direction stays observable before the two-stall stop");
            [automatic stopByUser];
        }
    }
}

static void ColorPhaseDiagnosticSessionTests() {
    SpinnerCascadeStatsSessionTests();
    SpinnerShapeSessionTests();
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
