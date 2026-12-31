// 0.5.112-rust B10 G117, lastSpinnerFailure. Replay against the original
// spinnerLeaderProof goals, including its required first-wave Combo.
static void RecordedFirstSwapFishingTest() {
    PHOrbSnapshot state{};
    state.identity.entryMode = 1; state.fps = 30; state.remainingFrames = 420;
    auto &board = state.board;
    board = Board(6,5,1);
    const uint8_t types[] = {2,3,5,2,5,3, 2,5,3,2,5,5, 5,3,5,3,2,5, 2,2,3,3,5,5, 3,5,2,1,1,3};
    std::copy_n(types,std::size(types),board.types);
    for (unsigned i : {1u,4u,7u,12u,13u,15u,22u,23u,24u,28u}) board.enhancement[i] = 1031127695u;
    board.minErase = 3; board.spinnerMask = UINT64_C(1) << 29; board.spinnerColors = 63;

    PHOrbMultiFishingRoute route{};
    const uint8_t path[] = {12,19,26,25,24,19,20,14,7,8,2,9,15,16,22,29,28,29,23,16,21,15,10,5,4,9};
    route.count = uint8_t(std::size(path)); std::copy_n(path,route.count,route.cells);
    route.diagonal = true; route.fishCell = 29;
    route.exchangeCount = route.plan.exchangeCount = 2;
    route.exchanges[0] = {15,16,3,1}; route.exchanges[1] = {17,18,3,5};
    route.plan.take[3] = 2; route.plan.leave[1] = route.plan.leave[5] = 1;
    route.plan.goals = {4, {{PHOrbGoalPureColumn,8,1,0}, {PHOrbGoalMatch,8,1,3},
        {PHOrbGoalMatch,32,1,3}, {PHOrbGoalCombo,0,1,0}}, true, true, false, 0};

    PHOrbBoard finish{}, first{};
    Check(PHOrbReplayMultiFishing(board,route,route.count - 1,finish) &&
        PHOrbReplayMultiFishing(board,route,1,first) && first.types[12] == 2 && first.types[19] == 5,
        "G117 replays both light takes and the observed 12 to 19 swap");
    finish.spinnerMask = finish.spinnerColors = 0;
    first.spinnerMask = first.spinnerColors = 0;
    for (unsigned color = 0; color < PHOrbBasicTypes; ++color) {
        finish.types[route.fishCell] = first.types[route.fishCell] = uint8_t(color);
        PHOrbEvaluation value{};
        Check(PHOrbEvaluate(finish,route.plan.goals,value) && value.goalsMet &&
            value.goalHits[0] == 2 && value.firstWaveCombos == 5,
            "G117 complete route satisfies the original leader in every release color");
        Check(PHOrbEvaluate(first,route.plan.goals,value) && !value.goalsMet && value.firstWaveCombos == (color == 1 ? 3 : 2) &&
            !value.goalHits[0] && !value.goalHits[1] && !(ColorOracle(first).colors & 8),
            "G117 first-swap release has no light match in any spinner color");
    }

    PHOrbTimedFishingTiming timing{state.remainingFrames,2,6,12,30,PHOrbFishingMinimumCountdown};
    const auto full = PHOrbReserveMultiFishing(board,route,timing);
    const auto suffix = PHOrbFishingReservation(board.spinnerColors,route.count - 2,route.exchangeCount,timing);
    Check(full.fits && full.requiredFrames == 394 && suffix.requiredFrames == 392,
        "G117 raw 420-frame counter admits the 25-step route with 392 frames needed after step one");

    // Synthetic +10 tenths: G117 did not capture the native first-swap modifier.
    state.firstSwapPending = true; state.firstSwapModifierTenths = 10;
    timing.remainingFrames = PHOrbAvailableMoveFrames(&state);
    Check(timing.remainingFrames == 390 && !PHOrbReserveMultiFishing(board,route,timing).fits &&
        PHOrbFishingReservation(board.spinnerColors,22,2,timing).fits &&
        !PHOrbFishingReservation(board.spinnerColors,23,2,timing).fits,
        "a pending 30-frame debit limits two takes to 22 steps before grabbing");
    state.fps = 15; state.firstSwapModifierTenths = 1;
    Check(PHOrbAvailableMoveFrames(&state) == 418, "native positive half frames round up before the first swap");
    state.identity.entryMode = 7; state.identity.multiplayer = 2;
    state.multiplayer.kind = PHOrbMultiplayerThreeSolo;
    Check(PHOrbAvailableMoveFrames(&state) == 420, "a co-op continuation keeps its own move clock");
}

