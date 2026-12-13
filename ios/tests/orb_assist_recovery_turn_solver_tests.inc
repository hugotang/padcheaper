#include "orb_magnard_assist_fixture.h"

static void MagnardB5RecoveryAttackTests() {
    // 0.5.78, dungeon 7833-1, B5 / Auto turn 11. Both spinners start on water.
    auto board = Board(6,5,1);
    const uint8_t types[] = {1,5,0,1,1,1, 1,1,5,5,5,0, 1,1,0,1,0,1, 1,5,0,0,5,0, 5,1,1,1,0,1};
    std::copy_n(types,30,board.types);
    board.minErase = 3;
    board.spinnerMask = UINT64_C(536870913);
    board.spinnerColors = 50;
    for (unsigned i = 0; i < 30; ++i)
        if (UINT32_C(189700282) & (UINT32_C(1) << i)) board.enhancement[i] = UINT32_C(1031127695);
    auto options = PHOrbOptionsForQuality(PHOrbSearchQuality::Thorough);
    options.diagonal = options.thornComboPriority = options.allowThornsWithHeartMatch = options.allowPoisonWithHeartFour = true;
    options.goals = {4, {{PHOrbGoalMatch,1,1,3}, {PHOrbGoalMatch,2,1,3},
        {PHOrbGoalFour,32,1,0}, {PHOrbGoalL,10,1,0}}, true, true, false, 0};
    options.healing = {6381,12048.1875,115533};
    options.attack.minimal = true;
    options.attack.four[1] = 1; // Fixture weight. 0.5.78 did not retain per-colour weights here.
    const uint8_t cells[] = {22,21,14,7,8,9,14,20,13,8,14,21, 22,17,23,28,22,21};
    PHOrbRoute reference{};
    reference.diagonal = true;
    std::copy(std::begin(cells),std::end(cells),reference.cells);
    for (unsigned length : {11u,17u}) {
        // The first eleven exchanges were observed. The six-exchange suffix
        // was constructed independently, and is never passed to the search.
        reference.count = uint8_t(length + 1);
        PHOrbEvaluation worst{};
        uint32_t damage = 0; uint8_t contacts = 0;
        Check(PHOrbEvaluateRoute(board,reference,options,worst,damage,contacts) && worst.goalsMet && worst.hazardsSafe &&
            !damage && !contacts && !worst.poisonErased && worst.goalHits[3] && worst.heartFours &&
            worst.firstWaveColors == 35 && worst.firstWaveCombos == 6 && worst.healingProgress == 33885 &&
            worst.attackFourColors == (length == 17 ? 2 : 0),
            "B5's longer drag adds a guaranteed independent water four at the same healing and hazard cost");
        PHOrbBoard released{};
        Check(PHOrbReplay(&board,&reference,length,&released),"the B5 route replays from its recorded starting board");
        for (unsigned phase = 0; phase < PHOrbSpinnerVariants(&board); ++phase) {
            auto settled = released;
            for (unsigned i = 0; i < 30; ++i) settled.types[i] = PHOrbSpinnerType(&released,i,phase);
            settled.spinnerMask = settled.spinnerColors = 0;
            PHOrbEvaluation single{};
            bool waterFour = length == 17 || settled.types[0] == 1;
            Check(PHOrbEvaluateWithOptions(settled,options,single) && single.goalsMet && single.hazardsSafe &&
                single.heartFours && single.firstWaveCombos == 6 && single.healingProgress == 33885 &&
                bool(single.firstWaveFourColors & 2) == waterFour && bool(single.attackFourColors & 2) == waterFour,
                "the recorded release only has a water four in water phase; the extension has it in all three");
        }
    }
    // Require an independently discovered route at the original search budget.
    // Also isolate the attack tie-break with a target exactly covered by the witness.
    Check(options.steps == 48 && options.beam == 512 && options.milliseconds == 800,
        "B5 search acceptance uses the captured Thorough limits");
    std::atomic_bool cancel{false};
    for (unsigned missingHP : {115533u,33885u}) {
        options.healing.target = missingHP;
        PHOrbRoute found{};
        const auto status = PHOrbSolve(board,options,cancel,found);
        PHOrbEvaluation value{};
        uint32_t damage = 0; uint8_t contacts = 0;
        const bool replayed = status == PHOrbSolveStatus::Solved && PHOrbEvaluateRoute(board,found,options,value,damage,contacts);
        std::printf("Magnard B5 recovery search: {\"missingHP\":%u,\"budgetMS\":%u,\"elapsedMS\":%u,\"replayed\":%s,"
            "\"healing\":%u,\"waterFour\":%s,\"firstWaveCombos\":%u,\"path\":[", missingHP,options.milliseconds,found.elapsedMS,
            replayed ? "true" : "false",value.healingProgress,(value.attackFourColors & 2) ? "true" : "false",unsigned(value.firstWaveCombos));
        for (unsigned i=0; i<found.count; ++i) std::printf("%s%u",i ? "," : "",unsigned(found.cells[i]));
        std::puts("]}");
        Check(replayed &&
            value.goalsMet && value.hazardsSafe && !damage && !contacts && !value.poisonErased &&
            value.healingProgress >= 33885 && (value.healingProgress > 33885 || (value.attackFourColors & 2)),
            "actual B5 search matches the water-four witness or improves strictly higher-priority healing");
    }
}

