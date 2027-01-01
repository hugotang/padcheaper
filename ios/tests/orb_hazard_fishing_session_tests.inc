#include "orb_hazard_fishing_fixture.h"

static void CheckRequiredBombReturn(NSDictionary *trace) {
    CheckSearchAttemptTrace(trace);
    Check([trace[@"ordinarySearchSkipped"] isEqual:@"bomb-return-required"] &&
        [trace[@"requiredBombReturns"] isEqual:@1] && [trace[@"ordinaryStageBudgetMS"] isEqual:@0] &&
        [trace[@"hazardFishingEligibilityReason"] isEqual:@"eligible"] &&
        [trace[@"hazardFishingSelected"] boolValue] && [trace[@"evaluation"][@"unmatchedBombs"] isEqual:@0],
        "a lone bomb requires a verified hazard exchange before release");
}

static PHOrbSession *StartG30CooldownSession(FakeOrbEngine *engine) {
    auto &state = engine->live;
    auto board = RecordedG30HazardBoard();
    for (unsigned i = 0; i < board.width * board.height; ++i) {
        board.tokens[i] = state.board.tokens[i];
        board.x[i] = state.board.x[i]; board.y[i] = state.board.y[i];
    }
    state.board = board;
    state.identity.dungeon = 7854; state.identity.floor = 1; state.wave = 8;
    state.fps = 30; state.remainingFrames = 210;
    state.firstSwapPending = true; state.firstSwapModifierTenths = 10;
    state.spinnerPeriodFrames = 30; state.spinnerCountdown = 17;
    state.spinnerCountdownKnown = state.orbMotionKnown = true;
    state.spinnerReadStatus = PHOrbSpinnerReady;
    state.thorns = {};
    state.automation.hp = 21357; state.automation.maximumHP = 42714;
    state.automation.playerEffects = PHOrbPlayerAwokenBind; state.automation.skillUses = 2;
    state.leadersValid = true;
    state.leaderNumbers[0] = state.automation.members[0].number = 14510;
    state.leaderNumbers[1] = state.automation.members[5].number = 14501;
    auto &leader = state.assistRecovery;
    leader.leaderSignature = 77; // Synthetic identity for repeated reads.
    leader.leaderSkillIDs[0] = 67881; leader.leaderSkillIDs[1] = 67851;
    leader.leaderGoalsPartial = leader.leaderShieldKnown = leader.leaderAttackUnavailable = true;
    leader.heartFourKnown = leader.attackAwakeningsKnown = true;
    leader.leaderShieldMinimumCombo = leader.leaderMinimumTotalCombo = 6;
    leader.leaderShieldGoals.items[leader.leaderShieldGoals.count++] = {PHOrbGoalMatch,8,1,3};
    leader.leaderShieldGoals.items[leader.leaderShieldGoals.count++] = {PHOrbGoalMatch,32,1,3};
    leader.leaderGoals = leader.leaderShieldGoals;
    state.enemyCombo.bonus.valid = true;
    state.enemyCombo.adjustmentTurns = 1; state.enemyCombo.adjustment = 2;

    // Isolate rule 3 on the post-skill board. Its opening delay had already
    // elapsed on turn 15. This fixture starts a new Auto run at that point.
    state.automation.members[2].number = 14512; state.automation.members[2].charge = 1;
    engine->minimumSkillCharge[2] = 4; engine->chosenSource[2] = PHOrbSkillBody; engine->chosenSkill[2] = 67884;
    NSMutableDictionary *rule = [PHOrbDefaultSkillRule() mutableCopy];
    rule[@"slot"] = @3; rule[@"monster"] = @14512; rule[@"skill"] = @67884;
    rule[@"required"] = @YES; rule[@"source"] = @"body"; rule[@"status"] = @"awoken_bind";
    PHOrbGoalSet recipe{};
    recipe.items[recipe.count++] = {PHOrbGoalPureColumn,8,2,0};
    recipe.items[recipe.count++] = {PHOrbGoalPureColumn,4,1,0};
    recipe.items[recipe.count++] = {PHOrbGoalFour,32,1,0};
    NSMutableDictionary *settings = [AssistSettings(YES,PHOrbGoalsJSON(&recipe),@[rule]) mutableCopy];
    settings[@"recovery"] = HeartPolicy(50,1,@"four"); settings[@"quality"] = @"thorough";
    settings[@"diagonal"] = settings[@"waitRequiredSkill"] = settings[@"ignoreComboAbsorb"] = @YES;
    settings[@"allowThornFishing"] = settings[@"allowThornsWithHeartMatch"] = @YES;
    settings[@"thornComboPriority"] = settings[@"allowPoisonWithHeartFour"] = @YES;
    return AssistSession(engine,settings);
}

