#include "orb_magnard_assist_fixture.h"

static void AssistRecoveryTurnPlanningTests(void) {
    PHOrbSnapshot state = RecoverySizedBoard(6,5,0);
    SetMagnardAssistLayout(&state.board); SetMagnardAssistProof(&state.assistRecovery);
    state.assistRecovery.attackAwakeningsKnown = true; // Model a complete provider read for reduction.
    state.automation.hp = state.automation.maximumHP = 462134;
    NSArray *saved = @[Goal(@"column",2,1,0),Goal(@"four",1,1,0),Goal(@"four",32,1,0)];
    NSDictionary *base = RecoveryBase(saved);
    NSDictionary *reduced = PHOrbPlanForAssistRecoveryTurn(base,&state);
    NSArray *minimal = @[Goal(@"match",1,1,3),Goal(@"match",2,1,3),Goal(@"l",10,1,0)];
    Check([reduced[@"goals"] isEqual:minimal] && [reduced[@"assistRecoveryOriginalGoals"] isEqual:saved] &&
        [base[@"goals"] isEqual:saved] && [reduced[@"assistRecoveryHeart"] isEqual:@"full-hp"],
        "recorded full-HP board replaces output column/fours with fire+water+either recovery L without changing saved goals");
    NSDictionary *plan = PHOrbPlanWithAssistRecovery(reduced,YES,&state,YES);
    Check([plan[@"available"] boolValue] && [plan[@"assistRecoveryCandidates"] count] == 1 &&
        [plan[@"goals"] isEqual:minimal] && [plan[@"assistRecoveryTargetTurns"] isEqual:@4] &&
        [plan[@"assistRecoveryNaturalTick"] isEqual:@1] &&
        [plan[@"assistRecoveryCandidates"][0][@"predictedTurns"] isEqual:@4],
        "a five-turn capture uses one four-turn L plus a separately reported native tick");
    state.automation.hp /= 2;
    reduced = PHOrbPlanForAssistRecoveryTurn(base,&state);
    Check([reduced[@"goals"] containsObject:Goal(@"four",32,1,0)] && [reduced[@"assistRecoveryHeart"] isEqual:@"four"],
        "injured recovery turn requests heart four when a live provider remains effective");
    NSDictionary *low = @{@"hpAtMost":@70,@"shape":@"four",@"groups":@2};
    for (unsigned i = 0; i < 10; ++i) state.board.types[i] = 5;
    plan = PHOrbPlanWithRecovery(reduced,low,&state,YES);
    Check([plan[@"goals"] containsObject:Goal(@"four",32,2,0)],
        "stronger user low-HP healing is reapplied after temporary output reduction");
    state.assistRecovery.heartFourProviders = 0;
    reduced = PHOrbPlanForAssistRecoveryTurn(base,&state);
    Check([reduced[@"goals"] containsObject:Goal(@"match",32,1,3)] &&
        ![reduced[@"goals"] containsObject:Goal(@"four",32,1,0)],
        "known absence of effective heart-four awakening requests ordinary healing");
    for (unsigned fault = 0; fault < 9; ++fault) {
        PHOrbSnapshot bad = state;
        if (fault == 0) bad.assistRecovery.leaderSignature = 0;
        if (fault == 1) bad.assistRecovery.leaderGoalsKnown = false;
        if (fault == 2) bad.assistRecovery.heartFourKnown = false;
        if (fault == 3) bad.automation.hpKnown = false;
        if (fault == 4) bad.assistRecovery.turns = 0;
        if (fault == 5) bad.multiplayer.kind = PHOrbMultiplayerThreeSolo;
        if (fault == 6) bad.board.minErase = 4;
        if (fault == 7) bad.assistRecovery.dungeonFlags = 8;
        if (fault == 8) bad.assistRecovery.attackAwakeningsKnown = false;
        NSDictionary *retained = PHOrbPlanForAssistRecoveryTurn(base,&bad);
        if (fault == 2 || fault == 3 || fault == 8) {
            Check(![retained[@"assistRecoveryLeaderReduced"] boolValue] &&
                [retained[@"goals"] isEqual:[saved arrayByAddingObjectsFromArray:@[Goal(@"match",1,1,3),Goal(@"match",2,1,3)]]],
                "known fire and water clauses are added without relaxing saved goals on an incomplete HP or awakening read");
        } else Check([retained[@"goals"] isEqual:saved],
            "unknown leaders, a clear effect and incompatible modes keep the original goals");
    }
    NSArray *extra = [saved arrayByAddingObject:Goal(@"square",1,1,0)];
    reduced = PHOrbPlanForAssistRecoveryTurn(RecoveryBase(extra),&state);
    Check([reduced[@"goals"] containsObject:Goal(@"square",1,1,0)],
        "additional explicit attack shapes are not silently removed");
    // Generic proof: water/wood leaders and a completely different recovery
    // provider must not inherit the recorded fire/water or water/light masks.
    state.assistRecovery.leaderGoals.items[0].colors = 2;
    state.assistRecovery.leaderGoals.items[1].colors = 4;
    memset(state.assistRecovery.perColor,0,sizeof(state.assistRecovery.perColor));
    memset(state.assistRecovery.providers,0,sizeof(state.assistRecovery.providers));
    state.assistRecovery.perColor[4] = 4; state.assistRecovery.providers[4] = 16;
    state.assistRecovery.heartFourProviders = 8;
    reduced = PHOrbPlanForAssistRecoveryTurn(base,&state);
    Check([reduced[@"goals"] isEqual:@[Goal(@"match",2,1,3),Goal(@"match",4,1,3),Goal(@"four",32,1,0),Goal(@"l",16,1,0)]],
        "other templates derive leader colors, recovery color and healing from their own live evidence");
    // An actual leader shape is reinstated even when it resembles an output
    // shape that would otherwise be relaxed. Stronger saved demands also stay.
    state.assistRecovery.leaderGoals.count = 1;
    state.assistRecovery.leaderGoals.items[0] = (PHOrbGoal){PHOrbGoalT,8,1,0};
    reduced = PHOrbPlanForAssistRecoveryTurn(RecoveryBase(@[Goal(@"t",8,1,0),Goal(@"four",32,2,0)]),&state);
    Check([reduced[@"goals"] containsObject:Goal(@"t",8,1,0)] &&
        [reduced[@"goals"] containsObject:Goal(@"four",32,2,0)],"leader T and stronger heart goals survive temporary reduction");
    state.assistRecovery.leaderGoalsKnown = false;
    reduced = PHOrbPlanForAssistRecoveryTurn(RecoveryBase(@[Goal(@"t",8,1,0)]),&state);
    Check(![reduced[@"assistRecoveryLeaderReduced"] boolValue] &&
        [reduced[@"goals"] isEqual:@[Goal(@"t",8,1,0),Goal(@"four",32,1,0)]],
        "unknown leader clauses keep original attack goals and still add HP-aware heart four");
    state.assistRecovery.heartFourKnown = false;
    reduced = PHOrbPlanForAssistRecoveryTurn(RecoveryBase(@[Goal(@"t",8,1,0)]),&state);
    Check([reduced[@"goals"] containsObject:Goal(@"four",32,1,0)],
        "an unknown unrelated member does not erase a positively confirmed heart-four provider");
    state.assistRecovery.heartFourKnown = true;
    NSMutableDictionary *fixed = [base mutableCopy]; fixed[@"assistRecoveryKeepGoals"] = @YES;
    state.assistRecovery.leaderGoalsKnown = true;
    reduced = PHOrbPlanForAssistRecoveryTurn(fixed,&state);
    Check([reduced[@"goals"] isEqual:saved] && ![reduced[@"assistRecoveryLeaderReduced"] boolValue],
        "fixed-stage output and heart goals are retained verbatim");
    fixed[@"goals"] = @[Goal(@"colors",63,6,0)]; fixed[@"assistRecoveryHeartPolicy"] = @"match";
    reduced = PHOrbPlanForAssistRecoveryTurn(fixed,&state);
    Check([reduced[@"goals"] isEqual:@[Goal(@"colors",63,6,0),Goal(@"match",32,1,3)]],
        "fixed no-four stall requests ordinary hearts despite an effective four-heal provider");
    fixed[@"goals"] = @[Goal(@"l",16,1,0)]; fixed[@"assistRecoveryHeartPolicy"] = @"keep";
    reduced = PHOrbPlanForAssistRecoveryTurn(fixed,&state);
    Check([reduced[@"goals"] isEqual:fixed[@"goals"]],"exact-one-group fixed steps do not acquire incompatible healing goals");
    state.board.minMatch = 5;
    reduced = PHOrbPlanForAssistRecoveryTurn(RecoveryBase(@[Goal(@"l",16,1,0)]),&state);
    Check(![reduced[@"assistRecoveryLeaderReduced"] boolValue] &&
        [reduced[@"goals"] containsObject:Goal(@"match",32,1,5)],
        "five-orb native matching rule retains base goals and uses compatible ordinary healing instead of impossible heart four");
    state.board.minMatch = 0;
    state.automation.hp = state.automation.maximumHP;
    state.assistRecovery.leaderGoals.count = 1;
    state.assistRecovery.leaderGoals.items[0] = (PHOrbGoal){PHOrbGoalMatch,32,1,3};
    reduced = PHOrbPlanForAssistRecoveryTurn(base,&state);
    Check([reduced[@"goals"] containsObject:Goal(@"match",32,1,3)],
        "a full-HP leader that requires hearts still receives its heart activation goal");
    state.assistRecovery.fresh = true;
    Check(PHOrbAssistRecoveryTargetTurns(&state.assistRecovery) == 5,
        "fresh duration never borrows the normal decrement");
    state.assistRecovery.fresh = false; state.assistRecovery.turnEndTickKnown = false;
    Check(PHOrbAssistRecoveryTargetTurns(&state.assistRecovery) == 5,
        "legacy or unavailable tick evidence still requires full L credit");
    state.assistRecovery.turnEndTickKnown = true; state.assistRecovery.turns = 1;
    Check(PHOrbAssistRecoveryTargetTurns(&state.assistRecovery) == 1,
        "one remaining turn still requires a real recovery L");
}
