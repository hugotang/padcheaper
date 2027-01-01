#include "orb_low_heart_fishing_fixture.h"

// Recreate the post-skill planning inputs. Neither stopped capture contains
// the live bonus proof, so use an explicit +2 fixture and a missing-proof case.
static void RecordedLowHeartPlanningSessions() {
    enum Example { G52, G95, G95Debit, G95Tight, MissingBonus };
    for (auto example : {G52,G95,G95Debit,G95Tight,MissingBonus}) {
        const bool small = example == G52 || example == MissingBonus;
        auto board = small ? RecordedLowHeartG52() : RecordedLowHeartG95();
        auto engine = [[FakeOrbEngine alloc] initWithWidth:board.width height:board.height];
        auto &state = engine->live;
        for (unsigned i = 0; i < board.width * board.height; ++i) {
            board.tokens[i] = state.board.tokens[i];
            board.x[i] = state.board.x[i]; board.y[i] = state.board.y[i];
        }
        state.board = board;
        state.identity.dungeon = 7854; state.identity.floor = 1; state.wave = small ? 18 : 5;
        state.automation.hp = small ? 110135 : 327207; state.automation.maximumHP = small ? 220270 : 660810;
        state.thorns = {state.automation.hp,state.automation.maximumHP,0,true};
        state.fps = 30; state.remainingFrames = 420;
        state.spinnerCountdownKnown = state.orbMotionKnown = true;
        state.spinnerPeriodFrames = 30; state.spinnerCountdown = small ? 27 : 8;
        state.firstSwapPending = small || example == G95Debit || example == G95Tight;
        state.firstSwapModifierTenths = example == G95Tight ? 32 : state.firstSwapPending ? 10 : 0;
        state.leadersValid = true; state.automation.skillUses = 2;
        state.leaderNumbers[0] = state.automation.members[0].number = 14510;
        state.leaderNumbers[1] = state.automation.members[5].number = 14501;
        auto &leader = state.assistRecovery;
        leader.leaderSignature = 77; leader.leaderSkillIDs[0] = 67881; leader.leaderSkillIDs[1] = 67851;
        leader.leaderGoalsKnown = leader.leaderShieldKnown = leader.leaderAttackGoalsKnown = leader.leaderAttackFloorKnown = true;
        leader.heartFourKnown = leader.attackAwakeningsKnown = true; leader.heartFourProviders = 4;
        leader.leaderMinimumTotalCombo = leader.leaderShieldMinimumCombo = 6;
        leader.leaderAttackGoals.items[leader.leaderAttackGoals.count++] = {PHOrbGoalPureColumn,8,1,0};
        leader.leaderShieldGoals.items[leader.leaderShieldGoals.count++] = {PHOrbGoalMatch,8,1,3};
        leader.leaderShieldGoals.items[leader.leaderShieldGoals.count++] = {PHOrbGoalMatch,32,1,3};
        leader.leaderGoals = leader.leaderShieldGoals;
        leader.leaderGoals.items[leader.leaderGoals.count++] = leader.leaderAttackGoals.items[0];
        leader.leaderRecoveryGoals.items[leader.leaderRecoveryGoals.count++] = {PHOrbGoalMatch,8,2,3};
        leader.leaderRecoverySkillUses = 2;
        state.enemyCombo.bonus.valid = example != MissingBonus;
        state.enemyCombo.adjustmentTurns = 1; state.enemyCombo.adjustment = 2;
        PHOrbGoalSet recipe{};
        recipe.items[recipe.count++] = {PHOrbGoalPureColumn,8,2,0};
        recipe.items[recipe.count++] = {PHOrbGoalPureColumn,4,1,0};
        recipe.items[recipe.count++] = {PHOrbGoalFour,32,1,0};
        NSMutableDictionary *settings = [AssistSettings(YES,PHOrbGoalsJSON(&recipe)) mutableCopy];
        settings[@"quality"] = @"thorough"; settings[@"recovery"] = HeartPolicy(50,1,@"four");
        settings[@"diagonal"] = settings[@"allowThornFishing"] = @YES;
        settings[@"ignoreComboAbsorb"] = settings[@"allowThornsWithHeartMatch"] = @(small);
        settings[@"thornComboPriority"] = settings[@"allowPoisonWithHeartFour"] = @(small);
        auto session = HeartSession(engine,settings);
        if (example == MissingBonus) {
            const bool stopped = UntilPhase(session,engine,@"stopped");
            NSDictionary *trace = session.snapshot[@"searchTrace"];
            Check(stopped && !engine->stages && engine->enemyComboReads && ![trace[@"solverStarted"] boolValue] &&
                [trace[@"turnObjectives"][@"teamTurnTier"] isEqual:@"recipe"] &&
                [trace[@"totalCombo"][@"blocker"] isEqual:@"total-combo-state-unavailable"],
                "ignoring absorption and allowing heart exchanges cannot bypass missing total-Combo evidence");
            continue;
        }
        const bool started = UntilSolveStarts(session,engine);
        NSDictionary *trace = session.snapshot[@"searchTrace"], *objectives = trace[@"turnObjectives"];
        recipe.items[recipe.count++] = {PHOrbGoalCombo,0,4,0};
        Check(started && !engine->stages && [trace[@"solverStarted"] boolValue] && [trace[@"budgetMS"] isEqual:@800] &&
            [objectives[@"teamTurnTier"] isEqual:@"recipe"] && [objectives[@"teamTurnOriginalGoals"] isEqual:settings[@"goals"]] &&
            [objectives[@"recoveryInventory"][@"missing"] isEqual:@(small ? 1 : 2)] &&
            [trace[@"timing"][@"moveBudgetFrames"] isEqual:@(example == G95Tight ? 324 : state.firstSwapPending ? 390 : 420)] &&
            [trace[@"ordinarySearchSkipped"] isEqual:@"recovery-heart-exchange-required"] &&
            [trace[@"multiFishingEligibilityReason"] isEqual:@"eligible"] &&
            [trace[@"totalCombo"][@"target"] isEqual:@6] && [trace[@"totalCombo"][@"minimumActual"] isEqual:@4] &&
            [trace[@"comboFirstWaveRequired"] boolValue] && [trace[@"goals"] isEqual:PHOrbGoalsJSON(&recipe)],
            "G52 and G95 reach the worker with all three shapes, the first-wave Combo floor and the actual heart deficit");
        if (example == G95Debit) {
            const bool armed = UntilPhase(session,engine,@"arming");
            NSDictionary *selected = session.snapshot[@"searchTrace"];
            Check(armed && !engine->stages && [selected[@"generation"] isEqual:trace[@"generation"]] &&
                [selected[@"turnObjectives"][@"teamTurnTier"] isEqual:@"recipe"] && [selected[@"fishingExchanges"] count] == 2 &&
                [selected[@"evaluation"][@"goalsMet"] boolValue] && [selected[@"colorPhases"][@"originalLeaderMet"] isEqual:@YES] &&
                [selected[@"evaluation"][@"heartFours"] isEqual:@1] && [selected[@"evaluation"][@"firstWaveCombos"] unsignedIntValue] >= 4,
                "G95 retains the full recipe after a synthetic 30-frame debit with a wood return");
        }
        if (example == G95Tight) {
            // 324 frames allow 22 moves after the best wood return. Keep the
            // original leader retry case under this stricter synthetic clock.
            const bool armed = UntilPhase(session,engine,@"arming");
            NSDictionary *snapshot = session.snapshot, *failed = snapshot[@"lastFailedSearch"];
            NSDictionary *retry = snapshot[@"searchTrace"], *turn = retry[@"turnObjectives"];
            NSDictionary *fallback = turn[@"teamTurnFallback"];
            Check(armed && !engine->stages && [failed[@"generation"] isEqual:trace[@"generation"]] &&
                [failed[@"status"] isEqual:@"goals-unmet"] && [failed[@"selectedStatus"] isEqual:failed[@"status"]] &&
                [failed[@"closestFailedAttempt"] count] && [failed[@"evaluation"][@"hazardsSafe"] boolValue] &&
                [failed[@"fishingExchanges"] count] == 2 && ![failed[@"evaluation"][@"goalsMet"] boolValue] &&
                [fallback[@"generation"] isEqual:failed[@"generation"]] && [fallback[@"status"] isEqual:failed[@"status"]] &&
                [fallback[@"maximumStepsAtMinimum"] isEqual:@22] &&
                [fallback[@"minimumExchanges"] isEqual:@2] && [fallback[@"availableFrames"] isEqual:@324],
                "the failed G95 recipe retains the two-take candidate and its own clock before fallback");
            Check([turn[@"teamTurnTier"] isEqual:@"leader-attack"] &&
                [turn[@"recoveryInventory"][@"requiredTakes"] isEqual:@2] && [retry[@"fishingExchanges"] count] == 2 &&
                [retry[@"colorPhases"][@"originalLeaderMet"] isEqual:@YES] && [retry[@"evaluation"][@"heartFours"] isEqual:@1] &&
                [retry[@"evaluation"][@"firstWaveCombos"] unsignedIntValue] >= 4 && [retry[@"evaluation"][@"hazardsSafe"] boolValue],
                "the automatic retry keeps the real leader clauses, total Combo and both missing hearts");
        }
        [session queueStop:@"recorded planning entry checked"]; Tick(session,engine,Frame());
        Check(!engine->stages && !engine->releases,"cancelled planning cannot touch either recorded board");
    }
}

