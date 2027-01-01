// Shared multi-take cases. These are written regression scenarios, not device
// evidence; the recorded poison board's inventory is not a solved-route claim.
static PHOrbBoard MultiFishingRecordedHeartBoard() {
    auto board = ShapeBoard(6,5,{});
    const uint8_t types[] = {3,2,3,2,3,4, 4,0,8,8,3,4, 0,4,5,5,3,1,
                             2,1,2,8,4,3, 3,8,0,3,1,3};
    std::copy(std::begin(types),std::end(types),board.types);
    board.spinnerMask = UINT64_C(1) << 5; board.spinnerColors = 63;
    return board;
}
static PHOrbSolveOptions MultiFishingHeartOptions() {
    auto options = PHOrbOptionsForQuality(PHOrbSearchQuality::Thorough);
    options.fishCell = 5; options.diagonal = true;
    options.goals.count = 2;
    options.goals.items[0] = {PHOrbGoalT,8,1,0};
    options.goals.items[1] = {PHOrbGoalFour,32,1,0};
    options.allowPoisonWithHeartFour = true;
    return options;
}
// 2026-11-08 Himmel device log, wave 3: two water/dark/heart spinners (cells
// 13 and 16), two fixed hearts, five colours plus a heart three. On device
// each cell received 400 ms and every plan slice expired; offline the same
// board solves with one heart take once a plan has enough time. The solo
// Session retry can spend up to 2000 ms without the geometry reserve, subject
// to the turn balance. CI 157 showed host speed decides the threshold, so
// this regression asserts solvability with the maximum budget, not timing.
static void MultiFishingRecordedDoubleSpinnerTests() {
    PHOrbBoard board{}; board.width = 6; board.height = 5;
    const uint8_t types[] = {0,1,2,1,4,0, 3,3,4,4,4,2, 0,1,1,4,5,0, 1,5,0,3,2,4, 3,3,3,5,1,3};
    for (unsigned i = 0; i < 30; ++i) {
        board.types[i] = types[i]; board.tokens[i] = i + 1;
        board.x[i] = int16_t(50 + i % 6 * 100); board.y[i] = int16_t(300 + i / 6 * 100);
    }
    board.spinnerMask = (UINT64_C(1) << 13) | (UINT64_C(1) << 16); board.spinnerColors = 0x32;
    auto options = PHOrbOptionsForQuality(PHOrbSearchQuality::Thorough);
    options.diagonal = true; options.goals.count = 2;
    options.goals.items[0] = {PHOrbGoalColors,31,5,0}; options.goals.items[1] = {PHOrbGoalMatch,32,1,3};
    Check(PHOrbInspectInventory(board,options).kind == PHOrbInventoryKind::GoalCapacity,
        "recorded double-spinner board lacks a fixed heart three without a take");
    const PHOrbTimedFishingTiming timing{480,2,6,12,30};
    for (int cell : {13,16}) {
        auto trial = options; trial.fishCell = cell; trial.milliseconds = PHOrbMaxSearchMilliseconds;
        std::atomic_bool cancel{false}; PHOrbMultiFishingResult result{};
        const auto status = PHOrbSolveMultiFishing(board,trial,nullptr,timing,PHOrbMultiFishingMaxExchanges,cancel,result,0);
        PHOrbBoard replay{}; PHOrbEvaluation evaluation{};
        Check(status == PHOrbSolveStatus::Solved && result.evaluation.goalsMet && result.evaluation.hazardsSafe &&
            result.route.exchangeCount >= 1 && result.reservation.fits &&
            PHOrbReplayMultiFishing(board,result.route,result.route.count - 1,replay) &&
            PHOrbEvaluateMultiFishing(board,result.route,trial,nullptr,evaluation) && evaluation.goalsMet,
            "each recorded spinner entry solves with one baseline take plan and replays");
        Check(result.evaluated == result.evaluationCalls + result.evaluationCacheHits &&
            result.evaluationCalls > 0 && result.evaluationCacheHits > 0,
            "recorded multi-take solve accounts for cached and fresh layout evaluations");
        std::printf("Recorded multi-take cache cell=%d status=%u steps=%u evaluated=%u calls=%u hits=%u ms=%u\n",
            cell,unsigned(status),result.route.count ? result.route.count - 1 : 0,result.evaluated,
            result.evaluationCalls,result.evaluationCacheHits,result.elapsedMS);
    }
    Check(PHOrbShouldRetryMultiFishing(true,false,800,false,true) &&
        !PHOrbShouldRetryMultiFishing(false,false,800,false,true) &&
        !PHOrbShouldRetryMultiFishing(true,true,800,false,true) &&
        !PHOrbShouldRetryMultiFishing(true,false,PHOrbSoloRetryMilliseconds,false,true) &&
        !PHOrbShouldRetryMultiFishing(true,false,800,true,true) &&
        !PHOrbShouldRetryMultiFishing(true,false,800,false,false),
        "multi-take retries once only for an unsolved, time-limited, uncancelled solo search below the retry budget");
}
// 0.5.107, dungeon 7843/2 B4, generations 10 and 12. Replay the recorded
// colors, leader goals and selected search budget with one fixed heart.
static void MultiFishingRecordedTwoHeartTests() {
    std::atomic_bool cancel{false};
    for (const auto &record : RecordedHeartBoards) {
        const auto puzzle = RecordedTwoHeartTakes(record);
        const auto &board = puzzle.board;
        const auto &options = puzzle.options;

        PHOrbMultiFishingResult result{};
        const auto status = PHOrbSolveMultiFishing(board,options,nullptr,RecordedHeartTiming,PHOrbMultiFishingMaxExchanges,
            cancel,result,PHOrbMultiFishingMaxGeometryExtra);
        PHOrbBoard replay{};
        const auto &first = result.route.exchanges[0], &second = result.route.exchanges[1];
        const unsigned gap = second.entry - first.exit;
        const unsigned window = first.leave == 2 ? 90 : 60; // Only wood and light are available.
        const unsigned secondWait = gap * 2 + 6 < window ? window + 1 : 157;
        const bool solved = status == PHOrbSolveStatus::Solved && result.route.exchangeCount == 2 &&
            result.route.plan.take[5] == 2 && result.reservation.fits && (first.leave == 2 || first.leave == 3) &&
            result.reservation.takeWaitFrames == 157 + secondWait && result.reservation.waitFramesByTake[1] == secondWait &&
            result.firstSolutionMicros / 1000 <= result.elapsedMS &&
            PHOrbReplayMultiFishing(board,result.route,result.route.count - 1,replay);
        std::printf("7843-2 B4 G%u: status=%u replayed=%u heartTakes=%u steps=%u budgetMS=%u elapsedMS=%u firstSolutionMS=%.3f\n",
            record.generation, unsigned(status), unsigned(solved), unsigned(result.route.plan.take[5]),
            result.route.count ? result.route.count - 1u : 0u, options.milliseconds, result.elapsedMS, result.firstSolutionMicros / 1000.0);
        Check(solved,"both recorded 5x4 boards solve with two heart takes inside the original move clock");
        if (!solved) continue;
        for (unsigned color = 0; color < PHOrbBasicTypes; ++color) {
            replay.types[record.spinner] = uint8_t(color);
            const auto groups = AssistFishingFirstGroups(replay);
            bool lightColumn = false, hearts = false;
            for (const auto &group : groups) {
                const unsigned start = *group.begin();
                if (replay.types[start] == 5) hearts = true;
                if (replay.types[start] == 3 && group.size() == 4 && group.count(start + 5) &&
                    group.count(start + 10) && group.count(start + 15)) lightColumn = true;
            }
            Check(lightColumn && hearts && groups.size() >= 4,
                "every spinner phase retains an independent light column, heart match and four first-wave combos");
        }
    }
}
static void MultiFishingShapeChoiceTests() {
    // The fixed light T consumes all five light. The only dark is at 23,
    // and the wood/light spinner cannot add dark for the light-or-dark L.
    auto board = AssistFishingFiveBoard(); board.spinnerColors = 12;
    auto options = AssistFishingOptions();
    options.goals.items[options.goals.count++] = {PHOrbGoalL,24,1,0};
    const auto below = PHOrbPlanMultiFishing(board,options,nullptr,4);
    const auto inventory = PHOrbPlanMultiFishing(board,options,nullptr,5);
    Check(below.valid && below.enumerationComplete && !below.count && inventory.enumerationComplete &&
        inventory.fixed[3] == 5 && inventory.fixed[4] == 1 && inventory.minimumExchanges == 5 &&
        inventory.count == 1 && inventory.plans[0].take[3] == 5 && inventory.plans[0].leave[2] == 5,
        "the light T cannot also pay for a light-or-dark L on the wood/light table");
    auto witness = AssistFishingFiveWitness();
    witness.plan = inventory.plans[0];
    PHOrbEvaluation value{};
    Check(PHOrbEvaluateMultiFishing(board,witness,options,nullptr,value) && value.goalsMet && value.hazardsSafe &&
        value.goalHits[0] == 1 && value.goalHits[1] == 1 && value.goalHits[2] == 1,
        "five light takes replay the original T, heart four and independent L in every release color");

    for (const auto &shared : {PHOrbGoal{PHOrbGoalL,8,1,0}, PHOrbGoal{PHOrbGoalExact,8,1,5},
            PHOrbGoal{PHOrbGoalMatch,8,1,5}}) {
        auto trial = options; trial.goals.items[0] = shared;
        Check(PHOrbPlanMultiFishing(board,trial,nullptr,0).count == 1,
            "an existing light L or compatible length can share the same five light with the choice");
    }
    // Nine fixed light and four fixed dark. The selected spinner supplies
    // either the tenth light or the fifth dark, with no fixed choice of L.
    board.spinnerColors = 24; board.types[14] = 3;
    for (unsigned i : {7u,13u,19u,20u}) board.types[i] = 3;
    for (unsigned i : {0u,1u,2u}) board.types[i] = 4;
    Check(PHOrbPlanMultiFishing(board,options,nullptr,0).count == 1,
        "different L colors may satisfy the inventory bound in different phases");
    board.types[0] = 0;
    Check(!PHOrbPlanMultiFishing(board,options,nullptr,0).count,
        "one release phase lacking both independent L choices prevents a zero-take plan");
}

