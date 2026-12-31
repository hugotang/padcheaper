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

// Source cases for b7fc6eac / generation 120. Await the next authorized run.
// The clock oracle advances one native frame at a time; it does not use the
// production phase/distance calculation to obtain its expected wait.
static void FishingTimeBoundTests() {
    RecordedFirstSwapFishingTest();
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
