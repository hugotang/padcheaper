static void ColumnInventoryTests() {
    std::atomic_bool cancel{false}; PHOrbRoute route{}; PHOrbEvaluation evaluation{};
    const auto branched = ShapeBoard(6,5,{2,8,14,20,26,12,13});
    auto goals = Goals(PHOrbGoalColumn);
    goals.items[goals.count++] = {PHOrbGoalExact,1,1,7};
    Check(PHOrbInspectInventory(branched,goals).kind == PHOrbInventoryKind::None &&
        PHOrbEvaluate(branched,goals,evaluation) && evaluation.goalsMet,
        "a saved ordinary column can share the same seven-orb group with Exact(7)");
    goals.bonusFirstWave = true;
    auto issue = PHOrbInspectInventory(branched,goals);
    Check(issue.kind == PHOrbInventoryKind::ShapeOrbs && issue.required == 12 && issue.available == 7,
        "a five-orb bonus column and an exact seven must be separate groups");
    goals.bonusFirstWave = false; goals.items[1].length = 6;
    issue = PHOrbInspectInventory(branched,goals);
    Check(issue.kind == PHOrbInventoryKind::ShapeOrbs && issue.required == 11,
        "one marked side orb cannot extend an ordinary five-orb column to exactly six");
    goals = Goals(PHOrbGoalRow);
    goals.items[goals.count++] = {PHOrbGoalL,1,1,0};
    issue = PHOrbInspectInventory(branched,goals);
    const unsigned twelveFire[] = {12,0,0,0,0,0};
    Check(issue.kind == PHOrbInventoryKind::ShapeOrbs && issue.required == 11 &&
        PHOrbInventoryComboUpper(twelveFire,goals,6,5,3) == 2,
        "a full six-orb row and L need separate groups even when both are fire");

    const auto small = ShapeBoard(5,4,{0,5,10,15,11,12});
    goals = Goals(PHOrbGoalPureColumn);
    goals.items[goals.count++] = {PHOrbGoalMatch,1,1,5};
    issue = PHOrbInspectInventory(small,goals);
    Check(issue.kind == PHOrbInventoryKind::ShapeOrbs && issue.required == 9 && issue.available == 6,
        "on 5x4 a pure column cannot also supply a five-link of the same color");
    goals.items[0].kind = PHOrbGoalColumn;
    Check(PHOrbInspectInventory(small,goals).kind == PHOrbInventoryKind::None &&
        PHOrbEvaluate(small,goals,evaluation) && evaluation.goalsMet,
        "an ordinary column with a branch still qualifies as a five-link");

    // A pure fire column, a separate fire seven and six other triples.
    auto board = ShapeBoard(6,5,{});
    const uint8_t cells[] = {0,1,1,1,0,0, 0,2,2,2,0,0, 0,3,4,0,0,0, 0,3,4,1,1,1, 0,3,4,5,5,5};
    std::copy_n(cells,30,board.types);
    goals = Goals(PHOrbGoalPureColumn);
    goals.items[goals.count++] = {PHOrbGoalMatch,1,1,6};
    goals.items[goals.count++] = {PHOrbGoalMatch,1,2,5};
    goals.items[goals.count++] = {PHOrbGoalCombo,0,8,0};
    Check(PHOrbInspectInventory(board,goals).kind == PHOrbInventoryKind::None &&
        PHOrbEvaluate(board,goals,evaluation) && evaluation.goalsMet && evaluation.firstWaveCombos == 8,
        "both groups cover the two shorter links and leave a witnessed eight Combos");
    goals.count = 3;
    goals.items[2] = {PHOrbGoalCombo,0,9,0};
    issue = PHOrbInspectInventory(board,goals);
    Check(issue.kind == PHOrbInventoryKind::GoalCapacity && issue.available == 8,
        "twelve fire orbs cannot produce a third group alongside the pure column and six-link");
    goals.count = 2;
    issue = PHOrbInspectInventory(branched,goals);
    Check(issue.kind == PHOrbInventoryKind::ShapeOrbs && issue.required == 11 && issue.available == 7,
        "a five-orb column and a separate six-link need eleven orbs even without a Combo goal");

    board = ShapeBoard(6,5,{0,1,2,3,4,5,6,12,18,24});
    auto options = PHOrbOptionsForQuality(PHOrbSearchQuality::Fast);
    options.goals = Goals(PHOrbGoalRow);
    options.goals.items[options.goals.count++] = {PHOrbGoalColumn,1,1,0};
    Check(PHOrbInspectInventory(board,options).kind == PHOrbInventoryKind::None &&
        PHOrbEvaluate(board,options.goals,evaluation) && evaluation.goalsMet,
        "one connected row and ordinary column can share their intersection");
    options.goals.items[1].colors = 2;
    Check(PHOrbInspectInventory(board,options).kind == PHOrbInventoryKind::ShapeMatchRule,
        "an ordinary column and row of different colors cannot occupy their intersection");
    options.goals.items[1] = {PHOrbGoalColumn,1,2,0};
    Check(PHOrbInspectInventory(board,options).kind == PHOrbInventoryKind::ShapeMatchRule,
        "a full row joins all intersecting columns into a single removed group");
    options.goals.items[1].count = 1;
    options.goals.bonusFirstWave = true;
    Check(PHOrbInspectInventory(board,options).kind == PHOrbInventoryKind::ShapeMatchRule,
        "a bonus column cannot share the row's intersection");
    options.goals.bonusFirstWave = false;
    options.goals.items[1] = {PHOrbGoalPureColumn,1,1,0};
    for (bool cascade : {false,true}) {
        options.allowCascadeShapes = cascade;
        Check(PHOrbSolve(board,options,cancel,route) == PHOrbSolveStatus::IncompatibleGoals &&
            !route.count && !route.evaluated && !route.searchPasses,
            "gravity cannot restore a missing column or refill a removed row before the other shape");
    }
    options.allowCascadeShapes = false;
    std::swap(options.goals.items[0],options.goals.items[1]);
    options.goals.items[0].colors = 2;
    board.spinnerMask = UINT64_C(1) << 29; board.spinnerColors = 63;
    options.fishCell = 29;
    const PHOrbTimedFishingTiming timing{750,2,6,12,30,6}; PHOrbMultiFishingResult result;
    Check(!PHOrbPlanFishing(board,options).selectedCount &&
        PHOrbSolveMultiFishing(board,options,nullptr,timing,6,cancel,result,2) == PHOrbSolveStatus::IncompatibleGoals &&
        result.inventory.impossibleShape == 0 && !result.plansSearched && !result.evaluated,
        "a different-color row and pure column still conflict before any spinner exchanges");
}