// 0.5.113-rust B17 turn 24, 609afa706e04 line 646. Only a summary survives
// for G45. Use the retained teamTurnAttackGoals with G46's board and clock.
static void RecordedB17AssistInventoryTest() {
    PHOrbSnapshot state{};
    state.identity.entryMode = 1; state.fps = 30; state.remainingFrames = 390;
    state.firstSwapPending = true; state.firstSwapModifierTenths = 10;
    auto &board = state.board;
    board.width = 6; board.height = 5; board.minErase = 3;
    board.spinnerMask = UINT64_C(1) << 19; board.spinnerColors = 63;
    const uint8_t types[] = {2,1,3,0,1,0, 0,4,3,5,3,5, 0,3,2,5,3,4, 3,1,0,1,0,1, 2,3,5,3,5,1};
    std::copy_n(types,std::size(types),board.types);
    for (unsigned i : {2u,5u,8u,9u,10u,11u,13u,14u,15u,16u,17u,20u,21u,23u,24u,25u,26u,27u,28u,29u})
        board.enhancement[i] = 1031127695u;
    for (unsigned i : {10u,14u,21u,24u,27u}) {
        board.flags[i] = PHOrbFlagThorn;
        board.thornDamage[i] = 4;
    }
    auto &recovery = state.assistRecovery;
    recovery.valid = recovery.turnEndTickKnown = true; recovery.turns = 5;
    recovery.providers[2] = recovery.providers[3] = 8; // Slot 4, #14524.
    recovery.perColor[2] = recovery.perColor[3] = 4;
    auto options = PHOrbOptionsForQuality(PHOrbSearchQuality::Thorough);
    options.fishCell = 19; options.diagonal = true;
    options.allowThornFishing = options.allowThornsWithHeartMatch = options.allowPoisonWithHeartFour = true;
    options.thornComboPriority = true; options.thorns = {233034,466067,0,true};
    options.goals = {3, {{PHOrbGoalPureColumn,8,1,0}, {PHOrbGoalMatch,32,1,3}, {PHOrbGoalCombo,0,1,0}},
        true, true, false, 0};

    const auto inventory = PHOrbPlanMultiFishing(board,options,&recovery);
    Check(inventory.valid && inventory.enumerationComplete && !inventory.goalLimit &&
        inventory.fixed[2] == 3 && inventory.fixed[3] == 8 && inventory.minimumExchanges == 2,
        "B17 attack plus assist recovery needs at least two spinner takes");
    bool wood = false, light = false;
    for (unsigned i = 0; i < inventory.count; ++i) {
        const auto &plan = inventory.plans[i];
        if (plan.exchangeCount != inventory.minimumExchanges) continue;
        const bool woodL = plan.take[2] == 2 && plan.lCounts[2] == 1;
        const bool lightL = plan.take[3] == 2 && plan.lCounts[3] == 1;
        Check((woodL || lightL) && plan.predictedTurns == 4 && plan.providers == 8,
            "B17 minimum inventory supplies a four-turn L alongside the pure light column");
        wood |= woodL; light |= lightL;
    }
    Check(wood && light,"B17 retains both two-wood and two-light inventories");
    const PHOrbTimedFishingTiming timing{PHOrbAvailableMoveFrames(&state),2,6,12,30,PHOrbFishingMinimumCountdown};
    Check(timing.remainingFrames == 360 &&
        PHOrbFishingStepLimit(board.spinnerColors,inventory.minimumExchanges,timing,options.steps) == 7,
        "B17 first-swap debit leaves at most seven moves for either minimum inventory");
}

