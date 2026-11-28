// 0.5.63 device failure: 25 light, four hearts, one six-color spinner;
// corner thorn metadata and HP are retained. Tests await an authorized run.
static PHOrbBoard RecordedSeparatorBoard() {
    auto board = ShapeBoard(6,5,{});
    std::fill(board.types,board.types + 30,uint8_t(3));
    for (unsigned i : {9u,13u,18u,25u}) board.types[i] = 5;
    board.types[15] = 1; board.spinnerMask = UINT64_C(1) << 15; board.spinnerColors = 63;
    board.flags[29] = PHOrbFlagThorn; board.thornDamage[29] = 4;
    for (unsigned i : {0u,1u,2u,4u,5u,6u,7u,10u,14u,21u,22u,25u,28u}) board.enhancement[i] = 1031127695u;
    return board;
}
static PHOrbSolveOptions RecordedSeparatorOptions() {
    auto options = PHOrbOptionsForQuality(PHOrbSearchQuality::Thorough);
    options.fishCell = 15; options.diagonal = true;
    options.goals.count = 2; options.goals.items[0] = {PHOrbGoalT,8,1,0}; options.goals.items[1] = {PHOrbGoalFour,32,1,0};
    options.allowThornFishing = options.allowThornsWithHeartMatch = options.allowPoisonWithHeartFour = true;
    options.thornComboPriority = true; options.thorns = {465209,697814,0,true};
    return options;
}
static void RecordedSeparatorTests() {
    const auto board = RecordedSeparatorBoard(); const auto options = RecordedSeparatorOptions();
    Check(PHOrbBoardValid(&board),"reported separator board retains valid thorn, token and spinner metadata");
    const auto limited = PHOrbPlanMultiFishing(board,options,nullptr,6,2);
    Check(limited.valid && limited.count == 1 && !limited.geometrySelectedPlans,
        "two extra takes cannot reserve a T/four inventory with enough all-phase separators");
    const auto expanded = PHOrbPlanMultiFishing(board,options,nullptr,6,PHOrbMultiFishingMaxGeometryExtra);
    bool threeHearts = false;
    Check(expanded.valid && expanded.minimumExchanges == 0 && expanded.plans[0].exchangeCount == 0 &&
        expanded.geometrySelectedPlans && expanded.geometrySelectedPlans <= PHOrbMultiFishingMaxGeometryPlans,
        "separator extension retains the legacy baseline and bounded plan count");
    for (unsigned p = 1; p < expanded.count; ++p) {
        const auto &plan = expanded.plans[p];
        Check(plan.exchangeCount >= 3 && plan.exchangeCount <= 6 && plan.geometryExtraExchanges == plan.exchangeCount,
            "every retained improvement supplies the proven three extra separators within the total six-take cap");
        threeHearts |= plan.exchangeCount == 3 && plan.take[5] == 3 && plan.leave[3] == 3;
    }
    Check(threeHearts,"the minimal three-light-to-heart inventory survives geometry selection");
    // Independent static witness. No route is claimed: the T is at 0/1/2/7/13,
    // the heart Four at 8/14/20/26, with separators 3/12/19. The spinner at 15
    // can take any basic color without joining either removed shape.
    auto layout = board;
    for (unsigned i : {3u,8u,12u,14u,19u,20u,26u}) layout.types[i] = 5;
    for (unsigned i : {9u,13u,18u,25u}) layout.types[i] = 3;
    for (unsigned phase = 0; phase < 6; ++phase) {
        auto concrete = layout; concrete.types[15] = uint8_t(phase); concrete.spinnerMask = concrete.spinnerColors = 0;
        const auto hits = MonochromeFirstHits(concrete);
        Check(hits.first && hits.second,"independent marked-group oracle confirms a seven-heart separator layout at every release color");
    }
    const auto sufficient = PHOrbPlanMultiFishing(layout,options,nullptr,6,PHOrbMultiFishingMaxGeometryExtra);
    Check(sufficient.valid && sufficient.count && sufficient.plans[0].exchangeCount == 0 && sufficient.geometryRequestedExtra == 2,
        "a known all-phase layout keeps its no-exchange baseline and ordinary two-extra scope");
    const PHOrbTimedFishingTiming timing{570,2,6,12,15};
    std::atomic_bool cancel{false}; PHOrbMultiFishingResult result{};
    const auto status = PHOrbSolveMultiFishing(board,options,nullptr,timing,6,cancel,result,PHOrbMultiFishingMaxGeometryExtra);
    PHOrbBoard replay{}; PHOrbEvaluation evaluated{};
    Check(result.separatorMinimumExchanges == 3 && result.separatorPlansRejected == 1,
        "search records the separator lower bound and skips the impossible zero-take baseline");
    Check(status == PHOrbSolveStatus::Solved && result.route.exchangeCount >= 3 && result.route.exchangeCount <= 6 &&
        result.reservation.fits && PHOrbReplayMultiFishing(board,result.route,result.route.count - 1,replay) &&
        PHOrbEvaluateMultiFishing(board,result.route,options,nullptr,evaluated) && evaluated.goalsMet && evaluated.hazardsSafe,
        "reported thorn board must find and fully replay a safe all-phase route within its original search/time limits");
    if (status == PHOrbSolveStatus::Solved) for (unsigned phase = 0; phase < 6; ++phase) {
        auto concrete = replay; concrete.types[15] = uint8_t(phase); concrete.spinnerMask = concrete.spinnerColors = 0;
        const auto hits = MonochromeFirstHits(concrete);
        Check(hits.first && hits.second,"every searched release phase passes the independent exact-T and heart-four oracle");
    }
    cancel.store(true);
    Check(PHOrbSolveMultiFishing(board,options,nullptr,timing,6,cancel,result,6) == PHOrbSolveStatus::Cancelled && !result.route.count,
        "cancellation cannot publish a separator route");
    auto denied = options; denied.allowThornFishing = false;
    Check(!PHOrbPlanMultiFishing(board,denied,nullptr,6,6).valid,"separator shortage does not bypass thorn-fishing permission");
}
