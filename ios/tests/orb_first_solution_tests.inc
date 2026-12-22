static void FirstSolutionTests() {
    auto board=Board(6,5,1);
    const uint8_t palette[]={0,1,2,4};
    for (unsigned i=0;i<30;++i) board.types[i]=palette[(i%6+2*(i/6))%4];
    for (unsigned i : {0u,6u,12u,13u,14u}) board.types[i]=3;
    board.fixedStart=30; // Native start fields are one-based: begin at cell29.
    auto options=PHOrbOptionsForQuality(PHOrbSearchQuality::Balanced);
    options.goals=Goals(PHOrbGoalL,8); options.stopAtFirstSolution=true;
    options.milliseconds=1000;
    std::atomic_bool cancel{false}; PHOrbRoute route{}; PHOrbBoard replay{}; PHOrbEvaluation value{};
    Check(PHOrbSolve(board,options,cancel,route)==PHOrbSolveStatus::Solved && route.count==2 &&
        route.exploredDepth==1 && route.searchPasses==1 && route.goalsMet && route.hazardsSafe,
        "explicit early completion returns one harmless swap instead of extending a complete light L for optional Combo");
    uint32_t damage=0; uint8_t contacts=0;
    Check(PHOrbReplay(&board,&route,route.count-1,&replay) &&
        PHOrbEvaluateRoute(board,route,options,value,damage,contacts) && value.goalsMet &&
        value.goalHits[0]==1 && Oracle(replay).first==value.combos,
        "first solution is independently replayable with an exact light L and normal cascade accounting");
    // Free all starts. Both 0->6 and 10->4 preserve the L. A fast helper
    // finding the latter must not interrupt the earlier partition.
    auto freeStart = board;
    freeStart.fixedStart = 0;
    for (unsigned limit : {1u, 2u, 4u, 6u}) {
        auto parallel = options;
        parallel.threads = limit;
        const auto status = PHOrbSolve(freeStart, parallel, cancel, route);
        const auto &d = route.beamExpansion;
        Check(status == PHOrbSolveStatus::Solved && route.count == 2 && route.cells[0] == 0 && route.cells[1] == 6 &&
              route.evaluated == 1 && route.evaluationCalls == 1 && !route.evaluationCacheHits &&
              d.workerLimit == limit && d.peakWorkers == std::min(3u, limit) && !d.poolBusy &&
              d.parallelLayers == unsigned(limit > 1) && d.extraEvaluationCalls >= unsigned(d.peakWorkers - 1) &&
              PHOrbEvaluateRoute(freeStart, route, parallel, value, damage, contacts) && value.goalsMet && value.hazardsSafe,
              "multi-start early completion returns the serial first move and counts otherwise discarded worker scores");
    }
    for (unsigned preference=0;preference<3;++preference) {
        auto preferred=options; preferred.steps=2; preferred.beam=8;
        preferred.activity.preferFirstWaveCombos=preference==0;
        preferred.activity.preferHeartFour=preference==1; preferred.activity.preferLongMatchAttack=preference==2;
        Check(PHOrbSolve(board,preferred,cancel,route)==PHOrbSolveStatus::Solved && route.exploredDepth==2 &&
            PHOrbEvaluateRoute(board,route,preferred,value,damage,contacts) && value.goalsMet && value.hazardsSafe,
            "optional heart-four, Combo or long-match preference keeps searching past the first legal route within its budget");
    }
    // One legal swap is the only executable gesture. Additional Combo is a
    // real conjunctive goal, never discarded by the early-completion option.
    board.tapeMask=((UINT64_C(1)<<30)-1)&~((UINT64_C(1)<<28)|(UINT64_C(1)<<29));
    for (unsigned i=0;i<30;++i) board.flags[i]=board.tapeMask&(UINT64_C(1)<<i) ? PHOrbFlagTape : 0;
    options.goals.comboFirstWave=true;
    options.goals.items[options.goals.count++]={PHOrbGoalCombo,0,2,0};
    Check(PHOrbSolve(board,options,cancel,route)==PHOrbSolveStatus::GoalsUnmet && !route.goalsMet,
        "first solution cannot release a one-Combo L against an additional two-Combo requirement");
    options.goals=Goals(PHOrbGoalL,8); board.unmatchableColors=1;
    Check(PHOrbSolve(board,options,cancel,route)==PHOrbSolveStatus::Solved && route.goalsMet,
        "fire-only unmatchable preserves the light L without treating fire as matchable");
    board.unmatchableColors=8;
    Check(PHOrbSolve(board,options,cancel,route)!=PHOrbSolveStatus::Solved && !route.goalsMet,
        "early completion cannot bypass native light unmatchable");
    board.unmatchableColors=0;
    for (unsigned i : {3u,4u,5u}) board.types[i]=PHOrbPoison;
    Check(PHOrbSolve(board,options,cancel,route)!=PHOrbSolveStatus::Solved && !route.hazardsSafe,
        "an exact L still fails an unavoidable unsafe poison release");
    auto cascade=Board(6,5,1);
    const uint8_t layout[]={0,2,4,0,2,4, 1,4,0,2,4,0, 3,2,4,0,2,4, 3,1,1,2,4,0, 3,3,3,4,2,4};
    std::copy(std::begin(layout),std::end(layout),cascade.types);
    Check(PHOrbEvaluateWithOptions(cascade,options,value) && value.goalsMet && value.firstWaveColors==8 &&
        (value.resolvedAttackColors&2),"light L drops three existing water orbs together only in the second wave");
    options.fixedBoard.forbiddenMatchColors=2;
    Check(PHOrbEvaluateWithOptions(cascade,options,value) && value.goalHits[0]==1 && !value.goalsMet && !value.fixedBoardSatisfied,
        "a water cascade invalidates the complete light L even with no water in the first removal");
    cascade.types[6]=4;
    Check(PHOrbEvaluateWithOptions(cascade,options,value) && value.goalsMet && !(value.resolvedAttackColors&2),
        "unmatched water is allowed and is not treated as unmatchable by the simulation");
    cascade.types[3]=cascade.types[4]=cascade.types[5]=1;
    Check(PHOrbEvaluateWithOptions(cascade,options,value) && (value.firstWaveColors&2) && !value.goalsMet,
        "a simultaneous light L and first-wave water match cannot authorize release");
    options.fixedBoard.forbiddenMatchColors=0;
    cancel=true;
    Check(PHOrbSolve(board,options,cancel,route)==PHOrbSolveStatus::Cancelled && !route.count,
        "cancelled first-solution search publishes no gesture");
    std::printf("First-solution cases exercised: exact L replay, additional Combo, native unmatchable, poison and cancellation\n");
}
