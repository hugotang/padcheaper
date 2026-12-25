static void FailureMessageSessionTests() {
    NSArray *reasons = @[@"不可消：火", @"最少消珠規則衝突", @"至少一種色序未通過", @"與消珠規則不相容", @"整橫排與獨立整直行必定交叉"];
    for (unsigned scenario = 0; scenario < reasons.count; ++scenario) {
        FakeOrbEngine *engine = [FakeOrbEngine new];
        auto &board = engine->live.board;
        for (unsigned i = 0; i < 30; ++i) board.types[i] = i < (scenario >= 2 ? 5u : 3u) ? 0 : 1;
        if (scenario == 0) board.unmatchableColors = 1;
        if (scenario == 1) board.minMatch = 4;
        if (scenario == 2 || scenario == 3) { board.spinnerMask = 1; board.spinnerColors = 3; }
        if (scenario == 3) {
            board.minErase = engine->live.minErase = 4; board.spinnerMask = UINT64_C(1) << 29;
            engine->live.spinnerTurns = 1; engine->live.spinnerPeriodFrames = engine->live.spinnerCountdown = 10;
            engine->live.orbMotionKnown = engine->live.spinnerCountdownKnown = true;
        }
        PHOrbSession *session = [[PHOrbSession alloc] initWithEngine:engine];
        NSDictionary *goal = scenario >= 2 ? @{@"kind":@"t",@"colors":@1,@"count":@1} :
            @{@"kind":scenario == 1 ? @"exact" : @"match",@"colors":@1,@"count":@1,@"length":@3};
        NSArray *goals = scenario == 4 ? @[@{@"kind":@"row",@"colors":@2,@"count":@1},
            @{@"kind":@"pure_column",@"colors":@1,@"count":@1}] : @[goal];
        Check([session configureSettings:@{@"mode":@"manual",@"quality":@"fast",@"goals":goals,@"rules":@[]}],
            "failure diagnostic settings accepted");
        Tick(session,engine,Frame()); [session queueRead];
        // UntilPhase is an Auto helper: it returns immediately when automatic
        // is false. Manual read/solve must instead wait for its own terminal phase.
        for (unsigned i = 0; i < 2000 && ![session.snapshot[@"phase"] isEqual:@"stopped"] &&
            ![session.snapshot[@"phase"] isEqual:@"fault"] && ![session.snapshot[@"phase"] isEqual:@"blocked"]; ++i)
            Tick(session,engine,Frame());
        const bool ok = [session.snapshot[@"phase"] isEqual:@"stopped"] && !engine->stages && ![session.snapshot[@"canExecute"] boolValue] &&
            [session.snapshot[@"message"] containsString:reasons[scenario]] &&
            [session.snapshot[@"message"] isEqual:session.snapshot[@"searchTrace"][@"reason"]];
        if (!ok) std::fprintf(stderr,"Diagnostic scenario %u: phase=%s message=%s reason=%s\n",scenario,
            [session.snapshot[@"phase"] UTF8String], [session.snapshot[@"message"] UTF8String],
            [session.snapshot[@"searchTrace"][@"reason"] UTF8String] ?: "(none)");
        Check(ok,
            "unmatchable, minimum-match and spinner-phase failures retain their specific reason without starting a gesture");
        if (scenario == 3) Check([session.snapshot[@"searchTrace"][@"status"] isEqual:@"incompatible-goals"] &&
            [session.snapshot[@"searchTrace"][@"multiFishingEligibilityReason"] isEqual:@"eligible"] &&
            [session.snapshot[@"searchTrace"][@"multiFishingCoverage"][@"reason"] isEqual:@"incompatible-match-rule"] &&
            [session.snapshot[@"searchTrace"][@"multiFishingAttempts"] count] == 0,
            "a structural T conflict never spends a fallback slice trying another spinner color");
        [session queueStop:@"end manual diagnostic fixture"];
    }
    FakeOrbEngine *engine = [FakeOrbEngine new]; SetEffectBoard(engine,false);
    auto &board = engine->live.board;
    // One spinner overlaps tape, while the route crosses the other. A blocked
    // taped spinner does not mean that locked spinners remain impassable.
    board.spinnerMask = (UINT64_C(1) << 29) | 1; board.spinnerColors = 63;
    for (unsigned i = 0; i < 30; ++i) board.flags[i] |= PHOrbFlagLocked;
    PHOrbSession *session = [[PHOrbSession alloc] initWithEngine:engine];
    Check(Preview(session,engine) && [session.snapshot[@"path"] isEqual:@[@28,@29]] &&
        [session.snapshot[@"message"] containsString:@"可穿過轉轉格"] && ![session.snapshot[@"message"] containsString:@"避開轉轉"],
        "a fully locked route that actually crosses a spinner is described accurately");
    [session queueStop:@"end diagnostic tests"];
}