static FakeOrbEngine *SingleHeartEngine(unsigned frames) {
    // 4 -> 9 adds the fourth heart to 1/2/3. An explicit exchange exits to 8.
    auto engine = [[FakeOrbEngine alloc] initWithWidth:5 height:4];
    auto &state = engine->live; auto &board = state.board;
    board.spinnerMask = UINT64_C(1) << 9; board.spinnerColors = 63; board.fixedStart = 5;
    board.tapeMask = ((UINT64_C(1) << 20) - 1) & ~((UINT64_C(1) << 4) | (UINT64_C(3) << 8));
    for (unsigned i = 0; i < 20; ++i) {
        board.types[i] = i >= 1 && i <= 3 ? 5 : uint8_t(i % 5);
        board.flags[i] = board.tapeMask & (UINT64_C(1) << i) ? PHOrbFlagTape : 0;
    }
    board.types[8] = 2;
    state.automation.hp = state.thorns.hp = 400;
    state.fps = 30; state.remainingFrames = frames;
    state.spinnerCountdownKnown = state.orbMotionKnown = true;
    state.spinnerCountdown = state.spinnerPeriodFrames = 30;
    return engine;
}

static NSDictionary *SelectedFishingAttempt(NSDictionary *trace) {
    NSArray<NSDictionary *> *attempts = trace[@"candidateAttempts"];
    const NSUInteger selected = [trace[@"selectedAttemptIndex"] unsignedIntegerValue];
    return trace[@"selectedAttemptIndex"] && selected < attempts.count ? attempts[selected] : nil;
}

