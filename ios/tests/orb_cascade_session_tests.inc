static void SetCascadeSessionBoard(FakeOrbEngine *engine) {
    auto &board = engine->live.board;
    std::fill_n(board.types,42,0);
    for (unsigned i : {2u,3u,10u,11u,16u,25u,30u,38u,39u}) board.types[i] = 5;
    board.fixedStart = 1; board.tapeMask = ((UINT64_C(1)<<42)-1) & ~UINT64_C(3);
    for (unsigned i = 2; i < 42; ++i) board.flags[i] = PHOrbFlagTape;
    engine->live.noSkyfall = {0,1,true};
}
static NSDictionary *CascadeSessionSettings(bool enabled) {
    return @{@"quality":@"fast", @"mode":@"manual", @"rules":@[], @"allowCascadeShapes":@(enabled),
        @"goals":@[@{@"kind":@"square",@"colors":@32,@"count":@1,@"length":@0}]};
}
static void CascadeSessionTests() {
    for (unsigned revoke = 0; revoke < 4; ++revoke) {
        FakeOrbEngine *engine = [[FakeOrbEngine alloc] initWithWidth:7 height:6]; SetCascadeSessionBoard(engine);
        PHOrbSession *session = [[PHOrbSession alloc] initWithEngine:engine];
        Check([session configureSettings:CascadeSessionSettings(true)] && [session configureQuality:@"fast"] && Preview(session,engine) &&
            [session.snapshot[@"allowCascadeShapes"] boolValue] && [session.snapshot[@"cascadeShapesEffective"] boolValue] &&
            [session.snapshot[@"searchTrace"][@"evaluation"][@"cascadeGoalHits"][0] isEqual:@1],
            "cascade preference survives quality changes and publishes actual later-wave shape evidence");
        if (revoke == 1) engine->live.noSkyfall.stageFlag = 0;
        if (revoke == 3) engine->revokeCascadeAtRelease = YES;
        Execute(session);
        if (revoke == 2) { UntilDragging(session,engine); engine->live.noSkyfall.stageFlag = 0; }
        for (unsigned i = 0; i < 150 && [session.snapshot[@"busy"] boolValue]; ++i) Tick(session,engine,Frame());
        if (!revoke) Check([session.snapshot[@"phase"] isEqual:@"complete"] && engine->releases == 1,
            "stable no-skyfall cascade route completes once");
        else if (revoke == 1) Check(!engine->stages,"revoked no-skyfall source prevents initial touch");
        else Check(engine->releases == 1 && ![session.snapshot[@"completed"] unsignedIntegerValue],
            "mid-drag or final boundary revocation releases without a successful completion receipt");
    }
    for (unsigned mode = 0; mode < 3; ++mode) {
        FakeOrbEngine *engine = [[FakeOrbEngine alloc] initWithWidth:7 height:6]; SetCascadeSessionBoard(engine);
        engine->live.noSkyfall = mode==2 ? PHOrbNoSkyfallState{0,0,true} : PHOrbNoSkyfallState{};
        PHOrbSession *session = [[PHOrbSession alloc] initWithEngine:engine];
        [session configureSettings:CascadeSessionSettings(mode != 0)]; Preview(session,engine);
        Check([session.snapshot[@"canExecute"] boolValue]==bool(mode) &&
            [session.snapshot[@"cascadeShapesEffective"] boolValue]==bool(mode),
            "ordinary refill and unknown no-skyfall boards can predict existing-orb shapes only when opted in");
        if (mode) {
            NSDictionary *trace=session.snapshot[@"searchTrace"];
#ifdef PH_ORB_RUST_SHADOW
            NSDictionary *rust=trace[@"rustSimulation"];
            Check([rust[@"matchedPhases"] isEqual:@1] && [rust[@"usedPhases"] isEqual:@0] &&
                rust[@"summarySource"] == NSNull.null && [trace[@"colorPhases"][@"applicable"] isEqual:@NO],
                "a shape-only ordinary board is compared without claiming consumption of a color summary");
#endif
            Check([trace[@"cascadeShapes"][@"refillPossible"] boolValue] &&
                [trace[@"cascadeShapes"][@"scope"] isEqual:@"existing-orbs-prediction"] &&
                ![trace[@"cascadeShapes"][@"randomDropsPredicted"] boolValue] &&
                [trace[@"evaluation"][@"cascadeGoalHits"][0] isEqual:@1] &&
                [session.snapshot[@"message"] containsString:@"新天降"],
                "ordinary cascade prediction is labelled and never claims to predict new drops");
            Execute(session);
            Check(UntilPhase(session,engine,@"complete") && engine->releases==1,
                "ordinary cascade route does not require a nonexistent no-skyfall lease");
        }
    }
    FakeOrbEngine *engine = [[FakeOrbEngine alloc] initWithWidth:7 height:6]; SetCascadeSessionBoard(engine);
    PHOrbSession *session = [[PHOrbSession alloc] initWithEngine:engine];
    [session configureSettings:CascadeSessionSettings(true)]; Check(Preview(session,engine),"setting revocation fixture has a preview");
    Check([session configureSettings:CascadeSessionSettings(false)] && ![session.snapshot[@"canExecute"] boolValue],
        "disabling cascade preference clears an older preview");
}
