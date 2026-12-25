#include "PHOrbSolver.h"
#include "PHOrbInventory.h"
#include "PHOrbAttackQuality.h"
#include "PHOrbTimedFishing.h"
#include "PHOrbAssistFishing.h"
#include "PHOrbMultiFishing.h"
#include "PHOrbFishingTiming.h"
#include "PHOrbSearchAttempt.h"
#include "PHEnemyActions.h"
#include "PHEnemySelector.h"
#include "PHEnemyDispatch.h"
#include "PHEnemyDamage.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <numeric>
#include <random>
#include <set>
#include <thread>
#include <vector>

static unsigned failures;
static void Check(bool ok, const char *message) { if (!ok) { std::fprintf(stderr, "FAIL: %s\n", message); ++failures; } }

// Independent oracle: scan complete runs, union marked neighbors, then rebuild
// each column from its survivors. It does not call the production evaluator.
static std::pair<unsigned, unsigned> Oracle(const PHOrbBoard &board, bool firstOnly = false) {
    const unsigned w = board.width, h = board.height, n = w * h;
    std::vector<int> cells(board.types, board.types + n);
    unsigned combos = 0, erased = 0;
    for (;;) {
        std::set<unsigned> marked;
        for (unsigned axis = 0; axis < 2; ++axis) {
            unsigned lines = axis ? w : h, length = axis ? h : w;
            for (unsigned line = 0; line < lines; ++line) {
                auto index = [&](unsigned p) { return axis ? p * w + line : line * w + p; };
                for (unsigned start = 0; start < length;) {
                    unsigned end = start + 1;
                    while (end < length && cells[index(start)] == cells[index(end)]) ++end;
                    if (cells[index(start)] >= 0 && end - start >= 3)
                        for (unsigned p = start; p < end; ++p) marked.insert(index(p));
                    start = end;
                }
            }
        }
        if (marked.empty()) return {combos, erased};
        std::vector<unsigned> parent(n); std::iota(parent.begin(), parent.end(), 0);
        auto root = [&](unsigned a) { while (parent[a] != a) a = parent[a]; return a; };
        for (unsigned a : marked) for (unsigned b : marked) {
            if (a < b && cells[a] == cells[b] &&
                ((a / w == b / w && b - a == 1) || b - a == w)) parent[root(b)] = root(a);
        }
        std::set<unsigned> groups;
        for (unsigned i : marked) { groups.insert(root(i)); cells[i] = -1; }
        combos += unsigned(groups.size()); erased += unsigned(marked.size());
        if (firstOnly) return {combos, erased};
        for (unsigned column = 0; column < w; ++column) {
            std::vector<int> survivors;
            for (unsigned row = 0; row < h; ++row) if (cells[row * w + column] >= 0) survivors.push_back(cells[row * w + column]);
            survivors.insert(survivors.begin(), h - survivors.size(), -1);
            for (unsigned row = 0; row < h; ++row) cells[row * w + column] = survivors[row];
        }
    }
}

static PHOrbBoard Board(unsigned width, unsigned height, unsigned seed) {
    PHOrbBoard board{}; board.width = uint8_t(width); board.height = uint8_t(height);
    std::mt19937 random(seed);
    for (unsigned i = 0; i < width * height; ++i) {
        board.types[i] = uint8_t(random() % 6); board.tokens[i] = i + 1;
        board.x[i] = int16_t(50 + i % width * 100); board.y[i] = int16_t(300 + i / width * 100);
    }
    return board;
}