static void SingleHeartClockSession() {
    // One bounded exchange needs 185 frames. A whole 180-frame cycle plus
    // movement would need 196.
    auto engine = SingleHeartEngine(190);
    auto session = HeartSession(engine,HeartSettings(HeartPolicy(40,1,@"four"),@[]));
    const bool armed = UntilPhase(session,engine,@"arming");
    NSDictionary *trace = session.snapshot[@"searchTrace"];
    Check(armed && !engine->stages && [trace[@"multiFishingSelected"] boolValue] &&
        [trace[@"path"] isEqual:@[@4,@9,@8]] && [trace[@"fishingExchanges"] count] == 1 &&
        [SelectedFishingAttempt(trace)[@"requiredFrames"] isEqual:@185],
        "the one-heart preflight, search and arming share the bounded continuous wait model");
    [session queueStop:@"single-heart budget checked"];

    // Here the low-HP policy already has its three hearts. The independent
    // exact-four recipe may use a single take past an unrelated locked cell.
    engine = SingleHeartEngine(420);
    engine->live.board.flags[19] |= PHOrbFlagLocked;
    PHOrbGoalSet exact{};
    exact.items[exact.count++] = {PHOrbGoalExact,32,1,4};
    NSMutableDictionary *settings = [AssistSettings(NO,PHOrbGoalsJSON(&exact)) mutableCopy];
    settings[@"recovery"] = HeartPolicy();
    session = HeartSession(engine,settings);
    const bool single = UntilPhase(session,engine,@"arming");
    trace = session.snapshot[@"searchTrace"];
    NSDictionary *inventory = trace[@"turnObjectives"][@"recoveryInventory"];
    Check(single && !engine->stages && [inventory[@"policyRequired"] isEqual:@3] && [inventory[@"required"] isEqual:@4] &&
        [inventory[@"missing"] isEqual:@1] && [inventory[@"requiredTakes"] isEqual:@0] && [inventory[@"takeLimit"] isEqual:@1] &&
        !trace[@"ordinarySearchSkipped"] && [trace[@"fishing"] boolValue] && ![trace[@"multiFishingSelected"] boolValue] &&
        [trace[@"fishColor"] isEqual:@5] && [trace[@"path"] isEqual:@[@4,@9]],
        "an independent heart recipe keeps the original one-take path when the recovery policy is already funded");
    [session queueStop:@"existing single-take path checked"];

    enum SingleCase { RemoteLock, MinimumFour, HeldDonor };
    for (auto scenario : {RemoteLock,MinimumFour,HeldDonor}) {
        engine = SingleHeartEngine(420);
        auto &board = engine->live.board;
        if (scenario == RemoteLock) board.flags[19] |= PHOrbFlagLocked;
        if (scenario == MinimumFour) board.minErase = engine->live.minErase = 4;
        if (scenario == HeldDonor) {
            board.tapeMask |= UINT64_C(1) << 8;
            board.flags[8] |= PHOrbFlagTape;
        }
        session = HeartSession(engine,HeartSettings(HeartPolicy(40,1,@"four"),@[]));
        const bool policySingle = UntilPhase(session,engine,@"arming");
        trace = session.snapshot[@"searchTrace"];
        inventory = trace[@"turnObjectives"][@"recoveryInventory"];
        Check(policySingle && !engine->stages && [inventory[@"requiredTakes"] isEqual:@1] && [inventory[@"takeLimit"] isEqual:@1] &&
            ![trace[@"multiFishingSelected"] boolValue] && [trace[@"fishing"] boolValue] && [trace[@"fishColor"] isEqual:@5] &&
            [trace[@"path"] isEqual:@[@4,@9]] && [trace[@"evaluation"][@"heartFours"] isEqual:@1],
            "a single take can finish on the source despite a remote lock, a four-orb minimum or only the held donor");
        [session queueStop:@"conditional single-take path checked"];
    }

    for (bool continuation : {false,true}) {
        engine = SingleHeartEngine(420);
        auto &state = engine->live;
        const auto team = state.automation;
        if (continuation) SetSessionContinuation(engine,1);
        else SetMultiplayer(engine,3,1);
        state.automation = team; state.automation.window = false;
        NSDictionary *recipe = @{@"available":@YES,@"goals":PHOrbGoalsJSON(&exact)};
        NSDictionary *turn = PHOrbPlanForRecoveryTurn(recipe,HeartPolicy(),&state,YES);
        NSDictionary *plan = PHOrbPlanWithRecoveryInventory(turn,&state,1);
        Check([plan[@"available"] boolValue] && [plan[@"recoveryInventory"][@"requiredTakes"] isEqual:@0] &&
            [plan[@"recoveryInventory"][@"takeLimit"] isEqual:@0] && [plan[@"goals"] containsObject:recipe[@"goals"][0]],
            "a funded policy preserves the existing local one-shot planner for a separate exact shape");
        turn = PHOrbPlanForRecoveryTurn(recipe,HeartPolicy(40,1,@"four"),&state,YES);
        Check(![PHOrbPlanWithRecoveryInventory(turn,&state,1)[@"available"] boolValue],
            "a 3P window or continuation cannot opt into solo low-HP exchanges");
    }
}

