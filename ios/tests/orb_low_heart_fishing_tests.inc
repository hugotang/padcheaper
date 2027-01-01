#include "orb_low_heart_fishing_fixture.h"

// Independent paths on the captured boards. Both captures stopped before
// total-Combo evidence was read, so only the recorded shapes are asserted.
static PHOrbMultiFishingRoute CheckLowHeartPath(const PHOrbBoard &board, const PHOrbSolveOptions &options,
    std::initializer_list<uint8_t> path, std::initializer_list<uint8_t> entries, unsigned expectedContacts) {
    const unsigned takes = unsigned(entries.size());
    auto showingHeart = board; showingHeart.types[options.fishCell] = 5;
    const auto shortPlan = PHOrbPlanMultiFishing(showingHeart,options,nullptr,takes - 1);
    const auto inventory = PHOrbPlanMultiFishing(board,options,nullptr,takes);
    Check(shortPlan.valid && !shortPlan.count && inventory.valid && inventory.fixed[5] == 4 - takes &&
        inventory.minimumExchanges == takes, "a sampled spinner cannot cover any of the missing fixed hearts");
    const auto end = inventory.plans + inventory.count;
    const auto selected = std::find_if(inventory.plans,end,[&](const auto &plan) {
        return plan.take[5] == takes && plan.leave[2] == takes && PHOrbSameSolveGoals(plan.goals,options.goals);
    });
    Check(selected != end,"the low-HP plan pays for every heart with a wood donor and keeps every shape");
    if (selected == end) return {};

    PHOrbMultiFishingRoute route{};
    route.plan = *selected;
    route.fishCell = uint8_t(options.fishCell);
    route.diagonal = options.diagonal;
    route.allowThornFishing = options.allowThornFishing;
    route.count = uint8_t(path.size());
    std::copy(path.begin(),path.end(),route.cells);
    for (uint8_t entry : entries)
        route.exchanges[route.exchangeCount++] = {entry,uint8_t(entry + 1),5,2};

    PHOrbBoard finish{};
    PHOrbEvaluation checked{};
    const bool replayed = PHOrbReplayMultiFishing(board,route,route.count - 1,finish);
    Check(replayed && PHOrbEvaluateMultiFishing(board,route,options,nullptr,checked) && checked.goalsMet &&
        checked.hazardsSafe && checked.heartFours == 1,"real heart exchanges satisfy the complete low-HP shape set");
    if (!replayed) return {};
    finish.spinnerMask = finish.spinnerColors = 0;
    for (unsigned color = 0; color < PHOrbBasicTypes; ++color) {
        finish.types[route.fishCell] = uint8_t(color);
        const auto groups = AssistFishingFirstGroups(finish);
        unsigned lightColumns = 0, woodColumns = 0;
        bool heartFour = false;
        for (const auto &group : groups) {
            const unsigned start = *group.begin();
            const bool column = std::all_of(group.begin(),group.end(),[&](unsigned i) {
                return i % finish.width == start % finish.width;
            });
            if (!column) continue;
            if (finish.types[start] == 5 && group.size() == 4) heartFour = true;
            if (group.size() != finish.height) continue;
            if (finish.types[start] == 3) ++lightColumns;
            if (finish.types[start] == 2) ++woodColumns;
        }
        PHOrbEvaluation phase{};
        Check(heartFour && woodColumns && lightColumns == options.goals.items[0].count &&
            PHOrbEvaluate(finish,options.goals,phase) && phase.goalsMet && phase.heartFours == 1 &&
            phase.goalHits[0] == lightColumns && phase.firstWaveCombos == groups.size() &&
            (groups.size() == 4 || groups.size() == 5), "all six release colors retain the light columns and heart four");
    }

    PHOrbRoute drag{};
    drag.count = route.count; drag.diagonal = route.diagonal;
    std::copy_n(route.cells,route.count,drag.cells);
    uint32_t damage = 0; uint8_t contacts = 0;
    Check(PHOrbRemainingThornBudget(&board,&drag,0,&options.thorns,&damage,&contacts) &&
        contacts == expectedContacts && damage == expectedContacts * PHOrbThornDamage(4,options.thorns.maximumHP),
        "holding a thorn costs nothing and each displaced thorn charges the recorded HP budget");
    if (expectedContacts) {
        auto lethal = options; lethal.thorns.hp = damage;
        Check(PHOrbEvaluateMultiFishing(board,route,lethal,nullptr,checked) && !checked.hazardsSafe,
            "a successful heart-four replay cannot borrow healing to survive a lethal contact");
    }
    return route;
}

