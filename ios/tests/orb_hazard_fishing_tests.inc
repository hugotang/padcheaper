#include "orb_hazard_fishing_fixture.h"

// Check the advertised Cartesian product with independent line, connected
// group and gravity scans. Light may cascade, heart four and Combo may not.
static bool G30HazardReleaseValid(const PHOrbBoard &board, PHOrbRoute route,
    const PHOrbSolveOptions &options, const PHOrbTimedFishingTiming &timing) {
    PHOrbEvaluation value{}; uint32_t damage = 0; uint8_t contacts = 0;
    const auto firstDonor = route.fishingExchanges[0].leave;
    const auto secondDonor = route.fishingExchanges[1].leave;
    const bool donors = (route.fishingExchangeCount == 1 && firstDonor == PHOrbBomb) ||
        (route.fishingExchangeCount == 2 && ((firstDonor == PHOrbBomb && secondDonor == PHOrbJammer) ||
            (firstDonor == PHOrbJammer && secondDonor == PHOrbBomb)));
    if (!PHOrbHazardFishingReservation(board.spinnerColors,route,timing).fits ||
        route.fishCell != 17 || !donors ||
        !PHOrbEvaluateRoute(board,route,options,value,damage,contacts) || damage || contacts ||
        !value.goalsMet || !value.hazardsSafe || value.unmatchedBombs || !value.heartFours || value.firstWaveCombos < 4)
        return false;
    const unsigned secondMask = route.fishingExchangeCount == 2 ? route.hazardTakeColors[1] : 1u;
    for (unsigned first = 0; first < PHOrbBasicTypes; ++first) {
        if (!(route.hazardTakeColors[0] & (1u << first))) continue;
        route.fishColor = route.fishingExchanges[0].take = uint8_t(first);
        for (unsigned second = 0; second < PHOrbBasicTypes; ++second) {
            if (!(secondMask & (1u << second))) continue;
            if (route.fishingExchangeCount == 2) route.fishingExchanges[1].take = uint8_t(second);
            PHOrbBoard finish{};
            if (!PHOrbReplay(&board,&route,route.count - 1,&finish) ||
                std::count(finish.types,finish.types + 30,PHOrbBomb)) return false;
            finish.spinnerMask = finish.spinnerColors = 0;
            for (unsigned color = 0; color < PHOrbBasicTypes; ++color) {
                finish.types[17] = uint8_t(color);
                std::vector<ColorOracleGroup> groups;
                const auto scan = ColorOracle(finish,&groups);
                if (scan.firstCombos < 4 || !(scan.colors & 8)) return false;
                const bool heartFour = std::any_of(groups.begin(),groups.end(),[&](const auto &group) {
                    if (!group.first || group.color != 5 || group.cells.size() != 4) return false;
                    const auto firstCell = group.cells.front(), lastCell = group.cells.back();
                    return firstCell / finish.width == lastCell / finish.width || firstCell % finish.width == lastCell % finish.width;
                });
                if (!heartFour) return false;
            }
        }
    }
    return true;
}

