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
    Check([plan[@"goals"] containsObject:Goal(@"combo",0,7,0)] && [plan[@"totalComboRequired"] isEqual:@7],
        "stronger enemy absorption survives the total-target merge and its displayed threshold agrees");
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
