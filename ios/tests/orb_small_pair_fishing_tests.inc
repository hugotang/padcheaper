// 0.5.63 generation 10: dungeon 7823/subfloor 2/B4. Source-only fixtures;
// independent static witness is not a drag route or a successful device run.
static PHOrbBoard SmallPairReportedBoard() {
    auto board = ShapeBoard(5,4,{});
    const uint8_t cells[] = {3,3,3,5,5,3,1,3,3,5,5,3,3,3,3,3,5,5,3,3};
    std::copy(std::begin(cells),std::end(cells),board.types);
    board.spinnerMask = UINT64_C(1) << 6; board.spinnerColors = 63;
    for (unsigned i : {15u,18u}) { board.flags[i] = PHOrbFlagThorn; board.thornDamage[i] = 4; }
    for (unsigned i : {3u,10u,11u,13u,17u}) board.enhancement[i] = 1031127695u;
    return board;
}
static PHOrbSolveOptions SmallPairOptions() {
    auto options = RecordedSeparatorOptions(); options.fishCell = 6;
    options.thorns = {443056,664584,0,true}; return options;
}
static void SmallPairFishingTests() {
    const auto board = SmallPairReportedBoard(); const auto options = SmallPairOptions();
    Check(PHOrbBoardValid(&board),"small reported board retains the two thorn tokens and original enhancement metadata");
    // Eleven light, six hearts, two fire, and an independent spinner. This
    // pays exactly two light donors for neutral separators, keeping all hearts.
    // T = 2/3/4/8/13; heart Four = 15/16/17/18. Same-color unmarked neighbors
    // remain legal. The spinner at 6 cannot join either removed group.
    auto layout = board;
    const uint8_t witness[] = {3,5,3,3,3,3,1,0,3,0,3,3,5,3,3,5,5,5,5,3};
    std::copy(std::begin(witness),std::end(witness),layout.types);
    for (unsigned phase = 0; phase < 6; ++phase) {
        auto concrete = layout; concrete.types[6] = uint8_t(phase); concrete.spinnerMask = concrete.spinnerColors = 0;
        const auto hits = MonochromeFirstHits(concrete); PHOrbEvaluation checked{};
        Check(hits.first && hits.second && PHOrbEvaluate(concrete,options.goals,checked) && checked.goalsMet,
            "independent marked-group oracle and evaluator agree on both small-board shapes for every spinner release color");
    }
    const auto baseline = PHOrbPlanMultiFishing(board,options,nullptr,6,0);
    const auto diverse = PHOrbPlanMultiFishing(board,options,nullptr,6,2);
    FishingGeometryCheckBaselinePrefix(baseline,diverse);
    const auto witnessInventory = PHOrbPlanMultiFishing(layout,options,nullptr,6,2);
    Check(witnessInventory.valid && witnessInventory.minimumExchanges == 0 && witnessInventory.geometryRequestedExtra == 2,
        "5x4 separator lower bound never invents a shortage for an independently valid all-phase layout");
    bool twoNeutral = false, goalSupply = false;
    for (unsigned p = 0; p < diverse.count; ++p) {
        const auto &plan = diverse.plans[p];
        twoNeutral |= plan.exchangeCount == 2 && plan.take[0] == 2 && plan.leave[3] == 2;
        goalSupply |= plan.geometryExtraExchanges && plan.take[5];
    }
    Check(twoNeutral && goalSupply && diverse.geometrySeparatorPlans &&
        diverse.geometrySelectedPlans <= 4 && diverse.geometryVisitedStates <= 512,
        "bounded small-board selection retains both heart supply and the two-fire separator inventory");
    auto restricted = board; restricted.spinnerColors = 40; restricted.types[6] = 3;
    const auto restrictedPlans = PHOrbPlanMultiFishing(restricted,options,nullptr,6,2);
    Check(restrictedPlans.valid && !restrictedPlans.geometrySeparatorPlans,
        "no separator category is invented when the native table only supplies goal colors");
    auto denied = options; denied.allowThornFishing = false;
    Check(!PHOrbPlanMultiFishing(board,denied,nullptr,6,2).valid,
        "small-board diversity still requires the explicit thorn-fishing permission");
    PHOrbTimedFishingTiming timing{570,2,6,12,15,PHOrbFishingMinimumCountdown};
    std::atomic_bool cancel{false}; PHOrbMultiFishingResult result{};
    const auto status = PHOrbSolveMultiFishing(board,options,nullptr,timing,6,cancel,result,PHOrbMultiFishingMaxGeometryExtra);
    PHOrbBoard replay{}; PHOrbEvaluation checked{};
    Check(result.shapeDiversity && result.inventory.geometrySeparatorPlans &&
        status == PHOrbSolveStatus::Solved && result.reservation.fits &&
        PHOrbReplayMultiFishing(board,result.route,result.route.count - 1,replay) &&
        PHOrbEvaluateMultiFishing(board,result.route,options,nullptr,checked) && checked.goalsMet && checked.hazardsSafe,
        "exact B4 small board must solve and replay within its original 800ms, 48-step and 19-second bounds");
    if (status == PHOrbSolveStatus::Solved) for (unsigned phase = 0; phase < 6; ++phase) {
        auto concrete = replay; concrete.types[6] = uint8_t(phase); concrete.spinnerMask = concrete.spinnerColors = 0;
        const auto hits = MonochromeFirstHits(concrete);
        Check(hits.first && hits.second,"searched small-board route passes independent exact-group evaluation at all six release colors");
    }
    cancel.store(true);
    Check(PHOrbSolveMultiFishing(board,options,nullptr,timing,6,cancel,result,6) == PHOrbSolveStatus::Cancelled && !result.route.count,
        "small-board diversity never publishes a cancelled route");
}
