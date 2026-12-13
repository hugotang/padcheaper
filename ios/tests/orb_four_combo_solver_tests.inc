// Recorded source: fixtures/four-player-combo-20261204.json. A search miss is
// not an input failure, and an inventory ceiling alone is not a route proof.
static void FourComboSolverTests() {
    PHOrbBoard board{}; board.width=6; board.height=5; board.minErase=3;
    const uint8_t cells[]={0,3,5,1,3,3, 2,5,1,5,3,0, 2,5,3,2,1,1,
        0,4,5,5,0,5, 5,5,2,4,2,3};
    std::copy_n(cells,30,board.types);
    auto options=PHOrbOptionsForQuality(PHOrbSearchQuality::Thorough);
    options.goals=Goals(PHOrbGoalCombo,0,8);
    std::atomic_bool cancel{false}; PHOrbRoute route{};
    const auto started=std::chrono::steady_clock::now();
    const auto status=PHOrbSolve(board,options,cancel,route);
    const auto elapsed=std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now()-started).count();
    Check(status==PHOrbSolveStatus::Solved || status==PHOrbSolveStatus::GoalsUnmet,
        "recorded 4P Combo search produces a bounded solved route or an explicit goal miss");
    Check(route.backtracks<=options.backtrackLimit && route.count<=options.steps+1,
        "4P Combo backtracking retains the existing step and pass limits");
    Check(status==PHOrbSolveStatus::Solved || route.deadlineReached || route.backtracks>0,
        "an unsuccessful full-depth Combo search uses discarded frontiers while time remains");
    PHOrbBoard replay{};
    Check(route.count>1 && PHOrbReplay(&board,&route,route.count-1,&replay),
        "the recorded-board candidate replays through legal adjacent swaps");
    const auto independent=Oracle(replay);
    Check(independent.first==route.combos && (status!=PHOrbSolveStatus::Solved || independent.first>=8),
        "only independently replayed eight Combo can be labelled a solved route");
    Check(status==PHOrbSolveStatus::Solved || (route.comboDiversityPasses == 1 &&
        route.comboDiversityCandidates > 0 && route.comboDiversityRounds > 0),
        "the recorded Combo miss evaluates and selects candidates in its separate diversity search");
    Check(route.deadlineReached || independent.first>=7,
        "the completed bounded revisit improves the recorded six-Combo miss to at least seven");
    std::printf("Recorded 4P 8C: status=%s combos=%u oracle=%u steps=%u backtracks=%u elapsed=%lld ms deadline=%u path=",
        status==PHOrbSolveStatus::Solved ? "solved" : "goals-unmet",
        (unsigned)route.combos,(unsigned)independent.first,(unsigned)(route.count-1),
        (unsigned)route.backtracks,(long long)elapsed,(unsigned)route.deadlineReached);
    for (unsigned index=0;index<route.count;++index)
        std::printf("%s%u",index ? "," : "",(unsigned)route.cells[index]);
    std::printf("\n");
    cancel=true;
    Check(PHOrbSolve(board,options,cancel,route)==PHOrbSolveStatus::Cancelled,
        "cancellation is honored before a competitive Combo search starts");
}
