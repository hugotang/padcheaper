// Bounded equal-colour swap: these cases exercise planning and receipts,
// independently of finding a difficult path. No guest code is executed.
static PHOrbSession *TeamOnceSession(FakeOrbEngine *engine, NSDictionary *settings, bool smart=true) {
    auto session=[[PHOrbSession alloc] initWithEngine:engine];
    Check([session configureSettings:settings],"one-shot team settings accepted");
    NSMutableDictionary *library=[PHOrbDefaultProfiles() mutableCopy]; library[@"onceSmartPlanning"]=@(smart);
    Check([session configureProfiles:library],"one-shot mode saved without activating a profile");
    Check([session.snapshot[@"onceReadiness"][@"source"] isEqual:smart ? @"smart" : @"panel"],
        "one-shot diagnostics expose the selected public source without a runtime-only profile snapshot");
    Tick(session,engine,Frame()); [session queueOnce]; return session;
}
static void CommonTeamBoard(FixedTestEngine *e, bool blocked) {
    const uint8_t cells[]={1,1,1,1,2,3, 4,4,4,4,3,2, 5,5,5,5,2,3,
        2,3,2,3,2,3, 0,0,0,0,3,2};
    auto &s=e->live; auto &b=s.board;
    std::copy(std::begin(cells),std::end(cells),b.types);
    b.fixedStart=25; b.tapeMask=((UINT64_C(1)<<30)-1)&~(UINT64_C(3)<<24);
    for (unsigned i=0;i<30;++i) b.flags[i]=(b.tapeMask&(UINT64_C(1)<<i)) ? PHOrbFlagTape : 0;
    b.unmatchableColors=blocked ? 50 : 0; s.unmatchableTurns=blocked ? 3 : 0;
    s.automation.hp=500;
    auto &a=s.assistRecovery; a={};
    a.valid=a.leaderGoalsKnown=a.heartFourKnown=a.attackAwakeningsKnown=true;
    a.leaderSignature=77; a.heartFourProviders=2; a.attackFour[0]=2; a.attackFour[1]=7; a.attackColumn[1]=1;
    a.leaderGoals.count=2; a.leaderGoals.items[0]={PHOrbGoalMatch,1,1,3};
    a.leaderGoals.items[1]={PHOrbGoalMatch,2,1,3};
    a.healing={100,150,88,true};
    auto &r=s.unmatchableRecovery; r={}; r.valid=true; r.turns=s.unmatchableTurns;
    r.providers[0]=1; r.perColor[0]=3; r.colors[0]=3; r.awakenings[0]=3; r.latents[0]=1;
    r.numbers[0]=s.automation.members[0].number;
}
static NSMutableDictionary *CommonRescueRule() {
    NSMutableDictionary *r=[PHOrbDefaultSkillRule() mutableCopy];
    // Existing templates commonly leave skill=0: use the current body skill.
    r[@"required"]=@YES; r[@"source"]=@"body"; r[@"skill"]=@0;
    r[@"obstacle"]=@"unmatchable"; r[@"unmatchableColors"]=@63;
    r[@"intervalMode"]=@"accepted"; r[@"group"]=@3;
    return r;
}
static NSDictionary *CommonTurnSettings(NSArray *rules=@[]) {
    NSMutableDictionary *settings=[AssistSettings(NO,@[@{@"kind":@"four",@"colors":@1,@"count":@1,@"length":@0},
        @{@"kind":@"column",@"colors":@2,@"count":@1,@"length":@0}],rules) mutableCopy];
    settings[@"recovery"]=@{@"hpAtMost":@60,@"groups":@1,@"shape":@"four"};
    return settings;
}
static void TeamAttackAndShieldSessionTests() {
    // The recipe needs fire, which neither the board nor the spinner can
    // supply. Only the second board has a usable two-heart exchange entry.
    for (bool usable : {false,true}) {
        auto engine = MultiFishingSessionEngine(true);
        if (!usable) engine->live.board.spinnerMask &= ~(UINT64_C(1) << 14);
        auto &leader = engine->live.assistRecovery;
        leader.leaderSignature = 77;
        leader.leaderGoalsKnown = leader.leaderAttackFloorKnown = true;
        leader.leaderGoals.count = 1;
        leader.leaderGoals.items[0] = usable ? PHOrbGoal{PHOrbGoalFour,32,1,0} : PHOrbGoal{PHOrbGoalMatch,4,1,3};
        NSArray *recipe = @[@{@"kind":@"match",@"colors":@1,@"count":@1,@"length":@3}];
        NSMutableDictionary *settings = [AssistSettings(NO,recipe) mutableCopy];
        settings[@"diagonal"] = @YES; settings[@"quality"] = @"thorough";
        auto session = AssistSession(engine,settings);
        Check(UntilPhase(session,engine,@"arming"),"a spinner shortage hands the same solo turn to the leader tier");
        NSDictionary *failed = session.snapshot[@"lastFailedSearch"], *trace = session.snapshot[@"searchTrace"];
        NSDictionary *before = failed[@"stageTiming"], *after = trace[@"stageTiming"];
        Check([failed[@"turnObjectives"][@"teamTurnTier"] isEqual:@"recipe"] &&
            [before[@"fallbackReservedMS"] isEqual:@(usable ? 400 : 0)] && [before[@"tierBudgetMS"] isEqual:@(usable ? 2400 : 2800)] &&
            [after[@"supplementBeforeMS"] isEqual:before[@"supplementAfterMS"]] && [trace[@"ordinaryStageBudgetMS"] isEqual:@800] &&
            [trace[@"turnObjectives"][@"teamTurnTier"] isEqual:@"leader-attack"] &&
            [trace[@"turnObjectives"][@"teamTurnOriginalGoals"] isEqual:recipe] &&
            [trace[@"fishingExchanges"] count] == (usable ? 2u : 0u) && !engine->stages,
            "only usable entries reserve fallback time, and the leader search retains its base and the original recipe");
        [session queueStop:@"spinner budget fixture complete"];
    }
    for (NSString *profileName in @[@"team-plan.json",@"team-plan-heart-l.json"]) {
        NSDictionary *profile=UryuStartupProfile(profileName);
        if (!profile) continue;
        for (unsigned example=0;example<5;++example) {
            auto e=[FixedTestEngine new]; CommonTeamBoard(e,false);
            auto &s=e->live; auto &b=s.board; auto &leader=s.assistRecovery;
            leader.leaderShieldKnown=leader.leaderAttackFloorKnown=true;
            leader.leaderShieldGoals.count=2;
            leader.leaderShieldGoals.items[0]={PHOrbGoalMatch,8,1,3};
            leader.leaderShieldGoals.items[1]={PHOrbGoalMatch,32,1,3};
            leader.leaderGoals=leader.leaderShieldGoals;
            leader.leaderGoals.items[leader.leaderGoals.count++]={PHOrbGoalT,8,1,0};
            unsigned start=4,end=3;
            if (example<2) {
                for (unsigned i=0;i<30;++i) b.types[i]=uint8_t((i%6+2*(i/6))%3);
                for (unsigned i : {0u,1u,2u,7u,13u}) b.types[i]=3;
                for (unsigned i : {24u,25u,26u}) b.types[i]=5;
                if (example==0) {
                    s.automation.hp=s.automation.maximumHP;
                    if ([profileName isEqual:@"team-plan-heart-l.json"]) b.types[12]=b.types[18]=5;
                    else b.types[27]=5;
                }
            } else {
                std::fill_n(b.types,30,3); b.types[0]=b.types[8]=5;
                if (example!=3) b.types[1]=5; // One swap joins three hearts on the 27-light board.
                start=8; end=2;
                s.enemyCombo.turns[0]=3; s.enemyCombo.thresholds[0]=5;
                s.automation.enemyEffects=PHOrbEnemyComboAbsorb;
            }
            auto &bonus=s.enemyCombo.bonus;
            bonus.valid=true; bonus.count=2; bonus.attackColors=bonus.awakeningColors[4]=8;
            bonus.effects[0]={16,2,PHOrbComboAwakenings,0,1,{}};
            bonus.effects[1]={1,4,PHOrbComboGroups,1,2,{3,5,255,255,255}};
            b.fixedStart=uint8_t(start+1);
            b.tapeMask=((UINT64_C(1)<<30)-1) & ~((UINT64_C(1)<<start)|(UINT64_C(1)<<end));
            for (unsigned i=0;i<30;++i) b.flags[i]=(b.tapeMask&(UINT64_C(1)<<i)) ? PHOrbFlagTape : 0;
            Check(PHOrbCanStartAt(&b,start),"the Uryu fixture starts on an unlocked cell");
            NSMutableDictionary *settings=[profile[@"settings"] mutableCopy];
            settings[@"rules"]=@[]; // Board after the skill phase.
            if (example==4) settings[@"recovery"]=@{@"hpAtMost":@60,@"shape":@"four",@"groups":@1};
            auto session=AssistSession(e,settings);
            const bool solved=example<3;
            bool reached=UntilPhase(session,e,solved ? @"turnWaiting" : @"stopped");
            NSDictionary *trace=session.snapshot[@"searchTrace"], *objectives=trace[@"turnObjectives"];
            NSString *tier=example==0 ? @"recipe" : example==1 ? @"leader-attack" : @"shield";
            if (!reached || ![objectives[@"teamTurnTier"] isEqual:tier])
                std::fprintf(stderr,"Team fallback %s board=%u phase=%s tier=%s reason=%s\n",profileName.UTF8String,example,
                    [session.snapshot[@"phase"] UTF8String],[[objectives[@"teamTurnTier"] description] UTF8String],
                    [[trace[@"reason"] description] UTF8String]);
            Check(reached && e->releases==unsigned(solved) && [objectives[@"teamTurnTier"] isEqual:tier] &&
                [objectives[@"teamTurnOriginalGoals"] isEqual:settings[@"goals"]] && [session.snapshot[@"autoTurn"] unsignedIntValue]<=1,
                "both real Uryu recipes prefer attack, keep a possible T with three hearts, defend with 27 light or stop at two hearts");
            if (example==2) Check([trace[@"enemyCountermeasure"][@"bonusSources"] isEqual:@[@0,@4,@0,@0]] &&
                [trace[@"evaluation"][@"firstWaveCombos"] isEqual:@2] && [trace[@"evaluation"][@"goalsMet"] boolValue],
                "shield consumes light and three hearts in the same wave and only credits the helper's four Combo");
            if (!solved) Check(!e->stages,"no input is staged when the shield or explicit low-HP requirement fails");
            [session queueStop:@"team fallback fixture complete"];
        }
    }
    // An unrelated custom team with a Combo-only shield. The saved target
    // exceeds the planner limit, so the attack can fail before a solver runs.
    auto e=[FixedTestEngine new]; CommonTeamBoard(e,false);
    auto &leader=e->live.assistRecovery;
    leader.leaderGoals={}; leader.leaderShieldKnown=leader.leaderAttackFloorKnown=true;
    leader.leaderMinimumTotalCombo=16; leader.leaderShieldMinimumCombo=2;
    e->live.enemyCombo.bonus.valid=true;
    NSMutableDictionary *settings=[AssistSettings(NO) mutableCopy]; settings[@"minimumTotalCombo"]=@20;
    auto session=AssistSession(e,settings);
    Check(UntilPhase(session,e,@"turnWaiting") && e->releases==1 &&
        [session.snapshot[@"minimumTotalCombo"] isEqual:@20] && [session.snapshot[@"searchTrace"][@"totalCombo"][@"target"] isEqual:@2] &&
        [session.snapshot[@"goalPlan"][@"teamTurnTier"] isEqual:@"shield"],"Combo-only shield retries planning blockers on an unrelated team");
    [session queueStop:@"custom shield fixture complete"];
}
static void EnemyTurnDecisionSessionTests() {
    // From cell 14 one can swap with 8 to preserve a light T, or with
    // 15 to complete the shield triple at 12..14 and break the T.
    for (bool smartOnce : {false,true}) for (unsigned example=0;example<12;++example) {
        auto e=[FixedTestEngine new]; CommonTeamBoard(e,false);
        auto &s=e->live; auto &b=s.board; auto &leader=s.assistRecovery;
        const bool healExample=example==3 || example==4;
        for (unsigned i=0;i<30;++i) b.types[i]=uint8_t((i%6+2*(i/6))%3);
        for (unsigned i : {1u,2u,3u,8u,14u}) b.types[i]=3;
        for (unsigned i : {12u,13u,15u}) b.types[i]=healExample ? 4 : 5;
        if (healExample) for (unsigned i : {24u,25u,26u}) b.types[i]=5;
        b.fixedStart=15;
        b.tapeMask=((UINT64_C(1)<<30)-1) & ~((UINT64_C(1)<<8)|(UINT64_C(1)<<14)|(UINT64_C(1)<<15));
        for (unsigned i=0;i<30;++i) b.flags[i]=(b.tapeMask&(UINT64_C(1)<<i)) ? PHOrbFlagTape : 0;
        leader.leaderShieldKnown=leader.leaderAttackFloorKnown=leader.leaderAttackGoalsKnown=true;
        leader.leaderShieldGoals.items[leader.leaderShieldGoals.count++]={PHOrbGoalMatch,8,1,3};
        leader.leaderShieldGoals.items[leader.leaderShieldGoals.count++]={PHOrbGoalMatch,uint8_t(healExample ? 16 : 32),1,3};
        leader.leaderAttackGoals.items[leader.leaderAttackGoals.count++]={PHOrbGoalT,8,1,0};
        leader.leaderGoals=leader.leaderShieldGoals;
        leader.leaderGoals.items[leader.leaderGoals.count++]=leader.leaderAttackGoals.items[0];
        s.automation.hp=example==1 || healExample || example==7 ? 600 : 601;
        if (example>=9) { leader.leaderShieldKnown=false; leader.leaderShieldUnavailable=true; }
        s.enemyTurn.known=example!=2 && example!=10;
        s.enemyTurn.enemies=1; s.enemyTurn.damageUpper=healExample ? 700 : 600; s.enemyTurn.source[0]=42;
        s.enemyTurn.oneHeartHealLower=example==3 ? 101 : example==4 ? 100 : 700;
        if (example==11) { s.automation.hp=600; s.enemyTurn.oneHeartHealLower=0; }
        if (example==6) s.enemyTurn.pendingDamage=1;
        NSMutableDictionary *settings=[AssistSettings(NO,@[@{@"kind":@"t",@"colors":@8,@"count":@1,@"length":@0}]) mutableCopy];
        // Native leader evidence already requires T for offense. Keep the
        // smart fixture free of explicit T so its shield choice is permitted.
        if (smartOnce) { settings[@"goals"]=@[]; settings[@"mode"]=@"combo"; }
        if (example==7) settings[@"recovery"]=@{@"hpAtMost":@70,@"groups":@1,@"shape":@"four"};
        auto session=smartOnce ? TeamOnceSession(e,settings) : AssistSession(e,settings);
        if (example==5 || example==8) {
            Check(UntilPhase(session,e,@"arming"),"stale enemy-turn fixture reaches the unshielded route");
            if (example==8) UntilDragging(session,e);
            e->live.enemyTurn.known=false;
        }
        const bool stopped=example==7 || example==8 || example>=10;
        const bool attack=example==0 || example==3 || example==9;
        const bool reached=UntilPhase(session,e,stopped ? @"stopped" : smartOnce ? @"complete" : @"turnWaiting");
        NSDictionary *plan=session.snapshot[@"goalPlan"];
        if (!reached || (!stopped && ![plan[@"teamTurnTier"] isEqual:attack ? @"unshielded-attack" : @"shield"]))
            std::fprintf(stderr,"Enemy turn example %u phase %s plan %s\n",example,
                [session.snapshot[@"phase"] UTF8String],[[plan description] UTF8String]);
        Check(reached && (stopped || ([plan[@"teamTurnTier"] isEqual:attack ? @"unshielded-attack" : @"shield"] &&
            e->releases==1)),"same board chooses shieldless attack only with a strictly positive projected HP");
        if (example>=9) {
            NSDictionary *threat=plan[@"teamTurnThreat"];
            Check([threat[@"known"] isEqual:@(example!=10)] && [threat[@"hp"] isEqual:@(s.automation.hp)] &&
                (example==9 || (!e->stages && [plan[@"teamTurnAttackStatus"] isEqual:
                    example==10 ? @"unknown-enemy-turn" : @"lethal-bound"])),
                "an unavailable shield still evaluates current enemy damage before attacking or stopping");
        }
        if (example==0 || example==3) {
            NSDictionary *eval=[session.snapshot[@"executionHistory"] lastObject][@"releaseEvaluation"];
            Check([eval[@"goalsMet"] boolValue] && ([eval[@"heartMatches"] unsignedIntValue]>0)==healExample &&
                [plan[@"teamTurnNeedsFirstHearts"] boolValue]==healExample,"only actual first-wave hearts receive the verified heal floor");
        }
        if (stopped) Check(![session.snapshot[@"completed"] unsignedIntValue] && e->releases==unsigned(example==8),
            "mandatory low-HP hearts or a stale held proof cannot produce a completed attack receipt");
        if (smartOnce) Check(!e->skillAttempts && ![session.snapshot[@"automatic"] boolValue] &&
            [session.snapshot[@"searchTrace"][@"onceSmartPlanning"] boolValue],"smart one-shot uses the same enemy-bound decision without starting Auto or skills");
        [session queueStop:@"enemy-turn fixture complete"];
    }
}
static void SmartManualGoalFallbackTests() {
    for (unsigned goal=0;goal<3;++goal) {
        auto e=[FixedTestEngine new]; CommonTeamBoard(e,false);
        e->live.automation.hp=e->live.automation.maximumHP;
        auto &leader=e->live.assistRecovery;
        leader.leaderShieldKnown=leader.leaderAttackFloorKnown=true;
        leader.leaderShieldGoals=leader.leaderGoals;
        e->live.enemyCombo.bonus.valid=true;
        NSArray *required=goal==0 ? @[@{@"kind":@"square",@"colors":@2,@"count":@2,@"length":@0},
            @{@"kind":@"square",@"colors":@1,@"count":@1,@"length":@0}] : goal==1 ?
            @[@{@"kind":@"t",@"colors":@2,@"count":@1,@"length":@0}] : @[];
        NSMutableDictionary *settings=[AssistSettings(NO,required) mutableCopy];
        if (goal==2) settings[@"minimumTotalCombo"]=@20;
        auto session=TeamOnceSession(e,settings);
        Check([session.snapshot[@"goalMode"] isEqual:goal==2 ? @"combo" : @"manual"] &&
            [session.snapshot[@"minimumTotalCombo"] unsignedIntValue]==(goal==2 ? 20 : 0),
            "manual shapes and a Combo-only minimum both retain their configured source");
        Check(UntilPhase(session,e,@"stopped") && !e->stages && !e->releases &&
            [session.snapshot[@"completed"] unsignedIntValue]==0,
            "failed manual square, T or total-Combo never becomes a successful leader-only gesture");
        NSDictionary *plan=session.snapshot[@"goalPlan"];
        Check([session.snapshot[@"goals"] isEqual:required] && [plan[@"teamTurnOriginalGoals"] isEqual:required] &&
            [plan[@"teamTurnPreserveRequiredGoals"] boolValue],
            "smart retries preserve the saved goals and expose their required scope");
        for (NSDictionary *item in required) Check([plan[@"goals"] containsObject:item],
            "all explicit mandatory shapes survive the final fallback tier");
        if (goal==2) Check([session.snapshot[@"searchTrace"][@"totalCombo"][@"target"] unsignedIntValue]==20,
            "failed smart fallback diagnostics retain the manual total-Combo target");
        [session queueStop:@"manual required-goal fixture complete"];
    }
}
static void OtherTemplateShieldSessionTests() {
    NSArray<NSString *> *files=@[@"himmel-gamewith-545672/team-plan.json",@"magnard-gamewith-589197/team-plan.json",
        @"maomao-gamewith-584352/recommended.team-plan.json",@"maomao-gamewith-584352/duo.team-plan.json",
        @"halloween-ciel-gamewith-579537/recommended.team-plan.json",@"halloween-ciel-gamewith-579537/kenpachi-1.team-plan.json",
        @"halloween-ciel-gamewith-579537/kenpachi-2.team-plan.json"];
    for (NSString *file in files) {
        NSData *data=[NSData dataWithContentsOfFile:[@"ios/templates" stringByAppendingPathComponent:file]];
        NSDictionary *profile=data ? PHOrbProfileFromPlan([NSJSONSerialization JSONObjectWithData:data options:0 error:NULL],NULL) : nil;
        Check(profile!=nil,"ordinary built-in team plan loads from disk");
        if (!profile) continue;
        auto e=[FixedTestEngine new]; CommonTeamBoard(e,false);
        auto &s=e->live; auto &b=s.board; auto &leader=s.assistRecovery;
        leader.leaderAttackFloorKnown=leader.leaderShieldKnown=true;
        leader.leaderGoals={}; leader.leaderShieldGoals={};
        for (unsigned i=0;i<30;++i) b.types[i]=uint8_t((i%6+i/6)%2);
        unsigned start=28, end=29;
        NSString *expected=@"shield";
        if ([file hasPrefix:@"himmel"]) {
            for (unsigned i=0;i<30;++i) b.types[i]=uint8_t((i/6)%4);
            leader.leaderGoals.items[leader.leaderGoals.count++]={PHOrbGoalColors,31,5,0};
            leader.leaderShieldGoals.items[leader.leaderShieldGoals.count++]={PHOrbGoalColors,31,4,0};
        } else if ([file hasPrefix:@"magnard"]) {
            for (unsigned i=0;i<30;++i) b.types[i]=uint8_t((i/6)%2);
            leader.leaderShieldGoals.items[leader.leaderShieldGoals.count++]={PHOrbGoalMatch,1,1,3};
            leader.leaderShieldGoals.items[leader.leaderShieldGoals.count++]={PHOrbGoalMatch,2,1,3};
            leader.leaderGoals=leader.leaderShieldGoals; expected=@"leader-attack";
        } else if ([file hasPrefix:@"maomao"]) {
            for (unsigned i=0;i<30;i+=6) b.types[i]=4;
            leader.leaderShieldGoals.items[leader.leaderShieldGoals.count++]={PHOrbGoalMatch,20,1,5};
            if ([file containsString:@"recommended"]) {
                leader.leaderShieldGoals.items[leader.leaderShieldGoals.count++]={PHOrbGoalPureColumn,16,1,0};
                leader.leaderMinimumTotalCombo=15;
                leader.leaderGoalsKnown=false; leader.leaderGoalsPartial=true;
            }
            leader.leaderGoals=leader.leaderShieldGoals;
            leader.leaderGoals.items[leader.leaderGoals.count++]={PHOrbGoalPureColumn,4,1,0};
        } else {
            for (unsigned i : {0u,1u,2u,12u,13u,14u}) b.types[i]=4;
            leader.leaderShieldGoals.items[leader.leaderShieldGoals.count++]={PHOrbGoalMatch,16,2,3};
            if ([file containsString:@"recommended"]) {
                for (unsigned i : {24u,25u,26u}) b.types[i]=5;
                leader.leaderShieldGoals.items[leader.leaderShieldGoals.count++]={PHOrbGoalMatch,32,1,3};
            }
            s.automation.skillUses=2; leader.leaderMinimumSkillUses=3; leader.leaderAttackUnavailable=true;
            leader.leaderAttackFloorKnown=leader.leaderGoalsKnown=false; leader.leaderGoalsPartial=true;
            leader.leaderGoals=leader.leaderShieldGoals;
        }
        b.fixedStart=uint8_t(start+1); b.tapeMask=((UINT64_C(1)<<30)-1) & ~((UINT64_C(1)<<start)|(UINT64_C(1)<<end));
        for (unsigned i=0;i<30;++i) b.flags[i]=(b.tapeMask&(UINT64_C(1)<<i)) ? PHOrbFlagTape : 0;
        Check(PHOrbCanStartAt(&b,start),"the template fixture starts on an unlocked cell");
        s.enemyCombo.bonus.valid=true;
        NSMutableDictionary *settings=[profile[@"settings"] mutableCopy]; settings[@"rules"]=@[];
        auto session=AssistSession(e,settings);
        const bool reached=UntilPhase(session,e,@"turnWaiting");
        NSDictionary *p=session.snapshot[@"goalPlan"];
        if (!reached || ![p[@"teamTurnTier"] isEqual:expected])
            std::fprintf(stderr,"Team recipe %s phase=%s tier=%s reason=%s\n",file.UTF8String,[session.snapshot[@"phase"] UTF8String],
                [[p[@"teamTurnTier"] description] UTF8String],[[session.snapshot[@"searchTrace"][@"reason"] description] UTF8String]);
        Check(reached && e->releases==1 && [p[@"teamTurnTier"] isEqual:expected] && [p[@"teamTurnOriginalGoals"] isEqual:settings[@"goals"]] &&
            [session.snapshot[@"searchTrace"][@"evaluation"][@"goalsMet"] boolValue],"each built-in solo recipe releases its own minimum goals");
        [session queueStop:@"template shield fixture complete"];
    }
}
static TotalComboSessionEngine *UnindexedLeaderEngine() {
    auto engine=[TotalComboSessionEngine new];
    SetAssistBoard(engine,0); // Only the equal-heart swap 3 -> 4 is open.
    auto &s=engine->live;
    const uint8_t cells[]={3,3,2,5,5,3, 2,4,5,2,5,3, 3,2,3,5,5,3, 2,5,3,2,5,3, 2,2,3,2,3,3};
    std::copy(std::begin(cells),std::end(cells),s.board.types);
    s.automation.hp=400; s.automation.skillUses=3; s.leadersValid=true;
    // Keep the catalog-miss path exercised even after real cards are indexed.
    for (unsigned side=0;side<2;++side) {
        auto &member=s.automation.members[side ? 5 : 0];
        s.leaderNumbers[side]=member.number=uint16_t(65000+side);
        member.nativeCatalogIDs[0]=65100+side;
    }
    auto &e=s.assistRecovery;
    e.leaderSignature=99; e.leaderGoalsKnown=e.leaderAttackFloorKnown=e.leaderShieldKnown=true;
    e.leaderSkillIDs[0]=900; e.leaderSkillIDs[1]=904;
    e.heartFourKnown=e.attackAwakeningsKnown=true; e.heartFourProviders=8;
    e.leaderMinimumTotalCombo=e.leaderShieldMinimumCombo=6;
    e.leaderShieldGoals.count=2;
    e.leaderShieldGoals.items[0]={PHOrbGoalMatch,8,1,3}; e.leaderShieldGoals.items[1]={PHOrbGoalMatch,32,1,3};
    e.leaderGoals=e.leaderShieldGoals; e.leaderGoals.items[e.leaderGoals.count++]={PHOrbGoalPureColumn,8,1,0};
    e.leaderRecoveryGoals.count=1; e.leaderRecoveryGoals.items[0]={PHOrbGoalMatch,8,2,3}; e.leaderRecoverySkillUses=2;
    auto &bonus=s.enemyCombo.bonus;
    bonus.valid=true; bonus.count=2; bonus.columnColors=bonus.attackColors=8;
    bonus.effects[0]={8,4,PHOrbComboColumns,0,1,{}}; bonus.effects[1]={8,3,PHOrbComboColumns,1,1,{}};
    return engine;
}

