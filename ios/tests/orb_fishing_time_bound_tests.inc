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
    Check(full.fits && full.requiredFrames == 298 && full.waitFramesByTake[0] == 157 && full.waitFramesByTake[1] == 61,
        "G117 returns water before the second light, two ticks through wood to light");

    // Synthetic +10 tenths: G117 did not capture the native first-swap modifier.
    state.firstSwapPending = true; state.firstSwapModifierTenths = 10;
    timing.remainingFrames = PHOrbAvailableMoveFrames(&state);
    Check(timing.remainingFrames == 390 && PHOrbReserveMultiFishing(board,route,timing).fits,
        "the verified water exit keeps the 25-step G117 route within a synthetic first-swap debit");
    timing.allowDonorWindow = false;
    const auto conservative = PHOrbReserveMultiFishing(board,route,timing);
    Check(!conservative.fits && conservative.requiredFrames == 394 &&
        PHOrbFishingReservation(board.spinnerColors,22,2,timing).fits &&
        !PHOrbFishingReservation(board.spinnerColors,23,2,timing).fits,
        "two all-phase waits still limit the same adjusted clock to 22 moves");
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
        "without a specific donor order the B17 clock covers seven moves after two all-phase waits");
}

static void FishingStepLimitTests() {
    // Without donor evidence, reserve 314 wait, 18 settle and 12 release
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
    // Even the fastest six-take order needs 157 + 5*31 wait, 42 settle,
    // 12 release and 24 move frames. Inventory capacity alone is optimistic.
    timing.remainingFrames = 390;
    Check(PHOrbFishingExchangeLimit(63,timing,48) == 5 && PHOrbFishingExchangeLimit(63,timing,5) == 2,
        "six rapid light takes cannot spend the last frame or exceed the step limit");
    ++timing.remainingFrames;
    Check(PHOrbFishingExchangeLimit(63,timing,48) == 6,
        "one frame past equality permits searching a six-take ordering");
}

static void FishingReturnWindowTests() {
    // Only water, wood and heart are enabled. Heart wraps to water in one
    // tick. A moving donor skips that tick even on the frame it settles.
    const PHOrbTimedFishingTiming timing{390,2,6,12,30,PHOrbFishingMinimumCountdown};
    const unsigned table = 38;
    for (unsigned moves : {1u,11u,12u,13u}) {
        const auto wait = PHOrbFishingReturnWaitFrames(table,5,1,moves,timing);
        Check(wait == (moves < 12 ? 31u : 67u),
            "return travel at the closing boundary reserves every phase of the sparse table");
        for (unsigned motion : {0u,1u,6u}) for (unsigned initial = 0; initial <= 30; ++initial) {
            const unsigned ready = std::max(motion,moves * 2);
            unsigned index = 2, left = initial, elapsed = 0;
            while ((elapsed < ready || index != 0 || left < 6) && elapsed < 200) {
                if (left) --left;
                if (!left) {
                    left = 30;
                    if (elapsed >= motion) index = (index + 1) % 3;
                }
                ++elapsed;
            }
            Check(elapsed <= motion + moves * 2 + wait,
                "the directed return covers skipped ticks and the first stable input window");
        }
    }
    Check(PHOrbFishingObservedWaitFrames(table,1,1,8,timing,1) == 0 &&
        PHOrbFishingObservedWaitFrames(table,1,1,7,timing,1) == 67 &&
        PHOrbFishingObservedWaitFrames(table,1,1,5,timing) == 66 &&
        PHOrbFishingObservedWaitFrames(table,5,1,0,timing) == 1,
        "an observed phase must survive travel plus the safe countdown, or pay for the next window");
}

