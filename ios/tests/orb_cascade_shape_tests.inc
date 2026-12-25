// Authored source regression. Compile/run only with explicit build/test approval.
static PHOrbBoard CascadeSquareBoard() {
    auto board = Board(7,6,1);
    std::fill_n(board.types,42,0);
    // All fire is marked initially. Hearts have neither a triple nor a
    // common row; after fire removal the three columns each retain 3 hearts.
    for (unsigned i : {2u,3u,10u,11u,16u,25u,30u,38u,39u}) board.types[i] = 5;
    return board;
}
static void CascadeShapeTests() {
    PHOrbEvaluation value{};
    auto board = CascadeSquareBoard();
    PHOrbSolveOptions options; options.goals = Goals(PHOrbGoalSquare,32);
    Check(PHOrbEvaluateWithOptions(board,options,value) && !value.goalsMet && !value.cascadeShapes,
        "default shape policy rejects a later square");
    options.allowCascadeShapes = true;
    Check(PHOrbEvaluateWithOptions(board,options,value) && value.goalsMet && value.goalHits[0] == 1 &&
        value.cascadeGoalHits[0] == 1 && value.cascadeWaves == 1 && value.cascadeShapes &&
        !value.heartMatches && !value.heartFours && !(value.firstWaveColors & 32),
        "verified cascade mode accepts exactly nine settled hearts without crediting first-wave recovery");
    options.goals.items[0].count = 2;
    Check(PHOrbEvaluateWithOptions(board,options,value) && !value.goalsMet && value.goalHits[0] == 1,
        "one later square cannot satisfy two copies of the same goal");
    options.goals.items[0].count = 1;
    options.goals.items[options.goals.count++] = {PHOrbGoalCombo,0,2,0}; options.goals.comboFirstWave = true;
    Check(PHOrbEvaluateWithOptions(board,options,value) && value.cascadeShapes && value.goalHits[0] == 1 &&
        value.goalHits[1] == value.firstWaveCombos && value.goalHits[1] < value.combos,
        "later shapes do not supply a first-removal Combo threshold");
    options.goals = Goals(PHOrbGoalSquare,32);
    auto merged = board; merged.types[5] = 5;
    Check(PHOrbEvaluateWithOptions(merged,options,value) && !value.goalsMet,
        "a tenth marked heart joining the settled square invalidates its shape");
    for (unsigned contract = 0; contract < 4; ++contract) {
        auto strict = options;
        if (contract == 0) strict.goals.bonusFirstWave = true;
        if (contract == 1) strict.goals.firstWaveHearts = true;
        if (contract == 2) strict.activity.firstWaveOnly = true;
        if (contract == 3) strict.fixedBoard.firstColors = 32;
        Check(PHOrbEvaluateWithOptions(board,strict,value) && !value.cascadeShapes && !value.goalsMet,
            "first-wave bonus, healing, activity and fixed contracts cannot be relaxed by the switch");
    }
    auto spinner = board; spinner.spinnerMask = UINT64_C(1); spinner.spinnerColors = 1;
    Check(PHOrbEvaluateWithOptions(spinner,options,value) && !value.cascadeShapes,
        "even a single-color spinner keeps the existing shape policy");
    auto blocked = board; blocked.unmatchableColors = 32;
    Check(PHOrbEvaluateWithOptions(blocked,options,value) && !value.goalsMet,
        "cascade mode never erases a currently unmatchable color");
    auto poison = board;
    for (unsigned i = 0; i < 42; ++i) if (poison.types[i] == 0) poison.types[i] = PHOrbPoison;
    options.allowPoisonWithHeartFour = true;
    Check(PHOrbEvaluateWithOptions(poison,options,value) && value.goalsMet && !value.hazardsSafe,
        "later heart shape cannot authorize first-wave poison consumption");
    options.allowPoisonWithHeartFour = false;
    auto exact = ShapeBoard(6,5,{16,22,26,27,28});
    for (unsigned i : {24u,25u,20u,21u,10u}) exact.types[i] = 5;
    options.goals = Goals(PHOrbGoalExact,32,1,5);
    Check(PHOrbEvaluateWithOptions(exact,options,value) && value.goalsMet && value.cascadeGoalHits[0] == 1,
        "opt-in exact length counts the actually removed later group");
    // Clearing three alternating columns of hearts drops the top fire orbs
    // between the other three fire orbs already on the bottom row.
    auto row = ShapeBoard(6,5,{0,2,4,25,27,29});
    for (unsigned x : {0u,2u,4u}) for (unsigned y = 1; y < 5; ++y) row.types[y*6+x] = 5;
    options.goals = Goals(PHOrbGoalRow);
    Check(PHOrbEvaluate(row,options.goals,value) && !value.goalsMet &&
        PHOrbEvaluateWithOptions(row,options,value) && value.goalsMet && value.cascadeGoalHits[0] == 1 &&
        !value.rowGroups[0] && value.firstWaveCombos == 3 && value.combos == 4,
        "a settled row requires cascade opt-in and earns no first-wave row credit");
    // The full fire column is below the seven-orb group minimum. Two fire
    // orbs land beside it only after the seven connected hearts clear.
    auto column = ShapeBoard(6,5,{0,6,12,18,24,1,8});
    for (unsigned i : {7u,13u,19u,25u,14u,20u,26u}) column.types[i] = 5;
    column.minMatch = 7;
    options.goals = Goals(PHOrbGoalColumn);
    Check(PHOrbEvaluate(column,options.goals,value) && !value.goalsMet &&
        PHOrbInspectInventory(column,options).kind == PHOrbInventoryKind::None &&
        PHOrbEvaluateWithOptions(column,options,value) && value.goalsMet && value.cascadeGoalHits[0] == 1 &&
        value.firstWaveCombos == 1 && value.combos == 2,
        "a new side branch can complete an ordinary column after gravity");
    options.goals = Goals(PHOrbGoalPureColumn);
    Check(PHOrbEvaluateWithOptions(column,options,value) && !value.goalsMet && !value.cascadeGoalHits[0],
        "a merged later group cannot supply a pure column");
    options.goals = Goals(PHOrbGoalSquare,32);
    board.fixedStart = 1;
    board.tapeMask = ((UINT64_C(1)<<42)-1) & ~UINT64_C(3);
    for (unsigned i = 2; i < 42; ++i) board.flags[i] = PHOrbFlagTape;
    options.steps = 1; options.beam = 16; options.milliseconds = 500;
    PHOrbRoute route{}; std::atomic_bool cancel{false};
    const auto original = board;
    Check(PHOrbSolve(board,options,cancel,route) == PHOrbSolveStatus::Solved && route.count == 2,
        "bounded drag finds the harmless exchange preserving a known cascade square");
    uint32_t damage = 0; uint8_t contacts = 0;
    Check(!std::memcmp(&board,&original,sizeof(board)) &&
        PHOrbEvaluateRoute(board,route,options,value,damage,contacts) && value.goalsMet && value.cascadeGoalHits[0] == 1,
        "returned cascade route preserves input and passes the same full replay evaluator");
    options.allowCascadeShapes = false;
    Check(PHOrbEvaluateRoute(board,route,options,value,damage,contacts) && !value.goalsMet,
        "the same route loses authorization under the legacy shape scope");
    PHOrbSnapshot state{}; state.noSkyfall = {0,1,true};
    Check(PHOrbNoSkyfallConfirmed(&state),"a verified native no-skyfall bit is sufficient in solo");
    auto changed = state; changed.noSkyfall.stageFlag = 0;
    Check(!PHOrbSameNoSkyfall(&state,&changed),"revoking the stage source invalidates the bound policy");
    changed.noSkyfall = {1,0,true};
    Check(PHOrbNoSkyfallConfirmed(&changed) && !PHOrbSameNoSkyfall(&state,&changed),
        "a new sufficient source does not silently replace captured evidence");
    changed.noSkyfall.skillTurns = 512;
    Check(!PHOrbNoSkyfallConfirmed(&changed),"a negative ten-bit duration is not positive no-skyfall evidence");

    // Exact 0.5.83 attachment 41da4d40. The recorded partial candidate has
    // NO cascade; enabling the feature must not relabel it as three squares.
    auto logged = Board(7,6,1);
    for (unsigned i = 0; i < 42; ++i) logged.types[i] = i < 28 ? 1 : 0;
    const uint8_t path[] = {21,29,22,30,31,23,30,24,32,39,31,30,29,37,38,30,
        24,25,32,24,17,25,33,26,34,40,32,24,16,10,17,25,26,34,41,33,27,34,33,32,24,16,9,3,10,17,25};
    PHOrbRoute recorded{}; recorded.count = uint8_t(sizeof(path)); recorded.diagonal = true;
    std::copy(std::begin(path),std::end(path),recorded.cells);
    options = {}; options.diagonal = true; options.allowCascadeShapes = true;
    options.goals.count = 2; options.goals.items[0] = {PHOrbGoalSquare,2,2,0}; options.goals.items[1] = {PHOrbGoalSquare,1,1,0};
    Check(PHOrbEvaluateRoute(logged,recorded,options,value,damage,contacts) && !value.goalsMet &&
        value.goalHits[0] == 1 && value.goalHits[1] == 1 && !value.cascadeWaves,
        "logged 46-step partial candidate stays unmet under cascade mode");
    options.steps = 48; options.beam = 512; options.milliseconds = 800; options.backtrackLimit = 2;
    for (unsigned budget : {800u,2000u}) {
        options.milliseconds = budget;
        const auto status = PHOrbSolve(logged,options,cancel,route);
        PHOrbEvaluation replayValue{};
        const bool replayed = route.count && PHOrbEvaluateRoute(logged,route,options,replayValue,damage,contacts);
        std::printf("Cascade acceptance: {\"budgetMS\":%u,\"status\":%u,\"hits\":[%u,%u],\"steps\":%u,\"elapsedMS\":%u,\"cascadePasses\":%u,\"squarePasses\":%u,\"replayed\":%s,\"cascadeWaves\":%u,\"path\":[",
            budget,unsigned(status),unsigned(route.goalHits[0]),unsigned(route.goalHits[1]),
            route.count ? unsigned(route.count-1) : 0u,unsigned(route.elapsedMS),
            unsigned(route.cascadeRecoveryPasses),unsigned(route.squareRecoveryPasses),replayed ? "true" : "false",unsigned(replayValue.cascadeWaves));
        for (unsigned i = 0; i < route.count; ++i) std::printf("%s%u",i ? "," : "",unsigned(route.cells[i]));
        std::printf("]}\n");
        Check(route.count <= 49 && route.cascadeRecoveryPasses <= 2 && route.squareRecoveryPasses <= 2,
            "recorded 28-water 14-fire search retains its original movement and pass bounds");
        if (route.count) {
            Check(replayed && route.goalHits[0] == replayValue.goalHits[0] && route.goalHits[1] == replayValue.goalHits[1] &&
                route.goalsMet == replayValue.goalsMet,
                "every complete or partial route reports the square hits confirmed on replay");
        }
        Check((status == PHOrbSolveStatus::Solved) == (replayed && replayValue.goalsMet && replayValue.hazardsSafe),
            "the recorded search reports solved exactly when a safe replay meets both square goals");
    }
    // Intentionally no assertion that the logged board is solved: no witness
    // has yet been produced within its 48-step/800-ms budget.
}
