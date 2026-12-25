static NSDictionary *PlanSessionProfile(void) {
    NSData *data = [NSData dataWithContentsOfFile:@"ios/templates/ishida-uryu-gamewith-574233/team-plan.json"];
    id plan = [NSJSONSerialization JSONObjectWithData:data options:0 error:NULL];
    NSMutableDictionary *profile = [PHOrbProfileFromPlan(plan,NULL) mutableCopy];
    // Keep actual opening identities/order, but isolate the state-machine
    // fixture from solver difficulty and real cooldown timing.
    NSMutableDictionary *loop = [PHOrbDefaultSkillRule() mutableCopy];
    loop[@"slot"] = @5; loop[@"source"] = @"body"; loop[@"skill"] = @64914;
    profile[@"settings"] = @{@"quality":@"fast", @"mode":@"combo", @"goals":@[], @"rules":@[loop]};
    return profile;
}
static PHOrbSession *PlanSession(FakeOrbEngine *engine, NSDictionary *profile, void (^prepare)(void) = nil) {
    for (unsigned i = 0; i < 6; ++i) {
        engine->live.automation.members[i].number = [profile[@"team"][i] unsignedIntValue];
        PHBattleCatalogIDForNumber([profile[@"formation"][@"slots"][i][@"assist"][@"id"] unsignedIntValue],
            &engine->live.automation.members[i].assistCatalogID);
        engine->live.automation.members[i].sourceCatalogIDs[1] = engine->live.automation.members[i].assistCatalogID;
        engine->live.automation.members[i].assistState = 172;
    }
    for (NSDictionary *step in profile[@"opening"]) {
        unsigned slot = [step[@"slot"] unsignedIntValue] - 1;
        engine->chosenSource[slot] = [step[@"source"] isEqual:@"body"] ? PHOrbSkillBody : PHOrbSkillAssist;
        engine->chosenSkill[slot] = [step[@"skill"] unsignedIntValue];
        engine->transformAfterSkill[slot] = [step[@"afterMonster"] unsignedIntValue];
    }
    PHOrbSession *session = [[PHOrbSession alloc] initWithEngine:engine];
    Check([session configureProfiles:@{@"schema":@1,@"selected":profile[@"id"],@"autoSelect":@NO,@"profiles":@[profile]}],
        "complete plan accepted by the session");
    if (prepare) prepare();
    Tick(session,engine,Frame()); [session queueAutomatic]; return session;
}
static void SetTemporaryForm(FakeOrbEngine *engine, unsigned slot) {
    auto &member = engine->live.automation.members[slot];
    member.identityNumber = member.number; member.identityAssist = member.assistCatalogID;
    member.number = 4264; member.assistCatalogID = 0;
    member.temporaryKnown = true; member.temporaryTurns = 3;
    PHBattleCatalogIDForNumber(4264, &member.temporaryID);
    if (slot == 0 || slot == 5) { engine->live.leadersValid = true; engine->live.leaderNumbers[slot == 5] = 4264; }
}
static void TemporaryPlanSessionTests() {
    NSMutableDictionary *profile = [PlanSessionProfile() mutableCopy];
    NSMutableDictionary *leader = [PHOrbDefaultSkillRule() mutableCopy];
    leader[@"slot"] = @1; leader[@"monster"] = @14038; leader[@"source"] = @"body"; leader[@"skill"] = @64787;
    NSMutableDictionary *other = [PHOrbDefaultSkillRule() mutableCopy]; other[@"slot"] = @5; other[@"monster"] = @14065;
    profile[@"settings"] = @{@"quality":@"fast", @"mode":@"manual",
        @"goals":@[@{@"kind":@"combo",@"colors":@0,@"count":@1,@"length":@0}], @"rules":@[leader,other]};
    for (unsigned scenario = 0; scenario < 6; ++scenario) {
        NSMutableDictionary *currentProfile = [profile mutableCopy];
        if (scenario == 5) {
            NSMutableDictionary *settings = [currentProfile[@"settings"] mutableCopy];
            settings[@"mode"] = @"leaders"; currentProfile[@"settings"] = settings;
        }
        FakeOrbEngine *engine = [FakeOrbEngine new]; PHOrbSession *session = PlanSession(engine,currentProfile);
        for (unsigned i = 0; i < 3000 && [[session snapshot][@"opening"][@"completed"] unsignedIntegerValue] < 6; ++i)
            Tick(session,engine,Frame());
        Check(engine->skillOrder.size() == 6, "temporary form fixture completes opening once");
        engine->chosenSkill[0] = 64787;
        SetTemporaryForm(engine,0); engine->live.leaderNumbers[1] = 14065;
        if (scenario == 1) engine->live.automation.members[0].temporaryKnown = false;
        if (scenario == 2) ++engine->live.automation.members[0].identityAssist;
        if (scenario == 3) engine->live.automation.members[0].temporaryTurns = 0;
        if (scenario == 4) {
            [session queueStop:@"stop during temporary form"]; [session queueAutomatic];
        }
        if (scenario >= 1 && scenario <= 3) {
            for (unsigned i = 0; i < 60 && [[session snapshot][@"automatic"] boolValue]; ++i) Tick(session,engine,Frame());
            Check(![[session snapshot][@"automatic"] boolValue] && engine->skillOrder.size() == 6 && !engine->stages,
                "unknown temporary state, changed underlying assist or persistent replacement cannot bypass plan binding");
            continue;
        }
        if (scenario == 5) {
            // Whether the current pair is supported or not, the new plan
            // must use the actual temporary leader, never its identity ID.
            for (unsigned i = 0; i < 2500 && ![[session snapshot][@"goalPlan"] count] &&
                [[session snapshot][@"automatic"] boolValue]; ++i) Tick(session,engine,Frame());
            NSDictionary *actual = [session snapshot][@"goalPlan"];
            NSDictionary *expected = PHOrbPlanForLeaders(&engine->live);
            Check([actual[@"leaders"] isEqual:expected[@"leaders"]] &&
                [actual[@"goals"] isEqual:expected[@"goals"]] &&
                [actual[@"available"] isEqual:expected[@"available"]] &&
                [[actual[@"leaders"] firstObject] containsString:@"#4264"] &&
                [[session snapshot][@"opening"][@"completed"] unsignedIntegerValue] == 6,
                "leader mode rebuilds current temporary leader goals after preserving the completed opening");
            [session queueStop:@"end current temporary leader plan fixture"];
            continue;
        }
        Check(UntilPhase(session,engine,@"turnWaiting") && engine->skillOrder.size() == 7 && engine->skillOrder.back() == 4 &&
            [[session snapshot][@"opening"][@"completed"] unsignedIntegerValue] == 6 &&
            [[session snapshot][@"goalPlan"][@"warning"] containsString:@"暫時變身"],
            "a temporary leader permits other loop skills and manual goals, preserves opening and reports changed leader conditions");
        Check([[[session snapshot][@"ruleDecisions"] componentsJoinedByString:@" "] containsString:@"原形態技能暫停"],
            "the original leader skill is explicitly skipped without a native attempt");
        for (unsigned i = 0; i < 5; ++i) Tick(session,engine,Frame());
        auto &member = engine->live.automation.members[0];
        member.number = member.identityNumber; member.assistCatalogID = member.identityAssist; member.temporaryTurns = 0;
        engine->live.leaderNumbers[0] = member.number;
        engine->live.phase = 2; engine->live.moves = 0; engine->live.settled = true; ++engine->live.wave;
        for (unsigned i = 0; i < 2500 && engine->skillOrder.size() < 8 && [[session snapshot][@"automatic"] boolValue]; ++i)
            Tick(session,engine,Frame());
        Check(engine->skillOrder.size() >= 8 && engine->skillOrder[7] == 0 &&
            [[session snapshot][@"opening"][@"completed"] unsignedIntegerValue] == 6,
            "the original leader resumes its skill after native restoration without replaying the opening");
        [session queueStop:@"end temporary leader fixture"];
    }
    FakeOrbEngine *explicitEngine = [FakeOrbEngine new]; SetTemporaryForm(explicitEngine,2);
    NSMutableDictionary *explicitRule = [PHOrbDefaultSkillRule() mutableCopy];
    explicitRule[@"slot"] = @3; explicitRule[@"monster"] = @4264;
    PHOrbSession *explicitSession = AutomaticSession(explicitEngine,@[explicitRule]);
    Check(UntilPhase(explicitSession,explicitEngine,@"skillWaiting") && explicitEngine->skillOrder.size() == 1 &&
        explicitEngine->skillOrder[0] == 2,
        "an explicit rule for the actual temporary monster may still request its current native skill");
    [explicitSession queueStop:@"end explicit temporary skill fixture"];
    // Required rescue is independent from the temporary caster's availability.
    for (bool rescueNeeded : {false,true}) {
        FakeOrbEngine *engine = [FakeOrbEngine new];
        NSMutableDictionary *rescue = [PHOrbDefaultSkillRule() mutableCopy];
        rescue[@"slot"] = @3; rescue[@"monster"] = @102; rescue[@"status"] = @"awoken_bind"; rescue[@"required"] = @YES;
        SetTemporaryForm(engine,2);
        engine->live.automation.playerEffects = rescueNeeded ? PHOrbPlayerAwokenBind : 0;
        PHOrbSession *session = AutomaticSession(engine,@[rescue]);
        if (rescueNeeded) {
            FinishSurvivalAttempt(session,engine);
            Check(![[session snapshot][@"automatic"] boolValue] && !engine->stages && engine->skillOrder.empty() &&
                [[session snapshot][@"message"] containsString:@"必要規則"] && [[session snapshot][@"message"] containsString:@"暫時變身"],
                "a required cleanse cannot disappear because its original caster temporarily became another monster");
        } else {
            Check(UntilPhase(session,engine,@"turnWaiting") && engine->skillOrder.empty(),
                "temporary rescue caster does not stop a turn with no corresponding status");
            [session queueStop:@"end unneeded temporary rescue fixture"];
        }
    }
}
static void ConsumingAssistPlanSessionTests() {
    // Isolate sequencing from the article's haste/board effects. The actual
    // article JSON is separately checked by the profile import fixtures.
    for (unsigned scenario = 0; scenario < 8; ++scenario) {
        NSMutableDictionary *profile = [PlanSessionProfile() mutableCopy];
        profile[@"opening"] = @[@{@"slot":@5,@"source":@"assist",@"monster":@14065,
            @"assist":@13105,@"skill":@58344,@"afterMonster":@0,@"consumeAssist":@YES,@"puzzleAfter":@YES}];
        NSMutableDictionary *settings = [profile[@"settings"] mutableCopy];
        NSMutableDictionary *loop = [settings[@"rules"][0] mutableCopy];
        loop[@"required"] = @YES; settings[@"rules"] = @[loop]; profile[@"settings"] = settings;
        FakeOrbEngine *engine = [FakeOrbEngine new];
        engine->consumeAssistAfterSkill[4] = scenario != 2;
        if (scenario == 6) engine->failSkillAck = YES;
        PHOrbSession *session = PlanSession(engine, profile);
        Check(UntilPhase(session, engine, @"openingWaiting") && engine->skillOrder.size() == 1,
            "consuming first-puzzle opening starts exactly one native skill");
        if (scenario == 1) [session queueStop:@"stop while consuming opening assist"];
        if (scenario == 3) ++engine->live.automation.members[4].sourceCatalogIDs[1];
        if (scenario == 2 || scenario == 3 || scenario == 6) {
            for (unsigned i = 0; i < 30; ++i) Tick(session, engine, Frame());
        } else {
            for (unsigned i = 0; i < 30 && [[session snapshot][@"opening"][@"completed"] unsignedIntegerValue] < 1; ++i)
                Tick(session, engine, Frame());
        }
        if (scenario == 2 || scenario == 3 || scenario == 6) {
            Check([[session snapshot][@"opening"][@"completed"] unsignedIntegerValue] == 0 &&
                ![[session snapshot][@"automatic"] boolValue] && !engine->stages && engine->skillOrder.size() == 1,
                "retained weapon, changed source or missing skill receipt cannot advance the consumed opening");
            [session queueAutomatic];
            for (unsigned i = 0; i < 30; ++i) Tick(session, engine, Frame());
            Check(engine->skillOrder.size() == 1 && !engine->stages,
                "invalid consumption does not replay or skip the started opening on resume");
            continue;
        }
        Check([[session snapshot][@"opening"][@"completed"] unsignedIntegerValue] == 1 &&
            [[session snapshot][@"opening"][@"puzzlePending"] boolValue] && !engine->live.automation.members[4].assistCatalogID,
            "confirmed consumption preserves the pending first puzzle");
        engine->chosenSkill[4] = 64914; engine->unavailableSkills[4] = YES;
        [session queueStop:@"stop after opening before the first puzzle"];
        if (scenario == 4 || scenario == 7) {
            // User completes this puzzle manually while stopped.
            engine->live.phase = 3; engine->live.moves = scenario == 7 ? 0 : 1;
            Tick(session, engine, Frame(), 0.12);
            engine->live.phase = 2; engine->live.moves = 0; engine->live.automation.skillUses = 0;
            Tick(session, engine, Frame(), 0.12); engine->unavailableSkills[4] = NO;
            Check(![[session snapshot][@"opening"][@"puzzlePending"] boolValue],
                "a confirmed manual orb turn clears the deferred first puzzle");
        }
        [session queueAutomatic];
        if (scenario == 4 || scenario == 7) {
            Check(UntilPhase(session, engine, @"skillWaiting") && engine->skillOrder.size() == 2,
                "resuming after a manually completed first puzzle starts the loop without replaying the assist");
            [session queueStop:@"end manual first puzzle fixture"]; continue;
        }
        Check(UntilPhase(session, engine, @"arming") && engine->skillOrder.size() == 1,
            "the first opening board is planned before the uncharged required CD1 supplier");
        if (scenario == 5) {
            [session queueStop:@"stop with pending first puzzle"];
            ++engine->live.automation.members[4].sourceCatalogIDs[1]; [session queueAutomatic];
            for (unsigned i = 0; i < 30; ++i) Tick(session, engine, Frame());
            Check(![[session snapshot][@"automatic"] boolValue] && engine->skillOrder.size() == 1 && !engine->stages,
                "pending first puzzle still checks the exact consumed source on resume");
            continue;
        }
        Check(UntilPhase(session, engine, @"turnWaiting") && engine->skillOrder.size() == 1,
            "first-puzzle policy sends an orb route without retrying its uncharged supplier");
        engine->unavailableSkills[4] = NO;
        engine->live.phase = 3; engine->live.moves = 1;
        Tick(session, engine, Frame());
        engine->live.phase = 2; engine->live.moves = 0; engine->live.automation.skillUses = 0;
        Check(UntilPhase(session, engine, @"skillWaiting") && engine->skillOrder.size() == 2 && engine->skillOrder.back() == 4 &&
            ![[session snapshot][@"opening"][@"puzzlePending"] boolValue],
            "only the next confirmed orb turn clears the pending puzzle and resumes the supplier loop");
        [session queueStop:@"end consumed opening fixture"];
    }
}
// A slot can change source, skill stage or form between two opening actions.
static void DrivePlanOpening(PHOrbSession *session, FakeOrbEngine *engine, NSArray *steps) {
    for (unsigned i = 0; i < 600 && [session.snapshot[@"automatic"] boolValue]; ++i) {
        const NSUInteger index = [session.snapshot[@"opening"][@"completed"] unsignedIntegerValue];
        if (index == steps.count) break;
        NSDictionary *step = steps[index]; const unsigned slot = [step[@"slot"] unsignedIntValue] - 1;
        engine->chosenSource[slot] = [step[@"source"] isEqual:@"body"] ? PHOrbSkillBody : PHOrbSkillAssist;
        engine->chosenSkill[slot] = [step[@"skill"] unsignedIntValue];
        engine->transformAfterSkill[slot] = [step[@"afterMonster"] unsignedIntValue];
        engine->consumeAssistAfterSkill[slot] = [step[@"consumeAssist"] boolValue];
        Tick(session,engine,Frame());
    }
}
static void NarutoPlanTimingSessionTests() {
    NSString *directory = @"ios/templates/naruto-gamewith-596944/";
    NSData *full = [NSData dataWithContentsOfFile:[directory stringByAppendingString:@"team-plan.json"]];
    NSData *manual = [NSData dataWithContentsOfFile:[directory stringByAppendingString:@"post-opening.json"]];
    NSDictionary *plans = PHOrbProfilesImportingData(PHOrbDefaultProfiles(),full,NULL);
    NSMutableDictionary *profile = [PHOrbProfileNamed(plans,plans[@"selected"]) mutableCopy];
    NSDictionary *both = PHOrbProfilesImportingData(plans,manual,NULL);
    NSDictionary *post = PHOrbProfileNamed(both,both[@"selected"]);
    Check(profile && post && [post[@"settings"] isEqual:profile[@"settings"]],
        "Naruto full and manual imports share the same first-board rules and goals");
    if (!profile || !post) return;

    // Exercise timing with synthetic readiness and HP, independent of the shape search.
    profile[@"settings"] = @{@"quality":@"fast", @"mode":@"combo", @"goals":@[], @"rules":profile[@"settings"][@"rules"]};
    FakeOrbEngine *engine = [FakeOrbEngine new];
    PHOrbSession *session = PlanSession(engine,profile);
    DrivePlanOpening(session,engine,profile[@"opening"]);
    std::vector<NSUInteger> expected{4,3,0,5,2,4,0,1};
    Check(engine->skillOrder == expected && !engine->live.automation.members[4].assistCatalogID &&
        [session.snapshot[@"opening"][@"completed"] unsignedIntegerValue] == 8 && !engine->stages,
        "Jiraiya consumes his scroll before the transformed Naruto casts and the second transforms");
    const uint32_t skills[] = {67845,67845,67894,67884,67859,67876};
    for (unsigned slot = 0; slot < 6; ++slot) {
        Check(engine->live.automation.members[slot].number == [post[@"team"][slot] unsignedIntValue],
            "manual profile starts with the six post-opening identities");
        engine->chosenSource[slot] = PHOrbSkillBody;
        engine->chosenSkill[slot] = skills[slot];
    }
    engine->live.automation.hp = engine->live.automation.maximumHP / 2;
    engine->unavailableSkills[4] = YES;
    expected.insert(expected.end(), {5,2});
    Check(UntilPhase(session,engine,@"turnWaiting") && engine->skillOrder == expected,
        "first board uses Kakashi before Hinata at half HP and preserves the recharged Naruto");
    engine->unavailableSkills[5] = YES;
    expected.insert(expected.end(), {0,2});
    Check(NextOrbTurn(session,engine) && engine->skillOrder == expected,
        "the first Naruto starts the rotation on board two");
    engine->unavailableSkills[4] = NO;
    expected.insert(expected.end(), {1,4,2});
    Check(NextOrbTurn(session,engine) && engine->skillOrder == expected,
        "board three rotates to the second Naruto and uses evolved Jiraiya before Hinata");
    [session queueStop:@"end Naruto sequencing fixture"];
}
static void KenpachiPlanTimingSessionTests() {
    NSData *data = [NSData dataWithContentsOfFile:@"ios/templates/halloween-ciel-gamewith-579537/kenpachi-2.team-plan.json"];
    NSDictionary *plan = data ? [NSJSONSerialization JSONObjectWithData:data options:0 error:NULL] : nil;
    NSMutableDictionary *profile = [PHOrbProfileFromPlan(plan,NULL) mutableCopy];
    Check(profile != nil, "Kenpachi full plan is available to the session fixture");
    if (!profile) return;
    // Exercise the actual article ordering, sources and timing. Isolate the
    // session from shape search and native skill effects/cooldown simulation.
    NSMutableDictionary *settings = [profile[@"settings"] mutableCopy];
    settings[@"quality"] = @"fast"; settings[@"mode"] = @"combo"; settings[@"goals"] = @[];
    profile[@"settings"] = settings;
    FakeOrbEngine *engine = [FakeOrbEngine new]; PHOrbSession *session = PlanSession(engine,profile);
    DrivePlanOpening(session,engine,profile[@"opening"]);
    const std::vector<NSUInteger> opening{1,3,4,5,0,2,5,4};
    Check(engine->skillOrder == opening && [session.snapshot[@"opening"][@"completed"] unsignedIntegerValue] == 8 &&
        ObservedSkillTurn(session) == 1 && !engine->stages &&
        !engine->live.automation.members[4].assistCatalogID && !engine->live.automation.members[5].assistCatalogID,
        "eight real opening rows consume both weapons without advancing the orb-turn clock");
    for (NSDictionary *rule in settings[@"rules"]) {
        const unsigned slot = [rule[@"slot"] unsignedIntValue] - 1;
        engine->chosenSource[slot] = PHOrbSkillBody; engine->chosenSkill[slot] = [rule[@"skill"] unsignedIntValue];
        engine->transformAfterSkill[slot] = 0; engine->consumeAssistAfterSkill[slot] = NO;
    }
    // Keep the optional evolved shield unavailable; all three required
    // suppliers are independently native-ready in this sequencing fixture.
    engine->unavailableSkills[2] = YES; engine->unavailableSkills[4] = YES;
    std::vector<NSUInteger> expected = opening;
    for (unsigned turn = 1; turn <= 5; ++turn) {
        if (turn == 5) engine->unavailableSkills[4] = NO;
        const bool finished = turn == 1 ? UntilPhase(session,engine,@"turnWaiting") : NextOrbTurn(session,engine);
        expected.insert(expected.end(), {5,0,1});
        if (turn == 3) expected.push_back(3);
        if (turn == 5) expected.push_back(4);
        Check(finished && engine->skillOrder == expected && ObservedSkillTurn(session) == turn,
            "full Kenpachi plan supplies three skills on every warmup/rotation turn and alternates at turns three and five");
    }
    [session queueStop:@"end full Kenpachi sequencing fixture"];
}
static void SingleKenpachiPlanSessionTests() {
    NSData *data = [NSData dataWithContentsOfFile:@"ios/templates/halloween-ciel-gamewith-579537/kenpachi-1.team-plan.json"];
    NSDictionary *plan = data ? [NSJSONSerialization JSONObjectWithData:data options:0 error:NULL] : nil;
    NSMutableDictionary *profile = [PHOrbProfileFromPlan(plan,NULL) mutableCopy];
    Check(profile != nil, "single Kenpachi plan is available to the sequencing fixture");
    if (!profile) return;
    NSMutableDictionary *settings = [profile[@"settings"] mutableCopy];
    settings[@"quality"] = @"fast"; settings[@"mode"] = @"combo"; settings[@"goals"] = @[];
    profile[@"settings"] = settings;
    for (unsigned scenario = 0; scenario < 4; ++scenario) {
        FakeOrbEngine *engine = [FakeOrbEngine new]; PHOrbSession *session = PlanSession(engine,profile);
        DrivePlanOpening(session,engine,profile[@"opening"]);
        const std::vector<NSUInteger> opening{3,5,2,0,5,1,4};
        Check(engine->skillOrder == opening && [session.snapshot[@"opening"][@"completed"] unsignedIntegerValue] == 7 &&
            !engine->live.automation.members[4].assistCatalogID && !engine->live.automation.members[5].assistCatalogID,
            "single Kenpachi consumes two distinct weapons in the seven-step guide order");
        for (NSDictionary *rule in settings[@"rules"]) {
            const unsigned slot = [rule[@"slot"] unsignedIntValue] - 1;
            engine->chosenSource[slot] = PHOrbSkillBody; engine->chosenSkill[slot] = [rule[@"skill"] unsignedIntValue];
            engine->transformAfterSkill[slot] = 0; engine->consumeAssistAfterSkill[slot] = NO;
        }
        engine->unavailableSkills[2] = YES; engine->unavailableSkills[4] = scenario != 3;
        // Native readiness is controlled here; this checks scheduler behavior,
        // not the guide's actual haste or healing effects on a real device.
        if (scenario == 1) {
            engine->live.automation.enemyEffects = PHOrbEnemyDamageAbsorb;
            engine->unavailableSkills[3] = YES;
        }
        if (scenario >= 2) engine->live.automation.playerEffects = PHOrbPlayerAwokenBind;
        if (scenario) {
            Check(UntilPhase(session,engine,@"stopped") && !engine->stages,
                "single Kenpachi absorption gap or residual Unohana status cannot proceed to a puzzle");
            const auto unohanaUses = std::count(engine->skillOrder.begin(),engine->skillOrder.end(),NSUInteger(4));
            Check(unohanaUses == (scenario == 3 ? 2 : 1),
                "residual status does not cast Unohana twice or treat the optional loop as a rescue receipt");
            continue;
        }
        std::vector<NSUInteger> expected = opening;
        for (unsigned turn = 1; turn <= 6; ++turn) {
            if (turn == 6) engine->unavailableSkills[4] = NO;
            const bool finished = turn == 1 ? UntilPhase(session,engine,@"turnWaiting") : NextOrbTurn(session,engine);
            expected.insert(expected.end(), {5,0,1});
            if (turn == 6) expected.push_back(4);
            Check(finished && engine->skillOrder == expected,
                "single Kenpachi requires three suppliers every puzzle, waits for Unohana readiness and preserves Kenpachi");
        }
        [session queueStop:@"end single Kenpachi sequencing fixture"];
    }
}
static void PlanSessionTests() {
    NarutoPlanTimingSessionTests();
    SingleKenpachiPlanSessionTests();
    KenpachiPlanTimingSessionTests();
    TemporaryPlanSessionTests();
    ConsumingAssistPlanSessionTests();
    NSDictionary *profile = PlanSessionProfile();
    {
        // 0.5.14 device report: native third opening skill finished after the
        // reader rejected its memory mapping. Recovery must not restart auto.
        FakeOrbEngine *failedEngine = [FakeOrbEngine new];
        PHOrbSession *failedSession = PlanSession(failedEngine, profile);
        for (unsigned i = 0; i < 3000 && failedEngine->skillOrder.size() < 3 &&
            [[failedSession snapshot][@"automatic"] boolValue]; ++i) Tick(failedSession, failedEngine, Frame());
        Check(failedEngine->skillOrder == std::vector<NSUInteger>({4,0,3}) &&
            [[failedSession snapshot][@"opening"][@"completed"] unsignedIntegerValue] == 2 &&
            [[failedSession snapshot][@"opening"][@"inFlight"] boolValue],
            "read-failure fixture has two confirmed opening steps and the third native use in flight");
        failedEngine->hangSkill = YES; failedEngine->failRead = YES;
        failedEngine->readFailureReason = @"戰鬥記憶體範圍未通過讀寫保護校驗";
        Tick(failedSession, failedEngine, Frame());
        NSDictionary *failure = [failedSession snapshot];
        Check(![failure[@"automatic"] boolValue] && [failure[@"message"] containsString:failedEngine->readFailureReason] &&
            [failure[@"lastReadIssue"][@"openingStep"] unsignedIntegerValue] == 3 &&
            ![failure[@"lastReadIssue"][@"valid"] boolValue] && !failedEngine->stages,
            "third-step unreadable mapping stops auto without interpreting zero phase/geometry as a real board");
        failedEngine->hangSkill = NO;
        for (unsigned i = 0; i < 10; ++i) Tick(failedSession, failedEngine, Frame());
        Check(failedEngine->live.automation.skillUses == 3 &&
            [[failedSession snapshot][@"opening"][@"completed"] unsignedIntegerValue] == 2,
            "native completion while unreadable is not acknowledged from fabricated state");
        failedEngine->failRead = NO;
        for (unsigned i = 0; i < 40; ++i) Tick(failedSession, failedEngine, Frame());
        NSDictionary *recovered = [failedSession snapshot];
        Check(![recovered[@"automatic"] boolValue] && [recovered[@"canStart"] boolValue] &&
            [recovered[@"opening"][@"completed"] unsignedIntegerValue] == 3 &&
            ![recovered[@"opening"][@"inFlight"] boolValue] && failedEngine->skillOrder.size() == 3 &&
            [recovered[@"message"] isEqual:failure[@"message"]] && !failedEngine->stages,
            "fresh receipt confirms the third skill after recovery while preserving stop cause and requiring explicit resume");
        [failedSession queueAutomatic];
        for (unsigned i = 0; i < 300 && failedEngine->skillOrder.size() < 4; ++i) Tick(failedSession, failedEngine, Frame());
        Check(failedEngine->skillOrder == std::vector<NSUInteger>({4,0,3,1}) && !failedEngine->stages,
            "explicit resume runs only opening step four and never replays the completed third skill");
        [failedSession queueStop:@"end third-opening read-failure fixture"];
    }
    // The fifth real opening skill resizes the board without necessarily
    // changing phase away from two. Acknowledge it, then await full geometry.
    for (unsigned scenario = 0; scenario < 9; ++scenario) {
        FakeOrbEngine *resizeEngine = [FakeOrbEngine new]; resizeEngine->resizeWithSkill = YES;
        PHOrbSession *resizeSession = PlanSession(resizeEngine,profile);
        for (unsigned i = 0; i < 3000 && !resizeEngine->live.boardTransition &&
            [[resizeSession snapshot][@"automatic"] boolValue]; ++i) Tick(resizeSession,resizeEngine,Frame());
        Check(resizeEngine->live.boardTransition && resizeEngine->skillOrder.size() == 5 &&
            [[resizeSession snapshot][@"opening"][@"completed"] unsignedIntegerValue] == 4 &&
            !resizeEngine->stages && [[resizeSession snapshot][@"automatic"] boolValue],
            "phase-2 resize keeps fifth opening skill in flight with no orb input or sixth activation");
        if (scenario == 0) {
            for (unsigned i = 0; i < 3000 && [[resizeSession snapshot][@"automatic"] boolValue] &&
                [[resizeSession snapshot][@"opening"][@"completed"] unsignedIntegerValue] < 6; ++i)
                Tick(resizeSession,resizeEngine,Frame());
            Check(resizeEngine->skillOrder == std::vector<NSUInteger>({4,0,3,1,2,5}) &&
                [[resizeSession snapshot][@"opening"][@"completed"] unsignedIntegerValue] == 6 &&
                resizeEngine->live.board.width == 7 && resizeEngine->live.board.height == 6 &&
                [[resizeSession snapshot][@"boardTransitionFrames"] unsignedIntegerValue] > 0 && !resizeEngine->stages,
                "six-step opening continues exactly once after resize returns a stable 7x6 board");
        } else if (scenario == 1) {
            [resizeSession queueStop:@"manual stop while resizing"];
            for (unsigned i = 0; i < 40; ++i) Tick(resizeSession,resizeEngine,Frame());
            Check(![[resizeSession snapshot][@"automatic"] boolValue] && resizeEngine->skillOrder.size() == 5 &&
                [[resizeSession snapshot][@"opening"][@"completed"] unsignedIntegerValue] == 5 && !resizeEngine->stages,
                "manual stop during resize records the finished fifth skill without starting the sixth");
            [resizeSession queueAutomatic];
            for (unsigned i = 0; i < 3000 && [[resizeSession snapshot][@"automatic"] boolValue] &&
                [[resizeSession snapshot][@"opening"][@"completed"] unsignedIntegerValue] < 6; ++i)
                Tick(resizeSession,resizeEngine,Frame());
            Check(resizeEngine->skillOrder.size() == 6 && resizeEngine->skillOrder.back() == 5 &&
                [[resizeSession snapshot][@"opening"][@"completed"] unsignedIntegerValue] == 6,
                "explicit resume after resizing starts only the sixth, never repeats the fifth");
        } else if (scenario == 2) {
            resizeEngine->hangResize = YES;
            for (unsigned i = 0; i < 1700 && [[resizeSession snapshot][@"automatic"] boolValue]; ++i)
                Tick(resizeSession,resizeEngine,Frame());
            Check(![[resizeSession snapshot][@"automatic"] boolValue] &&
                [[resizeSession snapshot][@"message"] containsString:@"逾時"] && resizeEngine->skillOrder.size() == 5 &&
                [[resizeSession snapshot][@"opening"][@"completed"] unsignedIntegerValue] == 4 && !resizeEngine->stages,
                "stuck resizing retains unconfirmed progress and stops at the bounded skill timeout");
        } else {
            PHBattleFrame changed = Frame();
            if (scenario == 3) changed.ready = false;
            if (scenario == 4) resizeEngine->live.input.rawActiveMask = 1;
            if (scenario == 5) ++resizeEngine->live.identity.entryHash[0];
            if (scenario == 6) resizeEngine->live.identity.multiplayer = 1;
            if (scenario == 7) resizeEngine->failRead = YES;
            if (scenario == 8) resizeEngine->live.present = false;
            Tick(resizeSession,resizeEngine,changed);
            Check(![[resizeSession snapshot][@"automatic"] boolValue] && resizeEngine->skillOrder.size() == 5 && !resizeEngine->stages,
                "foreground, input, identity, multiplayer, unreadable data and exit guards still stop during resizing");
        }
        [resizeSession queueStop:@"end resize regression fixture"];
    }
    std::printf("Opening resize regressions: 9 scenarios checked\n");
    FakeOrbEngine *engine = [FakeOrbEngine new]; PHOrbSession *session = PlanSession(engine,profile);
    const std::vector<NSUInteger> expected{4,0,3,1,2,5};
    for (unsigned i = 0; i < 3000 && [[session snapshot][@"automatic"] boolValue] &&
        [[session snapshot][@"opening"][@"completed"] unsignedIntegerValue] < 6; ++i) Tick(session,engine,Frame());
    Check(engine->skillOrder == expected && engine->live.automation.members[0].number == 14038 && !engine->stages,
        "six opening skills execute in article order, confirm transformation and send no orb input in between");
    engine->chosenSkill[4] = 64914;
    Check(UntilPhase(session,engine,@"turnWaiting") && engine->skillOrder.size() == 7 && engine->skillOrder.back() == 4,
        "a newly-ready body may run after its opening assist, then ordinary per-turn repetition protection applies");
    [session queueStop:@"fixture stop after opening"];
    NSDictionary *progress = [session snapshot][@"opening"];
    [session queueAutomatic];
    for (unsigned i = 0; i < 50; ++i) Tick(session,engine,Frame());
    Check([[session snapshot][@"opening"][@"completed"] isEqual:progress[@"completed"]] && engine->skillOrder.size() == 7,
        "a repeated start does not replay the opening or the same-turn loop skill");
    [session queueStop:@"end plan fixture"];

    engine = [FakeOrbEngine new]; session = PlanSession(engine,profile);
    engine->chosenSource[4] = PHOrbSkillBody;
    for (unsigned i = 0; i < 300 && [[session snapshot][@"automatic"] boolValue]; ++i) Tick(session,engine,Frame());
    Check(![[session snapshot][@"automatic"] boolValue] && engine->skillOrder.empty() && !engine->stages &&
        [[session snapshot][@"message"] containsString:@"開場第 1 步"], "wrong skill source stops at the current opening step without fallback or dragging");
    engine->chosenSource[4] = PHOrbSkillAssist; [session queueAutomatic];
    Check(UntilPhase(session,engine,@"openingWaiting") && engine->skillOrder.size() == 1,
        "an unavailable, unattempted opening step can be retried by explicit start");
    [session queueStop:@"manual stop during opening"];
    for (unsigned i = 0; i < 15; ++i) Tick(session,engine,Frame());
    Check([[session snapshot][@"opening"][@"completed"] unsignedIntegerValue] == 1 && engine->skillOrder.size() == 1,
        "a skill started before stopping can finish and update progress without starting the next skill");
    [session queueAutomatic];
    for (unsigned i = 0; i < 300 && engine->skillOrder.size() < 2; ++i) Tick(session,engine,Frame());
    Check(engine->skillOrder.size() == 2 && engine->skillOrder[1] == 0, "resume continues at the next confirmed opening step");
    [session queueStop:@"end resume fixture"];

    // Enemy CD delay: the player transformed slot 1 manually before ever
    // starting Auto. The visible 14038 form lets the opening resume at step 3
    // even mid-battle; later unready opening skills are skipped, not retried.
    for (bool unready : {false,true}) {
        engine = [FakeOrbEngine new];
        __block FakeOrbEngine *manual = engine;
        session = PlanSession(engine,profile,^{
            manual->live.automation.members[0].number = 14038; manual->transformAfterSkill[0] = 0;
            manual->live.automation.skillUses = 2; manual->live.moves = 0; manual->live.wave = 1;
            if (unready) manual->unavailableSkills[3] = YES;
        });
        for (unsigned i = 0; i < 3000 && [[session snapshot][@"automatic"] boolValue] &&
            [[session snapshot][@"opening"][@"completed"] unsignedIntegerValue] < 6; ++i) Tick(session,engine,Frame());
        const std::vector<NSUInteger> rest = unready ? std::vector<NSUInteger>{1,2,5} : std::vector<NSUInteger>{3,1,2,5};
        Check([[session snapshot][@"opening"][@"completed"] unsignedIntegerValue] == 6 && engine->skillOrder == rest && !engine->stages,
            unready ? "after a manual transform an unready opening skill is skipped and the rest continue"
                    : "a manual transform before Auto resumes the opening after the transform step mid-battle");
        [session queueStop:@"end manual transform fixture"];
    }

    for (bool stopped : {false,true}) {
        engine = [FakeOrbEngine new]; session = PlanSession(engine,profile); engine->failSkillAck = YES;
        if (stopped) {
            Check(UntilPhase(session,engine,@"openingWaiting"), "opening started before manual-stop receipt fixture");
            [session queueStop:@"manual stop before missing receipt"];
        }
        for (unsigned i = 0; i < 300; ++i) Tick(session,engine,Frame());
        ++engine->live.automation.skillUses; // An unrelated manual skill after the missing receipt.
        for (unsigned i = 0; i < 15; ++i) Tick(session,engine,Frame());
        [session queueAutomatic];
        for (unsigned i = 0; i < 30; ++i) Tick(session,engine,Frame());
        Check(engine->skillOrder.size() == 1 && [[session snapshot][@"opening"][@"completed"] unsignedIntegerValue] == 0 &&
            ![[session snapshot][@"automatic"] boolValue],
            "a missing opening receipt cannot be repaired by an unrelated later skill counter, even after stopping");
    }

    engine = [FakeOrbEngine new]; session = PlanSession(engine,profile); engine->rejectStartedSkill = YES;
    for (unsigned i = 0; i < 300 && [[session snapshot][@"automatic"] boolValue]; ++i) Tick(session,engine,Frame());
    for (unsigned i = 0; i < 12; ++i) Tick(session,engine,Frame());
    [session queueAutomatic];
    for (unsigned i = 0; i < 30; ++i) Tick(session,engine,Frame());
    Check(engine->skillOrder.size() == 1 && [[session snapshot][@"opening"][@"completed"] unsignedIntegerValue] == 0 &&
        ![[session snapshot][@"automatic"] boolValue] && !engine->stages,
        "uncertain activation cannot be replayed or silently inferred complete from a later counter");

    for (bool wrongAssist : {false,true}) {
        engine = [FakeOrbEngine new]; session = PlanSession(engine,profile);
        if (wrongAssist) ++engine->live.automation.members[5].assistCatalogID;
        else engine->live.wave = 1;
        for (unsigned i = 0; i < 30; ++i) Tick(session,engine,Frame());
        Check(![[session snapshot][@"automatic"] boolValue] && engine->skillOrder.empty() && !engine->stages,
            "a changed assist or a fresh start on a later floor never replays the opening");
    }
    engine = [FakeOrbEngine new]; session = PlanSession(engine,profile);
    engine->live.multiplayerDisabled = true; engine->live.identity.multiplayer = 1;
    for (unsigned i = 0; i < 20; ++i) Tick(session,engine,Frame());
    Check(engine->skillOrder.empty() && !engine->stages, "complete-plan config never enables multiplayer writes");
}