static void HazardFishingTimeTests() {
    // 0.5.115-rust G30 stopped before input. These exchange schedules are
    // hand-constructed for its 210 - 30 frame clock, not device receipts.
    PHOrbTimedFishingTiming timing{180,2,6,12,30,PHOrbFishingMinimumCountdown};
    PHOrbRoute route{};
    route.count = 22; route.fishingExchangeCount = 1;
    route.fishingExchanges[0] = {14,15,0,PHOrbBomb}; route.hazardTakeColors[0] = 63;
    const auto bomb = PHOrbHazardFishingReservation(63,route,timing);
    Check(bomb.valid && bomb.fits && bomb.moveFrames == 42 && bomb.settleFrames == 12 &&
        bomb.waitFramesByTake[0] == 7 + 31 && bomb.takeWaitFrames == 38 && bomb.requiredFrames == 104 &&
        PHOrbFishingReservation(63,2,1,timing).requiredFrames == 185 &&
        !PHOrbFishingRouteReservation(63,21,route.fishingExchanges,1,timing).valid,
        "G30 budgets an arbitrary proved take followed by one settled native bomb conversion");

    route.count = 34; route.fishingExchangeCount = 2;
    route.fishingExchanges[1] = {25,26,5,PHOrbJammer}; route.hazardTakeColors[1] = 63;
    const auto both = PHOrbHazardFishingReservation(63,route,timing);
    Check(both.valid && both.fits && both.waitFramesByTake[0] == 38 && both.waitFramesByTake[1] == 38 &&
        both.moveFrames == 66 && both.settleFrames == 18 && both.requiredFrames == 172,
        "both G30 exits pay for their own settled native conversion");
    timing.remainingFrames = both.requiredFrames;
    const auto equal = PHOrbHazardFishingReservation(63,route,timing);
    ++timing.remainingFrames;
    Check(equal.valid && !equal.fits && PHOrbHazardFishingReservation(63,route,timing).fits,
        "hazard returns require a spare native frame after capture");
    route.hazardTakeColors[1] = 42; // Water, light and heart, one skipped color between each.
    const auto partial = PHOrbHazardFishingReservation(63,route,timing);
    Check(partial.valid && !partial.fits && partial.waitFramesByTake[1] == 37 + 31 && partial.requiredFrames == 202 &&
        PHOrbHazardEntryWaitFrames(63,12,timing) == 127 && PHOrbHazardEntryWaitFrames(38,6,timing) == 37 &&
        PHOrbHazardEntryWaitFrames(38,32,timing) == 67 && PHOrbHazardEntryWaitFrames(38,38,timing) == 7,
        "the entry bound counts only enabled colors and joins gaps across heart to fire");

    auto bad = route;
    bad.fishingExchangeCount = 3;
    Check(!PHOrbHazardFishingReservation(63,bad,timing).valid,"only two hazard exits are bounded");
    bad = route; bad.fishingExchanges[1].entry = 15; bad.fishingExchanges[1].exit = 16;
    Check(!PHOrbHazardFishingReservation(63,bad,timing).valid,"the next entry must follow the prior exit");
    bad = route; bad.fishingExchanges[1].leave = 4;
    Check(!PHOrbHazardFishingReservation(63,bad,timing).valid,"a basic donor cannot use the hazard schedule");
    bad = route; bad.fishingExchanges[1].take = 0;
    Check(!PHOrbHazardFishingReservation(63,bad,timing).valid && !PHOrbHazardEntryWaitFrames(38,7,timing) &&
        !PHOrbHazardEntryWaitFrames(63,0,timing) && !PHOrbHazardEntryWaitFrames(64,64,timing),
        "every observed take must be enabled and belong to its verified mask");
    timing.allowDonorWindow = false;
    Check(!PHOrbHazardFishingReservation(63,route,timing).valid,"a peer clock cannot authorize a hazard exit");
    timing.allowDonorWindow = true; timing.minimumTakeCountdown = 0;
    Check(!PHOrbHazardFishingReservation(63,route,timing).valid,"a hazard exit requires a safe input window");
}

// Source cases for b7fc6eac / generation 120. Await the next authorized run.
// The clock oracle advances one native frame at a time; it does not use the
// production phase/distance calculation to obtain its expected wait.
static void FishingTimeBoundTests() {
    RecordedFirstSwapFishingTest();
    RecordedB17AssistInventoryTest();
    FishingStepLimitTests();
    FishingReturnWindowTests();
    HazardFishingTimeTests();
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
        "the recorded 25-second clock covers 39 moves with four all-phase waits");
    auto legacy = timing; legacy.minimumTakeCountdown = 0;
    Check(PHOrbFishingReservation(63,8,4,legacy).requiredFrames == 778 &&
        !PHOrbFishingReservation(63,8,4,legacy).fits,"legacy callers retain their full-cycle assumption");
    timing.minimumTakeCountdown = 31;
    Check(!PHOrbFishingReservation(63,8,4,timing).valid,"an impossible take window is never a shorter wait");
    timing.minimumTakeCountdown = PHOrbFishingMinimumCountdown; timing.framesPerMove = UINT32_MAX;
    Check(!PHOrbFishingReservation(63,8,4,timing).valid,"tightened wait bounds retain overflow rejection");
}

#include "orb_four_heart_fixture.h"