static void RecordedG30HazardFishingTests() {
    const auto board = RecordedG30HazardBoard();
    const PHOrbTimedFishingTiming timing{180,2,6,12,30,PHOrbFishingMinimumCountdown};
    auto options = PHOrbOptionsForQuality(PHOrbSearchQuality::Thorough);
    options.fishCell = 17; options.diagonal = true;
    options.allowThornFishing = options.allowThornsWithHeartMatch = options.allowPoisonWithHeartFour = true;
    options.thornComboPriority = true;
    options.goals = {3, {{PHOrbGoalMatch,8,1,3}, {PHOrbGoalFour,32,1,0}, {PHOrbGoalCombo,0,4,0}}, true,false,true,0};

    // The device stopped before input. These are hand-built schedules for
    // the original clock with all six colors authorized at each entry.
    PHOrbRoute witness{};
    witness.fishing = witness.diagonal = true; witness.fishCell = 17;
    const uint8_t bomb[] = {7,0,1,8,7,2,9,8,15,10,9,16,10,11,17,16,10,5,11,16,15,22};
    witness.count = uint8_t(std::size(bomb)); std::copy_n(bomb,witness.count,witness.cells);
    witness.fishingExchangeCount = 1; witness.fishingExchanges[0] = {14,15,0,PHOrbBomb};
    witness.hazardTakeColors[0] = 63;
    Check(G30HazardReleaseValid(board,witness,options,timing),
        "G30 hand route clears the bomb and preserves all cooldown goals across 36 take and release pairs");
    const uint8_t both[] = {7,0,1,8,7,2,9,8,15,10,9,16,10,11,17,16,10,3,9,2,1,8,2,9,16,17,10,5,11,10,9,16,15,22};
    witness.count = uint8_t(std::size(both)); std::copy_n(both,witness.count,witness.cells);
    witness.fishingExchangeCount = 2; witness.fishingExchanges[1] = {25,26,0,PHOrbJammer};
    witness.hazardTakeColors[1] = 63;
    Check(G30HazardReleaseValid(board,witness,options,timing),
        "G30 hand route returns bomb then jammer across all 216 entry and release combinations");

    // Session accepts the user setting on this thorn-free board, then
    // explicitly disables thorn permission for the hazard attempt.
    options.allowThornFishing = false;
    std::atomic_bool cancel{false}; PHOrbRoute found{};
    const auto status = PHOrbSolveHazardFishing(board,options,timing,cancel,found);
    Check(!board.fixedStart && options.steps == 48 && options.beam == 512 && options.milliseconds == 800 &&
        status == PHOrbSolveStatus::Solved && found.goalsMet && found.hazardsSafe && !found.unmatchedBombs &&
        !found.allowThornFishing && found.evaluated == found.evaluationCalls + found.evaluationCacheHits &&
        G30HazardReleaseValid(board,found,options,timing),
        "free-start G30 returns the bomb and certifies every allowed take under the recorded 180-frame clock");
    std::printf("7854-1 B9 G30 hazard status=%u steps=%u masks=%u,%u frames=%u ms=%u\n",unsigned(status),
        found.count ? found.count - 1u : 0u,unsigned(found.hazardTakeColors[0]),unsigned(found.hazardTakeColors[1]),
        PHOrbHazardFishingReservation(board.spinnerColors,found,timing).requiredFrames,found.elapsedMS);
}

