// Stage 5-4-2 B4, 0.5.72 attachment 7bc390d2. Preserve the actual board and
// Balanced limits; a regression is not accepted by silently raising its budget.
static void StageSpinnerSolverTests() {
    const uint8_t types[]={3,3,3,4,3,2, 3,1,4,2,4,4, 3,4,2,2,0,4,
                           3,3,5,1,5,1, 3,3,2,1,1,3};
    const uint8_t previous[]={29,23,17,11,10,9,8,14,15,9,8,14,15};
    auto board=ShapeBoard(6,5,{});
    std::copy(std::begin(types),std::end(types),board.types);
    board.spinnerMask=UINT64_C(1310720); board.spinnerColors=63;
    const auto original=board;
    auto options=PHOrbOptionsForQuality(PHOrbSearchQuality::Balanced);
    options.goals=Goals(PHOrbGoalL,8,1);
    Check(options.steps==32 && options.beam==256 && options.milliseconds==350,
        "recorded Stage spinner regression keeps original Balanced search limits");
    PHOrbRoute route{}; route.count=sizeof(previous);
    std::copy(std::begin(previous),std::end(previous),route.cells);
    PHOrbEvaluation evaluation{}; uint32_t damage=0; uint8_t contacts=0;
    Check(PHOrbEvaluateRoute(board,route,options,evaluation,damage,contacts) && !evaluation.goalsMet,
        "recorded failed preview still fails the full light L requirement");
    std::atomic_bool cancel{false};
    auto status=PHOrbSolve(board,options,cancel,route);
    std::printf("Stage double-spinner L: status=%u goals=%u/%u steps=%u elapsed=%u deadline=%u passes=%u\n",
        unsigned(status),route.matchedGoals,route.goalCount,route.count ? route.count-1 : 0,
        route.elapsedMS,route.deadlineReached,route.searchPasses);
    Check(status==PHOrbSolveStatus::Solved && route.goalsMet && route.hazardsSafe && route.count<=33 &&
        !std::memcmp(&board,&original,sizeof(board)),
        "single-shape stable recovery solves the recorded L without fishing or changing the board");
    PHOrbBoard replay{};
    if (route.count && PHOrbReplay(&board,&route,route.count-1,&replay)) {
        unsigned minimumL=42, minimumCombo=42;
        for (unsigned phase=0;phase<6;++phase) {
            auto variant=replay;
            for (unsigned cell : {18u,20u}) variant.types[cell]=uint8_t((types[cell]+phase)%6);
            minimumL=std::min(minimumL,AlternateShapeOracle(variant,options.goals.items[0]));
            minimumCombo=std::min(minimumCombo,Oracle(variant).first);
        }
        Check(minimumL>=1 && minimumL==route.goalHits[0] && minimumCombo==route.combos &&
            PHOrbEvaluateRoute(board,route,options,evaluation,damage,contacts) && evaluation.goalsMet &&
            evaluation.hazardsSafe && !damage && !contacts,
            "independent native removed-group and cascade replay agree in all six shared spinner phases");
    } else Check(false,"recorded Stage spinner route must be replayable");
    for (unsigned scenario=0;scenario<3;++scenario) {
        auto constrained=board; auto trial=options;
        if (scenario==0) constrained.unmatchableColors=8;
        if (scenario==1) constrained.minErase=4;
        if (scenario==2) { trial.goals.count=2; trial.goals.comboFirstWave=true; trial.goals.items[1]={PHOrbGoalCombo,0,6,0}; }
        status=PHOrbSolve(constrained,trial,cancel,route);
        if (scenario<2) Check(status!=PHOrbSolveStatus::Solved && !route.goalsMet,
            "stable L hints cannot bypass native unmatchable color or minimum erase rules");
        if (route.count) Check(PHOrbEvaluateRoute(constrained,route,trial,evaluation,damage,contacts) &&
            evaluation.goalsMet==route.goalsMet && evaluation.hazardsSafe==route.hazardsSafe &&
            (scenario!=2 || !route.goalsMet || evaluation.goalHits[1]>=6),
            "extra Combo and native constraints remain part of the unchanged final release evaluation");
    }
    cancel=true;
    Check(PHOrbSolve(board,options,cancel,route)==PHOrbSolveStatus::Cancelled && !route.count,
        "cancelled Stage spinner search cannot publish a route");
}
