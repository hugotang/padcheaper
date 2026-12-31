static PHOrbSnapshot RecoverySizedBoard(unsigned width, unsigned height, unsigned hearts) {
    PHOrbSnapshot state = {0};
    state.present = state.valid = state.ordinary = state.settled = true;
    state.phase = 2; state.minErase = 3; state.freeMovement = 1; state.remainingFrames = 300; state.fps = 60;
    state.input.valid = true; state.board.width = (uint8_t)width; state.board.height = (uint8_t)height;
    state.automation.valid = state.automation.hpKnown = state.automation.boardKnown = true;
    state.automation.hp = 400; state.automation.maximumHP = 1000;
    for (unsigned i = 0; i < width * height; ++i) state.board.types[i] = (uint8_t)(i < hearts ? 5 : i % 5);
    return state;
}
static PHOrbSnapshot RecoveryBoard(void) { return RecoverySizedBoard(6,5,9); }
static NSDictionary *RecoveryBase(NSArray *goals) {
    return @{@"available":@YES, @"goals":goals, @"message":PHOrbGoalsDescription(goals), @"warning":@"原有提醒", @"leaders":@[@"隊長"]};
}
static void RecoveryInventoryPlanningTests(void) {
    PHOrbSnapshot state = RecoverySizedBoard(6,5,2);
    state.board.spinnerMask = UINT64_C(1) << 29;
    state.board.spinnerColors = 36;
    state.board.types[29] = 5;
    state.assistRecovery.valid = true;
    NSDictionary *four = @{@"hpAtMost":@40, @"groups":@1, @"shape":@"four"};
    NSDictionary *common = PHOrbPlanForTeamTurn(RecoveryBase(@[]),&state,NO);
    NSDictionary *turn = PHOrbPlanForRecoveryTurn(common,four,&state,YES);
    NSDictionary *plan = PHOrbPlanWithRecoveryInventory(turn,&state,2);
    Check([plan[@"available"] boolValue] && [plan[@"baseGoals"] isEqual:@[]] &&
        [plan[@"goals"] isEqual:@[Goal(@"four",32,1,0)]] && [common[@"goals"] isEqual:@[Goal(@"match",32,1,3)]] &&
        [plan[@"recoveryInventory"] isEqual:@{@"guaranteed":@2,@"possible":@3,@"policyRequired":@4,
            @"required":@4,@"missing":@2,@"requiredTakes":@2,@"takeLimit":@2}],
        "a real two-take budget can cover a heart four even if every single phase has fewer than four hearts");
    Check(![PHOrbPlanWithRecovery(common,four,&state,YES)[@"available"] boolValue] &&
        ![PHOrbPlanWithRecoveryInventory(turn,&state,1)[@"available"] boolValue],
        "an unbound planner or one take cannot borrow the currently sampled heart");
    state.board.spinnerColors = 5; state.board.types[29] = 2;
    Check(![PHOrbPlanWithRecoveryInventory(turn,&state,2)[@"available"] boolValue],
        "a budget alone cannot introduce a missing color into the native spinner table");
    state.board.spinnerColors = 36; state.board.unmatchableColors = 32;
    NSMutableDictionary *latent = [common mutableCopy]; latent[@"unmatchableRecoveryActive"] = @YES;
    plan = PHOrbPlanForRecoveryTurn(latent,four,&state,YES);
    Check(![PHOrbPlanWithRecoveryInventory(plan,&state,2)[@"available"] boolValue],
        "an unmatchable recovery cascade cannot also plan heart takes");

    state = RecoverySizedBoard(6,5,5);
    state.board.spinnerMask = UINT64_C(1) << 29; state.board.spinnerColors = 63;
    NSArray *mixed = @[Goal(@"match",32,2,3),Goal(@"four",32,1,0)];
    turn = PHOrbPlanForRecoveryTurn(RecoveryBase(mixed),four,&state,YES);
    plan = PHOrbPlanWithRecoveryInventory(turn,&state,2);
    Check([plan[@"available"] boolValue] && [plan[@"goals"] isEqual:mixed] &&
        [plan[@"recoveryInventory"][@"required"] isEqual:@7] && [plan[@"recoveryInventory"][@"missing"] isEqual:@2],
        "two groups including a four cost seven hearts and the four is counted once");
    NSArray *overlap = @[Goal(@"match",32,1,3),Goal(@"four",32,1,0)];
    plan = PHOrbPlanWithRecovery(RecoveryBase(overlap),four,&state,YES);
    Check([plan[@"goals"] isEqual:overlap] && [plan[@"recoveryInventory"][@"required"] isEqual:@4],
        "a preceding ordinary requirement cannot replace the existing four with a duplicate clause");
    NSDictionary *ordinary = @{@"hpAtMost":@40, @"groups":@1, @"shape":@"match"};
    for (NSDictionary *goal in @[Goal(@"match",32,2,3),Goal(@"four",32,2,0)]) {
        plan = PHOrbPlanWithRecovery(RecoveryBase(@[goal]),ordinary,&state,YES);
        NSDictionary *inventory = plan[@"recoveryInventory"];
        Check([plan[@"available"] boolValue] && [plan[@"goals"] isEqual:@[goal]] &&
            [inventory[@"policyRequired"] isEqual:@3] && [inventory[@"requiredTakes"] isEqual:@0] &&
            [inventory[@"required"] isEqual:[goal[@"kind"] isEqual:@"match"] ? @6 : @8],
            "an already funded one-group policy preserves both groups of a stronger recipe for normal search");
    }
    NSDictionary *threeFours = @{@"hpAtMost":@40, @"groups":@3, @"shape":@"four"};
    turn = PHOrbPlanForRecoveryTurn(RecoveryBase(@[]),threeFours,&state,YES);
    Check(![PHOrbPlanWithRecoveryInventory(turn,&state,7)[@"available"] boolValue],
        "the seventh missing heart is outside the route exchange limit");

    state = RecoverySizedBoard(6,5,2);
    state.board.spinnerMask = UINT64_C(1) << 29; state.board.spinnerColors = 63;
    state.automation.enemiesKnown = state.enemyCombo.valid = state.enemyCombo.bonus.valid = true;
    state.enemyCombo.bonus.count = 1;
    state.enemyCombo.bonus.effects[0] = (PHOrbComboEffect){32,2,PHOrbComboLink,0,3,{0}};
    NSDictionary *column = RecoveryBase(@[Goal(@"column",32,1,0),Goal(@"exact",32,1,7)]);
    turn = PHOrbPlanForRecoveryTurn(column,ordinary,&state,YES);
    plan = PHOrbPlanWithRecoveryInventory(turn,&state,5);
    Check([plan[@"available"] boolValue] && [plan[@"recoveryInventory"][@"requiredTakes"] isEqual:@5],
        "an ordinary heart column can share seven hearts before any first-wave proof");
    NSDictionary *combo = PHOrbPlanWithTotalCombo(turn,&state,6);
    plan = PHOrbPlanWithRecoveryInventory(combo,&state,5);
    Check([combo[@"enemyComboBonusFirstWave"] boolValue] && [combo[@"totalComboRequired"] isEqual:@4] &&
        ![plan[@"available"] boolValue] && [plan[@"recoveryInventory"][@"required"] isEqual:@12] &&
        [plan[@"recoveryInventory"][@"missing"] isEqual:@10],
        "bonus proof makes the column independent before the final recovery inventory check");
}
static void RecoveryPlanningTests(void) {
    RecoveryInventoryPlanningTests();
    Check(PHOrbRecoveryValid(PHOrbDefaultRecovery()), "old settings acquire a valid disabled recovery plan");
    NSDictionary *settings = @{@"hpAtMost":@40, @"groups":@1, @"shape":@"match"};
    for (id invalid in @[@YES, @[], @{}, @{@"hpAtMost":@40}])
        Check(!PHOrbRecoveryValid(invalid), "partial or non-object recovery settings are refused");
    for (NSDictionary *change in @[@{@"hpAtMost":@YES}, @{@"hpAtMost":@-1}, @{@"hpAtMost":@101}, @{@"hpAtMost":@40.5},
        @{@"hpAtMost":@"40"}, @{@"groups":@0}, @{@"groups":@4}, @{@"groups":@YES}, @{@"shape":@"square"}, @{@"extra":@1}]) {
        NSMutableDictionary *bad = [settings mutableCopy]; [bad addEntriesFromDictionary:change];
        Check(!PHOrbRecoveryValid(bad), "threshold, group, shape and key validation never silently changes intent");
    }
    NSDictionary *base = RecoveryBase(@[Goal(@"combo",0,5,0)]);
    NSDictionary *plan = PHOrbPlanWithRecovery(base,PHOrbDefaultRecovery(),NULL,YES);
    Check([plan[@"available"] boolValue] && ![plan[@"recoveryActive"] boolValue] && [plan[@"goals"] isEqual:base[@"goals"]],
        "disabled recovery needs no HP data and retains the original conjunction");
    plan = PHOrbPlanWithRecovery(base,settings,NULL,NO);
    Check([plan[@"available"] boolValue] && ![plan[@"recoveryActive"] boolValue] &&
        [plan[@"goals"] isEqual:base[@"goals"]] && [plan[@"recoveryMessage"] containsString:@"嚴格"],
        "strict previews do not silently acquire HP reads or conditional goals");
    PHOrbSnapshot state = RecoveryBoard();
    plan = PHOrbPlanWithRecovery(base,settings,&state,YES);
    Check([plan[@"available"] boolValue] && [plan[@"recoveryActive"] boolValue] &&
        [plan[@"goals"] isEqual:@[Goal(@"combo",0,5,0),Goal(@"match",32,1,3)]] && [plan[@"baseGoals"] isEqual:base[@"goals"]] &&
        [plan[@"warning"] containsString:@"原有提醒"] && [plan[@"warning"] containsString:@"回復量"],
        "inclusive low-HP threshold adds a heart goal while retaining base goals and limitations");
    state.automation.hp = 401; plan = PHOrbPlanWithRecovery(base,settings,&state,YES);
    Check([plan[@"available"] boolValue] && ![plan[@"recoveryActive"] boolValue] && [plan[@"goals"] isEqual:base[@"goals"]],
        "one HP above the threshold retains the original goals");
    for (unsigned invalid = 0; invalid < 5; ++invalid) {
        state = RecoveryBoard();
        if (invalid == 0) state.automation.hpKnown = false;
        if (invalid == 1) state.automation.maximumHP = 0;
        if (invalid == 2) state.automation.hp = 1001;
        if (invalid == 3) state.identity.multiplayer = 1;
        if (invalid == 4) state.identity.entryMode = 7;
        Check(![PHOrbPlanWithRecovery(base,settings,&state,YES)[@"available"] boolValue],
            "unknown HP, inconsistent maximum and multiplayer cannot authorize conditional recovery");
    }
    state = RecoveryBoard(); state.automation.hp = state.automation.maximumHP = INT32_MAX;
    NSMutableDictionary *wide = [settings mutableCopy]; wide[@"hpAtMost"] = @99;
    Check(![PHOrbPlanWithRecovery(base,wide,&state,YES)[@"recoveryActive"] boolValue], "HP products use wide arithmetic at the signed maximum");
    wide[@"hpAtMost"] = @100;
    Check([PHOrbPlanWithRecovery(base,wide,&state,YES)[@"recoveryActive"] boolValue], "100 percent still includes maximum supported full HP");

    NSDictionary *two = @{@"hpAtMost":@40, @"groups":@2, @"shape":@"four"};
    const unsigned widths[] = {6,7,5}, heights[] = {5,6,4};
    for (unsigned size = 0; size < 3; ++size) {
        state = RecoverySizedBoard(widths[size],heights[size],7);
        Check(![PHOrbPlanWithRecovery(base,two,&state,YES)[@"available"] boolValue], "two heart fours require eight real orbs on each supported geometry");
        state.board.types[widths[size] * heights[size] - 1] = 5;
        state.board.flags[widths[size] * heights[size] - 1] = PHOrbFlagLocked;
        plan = PHOrbPlanWithRecovery(base,two,&state,YES);
        Check([plan[@"available"] boolValue] && [plan[@"goals"] containsObject:Goal(@"four",32,2,0)],
            "the final cell and locked heart count without changing ordinary board restrictions");
        state.ordinary = false; state.obstacles = PHOrbObstacleSpinner;
        Check(![PHOrbPlanWithRecovery(base,two,&state,YES)[@"available"] boolValue], "recovery cannot relax an unsupported board or spinner restriction");
    }
    state = RecoveryBoard();
    state.board.unmatchableColors = 32;
    Check(![PHOrbPlanWithRecovery(base,settings,&state,YES)[@"available"] boolValue] &&
        [PHOrbPlanWithRecovery(base,settings,&state,YES)[@"message"] containsString:@"不可消"],
        "many unmatchable hearts cannot satisfy low-HP recovery");
    state = RecoverySizedBoard(6,5,3); state.board.minErase = state.minErase = 4;
    Check(![PHOrbPlanWithRecovery(base,settings,&state,YES)[@"available"] boolValue],
        "recovery inventory respects the native minimum straight run");
    state.board.types[3] = 5;
    Check([PHOrbPlanWithRecovery(base,settings,&state,YES)[@"available"] boolValue],
        "four hearts can satisfy an at-least-three recovery goal under a four-orb minimum");
    state.board.minMatch = 5;
    Check(![PHOrbPlanWithRecovery(base,settings,&state,YES)[@"available"] boolValue],
        "connected-group minimum is also included in recovery inventory");
    state = RecoveryBoard(); state.board.minErase = state.minErase = 5;
    Check(![PHOrbPlanWithRecovery(base,two,&state,YES)[@"available"] boolValue],
        "exact heart fours remain impossible under a five-orb straight-run minimum");
    state.board.minErase = state.minErase = 3; state.board.minMatch = 5;
    Check(![PHOrbPlanWithRecovery(base,two,&state,YES)[@"available"] boolValue],
        "a connected-group minimum above four blocks exact heart fours even with enough hearts");
    state = RecoverySizedBoard(6,5,2); state.board.types[29] = 5;
    state.board.spinnerMask = UINT64_C(1) << 29; state.board.spinnerColors = 33;
    Check(![PHOrbPlanWithRecovery(base,settings,&state,YES)[@"available"] boolValue],
        "one sampled spinner heart cannot complete a guaranteed recovery inventory");
    state.board.spinnerMask |= UINT64_C(1) << 28; state.board.types[28] = 0;
    Check([PHOrbPlanWithRecovery(base,settings,&state,YES)[@"available"] boolValue],
        "two opposite shared-phase spinners can guarantee one heart for inventory planning");
    state.board.spinnerMask = UINT64_C(1) << 29; state.board.flags[29] = PHOrbFlagLocked;
    Check([PHOrbPlanWithRecovery(base,settings,&state,YES)[@"available"] boolValue], "a locked spinner heart stays in the guaranteed inventory");
    state = RecoveryBoard();
    NSArray *six = @[Goal(@"match",32,3,3), Goal(@"combo",0,5,0), Goal(@"colors",31,3,0),
        Goal(@"l",1,1,0), Goal(@"cross",2,1,0), Goal(@"column",4,1,0)];
    base = RecoveryBase(six); plan = PHOrbPlanWithRecovery(base,settings,&state,YES);
    Check([plan[@"available"] boolValue] && [plan[@"goals"] isEqual:six] && [base[@"goals"] isEqual:six],
        "an identical heart goal merges at the stronger group count, even with six existing goals, without mutating settings");
    NSMutableArray *different = [six mutableCopy]; different[0] = Goal(@"match",1,1,3);
    plan = PHOrbPlanWithRecovery(RecoveryBase(different),settings,&state,YES);
    Check(![plan[@"available"] boolValue] && [plan[@"message"] containsString:@"6 項"], "a seventh distinct goal stops instead of dropping a base requirement");
    NSDictionary *unsupported = @{@"available":@NO, @"goals":@[], @"message":@"未知隊長條件", @"unsupported":@[@"unknown"]};
    plan = PHOrbPlanWithRecovery(unsupported,settings,&state,YES);
    Check(![plan[@"available"] boolValue] && [plan[@"message"] isEqual:unsupported[@"message"]] &&
        [plan[@"unsupported"] isEqual:unsupported[@"unsupported"]], "heart recovery never turns unsupported leader conditions into an allowed route");
}