static void InventoryDiagnosticTests() {
    ColumnInventoryTests();
    std::atomic_bool cancel{false}; PHOrbRoute route{};
    auto board = ShapeBoard(6,5,{});
    const uint8_t types[] = {5,2,3,0,3,1,4,0,3,5,3,5,5,5,3,0,3,5,3,4,3,2,3,5,5,4,4,1,4,5};
    std::copy(std::begin(types),std::end(types),board.types);
    board.spinnerMask = UINT64_C(1) << 16; board.spinnerColors = 63;
    auto options = PHOrbOptionsForQuality(PHOrbSearchQuality::Fast);
    options.goals.count = 3; options.goals.comboFirstWave = true;
    options.goals.items[0] = {PHOrbGoalT,8,1,0};
    options.goals.items[1] = {PHOrbGoalFour,32,1,0};
    options.goals.items[2] = {PHOrbGoalCombo,0,13,0};
    auto issue = PHOrbInspectInventory(board,options.goals);
    Check(issue.kind == PHOrbInventoryKind::GoalCapacity && issue.goal == 2 && issue.required == 13 &&
        issue.available == 6 && issue.phase == 0 && issue.variants == 6 &&
        PHOrbSolve(board,options,cancel,route) == PHOrbSolveStatus::InsufficientOrbs && !route.count && !route.evaluated,
        "recorded Uryu failure is a Combo capacity check, not insufficient light or hearts");
    options.goals.count = 2;
    Check(PHOrbInspectInventory(board,options.goals).kind == PHOrbInventoryKind::None,
        "the same recorded board has enough orbs for the original T and heart four (not a route proof)");

    board = ShapeBoard(6,5,{0,1,2}); options.goals = Goals(PHOrbGoalMatch,1,1,3);
    board.unmatchableColors = 1;
    issue = PHOrbInspectInventory(board,options.goals);
    Check(issue.kind == PHOrbInventoryKind::GoalCapacity && issue.available == 0 &&
        PHOrbSolve(board,options,cancel,route) == PHOrbSolveStatus::InsufficientOrbs,
        "three existing red orbs cannot supply a match while red is unmatchable");
    board.unmatchableColors = 0; board.minMatch = 4; options.goals = Goals(PHOrbGoalExact,1,1,3);
    issue = PHOrbInspectInventory(board,options.goals);
    Check(issue.kind == PHOrbInventoryKind::MatchRule && issue.available == 3 && issue.required == 4 &&
        PHOrbSolve(board,options,cancel,route) == PHOrbSolveStatus::InsufficientOrbs,
        "an exact three conflicts with minimum four even when all three orbs exist");

    board = ShapeBoard(6,5,{0,1,2,3,4}); options.goals = Goals(PHOrbGoalT);
    board.spinnerMask = 1; board.spinnerColors = 3;
    issue = PHOrbInspectInventory(board,options.goals);
    Check(issue.kind == PHOrbInventoryKind::ShapeOrbs && issue.phase == 1 && issue.variants == 2 &&
        issue.color == 0 && issue.available == 4 && issue.required == 5,
        "spinner inventory failure identifies a failing phase instead of claiming every phase lacks red");
    board.flags[0] = PHOrbFlagLocked;
    Check(PHOrbInspectInventory(board,options.goals).kind == PHOrbInventoryKind::None,
        "locking the fifth red removes the phase-dependent inventory rejection");
    board.width = 0;
    Check(PHOrbInspectInventory(board,options.goals).kind == PHOrbInventoryKind::Invalid,
        "unreadable input is not reported as a known orb shortage");
    board = ShapeBoard(6,5,{0,1,2,7,13}); board.minErase = 4;
    Check(PHOrbInspectInventory(board,options).kind == PHOrbInventoryKind::ShapeMatchRule &&
        PHOrbSolve(board,options,cancel,route) == PHOrbSolveStatus::IncompatibleGoals && !route.count && !route.evaluated,
        "five available orbs cannot make an exact T under minimum run four; no beam is needed");
    board.spinnerMask = UINT64_C(1) << 29; board.spinnerColors = 63; options.fishCell = 29;
    options.goals.items[options.goals.count++] = {PHOrbGoalCombo,0,8,0};
    Check(PHOrbInspectInventory(board,options).kind == PHOrbInventoryKind::ShapeMatchRule &&
        PHOrbPlanFishing(board,options).selectedCount == 0,"even an exchange or a separate Combo shortage cannot repair an empty T template set");
    board.minErase = 3; board.minMatch = 5; options.goals = Goals(PHOrbGoalFour);
    const PHOrbTimedFishingTiming timing{750,2,6,12,30,6}; PHOrbMultiFishingResult result;
    Check(PHOrbSolveMultiFishing(board,options,nullptr,timing,6,cancel,result,2) == PHOrbSolveStatus::IncompatibleGoals &&
        result.inventory.impossibleShape == 0 && !result.plansSearched && !result.evaluated && !result.route.count,
        "a minimum connected group of five excludes every exact Four before any multi-take beam");
    board = ShapeBoard(6,5,{0,1,2,3,4,5,6,7,8}); board.minMatch = 7; options.fishCell = -1;
    Check(PHOrbInspectInventory(board,Goals(PHOrbGoalRow)).kind == PHOrbInventoryKind::None &&
        PHOrbInspectInventory(board,Goals(PHOrbGoalPureColumn)).kind == PHOrbInventoryKind::ShapeMatchRule,
        "ordinary rows may include marked side branches while a pure column cannot grow to seven");
    auto column = Goals(PHOrbGoalColumn);
    Check(PHOrbInspectInventory(board,column).kind == PHOrbInventoryKind::None,
        "an ordinary column may use a side branch to meet the larger group minimum");
    column.bonusFirstWave = true;
    Check(PHOrbInspectInventory(board,column).kind == PHOrbInventoryKind::ShapeMatchRule,
        "a first-wave awakening column cannot use a side branch to meet the group minimum");
    board.minMatch = 3; board.minErase = 7;
    Check(PHOrbInspectInventory(board,Goals(PHOrbGoalRow)).kind == PHOrbInventoryKind::ShapeMatchRule,
        "a full row is impossible when minimum run length exceeds board width");
    board.minErase = 6;
    Check(PHOrbInspectInventory(board,Goals(PHOrbGoalRow)).kind == PHOrbInventoryKind::None &&
        PHOrbInspectInventory(board,Goals(PHOrbGoalPureColumn)).kind == PHOrbInventoryKind::ShapeMatchRule,
        "on 6x5 minErase 6 still allows a 6-wide row but rejects a 5-tall pure column");
    auto stacked = board;
    std::fill_n(stacked.types,30,uint8_t(0));
    Check(PHOrbInspectInventory(board,Goals(PHOrbGoalColumn)).kind == PHOrbInventoryKind::GoalCapacity &&
        PHOrbInspectInventory(stacked,Goals(PHOrbGoalColumn)).kind == PHOrbInventoryKind::None,
        "when minErase equals width, a column needs every row in the same color");
    board.minErase = 3;
    // Disjoint exact shape inventory bounds for columns alongside other exact shapes.
    {
        auto colAndL = Goals(PHOrbGoalColumn,1,1);
        colAndL.items[colAndL.count++] = {PHOrbGoalL,1,1,0};
        auto nineFire = ShapeBoard(6,5,{0,1,2,3,4,6,7,8,9});
        issue = PHOrbInspectInventory(nineFire,colAndL);
        Check(issue.kind == PHOrbInventoryKind::ShapeOrbs && issue.required == 10 && issue.available == 9,
            "a 6x5 column and L of the same color require ten distinct orbs");
        auto colAndFour = Goals(PHOrbGoalPureColumn,1,1);
        colAndFour.items[colAndFour.count++] = {PHOrbGoalFour,1,1,0};
        auto eightFire = ShapeBoard(6,5,{0,1,2,3,4,6,7,8});
        issue = PHOrbInspectInventory(eightFire,colAndFour);
        Check(issue.kind == PHOrbInventoryKind::ShapeOrbs && issue.required == 9 && issue.available == 8,
            "on 6x5 a column and a four of the same color require nine distinct orbs");
        auto smallFour = ShapeBoard(5,4,{0,5,10,15});
        Check(PHOrbInspectInventory(smallFour,colAndFour).kind == PHOrbInventoryKind::None,
            "on 5x4 one vertical four-orb column satisfies both column and four");
        auto bothCols = Goals(PHOrbGoalColumn,1,1);
        bothCols.items[bothCols.count++] = {PHOrbGoalPureColumn,1,2,0};
        Check(PHOrbRequiredShapeOrbsForHeight(&bothCols,0,5) == 10,
            "column and pure_column share geometry and reserve the larger count");
        // L (5) + T (5) + Exact(6) of one color on 17 fire orbs: at most 3 fire groups.
        auto ltExact = Goals(PHOrbGoalL,1,1);
        ltExact.items[ltExact.count++] = {PHOrbGoalT,1,1,0};
        ltExact.items[ltExact.count++] = {PHOrbGoalExact,1,1,6};
        const unsigned counts[6] = {17,0,0,0,0,0};
        Check(PHOrbInventoryComboUpper(counts,ltExact,6,5,3) == 3,
            "disjoint equal-length shapes plus a different-length exact group reserve all three groups");
        const unsigned colCounts[6] = {11,0,0,0,0,0};
        Check(PHOrbInventoryComboUpper(colCounts,colAndL,6,5,3) == 2,
            "disjoint column and L of one color reserve ten orbs and cap 11 orbs at two Combos");
    }
    board.minMatch = 3; board.spinnerMask = (UINT64_C(1) << 30) - 1; board.spinnerColors = 3;
    for (unsigned cell = 0; cell < 30; ++cell) board.types[cell] = uint8_t(cell % 2);
    Check(PHOrbInspectInventory(board,Goals(PHOrbGoalT)).kind == PHOrbInventoryKind::None,
        "absence of a single spinner-independent T placement is not a native match-rule conflict");

    // Nine fire (a square), two triples each of water and wood, three single
    // triples. The square, exact nine and any eight-link share one group.
    board = ShapeBoard(6,5,{});
    const uint8_t eightCombos[] = {0,0,0,1,1,1, 0,0,0,2,2,2, 0,0,0,1,1,1, 3,3,3,2,2,2, 4,4,4,5,5,5};
    std::copy(std::begin(eightCombos),std::end(eightCombos),board.types);
    auto linked = Goals(PHOrbGoalMatch,63,1,8);
    linked.items[linked.count++] = {PHOrbGoalCombo,0,9,0};
    issue = PHOrbInspectInventory(board,linked);
    Check(issue.kind == PHOrbInventoryKind::GoalCapacity && issue.goal == 1 && issue.available == 8,
        "a 9/6/6/3/3/3 inventory cannot supply nine Combos alongside its mandatory eight-link");
    linked.items[1].count = 8;
    linked.items[linked.count++] = {PHOrbGoalSquare,1,1,0};
    linked.items[linked.count++] = {PHOrbGoalExact,1,1,9};
    PHOrbEvaluation witness{};
    Check(PHOrbInspectInventory(board,linked).kind == PHOrbInventoryKind::None &&
        PHOrbEvaluate(board,linked,witness) && witness.goalsMet && witness.firstWaveCombos == 8,
        "one released square supplies all three nested clauses and leaves seven distinct triples");

    // Exact groups of different lengths cannot be the same first-wave group.
    // Fire occupies a 3x3 at the upper left and a separate 3x2 at lower right;
    // the other five colors each form one triple.
    const uint8_t exactNineAndSix[] = {
        0,0,0,1,1,1, 0,0,0,2,2,2, 0,0,0,3,3,3,
        4,4,4,0,0,0, 5,5,5,0,0,0
    };
    board = ShapeBoard(6,5,{});
    std::copy(std::begin(exactNineAndSix),std::end(exactNineAndSix),board.types);
    auto exactGroups = Goals(PHOrbGoalExact,1,1,9);
    exactGroups.items[exactGroups.count++] = {PHOrbGoalExact,1,1,6};
    exactGroups.items[exactGroups.count++] = {PHOrbGoalCombo,0,7,0};
    Check(PHOrbInspectInventory(board,exactGroups).kind == PHOrbInventoryKind::None &&
        PHOrbEvaluate(board,exactGroups,witness) && witness.goalsMet && witness.combos == 7,
        "separate exact nine and exact six fire groups preserve a real seven-Combo boundary");
    exactGroups.items[2].count = 8;
    issue = PHOrbInspectInventory(board,exactGroups);
    options.goals = exactGroups;
    Check(issue.kind == PHOrbInventoryKind::GoalCapacity && issue.goal == 2 && issue.required == 8 &&
        issue.available == 7 && PHOrbSolve(board,options,cancel,route) == PHOrbSolveStatus::InsufficientOrbs &&
        !route.count && !route.evaluated,
        "two distinct exact fire groups reject an impossible eighth Combo before beam search");
    exactGroups.items[2].count = 7;
    exactGroups.minimumFirstWaveCombos = 8;
    options.goals = exactGroups;
    issue = PHOrbInspectInventory(board,exactGroups);
    Check(issue.kind == PHOrbInventoryKind::FirstWaveComboCapacity && issue.required == 8 && issue.available == 7 &&
        PHOrbSolve(board,options,cancel,route) == PHOrbSolveStatus::InsufficientOrbs && !route.count && !route.evaluated,
        "the first-wave ceiling reserves distinct exact shapes and rejects an impossible Combo floor before beam search");
    options.allowCascadeShapes = true;
    issue = PHOrbInspectInventory(board,options);
    Check(issue.kind == PHOrbInventoryKind::FirstWaveComboCapacity && issue.available == 7,
        "cascade-enabled exact shapes do not reserve first-wave groups but the total-Combo ceiling still applies");
    options.allowCascadeShapes = false;

    auto recovered = ShapeBoard(6,5,{});
    for (unsigned cell = 0; cell < 30; ++cell) recovered.types[cell] = cell < 27 ? 0 : 1;
    recovered.unmatchableColors = 2;
    PHOrbSolveOptions recoveryOptions;
    recoveryOptions.fixedBoard.unmatchableRecoveryColors = 1;
    recoveryOptions.fixedBoard.generalUnmatchableRecovery = true;
    recoveryOptions.goals = Goals(PHOrbGoalCombo,0,10);
    Check(PHOrbInspectInventory(recovered,recoveryOptions).kind == PHOrbInventoryKind::None,
        "post-clear Combo capacity may include an eligible unmatchable color");
    recoveryOptions.goals.comboFirstWave = true;
    issue = PHOrbInspectInventory(recovered,recoveryOptions);
    Check(issue.kind == PHOrbInventoryKind::GoalCapacity && issue.goal == 0 && issue.required == 10 && issue.available == 9,
        "a first-wave-scoped Combo clause also excludes colors available only after recovery");
    recoveryOptions.goals.items[0].count = 9;
    Check(PHOrbInspectInventory(recovered,recoveryOptions).kind == PHOrbInventoryKind::None,
        "a first-wave-scoped Combo clause within current capacity remains eligible");
    recoveryOptions.goals.items[0].count = 10;
    recoveryOptions.goals.comboFirstWave = false;
    recoveryOptions.goals.minimumFirstWaveCombos = 10;
    issue = PHOrbInspectInventory(recovered,recoveryOptions);
    Check(issue.kind == PHOrbInventoryKind::FirstWaveComboCapacity && issue.required == 10 && issue.available == 9,
        "the independent first-wave ceiling excludes a color available only after unmatchable recovery");
    recoveryOptions.goals.minimumFirstWaveCombos = 9;
    Check(PHOrbInspectInventory(recovered,recoveryOptions).kind == PHOrbInventoryKind::None,
        "a first-wave minimum within the current matchable-orb ceiling remains eligible");

    const uint8_t twoLinks[] = {0,0,0,1,1,1, 0,0,0,1,1,1, 0,0,0,1,1,1, 2,2,2,3,3,3, 4,4,4,2,2,2};
    std::copy(std::begin(twoLinks),std::end(twoLinks),board.types);
    linked = Goals(PHOrbGoalMatch,3,2,8);
    linked.items[linked.count++] = {PHOrbGoalCombo,0,7,0};
    issue = PHOrbInspectInventory(board,linked);
    Check(issue.kind == PHOrbInventoryKind::GoalCapacity && issue.available == 6,
        "two eight-links may use different allowed colours and each consumes extra orbs");
    linked.items[1].count = 6;
    Check(PHOrbInspectInventory(board,linked).kind == PHOrbInventoryKind::None &&
        PHOrbEvaluate(board,linked,witness) && witness.goalsMet && witness.firstWaveCombos == 6,
        "the two-colour alternative remains feasible at its witnessed boundary");
    // 10 fire / 10 water: either eight-link uses two more triples than it
    // returns. A single link cannot use both colours' one spare orb.
    for (unsigned i=0;i<30;++i) board.types[i]=uint8_t(i<10 ? 0 : i<20 ? 1 : i<24 ? 2 : i<27 ? 3 : 4);
    linked.items[0].count=1; linked.items[1].count=8;
    issue=PHOrbInspectInventory(board,linked);
    Check(issue.kind==PHOrbInventoryKind::GoalCapacity && issue.available==7,
        "an alternative link gets only the remainder belonging to its chosen colour");
    board.types[20]=1; // 10/11/3/3/3: water leaves a triple after its eight-link.
    Check(PHOrbInspectInventory(board,linked).kind==PHOrbInventoryKind::None,
        "a better-supplied allowed colour can keep the eighth Combo");
}