static void RecordedG30HazardSessionTests() {
    PHOrbGoalSet expected{};
    expected.items[expected.count++] = {PHOrbGoalMatch,8,1,3};
    expected.items[expected.count++] = {PHOrbGoalFour,32,1,0};
    expected.items[expected.count++] = {PHOrbGoalCombo,0,4,0};
    expected.firstWaveHearts = expected.comboFirstWave = true;
    enum Scenario { Complete, ReplaceToken, ShortClock, ManualStop };
    for (auto scenario : {Complete,ReplaceToken,ShortClock,ManualStop}) {
        auto engine = [FakeOrbEngine new];
        auto session = StartG30CooldownSession(engine);
        auto &live = engine->live;
        const uintptr_t bombToken = live.board.tokens[0], jammerToken = live.board.tokens[3];
        const bool armed = UntilPhase(session,engine,@"arming");
        NSDictionary *trace = session.snapshot[@"searchTrace"];
        NSDictionary *wait = trace[@"turnObjectives"][@"skillCooldownWaitTrace"];
        NSDictionary *rule = [wait[@"rules"] firstObject];
        NSArray<NSDictionary *> *changes = trace[@"fishingExchanges"];
        NSArray<NSNumber *> *donorColors = [changes valueForKey:@"leave"];
        const bool validDonors = [donorColors containsObject:@(PHOrbBomb)] &&
            (changes.count == 1 || (changes.count == 2 && [donorColors containsObject:@(PHOrbJammer)]));
        Check(armed && !engine->stages && engine->skillAttempts == 1 && engine->skillOrder.empty() &&
            [wait[@"deferred"] boolValue] && [wait[@"tier"] isEqual:@"shield"] && [rule[@"slot"] isEqual:@3] &&
            [rule[@"nativeDecision"][@"bodyChargeDeficit"] isEqual:@3] && [trace[@"goals"] isEqual:PHOrbGoalsJSON(&expected)] &&
            [trace[@"totalCombo"][@"bonusSources"] isEqual:@[@0,@0,@0,@2]] && [trace[@"comboFirstWaveRequired"] boolValue],
            "G30 waits for the awoken-bind body at 1/4 and retains light, heart four and four first-wave Combos");
        Check([trace[@"timing"][@"moveBudgetFrames"] isEqual:@180] && [trace[@"fishCell"] isEqual:@17] &&
            validDonors && [trace[@"evaluation"][@"hazardsSafe"] boolValue],
            "G30 returns the bomb once and may also return the jammer within the first-swap-adjusted clock");
        if (!armed || !validDonors) { [session queueStop:@"G30 planning failed"]; continue; }
        CheckRequiredBombReturn(trace);
        const auto donorToken = [&](unsigned index) {
            return [donorColors[index] isEqual:@(PHOrbBomb)] ? bombToken : jammerToken;
        };

        // Start the simulated clock at arming so worker scheduling cannot
        // change the captured phase. The phone stopped before any gesture.
        engine->nativeSpinnerTiming = YES; engine->nativeSettleFrames = 6; engine->nativeFirstSwapFrames = 180;
        unsigned exits = 0, converted = 0;
        uint8_t colors[PHOrbRouteMaxHazardReturns]{};
        NSUInteger stagesAtInterruption = 0;
        for (unsigned frame = 0; frame < 240 && !engine->releases; ++frame) {
            const NSUInteger stages = engine->stages;
            const unsigned moves = live.moves;
            const bool donorTick = !live.orbMotion[17] && live.spinnerCountdown == 1;
            const bool waiting = converted < exits;
            if (waiting && scenario != Complete && !stagesAtInterruption) {
                stagesAtInterruption = stages;
                if (scenario == ReplaceToken) live.board.tokens[17] += 1000;
                // 15 frames exceed the 12-frame emergency margin but cannot
                // cover the moving donor, first tick and release.
                if (scenario == ShortClock) live.remainingFrames = 15;
                if (scenario == ManualStop) {
                    [session stopByUser];
                    Check(!engine->allowedSpinnerCell && !engine->allowedHazardToken && !engine->nativeHazard.donor &&
                        !engine->releases && live.dragged,
                        "Stop immediately revokes both permissions before releasing the owned drag");
                }
            }
            Tick(session,engine,Frame(),1.0 / 30);
            if (waiting) {
                Check(live.moves == moves,"a pending hazard may only be held in place or cancelled");
                if (scenario == Complete)
                    Check(engine->stages == stages + 1 && engine->down && !engine->beginning && live.dragged &&
                        live.board.tokens[engine->cell] == live.dragged,"a live hold keeps the dragged token at its exit on every tick");
                if (live.board.types[17] < PHOrbBasicTypes) {
                    // Both 9 (bomb) and 6 (jammer) wrap to fire in mask 63.
                    Check(donorTick && !engine->nativeHazard.donor && !engine->allowedHazardToken &&
                        live.board.types[17] == 0 && live.board.tokens[17] == donorToken(converted),
                        "the first enabled tick turns the original stationary donor into fire");
                    colors[converted++] = live.board.types[17];
                }
            } else if (live.moves != moves && exits < changes.count && live.moves == [changes[exits][@"exit"] unsignedIntValue]) {
                Check(!engine->allowedHazardToken && engine->nativeHazard.acknowledged &&
                    live.board.tokens[17] == donorToken(exits) && engine->nativeHazard.donor == donorToken(exits) &&
                    live.orbMotion[17] == 3 && live.board.types[17] == [donorColors[exits] unsignedIntValue],
                    "each exit first exposes the moving raw hazard under its own token lease");
                ++exits;
            }
        }
        NSDictionary *snapshot = session.snapshot, *record = [snapshot[@"executionHistory"] lastObject];
        NSArray<NSDictionary *> *entries = record[@"fishEntries"];
        Check(engine->releases == 1 && !live.dragged && !engine->allowedSpinnerCell && !engine->allowedHazardToken &&
            !engine->nativeHazard.donor && [record[@"firstSwapClock"][@"moveBudgetFrames"] isEqual:@179] &&
            [record[@"releaseConfirmed"] boolValue] &&
            [record[@"generation"] isEqual:trace[@"generation"]] && engine->skillOrder.empty(),
            "G30 charges the first swap once and confirms a single owned release with both permissions revoked");
        if (scenario != Complete) {
            Check(stagesAtInterruption && engine->stages == stagesAtInterruption + 1 &&
                live.moves == [changes.firstObject[@"exit"] unsignedIntValue] &&
                live.board.types[17] == [donorColors.firstObject unsignedIntValue] &&
                entries.count == 1 && ![entries.firstObject[@"convertedColor"] isKindOfClass:NSNumber.class] &&
                [snapshot[@"phase"] isEqual:@"stopped"] && [record[@"status"] isEqual:@"cancelled-released"] &&
                ![snapshot[@"completed"] unsignedIntValue] && ![record[@"releaseEvaluation"] count] &&
                ![snapshot[@"lastFishingSuccess"] count],"interrupting a pending hazard permits only cleanup and never credits a clear");
            if (scenario == ShortClock) {
                NSDictionary *failure = record[@"fishingTimeFailure"];
                Check([failure[@"availableFrames"] isEqual:@15] && [failure[@"confirmedSteps"] isEqual:changes.firstObject[@"exit"]] &&
                    [failure[@"conversionPending"] boolValue] && [failure[@"donorColor"] isEqual:donorColors.firstObject] &&
                    [failure[@"donorMotion"] isEqual:@3] && [failure[@"exitAvailableFrames"] isEqual:entries.firstObject[@"exitAvailableFrames"]] &&
                    [failure isEqual:snapshot[@"lastSpinnerFailure"][@"fishingTimeFailure"]],
                    "a short clock preserves the rejected hazard wait and exact confirmed prefix across cleanup");
            }
        } else {
            PHOrbEvaluation actual{};
            NSArray<NSDictionary *> *executed = record[@"fishingExchanges"];
            Check([snapshot[@"phase"] isEqual:@"turnWaiting"] && [snapshot[@"completed"] isEqual:@1] &&
                [record[@"status"] isEqual:@"released"] && [record[@"releaseEvaluation"][@"goalsMet"] boolValue] &&
                [record[@"releaseEvaluation"][@"scope"] isEqual:@"observed-takes-target-independent-other-shared-phases"] &&
                live.moves + 1 == [trace[@"path"] count] && entries.count == changes.count && converted == changes.count &&
                executed.count == changes.count && PHOrbEvaluate(live.board,expected,actual) && actual.goalsMet &&
                actual.hazardsSafe && !actual.unmatchedBombs,
                "G30 converts the bomb and releases a complete shield and healing route");
            for (NSUInteger i = 0; i < changes.count && i < entries.count && i < executed.count; ++i) {
                const unsigned take = [entries[i][@"color"] unsignedIntValue];
                Check([entries[i][@"confirmed"] boolValue] && [entries[i][@"exitConfirmed"] boolValue] &&
                    [executed[i][@"take"] isEqual:entries[i][@"color"]] && [entries[i][@"exitMotion"] isEqual:@3] &&
                    take < PHOrbBasicTypes && ([changes[i][@"takeColors"] unsignedIntValue] & (1u << take)) &&
                    [entries[i][@"convertedColor"] isEqual:@(colors[i])],
                    "the fishing receipt records the authorized actual take and the observed donor conversion");
            }
            std::printf("7854-1 B9 G30 Session steps=%u frames=%u remaining=%u converted=%u phases=%u firstCombos=%u heartFours=%u bombs=%u released=%u\n",
                [record[@"confirmedSteps"] unsignedIntValue], [record[@"fishingTiming"][@"requiredFrames"] unsignedIntValue],
                unsigned(live.remainingFrames), converted, [trace[@"cppVerifiedPhaseCount"] unsignedIntValue],
                unsigned(actual.firstWaveCombos), unsigned(actual.heartFours), unsigned(actual.unmatchedBombs),
                unsigned([record[@"status"] isEqual:@"released"] && [record[@"releaseConfirmed"] boolValue]));
        }
        [session queueStop:@"end G30 cooldown fixture"];
    }
}