static PHOrbBoard ShapeBoard(unsigned width, unsigned height, const std::vector<unsigned> &positions) {
    auto board = Board(width, height, 1);
    // Background never contains the red/heart fixture colors or an initial run.
    for (unsigned i = 0; i < width * height; ++i) board.types[i] = uint8_t(1 + (i % width + 2 * (i / width)) % 4);
    for (unsigned i : positions) board.types[i] = 0;
    return board;
}
static PHOrbGoalSet Goals(PHOrbGoalKind kind, unsigned colors = 1, unsigned count = 1, unsigned length = 0) {
    PHOrbGoalSet goals{}; goals.count = 1;
    goals.items[0] = {uint8_t(kind), uint8_t(colors), uint8_t(count), uint8_t(length)}; return goals;
}
static void ShapeTests() {
    PHOrbEvaluation result{};
    for (const auto &positions : std::vector<std::vector<unsigned>>{
        {0,6,12,13,14}, {2,8,12,13,14}, {0,1,2,6,12}, {0,1,2,8,14}}) {
        auto board = ShapeBoard(6,5,positions);
        Check(PHOrbEvaluate(board, Goals(PHOrbGoalL), result) && result.goalsMet && result.goalHits[0] == 1,
              "each geometrically distinct L rotation is recognized");
        Check(PHOrbEvaluate(board, Goals(PHOrbGoalT), result) && !result.goalsMet, "an L is not a T");
    }
    for (const auto &positions : std::vector<std::vector<unsigned>>{
        {0,1,2,7,13}, {1,7,12,13,14}, {0,6,7,8,12}, {2,6,7,8,14}}) {
        Check(PHOrbEvaluate(ShapeBoard(6,5,positions), Goals(PHOrbGoalT), result) && result.goalsMet,
              "all T rotations, including sideways shapes, are recognized");
    }
    auto cross = ShapeBoard(6,5,{1,6,7,8,13});
    Check(PHOrbEvaluate(cross, Goals(PHOrbGoalCross), result) && result.goalsMet, "isolated cross is recognized");
    Check(PHOrbEvaluate(cross, Goals(PHOrbGoalT), result) && !result.goalsMet, "cross and T are different requirements");
    cross.types[19] = 0;
    Check(PHOrbEvaluate(cross, Goals(PHOrbGoalCross), result) && !result.goalsMet, "a connected sixth orb invalidates a five-orb cross");
    auto innerNeighbor = ShapeBoard(6,5,{0,6,12,13,14,7});
    Check(PHOrbEvaluate(innerNeighbor, Goals(PHOrbGoalL), result) && result.goalsMet,
          "an unmatched same-color neighbor inside the L is not removed and does not void it (PAD 0x1005F7954)");
    const std::vector<unsigned> squareCells{0,1,2,6,7,8,12,13,14};
    auto square = ShapeBoard(6,5,squareCells);
    Check(PHOrbEvaluate(square, Goals(PHOrbGoalSquare), result) && result.goalsMet, "isolated 3x3 square is recognized");
    square.types[3] = square.types[9] = square.types[15] = 0;
    Check(PHOrbEvaluate(square, Goals(PHOrbGoalSquare), result) && !result.goalsMet,
          "3x4 rectangle cannot masquerade as a square by containing a 3x3 subregion");
    auto largeSquare = ShapeBoard(7,6,{25,26,27,32,33,34,39,40,41});
    Check(PHOrbEvaluate(largeSquare, Goals(PHOrbGoalSquare), result) && result.goalsMet,
          "shape masks include the 42nd cell and do not truncate at 32 bits");
    for (auto dimensions : {std::pair<unsigned, unsigned>{6,5}, {7,6}, {5,4}}) {
        unsigned w = dimensions.first, h = dimensions.second;
        std::vector<unsigned> row, column;
        for (unsigned x = 0; x < w; ++x) row.push_back((h - 1) * w + x);
        for (unsigned y = 0; y < h; ++y) column.push_back(y * w + w - 1);
        Check(PHOrbEvaluate(ShapeBoard(w,h,row), Goals(PHOrbGoalRow), result) && result.goalsMet,
              "row means actual board width on every supported geometry");
        row.pop_back();
        Check(PHOrbEvaluate(ShapeBoard(w,h,row), Goals(PHOrbGoalRow), result) && !result.goalsMet,
              "an almost-full row does not meet the goal");
        Check(PHOrbEvaluate(ShapeBoard(w,h,column), Goals(PHOrbGoalColumn), result) && result.goalsMet,
              "column means actual board height, including the smaller board");
        column.pop_back();
        Check(PHOrbEvaluate(ShapeBoard(w,h,column), Goals(PHOrbGoalColumn), result) && !result.goalsMet,
              "an almost-full column does not meet the goal");
    }
    Check(PHOrbEvaluate(ShapeBoard(6,5,{0,1,2,3}), Goals(PHOrbGoalFour), result) && result.goalsMet,
          "four consecutive isolated orbs meet the four-match goal");
    Check(PHOrbEvaluate(ShapeBoard(6,5,{0,1,6,7}), Goals(PHOrbGoalFour), result) && !result.goalsMet,
          "2x2 of the right color is not a match");
    Check(PHOrbEvaluate(ShapeBoard(6,5,{0,1,2,3,4}), Goals(PHOrbGoalFour), result) && !result.goalsMet,
          "a five-orb line is not an exact four-match");
    auto columns = ShapeBoard(6,5,{0,6,12,18,24,4,10,16,22,28});
    Check(PHOrbEvaluate(columns, Goals(PHOrbGoalColumn,1,2), result) && result.goalsMet, "two separate columns count as two groups");
    columns.types[1] = columns.types[2] = columns.types[3] = 0;
    Check(PHOrbEvaluate(columns, Goals(PHOrbGoalColumn,1,2), result) && !result.goalsMet && result.goalHits[0] == 1,
          "two columns joined into one combo cannot satisfy two separate groups");
    Check(PHOrbEvaluate(columns, Goals(PHOrbGoalPureColumn), result) && result.goalHits[0] == 0,
          "a bridge joining two columns prevents either from counting as an independent column");

    auto together = ShapeBoard(7,6,{0,7,14,15,16});
    for (unsigned i : {5u,11u,12u,13u,19u}) together.types[i] = 5;
    auto combined = Goals(PHOrbGoalL);
    combined.items[combined.count++] = {PHOrbGoalCross, 32, 1, 0};
    combined.items[combined.count++] = {PHOrbGoalColors, 33, 2, 0};
    combined.items[combined.count++] = {PHOrbGoalCombo, 0, 2, 0};
    Check(PHOrbEvaluate(together, combined, result) && result.goalsMet && result.matchedGoals == 4,
          "different shapes, colors and combo threshold form a conjunction");
    auto oracle = Oracle(together);
    Check(result.combos == oracle.first && result.erased == oracle.second, "adding goals preserves independent cascade scoring");
    combined.items[1].colors = 2;
    Check(PHOrbEvaluate(together, combined, result) && !result.goalsMet, "the same geometry in the wrong color is not accepted");

    std::atomic_bool cancel{false}; PHOrbRoute route{};
    auto options = PHOrbOptionsForQuality(PHOrbSearchQuality::Balanced);
    options.steps = 1; options.milliseconds = 1000; options.goals = Goals(PHOrbGoalSquare);
    auto nearSquare = ShapeBoard(6,5,squareCells); std::swap(nearSquare.types[8], nearSquare.types[9]);
    Check(PHOrbSolve(nearSquare, options, cancel, route) == PHOrbSolveStatus::Solved && route.goalsMet && route.count == 2,
          "one legal adjacent swap completes a near-square and is favored over unmet routes");
    auto insufficient = ShapeBoard(6,5,{0,1,2,6,7,8,12,13});
    Check(PHOrbSolve(insufficient, options, cancel, route) == PHOrbSolveStatus::InsufficientOrbs && route.count == 0,
          "inventory failure yields no executable route, without relying on skyfall");
    auto conflict = ShapeBoard(6,5,squareCells);
    options.goals.items[options.goals.count++] = {PHOrbGoalL, 1, 1, 0};
    Check(PHOrbSolve(conflict, options, cancel, route) == PHOrbSolveStatus::InsufficientOrbs && !route.count && !route.evaluated,
          "nine red orbs cannot supply independent red square and L groups; reject before search");
    // Enough inventory is not a route proof: this fixed one-step window
    // cannot rearrange the five extra red orbs into an L.
    for (unsigned i : {17u,19u,21u,24u,26u}) conflict.types[i] = 0;
    conflict.tapeMask = ((UINT64_C(1) << 30) - 1) & ~((UINT64_C(1) << 4) | (UINT64_C(1) << 5));
    for (unsigned i = 0; i < 30; ++i)
        if (conflict.tapeMask & (UINT64_C(1) << i)) conflict.flags[i] |= PHOrbFlagTape;
    conflict.fixedStart = 5;
    Check(PHOrbSolve(conflict, options, cancel, route) == PHOrbSolveStatus::GoalsUnmet && !route.goalsMet &&
          route.count == 2 && route.matchedGoals < route.goalCount,
          "sufficient inventory with a blocked rearrangement yields an explicitly unmet preview");
    PHOrbBoard replay{};
    Check(PHOrbReplay(&conflict, &route, route.count - 1, &replay), "an unmet route remains usable for explanatory preview only");
}

