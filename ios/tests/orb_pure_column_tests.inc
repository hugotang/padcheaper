// Source-only regressions until the next explicitly requested build/test run.
static void PureColumnTests() {
    {
        auto board = ShapeBoard(6,5,{});
        const uint8_t cells[] = {4,5,5,2,5,4,4,2,4,2,5,4,4,2,5,2,4,4,4,2,2,4,4,4,4,5,2,4,2,2};
        std::copy(std::begin(cells),std::end(cells),board.types);
        for (unsigned i : {18u,28u,29u}) board.enhancement[i] = 1031127695u;
        PHOrbGoalSet goals{}; goals.count = 5;
        goals.items[0] = {PHOrbGoalPureColumn,4,1,0}; goals.items[1] = {PHOrbGoalPureColumn,16,2,0};
        goals.items[2] = {PHOrbGoalFour,32,1,0}; goals.items[3] = {PHOrbGoalMatch,4,1,5};
        goals.items[4] = {PHOrbGoalCombo,0,7,0};
        PHOrbRoute witness{}; const uint8_t path[] = {29,22,15,16,9,8,1,7,13,19,20,25};
        witness.count = sizeof(path); witness.diagonal = true; std::copy(std::begin(path),std::end(path),witness.cells);
        PHOrbBoard replay{}; PHOrbEvaluation evaluated{};
        Check(PHOrbReplay(&board,&witness,witness.count-1,&replay) && PHOrbEvaluate(replay,goals,evaluated) &&
            !evaluated.goalsMet && evaluated.combos == 6 && evaluated.goalHits[0] == 1 && evaluated.goalHits[1] == 2 && evaluated.goalHits[2] == 1,
            "recorded Maomao route meets every original shape but cannot satisfy the old actual-seven goal");
        goals.items[4].count = 5; goals.comboFirstWave = goals.bonusFirstWave = true;
        Check(PHOrbEvaluate(replay,goals,evaluated) && evaluated.goalsMet && evaluated.firstWaveCombos == 6,
            "the exact device route satisfies the full shapes plus five actual Combos after ten independently proven bonus Combos");
    }
    for (auto dimensions : {std::pair<unsigned,unsigned>{5,4},{6,5},{7,6}}) {
        const unsigned w = dimensions.first, h = dimensions.second;
        std::vector<unsigned> column;
        for (unsigned y = 0; y < h; ++y) column.push_back(y*w+2);
        auto board = ShapeBoard(w,h,column);
        auto goals = Goals(PHOrbGoalPureColumn,1,1);
        PHOrbEvaluation result{};
        Check(PHOrbEvaluate(board,goals,result) && result.goalsMet,
            "pure column follows the actual height on all supported geometries");
        board.types[w+1] = 0;
        Check(PHOrbEvaluate(board,goals,result) && result.goalsMet,
            "an unmarked same-color neighbor does not invalidate a removed pure column");
        board.types[w] = 0;
        Check(PHOrbEvaluate(board,goals,result) && !result.goalsMet,
            "a removed horizontal branch cannot satisfy a pure column even without an enemy Combo policy");
        auto ordinary = Goals(PHOrbGoalColumn);
        Check(PHOrbEvaluate(board,ordinary,result) && result.goalsMet,
            "legacy column goals retain their documented branch semantics");
        auto bonusColumn = ordinary;
        bonusColumn.bonusFirstWave = true;
        board.fixedStart = uint8_t(w + 1);
        PHOrbRoute detachRoute{}; PHOrbBoard detachReplay{}; std::atomic_bool detachCancel{false};
        Check(PHOrbSolve(board,{1,32,1000,bonusColumn},detachCancel,detachRoute) == PHOrbSolveStatus::Solved &&
            PHOrbReplay(&board,&detachRoute,detachRoute.count-1,&detachReplay) &&
            PHOrbEvaluate(detachReplay,goals,result) && result.goalsMet,
            "a one-swap column bonus route detaches the branch and independently replays as a pure column");
        board = ShapeBoard(w,h,column); board.types[2] = 1; board.types[3] = 0;
        board.fixedStart = 4;
        PHOrbRoute route{}; PHOrbBoard replay{}; std::atomic_bool cancel{false};
        Check(PHOrbSolve(board,{1,32,1000,goals},cancel,route) == PHOrbSolveStatus::Solved &&
            PHOrbReplay(&board,&route,route.count-1,&replay) && PHOrbEvaluate(replay,goals,result) && result.goalsMet,
            "one legal swap repairs a pure column and the resulting route independently replays");
    }
    std::vector<unsigned> pair;
    for (unsigned y = 0; y < 5; ++y) { pair.push_back(y*6); pair.push_back(y*6+3); }
    auto board = ShapeBoard(6,5,pair); auto goals = Goals(PHOrbGoalPureColumn,1,2); PHOrbEvaluation result{};
    Check(PHOrbEvaluate(board,goals,result) && result.goalsMet && result.goalHits[0] == 2,
        "two separate pure columns count twice");
    for (unsigned y = 0; y < 5; ++y) { board.types[y*6+3] = 2; board.types[y*6+1] = 0; }
    Check(PHOrbEvaluate(board,goals,result) && !result.goalsMet,
        "two touching full columns are a merged group, not two column awakenings");
    PHOrbComboBonusState bonus{}; bonus.valid = true; bonus.count = 1; bonus.columnColors = 1;
    bonus.effects[0] = PHOrbComboEffect{1,3,PHOrbComboColumns,0,1,{}};
    unsigned sources[3]{};
    Check(PHOrbGuaranteedComboBonuses(&bonus,&goals,6,5,sources) == 3,
        "pure columns can prove the existing live column-awakening Combo condition");

    board = ShapeBoard(6,5,{});
    for (unsigned y = 0; y < 5; ++y) board.types[y*6] = 5;
    board.types[7] = 5;
    unsigned low = 0, high = 0;
    PHOrbColorCountRangeExcludingColumns(&board,5,1,&low,&high);
    Check(low == 1 && high == 1,"excluded left-column hearts cannot satisfy the retained-heart condition");
    board.spinnerMask = UINT64_C(1)<<7; board.spinnerColors = 33;
    PHOrbColorCountRangeExcludingColumns(&board,5,1,&low,&high);
    Check(low == 0 && high == 1,"a changing spinner outside the overwritten column is not a guaranteed retained heart");
    board.flags[7] = PHOrbFlagLocked;
    PHOrbColorCountRangeExcludingColumns(&board,5,1,&low,&high);
    Check(low == 1 && high == 1,"a locked heart keeps its native fixed-color counting semantics");
}
