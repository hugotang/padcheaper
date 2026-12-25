static void ColumnTurnPlanningTests(void) {
    PHOrbSnapshot s=RecoverySizedBoard(6,5,3);
    const uint8_t otherColors[]={0,1,3,4,5};
    for (unsigned y=0;y<5;++y) for (unsigned x=0;x<6;++x)
        s.board.types[6*y+x]=(x==0 || x==2) ? 2 : otherColors[y];
    s.automation.hp=s.automation.maximumHP;
    PHOrbAssistRecoveryState *e=&s.assistRecovery;
    e->valid=e->leaderGoalsKnown=e->heartFourKnown=e->attackAwakeningsKnown=true;
    e->turns=1; e->leaderSignature=88;
    e->leaderGoals.count=1;
    e->leaderGoals.items[0]=(PHOrbGoal){PHOrbGoalPureColumn,4,1,0};
    NSArray *mixed=@[Goal(@"column",4,2,0),Goal(@"pure_column",4,1,0)];
    NSDictionary *plan=PHOrbPlanForTeamTurn(RecoveryBase(@[mixed[0]]),&s,NO);
    Check([plan[@"available"] boolValue] && [plan[@"goals"] isEqual:mixed],
        "one pure wood column and two ordinary wood columns retain both distinct counts");

    NSArray *six=@[mixed[0],Goal(@"match",1,1,3),Goal(@"match",2,1,3),Goal(@"match",8,1,3),
        Goal(@"match",16,1,3),Goal(@"match",32,1,3)];
    plan=PHOrbPlanForTeamTurn(RecoveryBase(six),&s,NO);
    Check([plan[@"available"] boolValue] && [plan[@"teamTurnOriginalGoals"] isEqual:six] &&
        [plan[@"goals"] count]==4 && [plan[@"goals"] containsObject:mixed[0]] && [plan[@"goals"] containsObject:mixed[1]] &&
        [plan[@"goals"] containsObject:Goal(@"colors",27,4,0)] && [plan[@"goals"] containsObject:six[5]],
        "two ordinary wood columns plus one pure retain all five other colors and a separate heart requirement");
    s.automation.hp=500;
    plan=PHOrbPlanForTeamTurn(RecoveryBase([six subarrayWithRange:NSMakeRange(0,5)]),&s,NO);
    Check([plan[@"available"] boolValue] && [plan[@"goals"] count]==4 && [plan[@"goals"] containsObject:six[5]] &&
        [plan[@"goals"] containsObject:Goal(@"colors",27,4,0)],
        "adding the same mandatory heart triple after the leader merge also fits at low HP");
    s.automation.hp=s.automation.maximumHP;

    e->attackAwakeningsKnown=false; // Retain the entire recipe, including single ordinary columns.
    plan=PHOrbPlanForTeamTurn(RecoveryBase(@[Goal(@"pure_column",4,2,0)]),&s,NO);
    Check([plan[@"teamTurnActive"] boolValue] && [plan[@"teamTurnLeaderRequired"] boolValue] &&
        [plan[@"goals"] isEqual:@[Goal(@"pure_column",4,2,0)]],
        "a stronger saved pure column count survives the leader merge");
    e->leaderGoals.items[0].colors=20;
    plan=PHOrbPlanForTeamTurn(RecoveryBase(@[Goal(@"column",4,1,0)]),&s,NO);
    Check([plan[@"goals"] isEqual:@[Goal(@"column",4,1,0),Goal(@"pure_column",20,1,0)]],
        "a wood-or-dark pure column cannot discharge a wood-only ordinary column");

    e->leaderGoals.count=2;
    for (unsigned first=0;first<2;++first) {
        e->leaderGoals.items[first]=(PHOrbGoal){PHOrbGoalMatch,20,1,5};
        e->leaderGoals.items[1-first]=(PHOrbGoal){PHOrbGoalPureColumn,4,1,0};
        plan=PHOrbPlanForTeamTurn(RecoveryBase(six),&s,NO);
        Check([plan[@"available"] boolValue] && [plan[@"goals"] count]==5 && [plan[@"goals"] containsObject:mixed[1]] &&
            [plan[@"goals"] containsObject:Goal(@"match",20,1,5)] && [plan[@"goals"] containsObject:Goal(@"colors",27,4,0)],
            "a leader five-link before or after its pure column keeps the same required colors");
    }
    e->leaderGoals.items[0]=(PHOrbGoal){PHOrbGoalPureColumn,1,1,0};
    e->leaderGoals.items[1]=(PHOrbGoal){PHOrbGoalPureColumn,4,1,0};
    NSArray *pair=@[Goal(@"column",31,2,0),Goal(@"match",2,1,3),Goal(@"match",8,1,3),
        Goal(@"match",16,1,3),Goal(@"match",32,1,3)];
    plan=PHOrbPlanForTeamTurn(RecoveryBase(pair),&s,NO);
    Check([plan[@"available"] boolValue] && [plan[@"goals"] count]==6 && ![plan[@"goals"] containsObject:pair[0]] &&
        [plan[@"goals"] containsObject:Goal(@"pure_column",1,1,0)] && [plan[@"goals"] containsObject:mixed[1]],
        "the fire and wood columns of leader 14381 jointly cover two attack-color columns");
    e->leaderGoals.items[0].colors=3;
    e->leaderGoals.items[1].colors=5;
    plan=PHOrbPlanForTeamTurn(RecoveryBase(@[pair[0]]),&s,NO);
    Check([plan[@"goals"] count]==3 && [plan[@"goals"] containsObject:pair[0]],
        "fire-or-water and fire-or-wood can share a fire column, so they cannot guarantee two groups");

    NSArray *full=@[Goal(@"column",31,2,0),Goal(@"pure_column",4,1,0),Goal(@"match",1,1,4),
        Goal(@"match",2,1,4),Goal(@"match",8,1,4),Goal(@"match",16,1,4)];
    NSDictionary *saved=RecoveryBase(full);
    e->leaderGoals.items[0]=(PHOrbGoal){PHOrbGoalMatch,32,1,3};
    e->leaderGoals.items[1]=(PHOrbGoal){PHOrbGoalPureColumn,4,2,0};
    for (NSDictionary *merged in @[PHOrbPlanForTeamTurn(saved,&s,YES),PHOrbPlanForAssistRecoveryTurn(saved,&s)]) {
        Check([merged[@"available"] boolValue] && [merged[@"goals"] count]==6 &&
            [merged[@"goals"] containsObject:Goal(@"pure_column",4,2,0)] &&
            [merged[@"goals"] containsObject:Goal(@"match",32,1,3)] && ![merged[@"goals"] containsObject:full[0]] &&
            [saved[@"goals"] isEqual:full],
            "a later two-column leader clause frees a slot for hearts before checking the goal limit");
    }
    e->leaderGoals.items[1].count=1;
    plan=PHOrbPlanForTeamTurn(saved,&s,YES);
    Check(![plan[@"available"] boolValue] && [plan[@"teamTurnGoalLimit"] boolValue],
        "four-links cannot be packed into an all-colors goal to fit a genuine seventh clause");
}