static void HazardHeartInventoryTests() {
    auto board = ShapeBoard(6,5,{});
    board.spinnerMask = UINT64_C(1) << 8; board.spinnerColors = 34;
    board.types[8] = board.types[9] = 1; board.fixedStart = 10;
    board.types[2] = PHOrbBomb;
    board.types[15] = board.types[21] = board.types[27] = 5;
    PHOrbSolveOptions options; options.steps = 2; options.fishCell = 8;
    options.goals = Goals(PHOrbGoalFour,32);
    PHOrbTimedFishingTiming timing{96,2,6,12,30,PHOrbFishingMinimumCountdown};
    std::atomic_bool cancel{false}; PHOrbRoute route{};
    Check(PHOrbSolveHazardFishing(board,options,timing,cancel,route) == PHOrbSolveStatus::NoRoute &&
        !route.count && !route.evaluated && !route.searchPasses,
        "one missing heart forces a full extra period before search and cannot consume the last frame");
    ++timing.remainingFrames;
    Check(PHOrbSolveHazardFishing(board,options,timing,cancel,route) == PHOrbSolveStatus::Solved &&
        route.hazardTakeColors[0] == 32 && route.fishColor == 5 && route.fishingExchanges[0].take == 5 &&
        route.heartFours && PHOrbHazardFishingReservation(34,route,timing).requiredFrames == 96,
        "the sparse water and heart spinner must supply the fourth heart at cell 9");

    // There are now enough fixed hearts, but the one at 0 cannot help the
    // column. A one-color gap still costs a whole period at the last step.
    board.types[0] = 5;
    --timing.remainingFrames;
    Check(PHOrbSolveHazardFishing(board,options,timing,cancel,route) == PHOrbSolveStatus::NoRoute &&
        !route.count && route.evaluated && route.searchPasses == 1,
        "a valid inventory cannot authorize a heart-only take under the all-colors deadline");

    // The only possible four is vertical at 3, 9, 15 and 21. The first
    // take fills 9 and immediate re-entry displaces a second heart to 3.
    board.types[0] = board.types[27] = board.types[2] = 1;
    board.types[3] = board.types[14] = PHOrbBomb;
    options.diagonal = true; options.steps = 4;
    timing.remainingFrames = 174;
    Check(PHOrbSolveHazardFishing(board,options,timing,cancel,route) == PHOrbSolveStatus::NoRoute && !route.evaluated,
        "two missing hearts charge two restricted entries even on immediate re-entry");
    ++timing.remainingFrames;
    Check(PHOrbSolveHazardFishing(board,options,timing,cancel,route) == PHOrbSolveStatus::Solved &&
        route.fishingExchangeCount == 2 && route.hazardTakeColors[0] == 32 && route.hazardTakeColors[1] == 32 &&
        route.heartFours && PHOrbHazardFishingReservation(34,route,timing).requiredFrames == 174,
        "two required takes both use heart-only masks across every release phase");
    // Reversing the donors places the second heart at 14 rather than 3,
    // breaking the only possible line. The bomb must be returned second.
    for (auto other : {PHOrbJammer,PHOrbPoison,PHOrbMortalPoison}) {
        board.types[3] = other;
        Check(PHOrbSolveHazardFishing(board,options,timing,cancel,route) == PHOrbSolveStatus::Solved &&
            route.count == 5 && route.fishingExchangeCount == 2 && route.cells[2] == 3 && route.cells[4] == 14 &&
            route.fishingExchanges[0].leave == other && route.fishingExchanges[1].leave == PHOrbBomb &&
            route.hazardTakeColors[0] == 32 && route.hazardTakeColors[1] == 32 && route.hazardsSafe &&
            route.heartFours && !route.unmatchedBombs && PHOrbHazardFishingReservation(34,route,timing).requiredFrames == 174,
            "a mandatory bomb return can follow another hazard when only the reverse order supplies both hearts");
    }
    // Both orders can complete a heart triple on the first row. Diagonal
    // moves allow 2/8/3/8/1 and 2/8/1/8/3. The jammer has the smaller
    // index but the bomb-first route must win when both orders work.
    board = ShapeBoard(6,5,{});
    board.spinnerMask = UINT64_C(1) << 8; board.spinnerColors = 34;
    board.types[2] = board.types[8] = 1; board.fixedStart = 3;
    board.types[0] = board.types[4] = 5;
    board.types[1] = PHOrbJammer; board.types[3] = PHOrbBomb;
    for (unsigned cell = 0; cell < 30; ++cell) if (cell != 8 && (cell < 1 || cell > 3)) {
        board.tapeMask |= UINT64_C(1) << cell;
        board.flags[cell] = PHOrbFlagTape;
    }
    options.goals = Goals(PHOrbGoalMatch,32,1,3);
    options.goals.firstWaveHearts = true;
    Check(PHOrbSolveHazardFishing(board,options,timing,cancel,route) == PHOrbSolveStatus::Solved &&
        route.fishingExchangeCount == 2 && route.fishingExchanges[0].leave == PHOrbBomb &&
        route.fishingExchanges[1].leave == PHOrbJammer && route.hazardsSafe && route.heartMatches,
        "the bomb-first inventory is searched before its reverse order");
}

static void HazardComboTests() {
    auto board = ShapeBoard(6,5,{1,3,4});
    board.spinnerMask = UINT64_C(1) << 8; board.spinnerColors = 34;
    board.types[8] = board.types[9] = 1; board.fixedStart = 10;
    board.types[2] = PHOrbBomb;
    PHOrbTimedFishingTiming timing{180,2,6,12,30,PHOrbFishingMinimumCountdown};
    PHOrbSolveOptions options; options.steps = 2; options.fishCell = 8;
    std::atomic_bool cancel{false}; PHOrbRoute route{};
    Check(PHOrbSolveHazardFishing(board,options,timing,cancel,route) == PHOrbSolveStatus::Solved &&
        route.count == 3 && !route.combos,
        "the only two-step bomb return is safe but clears nothing");
    options.steps = 3;
    Check(PHOrbSolveHazardFishing(board,options,timing,cancel,route) == PHOrbSolveStatus::Solved &&
        route.count == 4 && route.firstWaveCombos && route.combos && route.hazardTakeColors[0] == 34,
        "empty goals extend the same drag to complete a guaranteed fire triple in three steps");

    // The first return puts the held water at 2 to complete 0..2. A
    // second return needs another water at that cell to preserve both
    // Combos. The last native frame separates the two permitted masks.
    board = ShapeBoard(6,5,{24,25,26});
    board.spinnerMask = UINT64_C(1) << 8; board.spinnerColors = 34;
    board.types[8] = board.types[9] = board.types[0] = board.types[1] = 1;
    board.fixedStart = 10; board.types[2] = PHOrbBomb; board.types[14] = PHOrbJammer;
    options.steps = 4; options.goals = Goals(PHOrbGoalMatch,1,1,3);
    timing.remainingFrames = 144;
    PHOrbEvaluation retained{}, candidate{}; uint32_t damage = 0; uint8_t contacts = 0;
    Check(PHOrbSolveHazardFishing(board,options,timing,cancel,route) == PHOrbSolveStatus::Solved &&
        route.fishingExchangeCount == 1 && route.fishingExchanges[0].leave == PHOrbBomb &&
        PHOrbEvaluateRoute(board,route,options,retained,damage,contacts) && retained.remainingHazards == 1 &&
        retained.firstWaveCombos == 2,
        "an optional jammer return cannot cost the bomb route a guaranteed Combo");
    ++timing.remainingFrames;
    Check(PHOrbSolveHazardFishing(board,options,timing,cancel,route) == PHOrbSolveStatus::Solved &&
        route.fishingExchangeCount == 2 && route.hazardTakeColors[0] == 34 && route.hazardTakeColors[1] == 2 &&
        route.fishingExchanges[0].leave == PHOrbBomb && route.fishingExchanges[1].leave == PHOrbJammer &&
        PHOrbEvaluateRoute(board,route,options,candidate,damage,contacts) && !candidate.remainingHazards &&
        PHOrbImprovesHazards(candidate,retained) && PHOrbHazardFishingReservation(34,route,timing).requiredFrames == 144,
        "one more frame allows the water-only second take without losing the first solution's quality");
    Check(PHOrbSolveHazardFishing(board,options,timing,cancel,route,&candidate) == PHOrbSolveStatus::NoRoute && !route.count,
        "an already safe baseline without remaining hazards or poison cannot be improved by another detour");
}