static void SingleLightClockSessions() {
    PHOrbGoalSet goals{};
    goals.items[goals.count++] = {PHOrbGoalFour,8,1,0};
    for (unsigned frames : {190u,185u}) {
        auto engine = SingleHeartEngine(frames);
        auto &live = engine->live;
        live.automation.hp = live.thorns.hp = 1000;
        for (unsigned i = 0; i < 20; ++i) live.board.types[i] = i >= 1 && i <= 3 ? 3 : 2;
        auto session = AssistSession(engine,AssistSettings(NO,PHOrbGoalsJSON(&goals)));
        const bool fits = frames > 185;
        const bool ready = UntilPhase(session,engine,fits ? @"arming" : @"stopped");
        NSDictionary *state = session.snapshot, *trace = state[@"searchTrace"];
        Check(ready && !engine->stages && !engine->releases && ![state[@"recoveryActive"] boolValue] &&
            [trace[@"goals"] isEqual:PHOrbGoalsJSON(&goals)] && [trace[@"timing"][@"moveBudgetFrames"] isEqual:@(frames)],
            "ordinary light fishing requires strictly more than the reserved 185 frames before touch");
        if (fits) {
            NSDictionary *change = [trace[@"fishingExchanges"] firstObject];
            Check([trace[@"fishingEligibilityReason"] isEqual:@"eligible"] &&
                [trace[@"singleFishingEligibilityReason"] isEqual:@"insufficient-time"] &&
                [trace[@"multiFishingSelected"] boolValue] && [trace[@"path"] isEqual:@[@4,@9,@8]] &&
                [trace[@"fishingExchanges"] count] == 1 && [change[@"take"] isEqual:@3] && [change[@"leave"] isEqual:@2] &&
                [SelectedFishingAttempt(trace)[@"requiredFrames"] isEqual:@185] && [trace[@"evaluation"][@"goalsMet"] boolValue] &&
                ([trace[@"evaluation"][@"firstWaveFourColors"] unsignedIntValue] & 8),
                "a short ordinary clock can arm the bounded light exchange and replay its first-wave four");
        } else {
            Check(![state[@"executionHistory"] count] && !engine->allowedSpinnerCell && ![trace[@"multiFishingSelected"] boolValue],
                "an exact-budget light exchange leaves no gesture or spinner entry permission");
        }
        [session queueStop:@"single-light budget checked"];
    }
}

