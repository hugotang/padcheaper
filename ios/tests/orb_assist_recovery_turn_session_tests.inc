static void AssistRecoveryTurnSessionTests() {
    NSArray *saved = @[@{@"kind":@"four",@"colors":@8,@"count":@1,@"length":@0},
        @{@"kind":@"four",@"colors":@32,@"count":@1,@"length":@0}];
    auto prepare = [&](FakeOrbEngine *engine) {
        SetAssistBoard(engine,3);
        auto &e = engine->live.assistRecovery;
        e.turnEndTickKnown = e.heartFourKnown = e.leaderGoalsKnown = true;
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
        Check([p[@"assistRecoveryLeaderReduced"] boolValue] && [p[@"assistRecoveryNaturalTick"] isEqual:@1] &&
            [p[@"enemyComboFirstWave"] boolValue] && [p[@"enemyComboBonusFirstWave"] boolValue] &&
            [p[@"assistRecoveryHeart"] isEqual:(injured ? @"four" : @"full-hp")],
            "full and injured turns record current HP policy and first-removal leader conditions");
        if (!injured) {
            engine->live.assistRecovery.turns = 0;
            NextOrbTurn(session,engine);
            Check(![session.snapshot[@"goalPlan"][@"assistRecoveryLeaderReduced"] boolValue] &&
                [session.snapshot[@"goalPlan"][@"baseGoals"] isEqual:saved],
                "observed clear restores the saved output recipe on the very next planning pass");
        }
        [session queueStop:@"recovery turn fixture complete"]; Tick(session,engine,Frame());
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