static void HazardQualityTests() {
    PHOrbEvaluation retained{};
    retained.goalsMet = retained.hazardsSafe = retained.attackPreference = true;
    retained.remainingHazards = 2;
    retained.poisonErased = 6; retained.mortalPoisonErased = 3;
    retained.combos = 7; retained.firstWaveCombos = 6;
    retained.heartFours = 1; retained.heartMatches = 2; retained.heartRecoveryUnits = 81;
    retained.healingProgress = retained.healingTarget = 500; retained.healingEstimate = 800;
    retained.attackBaseline = 1234; retained.attackShapeValue = 2; retained.masterFollowUpBasisPoints = 500;
    auto improved = retained;
    --improved.remainingHazards;
    improved.healingEstimate = 600; // Both estimates still cover the target.
    Check(PHOrbPreservesHazardQuality(retained,retained) && !PHOrbImprovesHazards(retained,retained) &&
        PHOrbImprovesHazards(improved,retained),
        "an optional detour requires a strict hazard improvement and retains effective capped healing");
    const auto rejects = [&](auto field, auto value) {
        auto worse = improved;
        worse.*field = value;
        return !PHOrbPreservesHazardQuality(worse,retained) && !PHOrbImprovesHazards(worse,retained);
    };
    Check(rejects(&PHOrbEvaluation::goalsMet,false) && rejects(&PHOrbEvaluation::hazardsSafe,false) &&
        rejects(&PHOrbEvaluation::poisonErased,7) && rejects(&PHOrbEvaluation::mortalPoisonErased,4) &&
        rejects(&PHOrbEvaluation::combos,6) && rejects(&PHOrbEvaluation::firstWaveCombos,5),
        "removing another hazard cannot justify a goal, safety, poison or Combo regression");
    Check(rejects(&PHOrbEvaluation::heartFours,0) && rejects(&PHOrbEvaluation::heartMatches,1) &&
        rejects(&PHOrbEvaluation::heartRecoveryUnits,80) && rejects(&PHOrbEvaluation::healingProgress,499) &&
        rejects(&PHOrbEvaluation::attackBaseline,1233) && rejects(&PHOrbEvaluation::attackShapeValue,1) &&
        rejects(&PHOrbEvaluation::masterFollowUpBasisPoints,0),
        "the proved heart groups, recovery, member attack and follow-up each survive a detour");
    auto lessPoison = retained, lessMortal = retained;
    lessPoison.poisonErased -= 3; lessMortal.mortalPoisonErased -= 3;
    Check(PHOrbImprovesHazards(lessPoison,retained) && PHOrbImprovesHazards(lessMortal,retained),
        "lower poison and mortal poison maxima qualify independently at equal remaining counts");

    // This ordinary route already finishes both triples. The first possible
    // return leaves no fire match, though the next swap can restore it.
    auto board = ShapeBoard(6,5,{1,3,4});
    board.spinnerMask = UINT64_C(1) << 8; board.spinnerColors = 34;
    board.types[8] = board.types[9] = 1; board.fixedStart = 10; board.types[2] = PHOrbJammer;
    board.types[24] = board.types[25] = board.types[26] = 3;
    PHOrbSolveOptions options; options.steps = 3; options.fishCell = 8; options.diagonal = true;
    options.goals = Goals(PHOrbGoalMatch,8,1,3);
    PHOrbRoute ordinary{};
    ordinary.diagonal = true; ordinary.count = 3;
    ordinary.cells[0] = 9; ordinary.cells[1] = 2; ordinary.cells[2] = 1;
    uint32_t damage = 0; uint8_t contacts = 0;
    PHOrbEvaluation baseline{};
    Check(PHOrbEvaluateRoute(board,ordinary,options,baseline,damage,contacts) && baseline.goalsMet &&
        baseline.hazardsSafe && baseline.remainingHazards == 1 && baseline.firstWaveCombos == 2,
        "the existing ordinary route keeps two Combos and one jammer");
    const PHOrbTimedFishingTiming timing{180,2,6,12,30,PHOrbFishingMinimumCountdown};
    std::atomic_bool cancel{false}; PHOrbRoute route{};
    options.steps = 2;
    Check(PHOrbSolveHazardFishing(board,options,timing,cancel,route,&baseline) == PHOrbSolveStatus::NoRoute && !route.count,
        "a safe two-step return fails the existing ordinary Combo guarantee");
    options.steps = 3;
    PHOrbEvaluation candidate{};
    Check(PHOrbSolveHazardFishing(board,options,timing,cancel,route,&baseline) == PHOrbSolveStatus::Solved && route.count == 4 &&
        PHOrbEvaluateRoute(board,route,options,candidate,damage,contacts) && PHOrbImprovesHazards(candidate,baseline),
        "the solver continues after a weaker solution to recover the ordinary Combo guarantee");
}

