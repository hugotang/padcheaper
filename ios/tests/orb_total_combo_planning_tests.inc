static void TotalComboPlanningTests(void) {
    NSDictionary *base = RecoveryBase(@[Goal(@"pure_column",4,1,0),Goal(@"pure_column",16,2,0),
        Goal(@"four",32,1,0),Goal(@"match",4,1,5)]);
    PHOrbSnapshot state = AssistBoard(10,14,0);
    state.automation.enemiesKnown = true;
    state.enemyCombo.valid = true; state.enemyCombo.enemyCount = state.enemyCombo.aliveMask = 1;
    state.enemyCombo.hp[0] = 1000;
    PHOrbComboBonusState *bonus = &state.enemyCombo.bonus;
    bonus->valid = true; bonus->count = 3; bonus->columnColors = bonus->attackColors = 20;
    bonus->effects[0] = (PHOrbComboEffect){20,3,PHOrbComboLink,0,5,{0}};
    bonus->effects[1] = (PHOrbComboEffect){16,5,PHOrbComboColumns,1,1,{0}};
    bonus->effects[2] = (PHOrbComboEffect){4,2,PHOrbComboColumns,2,1,{0}};
    NSDictionary *plan = PHOrbPlanWithTotalCombo(PHOrbPlanWithEnemyCombo(base,&state,YES),&state,15);
    Check([plan[@"available"] boolValue] && [plan[@"totalComboRequired"] isEqual:@5] &&
        [plan[@"totalComboBonusSources"] isEqual:@[@3,@5,@2,@0]] &&
        [plan[@"enemyComboFirstWave"] boolValue] && [plan[@"enemyComboBonusFirstWave"] boolValue] &&
        [plan[@"goals"] count] == 5 && [base[@"goals"] count] == 4,
        "total 15 is reduced by proven leader/helper/badge effects even without enemy absorption");

    PHOrbSnapshot split = AssistBoard(10,5,0);
    split.automation.enemiesKnown = true;
    split.enemyCombo.valid = true; split.enemyCombo.enemyCount = split.enemyCombo.aliveMask = 1;
    split.enemyCombo.hp[0] = 1000; split.enemyCombo.turns[0] = 1; split.enemyCombo.thresholds[0] = 4;
    split.enemyCombo.bonus.valid = true;
    NSDictionary *savedTotal = RecoveryBase(@[Goal(@"combo",0,8,0)]);
    NSDictionary *enemyPlan = PHOrbPlanWithEnemyCombo(savedTotal,&split,YES);
    Check([enemyPlan[@"enemyComboRequired"] isEqual:@5] &&
        [enemyPlan[@"minimumFirstWaveCombos"] isEqual:@5] &&
        [enemyPlan[@"goals"] isEqual:@[Goal(@"combo",0,8,0)]],
        "enemy absorption adds an independent first-wave minimum without rewriting a saved total-Combo goal");
    NSDictionary *bothHigh = PHOrbPlanWithTotalCombo(enemyPlan,&split,6);
    Check([bothHigh[@"available"] boolValue] && [bothHigh[@"totalComboRequired"] isEqual:@6] &&
        [bothHigh[@"minimumFirstWaveCombos"] isEqual:@6] &&
        [bothHigh[@"goals"] isEqual:@[Goal(@"combo",0,8,0)]],
        "the stronger first-wave minimum composes with, but does not replace, the saved eight-Combo goal");
    NSDictionary *bothLow = PHOrbPlanWithTotalCombo(enemyPlan,&split,4);
    Check([bothLow[@"totalComboRequired"] isEqual:@4] &&
        [bothLow[@"minimumFirstWaveCombos"] isEqual:@5] &&
        [bothLow[@"totalComboMessage"] containsString:@"首消至少 4"] &&
        [bothLow[@"goals"] isEqual:@[Goal(@"combo",0,8,0)]],
        "the enemy first-wave floor remains stronger while total-Combo diagnostics retain the lower independent target");
    NSDictionary *totalOnly = PHOrbPlanWithTotalCombo(savedTotal,&split,5);
    Check([totalOnly[@"totalComboRequired"] isEqual:@5] &&
        [totalOnly[@"minimumFirstWaveCombos"] isEqual:@5] &&
        [totalOnly[@"goals"] isEqual:@[Goal(@"combo",0,8,0)]],
        "a total-Combo setting keeps its own first-wave threshold separate from the saved actual count");
    NSDictionary *shapeOnly = RecoveryBase(@[Goal(@"square",1,1,0)]);
    NSDictionary *shapeEnemy = PHOrbPlanWithEnemyCombo(shapeOnly,&split,YES);
    NSDictionary *shapeEnemyTotal = PHOrbPlanWithTotalCombo(shapeEnemy,&split,6);
    Check([shapeEnemyTotal[@"available"] boolValue] && [shapeEnemyTotal[@"enemyComboRequired"] isEqual:@5] &&
        [shapeEnemyTotal[@"totalComboRequired"] isEqual:@6] &&
        [shapeEnemyTotal[@"goals"] isEqual:@[Goal(@"square",1,1,0),Goal(@"combo",0,6,0)]] &&
        [shapeEnemyTotal[@"enemyComboFirstWave"] boolValue],
        "shape-only strategy preserves its square goal while enemy absorption and the stronger total target merge into one first-wave Combo goal");

    bonus->effects[2].combos = 0;
    plan = PHOrbPlanWithTotalCombo(PHOrbPlanIgnoringEnemyCombo(base),&state,15);
    Check([plan[@"totalComboRequired"] isEqual:@7] && [plan[@"enemyComboIgnored"] boolValue],
        "a missing badge keeps total 15 strict and ignoring absorption cannot cancel the total target");
    bonus->effects[2].combos = 2;
    state.enemyCombo.adjustmentTurns = state.enemyCombo.subtractTurns = 1;
    state.enemyCombo.adjustment = -1; state.enemyCombo.subtract = 2;
    Check([PHOrbPlanWithTotalCombo(base,&state,15)[@"totalComboRequired"] isEqual:@8],
        "total threshold reserves both native negative adjustment and separate Combo subtraction");
    state.enemyCombo.adjustment = 3;
    Check([PHOrbPlanWithTotalCombo(base,&state,15)[@"totalComboRequired"] isEqual:@4],
        "active positive Combo skill credit offsets the debit without changing original shapes");
    state.enemyCombo.adjustmentTurns = state.enemyCombo.subtractTurns = 0;
    NSMutableArray *saved = [base[@"goals"] mutableCopy]; [saved addObject:Goal(@"combo",0,9,0)];
    Check([PHOrbPlanWithTotalCombo(RecoveryBase(saved),&state,15)[@"goals"] containsObject:Goal(@"combo",0,9,0)],
        "total threshold cannot lower a user's explicit actual-Combo target");
    state.enemyCombo.turns[0] = 1; state.enemyCombo.thresholds[0] = 16;
    plan = PHOrbPlanWithTotalCombo(PHOrbPlanWithEnemyCombo(base,&state,YES),&state,15);
    Check([plan[@"goals"] containsObject:Goal(@"combo",0,7,0)] &&
        [plan[@"enemyComboRequired"] isEqual:@7] && [plan[@"minimumFirstWaveCombos"] isEqual:@7] &&
        [plan[@"totalComboRequired"] isEqual:@5],
        "stronger enemy absorption sets the first-wave floor without inflating the independent total-Combo requirement");
    bonus->columnColors = 4;
    Check([PHOrbPlanWithTotalCombo(base,&state,15)[@"totalComboRequired"] isEqual:@10],
        "loss of dark-column awakening providers removes the helper credit");
    bonus->valid = false;
    Check(![PHOrbPlanWithTotalCombo(base,&state,15)[@"available"] boolValue] &&
        [PHOrbPlanWithTotalCombo(base,&state,15)[@"totalComboBlocker"] isEqual:@"total-combo-state-unavailable"],
        "unknown current bonus evidence stops instead of assuming the article's badge or leaders");
    Check([PHOrbPlanWithTotalCombo(base,NULL,0) isEqual:base],"zero total target preserves legacy planning");
    bonus->valid = true; state.multiplayer.kind = PHOrbMultiplayerThree;
    Check(![PHOrbPlanWithTotalCombo(base,&state,15)[@"available"] boolValue],"total target never borrows solo bonus evidence in multiplayer");
}
