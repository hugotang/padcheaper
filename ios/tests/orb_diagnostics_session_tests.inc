static void SetAssistBoard(FakeOrbEngine *engine, unsigned turns);
static PHOrbSession *AssistSession(FakeOrbEngine *engine, NSDictionary *settings);
static void DiagnosticAssemblySessionTests() {
    {
        FakeOrbEngine *engine = [FakeOrbEngine new];
        PHOrbSession *session = [[PHOrbSession alloc] initWithEngine:engine];
        Check([session.snapshot[@"solverThreads"] isEqual:@0] && [session.snapshot[@"canSetSolverThreads"] boolValue] &&
            ![session configureSolverThreads:@3] && ![session configureSolverThreads:@1.5] &&
            [session configureSolverThreads:@6] && [session configureQuality:@"fast"],
            "worker overrides start automatic and accept only displayed limits independently of saved quality");
        Tick(session, engine, Frame()); [session queueRead];
        Check(UntilSolveStarts(session, engine) && ![session.snapshot[@"canSetSolverThreads"] boolValue] &&
            ![session configureSolverThreads:@1], "a running solve keeps its captured worker limit");
        // Hold main-queue completion until the frame callback gap has been observed.
        Tick(session, engine, Frame(), 0.02, 0, false);
        Tick(session, engine, Frame(), 0.06, 0, false);
        for (unsigned i = 0; i < 2000 && [session.snapshot[@"phase"] isEqual:@"solving"]; ++i) Tick(session, engine, Frame());
        NSDictionary *snapshot = session.snapshot, *trace = snapshot[@"searchTrace"], *window = trace[@"solveWindow"];
        Check([snapshot[@"phase"] isEqual:@"preview"] && [snapshot[@"solverThreads"] isEqual:@6] &&
            [trace[@"beamExpansion"][@"workerLimit"] isEqual:@6] && [window[@"requestedThreads"] isEqual:@6] &&
            [window[@"machine"] isEqual:@(PHOrbSolverMachine())] && [window[@"machine"] length] > 0 &&
            [window[@"frameSamples"] unsignedIntegerValue] >= 2 && [window[@"maxFrameGapMS"] isKindOfClass:NSNumber.class] &&
            [window[@"maxFrameGapMS"] doubleValue] > 59.9 &&
            [window[@"maxFrameGapMS"] doubleValue] < 60.1 && [window[@"thermalStart"] isKindOfClass:NSNumber.class] &&
            [window[@"thermalEnd"] isKindOfClass:NSNumber.class] && [NSJSONSerialization isValidJSONObject:snapshot],
            "preview records the requested limit, selected expansion and frame and thermal observations");
        const NSUInteger generation = [snapshot[@"generation"] unsignedIntegerValue];
        Check([session configureSolverThreads:@6] && [session.snapshot[@"canExecute"] boolValue] &&
            [session configureSolverThreads:@1], "only a changed limit invalidates the preview");
        [session queueExecute:generation];
        Check(![session.snapshot[@"path"] count] && ![session.snapshot[@"canExecute"] boolValue] && !engine->stages &&
            Preview(session, engine) && [session.snapshot[@"beamExpansion"][@"peakWorkers"] isEqual:@1],
            "the old execute token is revoked and the next preview uses only the caller");
        Execute(session);
        Check(![session configureSolverThreads:@0], "an armed gesture rejects worker changes");
        [session queueStop:@"worker override fixture finished"];
        PHOrbSession *fresh = [[PHOrbSession alloc] initWithEngine:[FakeOrbEngine new]];
        Check([fresh.snapshot[@"solverThreads"] isEqual:@0], "a new session starts with automatic workers");
    }
    const NSSet *commonKeys = [NSSet setWithArray:@[@"reason", @"phase", @"valid", @"automationValid",
        @"width", @"height", @"resizeProgress", @"resizeTarget", @"openingStep", @"duringAutomatic",
        @"sessionPhase", @"capturedSearchGeneration"]];
    {
        FakeOrbEngine *engine = [FakeOrbEngine new]; engine->failRead = YES;
        engine->readFailureReason = @"fixture read failed";
        PHOrbSession *session = [[PHOrbSession alloc] initWithEngine:engine];
        [session monitorReadiness]; Tick(session, engine, Frame());
        const NSUInteger reads = engine->reads;
        NSDictionary *snapshot = session.snapshot, *issue = snapshot[@"lastReadIssue"];
        NSMutableSet *expected = [commonKeys mutableCopy]; [expected addObject:@"multiplayer"];
        Check([[NSSet setWithArray:issue.allKeys] isEqual:expected] &&
            [issue[@"reason"] isEqual:@"fixture read failed"] && [issue[@"sessionPhase"] isEqual:@"idle"] &&
            ![issue[@"valid"] boolValue] && ![issue[@"automationValid"] boolValue] &&
            ![issue[@"duringAutomatic"] boolValue] && [issue[@"width"] isEqual:@0] &&
            [issue[@"capturedSearchGeneration"] isEqual:@0],
            "passive read failures preserve the existing keys, captured state and optional multiplayer detail");
        for (unsigned i = 0; i < 10; ++i) snapshot = session.snapshot;
        Check(engine->reads == reads && !engine->skillAttempts && !engine->stages &&
            [NSJSONSerialization isValidJSONObject:snapshot],
            "snapshot assembly adds no native reads or action intent and remains JSON serializable");
        Check(![snapshot[@"lastFishingSuccess"] count] && ![snapshot[@"lastAssistRecoverySuccess"] count],
            "a newly created session has no fabricated or restored successful mechanism records");
    }
    for (bool resizing : {false, true}) {
        FakeOrbEngine *engine = [FakeOrbEngine new];
        PHOrbSession *session = AutomaticSession(engine, @[]);
        if (resizing) {
            engine->live.boardTransition = true;
            engine->live.resizeProgress = 0.25f; engine->live.resizeTarget = 1;
        } else {
            engine->failRead = YES; engine->readFailureReason = @"Auto read failed";
        }
        // Capture before afterFrame can publish a later passive observation.
        now += 0.02; [session beforeFrame:Frame() time:now];
        const NSUInteger reads = engine->reads;
        NSDictionary *snapshot = session.snapshot, *issue = snapshot[@"lastReadIssue"];
        Check([[NSSet setWithArray:issue.allKeys] isEqual:commonKeys] &&
            [issue[@"duringAutomatic"] boolValue] && [issue[@"sessionPhase"] isEqual:@"autoWaiting"] &&
            [issue[@"valid"] boolValue] == resizing && [issue[@"automationValid"] boolValue] == resizing &&
            [issue[@"openingStep"] isEqual:@0] && [issue[@"capturedSearchGeneration"] isEqual:@0] &&
            [issue[@"reason"] isEqual:resizing ? @"等待原生改盤動畫完成" : @"Auto read failed"],
            "Auto failure and resize use their own captured phase and original no-multiplayer trace contract");
        Check(engine->reads == reads && !engine->skillAttempts && !engine->stages &&
            [NSJSONSerialization isValidJSONObject:snapshot], "diagnostic export cannot turn failed or resizing reads into actions");
        [session queueStop:@"diagnostic fixture finished"];
    }
    {
        FakeOrbEngine *engine = [FakeOrbEngine new]; SetAssistBoard(engine,2);
        // The bottom-right spinner stays clear of both the L and the drag.
        engine->live.board.spinnerMask = UINT64_C(1) << 29; engine->live.board.spinnerColors = 63;
        PHOrbSession *session = AssistSession(engine,nil);
        Check(UntilPhase(session,engine,@"turnWaiting"), "successful recovery retention fixture releases its L route");
        Check(![session.snapshot[@"lastAssistRecoverySuccess"] count] &&
            [session.snapshot[@"lastSpinnerSuccess"][@"releaseConfirmed"] boolValue] &&
            ![session.snapshot[@"lastSpinnerSuccess"][@"assistRecovery"][@"actualConfirmed"] boolValue],
            "an accepted gesture alone cannot be marked as confirmed assist recovery");
        NSDictionary *releasedPruning=session.snapshot[@"searchTrace"][@"beamSelection"];
        NSDictionary *releasedExpansion=session.snapshot[@"searchTrace"][@"beamExpansion"];
        NSDictionary *releasedWindow=session.snapshot[@"searchTrace"][@"solveWindow"];
        engine->live.assistRecovery.turns = 0;
        engine->live.board.spinnerMask = engine->live.board.spinnerColors = 0;
        Check(NextOrbTurn(session,engine), "retention fixture observes the next-turn recovered mechanism");
        NSDictionary *retained = session.snapshot[@"lastAssistRecoverySuccess"];
        NSDictionary *spinner = session.snapshot[@"lastSpinnerSuccess"];
        Check([spinner[@"assistRecovery"] isEqual:retained[@"assistRecovery"]] &&
            [spinner[@"capturedSearch"][@"generation"] isEqual:retained[@"generation"]] &&
            [session.snapshot[@"spinnerHistory"] count] == 1,
            "the same release receives its next-turn assist evidence without duplicating the spinner generation");
        Check(retained.count && [retained[@"releaseConfirmed"] boolValue] &&
            [retained[@"assistRecovery"][@"actualConfirmed"] boolValue] &&
            ![retained[@"assistRecovery"][@"lOnlyAmountConfirmed"] boolValue] &&
            [retained[@"startBoard"][@"types"] count] == 30 && [retained[@"path"] count] >= 2,
            "confirmed recovery retains its full original board and path without claiming L-only duration removal");
        Check([retained[@"search"][@"beamSelection"] isEqual:releasedPruning] &&
            [retained[@"search"][@"beamExpansion"] isEqual:releasedExpansion] &&
            [retained[@"search"][@"solveWindow"] isEqual:releasedWindow] &&
            [retained[@"fishCell"] isKindOfClass:NSNumber.class] && [retained[@"fishColor"] isKindOfClass:NSNumber.class],
            "retained execution diagnostics preserve selected pruning statistics and recorded fishing coordinates");
        for (unsigned run = 0; run < 4; ++run) {
            Check(UntilPhase(session,engine,@"turnWaiting"), "later ordinary board releases in retention fixture");
            if (run < 3) Check(NextOrbTurn(session,engine), "later ordinary board advances without replacing recovery evidence");
        }
        Check([session.snapshot[@"executionHistory"] count] == 3 &&
            ![session.snapshot[@"executionHistory"] containsObject:retained] &&
            [session.snapshot[@"lastSpinnerSuccess"] isEqual:spinner] &&
            [session.snapshot[@"lastAssistRecoverySuccess"] isEqual:retained],
            "successful recovery witness survives eviction from the last-three execution history");
        [session queueStop:@"retention fixture stop"];
        Check([session configureQuality:@"fast"] && [session.snapshot[@"lastAssistRecoverySuccess"] isEqual:retained],
            "Stop and settings changes do not erase bounded in-session recovery evidence");
        engine->live.phase = 29; Tick(session,engine,Frame());
        Check([session.snapshot[@"lastAssistRecoverySuccess"] isEqual:retained] &&
            ![session.snapshot[@"lastFishingSuccess"] count] && [NSJSONSerialization isValidJSONObject:session.snapshot],
            "dungeon results retain recovery evidence separately from unexercised fishing success");
    }
}