static void HazardFishingTests() {
    RecordedG30HazardFishingTests();
    HazardHeartInventoryTests();
    HazardComboTests();
    HazardQualityTests();
    const PHOrbTimedFishingTiming timing{180,2,6,12,30,PHOrbFishingMinimumCountdown};
    auto board = ShapeBoard(6,5,{24,25,26}); // Independent fire triple.
    board.spinnerMask = UINT64_C(1) << 8; board.spinnerColors = 34; // Water and heart only.
    board.types[8] = board.types[9] = 1; board.fixedStart = 10;
    PHOrbSolveOptions options; options.steps = 2; options.fishCell = 8;
    options.goals = Goals(PHOrbGoalMatch,1,1,3);
    std::atomic_bool cancel{false}; PHOrbRoute route{}; PHOrbBoard finish{};
    for (auto hazard : {PHOrbJammer,PHOrbPoison,PHOrbMortalPoison,PHOrbBomb}) {
        board.types[2] = hazard;
        Check(PHOrbSolveHazardFishing(board,options,timing,cancel,route) == PHOrbSolveStatus::Solved &&
            route.count == 3 && route.fishingExchangeCount == 1 && route.fishingExchanges[0].leave == hazard &&
            PHOrbHazardFishingReservation(34,route,timing).fits && PHOrbReplay(&board,&route,2,&finish) &&
            finish.types[8] == 1 && finish.tokens[8] == board.tokens[2] && finish.tokens[2] == board.tokens[9],
            "each hazard can land in the sparse spinner and project to its first enabled color on the last step");
    }
    auto tight = timing; tight.remainingFrames = 66; // 4 move frames, 38 wait, 12 settle, 12 release.
    Check(PHOrbSolveHazardFishing(board,options,tight,cancel,route) != PHOrbSolveStatus::Solved && !route.count,
        "even a two-step hazard return cannot consume the last native frame");
    for (auto flag : {PHOrbFlagLocked,PHOrbFlagThorn,PHOrbFlagTape}) {
        auto blocked = board; blocked.flags[2] = flag;
        if (flag == PHOrbFlagTape) blocked.tapeMask = UINT64_C(1) << 2;
        Check(PHOrbSolveHazardFishing(blocked,options,timing,cancel,route) != PHOrbSolveStatus::Solved && !route.count,
            "a locked, thorn-bearing or taped bomb cannot be offered as a donor");
    }
    auto fixed = options; fixed.fixedBoard.mode = PHOrbFixedBoardMode::OneCombo;
    auto fixedColors = options; fixedColors.fixedBoard.firstColors = 1;
    auto fixedHeart = options; fixedHeart.fixedBoard.requireHeartFour = true;
    auto activity = options; activity.activity.firstWaveOnly = true;
    Check(PHOrbSolveHazardFishing(board,fixed,timing,cancel,route) != PHOrbSolveStatus::Solved && !route.count &&
        PHOrbSolveHazardFishing(board,fixedColors,timing,cancel,route) == PHOrbSolveStatus::Invalid && !route.count &&
        PHOrbSolveHazardFishing(board,fixedHeart,timing,cancel,route) == PHOrbSolveStatus::Invalid && !route.count &&
        PHOrbSolveHazardFishing(board,activity,timing,cancel,route) != PHOrbSolveStatus::Solved && !route.count,
        "fixed and activity contracts cannot opt into ordinary hazard returns");
    auto shortage = options; shortage.goals = Goals(PHOrbGoalSquare);
    Check(PHOrbSolveHazardFishing(board,shortage,timing,cancel,route) == PHOrbSolveStatus::NoRoute &&
        !route.count && !route.evaluated && !route.searchPasses,
        "a water and heart spinner cannot supply six missing fire orbs for a square");

    board.types[14] = PHOrbBomb; options.steps = 4;
    Check(PHOrbSolveHazardFishing(board,options,timing,cancel,route) == PHOrbSolveStatus::Solved &&
        route.count == 5 && route.fishingExchangeCount == 2 && route.hazardsSafe && !route.unmatchedBombs &&
        PHOrbHazardFishingReservation(34,route,timing).fits && PHOrbReplay(&board,&route,4,&finish) &&
        !std::count(finish.types,finish.types + 30,PHOrbBomb),
        "two isolated bombs require both exchanges and allow immediate re-entry after conversion");
    cancel.store(true);
    Check(PHOrbSolveHazardFishing(board,options,timing,cancel,route) == PHOrbSolveStatus::Cancelled && !route.count,
        "cancelling a hazard search clears its previous route");

    // The two takes finish at 9 and 7. Only two hearts AND a heart release
    // at 8 create a second line, attaching it to the exact four at 0..3.
    board.types[7] = PHOrbBomb;
    for (unsigned i = 0; i < 4; ++i) board.types[i] = 5;
    for (unsigned i : {18u,19u,20u}) board.types[i] = PHOrbMortalPoison;
    options.goals = Goals(PHOrbGoalFour,32); options.allowPoisonWithHeartFour = true;
    route = {}; route.count = 5; route.fishing = true; route.fishCell = 8; route.fishColor = 1;
    const uint8_t path[] = {9,8,7,8,14};
    std::copy_n(path,route.count,route.cells);
    route.fishingExchangeCount = 2; route.fishingExchanges[0] = {1,2,1,PHOrbBomb};
    route.fishingExchanges[1] = {3,4,1,PHOrbBomb};
    PHOrbEvaluation value{}; uint32_t damage = 0; uint8_t contacts = 0;
    for (unsigned first : {2u,34u}) for (unsigned second : {2u,34u}) {
        route.hazardTakeColors[0] = uint8_t(first); route.hazardTakeColors[1] = uint8_t(second);
        const bool safe = first == 2 || second == 2;
        Check(PHOrbEvaluateRoute(board,route,options,value,damage,contacts) && value.goalsMet == safe &&
            value.hazardsSafe == safe && value.heartFours == unsigned(safe) && value.mortalPoisonErased == 3,
            "hazard release verifies all take pairs with every spinner phase for heart four and poison safety");
    }

    // Untouched 0 and 24 in opposite phases guarantee one heart four.
    // Synchronizing them leaves a shared water phase with neither group.
    route.hazardTakeColors[0] = route.hazardTakeColors[1] = 2;
    board.spinnerMask |= UINT64_C(1) | (UINT64_C(1) << 24);
    board.types[24] = 1;
    for (unsigned i = 25; i <= 27; ++i) board.types[i] = 5;
    Check(PHOrbEvaluateRoute(board,route,options,value,damage,contacts) && value.goalsMet && value.hazardsSafe,
        "untouched spinners preserve their common clock after two hazard returns");
    board.types[24] = 5;
    Check(PHOrbEvaluateRoute(board,route,options,value,damage,contacts) && !value.goalsMet && !value.hazardsSafe,
        "a shared phase that removes both heart fours invalidates the hazard release");
}