#include "orb_fixed_board_solver_tests.inc"
#include "orb_first_solution_tests.inc"
#include "orb_unmatchable_solver_tests.inc"
#include "orb_effect_solver_tests.inc"
#include "orb_inventory_solver_tests.inc"
#include "orb_timed_fishing_tests.inc"
#include "orb_assist_fishing_tests.inc"
#include "orb_assist_recovery_turn_solver_tests.inc"
#include "orb_multi_fishing_tests.inc"
#include "orb_fishing_geometry_tests.inc"
#include "orb_thorn_fishing_tests.inc"
#include "orb_monochrome_template_tests.inc"
#include "orb_recorded_separator_tests.inc"
#include "orb_small_pair_fishing_tests.inc"
#include "orb_fishing_time_bound_tests.inc"
#include "orb_enemy_combo_solver_tests.inc"
#include "orb_four_combo_solver_tests.inc"
#include "orb_four_heart_solver_tests.inc"
#include "orb_shape_solver_tests.inc"
#include "orb_exact_solver_tests.inc"
#include "orb_cascade_shape_tests.inc"
#include "orb_pure_column_tests.inc"
#include "orb_thorn_solver_tests.inc"
#include "orb_t_boundary_solver_tests.inc"
#include "orb_alternate_shape_solver_tests.inc"
#include "orb_square_recovery_tests.inc"
#include "orb_search_recovery_tests.inc"
#include "orb_color_solver_tests.inc"
#include "orb_color_spinner_solver_tests.inc"
#include "orb_reported_color_spinner_tests.inc"
#include "orb_native_rule_matrix_tests.inc"
#include "orb_recorded_thorn_solver_tests.inc"
#include "orb_recorded_spinner_solver_tests.inc"
#include "orb_stage_spinner_tests.inc"
#include "orb_shape_space_tests.inc"
#include "orb_assist_solver_tests.inc"
#include "orb_poison_solver_tests.inc"
#include "orb_diagonal_solver_tests.inc"
#include "orb_multiplayer_model_tests.inc"
#include "orb_session_state_model_tests.inc"
#include "orb_eight_solver_tests.inc"
#include "enemy_action_model_tests.inc"
#include "enemy_selector_model_tests.inc"
#include "enemy_dispatch_model_tests.inc"
#include "enemy_damage_model_tests.inc"
#include "enemy_threat_model_tests.inc"