static void FishingInventoryTests() {
    std::atomic_bool cancel{false}; PHOrbRoute route{};
    auto board = ShapeBoard(6,5,{});
    // Anonymous final_board: 29 fixed orbs are [3,2,1,10,2,11]. The spinner
    // remains variable at release; the requested first-wave nine is unchanged.
    const uint8_t types[] = {1,3,3,5,5,3, 3,3,5,0,3,5, 4,5,0,3,3,3,
                             5,3,0,5,3,5, 4,1,5,2,5,5};
    std::copy(std::begin(types), std::end(types), board.types);
    board.spinnerMask = UINT64_C(1) << 6; board.spinnerColors = 63;
    auto options = PHOrbOptionsForQuality(PHOrbSearchQuality::Thorough);
    options.diagonal = true; options.goals.count = 3; options.goals.comboFirstWave = true;
    options.goals.items[0] = {PHOrbGoalT,8,1,0};
    options.goals.items[1] = {PHOrbGoalFour,32,1,0};
    options.goals.items[2] = {PHOrbGoalCombo,0,9,0};
    const auto ordinary = PHOrbInspectInventory(board, options);
    Check(ordinary.kind == PHOrbInventoryKind::GoalCapacity && ordinary.goal == 2 &&
        ordinary.required == 9 && ordinary.available == 7,
        "final board ordinary rejection is its nine-Combo requirement, not a missing T or heart four");
    options.fishCell = 6;
    // Reserve five light and four hearts for two Combos, then count the
    // remaining triples for each fixed donor across all six release phases.
    const unsigned expectedUpper[] = {6,7,6,7,7,6};
    for (unsigned color = 0; color < PHOrbBasicTypes; ++color) {
        options.fishColor = color;
        const auto issue = PHOrbInspectInventory(board, options);
        Check(issue.kind == PHOrbInventoryKind::GoalCapacity && issue.goal == 2 && issue.required == 9 &&
            issue.available == expectedUpper[color] && issue.variants == 6 &&
            PHOrbSolve(board, options, cancel, route) == PHOrbSolveStatus::InsufficientOrbs &&
            !route.count && !route.evaluated && !route.searchPasses,
            "every one-take color on final board stays below nine without entering beam search");
    }
    auto plan = PHOrbPlanFishing(board, options);
    Check(plan.valid && plan.count == 6 && !plan.selectedCount && options.goals.items[2].count == 9,
        "preflight records all six colors and never weakens final board's nine-Combo requirement");
    unsigned colors = 0;
    for (unsigned i = 0; i < plan.count; ++i) {
        const auto &candidate = plan.candidates[i]; colors |= 1u << candidate.color;
        Check(candidate.comboUpper == expectedUpper[candidate.color] &&
            candidate.inventory.kind == PHOrbInventoryKind::GoalCapacity,
            "color diagnostics retain each all-phase capacity instead of reporting a search attempt");
    }
    Check(colors == 63, "preflight includes off-shape water and dark, as well as light and heart");

    options.goals.items[2].count = 8;
    Check(!PHOrbPlanFishing(board,options).selectedCount,"no one-take option yields eight with both shapes under every release colour");
    for (bool shapes : {false, true}) {
        auto trial = options;
        if (shapes) trial.goals.items[2].count = 7;
        else { trial.goals = Goals(PHOrbGoalCombo,0,8); trial.goals.comboFirstWave = true; }
        plan = PHOrbPlanFishing(board, trial);
        Check(plan.valid && plan.count == 6 && plan.selectedCount == 2 &&
            plan.candidates[0].color == 1 && plan.candidates[1].color == 4 &&
            plan.candidates[0].inventory.kind == PHOrbInventoryKind::None &&
            plan.candidates[1].inventory.kind == PHOrbInventoryKind::None,
            "pure Combo and mixed shape/Combo goals rank water/dark completions before the two-color cap");
    }
    board.spinnerColors = 40; // light/heart only: do not invent water/dark access.
    auto pure = options; pure.goals = Goals(PHOrbGoalCombo,0,8);
    plan = PHOrbPlanFishing(board,pure);
    Check(plan.valid && plan.count == 2 && plan.selectedCount == 1 && plan.candidates[0].color == 5,
        "the restricted spinner can still supply eight ordinary Combos by taking heart");
    options.goals.items[2].count = 7;
    plan = PHOrbPlanFishing(board, options);
    Check(plan.valid && plan.count == 2 && plan.selectedCount == 1 && plan.candidates[0].color == 3,
        "reserving the light T and heart four makes light the only eligible take at seven");
    options.fishColor = 1;
    Check(PHOrbInspectInventory(board, options).kind == PHOrbInventoryKind::Invalid,
        "fishing diagnostics validate the requested color just like search");
    options.fishCell = 42;
    Check(!PHOrbPlanFishing(board, options).valid &&
        PHOrbInspectInventory(board, options).kind == PHOrbInventoryKind::Invalid,
        "invalid fish cells are rejected before bit shifts or array access");
    options.fishCell = 6; options.fishColor = 3; board.flags[6] = PHOrbFlagLocked;
    Check(!PHOrbPlanFishing(board, options).valid, "a locked spinner is not a fishing candidate");
    board.flags[6] = 0; board.spinnerMask |= UINT64_C(1) << 7;
    Check(!PHOrbPlanFishing(board, options).valid, "preflight retains the single unlocked spinner restriction");
    board.flags[7] = PHOrbFlagLocked;
    Check(PHOrbPlanFishing(board, options).valid, "other locked spinners stay fixed and do not forbid the single unlocked target");

    // Fixed counts [3,3,3,3,3,14]. The former '+1' bound counted 31 orbs
    // and admitted ten Combo. For each phase a different sacrifice could
    // preserve ten, but one fixed sacrifice cannot do so for all phases.
    board = ShapeBoard(6,5,{}); board.spinnerMask = UINT64_C(1) << 29; board.spinnerColors = 63;
    for (unsigned i = 0; i < 30; ++i) board.types[i] = uint8_t(i < 15 ? i / 3 : 5);
    options = PHOrbOptionsForQuality(PHOrbSearchQuality::Fast);
    options.goals = Goals(PHOrbGoalCombo,0,10); options.goals.comboFirstWave = true;
    options.fishCell = 29; options.fishColor = 5;
    auto issue = PHOrbInspectInventory(board, options);
    Check(issue.kind == PHOrbInventoryKind::GoalCapacity && issue.required == 10 && issue.available == 9 &&
        PHOrbSolve(board, options, cancel, route) == PHOrbSolveStatus::InsufficientOrbs && !route.evaluated,
        "one exchange neither creates a thirty-first orb nor changes its sacrificed color between phases");

    // Taking fire would remove an essential water; no-take already has a
    // water match. Fishing options must still admit the ordinary route.
    for (unsigned i = 0; i < 30; ++i) board.types[i] = i < 3 ? 1 : PHOrbJammer;
    board.types[29] = 0; board.spinnerColors = 3;
    options.goals = Goals(PHOrbGoalMatch,2,1,3); options.fishColor = 0;
    Check(PHOrbInspectInventory(board, options).kind == PHOrbInventoryKind::None,
        "optional fishing does not reject an ordinary feasible inventory when every take loses a required orb");
    board.types[0] = board.types[1] = 0; board.types[2] = board.types[3] = board.types[4] = 1;
    options.goals = Goals(PHOrbGoalMatch,1,1,3);
    options.goals.items[options.goals.count++] = {PHOrbGoalMatch,2,1,3};
    Check(PHOrbInspectInventory(board, options).kind == PHOrbInventoryKind::FishingExchange &&
        PHOrbSolve(board, options, cancel, route) == PHOrbSolveStatus::InsufficientOrbs && !route.count,
        "a sacrifice that repairs red but breaks water cannot satisfy the two goals with a single exchange");
}