static void TeamTurnPlanningTests(void) {
    ColumnTurnPlanningTests();
    PHOrbSnapshot s=RecoverySizedBoard(6,5,0);
    s.automation.hp=500; s.automation.maximumHP=1000;
    PHOrbAssistRecoveryState *e=&s.assistRecovery;
    e->valid=e->heartFourKnown=e->leaderGoalsKnown=e->attackAwakeningsKnown=true;
    e->leaderSignature=88; e->heartFourProviders=2;
    e->leaderGoals.count=1; e->leaderGoals.items[0]=(PHOrbGoal){PHOrbGoalMatch,3,1,3};
    e->healing=(PHOrbHealingState){1000,1500,91,true};
    NSDictionary *base=RecoveryBase(@[Goal(@"four",1,1,0),Goal(@"column",2,1,0),Goal(@"square",4,1,0)]);
    NSDictionary *p=PHOrbPlanForTeamTurn(base,&s,NO);
    for (NSString *tier in @[@"recipe",@"leader-attack",@"shield",@"unshielded-attack"]) {
        PHOrbSnapshot manual=s; manual.automation.hp=manual.automation.maximumHP;
        PHOrbAssistRecoveryState *proof=&manual.assistRecovery;
        proof->leaderAttackFloorKnown=proof->leaderShieldKnown=proof->leaderAttackGoalsKnown=true;
        proof->leaderGoals.count=1; proof->leaderGoals.items[0]=(PHOrbGoal){PHOrbGoalMatch,1,1,3};
        proof->leaderShieldGoals=proof->leaderAttackGoals=proof->leaderGoals;
        manual.enemyTurn.known=true; manual.enemyTurn.enemies=1; manual.enemyTurn.damageUpper=1;
        NSArray *squares=@[Goal(@"square",2,2,0),Goal(@"square",1,1,0)];
        NSMutableDictionary *request=[RecoveryBase(squares) mutableCopy];
        request[@"teamTurnTier"]=tier; request[@"teamTurnPreserveRequiredGoals"]=@YES;
        NSDictionary *retained=PHOrbPlanForTeamTurn(request,&manual,NO);
        Check([retained[@"available"] boolValue] && [retained[@"teamTurnOriginalGoals"] isEqual:squares] &&
            [retained[@"goals"] containsObject:squares[0]] && [retained[@"goals"] containsObject:squares[1]],
            "every smart manual tier retains two water squares and one fire square alongside native leader goals");
    }
    PHOrbSnapshot waiting=s;
    waiting.identity.entryMode=1; waiting.automation.statusKnown=true;
    waiting.assistRecovery.leaderShieldKnown=true;
    waiting.assistRecovery.leaderShieldGoals.count=1;
    waiting.assistRecovery.leaderShieldGoals.items[0]=(PHOrbGoal){PHOrbGoalMatch,2,1,3};
    NSDictionary *wait=PHOrbPlanForSkillCooldown(base,&waiting);
    Check([wait[@"available"] boolValue] && [wait[@"skillCooldownWait"] boolValue] &&
        [wait[@"goals"] isEqual:@[Goal(@"match",2,1,3),Goal(@"match",32,1,3)]] &&
        [wait[@"teamTurnNeedsFirstHearts"] boolValue] && [wait[@"teamTurnOriginalGoals"] isEqual:base[@"goals"]],
        "cooldown waiting replaces the attack recipe with current shield and mandatory first-wave healing");
    for (unsigned i=0;i<8;++i) waiting.board.types[i]=5;
    NSDictionary *strictWait=PHOrbPlanWithRecovery(wait,@{@"hpAtMost":@60,@"groups":@2,@"shape":@"four"},&waiting,YES);
    Check([strictWait[@"available"] boolValue] && [strictWait[@"goals"] containsObject:Goal(@"four",32,2,0)],
        "cooldown waiting preserves the user's stricter low-HP rule");
    for (unsigned scenario=0;scenario<4;++scenario) {
        PHOrbSnapshot invalid=waiting;
        if (scenario==0) invalid.automation.hpKnown=false;
        if (scenario==1) invalid.assistRecovery.leaderShieldKnown=false;
        if (scenario==2) invalid.assistRecovery.leaderShieldUnavailable=true;
        if (scenario==3) invalid.multiplayer.kind=PHOrbMultiplayerFour;
        Check(![PHOrbPlanForSkillCooldown(base,&invalid)[@"available"] boolValue],
            "cooldown waiting rejects missing HP/shield evidence and multiplayer");
    }
    Check([p[@"teamTurnActive"] boolValue] && [p[@"goals"] containsObject:Goal(@"match",3,1,3)] &&
        [p[@"goals"] containsObject:Goal(@"four",32,1,0)] && [p[@"goals"] containsObject:Goal(@"square",4,1,0)] &&
        ![p[@"goals"] containsObject:Goal(@"column",2,1,0)] && [p[@"teamTurnOriginalGoals"] isEqual:base[@"goals"]],
        "all templates can keep a true OR leader and hard square while making simple output shapes optional");
    NSDictionary *h=PHOrbPlanWithHealingPreference(p,&s,YES);
    Check([h[@"healingPreferenceActive"] boolValue] && [h[@"healingTarget"] isEqual:@500] &&
        [h[@"goals"] isEqual:p[@"goals"]] && ![h[@"healingSurvivalAuthorized"] boolValue],
        "numeric healing preference preserves every assembled requirement");
    PHOrbSnapshot competitive=s; competitive.multiplayer.kind=PHOrbMultiplayerFour;
    NSDictionary *strictFour=PHOrbPlanWithHealingPreference(base,&competitive,NO);
    Check([strictFour[@"goalPriorityOrder"] isEqual:@[@"release-hazards",@"all-required-goals",@"avoid-extra-damage",@"combo-and-route"]] &&
        [strictFour[@"goals"] isEqual:base[@"goals"]] && ![strictFour[@"healingPreferenceActive"] boolValue] &&
        [strictFour[@"healingEstimateReason"] isEqual:@"four-player-no-solo-healing"],
        "strict 4P diagnostics do not claim optional member output or solo healing is active");
    e->leaderGoals.count=2; e->leaderGoals.items[0]=(PHOrbGoal){PHOrbGoalMatch,1,1,3};
    e->leaderGoals.items[1]=(PHOrbGoal){PHOrbGoalMatch,2,1,3};
    s.board.unmatchableColors=50; s.unmatchableKnown=true; s.unmatchableTurns=3;
    s.unmatchableRecovery.valid=true; s.unmatchableRecovery.turns=3;
    s.unmatchableRecovery.providers[0]=1; s.unmatchableRecovery.perColor[0]=3;
    p=PHOrbPlanForUnmatchableTurn(PHOrbPlanForTeamTurn(base,&s,YES),&s,1);
    Check([p[@"goals"] containsObject:Goal(@"match",1,1,3)] && [p[@"goals"] containsObject:Goal(@"match",2,1,3)] &&
        [p[@"goals"] containsObject:Goal(@"four",1,1,0)] && [p[@"teamTurnRecovery"] boolValue],
        "fire latent recovery does not erase the paired leader's water requirement or recovered-heart goal");
    Check(![PHOrbPlanWithHealingPreference(p,&s,YES)[@"healingPreferenceActive"] boolValue],
        "blocked hearts never receive a first-wave healing estimate");
    PHOrbSnapshot simultaneous=s;
    simultaneous.assistRecovery.turns=3;
    simultaneous.assistRecovery.providers[3]=1; simultaneous.assistRecovery.perColor[3]=3;
    NSDictionary *combined=PHOrbPlanForAssistRecoveryTurn(p,&simultaneous);
    Check([combined[@"goals"] isEqual:p[@"goals"]] && ![combined[@"assistRecoveryLeaderReduced"] boolValue] &&
        [combined[@"goals"] containsObject:Goal(@"four",1,1,0)],
        "assist simplification preserves an already mandatory latent four, leader and heart goals");
    combined=PHOrbPlanWithAssistRecovery(combined,YES,&simultaneous,YES);
    Check(![combined[@"available"] boolValue] &&
        [combined[@"assistRecoveryBlocker"] isEqual:@"simultaneous-unmatchable-recovery"] &&
        [combined[@"goals"] isEqual:p[@"goals"]],
        "simultaneous assist and unmatchable latent recovery stops explicitly with the complete requirements retained");
    for (unsigned i=0;i<4;++i) s.board.types[i]=5;
    NSDictionary *low=@{@"hpAtMost":@60,@"groups":@1,@"shape":@"four"};
    Check([PHOrbPlanWithRecovery(p,low,&s,YES)[@"available"] boolValue] &&
        ![PHOrbPlanWithRecovery(base,low,&s,YES)[@"available"] boolValue],
        "explicit low-HP recovery allows later blocked hearts only with a validated latent plan");
    s.board.types[0]=0;
    Check(![PHOrbPlanWithRecovery(p,low,&s,YES)[@"available"] boolValue],
        "latent clear cannot create missing heart inventory or borrow future skyfall");
    s.unmatchableRecovery.perColor[0]=2;
    Check(![PHOrbPlanForUnmatchableTurn(base,&s,1)[@"unmatchableRecoveryActive"] boolValue],
        "a provider covering only part of the effect cannot authorize recovered goals");
    s.board.unmatchableColors=0;
    for (unsigned fault=0;fault<5;++fault) {
        PHOrbSnapshot changed=s; NSMutableDictionary *fixed=[base mutableCopy];
        if (!fault) fixed[@"assistRecoveryKeepGoals"]=@YES;
        if (fault==1) changed.assistRecovery.leaderGoalsKnown=false;
        if (fault==2) changed.assistRecovery.attackAwakeningsKnown=false;
        if (fault==3) changed.multiplayer.kind=PHOrbMultiplayerThreeSolo;
        if (fault==4) changed.automation.hpKnown=false;
        NSDictionary *retained=PHOrbPlanForTeamTurn(fixed,&changed,YES);
        for (NSDictionary *goal in base[@"goals"]) Check([retained[@"goals"] containsObject:goal],
            "fixed contracts, unknown providers/leaders/HP and multiplayer never weaken saved goals");
        Check(![retained[@"teamTurnLeaderReduced"] boolValue],"unknown or fixed clauses never claim reduced leader goals");
        if (fault<3) Check([retained[@"goals"] containsObject:Goal(@"four",32,1,0)],
            "compatible fixed and unknown-leader recipes still add effective heart-four healing");
        else if (fault==4) Check([retained[@"teamTurnLeaderRequired"] boolValue] &&
            [retained[@"goals"] containsObject:Goal(@"match",1,1,3)] && [retained[@"goals"] containsObject:Goal(@"match",2,1,3)] &&
            ![retained[@"goals"] containsObject:Goal(@"four",32,1,0)],
            "unknown HP keeps the saved recipe and known activation colours without inferring a healing requirement");
        else Check([retained[@"goals"] isEqual:base[@"goals"]],"multiplayer retains the exact recipe");
    }
    NSMutableDictionary *fixed=[RecoveryBase(@[Goal(@"colors",63,6,0)]) mutableCopy];
    fixed[@"assistRecoveryKeepGoals"]=@YES; fixed[@"assistRecoveryHeartPolicy"]=@"match";
    p=PHOrbPlanForTeamTurn(fixed,&s,YES);
    Check([p[@"goals"] isEqual:@[Goal(@"colors",63,6,0),Goal(@"match",32,1,3)]],
        "fixed stall healing uses a plain heart group even when a heart-four provider exists and assist void is absent");
    fixed[@"assistRecoveryHeartPolicy"]=@"keep";
    Check([PHOrbPlanForTeamTurn(fixed,&s,YES)[@"goals"] isEqual:fixed[@"goals"]],
        "strict one-combo and L-only policies never acquire an extra healing group");
    PHOrbSnapshot noProof=s; noProof.assistRecovery.leaderGoalsKnown=false;
    noProof.assistRecovery.heartFourProviders=0; noProof.assistRecovery.healing=(PHOrbHealingState){0};
    p=PHOrbPlanForTeamTurn(base,&noProof,NO);
    Check([p[@"goals"] containsObject:Goal(@"match",32,1,3)] && ![p[@"teamTurnLeaderReduced"] boolValue],
        "unknown leader and numeric RCV do not suppress additive ordinary heart healing");
    PHOrbSnapshot partial=s;
    partial.assistRecovery.leaderGoalsKnown=false; partial.assistRecovery.leaderGoalsPartial=true;
    partial.assistRecovery.leaderGoals.count=1;
    partial.assistRecovery.leaderGoals.items[0]=(PHOrbGoal){PHOrbGoalMatch,16,2,3};
    partial.assistRecovery.leaderMinimumSkillUses=3; partial.automation.skillUses=2;
    partial.assistRecovery.turns=3;
    NSDictionary *partialPlan=PHOrbPlanForTeamTurn(base,&partial,YES);
    NSDictionary *partialAssist=PHOrbPlanForAssistRecoveryTurn(partialPlan,&partial);
    for (NSDictionary *retained in @[partialPlan,partialAssist]) {
        for (NSDictionary *goal in base[@"goals"]) Check([retained[@"goals"] containsObject:goal],"partial leaders keep all explicit goals");
        Check([retained[@"goals"] containsObject:Goal(@"match",16,2,3)] && [retained[@"goals"] containsObject:Goal(@"four",32,1,0)] &&
            [retained[@"teamTurnLeaderPartial"] boolValue] && [retained[@"teamTurnObservedSkillUses"] isEqual:@2] &&
            [retained[@"teamTurnLeaderSkillUsesRequired"] isEqual:@3] && ![retained[@"teamTurnLeaderReduced"] boolValue] &&
            ![retained[@"assistRecoveryLeaderReduced"] boolValue],"the proven dark shield and injured healing survive an unmet attack condition");
    }
    partial.assistRecovery.leaderGoalOverflow=true;
    Check(![PHOrbPlanForTeamTurn(base,&partial,NO)[@"available"] boolValue] &&
        ![PHOrbPlanForAssistRecoveryTurn(base,&partial)[@"available"] boolValue],
        "an excess of known leader conditions cannot publish a truncated route");
    partial.assistRecovery.leaderGoalOverflow=false; partial.assistRecovery.leaderMinimumSkillUses=0;
    partial.assistRecovery.leaderMinimumTotalCombo=15;
    partial.assistRecovery.leaderGoals.items[0]=(PHOrbGoal){PHOrbGoalMatch,20,1,5};
    NSArray *columns=@[Goal(@"pure_column",4,1,0),Goal(@"pure_column",16,2,0),Goal(@"four",32,1,0),Goal(@"match",4,1,5)];
    partialPlan=PHOrbPlanForTeamTurn(RecoveryBase(columns),&partial,NO);
    Check([partialPlan[@"goals"] isEqual:columns] && [partialPlan[@"teamTurnLeaderMinimumCombo"] isEqual:@15],
        "Maomao's saved wood five covers wood-or-dark five and leaves room for total Combo and a recovery L");
    partial.assistRecovery.leaderGoals.items[0].colors=16;
    partialPlan=PHOrbPlanForTeamTurn(RecoveryBase(columns),&partial,NO);
    Check([partialPlan[@"goals"] containsObject:Goal(@"match",16,1,5)],"wood five cannot discharge a dark-only link condition");
    PHOrbSnapshot defense=s; defense.assistRecovery.attackAwakeningsKnown=false;
    defense.assistRecovery.leaderGoals.count=2;
    defense.assistRecovery.leaderGoals.items[0]=(PHOrbGoal){PHOrbGoalMatch,1,1,3};
    defense.assistRecovery.leaderGoals.items[1]=(PHOrbGoal){PHOrbGoalMatch,2,1,3};
    defense.assistRecovery.turns=3;
    NSDictionary *recipe=RecoveryBase(@[Goal(@"four",1,1,0)]);
    for (unsigned full=0;full<2;++full) {
        if (full) defense.automation.hp=defense.automation.maximumHP;
        NSDictionary *required=PHOrbPlanForTeamTurn(recipe,&defense,YES);
        NSDictionary *assisted=PHOrbPlanForAssistRecoveryTurn(required,&defense);
        Check([required[@"teamTurnLeaderRequired"] boolValue] && ![required[@"teamTurnLeaderReduced"] boolValue] &&
            [assisted[@"assistRecoveryLeaderRequired"] boolValue] && ![assisted[@"assistRecoveryLeaderReduced"] boolValue] &&
            [assisted[@"goals"] containsObject:Goal(@"match",2,1,3)] &&
            [assisted[@"goals"] containsObject:Goal(@"four",1,1,0)] &&
            [assisted[@"goals"] containsObject:Goal(@"match",1,1,3)],
            "both proved leader activation colours and the saved attack recipe survive an incomplete awakening read at either HP");
    }
    defense.assistRecovery.attackAwakeningsKnown=true;
    defense.assistRecovery.leaderGoals.count=3;
    defense.assistRecovery.leaderGoals.items[2]=(PHOrbGoal){PHOrbGoalRow,4,1,0};
    NSDictionary *rowRecipe=RecoveryBase(@[Goal(@"row",4,1,0),Goal(@"column",2,1,0)]);
    p=PHOrbPlanForTeamTurn(rowRecipe,&defense,YES);
    NSArray *assistGoals=PHOrbPlanForAssistRecoveryTurn(p,&defense)[@"goals"];
    Check([assistGoals containsObject:Goal(@"row",4,1,0)] &&
        [assistGoals containsObject:Goal(@"match",1,1,3)] && [assistGoals containsObject:Goal(@"match",2,1,3)] &&
        ![p[@"goals"] containsObject:Goal(@"column",2,1,0)],
        "a second assist pass reinstates the required leader row alongside the two activation colours");
    defense.assistRecovery.leaderGoalsKnown=false;
    p=PHOrbPlanForTeamTurn(rowRecipe,&defense,YES);
    Check([p[@"teamTurnRecovery"] boolValue] && [p[@"goals"] isEqual:rowRecipe[@"goals"]] &&
        ![p[@"teamTurnLeaderReduced"] boolValue],
        "at full HP an unresolved leader keeps the saved recipe while known attack awakenings can still rank recovery");
    fixed[@"goals"]=@[Goal(@"square",1,1,0),Goal(@"square",2,1,0),Goal(@"square",4,1,0),
        Goal(@"cross",8,1,0),Goal(@"cross",16,1,0),Goal(@"exact",1,1,5)];
    fixed[@"assistRecoveryHeartPolicy"]=@"auto";
    Check(![PHOrbPlanForTeamTurn(fixed,&s,YES)[@"available"] boolValue],
        "a full hard-goal set reports the new healing conflict instead of silently omitting required recovery");
    s.automation.hp=1000;
    Check(![PHOrbPlanWithHealingPreference(base,&s,YES)[@"healingPreferenceActive"] boolValue],"full HP has no numeric recovery target");
    e->leaderGoals.count=1; e->leaderGoals.items[0]=(PHOrbGoal){PHOrbGoalFour,32,1,0};
    Check([PHOrbPlanForTeamTurn(base,&s,NO)[@"goals"] containsObject:Goal(@"four",32,1,0)],
        "leader-required hearts remain mandatory at full HP");

    // The shared injured-heart goal and an explicit low-HP policy form one
    // conjunction; neither becomes the user's saved editable recipe.
    PHOrbSnapshot injured=RecoveryBoard(); injured.assistRecovery.valid=true;
    NSDictionary *empty=RecoveryBase(@[]);
    NSDictionary *common=PHOrbPlanForTeamTurn(empty,&injured,NO);
    for (unsigned groups=1;groups<=2;++groups) {
        NSDictionary *policy=@{@"hpAtMost":@40,@"groups":@(groups),@"shape":@"match"};
        NSDictionary *merged=PHOrbPlanWithRecovery(common,policy,&injured,YES);
        Check([merged[@"available"] boolValue] && [merged[@"goals"] isEqual:@[Goal(@"match",32,groups,3)]] &&
            [merged[@"baseGoals"] isEqual:@[]] && [empty[@"goals"] isEqual:@[]],
            "shared and explicit heart counts merge without persisting a conditional goal into the editable recipe");
    }
    NSDictionary *fourPolicy=@{@"hpAtMost":@40,@"groups":@1,@"shape":@"four"};
    NSDictionary *merged=PHOrbPlanWithRecovery(common,fourPolicy,&injured,YES);
    Check([merged[@"available"] boolValue] && [merged[@"goals"] isEqual:@[Goal(@"four",32,1,0)]] &&
        [merged[@"baseGoals"] isEqual:@[]],"explicit heart four replaces a fully covered shared ordinary match");
    NSDictionary *twoMatches=RecoveryBase(@[Goal(@"match",32,2,3)]);
    merged=PHOrbPlanWithRecovery(twoMatches,fourPolicy,&injured,YES);
    Check([merged[@"goals"] isEqual:@[Goal(@"match",32,2,3),Goal(@"four",32,1,0)]],
        "one four never drops a stronger two-group heart requirement");
    NSDictionary *longMatch=RecoveryBase(@[Goal(@"match",32,1,5)]);
    Check([PHOrbPlanWithRecovery(longMatch,fourPolicy,&injured,YES)[@"goals"] count]==2,
        "a four never replaces a longer heart-match requirement");
    NSDictionary *oneFour=RecoveryBase(@[Goal(@"four",32,1,0)]);
    NSDictionary *matchPolicy=@{@"hpAtMost":@40,@"groups":@1,@"shape":@"match"};
    Check([PHOrbPlanWithRecovery(oneFour,matchPolicy,&injured,YES)[@"goals"] isEqual:oneFour[@"goals"]],
        "an existing heart four already covers a single ordinary low-HP heart group");
}