#include "orb_coral_b5_solver_tests.inc"
#include "orb_coral_b15_solver_tests.inc"

static void SolverBugFixTests() {
    std::atomic_bool cancel{false};

    // 1. Single-take fishing must never move a PHOrbFlagLocked orb into fishCell
    // (on entry or exit), keeping PHOrbSolve and PHOrbEvaluateRoute consistent.
    {
        auto board = ShapeBoard(6, 5, {});
        board.spinnerMask = UINT64_C(1) << 7; board.spinnerColors = 63;
        board.types[7] = 1;
        board.flags[6] = PHOrbFlagLocked;
        PHOrbBoard replay{};
        PHOrbRoute enterLocked{}; enterLocked.count = 2; enterLocked.fishing = true;
        enterLocked.fishCell = 7; enterLocked.fishColor = 0;
        enterLocked.cells[0] = 6; enterLocked.cells[1] = 7;
        Check(!PHOrbReplay(&board, &enterLocked, 1, &replay),
            "PHOrbReplay rejects entering fishCell while holding a locked orb");

        PHOrbRoute exitToLocked{}; exitToLocked.count = 3; exitToLocked.fishing = true;
        exitToLocked.fishCell = 7; exitToLocked.fishColor = 0;
        exitToLocked.cells[0] = 1; exitToLocked.cells[1] = 7; exitToLocked.cells[2] = 6;
        Check(!PHOrbReplay(&board, &exitToLocked, 2, &replay),
            "PHOrbReplay rejects exiting fishCell into a locked orb");

        // Force start at locked cell 6: solver must not fish through cell 7.
        auto forced = board; forced.fixedStart = 7;
        forced.types[0] = forced.types[1] = 0; // Only 2 fire fixed orbs; fishing would reach 3.
        PHOrbSolveOptions opts; opts.steps = 6; opts.beam = 64; opts.milliseconds = 200;
        opts.fishCell = 7; opts.fishColor = 0;
        opts.goals = Goals(PHOrbGoalMatch, 1, 1, 3);
        PHOrbRoute route{};
        const auto forcedStatus = PHOrbSolve(forced, opts, cancel, route);
        Check(!route.fishing && forcedStatus != PHOrbSolveStatus::Solved,
            "PHOrbSolve never enters fishCell with a locked held orb even under fixedStart");

        // Unrestricted start with locked neighbor 6: solver fishes using unlocked orbs
        // and PHOrbEvaluateRoute agrees with PHOrbSolve without locking fishCell.
        auto freeBoard = board;
        freeBoard.types[2] = freeBoard.types[3] = 0;
        route = {};
        const auto freeStatus = PHOrbSolve(freeBoard, opts, cancel, route);
        PHOrbEvaluation eval{}; uint32_t thornDmg = 0; uint8_t thornHits = 0;
        Check(freeStatus == PHOrbSolveStatus::Solved && route.fishing &&
            PHOrbReplay(&freeBoard, &route, route.count - 1, &replay) &&
            !(replay.flags[7] & PHOrbFlagLocked) &&
            PHOrbEvaluateRoute(freeBoard, route, opts, eval, thornDmg, thornHits) &&
            eval.goalsMet == route.goalsMet && eval.combos == route.combos && eval.erased == route.erased,
            "PHOrbSolve fishes around a locked neighbor without freezing fishCell or disagreeing with PHOrbEvaluateRoute");
    }

    // 2. PHOrbPlanFishing validates fixedBoard/activity and applies OneCombo capacity.
    {
        auto board = Board(6, 5, 11);
        board.spinnerMask = UINT64_C(1) << 7; board.spinnerColors = 63;
        PHOrbSolveOptions opts; opts.fishCell = 7;
        opts.fixedBoard.mode = PHOrbFixedBoardMode::OneCombo;
        opts.goals.minimumFirstWaveCombos = 2;
        const auto issue = PHOrbInspectInventory(board, opts);
        const auto plan = PHOrbPlanFishing(board, opts);
        Check(issue.kind == PHOrbInventoryKind::FirstWaveComboCapacity && plan.valid && plan.selectedCount == 0,
            "PHOrbPlanFishing matches PHOrbInspectInventory under OneCombo first-wave combo capacity");

        auto badFixed = opts; badFixed.fixedBoard.firstColors = 64;
        Check(!PHOrbPlanFishing(board, badFixed).valid,
            "PHOrbPlanFishing rejects invalid fixedBoard policies");
        auto badActivity = opts; badActivity.fixedBoard = {}; badActivity.activity.linkLength = 2;
        Check(!PHOrbPlanFishing(board, badActivity).valid,
            "PHOrbPlanFishing rejects invalid activity policies");
    }

    // 3. TimedInventoryPlans never emits no-op take == leave exchanges.
    {
        auto board = ShapeBoard(6, 5, {});
        board.spinnerMask = UINT64_C(1) << 6; board.spinnerColors = 63;
        PHOrbSolveOptions opts; opts.fishCell = 6;
        opts.goals = Goals(PHOrbGoalMatch, 1, 1, 3);
        const auto inv = PHOrbInspectTimedFishing(board, opts, 2);
        bool noopExchange = false;
        for (unsigned p = 0; p < inv.count; ++p)
            for (unsigned e = 0; e < inv.plans[p].count; ++e)
                noopExchange |= inv.plans[p].exchanges[e].take == inv.plans[p].exchanges[e].leave;
        Check(inv.valid && inv.count > 0 && !noopExchange,
            "PHOrbInspectTimedFishing omits no-op take == leave exchanges");
    }

    // 4. noContacts pass still runs when minimal recovery-four search fails to
    // find an unreachable four (targetColors && missingRecoveryFour()).
    {
        auto board = ShapeBoard(6, 5, {});
        // Four fire orbs pinned on separate taped cells: inventory has 4 fire
        // so RecoveryFourGoals creates a target, but no route can connect them.
        for (unsigned cell : {0u, 2u, 4u, 24u}) {
            board.types[cell] = 0; board.flags[cell] = PHOrbFlagTape;
            board.tapeMask |= UINT64_C(1) << cell;
        }
        // Hearts: {7,8,15} (1 step from a match) and thorn at 13 (survivable).
        board.types[7] = board.types[8] = board.types[15] = 5;
        board.flags[13] = PHOrbFlagThorn; board.thornDamage[13] = 5;
        PHOrbSolveOptions opts; opts.steps = 8; opts.beam = 64; opts.milliseconds = 200;
        opts.recoveryPasses = 1;
        opts.allowThornsWithHeartMatch = true;
        opts.thorns = {1000, 1000, 0, true};
        opts.attack.minimal = true; opts.attack.four[0] = 1;
        opts.goals = Goals(PHOrbGoalMatch, 32, 1, 3); opts.goals.firstWaveHearts = true;
        PHOrbRoute route{};
        const auto status = PHOrbSolve(board, opts, cancel, route);
        Check(status == PHOrbSolveStatus::Solved && route.thornContacts == 0 && route.thornDamage == 0,
            "minimal recovery with unachievable attack four still completes zero-thorn route");
    }
}