static void ExecutionTraceSessionTests() {
    FakeOrbEngine *engine = [FakeOrbEngine new]; engine->omitResolvingBoard = YES;
    PHOrbSession *session = [[PHOrbSession alloc] initWithEngine:engine];
    [session configureQuality:@"fast"];
    for (unsigned run = 0; run < 4; ++run) {
        engine->live.phase = 2; engine->live.moves = 0; engine->live.settled = true;
        Check(Preview(session,engine), "history fixture preview"); Execute(session);
        for (unsigned i = 0; i < 300 && [[session snapshot][@"busy"] boolValue]; ++i) Tick(session,engine,Frame());
        NSDictionary *record = [[session snapshot][@"executionHistory"] lastObject];
        Check([record[@"status"] isEqual:@"released"] && [record[@"releaseConfirmed"] boolValue] &&
            [record[@"releaseEvaluation"][@"goalsMet"] boolValue] && [record[@"observedBoard"][@"types"] count] == 30,
            "accepted release keeps the pre-release board and validation despite omitted resolving cells");
        Check([record[@"search"][@"quality"] isEqual:@"fast"] && [record[@"search"][@"budgetMS"] unsignedIntValue] == 120 &&
            [record[@"search"][@"evaluated"] unsignedIntValue] > 0 && [record[@"search"][@"searchPasses"] unsignedIntValue] > 0 &&
            [record[@"search"][@"exploredDepth"] unsignedIntValue] >= [record[@"confirmedSteps"] unsignedIntValue],
            "completed route history keeps its own search budget, effort and depth for later low-combo diagnosis");
        bool equal = true;
        for (unsigned cell = 0; cell < 30; ++cell) equal &= [record[@"observedBoard"][@"types"][cell] unsignedIntValue] == engine->live.board.types[cell];
        Check(equal, "retained release board is the last observed native board, not a zeroed phase-three snapshot");
    }
    Check([[session snapshot][@"executionHistory"] count] == 3, "actual route history is bounded to the last three accepted gestures");
    NSDictionary *retained = [[session snapshot][@"executionHistory"] lastObject];
    engine->live.phase = 2; engine->live.moves = 0;
    for (unsigned i = 0; i < 30; ++i) engine->live.board.types[i] = PHOrbPoison;
    [session queueOnce];
    for (unsigned i = 0; i < 2000 && [[session snapshot][@"busy"] boolValue]; ++i) Tick(session,engine,Frame());
    Check([[[session snapshot][@"executionHistory"] lastObject] isEqual:retained] &&
        [[session snapshot][@"message"] containsString:@"毒／猛毒消除最多 30 顆"] &&
        [[[session snapshot][@"searchTrace"][@"evaluation"] objectForKey:@"poisonErased"] unsignedIntValue] == 30 &&
        ![[session snapshot][@"startSent"] boolValue],
        "failed poison search preserves the last executed route, explains remaining poison and sends no input");
}