static void MultiFishingTakeChoiceTests() {
    auto board = Board(6,5,1);
    const uint8_t types[] = {3,4,5,0,3,0, 4,2,3,4,5,3, 5,2,2,2,3,4, 3,2,1,1,4,5, 5,3,4,5,3,0};
    std::copy_n(types,std::size(types),board.types);
    board.spinnerMask = UINT64_C(1) << 14; board.spinnerColors = 63; board.fixedStart = 8;
    TapeExcept(board,{7,13,14,15,19});
    auto options = AssistFishingOptions(); options.goals = Goals(PHOrbGoalL,3);
    // The 15 possible donor pairs for two fire takes exceed the plan cap.
    // Fire 3,5,29 are taped too far apart to share an L. Water 20,21 can.
    const auto inventory = PHOrbPlanMultiFishing(board,options,nullptr,3);
    Check(inventory.valid && inventory.enumerationComplete && inventory.selectionTruncated &&
        inventory.count == PHOrbAssistFishingMaxPlans && inventory.minimumExchanges == 2 &&
        inventory.plans[0].take[0] == 2 && inventory.plans[0].leave[2] == 2,
        "the lowest-cost two-fire take remains first when donor alternatives fill the cap");
    const auto end = inventory.plans + inventory.count;
    const auto water = std::find_if(inventory.plans,end,[](const auto &plan) {
        return plan.take[1] == 3 && plan.leave[2] == 3;
    });
    Check(water != end,"the three-water alternative survives the many two-fire donor pairs");
    if (water == end) return;
    PHOrbMultiFishingRoute route{};
    const uint8_t path[] = {7,14,13,14,19,14,15};
    route.count = uint8_t(std::size(path)); std::copy_n(path,route.count,route.cells);
    route.diagonal = true; route.fishCell = 14; route.exchangeCount = 3; route.plan = *water;
    route.exchanges[0] = {1,2,1,2}; route.exchanges[1] = {3,4,1,2}; route.exchanges[2] = {5,6,1,2};
    PHOrbBoard replay{}; PHOrbEvaluation value{};
    Check(PHOrbReplayMultiFishing(board,route,6,replay) && PHOrbEvaluateMultiFishing(board,route,options,nullptr,value) &&
        value.goalsMet && value.hazardsSafe,"the retained water plan pays all three wood donors in six moves");
    const std::set<unsigned> waterL{7,13,19,20,21};
    for (unsigned color = 0; color < PHOrbBasicTypes; ++color) {
        replay.types[14] = uint8_t(color);
        const auto groups = AssistFishingFirstGroups(replay);
        Check(replay.types[7] == 1 && std::find(groups.begin(),groups.end(),waterL) != groups.end(),
            "the independent group oracle retains the exact water L in every release color");
    }
}