static FakeOrbEngine *LastExitHazardEngine() {
    // Only 4 -> 9 -> 8 is open. Hearts 1..3 meet the goal under either
    // take, and the final move deposits a bomb into the water/heart table.
    auto engine = SingleHeartEngine(100);
    auto &live = engine->live;
    live.automation.hp = live.thorns.hp = live.automation.maximumHP;
    live.board.spinnerColors = 34;
    live.board.types[4] = live.board.types[9] = 1;
    live.board.types[8] = PHOrbBomb;
    live.spinnerReadStatus = PHOrbSpinnerReady;
    return engine;
}

static PHOrbSession *LastExitHazardSession(FakeOrbEngine *engine, bool totalCombo = false) {
    auto session = [[PHOrbSession alloc] initWithEngine:engine];
    NSArray *hearts = @[@{@"kind":@"match",@"colors":@32,@"count":@1,@"length":@3}];
    NSMutableDictionary *settings = [AssistSettings(NO,hearts) mutableCopy];
    if (totalCombo) {
        settings[@"minimumTotalCombo"] = @1;
        engine->live.enemyCombo.bonus.valid = true;
    }
    Check([session configureSettings:settings],"the sparse spinner fixture accepts a manual heart group");
    return session;
}

static void LastExitHazardSessionTests() {
    enum Scenario { Retry, EarlyColor, LostDrag, MissingTick, ResetBefore, ResetAfter, LateBefore, LateAfter };
    for (auto scenario : {Retry,EarlyColor,LostDrag,MissingTick,ResetBefore,ResetAfter,LateBefore,LateAfter}) {
        const bool reset = scenario == ResetBefore || scenario == ResetAfter;
        const bool late = scenario == LateBefore || scenario == LateAfter;
        const bool before = scenario == ResetBefore || scenario == LateBefore;
        auto engine = LastExitHazardEngine();
        auto &live = engine->live;
        const auto held = live.board.tokens[4], donor = live.board.tokens[8];
        auto session = LastExitHazardSession(engine);
        const bool ready = Preview(session,engine);
        NSDictionary *trace = session.snapshot[@"searchTrace"], *change = [trace[@"fishingExchanges"] firstObject];
        const bool planned = ready && [session.snapshot[@"canExecute"] boolValue] && [trace[@"hazardFishingSelected"] boolValue] &&
            [trace[@"path"] isEqual:@[@4,@9,@8]] && [change[@"leave"] isEqual:@(PHOrbBomb)] &&
            [change[@"takeColors"] isEqual:@34] && ([change[@"take"] isEqual:@1] || [change[@"take"] isEqual:@5]);
        Check(planned && !engine->stages,"a two-step solo preview certifies both entry colors before a last-step bomb return");
        if (!planned) { [session queueStop:@"last-exit preview failed"]; continue; }
        CheckRequiredBombReturn(trace);
        NSDictionary *phases = trace[@"colorPhases"];
        Check([trace[@"takeCombinationCount"] isEqual:@2] && [trace[@"cppVerifiedPhaseCount"] isEqual:@4] &&
            [phases[@"phaseCount"] isEqual:@2] && [phases[@"representativeTakes"] isEqual:@[change[@"take"]]] &&
            [phases[@"scope"] isEqual:@"representative-takes-target-independent-other-shared-phases"] &&
            [trace[@"predictedBoardSource"] isEqual:@"representative-takes"],
            "the representative phase grid covers one of the two certified takes");

        // Let the source tick during arming if the representative is water.
        // The actual take always differs from the representative in preview.
        const bool plannedWater = [change[@"take"] isEqual:@1];
        live.spinnerCountdown = plannedWater ? 5 : 30;
        const unsigned actualTake = plannedWater ? 5 : 1;
        engine->nativeSpinnerTiming = YES; engine->nativeSettleFrames = 6;
        engine->corruptNativeSpinnerExit = scenario == EarlyColor;
        engine->suppressHazardTick = scenario == MissingTick;
        Execute(session);
        bool ignored = false;
        unsigned stationaryTicks = 0, exitFrames = 0, rejectedFrames = 0;
        NSUInteger exitStages = 0, stagesAtTick = 0;
        for (unsigned frame = 0; frame < 90 && [session.snapshot[@"busy"] boolValue]; ++frame) {
            const NSUInteger stages = engine->stages;
            engine->ignoreMove = scenario == Retry && !ignored && live.moves == 1;
            const bool waiting = live.moves == 2 && live.board.types[9] == PHOrbBomb;
            if (waiting && scenario == LostDrag) {
                live.dragged = 0; live.orbMotion[8] = 0;
            }
            const bool mustHold = waiting && (scenario == Retry || (scenario == MissingTick && !stationaryTicks));
            const bool stationaryTick = waiting && !live.orbMotion[9] && live.spinnerCountdown == 1;
            // Preserve the correct rollover, token and first enabled color.
            // Only the move clock disqualifies this sample: it reset, or the
            // first read came one frame after the 6 + 30 + 1 frame window.
            if (stationaryTick && (reset || late)) {
                rejectedFrames = reset ? exitFrames + 1 : exitFrames - 38;
                if (before) {
                    live.board.types[9] = 1;
                    live.spinnerCountdown = live.spinnerPeriodFrames;
                    live.remainingFrames = rejectedFrames;
                    Tick(session,engine,Frame(),1.0 / 30);
                } else {
                    now += 1.0 / 30;
                    [session beforeFrame:Frame() time:now];
                    @try { [engine nativeFrame]; } @finally { [session finishNativeFrame]; }
                    live.remainingFrames = rejectedFrames;
                    [session afterFrame:Frame() time:now];
                }
            } else Tick(session,engine,Frame(),1.0 / 30);
            if (stationaryTick && live.spinnerCountdown == live.spinnerPeriodFrames) {
                ++stationaryTicks;
                stagesAtTick = engine->stages;
            }
            if (engine->ignoreMove && engine->stages > stages && engine->down && engine->cell == 8) {
                ignored = true;
                NSDictionary *record = [session.snapshot[@"executionHistory"] lastObject];
                Check(live.moves == 1 && live.board.tokens[9] == held && live.board.tokens[8] == donor &&
                    !engine->allowedHazardToken && !engine->nativeHazard.donor && [record[@"confirmedSteps"] isEqual:@1] &&
                    ![[record[@"fishEntries"] firstObject][@"exitConfirmed"] boolValue],
                    "an ignored exit retires its single-use grant and leaves only the entry confirmed");
            }
            if (live.moves == 2 && !exitStages) {
                exitStages = engine->stages;
                exitFrames = live.remainingFrames;
                Check(!engine->allowedHazardToken && live.orbMotion[9] == 3 && live.board.tokens[9] == donor &&
                    live.board.tokens[8] == held && (scenario == EarlyColor ?
                        live.board.types[9] == 1 && !engine->nativeHazard.donor :
                        live.board.types[9] == PHOrbBomb && engine->nativeHazard.donor == donor),
                    "only an acknowledged moving bomb can bind the pending hold on the final exit");
            }
            if (mustHold)
                Check(engine->stages == stages + 1 && engine->down && engine->cell == 8 && live.dragged == held &&
                    live.moves == 2 && !engine->releases,"even the final settled exit holds until the native color tick");
        }
        NSDictionary *snapshot = session.snapshot, *record = [snapshot[@"executionHistory"] lastObject];
        NSDictionary *entry = [record[@"fishEntries"] firstObject], *executed = [record[@"fishingExchanges"] firstObject];
        NSDictionary *timing = record[@"fishingTiming"], *spinner = [snapshot[@"spinnerHistory"] lastObject];
        // Seven frames for either entry color, then one tick plus its read
        // boundary. The two moves, settling and release add 4 + 12 + 12.
        Check([timing[@"model"] isEqual:@"hazard-entry-and-native-conversion"] &&
            [timing[@"entryWaitFramesByTake"] isEqual:@[@7]] && [timing[@"conversionWaitFrames"] isEqual:@31] &&
            [timing[@"waitFramesByTake"] isEqual:@[@38]] && [timing[@"requiredFrames"] isEqual:@66] &&
            [record[@"generation"] isEqual:trace[@"generation"]] && [spinner[@"generation"] isEqual:trace[@"generation"]] &&
            [record[@"search"][@"stageTiming"] isEqual:trace[@"stageTiming"]] && [record[@"search"][@"hazardFishingSelected"] boolValue] &&
            [record[@"search"][@"evaluationScope"] isEqual:trace[@"evaluation"][@"scope"]] &&
            [spinner[@"cppVerifiedPhaseCount"] isEqual:@4] && [spinner[@"phaseScope"] isEqual:phases[@"scope"]],
            "the two-step return retains its complete wait and search timing through completion or cancellation");
#ifdef PH_ORB_RUST_SHADOW
        NSDictionary *rust = trace[@"rustFishingTiming"];
        Check([rust[@"status"] isEqual:@"match"] && [rust[@"summarySource"] isEqual:@"rust"] &&
            [rust[@"scope"] isEqual:@"selected-hazard-return-route"] &&
            [rust[@"waitFramesByTake"] isEqual:@[@38]] && [rust[@"requiredFrames"] isEqual:@66] &&
            [rust[@"generation"] isEqual:record[@"generation"]] && [record[@"search"][@"rustFishingTiming"] isEqual:rust] &&
            [spinner[@"rustFishingTiming"] isEqual:rust],
            "the Rust hazard reservation belongs to the same search, execution and spinner history");
#else
        Check(!trace[@"rustFishingTiming"] && !record[@"search"][@"rustFishingTiming"] && !spinner[@"rustFishingTiming"],
            "a C++ Session reports only its own hazard reservation");
#endif
        NSArray *predicted = record[@"predictedBoard"][@"types"];
        Check(exitStages && !engine->allowedSpinnerCell && !engine->allowedHazardToken && !engine->nativeHazard.donor &&
            !live.dragged && live.moves == 2 && [record[@"fishEntries"] count] == 1 && [entry[@"confirmed"] boolValue] &&
            live.board.types[4] == actualTake && [entry[@"color"] isEqual:@(actualTake)] &&
            [record[@"predictedBoardSource"] isEqual:@"observed-takes"] && predicted.count == 20 &&
            [predicted[4] isEqual:entry[@"color"]] && [record[@"fishColor"] isEqual:entry[@"color"]] &&
            [executed[@"take"] isEqual:entry[@"color"]] && [executed[@"takeColors"] isEqual:@34],
            "the sole receipt and execution replay keep the observed take and the certified color mask");
        if (scenario == Retry) {
            Check(ignored && stationaryTicks == 1 && engine->releases == 1 && [snapshot[@"phase"] isEqual:@"complete"] &&
                [record[@"releaseConfirmed"] boolValue] && [record[@"releaseEvaluation"][@"goalsMet"] boolValue] &&
                [record[@"releaseEvaluation"][@"scope"] isEqual:@"observed-takes-target-independent-other-shared-phases"] &&
                [entry[@"exitConfirmed"] boolValue] && [entry[@"convertedColor"] isEqual:@1] &&
                live.board.types[9] == 1 && live.board.tokens[9] == donor && [snapshot[@"lastFishingSuccess"] isEqual:record],
                "a fresh exit grant completes the retry only after the stationary bomb enters the sparse table as water");
        } else {
            const bool cleanup = scenario != LostDrag;
            Check([snapshot[@"phase"] isEqual:@"stopped"] &&
                engine->releases == NSUInteger(cleanup) && [record[@"releaseConfirmed"] boolValue] == cleanup &&
                [entry[@"exitConfirmed"] boolValue] == (scenario != EarlyColor) && ![entry[@"convertedColor"] isKindOfClass:NSNumber.class] &&
                ![record[@"releaseEvaluation"] count] && ![snapshot[@"lastFishingSuccess"] count] && ![snapshot[@"completed"] boolValue],
                "an incomplete conversion cannot credit a clear or release a drag that was lost");
            if (reset || late) {
                NSDictionary *failure = record[@"fishingTimeFailure"];
                Check(rejectedFrames > 12 && stationaryTicks == 1 && engine->stages == stagesAtTick + !before &&
                    [failure[@"conversionPending"] boolValue] && [failure[@"conversionWindowFrames"] isEqual:@37] &&
                    [failure[@"exitAvailableFrames"] isEqual:@(exitFrames)] && [failure[@"availableFrames"] isEqual:@(rejectedFrames)] &&
                    [failure[@"donorMotion"] isEqual:@0] && [failure[@"donorColor"] isEqual:@1] &&
                    [failure[@"spinnerCountdown"] isEqual:@30] && [failure isEqual:snapshot[@"lastSpinnerFailure"][@"fishingTimeFailure"]] &&
                    [record[@"status"] isEqual:@"cancelled-released"],
                    "a valid-looking first color outside the exit clock permits cleanup only on either frame boundary");
            } else if (scenario == MissingTick)
                Check(stationaryTicks == 1 && engine->stages == stagesAtTick + 1 &&
                    live.board.tokens[9] == donor && live.board.types[9] == PHOrbBomb &&
                    live.remainingFrames > 12 && [record[@"confirmedSteps"] isEqual:@2] &&
                    [record[@"status"] isEqual:@"cancelled-released"],
                    "a skipped stationary tick exhausts the return wait before the emergency release margin");
            else Check(engine->stages == exitStages + cleanup,
                "a premature color permits only cleanup, and losing the drag permits no further input");
        }
    }
}