static void FishingStepLimitTests() {
    // At 30 fps two six-color takes reserve 314 wait, 18 settle and 12 release
    // frames. A route that spends the final available frame cannot start.
    PHOrbTimedFishingTiming timing{420,2,6,12,30,PHOrbFishingMinimumCountdown};
    Check(PHOrbFishingStepLimit(63,2,timing,24) == 24,
        "the configured route limit still caps a longer native window");
    for (const auto &[available,expected] : {std::pair<unsigned,unsigned>{360,7}, {390,22}, {420,37}}) {
        timing.remainingFrames = available;
        const unsigned limit = PHOrbFishingStepLimit(63,2,timing,48);
        const auto next = PHOrbFishingReservation(63,limit + 1,2,timing);
        Check(limit == expected && PHOrbFishingReservation(63,limit,2,timing).fits &&
            next.valid && next.requiredFrames == available && !next.fits,
            "double-take depth agrees with the strict release reservation including B17's 360-frame budget");
        ++timing.remainingFrames;
        Check(PHOrbFishingStepLimit(63,2,timing,48) == expected + 1,
            "one frame past equality admits the next complete move");
    }
    timing.remainingFrames = 352;
    Check(PHOrbFishingStepLimit(63,2,timing,48) == 3 && !PHOrbFishingReservation(63,4,2,timing).fits,
        "three affordable moves cannot pay for two entries and two exits");
    timing.remainingFrames = 344;
    Check(!PHOrbFishingStepLimit(63,2,timing,48),
        "an exhausted fixed reservation does not underflow to a full gesture");
}

// Source cases for b7fc6eac / generation 120. Await the next authorized run.
// The clock oracle advances one native frame at a time; it does not use the
// production phase/distance calculation to obtain its expected wait.
static void FishingTimeBoundTests() {
    RecordedFirstSwapFishingTest();
    RecordedB17AssistInventoryTest();
    FishingStepLimitTests();
    for (unsigned table = 1; table < 64; ++table) {
        std::vector<unsigned> colors;
        for (unsigned c = 0; c < 6; ++c) if (table & (1u << c)) colors.push_back(c);
        if (colors.size() < 2) continue;
        for (unsigned period : {10u,15u,30u,60u}) {
            PHOrbTimedFishingTiming timing{750,2,6,12,uint16_t(period),PHOrbFishingMinimumCountdown};
            const auto upper = PHOrbFishingWaitUpperFrames(table,timing);
            for (unsigned source = 0; source < colors.size(); ++source)
                for (unsigned target : colors) for (unsigned countdown = 0; countdown <= period; ++countdown) {
                    unsigned index = source, left = countdown, frames = 0;
                    while (!(colors[index] == target && left >= PHOrbFishingMinimumCountdown) && frames < 1000) {
                        ++frames;
                        if (left) --left;
                        if (!left) { left = period; index = (index + 1) % colors.size(); }
                    }
                    const auto observed = PHOrbFishingObservedWaitFrames(table,colors[source],target,countdown,timing);
                    Check(frames < 1000 && frames <= observed && observed <= upper,
                        "every basic subset, phase and countdown fits the safe-window upper bound");
                }
        }
    }
    PHOrbTimedFishingTiming timing{750,2,6,12,30,PHOrbFishingMinimumCountdown};
    const auto shortest = PHOrbFishingReservation(63,8,4,timing);
    const auto full = PHOrbFishingReservation(63,39,4,timing);
    Check(shortest.valid && shortest.fits && shortest.takeWaitFrames == 628 && shortest.requiredFrames == 686 &&
        full.fits && full.requiredFrames == 748 && !PHOrbFishingReservation(63,40,4,timing).fits,
        "recorded 25-second clock admits up to 39 moves for four takes without changing its margin");
    auto legacy = timing; legacy.minimumTakeCountdown = 0;
    Check(PHOrbFishingReservation(63,8,4,legacy).requiredFrames == 778 &&
        !PHOrbFishingReservation(63,8,4,legacy).fits,"legacy callers retain their full-cycle assumption");
    timing.minimumTakeCountdown = 31;
    Check(!PHOrbFishingReservation(63,8,4,timing).valid,"an impossible take window is never a shorter wait");
    timing.minimumTakeCountdown = PHOrbFishingMinimumCountdown; timing.framesPerMove = UINT32_MAX;
    Check(!PHOrbFishingReservation(63,8,4,timing).valid,"tightened wait bounds retain overflow rejection");
}