static void MixedColorFishingSessions() {
    // Cell 7 cycles through all six colors. Witnesses for fire/heart, water/dark
    // and light/wood are 11-7-3-7-2, 1-7-6-7-8 and 13-7-2-7-8 respectively.
    const uint8_t cells[] = {1,5,1,2,2, 1,5,2,0,3, 1,4,3,0,3, 1,4,4,4,3};
    const uint8_t lengths[] = {3,6,3,5,5,3};
    struct Pair { unsigned first, second; bool lowHP; };
    const Pair cases[] = {{0,5,false},{0,5,true},{1,4,false},{3,2,false}};
    for (const auto &pair : cases) {
        auto engine = [[FakeOrbEngine alloc] initWithWidth:5 height:4];
        auto &live = engine->live; auto &board = live.board;
        std::copy(std::begin(cells),std::end(cells),board.types);
        board.spinnerMask = UINT64_C(1) << 7; board.spinnerColors = 63;
        for (unsigned i = 0; i < 20; ++i) if (i >= 15 || i % 5 == 0 || i % 5 == 4) {
            board.tapeMask |= UINT64_C(1) << i; board.flags[i] = PHOrbFlagTape;
        }
        live.spinnerTurns = 4; live.spinnerPeriodFrames = live.spinnerCountdown = 10;
        live.spinnerCountdownKnown = live.orbMotionKnown = true;
        live.fps = 60; live.remainingFrames = 198; // Covers even two all-phase waits.
        live.firstSwapPending = true; engine->nativeFirstSwapFrames = live.remainingFrames;
        engine->nativeSpinnerTiming = YES; engine->nativeSettleFrames = 12;
        auto &leader = live.assistRecovery;
        leader.leaderSignature = 77; leader.leaderGoalsKnown = true;
        for (unsigned color : {pair.first,pair.second}) {
            if (pair.lowHP && color == 5) continue;
            leader.leaderGoals.items[leader.leaderGoals.count++] = {PHOrbGoalExact,uint8_t(1u << color),1,lengths[color]};
        }
        PHOrbGoalSet expected = leader.leaderGoals;
        NSMutableDictionary *settings = [AssistSettings(NO) mutableCopy];
        settings[@"quality"] = @"thorough"; settings[@"diagonal"] = @YES;
        if (pair.lowHP) {
            // Only the injured turn adds hearts here. Crediting +1 for a heart
            // link makes its first-wave removal mandatory alongside the attack.
            live.automation.hp = live.thorns.hp = 400;
            settings[@"recovery"] = HeartPolicy(); settings[@"minimumTotalCombo"] = @3;
            auto &bonus = live.enemyCombo.bonus; bonus.valid = true; bonus.count = 1;
            bonus.effects[0] = {32,1,PHOrbComboLink,0,3,{}};
            expected.items[expected.count++] = {PHOrbGoalMatch,32,1,3};
            expected.items[expected.count++] = {PHOrbGoalCombo,0,2,0};
            expected.bonusFirstWave = expected.comboFirstWave = true;
        }
        auto session = AssistSession(engine,settings);
        const bool armed = UntilPhase(session,engine,@"arming");
        NSDictionary *state = session.snapshot, *trace = state[@"searchTrace"];
        NSDictionary *attempt = SelectedFishingAttempt(trace), *grid = trace[@"colorPhases"];
        NSArray<NSDictionary *> *changes = trace[@"fishingExchanges"];
        Check(armed && !engine->stages && [state[@"recoveryActive"] isEqual:@(pair.lowHP)] &&
            [trace[@"goals"] isEqual:PHOrbGoalsJSON(&expected)] && [trace[@"multiFishingSelected"] boolValue] &&
            [trace[@"fishCell"] isEqual:@7] && changes.count == 2 && [attempt[@"minimumExchanges"] isEqual:@2] &&
            [attempt[@"minimumRequiredFrames"] isEqual:@154] && [attempt[@"requiredFrames"] unsignedIntValue] >= 154 &&
            [attempt[@"requiredFrames"] unsignedIntValue] < live.remainingFrames,
            "Auto preserves both color requirements and reserves two exchanges before pickup");
        if (!armed) { [session queueStop:@"mixed-color fixture did not arm"]; continue; }
        if (pair.lowHP)
            Check([state[@"goalPlan"][@"recoveryInventory"][@"requiredTakes"] isEqual:@1] &&
                [trace[@"evaluation"][@"bonusTriggersFirstWaveRequired"] boolValue],
                "the low-HP heart take and its Combo credit accompany the missing attack color");
        for (unsigned color : {pair.first,pair.second}) {
            unsigned minimum = 0, maximum = 0;
            PHOrbColorCountRange(&board,color,&minimum,&maximum);
            Check(minimum + 1 == lengths[color] && maximum == lengths[color] &&
                [attempt[@"take"] count] == 6 && [attempt[@"take"][color] isEqual:@1] &&
                [attempt[@"leave"] count] == 6 && [attempt[@"leave"][color] isEqual:@0],
                "each one-orb deficit is taken once and funded by another color");
#ifdef PH_ORB_RUST_SHADOW
            NSArray *colors = trace[@"rustInventory"][@"colors"];
            Check([trace[@"rustInventory"][@"summarySource"] isEqual:@"rust"] && colors.count == 6 &&
                [colors[color][@"orbs"] isEqual:@(lengths[color])] && [colors[color][@"missing"] isEqual:@1],
                "Rust reports each mixed-color deficit against the starting board");
#endif
        }
        const unsigned required = (1u << pair.first) | (1u << pair.second);
        Check([grid[@"phases"] count] == 6 && [grid[@"originalLeaderMet"] isEqual:@YES] &&
            [trace[@"evaluation"][@"hazardsSafe"] boolValue],"all six replay phases retain the leader and pass safety checks");
        for (NSDictionary *phase in grid[@"phases"])
            Check([phase[@"goalsMet"] boolValue] && ([phase[@"firstWaveColors"] unsignedIntValue] & required) == required,
                "each independent exit color still removes both required groups on the first wave");

        for (unsigned frame = 0; frame < 600 && !engine->releases && [session.snapshot[@"busy"] boolValue]; ++frame)
            Tick(session,engine,Frame(),1.0 / 60);
        state = session.snapshot;
        NSDictionary *record = [state[@"executionHistory"] lastObject];
        NSArray<NSDictionary *> *entries = record[@"fishEntries"];
        unsigned taken = 0;
        for (NSUInteger i = 0; i < std::min(entries.count,changes.count); ++i) {
            NSDictionary *entry = entries[i], *change = changes[i];
            const unsigned color = [entry[@"color"] unsignedIntValue];
            if (color < PHOrbBasicTypes) taken |= 1u << color;
            NSArray *exitTypes = entry[@"exitBoard"][@"types"];
            Check([entry[@"step"] isEqual:change[@"entry"]] && [entry[@"color"] isEqual:change[@"take"]] &&
                [entry[@"confirmed"] boolValue] && [entry[@"exitConfirmed"] boolValue] &&
                exitTypes.count == 20 && [exitTypes[7] isEqual:change[@"leave"]],
                "each observed take and donor exit matches its planned exchange in execution order");
        }
        PHOrbEvaluation actual{};
        Check([state[@"phase"] isEqual:@"turnWaiting"] && [state[@"completed"] isEqual:@1] &&
            [record[@"generation"] isEqual:trace[@"generation"]] && entries.count == 2 && taken == required &&
            [record[@"releaseConfirmed"] boolValue] && [record[@"releaseEvaluation"][@"goalsMet"] boolValue] &&
            PHOrbEvaluate(board,expected,actual) && actual.goalsMet && actual.hazardsSafe &&
            (actual.firstWaveColors & required) == required && engine->releases == 1 && !live.dragged && !engine->allowedSpinnerCell,
            "the actual released board satisfies both shortages in every phase before crediting Auto");
        [session queueStop:@"mixed-color fishing fixture complete"];
    }
}