static void UnindexedLeaderSessionTests() {
    NSMutableDictionary *settings=[AssistSettings(YES) mutableCopy];
    settings[@"mode"]=@"leaders"; settings[@"ignoreComboAbsorb"]=@YES;
    for (NSString *mode in @[@"strict",@"smart",@"auto"]) {
        auto engine=UnindexedLeaderEngine();
        const bool automatic=[mode isEqual:@"auto"], smart=[mode isEqual:@"smart"];
        settings[@"minimumTotalCombo"]=automatic ? @6 : @0;
        auto session=automatic ? AssistSession(engine,settings) : TeamOnceSession(engine,settings,smart);
        const bool reached=UntilPhase(session,engine,automatic ? @"turnWaiting" : @"complete");
        NSDictionary *trace=session.snapshot[@"searchTrace"];
        Check(reached && engine->releases==1 && !engine->skillAttempts && engine->assistReads>1 && engine->enemyComboReads>1 &&
            [trace[@"leaderSource"] isEqual:@"current-team"] && [trace[@"leaderSkillIDs"] isEqual:@[@900,@904]] &&
            [trace[@"totalCombo"][@"target"] isEqual:@6] &&
            [trace[@"totalCombo"][@"minimumActual"] isEqual:@1] && [trace[@"totalCombo"][@"bonusSources"] isEqual:@[@4,@3,@0,@0]] &&
            [trace[@"leaderRecovery"][@"observedSkillUses"] isEqual:@3] && [trace[@"evaluation"][@"goalsMet"] boolValue],
            "strict once, smart once and Auto each validate the current pair and total six before one release");
        Check([trace[@"goals"] containsObject:@{@"kind":@"four",@"colors":@32,@"count":@1,@"length":@0}]==(automatic || smart) &&
            (!automatic || [trace[@"assistRecovery"][@"leaderGoals"] count]==3),
            "only smart and Auto add heart four, and no-void diagnostics retain the native leader clauses");
        [session queueStop:@"current leader fixture complete"];
    }
    settings[@"minimumTotalCombo"]=@0;
    for (NSString *change in @[@"missing",@"preview",@"arming",@"held"]) {
        auto engine=UnindexedLeaderEngine();
        auto session=[[PHOrbSession alloc] initWithEngine:engine];
        Check([session configureSettings:settings],"strict leader preview settings accepted");
        if ([change isEqual:@"missing"]) {
            engine->failAssist=YES;
            Check(!Preview(session,engine) && ![session.snapshot[@"searchTrace"][@"solverStarted"] boolValue] && !engine->stages,
                "missing live skill trees keep an unindexed strict preview blocked before search");
            continue;
        }
        Check(Preview(session,engine) && [session.snapshot[@"canExecute"] boolValue],
            "a board-only read acquires fresh team evidence even without a configured total");
        const bool held=[change isEqual:@"held"];
        if (![change isEqual:@"preview"]) Execute(session);
        if (held) UntilDragging(session,engine);
        const NSUInteger before=engine->stages;
        if (held) ++engine->live.automation.skillUses;
        else if ([change isEqual:@"arming"]) ++engine->live.assistRecovery.leaderSignature;
        else ++engine->live.assistRecovery.leaderRecoveryGoals.items[0].count;
        for (unsigned i=0;i<100 && ![session.snapshot[@"phase"] isEqual:@"stopped"];++i) Tick(session,engine,Frame());
        Check([session.snapshot[@"phase"] isEqual:@"stopped"] && engine->stages==before+unsigned(held) && engine->releases==unsigned(held),
            "changed RCV clauses, leader source or skill count revoke a strict route and allow only owned release");
    }
}