// 0.5.114-rust, 7838/3 B3, 0309353cbbc4 lines 754–755. G260 and G261
// share the board and clock. Only the G261 fallback was played on device.
static void RecordedDonorFishingTests() {
    auto board = Board(6,5,1);
    const uint8_t types[] = {6,6,3,0,6,3, 6,5,3,6,3,6, 3,4,6,3,6,3, 2,2,3,6,4,3, 0,3,6,2,6,6};
    std::copy_n(types,std::size(types),board.types);
    for (unsigned i : {2u,5u,7u,8u,10u,12u,15u,17u,18u,19u,20u,23u,25u,27u}) board.enhancement[i] = 1031127695u;
    board.minErase = 3; board.spinnerMask = UINT64_C(1) << 18; board.spinnerColors = 63;
    const PHOrbTimedFishingTiming timing{390,2,6,12,30,PHOrbFishingMinimumCountdown};
    auto full = PHOrbOptionsForQuality(PHOrbSearchQuality::Thorough);
    full.fishCell = 18; full.diagonal = full.thornComboPriority = true;
    full.allowThornFishing = full.allowThornsWithHeartMatch = full.allowPoisonWithHeartFour = true;
    full.goals = {4, {{PHOrbGoalMatch,8,2,3}, {PHOrbGoalFour,32,1,0},
        {PHOrbGoalPureColumn,8,1,0}, {PHOrbGoalCombo,0,1,0}}, true, true, false, 0};
    // Same members and awakenings as the earlier 7843/2 capture, with
    // four times the attribute ATK and the current column bonus sources.
    full.attack = RecordedSoloSpinnerAttack().options.attack;
    full.attack.comboAdjustment = 4 + 3 + 2 + 2;
    full.attack.roster.signature = UINT64_C(8935321247236868953);
    for (auto &member : full.attack.roster.members)
        for (double &attack : member.attribute) attack *= 4;

    const auto verifyRelease = [&](const PHOrbMultiFishingRoute &route, const PHOrbSolveOptions &options) {
        PHOrbBoard finish{};
        PHOrbEvaluation evaluation{};
        if (route.count < 2 || !PHOrbReplayMultiFishing(board,route,route.count - 1,finish) ||
            !PHOrbEvaluateMultiFishing(board,route,options,nullptr,evaluation) ||
            !evaluation.goalsMet || !evaluation.hazardsSafe) return false;
        const bool needFour = options.goals.items[1].kind == PHOrbGoalFour;
        if (!needFour) {
            const uint8_t observed[] = {6,6,3,0,6,3, 6,6,3,6,3,6, 3,5,3,6,6,3, 0,5,3,6,4,3, 4,5,3,2,6,6};
            if (!std::equal(std::begin(observed),std::end(observed),finish.types) || evaluation.firstWaveCombos != 3)
                return false;
        }
        finish.spinnerMask = finish.spinnerColors = 0;
        for (unsigned color = 0; color < PHOrbBasicTypes; ++color) {
            finish.types[route.fishCell] = uint8_t(color);
            const auto groups = AssistFishingFirstGroups(finish);
            unsigned lights = 0;
            bool column = false, hearts = false;
            for (const auto &group : groups) {
                const unsigned first = *group.begin();
                const bool vertical = std::all_of(group.begin(),group.end(),[&](unsigned cell) {
                    return cell % finish.width == first % finish.width;
                });
                if (finish.types[first] == 3) {
                    ++lights;
                    column |= vertical && group.size() == finish.height;
                }
                if (finish.types[first] == 5) {
                    const bool horizontal = first / finish.width == *group.rbegin() / finish.width;
                    hearts |= needFour ? group.size() == 4 && (horizontal || vertical) : group.size() == 3;
                }
            }
            if (!hearts || !column || lights < options.goals.items[0].count) return false;
        }
        return true;
    };
    const auto exactReservation = [&](const PHOrbMultiFishingRoute &route, unsigned wait, unsigned required) {
        const auto reservation = PHOrbReserveMultiFishing(board,route,timing);
        auto tight = timing; tight.remainingFrames = required;
        const auto equal = PHOrbReserveMultiFishing(board,route,tight);
        ++tight.remainingFrames;
        return reservation.valid && reservation.fits && reservation.takeWaitFrames == wait &&
            reservation.moveFrames == (route.count - 1u) * 2 && reservation.settleFrames == (route.exchangeCount + 1u) * 6 &&
            reservation.requiredFrames == required && equal.valid && !equal.fits && PHOrbReserveMultiFishing(board,route,tight).fits;
    };

    // G261 entered with countdown 30 and 345 then 255 native frames left.
    // Wood from exit 8 supplies the next wait. Fire from exit 10 ends the route.
    auto fallback = full;
    fallback.goals.items[0].count = 1;
    fallback.goals.items[1] = {PHOrbGoalMatch,32,1,3};
    PHOrbMultiFishingRoute phone{};
    const uint8_t recorded[] = {13,7,14,15,21,26,25,18,19,18,24};
    phone.count = uint8_t(std::size(recorded)); std::copy_n(recorded,phone.count,phone.cells);
    phone.fishCell = 18; phone.diagonal = phone.allowThornFishing = true;
    phone.plan.goals = fallback.goals;
    phone.exchangeCount = phone.plan.exchangeCount = phone.plan.take[5] = 2;
    phone.plan.leave[2] = phone.plan.leave[0] = 1;
    phone.exchanges[0] = {7,8,5,2}; phone.exchanges[1] = {9,10,5,0};
    Check(verifyRelease(phone,fallback) && exactReservation(phone,157 + 91,298),
        "G261 replays the observed three-heart fallback with a strict wood-to-heart reservation");

    // Hand-constructed G260 candidate. After the last exit, move light
    // from 25 to 26 to finish the column and heart from 24 to 25.
    PHOrbMultiFishingRoute witness{};
    const uint8_t path[] = {22,16,11,10,9,15,14,8,1,6,12,18,13,18,19,18,24,19,26,25,24,19,12,6,1,8,9};
    witness.count = uint8_t(std::size(path)); std::copy_n(path,witness.count,witness.cells);
    witness.fishCell = 18; witness.diagonal = witness.allowThornFishing = true;
    witness.plan.goals = full.goals;
    witness.exchangeCount = witness.plan.exchangeCount = witness.plan.take[5] = 3;
    witness.plan.leave[4] = witness.plan.leave[2] = witness.plan.leave[0] = 1;
    witness.exchanges[0] = {11,12,5,4}; witness.exchanges[1] = {13,14,5,2}; witness.exchanges[2] = {15,16,5,0};
    Check(verifyRelease(witness,full) && exactReservation(witness,157 + 31 + 91,367),
        "G260 three-heart candidate retains a heart four, two light groups and a pure column in all six phases");

    // The same board can instead return light on exit 4. Keep the four at
    // 7/13/19/25, light at 8/14/20 and the isolated rightmost light column.
    const uint8_t shorter[] = {12,18,13,18,25,18,24,19,12,6,1,2,9,14,15,16,11,10,16,22,29};
    witness.count = uint8_t(std::size(shorter)); std::copy_n(shorter,witness.count,witness.cells);
    witness.plan.leave[2] = 0; witness.plan.leave[3] = 1;
    witness.exchanges[0] = {1,2,5,4}; witness.exchanges[1] = {3,4,5,3}; witness.exchanges[2] = {5,6,5,0};
    Check(verifyRelease(witness,full) && exactReservation(witness,157 + 31 + 61,325),
        "G260 can give up one of the ten lights and fund three heart takes in twenty moves");

    // G260 originally rejected all 12 retained plans before beam search.
    // Give the solver the recorded free-start budget and no candidate path.
    std::atomic_bool cancel{false}; PHOrbMultiFishingResult result{};
    const auto status = PHOrbSolveMultiFishing(board,full,nullptr,timing,PHOrbMultiFishingMaxExchanges,cancel,result,2);
    Check(!board.fixedStart && full.steps == 48 && full.beam == 512 && full.milliseconds == 800 &&
        result.inventory.valid && result.inventory.fixed[5] == 1 && result.inventory.minimumExchanges == 3 &&
        result.plansSearched && result.plansTimeRejected < result.inventory.count && result.exploredDepth &&
        result.inventory.plans[0].take[5] == 3 && result.inventory.plans[0].minimumWaitFrames == 249 &&
        result.columnGuideCandidates && status == PHOrbSolveStatus::Solved,
        "G260 solves from a free start under the recorded 390-frame clock and 800 ms budget");
    if (status == PHOrbSolveStatus::Solved) {
        const auto reserved = PHOrbReserveMultiFishing(board,result.route,timing);
        Check(result.route.plan.take[5] >= 3 && verifyRelease(result.route,full) &&
            reserved.fits && reserved.requiredFrames < timing.remainingFrames && result.reservation.fits &&
            reserved.requiredFrames == result.reservation.requiredFrames && reserved.takeWaitFrames == result.reservation.takeWaitFrames,
            "a G260 solver success replays all six phases and fits its actual exchange order");
    }
    std::printf("7838-3 B3 G260 status=%u plans=%u rejected=%u steps=%u frames=%u elapsedMS=%u "
        "takes=%u wait=%u firstWait=%u secondWait=%u thirdWait=%u\n",
        unsigned(status),unsigned(result.plansSearched),unsigned(result.plansTimeRejected),
        result.route.count ? result.route.count - 1u : 0u,result.reservation.requiredFrames,result.elapsedMS,
        unsigned(result.route.exchangeCount),result.reservation.takeWaitFrames,result.reservation.waitFramesByTake[0],
        result.reservation.waitFramesByTake[1],result.reservation.waitFramesByTake[2]);
}

static PHOrbBoard RecordedFourHeartFishingBoard() {
    auto board = ShapeBoard(6,5,{});
    SetRecordedFourHeartLayout(board);
    return board;
}
static void RecordedFourHeartFishingTests() {
    RecordedDonorFishingTests();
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
            Check(result.route.count >= 9 && result.route.count <= options.steps + 1 && result.route.exchangeCount == 4 &&
                result.reservation.fits && result.reservation.requiredFrames < timing.remainingFrames &&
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