// The saved Combo recipe has no heart goal. At 400/1000 HP the policy alone
// requires four hearts. Only two are fixed and a single phase can show three.
static void TestLowHeartFishingSession(void) {
    RecordedLowHeartPlanningSessions();
    SingleHeartClockSession();
    SingleLightClockSessions();
    MixedColorFishingSessions();
    enum Scenario { SoloAuto, SmartOnce, AssistL, ThornAllowed, ChangedHP, ChangedCombo,
        ShortClock, NoHeart, NoDonor, Locked, Taped, ThornDenied };
    for (auto scenario : {SoloAuto, SmartOnce, AssistL, ThornAllowed, ChangedHP, ChangedCombo,
        ShortClock, NoHeart, NoDonor, Locked, Taped, ThornDenied}) {
        auto engine = MultiFishingSessionEngine(false,scenario == NoHeart ? 5 : 36);
        auto &live = engine->live;
        live.automation.hp = live.thorns.hp = 400;
        if (scenario == AssistL) {
            SetLightAssistRecovery(engine,2);
            for (unsigned cell : {17u,23u,27u,28u,29u}) live.board.types[cell] = 3;
        }
        live.assistRecovery.leaderSignature = 77;
        live.assistRecovery.leaderGoalsKnown = true;
        if (scenario == NoHeart || scenario == ShortClock) {
            live.assistRecovery.leaderAttackFloorKnown = true;
            live.assistRecovery.leaderGoals.count = 1;
            live.assistRecovery.leaderGoals.items[0] = {PHOrbGoalMatch,4,1,3};
        }
        if (scenario == ShortClock) live.remainingFrames = 90; // One exchange fits, two require at least 110 frames.
        // Neither the fixed hand nor the two reachable exits can donate.
        if (scenario == NoDonor) live.board.types[7] = live.board.types[8] = live.board.types[15] = 1;
        if (scenario == Locked) live.board.flags[8] |= PHOrbFlagLocked;
        if (scenario == Taped) {
            live.board.tapeMask |= live.board.spinnerMask;
            live.board.flags[14] |= PHOrbFlagTape;
        }
        if (scenario == ThornAllowed || scenario == ThornDenied) {
            live.board.flags[8] |= PHOrbFlagThorn;
            live.board.thornDamage[8] = 4;
        }
        NSMutableDictionary *settings = [HeartSettings(HeartPolicy(40,1,@"four"),@[]) mutableCopy];
        settings[@"diagonal"] = @YES;
        settings[@"assistRecoveryL"] = @(scenario == AssistL);
        settings[@"allowThornFishing"] = @(scenario == ThornAllowed);
        if (scenario == ChangedCombo) {
            live.enemyCombo.bonus.valid = true;
            settings[@"minimumTotalCombo"] = @1;
        }
        const bool smart = scenario == SmartOnce;
        auto session = smart ? TeamOnceSession(engine,settings) : HeartSession(engine,settings);
        const bool blocked = scenario == ShortClock || scenario == NoHeart || scenario == NoDonor ||
            scenario == Locked || scenario == Taped || scenario == ThornDenied;
        const bool ready = UntilPhase(session,engine,blocked ? @"stopped" : @"arming");
        NSDictionary *state = session.snapshot, *trace = state[@"searchTrace"];
        NSDictionary *inventory = state[@"goalPlan"][@"recoveryInventory"];
        Check(ready && !engine->stages && [state[@"recoveryActive"] boolValue] && [state[@"goals"] isEqual:@[]] &&
            [inventory[@"guaranteed"] isEqual:@2] && [inventory[@"required"] isEqual:@4] && [inventory[@"missing"] isEqual:@2] &&
            [inventory[@"policyRequired"] isEqual:@4] && [inventory[@"requiredTakes"] isEqual:@2] &&
            [trace[@"turnObjectives"][@"recoveryInventory"] isEqual:inventory],
            "low HP adds the two-heart shortage to this turn before any input");
        if (!ready) { [session queueStop:@"low-HP fixture did not reach its expected phase"]; continue; }
#ifdef PH_ORB_RUST_SHADOW
        NSDictionary *rust = trace[@"rustInventory"];
        NSArray *colors = rust[@"colors"];
        Check([rust[@"generation"] isEqual:trace[@"generation"]] && [rust[@"status"] isEqual:@"match"] &&
            [rust[@"summarySource"] isEqual:@"rust"] && colors.count == PHOrbBasicTypes &&
            [colors[5][@"minimum"] isEqual:@2] && [colors[5][@"maximum"] isEqual:inventory[@"possible"]] &&
            [colors[5][@"orbs"] isEqual:@4] && [colors[5][@"missing"] isEqual:@2] &&
            [[state[@"spinnerHistory"] lastObject][@"rustInventory"] isEqual:rust],
            "Rust counts the starting hearts and merged goals of the same solved or blocked generation");
#else
        Check(!trace[@"rustInventory"] && ![state[@"spinnerHistory"] lastObject][@"rustInventory"],
            "a C++-only Session does not publish a Rust inventory comparison");
#endif
        if (blocked) {
            Check([inventory[@"takeLimit"] isEqual:@(scenario == ShortClock || scenario == Locked ? 1 : 0)] &&
                [trace[@"status"] isEqual:@"planning-blocked"] && [trace[@"solverStarted"] isEqual:@NO] &&
                ![state[@"executionHistory"] count] && !engine->releases && !engine->allowedSpinnerCell,
                "short clock, missing color or donor, lock, taped source or disabled thorn fishing stops before search and touch");
            if (scenario == NoHeart || scenario == ShortClock) {
                if (scenario == ShortClock)
                    Check([trace[@"fishingEligibilityReason"] isEqual:@"insufficient-time"] &&
                        [trace[@"multiFishingEligibilityReason"] isEqual:@"insufficient-time"],
                        "a two-heart shortage cannot qualify through a shorter single-entry clock");
                NSDictionary *fallback = state[@"goalPlan"][@"teamTurnFallback"];
                Check([fallback[@"fishingBlocker"] isEqual:scenario == NoHeart ? @"missing-spinner-color" : @"insufficient-time"] &&
                    [fallback[@"fixedColorDeficits"] isEqual:@[@0,@0,@0,@0,@0,@2]] && ![fallback[@"minimumTakeOptions"] count] &&
                    fallback[@"minimumExchanges"] == NSNull.null && fallback[@"maximumStepsAtMinimum"] == NSNull.null &&
                    [fallback[@"message"] containsString:@"心 2 顆"] && ![fallback[@"message"] containsString:@"至少撈"],
                    "ineligible sources report the deficit and blocker without inventing takes or route depth");
            }
            continue;
        }
        Check([trace[@"onceSmartPlanning"] isEqual:@(smart)] && [inventory[@"possible"] isEqual:@3] &&
            [trace[@"ordinarySearchSkipped"] isEqual:@"recovery-heart-exchange-required"] &&
            [trace[@"candidateAttempts"] isEqual:trace[@"multiFishingAttempts"]] && [trace[@"multiFishingSelected"] boolValue] &&
            [trace[@"fishingExchanges"] count] == 2 && [trace[@"fishCell"] isEqual:@14],
            "Auto and bound smart once search only continuous exchange plans for the mandatory heart four");
        if (scenario == AssistL) {
            NSDictionary *choice = state[@"goalPlan"][@"assistRecoveryChoice"];
            Check([choice[@"multiFishing"] boolValue] && [choice[@"counts"][3] isEqual:@1] &&
                [choice[@"predictedTurns"] isEqual:@2] && [choice[@"goals"] isEqual:trace[@"goals"]] && [trace[@"goalCount"] isEqual:@2],
                "funding the heart four must also retain the required light L from the live provider");
#ifdef PH_ORB_RUST_SHADOW
            Check([rust[@"goals"] isEqual:choice[@"goals"]] && colors.count == PHOrbBasicTypes &&
                [colors[3][@"shapeOrbs"] isEqual:@5] && [colors[3][@"minimum"] isEqual:@5],
                "the final inventory includes the L allocated only after planning the heart takes");
#endif
        }
        const NSUInteger pathCount = [trace[@"path"] count];
        for (unsigned frame = 0; frame < 600 && !engine->releases && [session.snapshot[@"busy"] boolValue]; ++frame) {
            Tick(session,engine,Frame(),1.0 / 60);
            if (live.dragged && live.moves + 1 == pathCount) {
                if (scenario == ChangedHP) live.automation.hp = 401;
                // Retarget each frame while the last donor settles. Running reads
                // once per frame and the release recheck reads again in that frame.
                if (scenario == ChangedCombo) engine->changeComboSourceAtRead = engine->enemyComboReads + 2;
            }
        }
        state = session.snapshot;
        NSDictionary *record = [state[@"executionHistory"] lastObject], *summary = [state[@"spinnerHistory"] lastObject];
        NSArray *entries = record[@"fishEntries"];
        Check([record[@"scope"] isEqual:smart ? @"once" : @"continuous"] && [record[@"generation"] isEqual:trace[@"generation"]] &&
            [summary[@"generation"] isEqual:record[@"generation"]] && entries.count == 2 && live.moves + 1 == pathCount &&
            [record[@"confirmedSteps"] isEqual:@(live.moves)] && engine->releases == 1 && [record[@"releaseConfirmed"] boolValue] &&
            !live.dragged && !engine->allowedSpinnerCell && !engine->skillAttempts,
            "both real exchanges precede a single acknowledged release and revoke the entry gate");
        for (NSDictionary *entry in entries) {
            NSArray *exitTypes = entry[@"exitBoard"][@"types"];
            Check([entry[@"cell"] isEqual:@14] && [entry[@"color"] isEqual:@5] && [entry[@"confirmed"] boolValue] &&
                [entry[@"exitConfirmed"] boolValue] && exitTypes.count == 30 && [exitTypes[14] isEqual:@2],
                "each take extracts a heart and confirms its own wood donor");
        }
#ifdef PH_ORB_RUST_SHADOW
        Check([record[@"search"][@"rustInventory"] isEqual:rust] && [summary[@"rustInventory"] isEqual:rust],
            "the release receipt and spinner summary retain the pre-exchange inventory of the armed generation");
#endif
        if (scenario == ChangedHP || scenario == ChangedCombo) {
            Check([state[@"phase"] isEqual:@"stopped"] && [record[@"status"] isEqual:@"cancelled-released"] &&
                [record[@"reason"] containsString:scenario == ChangedHP ? @"HP" : @"Combo"] &&
                ![state[@"completed"] unsignedIntValue] && ![state[@"lastFishingSuccess"] count],
                "changed HP or Combo proof after both donor exits permits only owned cleanup");
            if (scenario == ChangedCombo)
                Check(live.enemyCombo.bonus.sourceSignature == 1 && [record[@"releaseEvaluation"][@"goalsMet"] boolValue] &&
                    [record[@"releaseEvaluation"][@"heartFours"] isEqual:@1],
                    "the second Combo read in the release frame revokes a verified heart four");
        } else {
            Check([state[@"phase"] isEqual:smart ? @"complete" : @"turnWaiting"] && [state[@"completed"] isEqual:@1] &&
                [record[@"status"] isEqual:@"released"] && [record[@"releaseEvaluation"][@"goalsMet"] boolValue] &&
                [record[@"releaseEvaluation"][@"heartFours"] isEqual:@1] &&
                [state[@"lastFishingSuccess"][@"generation"] isEqual:record[@"generation"]],
                "both intents credit one turn only after the actual board satisfies the conditional heart four");
            if (scenario == ThornAllowed)
                Check(live.thorns.pendingDamage && [record[@"search"][@"thornDamage"] isEqual:@(live.thorns.pendingDamage)],
                    "explicitly enabled thorn fishing charges the planned damage before healing");
            [session queueStop:@"low-HP fishing fixture complete"];
        }
    }
}