static void CommonTeamTurnSessionTests() {
    UnindexedLeaderSessionTests();
    for (unsigned variant=0;variant<4;++variant) {
        auto e=[FixedTestEngine new]; CommonTeamBoard(e,false);
        // An OR leader is a different native proof; neither display number
        // nor saved recipe can turn this into a paired AND requirement.
        if (variant&1) {
            e->live.assistRecovery.leaderGoals.count=1;
            e->live.assistRecovery.leaderGoals.items[0]={PHOrbGoalMatch,3,1,3};
            for (auto &m:e->live.automation.members) m.number+=200;
            for (unsigned i=0;i<4;++i) e->live.board.types[i]=uint8_t(2+i%2);
        }
        PHOrbSession *s=nil;
        if (variant<2) s=AssistSession(e,CommonTurnSettings());
        else {
            NSString *identifier=variant==2 ? @"generic-pair-template" : @"generic-or-template";
            NSDictionary *profile=@{@"id":identifier,@"name":@"共用規劃案例",@"team":@[@0,@0,@0,@0,@0,@0],
                @"dungeon":@0,@"floor":@0,@"settings":CommonTurnSettings()};
            s=[[PHOrbSession alloc] initWithEngine:e];
            Check([s configureProfiles:@{@"schema":@1,@"selected":variant==2 ? identifier : @"",
                @"autoSelect":@(variant==3),@"profiles":@[profile]}],"arbitrary saved templates import without migration");
            Tick(s,e,Frame()); [s queueAutomatic];
        }
        Check(UntilPhase(s,e,@"turnWaiting") && e->releases==1 && e->skillOrder.empty(),
            "current native AND/OR team goals and healing work with unrelated member numbers");
        NSDictionary *p=s.snapshot[@"goalPlan"], *evaluation=s.snapshot[@"searchTrace"][@"evaluation"];
        Check([p[@"teamTurnActive"] boolValue] && ![p[@"teamTurnRecovery"] boolValue] &&
            [p[@"healingPreferenceActive"] boolValue] && [evaluation[@"attackShapeHeuristic"] unsignedIntValue]>0 &&
            [s.snapshot[@"searchTrace"][@"turnObjectives"][@"teamTurnOriginalGoals"] count]==2,
            "ordinary templates retain their original recipe in diagnostics and use current awakening preferences");
        if (variant>=2) Check([s.snapshot[@"activeProfile"][@"id"] isEqual:
            variant==2 ? @"generic-pair-template" : @"generic-or-template"],
            "explicit and automatic saved-profile selection both reach the common planner");
        [s queueStop:@"common team fixture complete"];
    }
    for (unsigned variant=0;variant<3;++variant) {
        auto e=[FixedTestEngine new]; CommonTeamBoard(e,false);
        // The saved template does not supply the leader's 15-Combo threshold.
        auto &leader=e->live.assistRecovery;
        leader.leaderGoalsKnown=false; leader.leaderGoalsPartial=true; leader.leaderMinimumTotalCombo=15;
        auto &bonus=e->live.enemyCombo.bonus;
        bonus.valid=true; bonus.count=1; bonus.attackColors=3;
        bonus.effects[0]=PHOrbComboEffect{1,13,PHOrbComboLink,0,3,{}};
        NSArray *recipe=@[@{@"kind":@"four",@"colors":@1,@"count":@1,@"length":@0}];
        NSMutableDictionary *settings=[AssistSettings(NO,recipe) mutableCopy];
        settings[@"minimumTotalCombo"]=variant==2 ? @16 : @0;
        settings[@"ignoreComboAbsorb"]=@(variant==1);
        if (variant==1) e->live.enemyCombo.upperTurns[0]=1;
        auto session=AssistSession(e,settings);
        const unsigned target=variant==2 ? 16 : 15;
        Check(UntilPhase(session,e,@"turnWaiting") && e->releases==1,"ordinary Auto enforces a live leader total even with absorption ignored");
        NSDictionary *trace=session.snapshot[@"searchTrace"];
        Check([trace[@"totalCombo"][@"target"] unsignedIntValue]==target &&
            [trace[@"totalCombo"][@"minimumActual"] unsignedIntValue]==target-13 &&
            [trace[@"turnObjectives"][@"teamTurnLeaderPartial"] boolValue] &&
            [trace[@"turnObjectives"][@"teamTurnOriginalGoals"] isEqual:recipe] &&
            [session.snapshot[@"minimumTotalCombo"] unsignedIntValue]==(variant==2 ? 16u : 0u),
            "a partial leader and saved target use the stricter total, credit the proven bonus once, and preserve the profile");
        [session queueStop:@"leader total fixture complete"];
    }
    for (unsigned fault=0;fault<5;++fault) {
        auto e=[FixedTestEngine new]; CommonTeamBoard(e,false);
        auto s=AssistSession(e,CommonTurnSettings());
        Check(UntilPhase(s,e,@"arming"),"common source fixture reaches pre-touch boundary");
        if (fault==0) --e->live.automation.hp;
        if (fault==1) ++e->live.assistRecovery.healing.signature;
        if (fault==2) e->live.assistRecovery.attackFour[0]=0;
        if (fault==3) e->live.assistRecovery.healing.known=false;
        if (fault==4) { UntilDragging(s,e); --e->live.automation.hp; }
        Check(UntilPhase(s,e,@"stopped") && !e->live.dragged && e->releases==(fault==4 ? 1u : 0u) &&
            [s.snapshot[@"completed"] isEqual:@0],
            "HP or current recovery/output source changes revoke plans and permit only owned cleanup");
    }
    for (unsigned fault=0;fault<11;++fault) {
        auto e=[FixedTestEngine new]; CommonTeamBoard(e,true);
        auto rule=CommonRescueRule(); NSMutableArray *rules=[NSMutableArray arrayWithObject:rule];
        e->chosenSource[0]=PHOrbSkillBody; e->chosenSkill[0]=1000;
        e->minimumSkillCharge[0]=2; e->live.automation.members[0].charge=1;
        e->live.automation.members[0].assistCatalogID=300;
        if (fault==1) e->live.unmatchableRecovery.providers[0]=0;
        if (fault==2) e->live.unmatchableRecovery.perColor[0]=2;
        if (fault==3) e->unknownUnmatchable=YES;
        if (fault==4) rule[@"source"]=@"assist";
        if (fault==5) { rule[@"status"]=@"awoken_bind"; e->live.automation.playerEffects=PHOrbPlayerAwokenBind; }
        if (fault==6) {
            NSMutableDictionary *second=[PHOrbDefaultSkillRule() mutableCopy]; second[@"required"]=@YES; second[@"slot"]=@2;
            [rules addObject:second]; e->unavailableSkills[1]=YES;
        }
        if (fault==7) { e->live.board.types[1]=2; e->live.board.types[2]=3; }
        if (fault==9) rule[@"skill"]=@1000;
        auto s=AssistSession(e,CommonTurnSettings(rules));
        if (fault==8 || fault==10) {
            Check(UntilPhase(s,e,@"skillArming"),"stale native refusal fixture reaches skill attempt");
            Tick(s,e,Frame());
            if (fault==8) --e->live.automation.hp;
            else {
                --e->live.unmatchableTurns;
                e->live.unmatchableRecovery.turns=e->live.unmatchableTurns;
            }
        }
        if (fault && fault!=9) Check(UntilPhase(s,e,@"stopped") && !e->stages && e->skillOrder.empty(),
            "absent/short/unknown providers, wrong source/status, another required rule, missing water or stale HP/duration refusal stop before touch");
        else {
            Check(UntilPhase(s,e,@"turnWaiting") && e->releases==1 && e->skillAttempts==1 && e->skillOrder.empty(),
                "current-body and exact-ID rescue rules may use a freshly proven first-fire-four cascade");
            NSDictionary *execution=[s.snapshot[@"executionHistory"] lastObject];
            NSDictionary *evaluation=execution[@"releaseEvaluation"];
            Check([evaluation[@"goalsMet"] boolValue] && [evaluation[@"unmatchableRecoveryPredicted"] boolValue] &&
                [evaluation[@"recoveredColors"] isEqual:@50] && [evaluation[@"minimalRecoveryRoute"] boolValue] &&
                [evaluation[@"effectiveAttackFourColors"] isEqual:@3] && [evaluation[@"attackShapeHeuristic"] isEqual:@9] &&
                [execution[@"search"][@"attackPreference"][@"fourWeights"][1] isEqual:@7] &&
                ![s.snapshot[@"goalPlan"][@"healingPreferenceActive"] boolValue] &&
                [s.snapshot[@"confirmedSkillRules"] isEqual:@0] &&
                [s.snapshot[@"ruleTiming"][@"ruleLastUseTurns"][0] isEqual:@0] &&
                [s.snapshot[@"ruleTiming"][@"groupLastUseTurns"][2] isEqual:@0],
                "cascade proof retains leader/hearts, excludes first-wave heal credit and never fabricates skill completion/timing");
        }
        [s queueStop:@"common recovery fixture complete"];
    }
    for (unsigned changed=0;changed<2;++changed) {
        auto e=[FixedTestEngine new]; CommonTeamBoard(e,true);
        auto required=CommonRescueRule(), optional=CommonRescueRule();
        optional[@"required"]=@NO; optional[@"slot"]=@2; optional[@"group"]=@0;
        for (unsigned slot=0;slot<2;++slot) {
            e->chosenSource[slot]=PHOrbSkillBody; e->chosenSkill[slot]=1000+slot;
            e->minimumSkillCharge[slot]=2; e->live.automation.members[slot].charge=1;
        }
        auto s=AssistSession(e,CommonTurnSettings(@[required,optional]));
        Check(UntilPhase(s,e,@"skillArming"),"required rescue reaches its own native attempt before the optional rule");
        Tick(s,e,Frame());
        if (changed) --e->live.automation.hp;
        Check(UntilPhase(s,e,@"skillArming") && e->skillAttempts==1,
            "optional rescue is still evaluated after the required body's cooldown refusal");
        if (changed) Check(UntilPhase(s,e,@"stopped") && !e->stages && e->skillAttempts==2,
            "a newer optional-rule refusal cannot refresh the required rule's stale HP evidence");
        else Check(UntilPhase(s,e,@"turnWaiting") && e->releases==1 && e->skillAttempts==2,
            "an optional refusal in the unchanged state leaves the required rule's valid fallback available");
        Check(e->skillOrder.empty() && [s.snapshot[@"confirmedSkillRules"] isEqual:@0],
            "neither refusal creates a native skill-use receipt");
        [s queueStop:@"rule-bound refusal fixture complete"];
    }
    {
        auto e=[FixedTestEngine new]; CommonTeamBoard(e,true);
        e->live.assistRecovery.turns=3;
        e->live.assistRecovery.providers[3]=1; e->live.assistRecovery.perColor[3]=3;
        NSMutableDictionary *settings=[CommonTurnSettings() mutableCopy]; settings[@"assistRecoveryL"]=@YES;
        auto s=AssistSession(e,settings);
        Check(UntilPhase(s,e,@"stopped") && !e->stages &&
            [s.snapshot[@"goalPlan"][@"assistRecoveryBlocker"] isEqual:@"simultaneous-unmatchable-recovery"] &&
            [s.snapshot[@"goalPlan"][@"unmatchableRecoveryActive"] boolValue],
            "simultaneous latent mechanisms stop in planning instead of losing the four or entering unsupported input");
    }
    for (unsigned held=0;held<2;++held) {
        auto e=[FixedTestEngine new]; CommonTeamBoard(e,true);
        auto s=AssistSession(e,CommonTurnSettings());
        Check(UntilPhase(s,e,@"arming"),"common latent source fixture reaches pre-touch boundary");
        if (held) UntilDragging(s,e);
        e->live.unmatchableRecovery.providers[0]=2;
        Check(UntilPhase(s,e,@"stopped") && !e->live.dragged && e->releases==held &&
            [s.snapshot[@"completed"] isEqual:@0] &&
            [s.snapshot[@"unmatchableRecoveryTrace"][@"status"] isEqual:@"changed-before-release"],
            "common latent provider changes revoke both armed and held routes without a successful puzzle receipt");
    }
    for (unsigned outcome=0;outcome<3;++outcome) {
        auto e=[FixedTestEngine new]; CommonTeamBoard(e,true);
        auto s=AssistSession(e,CommonTurnSettings());
        Check(UntilPhase(s,e,@"turnWaiting"),"common latent fixture confirms first native release");
        FixedSettledTurn(s,e);
        if (!outcome) {
            e->live.unmatchableTurns=0; e->live.board.unmatchableColors=0; e->live.unmatchableRecovery.turns=0;
        }
        if (outcome==2) e->live.unmatchableKnown=false;
        if (!outcome) Check(NextOrbTurn(s,e) && e->releases==2,"observed clear permits the next ordinary turn");
        else Check(UntilPhase(s,e,@"stopped") && e->releases==1,"remaining, reapplied or unreadable effect stops before another route");
        NSDictionary *receipt=s.snapshot[@"executionHistory"][0][@"unmatchableRecovery"];
        Check([receipt[@"actualConfirmed"] boolValue]==!outcome && ![receipt[@"latentOnlyAmountConfirmed"] boolValue],
            "current observed clear is bound to the released turn without attributing natural expiration to latent recovery");
        NSDictionary *saved=s.snapshot[@"lastUnmatchableRecoverySuccess"];
        Check(!outcome ? [saved[@"unmatchableRecovery"] isEqual:receipt] && saved[@"search"][@"turnObjectives"] != nil :
            saved.count==0,"only the confirmed latent clear retains the board and its offensive and defensive objectives");
        [s queueStop:@"common receipt fixture complete"];
    }
    {
        // The spinner only alternates wood/light. Fire clears first and the
        // recovered water is needed by the original leader in both phases.
        auto engine=[FixedTestEngine new]; CommonTeamBoard(engine,true);
        engine->live.board.spinnerMask=UINT64_C(1)<<5;
        engine->live.board.spinnerColors=12;
        auto session=AssistSession(engine,CommonTurnSettings());
        Check(UntilPhase(session,engine,@"arming"),"the two-phase recovery route reaches the pre-touch boundary");
        NSDictionary *search=session.snapshot[@"searchTrace"], *grid=search[@"colorPhases"];
        Check([grid[@"phaseCount"] isEqual:@2] && [grid[@"originalLeaderMet"] isEqual:@YES],
            "the original leader proof includes recovered water across both phases");
        for (NSDictionary *phase in grid[@"phases"])
            Check([phase[@"unmatchableRecoveryPredicted"] boolValue] && [phase[@"recoveredColors"] isEqual:@50] &&
                [phase[@"recoveryHeartFours"] isEqual:@1] && [phase[@"heartFours"] isEqual:@0] &&
                [phase[@"heartRecoveryUnits"] isEqual:@0] && [phase[@"originalLeaderMet"] isEqual:@YES],
                "recovered hearts stay separate from first-wave healing in each spinner phase");
#ifdef PH_ORB_RUST_SHADOW
        Check([grid[@"summarySource"] isEqual:@"rust"] && [search[@"rustSimulation"][@"usedPhases"] isEqual:@2],
            "both spinner phases consume verified Rust recovery results");
#endif
        [session stopByUser];
    }
    // No recovery provider is optional when no rescue rule requires a clear:
    // an unrelated blocked colour must not stop an otherwise legal route.
    auto e=[FixedTestEngine new]; CommonTeamBoard(e,false);
    e->live.board.unmatchableColors=8; e->live.unmatchableTurns=3;
    e->live.unmatchableRecovery={};
    auto s=AssistSession(e,CommonTurnSettings());
    Check(UntilPhase(s,e,@"turnWaiting") && ![s.snapshot[@"goalPlan"][@"unmatchableRecoveryActive"] boolValue],
        "unrelated blocked colour with no required rescue retains ordinary match rules and the existing legal goals");
    [s queueStop:@"optional recovery fixture complete"];
}