// Neither the drag start nor any move is seeded. The two captures lack the
// Combo adjustment, so use the same synthetic +2 as the Session fixtures.
static void CheckColumnFishingSearch(const char *name, const PHOrbBoard &board, PHOrbSolveOptions options,
    const PHOrbTimedFishingTiming &timing, unsigned color, unsigned takes) {
    auto &goals = options.goals;
    goals.items[goals.count++] = {PHOrbGoalCombo,0,4,0};
    goals.comboFirstWave = true;
    std::atomic_bool cancel{false};
    PHOrbMultiFishingResult result{};
    const auto status = PHOrbSolveMultiFishing(board,options,nullptr,timing,PHOrbMultiFishingMaxExchanges,
        cancel,result,PHOrbMultiFishingMaxGeometryExtra);
    const auto &route = result.route;
    std::printf("Column fishing %s status=%u takes=%u steps=%u frames=%u available=%u budgetMS=%u ms=%u guide=%u checks=%u "
        "wait=%u firstLeave=%u returnMoves=%u\n",
        name,unsigned(status),unsigned(route.exchangeCount),route.count ? route.count - 1u : 0u,
        result.reservation.requiredFrames,timing.remainingFrames,options.milliseconds,result.elapsedMS,
        result.columnGuideCandidates,result.columnGuideChecks,result.reservation.takeWaitFrames,
        unsigned(route.exchanges[0].leave),route.exchangeCount > 1 ? unsigned(route.exchanges[1].entry - route.exchanges[0].exit) : 0u);
    PHOrbBoard finish{};
    PHOrbEvaluation checked{};
    const bool solved = status == PHOrbSolveStatus::Solved && route.count >= 2 && !board.fixedStart &&
        route.exchangeCount == takes && route.plan.take[color] == takes && PHOrbSameSolveGoals(route.plan.goals,goals) &&
        result.reservation.fits && result.reservation.requiredFrames < timing.remainingFrames &&
        PHOrbReplayMultiFishing(board,route,route.count - 1,finish) &&
        PHOrbEvaluateMultiFishing(board,route,options,nullptr,checked) && checked.goalsMet && checked.hazardsSafe;
    Check(solved && options.milliseconds == 800 && result.columnGuideCandidates && result.columnGuideChecks &&
        result.evaluated == result.evaluationCalls + result.evaluationCacheHits,
        "a free-start exchange search reaches the four and isolated columns within the original clock and budget");
    if (!solved) return;

    finish.spinnerMask = finish.spinnerColors = 0;
    for (unsigned phase = 0; phase < PHOrbBasicTypes; ++phase) {
        finish.types[route.fishCell] = uint8_t(phase);
        std::vector<ColorOracleGroup> groups;
        const auto oracle = ColorOracle(finish,&groups);
        unsigned columns[PHOrbBasicTypes] = {}, fours = 0;
        for (const auto &group : groups) {
            if (!group.first) continue;
            const auto &cells = group.cells;
            const bool horizontal = cells.front() / finish.width == cells.back() / finish.width;
            const bool vertical = std::all_of(cells.begin(),cells.end(),[&](unsigned cell) {
                return cell % finish.width == cells.front() % finish.width;
            });
            if (vertical && cells.size() == finish.height) ++columns[group.color];
            if (group.color == color && (horizontal || vertical) && cells.size() == 4) ++fours;
        }
        Check(fours && oracle.firstCombos >= 4,"every exit color retains a straight four and four first-wave groups");
        for (unsigned g = 0; g < goals.count; ++g) {
            const auto &goal = goals.items[g];
            if (goal.kind == PHOrbGoalPureColumn)
                Check(columns[__builtin_ctz(goal.colors)] >= goal.count,"every required column is a separate first-wave group");
        }
    }
}

