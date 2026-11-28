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
static PHOrbSession *FourTakeSession(FakeOrbEngine *engine) {
    PHOrbSession *session = [[PHOrbSession alloc] initWithEngine:engine];
    Check([session configureSettings:@{@"quality":@"thorough",@"mode":@"manual",@"diagonal":@YES,@"rules":@[],
        @"goals":@[@{@"kind":@"four",@"colors":@32,@"count":@1}]}],"four-take fixture uses the public heart-four settings");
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
        Check(ready && [snapshot[@"canExecute"] boolValue] && [trace[@"multiFishingSelected"] boolValue] &&
            [coverage[@"finalPassBudgetMS"] isEqual:@800] && ![coverage[@"soloRetry"] boolValue] &&
            [trace[@"fishingExchanges"] count] == 4 && [snapshot[@"path"] count] >= 2 && [snapshot[@"path"] count] <= 40 &&
            !engine->stages && !engine->releases,
            "B5 must reach an executable preview with one shared 800ms budget for both sources, without starting a gesture");
        [session queueStop:@"end recorded four-take preview"]; Tick(session,engine,Frame());
    }
}
static void FourTakeSessionTests() {
    RecordedFourTakePreviewTests();
    for (unsigned scenario = 0; scenario < 9; ++scenario) {
        FakeOrbEngine *engine = FourTakeSessionEngine(scenario % 6);
        PHOrbSession *session = FourTakeSession(engine);
        const bool ready = Preview(session,engine) && [session.snapshot[@"canExecute"] boolValue];
        Check(ready,"four-take 25-second graph reaches an executable preview");
        if (!ready) { [session queueStop:@"four-take preview failed"]; Tick(session,engine,Frame()); continue; }
        NSDictionary *trace = session.snapshot[@"searchTrace"];
        Check([trace[@"fishingExchanges"] count] == 4,"the graph requires four stable hearts from the spinner");
        for (NSDictionary *attempt in trace[@"multiFishingAttempts"])
            Check([attempt[@"waitPerTakeFrames"] isEqual:@157] && [attempt[@"minimumRequiredFrames"] isEqual:@686] &&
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
                [record[@"fishingTiming"][@"takeWaitFrames"] isEqual:@628],
                "execution retains the wait model used for its four-take admission");
            for (NSDictionary *entry in record[@"fishEntries"])
                Check([entry[@"confirmed"] boolValue] && [entry[@"exitConfirmed"] boolValue],
                    "each of the four receipts includes native entry and donor acknowledgement");
        } else Check(changed && ![session.snapshot[@"lastFishingSuccess"] count],
            "clock loss, changed period and Stop never report a successful four-take gesture");
    }
}
