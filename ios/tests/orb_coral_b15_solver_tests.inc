static void CoralB15PanelFourTests() {
    auto board = Board(7,6,1);
    const uint8_t types[] = {7,2,4,2,2,7,4, 3,5,1,0,0,0,2, 1,3,2,7,0,5,1,
        7,1,1,7,4,2,5, 1,0,2,4,1,5,5, 7,7,5,3,3,2,3};
    std::copy(std::begin(types),std::end(types),board.types);
    for (unsigned cell : {1u,2u,3u,4u,8u,10u,11u,16u,18u,22u,23u,26u,27u,28u,29u,31u,37u,38u,39u,41u})
        board.enhancement[cell] = UINT32_C(1031127695);
    for (unsigned cell : {13u,20u,27u,39u,41u}) { board.flags[cell] = PHOrbFlagThorn; board.thornDamage[cell] = 4; }
    board.spinnerMask = UINT64_C(1)<<12; board.spinnerColors = 63; board.minErase = 3;
    auto options = PHOrbOptionsForQuality(PHOrbSearchQuality::Thorough);
    options.diagonal = options.thornComboPriority = options.allowPoisonWithHeartFour = true;
    options.allowThornsWithHeartMatch = options.allowThornFishing = true; options.thorns = {398118,398118,0,true};
    for (unsigned mask : {1u,32u,2u,8u,4u,16u})
        options.goals.items[options.goals.count++] = {PHOrbGoalFour,uint8_t(mask),1,0};
    const uint8_t firstPath[] = {15,9,16,10,2,9,8,14,21,29,23,24,32,26,34,40};
    const uint8_t retryPath[] = {20,19,11,17,10,2,9,16,15,22,29,23,24,16,23,22,14,8,2,9,16,23,24,32,40,41,33,32,24,31,23,30,37,31,23,22,28,36,30,31,32,26};
    PHOrbRoute prior{}; prior.diagonal = true; prior.count = sizeof(firstPath); prior.goalCount = options.goals.count;
    std::copy(std::begin(firstPath),std::end(firstPath),prior.cells);
    PHOrbEvaluation value{}; uint32_t damage = 0; uint8_t contacts = 0;
    Check(PHOrbEvaluateRoute(board,prior,options,value,damage,contacts) && value.hazardsSafe && !value.goalsMet &&
        value.matchedGoals == 3 && !value.goalHits[0] && !value.goalHits[1] && !value.goalHits[5],
        "recorded B15 panel primary misses fire, heart and dark under the original hazard rules");
    prior.hazardsSafe = value.hazardsSafe; std::copy_n(value.goalHits,options.goals.count,prior.goalHits);
    const unsigned focus = PHOrbScarceFourRetryFocus(board,options.goals,prior);
    Check(focus == 5,"the extended ordinary search focuses the dispersed four dark tokens, not the spinner's current fire");
    auto other = prior; other.goalHits[5] = 1;
    Check(PHOrbScarceFourRetryFocus(board,options.goals,other) == 0,"a completed dark four is not targeted again");
    other.goalHits[0] = 1;
    Check(PHOrbScarceFourRetryFocus(board,options.goals,other) == PHOrbMaxGoals,"well supplied hearts alone do not change retry ordering");
    auto repeated = options.goals; repeated.items[5] = repeated.items[0];
    auto locked = board; locked.flags[12] |= PHOrbFlagLocked;
    Check(PHOrbScarceFourRetryFocus(board,repeated,prior) == PHOrbMaxGoals &&
        PHOrbScarceFourRetryFocus(locked,options.goals,prior) == PHOrbMaxGoals,"duplicate colours and stationary spinners retain the default search");
    PHOrbRoute historical{}; historical.diagonal = true; historical.count = sizeof(retryPath);
    std::copy(std::begin(retryPath),std::end(retryPath),historical.cells);
    options.retryFocusGoal = focus; options.milliseconds = PHOrbSoloRetryMilliseconds;
    Check(PHOrbEvaluateRoute(board,historical,options,value,damage,contacts) && value.hazardsSafe && !value.goalsMet &&
        value.matchedGoals == 5 && !value.goalHits[5] && value.firstWaveFourColors == 47 && value.poisonErased == 3 && contacts == 1 && damage == 15925,
        "focused retry cannot certify the historical five-of-six candidate or ignore its displaced thorn");
    PHOrbRoute result{}; std::atomic_bool cancel{false};
    const auto status = PHOrbSolve(board,options,cancel,result);
    Check(result.sixFourGuidePasses && result.sixFourGuideCandidates,
        "the original poison/thorn manual panel board enters the bounded six-four guide");
    Check(PHOrbHasSearchCandidate(status,result) && result.count <= options.steps+1 &&
        PHOrbEvaluateRoute(board,result,options,value,damage,contacts) && result.goalsMet == value.goalsMet &&
        result.goalCount == options.goals.count && result.matchedGoals == value.matchedGoals &&
        std::equal(value.goalHits,value.goalHits+options.goals.count,result.goalHits) &&
        result.hazardsSafe == value.hazardsSafe && result.thornDamage == damage && result.thornContacts == contacts &&
        (status == PHOrbSolveStatus::Solved) == (value.goalsMet && value.hazardsSafe),
        "B15 retry returns only replayable progress and requires the unchanged six-goal and hazard gates for a solution");
    PHOrbBoard replay{};
    if (status == PHOrbSolveStatus::Solved) {
        const bool replayed = PHOrbReplay(&board,&result,result.count-1,&replay);
        Check(replayed,"a solved B15 retry must replay before its independent phase checks");
        for (unsigned phase = 0; replayed && phase < 6; ++phase) {
            replay.types[12] = uint8_t(phase);
            for (unsigned color = 0; color < 6; ++color) Check(FourOracle(replay,color)>0,"a solved B15 retry has every four in every spinner phase");
        }
    }
    std::printf("Coral B15 panel retry: focus=%u status=%u goals=%u/6 steps=%u elapsed=%u ms\n",
        focus,unsigned(status),result.matchedGoals,result.count ? unsigned(result.count-1) : 0u,result.elapsedMS);
}
