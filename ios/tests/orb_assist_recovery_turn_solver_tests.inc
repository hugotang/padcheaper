#include "orb_magnard_assist_fixture.h"

static void AssistRecoveryTurnSolverTests() {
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
}