static void AssistRecoveryTurnSolverTests() {
    PHOrbSnapshot turn{};
    turn.automation.valid=turn.automation.hpKnown=true;
    turn.automation.hp=600; turn.automation.maximumHP=1000;
    turn.enemyTurn.known=true; turn.enemyTurn.enemies=2;
    turn.enemyTurn.damageUpper=900; turn.enemyTurn.pendingDamage=99;
    turn.enemyTurn.oneHeartHealLower=UINT32_MAX;
    Check(PHOrbCanTakeEnemyTurn(&turn,true) && !PHOrbCanTakeEnemyTurn(&turn,false),
        "a guaranteed heart group is capped to maximum HP before outstanding and combined enemy damage");
    ++turn.enemyTurn.pendingDamage;
    Check(!PHOrbCanTakeEnemyTurn(&turn,true),"a full heal cannot survive exact capped lethal damage");
    turn.enemyTurn.pendingDamage=600; turn.enemyTurn.damageUpper=0;
    Check(!PHOrbCanTakeEnemyTurn(&turn,true),"unsettled damage that is already lethal cannot borrow future hearts");
    // Explicit release layouts verify overlap: the same water L satisfies the
    // water attack, while a light L still needs a separate water match.
    for (unsigned light = 0; light < 2; ++light) {
        auto board = Board(6,5,1);
        for (unsigned i = 0; i < 30; ++i) board.types[i] = uint8_t(2 + (i % 6 + i / 6) % 3);
        for (unsigned i : {0u,6u,12u,13u,14u}) board.types[i] = uint8_t(light ? 3 : 1);
        board.types[1] = board.types[7] = board.types[8] = board.types[15] = board.types[18] = 2;
        for (unsigned i : {21u,22u,23u}) board.types[i] = 0;
        for (unsigned i : {24u,25u,26u,27u}) board.types[i] = 5;
        if (light) for (unsigned i : {3u,4u,5u}) board.types[i] = 1;
        PHOrbGoalSet goals{}; goals.count = 4; goals.bonusFirstWave = true;
        goals.items[0] = {PHOrbGoalMatch,1,1,3}; goals.items[1] = {PHOrbGoalMatch,2,1,3};
        goals.items[2] = {PHOrbGoalL,10,1,0}; goals.items[3] = {PHOrbGoalFour,32,1,0};
        PHOrbEvaluation result{};
        Check(PHOrbEvaluate(board,goals,result) && result.goalsMet && result.hazardsSafe,
            "water L+fire or light L+fire+water can also carry an independent heart four");
        if (light) {
            board.types[4] = 2;
            Check(PHOrbEvaluate(board,goals,result) && !result.goalsMet,
                "light L and fire alone cannot satisfy the missing water leader condition");
        }
    }
    auto captured = Board(6,5,1); SetMagnardAssistLayout(&captured);
    PHOrbAssistRecoveryState evidence{}; SetMagnardAssistProof(&evidence);
    auto options = PHOrbOptionsForQuality(PHOrbSearchQuality::Thorough);
    options.goals = evidence.leaderGoals; options.goals.bonusFirstWave = true;
    options.goals.items[options.goals.count++] = {PHOrbGoalL,10,1,0};
    options.fishCell = 0;
    const auto inventory = PHOrbPlanMultiFishing(captured,options,&evidence,6);
    Check(inventory.valid && inventory.count && !inventory.goalLimit,
        "recorded two-spinner board has bounded recovery allocations without the former column and attack fours");
    // Exercise the actual captured board, with its diagonal/poison setting,
    // for both HP policies. Native capture and planner tests establish these
    // goals separately. These paths do not establish device timing or healing.
    options.fishCell = -1; options.diagonal = true;
    options.allowPoisonWithHeartFour = true;
    std::atomic_bool cancel{false};
    for (unsigned injured = 0; injured < 2; ++injured) {
        auto request = options;
        if (injured) request.goals.items[request.goals.count++] = {PHOrbGoalFour,32,1,0};
        PHOrbRoute route{};
        const auto status = PHOrbSolve(captured,request,cancel,route);
        PHOrbEvaluation evaluation{}; uint32_t damage = 0; uint8_t contacts = 0;
        const bool replay = route.count && PHOrbEvaluateRoute(captured,route,request,evaluation,damage,contacts);
        Check(status == PHOrbSolveStatus::Solved && replay && evaluation.goalsMet && evaluation.hazardsSafe &&
            !damage && !contacts && (!injured || evaluation.heartFours),
            "captured assist-void board solves both full-HP and injured first-removal recovery recipes");
        std::printf("Assist recovery acceptance: {\"injured\":%s,\"budgetMS\":%u,\"elapsedMS\":%u,\"status\":%u,\"replayed\":%s,\"goalsMet\":%s,\"hazardsSafe\":%s,\"firstColors\":%u,\"heartFours\":%u,\"path\":[",
            injured ? "true" : "false",request.milliseconds,route.elapsedMS,unsigned(status),
            replay ? "true" : "false",evaluation.goalsMet ? "true" : "false",evaluation.hazardsSafe ? "true" : "false",
            unsigned(evaluation.firstWaveColors),unsigned(evaluation.heartFours));
        for (unsigned i = 0; i < route.count; ++i) std::printf("%s%u",i ? "," : "",unsigned(route.cells[i]));
        std::puts("]}");
    }
    MagnardB5RecoveryAttackTests();
}
