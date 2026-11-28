// Source cases for b7fc6eac / generation 120. Await the next authorized run.
// The clock oracle advances one native frame at a time; it does not use the
// production phase/distance calculation to obtain its expected wait.
static void FishingTimeBoundTests() {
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
