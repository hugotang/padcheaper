static void EnemyComboPlanningTests(void) {
    NSDictionary *base = RecoveryBase(@[Goal(@"t",8,1,0), Goal(@"four",32,1,0)]);
    NSDictionary *saved = RecoveryBase(@[Goal(@"four",1,1,0),Goal(@"four",2,1,0),Goal(@"four",32,1,0),Goal(@"combo",0,9,0)]);
    NSDictionary *ignored = PHOrbPlanIgnoringEnemyCombo(saved);
    Check([ignored[@"available"] boolValue] && [ignored[@"enemyComboIgnored"] boolValue] &&
        ![ignored[@"enemyComboFirstWave"] boolValue] && [ignored[@"goals"] isEqual:saved[@"goals"]] &&
        [ignored[@"enemyCounterBaseGoals"] isEqual:saved[@"goals"]] && [ignored[@"enemyCounterMessage"] containsString:@"仍可能被吸收"],
        "explicit opt-out keeps every saved shape and Combo goal and explains absorption risk");
    PHOrbSnapshot state = AssistBoard(10, 5, 2);
    state.automation.enemiesKnown = true;
    {
        PHOrbSnapshot magnard = state; magnard.enemyCombo.valid = true;
        magnard.enemyCombo.enemyCount = magnard.enemyCombo.aliveMask = 1; magnard.enemyCombo.hp[0] = 1000;
        magnard.enemyCombo.turns[0] = 3; magnard.enemyCombo.thresholds[0] = 13;
        PHOrbComboBonusState *bonus = &magnard.enemyCombo.bonus;
        bonus->valid = true; bonus->count = 3; bonus->attackColors = 11;
        bonus->awakeningColors[0] = 3; bonus->pairedAwakenings = 1;
        bonus->effects[0] = (PHOrbComboEffect){1u << 22,3,PHOrbComboAwakenings,0,1,{0}};
        bonus->effects[1] = (PHOrbComboEffect){1u << 22,3,PHOrbComboAwakenings,1,1,{0}};
        bonus->effects[2] = (PHOrbComboEffect){1,2,PHOrbComboAwakenings,2,1,{0}};
        NSDictionary *fours = RecoveryBase(@[Goal(@"four",1,1,0),Goal(@"four",2,1,0),Goal(@"four",32,1,0)]);
        NSDictionary *paired = PHOrbPlanWithEnemyCombo(fours,&magnard,YES);
        Check([paired[@"enemyComboBeforeBonus"] isEqual:@14] && [paired[@"enemyComboRequired"] isEqual:@6] &&
            [paired[@"enemyComboBonusSources"] isEqual:@[@3,@3,@2,@0]] && [paired[@"enemyComboBonusFirstWave"] boolValue] &&
            ![paired[@"enemyComboIgnored"] boolValue], "Magnard native pair proof reduces 14 to six first-wave Combos without opting out");
        bonus->pairedAwakenings = 0;
        Check([PHOrbPlanWithEnemyCombo(fours,&magnard,YES)[@"enemyComboRequired"] isEqual:@12],
            "missing paired awakening provider reproduces the recorded conservative 12-Combo requirement");
    }
    state.enemyCombo = (PHOrbEnemyComboState){0}; state.enemyCombo.valid = true;
    state.enemyCombo.enemyCount = 2; state.enemyCombo.aliveMask = 3;
    state.enemyCombo.hp[0] = state.enemyCombo.hp[1] = 1000;
    state.enemyCombo.turns[0] = state.enemyCombo.turns[1] = 3;
    state.enemyCombo.thresholds[0] = 4; state.enemyCombo.thresholds[1] = 7;
    NSDictionary *plan = PHOrbPlanWithEnemyCombo(base, &state, YES);
    Check([plan[@"available"] boolValue] && [plan[@"enemyComboRequired"] isEqual:@8] && [plan[@"enemyComboFirstWave"] boolValue] &&
        [plan[@"goals"] containsObject:Goal(@"combo",0,8,0)] &&
        [plan[@"goals"] containsObject:Goal(@"t",8,1,0)] && [plan[@"goals"] containsObject:Goal(@"four",32,1,0)] &&
        [base[@"goals"] count] == 2, "enemy counter adds max threshold plus one without mutating base shape or heart goals");
    NSDictionary *assist = PHOrbPlanWithAssistRecovery(plan, YES, &state, YES);
    Check([assist[@"available"] boolValue], "enemy Combo counter combines with assist-L planning");
    for (NSDictionary *candidate in assist[@"assistRecoveryCandidates"])
        Check([candidate[@"goals"] containsObject:Goal(@"combo",0,8,0)], "every L allocation retains the enemy Combo requirement");
    Check([assist[@"enemyComboFirstWave"] boolValue], "assist allocation preserves the internal first-removal policy");
    state.enemyCombo.adjustmentTurns = 1; state.enemyCombo.adjustment = -1;
    state.enemyCombo.subtractTurns = 1; state.enemyCombo.subtract = 2;
    plan = PHOrbPlanWithEnemyCombo(base,&state,YES);
    Check([plan[@"available"] boolValue] && [plan[@"goals"] containsObject:Goal(@"combo",0,11,0)],
        "planning reserves three Combo debits on top of the strongest enemy threshold");
    state.enemyCombo.adjustmentTurns = state.enemyCombo.subtractTurns = 0;
    // Uryu T +2 and Byakuya light/heart +4, plus a T-triggered badge +2.
    state.enemyCombo.bonus.valid = true; state.enemyCombo.bonus.attackColors = 8;
    state.enemyCombo.bonus.awakeningColors[4] = 8; state.enemyCombo.bonus.count = 3;
    state.enemyCombo.bonus.effects[0] = (PHOrbComboEffect){16,2,PHOrbComboAwakenings,0,1,{0}};
    state.enemyCombo.bonus.effects[1] = (PHOrbComboEffect){1,4,PHOrbComboGroups,1,2,{3,5,255,255,255}};
    state.enemyCombo.bonus.effects[2] = (PHOrbComboEffect){16,2,PHOrbComboAwakenings,2,1,{0}};
    state.enemyCombo.thresholds[1] = 14;
    for (unsigned form = 0; form < 2; ++form) {
        state.enemyCombo.bonus.effects[2] = (PHOrbComboEffect){form ? 126u : 16u,2,
            form ? PHOrbComboAwakening : PHOrbComboAwakenings,2,1,{0}};
        plan = PHOrbPlanWithEnemyCombo(base,&state,YES);
        NSArray *effects = plan[@"enemyComboBonusEvidence"][@"effects"];
        Check([plan[@"available"] boolValue] && [plan[@"enemyComboBeforeBonus"] isEqual:@15] &&
            [plan[@"enemyComboRequired"] isEqual:@7] && [plan[@"goals"] containsObject:Goal(@"combo",0,7,0)] &&
            [plan[@"enemyComboBonusSources"] isEqual:@[@2,@4,@2,@0]] &&
            [effects[2][@"creditedCombos"] isEqual:@2] && [effects[2][@"reason"] isEqual:@"credited"],
            "15-Combo threshold needs seven board Combos after either native T-badge encoding and six leader credits");
        NSDictionary *stronger = PHOrbPlanWithEnemyCombo(
            RecoveryBase(@[Goal(@"t",8,1,0),Goal(@"four",32,1,0),Goal(@"combo",0,9,0)]),&state,YES);
        Check([stronger[@"goals"] containsObject:Goal(@"combo",0,9,0)],
            "badge credit lowers only the enemy requirement, never a saved nine-Combo goal");
    }
    state.enemyCombo.bonus.effects[2] = (PHOrbComboEffect){16,2,PHOrbComboAwakenings,2,1,{0}};
    for (unsigned missing = 0; missing < 3; ++missing) {
        PHOrbSnapshot absent = state;
        if (missing == 0) absent.enemyCombo.bonus.effects[2].combos = 0;
        if (missing == 1) absent.enemyCombo.bonus.effects[2].condition = 0;
        if (missing == 2) absent.enemyCombo.bonus.effects[2].condition = 1; // Four awakening, not T.
        NSDictionary *uncredited = PHOrbPlanWithEnemyCombo(base,&absent,YES);
        NSDictionary *effect = uncredited[@"enemyComboBonusEvidence"][@"effects"][2];
        Check([uncredited[@"enemyComboRequired"] isEqual:@9] &&
            [effect[@"reason"] isEqual:@[@"no-native-bonus",@"no-native-condition",@"not-proven-by-base-goals"][missing]],
            "badge diagnostics distinguish missing native amount, missing condition and unproved trigger");
    }
    state.enemyCombo.thresholds[1] = 12;
    plan = PHOrbPlanWithEnemyCombo(base,&state,YES);
    Check([plan[@"available"] boolValue] && [plan[@"enemyComboRequired"] isEqual:@5] &&
        [plan[@"enemyComboBonusSources"] isEqual:@[@2,@4,@2,@0]] && [plan[@"enemyComboBonusFirstWave"] boolValue],
        "13 needed Combos becomes five actual first removals with eight proven leader/helper/badge credits");
    state.enemyCombo.adjustmentTurns = 1; state.enemyCombo.adjustment = 3;
    state.enemyCombo.subtractTurns = 1; state.enemyCombo.subtract = 2;
    plan = PHOrbPlanWithEnemyCombo(base,&state,YES);
    Check([plan[@"enemyComboRequired"] isEqual:@4] && [plan[@"enemyComboBonusSources"] isEqual:@[@2,@4,@2,@3]],
        "active positive adjustment offsets the separate debit without removing shape conditions");
    state.enemyCombo.bonus.awakeningColors[4] = 0;
    plan = PHOrbPlanWithEnemyCombo(base,&state,YES);
    Check([plan[@"enemyComboRequired"] isEqual:@8],"missing T providers removes both T-triggered credits");
    state.enemyCombo.bonus = (PHOrbComboBonusState){0};
    state.enemyCombo.thresholds[1] = 7;
    state.enemyCombo.adjustmentTurns = state.enemyCombo.subtractTurns = 0;
    plan = PHOrbPlanWithEnemyCombo(RecoveryBase(@[Goal(@"combo",0,10,0)]), &state, YES);
    Check([plan[@"goals"] isEqual:@[Goal(@"combo",0,10,0)]], "a stronger saved Combo goal is preserved");
    state.enemyCombo.adjustmentTurns = 1; state.enemyCombo.adjustment = 20;
    plan = PHOrbPlanWithEnemyCombo(RecoveryBase(@[Goal(@"combo",0,10,0)]),&state,YES);
    Check([plan[@"goals"] isEqual:@[Goal(@"combo",0,10,0)]] && [plan[@"enemyComboRequired"] isEqual:@1],
        "credits never lower a user's saved Combo goal or allow a zero-match turn");
    state.enemyCombo.adjustmentTurns = 0;
    state.enemyCombo.bypassTurns = 0x401;
    plan = PHOrbPlanWithEnemyCombo(base, &state, YES);
    Check([plan[@"available"] boolValue] && ![plan[@"enemyComboActive"] boolValue] && ![plan[@"enemyComboFirstWave"] boolValue] && [plan[@"goals"] isEqual:base[@"goals"]],
        "currently active Combo bypass removes only the temporary enemy requirement");
    state.enemyCombo.bypassDelay = 1;
    plan = PHOrbPlanWithEnemyCombo(base, &state, YES);
    Check([plan[@"enemyComboRequired"] isEqual:@8], "a queued bypass grants no present Combo credit");
    state.enemyCombo.thresholds[1] = 14;
    plan = PHOrbPlanWithEnemyCombo(base, &state, YES);
    Check(![plan[@"available"] boolValue] && [plan[@"enemyCounterBlocker"] isEqual:@"combo-limit"],
        "unverifiable Combo counts stop without skyfall or leader bonus assumptions");
    state.enemyCombo.thresholds[1] = 7;
    NSMutableArray *full = [NSMutableArray array];
    for (unsigned color = 0; color < 6; ++color) [full addObject:Goal(@"match",1u << color,1,3)];
    plan = PHOrbPlanWithEnemyCombo(RecoveryBase(full), &state, YES);
    Check(![plan[@"available"] boolValue] && [plan[@"enemyCounterBlocker"] isEqual:@"goal-limit"] &&
        [plan[@"goals"] isEqual:full], "goal overflow does not delete an existing requirement");
    state.enemyCombo.upperTurns[0] = 1;
    plan = PHOrbPlanWithEnemyCombo(base,&state,YES);
    Check(![plan[@"available"] boolValue] && [plan[@"enemyCounterBlocker"] isEqual:@"upper-combo-unsupported"],
        "known upper-Combo absorption is unsupported, not an unreadable lower threshold");
    state.enemyCombo.upperTurns[0] = 0;
    state.enemyCombo.valid = false;
    plan = PHOrbPlanWithEnemyCombo(base, &state, YES);
    Check(![plan[@"available"] boolValue], "unknown fresh enemy evidence blocks continuous planning");
    plan = PHOrbPlanWithEnemyCombo(base, NULL, NO);
    Check([plan[@"available"] boolValue] && [plan[@"goals"] isEqual:base[@"goals"]],
        "manual previews and one-shot multiplayer do not enable continuous countermeasures");
}