@interface HazardReleaseEngine : FakeOrbEngine {
@public
    NSUInteger failedTeamReads;
}
@end
@implementation HazardReleaseEngine
- (instancetype)init {
    if ((self = [super init])) live = LastExitHazardEngine()->live;
    return self;
}
- (BOOL)readAutomation:(PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason {
    if (live.automation.valid) return [super readAutomation:state frame:frame reason:reason];
    ++failedTeamReads;
    *state = {};
    if (reason) *reason = @"fixture team unavailable";
    return NO;
}
@end

static void HazardReleaseRetryTests() {
    enum Scenario { Fits, ExactMargin, Elapsed, ChangedCombo, LostTeam, Disabled, ManualInput };
    for (auto scenario : {Fits,ExactMargin,Elapsed,ChangedCombo,LostTeam,Disabled,ManualInput}) {
        auto engine = [HazardReleaseEngine new];
        auto session = LastExitHazardSession(engine,scenario == Fits || scenario == ChangedCombo || scenario == LostTeam);
        auto &live = engine->live;
        const bool ready = Preview(session,engine);
        Check(ready,"the release retry has a complete bomb-return route");
        if (!ready) continue;
        engine->nativeSpinnerTiming = YES; engine->nativeSettleFrames = 6;
        Execute(session);
        for (unsigned i = 0; i < 90 && [session.snapshot[@"busy"] boolValue]; ++i) {
            Tick(session,engine,Frame(),1.0 / 30);
            if (live.moves == 2 && live.board.types[9] == 1) break;
        }
        engine->ignoreRelease = YES;
        live.remainingFrames = scenario == ExactMargin ? 13 : 14;
        Tick(session,engine,Frame(),1.0 / 30);
        Check(engine->releases == 1 && live.dragged && live.moves == 2 && engine->allowedSpinnerCell,
            "the native frame ignores the first release while the gesture is still owned");
        engine->ignoreRelease = NO;
        auto frame = Frame();
        if (scenario == ChangedCombo) ++live.enemyCombo.bonus.sourceSignature;
        if (scenario == LostTeam) live.automation = {};
        if (scenario == Disabled) frame.enabled = false;
        if (scenario == ManualInput) live.input.rawActiveMask = 1;
        Tick(session,engine,frame,scenario == Elapsed ? 30.0 : 1.0 / 30);
        NSDictionary *snapshot = session.snapshot, *record = [snapshot[@"executionHistory"] lastObject];
        const bool success = scenario == Fits;
        Check(engine->releases == 2 && !live.dragged && !engine->allowedSpinnerCell &&
            [record[@"releaseConfirmed"] boolValue] && [[record[@"fishEntries"] firstObject][@"convertedColor"] isEqual:@1] &&
            [record[@"status"] isEqual:success ? @"released" : @"cancelled-released"] &&
            [snapshot[@"completed"] boolValue] == success && [snapshot[@"lastFishingSuccess"] isEqual:record] == success,
            "a release retry requires current Combo evidence, a strict move margin and enough wall time");
        if (scenario == ChangedCombo) {
            Check([record[@"reason"] containsString:@"加減 Combo 來源已改變"] && [snapshot[@"message"] isEqual:record[@"reason"]] &&
                !record[@"fishingTimeFailure"],"a changed manual Combo source permits only cancellation cleanup");
        } else if (scenario == LostTeam) {
            Check(engine->failedTeamReads == 2 && [record[@"reason"] isEqual:@"fixture team unavailable"] &&
                !record[@"fishingTimeFailure"],"a failed team read revokes the retry before raw cleanup and acknowledgement");
        } else if (scenario == Disabled || scenario == ManualInput) {
            Check([record[@"reason"] containsString:@"功能狀態或手動輸入"] && !record[@"fishingTimeFailure"],
                "a disabled frame or manual input cancels the retry while preserving the cleanup release");
        } else if (scenario == ExactMargin || scenario == Elapsed) {
            NSDictionary *failure = record[@"fishingTimeFailure"];
            Check([failure[@"requiredFrames"] isEqual:@12] && [failure[@"availableFrames"] isEqual:scenario == ExactMargin ? @12 : @13] &&
                !failure[@"conversionPending"] && (scenario != Elapsed || [failure[@"executionRemainingMS"] isEqual:@0]),
                "the rejected retry records the exhausted clock without losing the earlier conversion");
        }
    }
}

// The original single-take route can end on the spinner with the dragged
// token still held. Its color cannot advance even if the cell is cycling.
static void SingleFishingReleaseRetryTests() {
    enum Scenario { ExactMargin, ShortClock, HeldColor, OtherToken, OtherMove, ChangedCombo };
    for (auto scenario : {ExactMargin,ShortClock,HeldColor,OtherToken,OtherMove,ChangedCombo}) {
        auto engine = SingleHeartEngine(420);
        auto &live = engine->live;
        live.automation.hp = live.thorns.hp = live.automation.maximumHP;
        live.board.flags[19] |= PHOrbFlagLocked;
        live.enemyCombo.bonus.valid = true;
        PHOrbGoalSet goals{};
        goals.items[goals.count++] = {PHOrbGoalExact,32,1,4};
        NSMutableDictionary *settings = [AssistSettings(NO,PHOrbGoalsJSON(&goals)) mutableCopy];
        settings[@"minimumTotalCombo"] = @1;
        auto session = [[PHOrbSession alloc] initWithEngine:engine];
        const bool ready = [session configureSettings:settings] && Preview(session,engine);
        NSDictionary *trace = session.snapshot[@"searchTrace"];
        const bool single = ready && [trace[@"path"] isEqual:@[@4,@9]] && [trace[@"fishColor"] isEqual:@5] &&
            ![trace[@"fishingExchanges"] count];
        Check(single,"a manual heart four and total Combo use the original one-step take");
        if (!single) continue;
        live.board.types[9] = 5; live.spinnerCountdown = 30;
        engine->nativeSpinnerTiming = engine->ignoreRelease = YES;
        Execute(session);
        for (unsigned i = 0; i < 90 && !engine->releases && [session.snapshot[@"busy"] boolValue]; ++i)
            Tick(session,engine,Frame(),1.0 / 30);
        Check(engine->releases == 1 && live.moves == 1 && live.dragged == live.board.tokens[9] &&
            live.board.types[4] == 5 && live.board.types[9] == 4 && engine->allowedSpinnerCell,
            "the first ignored release leaves the original token held on the spinner");
        engine->ignoreRelease = NO;
        live.remainingFrames = scenario == ShortClock ? 11 : 12;
        if (scenario == HeldColor) live.board.types[9] = 5;
        if (scenario == OtherToken) live.board.tokens[19] += 100;
        if (scenario == OtherMove) ++live.moves;
        if (scenario == ChangedCombo) ++live.enemyCombo.bonus.sourceSignature;
        Tick(session,engine,Frame(),1.0 / 30);
        NSDictionary *snapshot = session.snapshot, *record = [snapshot[@"executionHistory"] lastObject];
        const bool success = scenario == ExactMargin;
        Check(engine->releases == 2 && !live.dragged && !engine->allowedSpinnerCell &&
            [record[@"fishEntry"][@"color"] isEqual:@5] && [record[@"confirmedSteps"] isEqual:@1] &&
            [record[@"releaseConfirmed"] boolValue] && [record[@"status"] isEqual:success ? @"released" : @"cancelled-released"] &&
            [snapshot[@"completed"] boolValue] == success && [snapshot[@"lastFishingSuccess"] isEqual:record] == success,
            "only the unchanged single take can retry with exactly the 0.40 second release margin");
        if (scenario == ShortClock)
            Check([record[@"fishingTimeFailure"][@"availableFrames"] isEqual:@11],"the retry records the short move clock");
        else if (scenario == ChangedCombo)
            Check([record[@"reason"] containsString:@"加減 Combo 來源已改變"],"the retry rereads the manual Combo source");
    }
}

static void HazardCleanupSessionTests() {
    enum Scenario { SameDrag, OtherInput, OtherTurn, OtherDrag, MissingToken, MissingWithTeam, NoBoard, Ended, OtherInputAfter, EndedAfter };
    for (auto scenario : {SameDrag,OtherInput,OtherTurn,OtherDrag,MissingToken,MissingWithTeam,NoBoard,Ended,OtherInputAfter,EndedAfter}) {
        auto engine = [HazardReleaseEngine new];
        auto &live = engine->live;
        auto session = LastExitHazardSession(engine,true);
        const bool ready = Preview(session,engine);
        Check(ready,"the manual total-Combo route can start before the team retires");
        if (!ready) continue;
        engine->nativeSpinnerTiming = YES; engine->nativeSettleFrames = 6;
        Execute(session);
        for (unsigned i = 0; i < 90 && live.moves < 2 && [session.snapshot[@"busy"] boolValue]; ++i)
            Tick(session,engine,Frame(),1.0 / 30);
        Check(live.moves == 2 && live.dragged == live.board.tokens[8] && live.board.types[9] == PHOrbBomb &&
            engine->nativeHazard.acknowledged,"Stop interrupts the moving bomb on the final exit");
        [session stopByUser];
        const NSUInteger stages = engine->stages;
        const bool teamReadable = scenario == Ended || scenario == EndedAfter || scenario == MissingWithTeam;
        if (scenario == Ended) live.phase = 28;
        if (!teamReadable) live.automation = {};
        live.assistRecovery = {}; live.enemyCombo = {};
        if (scenario == OtherInput) live.inputManager += 8;
        if (scenario == OtherTurn) ++live.wave;
        if (scenario == OtherDrag) live.dragged = live.board.tokens[4];
        if (scenario == MissingToken || scenario == MissingWithTeam) live.board.tokens[8] += 100;
        if (scenario == NoBoard) engine->failRead = YES;
        now += 1.0 / 30;
        [session beforeFrame:Frame() time:now];
        @try { [engine nativeFrame]; } @finally { [session finishNativeFrame]; }
        if (scenario == OtherInputAfter) live.inputManager += 8;
        if (scenario == EndedAfter) live.phase = 28;
        [session afterFrame:Frame() time:now];
        NSDictionary *snapshot = session.snapshot, *record = [snapshot[@"executionHistory"] lastObject];
        const bool sent = scenario == SameDrag || scenario == OtherInputAfter || scenario == EndedAfter;
        Check(engine->stages == stages + sent && engine->releases == unsigned(sent) && !engine->skillAttempts &&
            !engine->allowedSpinnerCell && !engine->nativeHazard.donor && live.moves == 2 &&
            (!sent || (!engine->down && !live.dragged && engine->failedTeamReads == (teamReadable ? 0u : 2u))) &&
            [record[@"releaseConfirmed"] boolValue] == (scenario == SameDrag) &&
            [record[@"status"] isEqual:scenario == SameDrag ? @"cancelled-released" : @"cancelled"] &&
            [snapshot[@"phase"] isEqual:@"stopped"] && [snapshot[@"message"] isEqual:@"已手動停止自動轉珠"] &&
            [record[@"reason"] isEqual:snapshot[@"message"]] && ![snapshot[@"completed"] boolValue] &&
            ![snapshot[@"lastFishingSuccess"] count],"only the same drag can be cleaned up and acknowledged after losing team data");
    }
}

static void HazardFishingIntentTests() {
    {
        auto engine = [FixedTestEngine new];
        auto profile = FixedSessionProfile(engine);
        auto session = StartFixedTest(engine,profile);
        AdvanceFixedToSolveOrStop(session,engine);
        [session stopByUser];
        engine->live = LastExitHazardEngine()->live;
        engine->live.enemyCombo.bonus.valid = true;
        engine->live.enemyCombo.upperTurns[0] = 1; // A manual total reads bonuses without applying the old profile's enemy policy.
        NSArray *hearts = @[@{@"kind":@"match",@"colors":@32,@"count":@1,@"length":@3}];
        NSMutableDictionary *settings = [AssistSettings(NO,hearts) mutableCopy];
        settings[@"minimumTotalCombo"] = @1;
        Check([session configureSettings:settings] && Preview(session,engine) &&
            [session.snapshot[@"activeProfile"][@"id"] isEqual:profile[@"id"]] &&
            [session.snapshot[@"searchTrace"][@"totalCombo"][@"minimumActual"] isEqual:@1] &&
            ![session.snapshot[@"automatic"] boolValue] && !engine->stages,
            "a stopped fixed profile stays visible while the manual preview applies only its own Combo minimum");
        CheckRequiredBombReturn(session.snapshot[@"searchTrace"]);
        [session queueStop:@"end manual preview after fixed run"];
    }
    for (bool automatic : {false,true}) {
        auto engine = LastExitHazardEngine();
        auto session = LastExitHazardSession(engine);
        FishingIntent(session,engine,automatic);
        NSDictionary *trace = session.snapshot[@"searchTrace"];
        Check([session.snapshot[@"phase"] isEqual:@"arming"] && !engine->stages &&
            [trace[@"scope"] isEqual:automatic ? @"continuous" : @"once"] &&
            [trace[@"stageTiming"][@"soloBudgetShared"] isEqual:@(automatic)] &&
            ![session.snapshot[@"requiredSkillWait"][@"active"] boolValue],
            "solo once and ordinary Auto can return bombs independently of a required skill wait");
        CheckRequiredBombReturn(trace);
        engine->nativeSpinnerTiming = YES; engine->nativeSettleFrames = 6;
        for (unsigned frame = 0; frame < 90 && !engine->releases && [session.snapshot[@"busy"] boolValue]; ++frame)
            Tick(session,engine,Frame(),1.0 / 30);
        NSDictionary *record = session.snapshot[@"lastFishingSuccess"];
        Check([session.snapshot[@"phase"] isEqual:automatic ? @"turnWaiting" : @"complete"] &&
            [record[@"scope"] isEqual:trace[@"scope"]] && [record[@"generation"] isEqual:trace[@"generation"]] &&
            [record[@"releaseEvaluation"][@"unmatchedBombs"] isEqual:@0] && [record[@"releaseConfirmed"] boolValue] &&
            engine->live.moves == 2 && !engine->live.dragged && engine->releases == 1 && !engine->skillAttempts &&
            !engine->allowedSpinnerCell && !engine->allowedHazardToken && !engine->nativeHazard.donor,
            "each solo intent releases one complete two-step gesture and revokes both permissions");
        [session queueStop:@"end solo bomb return"];
    }
    for (auto mode : {PHOrbMultiplayerThree,PHOrbMultiplayerThreeSolo,PHOrbMultiplayerFour,PHOrbMultiplayerEight}) {
        auto engine = LastExitHazardEngine();
        if (mode == PHOrbMultiplayerThreeSolo) SetSessionContinuation(engine,1);
        else SetMultiplayer(engine,mode == PHOrbMultiplayerThree ? 3 : mode == PHOrbMultiplayerFour ? 4 : 8,1);
        auto session = LastExitHazardSession(engine);
        FishingIntent(session,engine);
        NSDictionary *trace = session.snapshot[@"searchTrace"];
        Check([trace[@"hazardFishingEligibilityReason"] isEqual:@"ordinary-solo-only"] &&
            ![trace[@"hazardFishingSelected"] boolValue] && !engine->stages && !engine->releases && !engine->skillAttempts &&
            !engine->multiplayerArmed && !engine->allowedSpinnerCell && !engine->allowedHazardToken && !engine->nativeHazard.donor,
            "a 3P, continuation, 4P or 8P once cannot authorize a hazard return");
        for (NSDictionary *attempt in trace[@"candidateAttempts"])
            Check(![attempt[@"hazardFishing"] boolValue],"multiplayer never starts the solo hazard solver");
        [session queueStop:@"end excluded bomb return"];
    }
    {
        // Keep three hearts on the board, but split them across taped cells.
        // Neither take at 4 can bridge the gap at 2. There is no suffix at 8.
        auto engine = LastExitHazardEngine();
        std::swap(engine->live.board.types[0],engine->live.board.types[2]);
        auto session = LastExitHazardSession(engine);
        FishingIntent(session,engine);
        NSDictionary *trace = session.snapshot[@"searchTrace"], *attempt = [trace[@"candidateAttempts"] firstObject];
        CheckSearchAttemptTrace(trace);
        Check([trace[@"ordinarySearchSkipped"] isEqual:@"bomb-return-required"] && [attempt[@"hazardFishing"] boolValue] &&
            [attempt[@"status"] isEqual:@"no-route"] && [attempt[@"evaluationBreakdownKnown"] boolValue] &&
            [attempt[@"deadlineKnown"] boolValue] && ![attempt[@"deadline"] boolValue] &&
            [trace[@"hazardFishingReason"] isEqual:@"no-route"] && ![trace[@"fishingNotAttemptedMessage"] length] &&
            [attempt[@"evaluated"] unsignedIntValue] > 0 && !trace[@"fishColor"] && [trace[@"fishCell"] isEqual:@9] &&
            ![attempt[@"statisticsAvailable"] boolValue] && [attempt[@"fishCell"] isEqual:@9] && !attempt[@"fishColor"] &&
            [attempt[@"exchanges"] isEqual:@[]] && !attempt[@"path"] && ![trace[@"hazardFishingSelected"] boolValue] &&
            ![trace[@"totalStatisticsComplete"] boolValue] && !engine->stages,
            "a failed bomb return keeps its evaluations without inventing a color, path or release");
    }
}

static void HazardHeartRecoverySessionTests() {
    // Only 3, 4 and 9 are open. The sole basic starting token is a heart.
    // A take alone cannot add a fourth fixed heart. Exiting diagonally onto
    // the jammer at 3 puts the held heart there and the incoming one at 4.
    for (unsigned frames : {96u,97u}) {
        auto engine = LastExitHazardEngine();
        auto &live = engine->live; auto &board = live.board;
        live.automation.hp = live.thorns.hp = 400;
        live.remainingFrames = frames + 30; live.firstSwapPending = true; live.firstSwapModifierTenths = 10;
        board.tapeMask = (board.tapeMask | (UINT64_C(1) << 8)) & ~(UINT64_C(1) << 3);
        board.flags[3] = 0; board.flags[8] = PHOrbFlagTape;
        board.types[3] = PHOrbJammer; board.types[4] = 5; board.types[8] = 2;
        const auto held = board.tokens[4], source = board.tokens[9], donor = board.tokens[3];
        NSMutableDictionary *settings = [HeartSettings(HeartPolicy(40,1,@"four"),@[]) mutableCopy];
        settings[@"diagonal"] = @YES;
        auto session = HeartSession(engine,settings);
        const bool fits = frames > 96;
        const bool ready = UntilPhase(session,engine,fits ? @"arming" : @"stopped");
        NSDictionary *state = session.snapshot, *trace = state[@"searchTrace"];
        NSDictionary *inventory = trace[@"turnObjectives"][@"recoveryInventory"];
        Check(ready && !engine->stages && [state[@"recoveryActive"] boolValue] && [state[@"goals"] isEqual:@[]] &&
            [inventory[@"guaranteed"] isEqual:@3] && [inventory[@"possible"] isEqual:@4] &&
            [inventory[@"policyRequired"] isEqual:@4] && [inventory[@"requiredTakes"] isEqual:@1] &&
            [inventory[@"takeLimit"] isEqual:@(fits ? 1 : 0)] && [trace[@"timing"][@"moveBudgetFrames"] isEqual:@(frames)],
            "low HP needs one real heart exchange after the first-swap debit and has only a jammer to return");
        if (!ready) { [session queueStop:@"heart return did not reach its expected phase"]; continue; }
        if (!fits) {
            Check([trace[@"status"] isEqual:@"planning-blocked"] && ![trace[@"solverStarted"] boolValue] &&
                [trace[@"hazardFishingEligibilityReason"] isEqual:@"insufficient-time"] &&
                !engine->allowedSpinnerCell && !engine->allowedHazardToken && !engine->releases && ![state[@"executionHistory"] count],
                "exactly 96 frames cannot cover the strict heart-only return bound");
            continue;
        }
        CheckSearchAttemptTrace(trace);
        NSDictionary *timing = trace[@"fishingTiming"], *change = [trace[@"fishingExchanges"] firstObject];
        Check([trace[@"ordinarySearchSkipped"] isEqual:@"recovery-heart-exchange-required"] &&
            [trace[@"hazardFishingSelected"] boolValue] && [trace[@"path"] isEqual:@[@4,@9,@3]] &&
            [change[@"take"] isEqual:@5] && [change[@"takeColors"] isEqual:@32] && [change[@"leave"] isEqual:@(PHOrbJammer)] &&
            [timing[@"entryWaitFramesByTake"] isEqual:@[@37]] && [timing[@"waitFramesByTake"] isEqual:@[@68]] &&
            [timing[@"requiredFrames"] isEqual:@96] && [timing[@"fits"] boolValue] && [trace[@"evaluation"][@"heartFours"] isEqual:@1],
            "97 frames admit only the heart take with its 37-frame entry wait and 31-frame native conversion");
        engine->nativeSpinnerTiming = YES; engine->nativeSettleFrames = 6; engine->nativeFirstSwapFrames = frames;
        for (unsigned frame = 0; frame < 90 && !engine->releases && [session.snapshot[@"busy"] boolValue]; ++frame)
            Tick(session,engine,Frame(),1.0 / 30);
        state = session.snapshot;
        NSDictionary *record = state[@"lastFishingSuccess"], *entry = [record[@"fishEntries"] firstObject];
        Check([state[@"phase"] isEqual:@"turnWaiting"] && [record[@"generation"] isEqual:trace[@"generation"]] &&
            [record[@"firstSwapClock"][@"moveBudgetFrames"] isEqual:@96] && [record[@"confirmedSteps"] isEqual:@2] &&
            [entry[@"color"] isEqual:@5] && [entry[@"exitConfirmed"] boolValue] && [entry[@"convertedColor"] isEqual:@1] &&
            board.tokens[4] == source && board.types[4] == 5 && board.tokens[3] == held && board.types[3] == 5 &&
            board.tokens[9] == donor && board.types[9] == 1 && [record[@"releaseEvaluation"][@"heartFours"] isEqual:@1] &&
            [record[@"releaseEvaluation"][@"remainingHazards"] isEqual:@0] && [record[@"releaseConfirmed"] boolValue] &&
            engine->releases == 1 && !live.dragged && !engine->skillAttempts,
            "the actual heart take completes the four and the same jammer converts to water before release");
        [session queueStop:@"end conditional heart return"];
    }
}

static void HazardFishingTeamFallbackTest() {
    // The fire column at 0/5/10/15 is taped and always four. A six-color
    // table makes an ordinary exchange too expensive for the 100-frame clock.
    // Every take works for the leader's heart group after the recipe fails.
    auto engine = LastExitHazardEngine();
    engine->live.board.spinnerColors = 63;
    auto &leader = engine->live.assistRecovery;
    leader.leaderSignature = 77;
    leader.leaderGoalsKnown = leader.leaderAttackFloorKnown = true;
    leader.leaderGoals.items[leader.leaderGoals.count++] = {PHOrbGoalMatch,32,1,3};
    NSArray *recipe = @[@{@"kind":@"exact",@"colors":@1,@"count":@1,@"length":@3}];
    auto session = AssistSession(engine,AssistSettings(NO,recipe));
    const bool armed = UntilPhase(session,engine,@"arming");
    NSDictionary *failed = session.snapshot[@"lastFailedSearch"], *trace = session.snapshot[@"searchTrace"];
    NSDictionary *turn = trace[@"turnObjectives"], *fallback = turn[@"teamTurnFallback"];
    Check(armed && !engine->stages && [failed[@"turnObjectives"][@"teamTurnTier"] isEqual:@"recipe"] &&
        [failed[@"ordinarySearchSkipped"] isEqual:@"bomb-return-required"] &&
        [failed[@"multiFishingEligibilityReason"] isEqual:@"insufficient-time"] &&
        [failed[@"hazardFishingReason"] isEqual:@"no-route"] && [fallback[@"generation"] isEqual:failed[@"generation"]] &&
        [fallback[@"fishingBlocker"] isEqual:@"hazard-return-no-route"] && [fallback[@"message"] containsString:@"爆彈"] &&
        ![fallback[@"message"] containsString:@"剩餘原生操作時間不足"],
        "the fallback explains the failed mandatory bomb return using the recipe's own attempt");
    Check([turn[@"teamTurnTier"] isEqual:@"leader-attack"] && [turn[@"teamTurnOriginalGoals"] isEqual:recipe] &&
        ![trace[@"generation"] isEqual:failed[@"generation"]] && [trace[@"hazardFishingSelected"] boolValue] &&
        [trace[@"path"] isEqual:@[@4,@9,@8]] && [[trace[@"fishingExchanges"] firstObject][@"takeColors"] isEqual:@63] &&
        [trace[@"fishingTiming"][@"requiredFrames"] isEqual:@66] && [trace[@"timing"][@"moveBudgetFrames"] isEqual:@100],
        "the same clock admits all six take colors once the retry keeps only the leader goal");
    [session queueStop:@"end bomb return fallback"];
}

static void HazardFishingPreferenceTests() {
    // With 3 open the only ordinary paths without backtracking are 4 -> 3
    // and 4 -> 3 -> 8. Both leave the spinner untouched.
    for (auto hazard : {PHOrbBomb,PHOrbJammer,PHOrbPoison,PHOrbMortalPoison}) {
        auto engine = LastExitHazardEngine();
        auto &board = engine->live.board;
        board.tapeMask &= ~(UINT64_C(1) << 3); board.flags[3] &= ~PHOrbFlagTape;
        board.types[3] = 2; board.types[8] = hazard;
        if (hazard == PHOrbBomb) {
            // Ordinary transport alone moves the third bomb into 1..3.
            board.types[1] = board.types[2] = PHOrbBomb;
            board.types[15] = board.types[16] = board.types[17] = 5;
        } else {
            board.types[0] = 5;
            PHOrbGoalSet goals{};
            goals.items[goals.count++] = {PHOrbGoalMatch,32,1,3};
            PHOrbRoute path{};
            path.count = 3; path.cells[0] = 4; path.cells[1] = 3; path.cells[2] = 8;
            for (unsigned steps : {1u,2u}) {
                PHOrbBoard ordinary{};
                PHOrbEvaluation value{};
                Check(PHOrbReplay(&board,&path,steps,&ordinary) && PHOrbEvaluate(ordinary,goals,value) &&
                    value.goalsMet && value.hazardsSafe && !value.poisonErased && value.remainingHazards == 1 &&
                    value.combos == 4 && value.firstWaveCombos == 4 && value.heartRecoveryUnits == 28,
                    "both ordinary paths keep the heart group and three vertical matches but leave the hazard");
            }
        }
        auto session = LastExitHazardSession(engine);
        FishingIntent(session,engine);
        NSDictionary *trace = session.snapshot[@"searchTrace"], *first = [trace[@"candidateAttempts"] firstObject];
        CheckSearchAttemptTrace(trace);
        Check([session.snapshot[@"phase"] isEqual:@"arming"] && !trace[@"ordinarySearchSkipped"] &&
            [trace[@"hazardFishingEligibilityReason"] isEqual:@"eligible"] && [first[@"status"] isEqual:@"solved"] &&
            ![first[@"fishingRequested"] boolValue] && [trace[@"evaluation"][@"remainingHazards"] isEqual:@0] &&
            [trace[@"evaluation"][@"hazardsSafe"] boolValue] && [trace[@"evaluation"][@"unmatchedBombs"] isEqual:@0],
            "an eligible donor still admits an ordinary solution before considering an optional return");
        if (hazard == PHOrbBomb) {
            Check([trace[@"path"] isEqual:@[@4,@3,@8]] && ![trace[@"fishing"] boolValue] &&
                [trace[@"hazardFishingReason"] isEqual:@"ordinary-route-satisfied"] && [trace[@"hazardFishingBudgetMS"] isEqual:@0] &&
                ![trace[@"hazardFishingSelected"] boolValue] && [trace[@"candidateAttempts"] count] == 1 &&
                !engine->allowedSpinnerCell && !engine->allowedHazardToken,
                "three bombs matched on the first wave keep the ordinary path without a hazard attempt");
        } else {
            NSDictionary *selected = SelectedFishingAttempt(trace);
            Check([first[@"remainingHazards"] isEqual:@1] && [trace[@"hazardFishingSelected"] boolValue] &&
                [selected[@"improveOrdinary"] boolValue] && [selected[@"budgetMS"] unsignedIntValue] > 0 &&
                [selected[@"budgetMS"] unsignedIntValue] <= 40 && [trace[@"hazardFishingBudgetMS"] isEqual:@40] &&
                [trace[@"path"] isEqual:@[@4,@9,@8]] && [[trace[@"fishingExchanges"] firstObject][@"leave"] isEqual:@(hazard)] &&
                [trace[@"evaluation"][@"combos"] unsignedIntValue] >= 4 && [trace[@"evaluation"][@"firstWaveCombos"] unsignedIntValue] >= 4 &&
                [trace[@"evaluation"][@"heartRecoveryUnits"] unsignedIntValue] >= 28,
                "a short return removes the sole jammer or poison while preserving Combo and first-wave healing");
        }
        engine->nativeSpinnerTiming = YES; engine->nativeSettleFrames = 6;
        for (unsigned frame = 0; frame < 90 && !engine->releases && [session.snapshot[@"busy"] boolValue]; ++frame)
            Tick(session,engine,Frame(),1.0 / 30);
        NSDictionary *record = [session.snapshot[@"executionHistory"] lastObject], *released = record[@"releaseEvaluation"];
        Check([record[@"releaseConfirmed"] boolValue] && engine->releases == 1 && !engine->live.dragged &&
            [released[@"goalsMet"] boolValue] && [released[@"hazardsSafe"] boolValue] &&
            [released[@"unmatchedBombs"] isEqual:@0] && [released[@"poisonErased"] isEqual:@0] &&
            [released[@"remainingHazards"] isEqual:@0] && [released[@"scope"] isEqual:hazard == PHOrbBomb ?
                @"all-shared-spinner-phases" : @"observed-takes-target-independent-other-shared-phases"],
            "release rechecks the observed board and credits neither poison damage nor a residual hazard");
    }
}
