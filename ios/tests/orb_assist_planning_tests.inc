#include "orb_coral_b9_fixture.h"
#include "orb_assist_recovery_turn_planning_tests.inc"

static PHOrbSnapshot AssistBoard(unsigned light, unsigned dark, unsigned turns) {
    PHOrbSnapshot state = RecoverySizedBoard(6, 5, 0);
    for (unsigned i = 0; i < 30; ++i) state.board.types[i] = i < light ? 3 : i < light + dark ? 4 : 5;
    state.assistRecovery.valid = true; state.assistRecovery.turns = turns;
    state.assistRecovery.perColor[3] = 2; state.assistRecovery.perColor[4] = 2;
    state.assistRecovery.providers[3] = state.assistRecovery.providers[4] = 1;
    return state;
}
static void AssistPlanningTests(void) {
    AssistRecoveryTurnPlanningTests();
    PHOrbSnapshot coral = RecoverySizedBoard(7,6,0);
    SetCoralB9Layout(&coral.board);
    coral.assistRecovery.valid = true; coral.assistRecovery.turns = 1;
    for (unsigned color = 0; color < 5; ++color) if (13u & (1u << color)) {
        coral.assistRecovery.perColor[color] = 4; coral.assistRecovery.providers[color] = 4;
    }
    NSDictionary *original = RecoveryBase(@[Goal(@"colors",63,6,0),Goal(@"four",32,1,0),Goal(@"l",13,1,0)]);
    NSArray *ordinaryGoals = [original[@"goals"] arrayByAddingObject:Goal(@"l",1,1,0)];
    NSArray *fishingGoals = [original[@"goals"] arrayByAddingObject:Goal(@"l",4,1,0)];
    NSArray *attempts = @[@{@"goals":ordinaryGoals,@"goalHits":@[@5,@0,@0,@0],@"status":@"goals-unmet",@"hazardsSafe":@YES},
        @{@"goals":fishingGoals,@"goalHits":@[@5,@1,@0,@0],@"status":@"goals-unmet",@"hazardsSafe":@YES,@"fishingRequested":@YES},
        @{@"goals":ordinaryGoals,@"goalHits":@[@6,@1,@1,@0],@"status":@"unsafe",@"hazardsSafe":@NO}];
    NSDictionary *closest = PHOrbClosestFailedAttempt(attempts,original[@"goals"]);
    Check([closest[@"index"] isEqual:@1] && [closest[@"goalHits"] isEqual:@[@5,@1,@0]] && [closest[@"message"] containsString:@"撈珠"],
        "B9 diagnostics show five colors and a heart four from one failed safe attempt, not a union or an executable result");
    NSDictionary *merged = PHOrbPlanWithAssistRecovery(original,YES,&coral,YES);
    Check([merged[@"assistRecoveryCandidates"] count] == 1 && [merged[@"goals"] isEqual:original[@"goals"]] &&
        [merged[@"assistRecoveryCandidates"][0][@"coveredLColors"] isEqual:@13] &&
        [merged[@"assistRecoveryCandidates"][0][@"predictedTurns"] isEqual:@4],
        "recorded Coral B9 shares one original three-goal ordinary allocation across all eligible L colors");
    coral.assistRecovery.perColor[0] = 0; coral.assistRecovery.providers[0] = 0;
    merged = PHOrbPlanWithAssistRecovery(original,YES,&coral,YES);
    Check([merged[@"assistRecoveryCandidates"] count] == 2 && [merged[@"goals"] count] == 4 &&
        !merged[@"assistRecoveryCandidates"][0][@"coveredLColors"],
        "a base L that could hit an ineligible color still requires a separate proven recovery color");
    PHOrbSnapshot phases = RecoverySizedBoard(6,5,0);
    phases.assistRecovery.valid = true; phases.assistRecovery.turns = 1;
    phases.assistRecovery.providers[0] = phases.assistRecovery.providers[1] = 1;
    phases.assistRecovery.perColor[0] = phases.assistRecovery.perColor[1] = 1;
    const uint8_t layout[] = {0,3,4,0,2,3, 0,4,2,3,0,4, 0,0,0,4,2,3, 2,4,3,2,3,4, 3,2,4,0,0,0};
    for (unsigned i = 0; i < 30; ++i) phases.board.types[i] = layout[i];
    phases.board.spinnerMask = 1u | (1u << 6) | (7u << 12); phases.board.spinnerColors = 3;
    NSDictionary *changingL = RecoveryBase(@[Goal(@"l",3,1,0),Goal(@"exact",1,1,3)]);
    merged = PHOrbPlanWithAssistRecovery(changingL,YES,&phases,YES);
    Check([merged[@"available"] boolValue] && [merged[@"goals"] isEqual:changingL[@"goals"]] &&
        [merged[@"assistRecoveryCandidates"][0][@"coveredLColors"] isEqual:@3],
        "a shared spinner L can switch from fire to water while a separate fire triple remains guaranteed");
    phases.board.spinnerMask &= ~(1u << 14);
    merged = PHOrbPlanWithAssistRecovery(changingL,YES,&phases,YES);
    Check([merged[@"assistRecoveryBlocker"] isEqual:@"insufficient-inventory"],
        "six fire and four water cannot supply a separate fire triple and either L in the second phase");

    PHOrbSnapshot full = AssistBoard(13,13,2);
    full.board.spinnerMask = UINT64_C(1) << 29; full.board.spinnerColors = 63;
    NSDictionary *sixGoals = RecoveryBase(@[Goal(@"l",24,1,0),Goal(@"four",32,1,0),Goal(@"match",8,1,3),
        Goal(@"match",16,1,3),Goal(@"combo",0,1,0),Goal(@"colors",24,2,0)]);
    merged = PHOrbPlanWithAssistRecovery(sixGoals,YES,&full,YES);
    Check([merged[@"assistRecoveryBlocker"] isEqual:@"insufficient-inventory"] &&
        [merged[@"assistRecoveryBaseGoals"] isEqual:sixGoals[@"goals"]] && ![merged[@"assistRecoveryCandidates"] count],
        "three fixed hearts and a covered light-or-dark L can request a heart take with all six goal slots occupied");

    PHOrbSnapshot lines = AssistBoard(10,5,2);
    NSDictionary *lineGoals = RecoveryBase(@[Goal(@"row",8,1,0),Goal(@"column",8,1,0)]);
    Check([PHOrbPlanWithAssistRecovery(lineGoals,YES,&lines,YES)[@"available"] boolValue],
        "an ordinary row and column may intersect while the other color supplies recovery");
    for (NSString *key in @[@"enemyComboBonusFirstWave",@"assistRecoveryLeaderRequired",@"assistRecoveryLeaderReduced"]) {
        NSMutableDictionary *strict = [lineGoals mutableCopy]; strict[key] = @YES;
        merged = PHOrbPlanWithAssistRecovery(strict,YES,&lines,YES);
        Check([merged[@"enemyComboBonusFirstWave"] boolValue] && [merged[@"assistRecoveryBlocker"] isEqual:@"row-column-conflict"] &&
            ![merged[@"assistRecoveryCandidates"] count], "a strict column conflict is caught before allocating any recovery L");
    }
    NSDictionary *base = RecoveryBase(@[Goal(@"t",8,1,0), Goal(@"four",32,1,0)]);
    PHOrbSnapshot state = AssistBoard(10, 5, 2);
    NSDictionary *plan = PHOrbPlanWithAssistRecovery(base, NO, NULL, YES);
    Check([plan[@"available"] boolValue] && [plan[@"goals"] isEqual:base[@"goals"]],
        "disabled assist policy does not request native evidence or change a goal");
    plan = PHOrbPlanWithAssistRecovery(base, YES, NULL, NO);
    Check([plan[@"available"] boolValue] && ![plan[@"assistRecoveryActive"] boolValue] &&
        [plan[@"goals"] isEqual:base[@"goals"]], "manual and one-shot plans retain their captured goals");
    plan = PHOrbPlanWithAssistRecovery(base, YES, &state, YES);
    Check([plan[@"available"] boolValue] && [plan[@"assistRecoveryCandidates"] count] == 2 &&
        [plan[@"assistRecoveryBaseGoals"] isEqual:base[@"goals"]] &&
        [plan[@"goals"] containsObject:Goal(@"t",8,1,0)] && [plan[@"goals"] containsObject:Goal(@"four",32,1,0)],
        "light or dark L can recover the full duration while preserving T and heart-four requirements");
    for (NSDictionary *candidate in plan[@"assistRecoveryCandidates"])
        Check([candidate[@"predictedTurns"] unsignedIntValue] >= 2 && [candidate[@"groups"] unsignedIntValue] == 1,
            "every published candidate requests the full predicted recovery rather than a partial turn");
    state = AssistBoard(9, 5, 2); plan = PHOrbPlanWithAssistRecovery(base, YES, &state, YES);
    Check([plan[@"available"] boolValue] && [plan[@"assistRecoveryCandidates"] count] == 1 &&
        [plan[@"goals"] containsObject:Goal(@"l",16,1,0)],
        "nine light orbs cannot form both T and L, but an eligible dark L remains available");
    state.assistRecovery.perColor[4] = 0; plan = PHOrbPlanWithAssistRecovery(base, YES, &state, YES);
    Check(![plan[@"available"] boolValue] && [plan[@"message"] containsString:@"10 顆"],
        "insufficient joint T/L inventory stops without weakening the T");
    Check([plan[@"assistRecoveryBlocker"] isEqual:@"insufficient-inventory"] &&
        [plan[@"assistRecoveryInventory"][3][@"guaranteed"] isEqual:@9] &&
        [plan[@"assistRecoveryInventory"][3][@"baseShapeOrbs"] isEqual:@5] &&
        [plan[@"assistRecoveryInventory"][3][@"lCapacity"] isEqual:@0] &&
        [plan[@"goals"] isEqual:base[@"goals"]],
        "blocked inventory retains the base demand and guaranteed counts without adding an unplanned L");
    state = AssistBoard(13, 0, 2); state.assistRecovery.perColor[4] = 0;
    plan = PHOrbPlanWithAssistRecovery(RecoveryBase(@[Goal(@"square",8,1,0)]), YES, &state, YES);
    Check(![plan[@"available"] boolValue] && [plan[@"message"] containsString:@"14 顆"] &&
        ![plan[@"message"] containsString:@"T＋L"] && [plan[@"assistRecoveryInventory"][3][@"baseShapeOrbs"] isEqual:@9],
        "square plus L reports fourteen light orbs rather than the unrelated T/L example");
    state = AssistBoard(4, 0, 2); state.assistRecovery.perColor[4] = 0;
    plan = PHOrbPlanWithAssistRecovery(RecoveryBase(@[]), YES, &state, YES);
    Check(![plan[@"available"] boolValue] && [plan[@"message"] containsString:@"5 顆"] &&
        ![plan[@"message"] containsString:@"10 顆"], "one L without another shape needs five orbs, not ten");

    state = AssistBoard(10, 0, 4);
    plan = PHOrbPlanWithAssistRecovery(RecoveryBase(@[]), YES, &state, YES);
    Check([plan[@"available"] boolValue] && [plan[@"goals"] containsObject:Goal(@"l",8,2,0)] &&
        [plan[@"assistRecoveryCandidates"][0][@"predictedTurns"] unsignedIntValue] == 4,
        "two separate same-color L groups add their per-group recovery");
    state.assistRecovery.turns = 5;
    Check(![PHOrbPlanWithAssistRecovery(RecoveryBase(@[]), YES, &state, YES)[@"available"] boolValue],
        "four predicted turns do not authorize a five-turn void");
    state = AssistBoard(5, 5, 4);
    plan = PHOrbPlanWithAssistRecovery(RecoveryBase(@[]), YES, &state, YES);
    Check([plan[@"available"] boolValue] && [plan[@"goals"] containsObject:Goal(@"l",8,1,0)] &&
        [plan[@"goals"] containsObject:Goal(@"l",16,1,0)], "distinct colors can supply the required combined recovery");
    NSDictionary *existing = RecoveryBase(@[Goal(@"l",8,1,0), Goal(@"l",16,1,0)]);
    plan = PHOrbPlanWithAssistRecovery(existing, YES, &state, YES);
    Check([plan[@"assistRecoveryCandidates"] count] == 1 && [plan[@"goals"] isEqual:existing[@"goals"]] &&
        [plan[@"assistRecoveryCandidates"][0][@"addedGroups"] unsignedIntValue] == 0,
        "existing L groups are reused and identical merged candidates are not searched twice");
    state.assistRecovery.turns = 1;
    plan = PHOrbPlanWithAssistRecovery(existing, YES, &state, YES);
    Check([plan[@"assistRecoveryCandidates"] count] == 1 &&
        [plan[@"assistRecoveryCandidates"][0][@"predictedTurns"] unsignedIntValue] == 4,
        "mandatory existing groups remain in the prediction even when only one turn needs recovery");
    state = AssistBoard(10, 0, 2); state.assistRecovery.perColor[4] = 0;
    NSDictionary *six = RecoveryBase(@[Goal(@"combo",0,1,0), Goal(@"colors",63,1,0), Goal(@"match",8,1,3),
        Goal(@"exact",8,1,5), Goal(@"row",32,1,0), Goal(@"t",8,1,0)]);
    plan = PHOrbPlanWithAssistRecovery(six, YES, &state, YES);
    Check(![plan[@"available"] boolValue] && [plan[@"message"] containsString:@"6 項"] &&
        [plan[@"goals"] isEqual:six[@"goals"]], "goal overflow never drops a leader or saved requirement");

    state = AssistBoard(5, 0, 2); state.assistRecovery.perColor[4] = 0;
    plan = PHOrbPlanWithAssistRecovery(RecoveryBase(@[Goal(@"exact",8,1,5)]), YES, &state, YES);
    Check([plan[@"available"] boolValue] && [plan[@"goals"] containsObject:Goal(@"l",8,1,0)],
        "one light L can supply the saved exact five and the assist recovery together");
    state = AssistBoard(10, 0, 2); state.assistRecovery.perColor[4] = 0;
    plan = PHOrbPlanWithAssistRecovery(RecoveryBase(@[Goal(@"match",8,1,6)]), YES, &state, YES);
    Check(![plan[@"available"] boolValue] && [plan[@"message"] containsString:@"11 顆"] &&
        [plan[@"assistRecoveryInventory"][3][@"lCapacity"] isEqual:@0],
        "a six-link cannot reuse the recovery L and the diagnostic reports both groups");

    state = AssistBoard(10, 0, 2); state.board.spinnerMask = UINT64_C(1) << 9; state.board.spinnerColors = 63;
    plan = PHOrbPlanWithAssistRecovery(base, YES, &state, YES);
    Check(![plan[@"available"] boolValue] && [plan[@"assistRecoveryInventory"][3][@"guaranteed"] isEqual:@9] &&
        [plan[@"assistRecoveryInventory"][3][@"possible"] isEqual:@10] &&
        [plan[@"message"] containsString:@"尚未嘗試從轉轉補珠"],
        "a spinner cannot lend its currently observed tenth light orb to every phase");
    state = AssistBoard(5, 5, 6);
    plan = PHOrbPlanWithAssistRecovery(RecoveryBase(@[]), YES, &state, YES);
    Check(![plan[@"available"] boolValue] && [plan[@"message"] containsString:@"光珠保證 5"] &&
        [plan[@"message"] containsString:@"暗珠保證 5"] && [plan[@"message"] containsString:@"剩 6 回合"] &&
        ![plan[@"message"] containsString:@"T＋L"], "mixed-color shortage reports each eligible capacity and the actual duration");
    for (unsigned scenario = 0; scenario < 7; ++scenario) {
        state = AssistBoard(10, 0, 2);
        if (scenario == 0) state.assistRecovery.valid = false;
        if (scenario == 1) state.assistRecovery.dungeonFlags = 8;
        if (scenario == 2) state.board.minErase = 4;
        if (scenario == 3) state.board.minMatch = 6;
        if (scenario == 4) state.board.unmatchableColors = 8;
        if (scenario == 5) state.multiplayer.kind = PHOrbMultiplayerFour;
        if (scenario == 6) state.multiplayer.kind = PHOrbMultiplayerThreeSolo;
        Check(![PHOrbPlanWithAssistRecovery(base, YES, &state, YES)[@"available"] boolValue],
            "unknown evidence, prohibited assists, incompatible erasure and multiplayer remain blocked");
    }
    state = AssistBoard(10, 0, 0); plan = PHOrbPlanWithAssistRecovery(base, YES, &state, YES);
    Check([plan[@"available"] boolValue] && ![plan[@"assistRecoveryActive"] boolValue] &&
        [plan[@"goals"] isEqual:base[@"goals"]], "cleared duration removes only the temporary recovery goals");
    Check(![PHOrbPlanWithAssistRecovery(@{@"available":@NO,@"message":@"leader unavailable"}, YES, &state, YES)[@"available"] boolValue],
        "assist recovery cannot bypass an unavailable base leader plan");
    state = RecoverySizedBoard(7,6,0); state.assistRecovery.valid = true; state.assistRecovery.turns = 4;
    for (unsigned i = 0; i < 42; ++i) state.board.types[i] = i < 30 ? i / 10 : i < 40 ? 3 + (i - 30) / 5 : 5;
    for (unsigned color = 0; color < 5; ++color) {
        state.assistRecovery.perColor[color] = 1; state.assistRecovery.providers[color] = 1;
    }
    plan = PHOrbPlanWithAssistRecovery(RecoveryBase(@[]), YES, &state, YES);
    Check([plan[@"available"] boolValue] && [plan[@"assistRecoveryCandidates"] count] == 12,
        "many minimal allocations are bounded to twelve choices under one later search deadline");
    state.assistRecovery.unknownMembers = 2;
    Check([PHOrbPlanWithAssistRecovery(RecoveryBase(@[]), YES, &state, YES)[@"available"] boolValue],
        "an unknown unrelated member cannot erase sufficient recovery from already verified providers");
}