static void RecordedLowHeartFishingTests() {
    auto recipe = PHOrbOptionsForQuality(PHOrbSearchQuality::Thorough);
    recipe.diagonal = recipe.allowThornFishing = true;
    recipe.goals.count = 3;
    recipe.goals.items[0] = {PHOrbGoalPureColumn,8,2,0};
    recipe.goals.items[1] = {PHOrbGoalPureColumn,4,1,0};
    recipe.goals.items[2] = {PHOrbGoalFour,32,1,0};

    const auto small = RecordedLowHeartG52();
    auto one = recipe;
    one.fishCell = 9; one.thorns = {110135,220270,0,true};
    one.thornComboPriority = one.allowThornsWithHeartMatch = one.allowPoisonWithHeartFour = true;
    const auto single = CheckLowHeartPath(small,one,
        {6,12,13,9,8,7,3,4,8,2,1,6,10,11,12,6,5,11,7,6,0,5,11,17,12,13,7,6,12,8,14,13,19}, {3},0);
    const PHOrbTimedFishingTiming adjusted{390,2,6,12,30,PHOrbFishingMinimumCountdown};
    const auto budget = PHOrbReserveMultiFishing(small,single,adjusted);
    Check(budget.fits && budget.requiredFrames == 245 && budget.takeWaitFrames == 157,
        "G52 takes one heart in 32 steps within the captured first-swap-adjusted 390 frames");
    auto strict = one; strict.goals.minimumFirstWaveCombos = 6;
    auto needsSix = single; needsSix.plan.goals = strict.goals;
    PHOrbEvaluation checked{};
    Check(PHOrbEvaluateMultiFishing(small,needsSix,strict,nullptr,checked) && !checked.goalsMet,
        "G52 with a synthetic six-first-wave requirement still needs independently proven Combo credit");

    const auto large = RecordedLowHeartG95();
    auto two = recipe;
    two.fishCell = 25; two.thorns = {327207,660810,0,true};
    const auto complete = CheckLowHeartPath(large,two,
        {29,28,22,15,20,25,19,26,25,24,19,13,6,7,14,21,16,11,10,9,16,15,14,9,8,1,0,7,8}, {5,8},2);
    // G95 captured the raw counter only. The 30-frame debit is hypothetical.
    auto raw = adjusted; raw.remainingFrames = 420;
    const auto full = PHOrbReserveMultiFishing(large,complete,raw);
    Check(full.fits && full.requiredFrames == 334 && full.waitFramesByTake[1] == 91 &&
        PHOrbReserveMultiFishing(large,complete,adjusted).fits,
        "G95 can take a step away from the spinner and return for a second heart within 390 frames");
    auto attack = two;
    attack.goals = Goals(PHOrbGoalPureColumn,8);
    attack.goals.items[attack.goals.count++] = {PHOrbGoalFour,32,1,0};
    const auto fallback = CheckLowHeartPath(large,attack,
        {29,28,22,15,20,26,21,16,11,10,15,16,9,14,8,15,20,25,26,25,19,14}, {17,19},1);
    const auto shorter = PHOrbReserveMultiFishing(large,fallback,adjusted);
    Check(shorter.fits && shorter.requiredFrames == 320 && shorter.takeWaitFrames == 248,
        "G95 leader-attack fallback keeps two real heart takes and a heart four in 21 steps");

    CheckColumnFishingSearch("G52",small,one,adjusted,5,1);
    CheckColumnFishingSearch("G95",large,two,raw,5,2);
    CheckColumnFishingSearch("G95-debit",large,two,adjusted,5,2);
    auto tight = adjusted; tight.remainingFrames = 324;
    Check(PHOrbFishingStepLimitForWait(2,full.takeWaitFrames,tight,two.steps) == 22 &&
        !PHOrbFishingBudget(23,2,full.takeWaitFrames,tight).fits && !PHOrbReserveMultiFishing(large,complete,tight).fits,
        "a larger hypothetical G95 debit limits the full recipe to 22 moves with a wood donor");
    CheckColumnFishingSearch("G95-attack",large,attack,tight,5,2);

    // Swap light/heart for dark/fire and remove thorns so healing is optional.
    auto recolored = small;
    for (unsigned i = 0; i < recolored.width * recolored.height; ++i) {
        if (recolored.types[i] == 3) recolored.types[i] = 4;
        if (recolored.types[i] == 5) recolored.types[i] = 0;
        recolored.flags[i] = recolored.thornDamage[i] = 0;
    }
    auto fire = recipe;
    fire.fishCell = one.fishCell;
    fire.goals.items[0].colors = 16;
    fire.goals.items[2].colors = 1;
    CheckColumnFishingSearch("fire-dark",recolored,fire,adjusted,0,1);
}
