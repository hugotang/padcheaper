static void AssistRecoveryTurnSessionTests() {
    NSArray *saved = @[@{@"kind":@"four",@"colors":@8,@"count":@1,@"length":@0},
        @{@"kind":@"four",@"colors":@32,@"count":@1,@"length":@0}];
    auto prepare = [&](FakeOrbEngine *engine) {
        SetAssistBoard(engine,3);
        auto &e = engine->live.assistRecovery;
        e.turnEndTickKnown = e.heartFourKnown = e.leaderGoalsKnown = e.attackAwakeningsKnown = true;
        e.heartFourProviders = 1; e.leaderSignature = 99;
        e.leaderGoals.count = 1; e.leaderGoals.items[0] = {PHOrbGoalMatch,8,1,3};
    };
    for (unsigned injured = 0; injured < 2; ++injured) {
        FakeOrbEngine *engine = [FakeOrbEngine new]; prepare(engine);
        if (injured) engine->live.automation.hp /= 2;
        PHOrbSession *session = AssistSession(engine,AssistSettings(YES,saved));
        Check(UntilPhase(session,engine,@"turnWaiting") && engine->releases == 1,
            "shared recovery turn can execute a minimal leader match and L on a bounded fixture");
        NSDictionary *p = session.snapshot[@"goalPlan"];
        NSArray *attempts = session.snapshot[@"searchTrace"][@"candidateAttempts"];
        BOOL comboScopeStayedUnconstrained = attempts.count > 0;
        for (NSDictionary *attempt in attempts) {
            if ([attempt[@"comboFirstWaveRequired"] boolValue]) comboScopeStayedUnconstrained = NO;
        }
        Check([p[@"assistRecoveryLeaderReduced"] boolValue] && [p[@"assistRecoveryNaturalTick"] isEqual:@1] &&
            ![p[@"enemyComboFirstWave"] boolValue] && [p[@"enemyComboBonusFirstWave"] boolValue] &&
            comboScopeStayedUnconstrained &&
            [p[@"assistRecoveryHeart"] isEqual:(injured ? @"four" : @"full-hp")],
            "assist recovery keeps ordinary Combo unconstrained and first-removal leader bonuses active");
        if (!injured) {
            engine->live.assistRecovery.turns = 0;
            NextOrbTurn(session,engine);
            Check(![session.snapshot[@"goalPlan"][@"assistRecoveryLeaderReduced"] boolValue] &&
                [session.snapshot[@"goalPlan"][@"baseGoals"] isEqual:saved],
                "observed clear restores the saved output recipe on the very next planning pass");
        }
        [session queueStop:@"recovery turn fixture complete"]; Tick(session,engine,Frame());
    }
    // With only cells 15,16,17 open, the left swap forms a dark L and the
    // right swap forms a water four. Both preserve the light L and heart four.
    for (unsigned reachable = 0; reachable < 2; ++reachable) {
        FakeOrbEngine *engine = [FakeOrbEngine new]; SetAssistBoard(engine);
        auto &state = engine->live;
        const uint8_t cells[] = {3,2,0,4,4,4, 3,0,2,4,1,2, 3,3,3,2,4,1, 2,0,2,0,1,0, 5,5,5,5,1,2};
        auto &board = state.board;
        std::copy_n(cells,30,board.types);
        if (!reachable) std::swap(board.types[1],board.types[17]); // Four water remain, with no reachable line.
        board.fixedStart = 17;
        board.tapeMask = ((UINT64_C(1) << 30) - 1) & ~(UINT64_C(7) << 15);
        for (unsigned i = 0; i < 30; ++i) board.flags[i] = (board.tapeMask & (UINT64_C(1) << i)) ? PHOrbFlagTape : 0;
        state.automation.hp = state.automation.maximumHP / 2;
        auto &e = state.assistRecovery;
        e.perColor[4] = 2; e.providers[4] = 1;
        e.attackAwakeningsKnown = e.heartFourKnown = true;
        e.attackFour[1] = 3; e.heartFourProviders = 1;
        NSArray *recipe = @[@{@"kind":@"match",@"colors":@8,@"count":@1,@"length":@3}];
        PHOrbSession *session = AssistSession(engine,AssistSettings(YES,recipe));
        Check(UntilPhase(session,engine,@"turnWaiting") && engine->releases == 1,
            "an unreachable optional four retains an executable assist recovery");
        NSDictionary *snapshot = session.snapshot, *search = snapshot[@"searchTrace"];
        NSArray *attempts = search[@"candidateAttempts"];
        NSDictionary *released = [snapshot[@"executionHistory"] lastObject][@"releaseEvaluation"];
        Check(attempts.count == 2 && [attempts[0][@"status"] isEqual:@"solved"] && [attempts[1][@"status"] isEqual:@"solved"] &&
            [released[@"goalsMet"] boolValue] && [released[@"hazardsSafe"] boolValue] && [released[@"heartFours"] unsignedIntValue] &&
            [released[@"effectiveAttackFourColors"] isEqual:@(reachable ? 2 : 0)],
            "both legal L allocations are compared and only a reachable separate water four earns attack credit");
        if (reachable) Check([search[@"selectedAttemptIndex"] isEqual:@1] &&
            [snapshot[@"goalPlan"][@"assistRecoveryChoice"][@"counts"][3] isEqual:@1],
            "the light L and water four supersede the already solved dark L allocation");
        [session queueStop:@"end assist allocation comparison"];
    }
    for (unsigned fault = 0; fault < 5; ++fault) {
        FakeOrbEngine *engine = [FakeOrbEngine new]; prepare(engine);
        PHOrbSession *session = AssistSession(engine,AssistSettings(YES,saved));
        Check(UntilPhase(session,engine,@"arming"),"shared recovery fixture reaches input boundary");
        if (fault == 0) --engine->live.automation.hp;
        if (fault == 1) ++engine->live.automation.maximumHP;
        if (fault == 2) engine->live.assistRecovery.heartFourProviders = 0;
        if (fault == 3) ++engine->live.assistRecovery.leaderSignature;
        if (fault == 4) engine->live.assistRecovery.fresh = true;
        Check(UntilPhase(session,engine,@"stopped") && !engine->stages,
            "HP, cap, healing provider, leader source or native tick changes revoke pre-input plans");
    }
    FakeOrbEngine *engine = [FakeOrbEngine new]; prepare(engine); engine->dropHPOnStart = YES;
    PHOrbSession *session = AssistSession(engine,AssistSettings(YES,saved));
    Check(UntilPhase(session,engine,@"stopped") && engine->releases == 1 && !engine->live.dragged,
        "an HP change while holding cancels the recovery route and retains owned cleanup release");
}