static void FixedStartFishingDonorTest() {
    // The two nearest water orbs could pay for two fire takes on paper,
    // but the orb at cell 8 is held. Keep the all-phase admission case here.
    auto board = Board(6,5,1);
    const uint8_t types[] = {2,2,2,2,2,3, 3,0,1,0,3,3, 3,1,2,2,3,4, 4,0,4,4,4,4, 5,5,5,5,5,5};
    std::copy_n(types,std::size(types),board.types);
    board.spinnerMask = UINT64_C(1) << 14; board.spinnerColors = 63; board.fixedStart = 9;
    auto options = PHOrbOptionsForQuality(PHOrbSearchQuality::Thorough);
    options.fishCell = 14; options.diagonal = false; options.goals = Goals(PHOrbGoalL,3);
    const PHOrbTimedFishingTiming timing{390,2,6,12,30,PHOrbFishingMinimumCountdown,false};
    std::atomic_bool cancel{false};
    PHOrbMultiFishingResult result{};
    const auto status = PHOrbSolveMultiFishing(board,options,nullptr,timing,PHOrbMultiFishingMaxExchanges,
        cancel,result,PHOrbMultiFishingMaxGeometryExtra);
    const auto &inventory = result.inventory;
    Check(PHOrbFishingExchangeLimit(board.spinnerColors,timing,options.steps) == 2 && inventory.selectionTruncated &&
        inventory.count == PHOrbAssistFishingMaxPlans && std::all_of(inventory.plans,inventory.plans + inventory.count,
            [](const auto &plan) { return plan.exchangeCount == 2 && plan.take[0] == 2; }),
        "unaffordable take vectors cannot crowd out two-fire donor alternatives");
    PHOrbBoard replay{};
    PHOrbEvaluation checked{};
    const auto &route = result.route;
    const bool solved = status == PHOrbSolveStatus::Solved && route.cells[0] == 8 && route.exchangeCount == 2 &&
        route.plan.leave[1] <= 1 && result.reservation.fits && PHOrbReplayMultiFishing(board,route,route.count - 1,replay) &&
        replay.tokens[route.cells[route.count - 1]] == board.tokens[8] &&
        PHOrbEvaluateMultiFishing(board,route,options,nullptr,checked) && checked.goalsMet && checked.hazardsSafe;
    Check(solved,"the held water orb survives both fire takes and funds neither exit");
}

