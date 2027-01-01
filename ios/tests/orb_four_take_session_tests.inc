// Synthetic six-cell graph isolates four-take admission/execution from the
// recorded board's search difficulty. Witness: 0,7,1,7,2,7,8,3,2,7,8.
// It creates the heart row 0..3; source 7 stays independent at capture.
// All paths come from the public planner. No private route is injected.
static FakeOrbEngine *FourTakeSessionEngine(unsigned phase) {
    FakeOrbEngine *engine = [FakeOrbEngine new];
    auto &state = engine->live; auto &board = state.board;
    const uint64_t reachable = 15 | (UINT64_C(1) << 7) | (UINT64_C(1) << 8);
    board.tapeMask = ((UINT64_C(1) << 30) - 1) & ~reachable;
    board.fixedStart = 1; board.minErase = 3; board.spinnerMask = UINT64_C(1) << 7; board.spinnerColors = 63;
    for (unsigned i = 0; i < 30; ++i) {
        board.types[i] = 2; board.flags[i] = board.tapeMask & (UINT64_C(1) << i) ? PHOrbFlagTape : 0;
    }
    board.types[7] = uint8_t(phase);
    state.remainingFrames = 750; state.fps = 30;
    state.spinnerPeriodFrames = 30; state.spinnerCountdown = 5; state.spinnerTurns = 1;
    state.orbMotionKnown = state.spinnerCountdownKnown = true;
    engine->nativeSpinnerTiming = YES; engine->nativeSettleFrames = 6;
    return engine;
}
static PHOrbSession *FishingRowSession(FakeOrbEngine *engine, bool threeLight = false) {
    PHOrbSession *session = [[PHOrbSession alloc] initWithEngine:engine];
    NSDictionary *goal = threeLight ? @{@"kind":@"match",@"colors":@8,@"count":@1,@"length":@3} :
        @{@"kind":@"four",@"colors":@32,@"count":@1};
    Check([session configureSettings:@{@"quality":@"thorough",@"mode":@"manual",@"diagonal":@YES,@"rules":@[],
        @"goals":@[goal]}],"the row fixture uses the public light-three or heart-four settings");
    return session;
}
#include "orb_four_heart_fixture.h"
static void RecordedFourTakePreviewTests() {
    for (unsigned run = 0; run < 3; ++run) {
        FakeOrbEngine *engine = [FakeOrbEngine new]; auto &state = engine->live;
        SetRecordedFourHeartLayout(state.board);
        state.remainingFrames = 750; state.fps = 30; state.spinnerTurns = 1;
        state.spinnerPeriodFrames = state.spinnerCountdown = 30;
        state.orbMotionKnown = state.spinnerCountdownKnown = true;
        PHOrbSession *session = [[PHOrbSession alloc] initWithEngine:engine];
        Check([session configureSettings:@{@"quality":@"thorough",@"mode":@"manual",@"diagonal":@YES,@"rules":@[],
            @"goals":@[@{@"kind":@"t",@"colors":@8,@"count":@1},@{@"kind":@"four",@"colors":@32,@"count":@1}]}],
            "recorded B5 preview uses the original two shape requirements");
        const bool ready = Preview(session,engine);
        NSDictionary *snapshot = session.snapshot, *trace = snapshot[@"searchTrace"], *coverage = trace[@"multiFishingCoverage"];
        NSDictionary *attempt = [trace[@"multiFishingAttempts"] lastObject];
        Check(ready && [snapshot[@"canExecute"] boolValue] && [trace[@"multiFishingSelected"] boolValue] &&
            [coverage[@"finalPassBudgetMS"] isEqual:@800] && ![coverage[@"soloRetry"] boolValue] &&
            [trace[@"fishingExchanges"] count] == 4 && [snapshot[@"path"] count] >= 9 &&
            [snapshot[@"path"] count] <= [trace[@"stepLimit"] unsignedIntegerValue] + 1 &&
            [attempt[@"timeReservationKnown"] boolValue] && [attempt[@"requiredFrames"] unsignedIntValue] < 750 &&
            !engine->stages && !engine->releases,
            "B5 must reach an executable preview with one shared 800ms budget for both sources, without starting a gesture");
        [session queueStop:@"end recorded four-take preview"]; Tick(session,engine,Frame());
    }
}
// With cell 3 taped, 0,7,1,7,2,7,8 can make either a heart four with one
// existing heart or a light three from scratch. Every donor is wood.
static void ThreeTakeSessionTests() {
    enum Scenario { Hearts, Light, MissedHeartWindow, LateDonor };
    for (auto scenario : {Hearts,Light,MissedHeartWindow,LateDonor}) {
        const bool light = scenario == Light;
        auto engine = FourTakeSessionEngine(2);
        auto &live = engine->live;
        live.board.tapeMask |= UINT64_C(1) << 3;
        live.board.flags[3] |= PHOrbFlagTape;
        if (!light) live.board.types[3] = 5;
        live.remainingFrames = 420; live.firstSwapPending = true; live.firstSwapModifierTenths = 10;
        engine->nativeFirstSwapFrames = 390;
        auto session = FishingRowSession(engine,light);
        const bool ready = Preview(session,engine) && [session.snapshot[@"canExecute"] boolValue];
        NSDictionary *trace = session.snapshot[@"searchTrace"], *attempt = [trace[@"multiFishingAttempts"] lastObject];
        NSArray<NSDictionary *> *changes = trace[@"fishingExchanges"];
        const unsigned minimum = light ? 267 : 387;
        NSArray *waits = light ? @[@157,@31,@31] : @[@157,@91,@91];
        Check(ready && !engine->stages && changes.count == 3 && [trace[@"path"] count] == 7 &&
            [attempt[@"availableFrames"] isEqual:@390] && [attempt[@"minimumRequiredFrames"] isEqual:@(minimum)] &&
            [attempt[@"requiredFrames"] isEqual:@(minimum)] && [attempt[@"minimumTimeFits"] boolValue] &&
            (light || [attempt[@"maximumStepsAtMinimum"] isEqual:@7]),
            "three paid takes fit the first-swap-adjusted clock with the original movement and release margins");
        if (!ready || changes.count != 3) { [session queueStop:@"three-take preview failed"]; continue; }

        live.board.types[7] = 2; live.spinnerCountdown = 30;
        Execute(session);
        bool changed = false;
        for (unsigned frame = 0; frame < 600 && [session.snapshot[@"busy"] boolValue]; ++frame) {
            if (scenario == MissedHeartWindow && !changed && live.moves == 2 && !live.orbMotion[7]) {
                // A settled heart with only five frames left needs another
                // cycle. The previously reserved wood-to-heart wait would fit.
                live.board.types[7] = 5; live.spinnerCountdown = 5; live.remainingFrames = 240;
                changed = true;
            }
            if (scenario == LateDonor && !changed && live.moves == 2 && live.orbMotion[7] == 3) {
                // The native clock advances past the settling allowance. A
                // full wait now costs exactly the remaining gesture budget.
                live.remainingFrames = 286;
                changed = true;
            }
            Tick(session,engine,Frame(),1.0 / 30);
        }
        NSDictionary *snapshot = session.snapshot, *record = [snapshot[@"executionHistory"] lastObject];
        NSDictionary *timing = record[@"fishingTiming"];
        NSArray<NSDictionary *> *entries = record[@"fishEntries"];
        Check([timing[@"model"] isEqual:@"donor-safe-window"] && [timing[@"waitFramesByTake"] isEqual:waits] &&
            [timing[@"requiredFrames"] isEqual:@(minimum)] && [record[@"firstSwapClock"][@"moveBudgetFrames"] isEqual:@389] &&
            [record[@"releaseConfirmed"] boolValue] && engine->releases == 1 && !live.dragged && !engine->allowedSpinnerCell,
            "the three-take clock and single owned release survive both completion and cancellation");
#ifdef PH_ORB_RUST_SHADOW
        NSDictionary *rust = trace[@"rustFishingTiming"];
        Check([rust[@"status"] isEqual:@"match"] && [rust[@"summarySource"] isEqual:@"rust"] &&
            [rust[@"waitFramesByTake"] isEqual:waits] && [rust[@"generation"] isEqual:record[@"generation"]] &&
            [record[@"search"][@"rustFishingTiming"] isEqual:rust] && [[snapshot[@"spinnerHistory"] lastObject][@"rustFishingTiming"] isEqual:rust],
            "the selected route retains its verified Rust waits through the matching execution and spinner summary");
#else
        Check(!trace[@"rustFishingTiming"] && !record[@"search"][@"rustFishingTiming"] &&
            ![snapshot[@"spinnerHistory"] lastObject][@"rustFishingTiming"],"a C++ Session reports only its own fishing timing");
#endif
        for (NSDictionary *entry in entries)
            Check([entry[@"confirmed"] boolValue] && [entry[@"exitConfirmed"] boolValue] &&
                [entry[@"color"] isEqual:@(light ? 3 : 5)] && [entry[@"sourceMotion"] isEqual:@0] &&
                [entry[@"countdown"] unsignedIntValue] >= 6 && [entry[@"exitCountdown"] unsignedIntValue] > 0 &&
                [entry[@"exitAvailableFrames"] unsignedIntValue] > 0 &&
                [entry[@"exitAvailableFrames"] unsignedIntValue] < [entry[@"availableFrames"] unsignedIntValue] &&
                [entry[@"exitBoard"][@"types"] count] == 30 && [entry[@"exitBoard"][@"types"][7] isEqual:@2],
                "each stable take confirms the wood donor and records the native clock on exit");
        if (scenario == MissedHeartWindow || scenario == LateDonor) {
            NSDictionary *failure = record[@"fishingTimeFailure"];
            const bool observed = scenario == MissedHeartWindow;
            Check(changed && live.moves == 2 && entries.count == 1 && [snapshot[@"phase"] isEqual:@"stopped"] &&
                [record[@"status"] isEqual:@"cancelled-released"] && [failure[@"pendingTakes"] isEqual:@2] &&
                [failure[@"observedWait"] isEqual:@(observed)] && [failure[@"availableFrames"] isEqual:@(observed ? 240 : 286)] &&
                [failure[@"nextWaitFrames"] isEqual:@(observed ? 156 : 157)] &&
                [failure[@"requiredFrames"] isEqual:@(observed ? 279 : 286)] && ![record[@"releaseEvaluation"] count] &&
                ![snapshot[@"lastFishingSuccess"] count],"a missed or delayed window stops before the second take and releases the held token");
        } else Check([snapshot[@"phase"] isEqual:@"complete"] && live.moves == 6 && entries.count == 3 &&
            [record[@"releaseEvaluation"][@"goalsMet"] boolValue] && !record[@"fishingTimeFailure"],
            "three light or heart takes finish all six swaps with the requested row at release");
    }
}
static void FourTakeSessionTests() {
    RecordedFourTakePreviewTests();
    ThreeTakeSessionTests();
    for (unsigned scenario = 0; scenario < 9; ++scenario) {
        FakeOrbEngine *engine = FourTakeSessionEngine(scenario % 6);
        PHOrbSession *session = FishingRowSession(engine);
        const bool ready = Preview(session,engine) && [session.snapshot[@"canExecute"] boolValue];
        Check(ready,"four-take 25-second graph reaches an executable preview");
        if (!ready) { [session queueStop:@"four-take preview failed"]; Tick(session,engine,Frame()); continue; }
        NSDictionary *trace = session.snapshot[@"searchTrace"];
        Check([trace[@"fishingExchanges"] count] == 4,"the graph requires four stable hearts from the spinner");
        for (NSDictionary *attempt in trace[@"multiFishingAttempts"])
            Check([attempt[@"waitPerTakeFrames"] isEqual:@157] && [attempt[@"minimumRequiredFrames"] isEqual:@488] &&
                [attempt[@"maximumStepsAtMinimum"] isEqual:attempt[@"stepLimit"]] &&
                [attempt[@"availableFrames"] isEqual:@750] && [attempt[@"minimumTimeFits"] boolValue],
                "diagnostics retain the minimum time arithmetic even before a successful route exists");
        const uintptr_t held = engine->live.board.tokens[0];
        // Let the original preview phase expire before executing. Admission
        // must use a phase-independent wait bound, not a saved countdown.
        engine->live.board.types[7] = uint8_t(scenario % 6); engine->live.spinnerCountdown = 5;
        Execute(session);
        bool changed = false;
        for (unsigned frame = 0; frame < 1200 && [session.snapshot[@"busy"] boolValue]; ++frame) {
            const auto before = engine->live;
            if (scenario >= 6 && before.dragged && !changed &&
                [session.snapshot[@"message"] containsString:@"等待轉轉"]) {
                if (scenario == 6) engine->live.remainingFrames = 12;
                if (scenario == 7) ++engine->live.spinnerPeriodFrames;
                if (scenario == 8) [session queueStop:@"stop during four-take wait"];
                changed = true;
            }
            Tick(session,engine,Frame(),1.0 / 30);
            if (engine->live.dragged) Check(engine->live.dragged == held,"four takes preserve the owned input token");
            if (engine->live.moves > before.moves && engine->live.board.tokens[7] == held)
                Check(before.orbMotion[7] == 0 && before.board.types[7] == 5 && before.spinnerCountdown >= 6,
                    "each native entry uses a settled heart with the full safe input window");
        }
        Check(engine->releases == 1 && !engine->live.dragged && !engine->allowedSpinnerCell,
            "success and revoked four-take gestures release ownership exactly once");
        if (scenario < 6) {
            NSDictionary *record = session.snapshot[@"lastFishingSuccess"];
            Check([record[@"releaseConfirmed"] boolValue] && [record[@"releaseEvaluation"][@"goalsMet"] boolValue] &&
                [record[@"fishEntries"] count] == 4 && engine->live.remainingFrames > 0,
                "four takes finish the unchanged heart-four goal inside the native 25-second clock");
            Check([record[@"fishingTiming"][@"waitPerTakeFrames"] isEqual:@157] &&
                [record[@"fishingTiming"][@"waitFramesByTake"] isEqual:@[@157,@91,@91,@91]] &&
                [record[@"fishingTiming"][@"takeWaitFrames"] isEqual:@430],
                "execution retains the wait model used for its four-take admission");
            for (NSDictionary *entry in record[@"fishEntries"])
                Check([entry[@"confirmed"] boolValue] && [entry[@"exitConfirmed"] boolValue],
                    "each of the four receipts includes native entry and donor acknowledgement");
        } else Check(changed && ![session.snapshot[@"lastFishingSuccess"] count],
            "clock loss, changed period and Stop never report a successful four-take gesture");
    }
}