int main() {
    SolverBugFixTests();
    FirstSolutionTests();
    CoralB5FailureCorpusTests();
    CoralB15PanelFourTests();
    FixedBoardSolverTests();
    UnmatchableSolverTests();
    SessionStateModelTests();
    InventoryDiagnosticTests();
    FishingInventoryTests();
    TimedFishingTests();
    AssistFishingTests();
    MultiFishingTests();
    FishingGeometryTests();
    ThornFishingTests();
    MonochromeTemplateTests();
    RecordedSeparatorTests();
    SmallPairFishingTests();
    FishingTimeBoundTests();
    RecordedFourHeartFishingTests();
    EnemyActionModelTests();
    EnemySelectorModelTests();
    EnemyDispatchModelTests();
    EnemyDamageModelTests();
    EnemyThreatModelTests();
    EnemyComboSolverTests();
    FourComboSolverTests();
    FourFirstWaveGeometryTests();
    FourFiveGroupSolverTests();
    FourRecordedHeartSolverTests();
    MultiplayerModelTests();
    EightSolverTests();
    DiagonalSolverTests();
    ShapeTests();
    TBoundarySolverTests();
    AlternateShapeSolverTests();
    SquareRecoveryTests();
    OrbEffectSolverTests();
    PoisonHeartFourSolverTests();
    ThornSolverTests();
    OrbShapeSolverTests();
    ExactLengthSolverTests();
    CascadeShapeTests();
    PureColumnTests();
    SearchRecoveryTests();
    ColorSolverTests();
    ColorSpinnerSolverTests();
    PairedMinimumMatchSolverTests();
    ReportedColorSpinnerSolverTests();
    NativeRuleMatrixTests();
    RecordedThornSolverTests();
    RecordedSpinnerSolverTests();
    StageSpinnerSolverTests();
    ShapeSpaceTests();
    AssistSolverTests();
    AssistRecoveryTurnSolverTests();
    std::atomic_bool cancel{false}; PHOrbRoute route{};
    for (auto dimensions : {std::pair<unsigned, unsigned>{6,5}, {7,6}, {5,4}}) {
        PHOrbSnapshot snapshot{}; snapshot.board = Board(dimensions.first, dimensions.second, 7);
        snapshot.present = snapshot.valid = snapshot.settled = snapshot.ordinary = snapshot.input.valid = true;
        snapshot.phase = 2;
        Check(PHOrbCanPreview(&snapshot), "all supported dimensions can preview an ordinary single-player board");
        for (unsigned seed = 1; seed <= 8; ++seed) {
            auto board = Board(dimensions.first, dimensions.second, seed);
            const auto original = board;
            Check(PHOrbSolve(board, {12, 64, 1000}, cancel, route) == PHOrbSolveStatus::Solved, "fixed board solves");
            Check(std::memcmp(&board, &original, sizeof(board)) == 0, "solver leaves snapshot immutable");
            PHOrbBoard replay{};
            Check(PHOrbReplay(&board, &route, route.count - 1, &replay), "path contains only adjacent legal cells");
            auto score = Oracle(replay);
            Check(score.first == route.combos && score.second == route.erased, "independent run/union/gravity oracle matches score");
            Check(route.count <= 13 && route.combos <= dimensions.first * dimensions.second / 3, "route and combo bounds");
        }
    }
    for (auto quality : {PHOrbSearchQuality::Fast, PHOrbSearchQuality::Balanced, PHOrbSearchQuality::Thorough}) {
        const auto options = PHOrbOptionsForQuality(quality);
        auto profileBoard = Board(7,6,83);
        PHOrbBoard profileReplay{};
        Check(PHOrbSolve(profileBoard, options, cancel, route) == PHOrbSolveStatus::Solved &&
            route.count <= options.steps + 1 && PHOrbReplay(&profileBoard, &route, route.count - 1, &profileReplay),
            "every shipped quality produces a bounded legal route for the largest board");
        const auto score = Oracle(profileReplay);
        Check(score.first == route.combos && score.second == route.erased, "quality profiles preserve independent combo scoring");
    }
    Check(!PHOrbDimensionsSupported(8,6) && !PHOrbDimensionsSupported(6,6), "unreviewed board geometries remain rejected");
    auto board = Board(6,5,42);
    Check(!PHOrbAdjacent(5,6,6,5) && !PHOrbAdjacent(0,7,6,5), "row wrap and diagonals rejected");
    PHOrbRoute invalid{}; invalid.count = 2; invalid.cells[0] = 5; invalid.cells[1] = 6;
    PHOrbBoard replay{};
    Check(!PHOrbReplay(&board, &invalid, 1, &replay), "replay rejects a malformed solver route");
    auto same = board;
    std::swap(same.tokens[0], same.tokens[1]);
    Check(!PHOrbSameBoard(&board, &same), "same-color token swaps invalidate stale previews");
    same = board; same.flags[0] = 0x40000000;
    Check(!PHOrbBoardValid(&same), "unmodeled flags fail closed");
    same = board; same.flags[0] = PHOrbFlagLocked;
    Check(PHOrbBoardValid(&same) && !PHOrbSameBoard(&same,&board), "locked basic orbs are matchable but not interchangeable with unlocked snapshots");
    same = board; same.types[0] = 10;
    Check(PHOrbSolve(same, {}, cancel, route) == PHOrbSolveStatus::Invalid, "unsupported orb rejected without process exit");
    Check(PHOrbSolve(board, {49, 64, 100}, cancel, route) == PHOrbSolveStatus::Invalid, "depth bounded");
    Check(PHOrbSolve(board, {20, 513, 100}, cancel, route) == PHOrbSolveStatus::Invalid, "beam memory bounded");
    cancel = true;
    Check(PHOrbSolve(board, {}, cancel, route) == PHOrbSolveStatus::Cancelled && route.count == 0, "cancellation returns no executable route");
    cancel = false;
    auto before = std::chrono::steady_clock::now();
    auto status = PHOrbSolve(board, {48, 512, 1}, cancel, route);
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - before).count();
    Check((status == PHOrbSolveStatus::Solved || status == PHOrbSolveStatus::NoRoute) && elapsed < 500, "deadline returns promptly");
    if (status == PHOrbSolveStatus::Solved) Check(PHOrbReplay(&board, &route, route.count - 1, &replay), "partial deadline result remains replayable");
    PHOrbRoute first{}, second{};
    PHOrbSolve(board, {4,32,1000}, cancel, first); PHOrbSolve(board, {4,32,1000}, cancel, second);
    Check(first.count == second.count && !std::memcmp(first.cells, second.cells, first.count) && first.combos == second.combos,
          "sequential solves have no retained board/counter state");
    {
        // Multi-threaded beam expansion: bounds, determinism, accounting, and concurrent lease fallback.
        PHOrbSolveOptions badThreads{}; badThreads.threads = 9;
        Check(PHOrbSolve(board, badThreads, cancel, route) == PHOrbSolveStatus::Invalid,
              "thread limit above cap rejected");

        auto detBoard = Board(6, 5, 77);
        PHOrbSolveOptions opt1{};
        opt1.steps = 16; opt1.beam = 64; opt1.milliseconds = 2500;
        opt1.goals.count = 2;
        opt1.goals.items[0] = {PHOrbGoalL, 63, 1, 0};
        opt1.goals.items[1] = {PHOrbGoalColors, 31, 4, 0};
        opt1.threads = 1;
        PHOrbSolveOptions opt4 = opt1; opt4.threads = 4;
        PHOrbRoute r1{}, r4{};
        const auto s1 = PHOrbSolve(detBoard, opt1, cancel, r1);
        const auto s4 = PHOrbSolve(detBoard, opt4, cancel, r4);
        Check(s1 == s4 && r1.count >= 2 && r1.count == r4.count && !std::memcmp(r1.cells, r4.cells, r1.count) &&
              r1.beamExpansion.peakWorkers == 1 && r4.beamExpansion.peakWorkers == 4 &&
              r1.combos == r4.combos && r1.firstWaveCombos == r4.firstWaveCombos &&
              r1.evaluated == r4.evaluated && !r1.deadlineReached && !r4.deadlineReached &&
              r4.evaluationCalls + r4.evaluationCacheHits >= r4.evaluated,
              "parallel beam expansion is deterministic with respect to single-threaded search");
        auto opt6 = opt1;
        opt6.threads = 6;
        PHOrbRoute r6{};
        const auto s6 = PHOrbSolve(detBoard, opt6, cancel, r6);
        Check(s6 == s1 && !r6.deadlineReached && r6.beamExpansion.peakWorkers == 6 &&
              r6.count == r1.count && !std::memcmp(r6.cells, r1.cells, r1.count) &&
              r6.combos == r1.combos && r6.firstWaveCombos == r1.firstWaveCombos && r6.evaluated == r1.evaluated,
              "six-worker ordinary search retains serial candidate order and result");

        auto spinBoard = Board(6, 5, 88);
        spinBoard.spinnerMask = UINT64_C(1) << 14; spinBoard.spinnerColors = 63;
        PHOrbSolveOptions sp1{};
        sp1.steps = 12; sp1.beam = 64; sp1.milliseconds = 2500; sp1.recoveryPasses = 0;
        sp1.goals.count = 2;
        sp1.goals.items[0] = {PHOrbGoalL, 63, 1, 0};
        sp1.goals.items[1] = {PHOrbGoalColors, 31, 4, 0};
        sp1.threads = 1;
        PHOrbSolveOptions sp4 = sp1; sp4.threads = 4;
        PHOrbRoute sr1{}, sr4{};
        const auto ss1 = PHOrbSolve(spinBoard, sp1, cancel, sr1);
        const auto ss4 = PHOrbSolve(spinBoard, sp4, cancel, sr4);
        Check(ss1 == ss4 && sr1.count >= 2 && sr1.count == sr4.count && !std::memcmp(sr1.cells, sr4.cells, sr1.count) &&
              sr1.beamExpansion.peakWorkers == 1 && sr4.beamExpansion.peakWorkers == 4 &&
              sr1.combos == sr4.combos && sr1.evaluated == sr4.evaluated && !sr1.deadlineReached && !sr4.deadlineReached &&
              sr4.evaluationCalls + sr4.evaluationCacheHits == sr4.evaluated,
              "parallel spinner expansion preserves deterministic path and exact cache accounting");
        auto sp6 = sp1;
        sp6.threads = 6;
        PHOrbRoute sr6{};
        const auto ss6 = PHOrbSolve(spinBoard, sp6, cancel, sr6);
        const auto &work = sr6.beamExpansion;
        Check(ss6 == ss1 && !sr6.deadlineReached && sr6.count == sr1.count &&
              !std::memcmp(sr6.cells, sr1.cells, sr1.count) && sr6.evaluated == sr1.evaluated &&
              sr6.evaluationCalls + sr6.evaluationCacheHits == sr6.evaluated &&
              work.workerLimit == 6 && work.peakWorkers == 6 && work.parallelLayers > 1 && !work.poolBusy &&
              work.duplicateCandidates == work.extraEvaluationCalls + work.extraCacheHits,
              "six-worker spinner expansion retains serial order and separates duplicate work from accepted scores");

        // Concurrent PHOrbSolve calls must safely lease or fall back without races.
        std::array<PHOrbSolveStatus, 3> cStatus{};
        std::array<PHOrbRoute, 3> cRoute{};
        std::array<PHOrbBoard, 3> cBoard{Board(6, 5, 11), Board(6, 5, 22), Board(6, 5, 33)};
        std::array<std::thread, 3> callers;
        for (unsigned k = 0; k < 3; ++k) {
            callers[k] = std::thread([&, k]() {
                PHOrbSolveOptions co{};
                co.steps = 14; co.beam = 64; co.milliseconds = 1500; co.threads = 4;
                std::atomic_bool localCancel{false};
                cStatus[k] = PHOrbSolve(cBoard[k], co, localCancel, cRoute[k]);
            });
        }
        for (auto &th : callers) th.join();
        for (unsigned k = 0; k < 3; ++k) {
            PHOrbBoard cReplay{};
            const bool ok = cStatus[k] == PHOrbSolveStatus::Solved &&
                PHOrbReplay(&cBoard[k], &cRoute[k], cRoute[k].count - 1, &cReplay);
            Check(ok && Oracle(cReplay).first == cRoute[k].combos,
                  "concurrent multi-threaded solves complete with valid replayed routes");
        }

        // Mid-flight cancellation under multi-threaded solve stops promptly.
        std::atomic_bool midCancel{false};
        PHOrbSolveOptions cancelOpt{};
        cancelOpt.steps = 48; cancelOpt.beam = 512; cancelOpt.diagonal = true;
        cancelOpt.milliseconds = 2500; cancelOpt.threads = 4;
        PHOrbRoute cancelRoute{};
        PHOrbSolveStatus cancelStatus = PHOrbSolveStatus::Failed;
        const auto cStart = std::chrono::steady_clock::now();
        std::thread canceller([&]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(15));
            midCancel.store(true, std::memory_order_relaxed);
        });
        cancelStatus = PHOrbSolve(Board(7, 6, 99), cancelOpt, midCancel, cancelRoute);
        canceller.join();
        const auto cElapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - cStart).count();
        Check(cancelStatus == PHOrbSolveStatus::Cancelled && cancelRoute.count == 0 && cElapsed < 500,
              "mid-flight cancellation stops parallel search promptly without publishing a route");
    }
    std::printf("Orb solver/model tests: %s (24 seeded boards; independent oracle; bounds, stale tokens, cancellation, deadline)\n", failures ? "FAILED" : "passed");
    return failures ? 1 : 0;
}
