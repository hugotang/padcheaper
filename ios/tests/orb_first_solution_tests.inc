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
    cancel=true;
    Check(PHOrbSolve(board,options,cancel,route)==PHOrbSolveStatus::Cancelled && !route.count,
        "cancelled first-solution search publishes no gesture");
    std::printf("First-solution cases exercised: exact L replay, additional Combo, native unmatchable, poison and cancellation\n");
}