#include "orb_four_heart_fixture.h"
static PHOrbBoard RecordedFourHeartFishingBoard() {
    auto board = ShapeBoard(6,5,{});
    SetRecordedFourHeartLayout(board);
    return board;
}
static void RecordedFourHeartFishingTests() {
    const auto board = RecordedFourHeartFishingBoard();
    const PHOrbTimedFishingTiming timing{750,2,6,12,30,PHOrbFishingMinimumCountdown};
    unsigned solvedSources = 0;
    for (int cell : {7,20}) {
        auto options = PHOrbOptionsForQuality(PHOrbSearchQuality::Thorough);
        options.fishCell = cell; options.diagonal = true;
        options.goals.count = 2; options.goals.items[0] = {PHOrbGoalT,8,1,0};
        options.goals.items[1] = {PHOrbGoalFour,32,1,0};
        options.allowThornFishing = options.allowThornsWithHeartMatch = options.allowPoisonWithHeartFour = true;
        options.thornComboPriority = true;
        std::atomic_bool cancel{false}; PHOrbMultiFishingResult result{};
        const auto status = PHOrbSolveMultiFishing(board,options,nullptr,timing,6,cancel,result,PHOrbMultiFishingMaxGeometryExtra);
        Check(result.inventory.valid && result.inventory.minimumExchanges == 4 && result.plansSearched > 0 &&
            result.fourTakeGuideCandidates && result.evaluated == result.evaluationCalls + result.evaluationCacheHits,
            "each recorded source now reaches route search instead of rejecting every inventory on time");
        if (status == PHOrbSolveStatus::Solved) {
            ++solvedSources;
            PHOrbBoard replay{}; PHOrbEvaluation evaluated{};
            Check(result.route.count >= 2 && result.route.count <= 40 && result.route.exchangeCount == 4 && result.reservation.fits &&
                PHOrbReplayMultiFishing(board,result.route,result.route.count - 1,replay) &&
                PHOrbEvaluateMultiFishing(board,result.route,options,nullptr,evaluated) && evaluated.goalsMet && evaluated.hazardsSafe,
                "a successful recorded route still replays the complete original goals and clock");
            for (unsigned selected = 0; selected < 6; ++selected) for (unsigned other = 0; other < 6; ++other) {
                auto concrete = replay; concrete.types[cell] = uint8_t(selected);
                concrete.types[cell == 7 ? 20 : 7] = uint8_t(other);
                concrete.spinnerMask = concrete.spinnerColors = 0;
                const auto hits = MonochromeFirstHits(concrete);
                Check(hits.first && hits.second,"independent group oracle verifies all 36 recorded release states");
            }
        }
        std::printf("Recorded B5 four-heart cell=%d status=%u plans=%u evaluated=%u steps=%u ms=%u guide=%u checks=%u\n",
            cell,unsigned(status),result.plansSearched,result.evaluated,result.route.count ? result.route.count - 1 : 0,
            result.elapsedMS,result.fourTakeGuideCandidates,result.fourTakeGuideChecks);
    }
    Check(solvedSources > 0,"at least one recorded B5 source solves within the original four-take clock and search budget");
}