static void MultiFishingTests() {
    MultiFishingRecordedDoubleSpinnerTests();
    MultiFishingRecordedTwoHeartTests();
    MultiFishingShapeChoiceTests();
    MultiFishingTakeChoiceTests();
    FixedStartFishingDonorTest();
    auto board = MultiFishingRecordedHeartBoard(); auto options = MultiFishingHeartOptions();
    const auto one = PHOrbPlanMultiFishing(board,options,nullptr,1);
    const auto two = PHOrbPlanMultiFishing(board,options,nullptr,2);
    Check(one.valid && one.enumerationComplete && !one.count && two.valid && two.count &&
        two.minimumExchanges == 2 && two.fixed[3] == 9 && two.fixed[5] == 2,
        "recorded two-heart/four-mortal board needs two net heart takes; poison does not reject ordinary multi planning");
    for (unsigned p = 0; p < two.count; ++p) {
        const auto &plan = two.plans[p];
        Check(plan.exchangeCount == 2 && plan.take[5] == 2 && !plan.leave[5] &&
            !plan.predictedTurns && !plan.providers && plan.goals.count == 2,
            "ordinary plans preserve T and heart-four without inventing recovery L or sacrificing required hearts");
        unsigned takes = 0, leaves = 0;
        for (unsigned c = 0; c < 6; ++c) { takes += plan.take[c]; leaves += plan.leave[c]; }
        Check(takes == 2 && leaves == 2 && plan.leave[3] <= 4,
            "all ordinary takes are paid with real basic-color donors while reserving the five-light T");
    }

    auto restricted = board; restricted.spinnerColors = 7; restricted.types[5] = 0;
    const auto absent = PHOrbPlanMultiFishing(restricted,options,nullptr,6);
    Check(absent.valid && absent.enumerationComplete && !absent.count && !absent.visitedStates,
        "fire-water-wood-only spinner rejects a missing heart in inventory before path search");
    restricted.spinnerColors = 1;
    Check(!PHOrbPlanMultiFishing(restricted,options,nullptr,6).valid,
        "a singleton spinner color is not a fishing source and cannot create an endless wait");
    auto invalidRecovery = AssistFishingEvidence(0);
    Check(!PHOrbPlanMultiFishing(board,options,&invalidRecovery,6).valid,
        "a nonnull recovery request must be active; nullptr is the explicit ordinary mode");

    auto multi = board;
    multi.spinnerMask |= (UINT64_C(1) << 0) | (UINT64_C(1) << 29);
    const auto three = PHOrbPlanMultiFishing(multi,options,nullptr,2);
    Check(three.valid && three.count && three.minimumExchanges == 2 && three.fixed[3] == 7 && three.fixed[5] == 2,
        "three-spinner inventory excludes all dynamic cells from donors and selects one target for two-heart fishing");
    auto legacyRecovery = AssistFishingEvidence();
    Check(!PHOrbPlanAssistFishing(board,options,legacyRecovery,6).valid &&
        !PHOrbPlanAssistFishing(multi,options,legacyRecovery,6).valid,
        "legacy assist API preserves its original basic-token/single-spinner validation contract");

    // A known five-take route is ordinary light L/T/four when the complete
    // goals are supplied directly; it needs no invented active void status.
    auto known = AssistFishingFiveBoard(); auto knownRoute = AssistFishingFiveWitness();
    auto knownOptions = AssistFishingOptions(); knownOptions.goals = knownRoute.plan.goals;
    knownRoute.plan.predictedTurns = knownRoute.plan.providers = 0;
    PHOrbBoard replay{}; PHOrbEvaluation evaluation{};
    Check(PHOrbReplayMultiFishing(known,knownRoute,knownRoute.count - 1,replay) &&
        PHOrbEvaluateMultiFishing(known,knownRoute,knownOptions,nullptr,evaluation) && evaluation.goalsMet,
        "shared ordinary evaluation accepts an explicit five-exchange witness while retaining its user-supplied L");
    auto withPoison = known; withPoison.types[0] = PHOrbMortalPoison;
    Check(PHOrbReplayMultiFishing(withPoison,knownRoute,knownRoute.count - 1,replay) &&
        replay.types[0] == PHOrbMortalPoison && replay.tokens[0] == withPoison.tokens[0],
        "nonbasic tokens and their identities survive replay without entering the basic-color spinner");
    auto inPlace = withPoison;
    Check(PHOrbReplayMultiFishing(inPlace,knownRoute,0,inPlace) && PHOrbSameBoard(&inPlace,&withPoison),
        "multi replay permits aliased input/output and validates the entire route before returning prefix zero");
    auto badDonor = known; badDonor.types[13] = PHOrbMortalPoison;
    Check(!PHOrbReplayMultiFishing(badDonor,knownRoute,1,replay),
        "a nonbasic future donor invalidates the whole route even when asking for an earlier prefix");
    auto badHeld = known; badHeld.types[7] = PHOrbMortalPoison;
    Check(!PHOrbReplayMultiFishing(badHeld,knownRoute,1,replay),
        "a held poison token cannot enter a spinner whose color table contains only basic colors");
    auto blocked = known; blocked.spinnerMask |= UINT64_C(1) << 13;
    Check(!PHOrbReplayMultiFishing(blocked,knownRoute,1,replay),
        "replay never crosses an unselected spinner even when another selected spinner has a valid take");
    auto impossibleColor = known; impossibleColor.spinnerColors = 36; impossibleColor.types[14] = 2;
    Check(!PHOrbReplayMultiFishing(impossibleColor,knownRoute,1,replay),
        "every requested take must exist in the actual restricted spinner table");
    impossibleColor = known; impossibleColor.spinnerColors = 40; impossibleColor.types[14] = 3;
    Check(!PHOrbReplayMultiFishing(impossibleColor,knownRoute,1,replay),
        "every donor and held entry must also belong to that spinner's restricted table");

    auto plusHeart = known; plusHeart.types[24] = 2; plusHeart.spinnerColors = 44;
    const auto mixed = PHOrbPlanMultiFishing(plusHeart,knownOptions,nullptr,6);
    Check(mixed.count && mixed.minimumExchanges == 6 && mixed.plans[0].take[3] == 5 &&
        mixed.plans[0].take[5] == 1 && mixed.plans[0].leave[2] == 6,
        "one ordinary plan jointly fills light and heart shortages within its wood-light-heart table");
    plusHeart.spinnerColors = 12;
    Check(!PHOrbPlanMultiFishing(plusHeart,knownOptions,nullptr,6).count,
        "an unavailable heart cannot be hidden by a feasible light-take part of the same multicolor request");

    // Under the initial shared phase, one of two disjoint heart-fours always
    // exists. Resetting the selected spinner's phase can remove both; a poison
    // triple then makes that previously correlated assumption unsafe.
    auto phaseBoard = ShapeBoard(6,5,{});
    for (unsigned i = 0; i < 30; ++i) phaseBoard.types[i] = uint8_t(1 + i % 2);
    phaseBoard.types[0] = 0; phaseBoard.types[24] = 5;
    for (unsigned i : {1u,2u,3u,25u,26u,27u}) phaseBoard.types[i] = 5;
    for (unsigned i : {12u,13u,14u}) phaseBoard.types[i] = PHOrbMortalPoison;
    phaseBoard.types[10] = phaseBoard.types[11] = 1;
    phaseBoard.spinnerMask = (UINT64_C(1) << 0) | (UINT64_C(1) << 24); phaseBoard.spinnerColors = 33;
    auto phaseOptions = MultiFishingHeartOptions(); phaseOptions.fishCell = 0;
    phaseOptions.goals = Goals(PHOrbGoalFour,32);
    PHOrbMultiFishingRoute phaseRoute; phaseRoute.count = 2; phaseRoute.cells[0] = 10; phaseRoute.cells[1] = 11;
    phaseRoute.fishCell = 0; phaseRoute.diagonal = true; phaseRoute.plan.goals = phaseOptions.goals;
    PHOrbEvaluation shared{};
    Check(PHOrbEvaluateWithOptions(phaseBoard,phaseOptions,shared) && shared.goalsMet && shared.hazardsSafe,
        "fixture has one first-wave heart-four in either original shared spinner phase");
    Check(PHOrbEvaluateMultiFishing(phaseBoard,phaseRoute,phaseOptions,nullptr,evaluation) &&
        !evaluation.goalsMet && !evaluation.heartFours && !evaluation.hazardsSafe && evaluation.mortalPoisonErased >= 3,
        "independent selected-spinner phases cannot borrow a heart-four from stale shared correlation for poison safety");
    auto mismatched=phaseRoute; mismatched.plan.goals.firstWaveHearts=true;
    Check(!PHOrbEvaluateMultiFishing(phaseBoard,mismatched,phaseOptions,nullptr,evaluation),
        "route replay rejects a stored goal set with a different first-wave healing policy");
    mismatched=phaseRoute; mismatched.plan.goals.minimumFirstWaveCombos=1;
    Check(!PHOrbEvaluateMultiFishing(phaseBoard,mismatched,phaseOptions,nullptr,evaluation),
        "route replay rejects a stored plan with a different independent first-wave Combo minimum");
    auto beforeExchange = phaseBoard; beforeExchange.types[6] = beforeExchange.types[7] = 0;
    PHOrbRoute nativeRoute{}; nativeRoute.count = 3; nativeRoute.cells[0] = 6; nativeRoute.cells[1] = 0; nativeRoute.cells[2] = 7;
    nativeRoute.diagonal = nativeRoute.fishing = true; nativeRoute.fishCell = 0; nativeRoute.fishColor = 5;
    nativeRoute.fishingExchangeCount = 1; nativeRoute.fishingExchanges[0] = {1,2,5,0};
    uint32_t thornDamage = UINT32_MAX; uint8_t thornContacts = UINT8_MAX;
    Check(PHOrbReplay(&beforeExchange,&nativeRoute,nativeRoute.count - 1,&replay) &&
        PHOrbEvaluateWithOptions(replay,phaseOptions,shared) && shared.goalsMet && shared.hazardsSafe &&
        PHOrbEvaluateRoute(beforeExchange,nativeRoute,phaseOptions,evaluation,thornDamage,thornContacts) &&
        !evaluation.goalsMet && !evaluation.hazardsSafe && !evaluation.heartFours && !thornDamage && !thornContacts,
        "generic native route verification cannot accept the correlated replay phase after an explicit exchange");
    PHOrbEvaluation direct{};
    Check(PHOrbEvaluateMultiFishingBoard(replay,0,phaseOptions,direct) &&
        direct.goalsMet == evaluation.goalsMet && direct.hazardsSafe == evaluation.hazardsSafe &&
        direct.heartFours == evaluation.heartFours && direct.mortalPoisonErased == evaluation.mortalPoisonErased,
        "native route and shared planner use one independent final-board evaluation contract");
    auto unsupportedActivity = phaseOptions; unsupportedActivity.activity.firstWaveOnly = true;
    Check(!PHOrbEvaluateMultiFishingBoard(replay,0,unsupportedActivity,direct),
        "independent fishing evaluation cannot silently drop unsupported activity goals");
    for (auto preference : {&PHOrbActivityObjective::comboBeforeAttack,&PHOrbActivityObjective::preferFirstWaveCombos,
        &PHOrbActivityObjective::preferHeartFour,&PHOrbActivityObjective::preferHeartThree,&PHOrbActivityObjective::preferLongMatchAttack}) {
        auto unsupported=phaseOptions; unsupported.activity.*preference=true;
        Check(!PHOrbEvaluateMultiFishingBoard(replay,0,unsupported,direct),"a 4P-only ranking flag cannot enter multi-take replay");
    }
    for (bool rows : {false,true}) {
        auto shapes=ShapeBoard(6,5,{});
        // Turning the selected corner from fire to water breaks a square
        // (9 -> 8) or a two-row link (12 -> 11). The second spinner is remote.
        for (unsigned y=0;y<(rows ? 2u : 3u);++y)
            for (unsigned x=0;x<(rows ? 6u : 3u);++x) shapes.types[y*6+x]=0;
        shapes.spinnerMask=UINT64_C(1)|(UINT64_C(1)<<29); shapes.spinnerColors=3; shapes.types[29]=1;
        PHOrbSolveOptions probe; probe.fishCell=0;
        Check(PHOrbEvaluateMultiFishingBoard(shapes,0,probe,direct) && direct.largestGroups[0]==(rows ? 11 : 8) &&
            direct.rowGroups[0]==(rows ? 1 : 0) && !direct.squareGroups[0] && !direct.linkGroups[0],
            "the independent target colour can remove a first-phase square or 12-link while preserving one complete row");
        if (rows) {
            for (unsigned x=0;x<6;++x) shapes.types[6+x]=uint8_t(1+(x+2)%4);
            Check(PHOrbEvaluateMultiFishingBoard(shapes,0,probe,direct) && !direct.rowGroups[0] && direct.largestGroups[0]==5,
                "a row that needs the selected corner is absent from the all-phase result");
        }
    }
    for (unsigned chosen : {0u,5u}) for (unsigned other : {0u,5u}) {
        auto concrete = phaseBoard; concrete.types[0] = uint8_t(chosen); concrete.types[24] = uint8_t(other);
        concrete.spinnerMask = concrete.spinnerColors = 0;
        const auto groups = AssistFishingFirstGroups(concrete);
        const bool heartFour = std::find(groups.begin(),groups.end(),std::set<unsigned>{0,1,2,3}) != groups.end() ||
            std::find(groups.begin(),groups.end(),std::set<unsigned>{24,25,26,27}) != groups.end();
        Check(heartFour == (chosen == 5 || other == 5),
            "independent line/group oracle covers every selected-color and untouched shared-phase combination");
    }

    PHOrbTimedFishingTiming timing{390,2,8,3,15};
    const auto reserved = PHOrbReserveMultiFishing(known,knownRoute,timing);
    Check(reserved.valid && !reserved.fits && reserved.takeWaitFrames == 450,
        "native candidate reservation charges all five waits even when its ordinary goals need no recovery state");
    PHOrbMultiFishingResult result{}; std::atomic_bool cancel{true};
    Check(PHOrbSolveMultiFishing(board,options,nullptr,timing,2,cancel,result) == PHOrbSolveStatus::Cancelled && !result.route.count,
        "cancelled ordinary multi-take solve never publishes an executable route");
}
