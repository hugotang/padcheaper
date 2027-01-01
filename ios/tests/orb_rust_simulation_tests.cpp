// Use the solver's private capture and comparison code, as in the shape tests.
// Link only the model objects and the host Rust static library.
#define PH_ORB_RUST_SHADOW 1
#include "../src/PHOrbSolver.cpp"
#include "orb_history_fixtures.h"
#include "orb_low_heart_fishing_fixture.h"
#include "orb_color_oracle.h"
#include <cstdio>

static unsigned boards, phases, inventories;

static void Require(bool condition, const char *message) {
    if (condition) return;
    std::fprintf(stderr, "board %u: %s\n", boards + 1, message);
    std::exit(1);
}

static PHOrbRustInventoryComparison CheckRustInventory(const PHOrbBoard &board, const PHOrbGoalSet &goals) {
    const auto report = PHOrbCompareRustInventory(board, goals);
    if (!report.usedRust || std::strcmp(report.status, "match")) {
        std::fprintf(stderr, "inventory %u, color %d: %s\n", inventories + 1, report.color, report.reason);
        Require(false, report.status);
    }
    ++inventories;
    return report;
}

static void CheckPhaseStats(const PHOrbPhaseSummaries::Entry &entry, const PHOrbBoard &board,
                            const ColorOracleResult &oracle, const std::vector<ColorOracleGroup> &details) {
    const auto &stats = entry.stats;
    Require(!entry.recovery.unmatchableRecovered && !entry.recovery.recoveredColors && !entry.recovery.recoveryHeartFours,
        "a static simulation reported latent recovery");
    Require(stats.colors.firstWaveColors == (oracle.firstColors & 63u) &&
        stats.colors.allWaveColors == (oracle.colors & 63u), "wrong first or combined basic-color mask");
    const auto cascades = oracle.waveColors.empty() ? 0 : oracle.waveColors.size() - 1;
    Require(stats.firstWaveCombos == oracle.firstCombos && stats.allWaveCombos == oracle.combos &&
        stats.cascadeWaves == cascades, "wrong Combo or cascade totals");

    std::array<unsigned, PHOrbBasicTypes> columns{}, largest{};
    PHOrbPhaseShapes expected{};
    unsigned fours = 0, fourColors = 0, heartOrbs = 0, hearts = 0, heartFours = 0;
    for (const auto &group : details) {
        if (!group.first || group.color >= PHOrbBasicTypes) continue;
        const unsigned count = unsigned(group.cells.size());
        const unsigned column = group.cells.front() % board.width;
        const bool vertical = std::all_of(group.cells.begin(), group.cells.end(), [&](unsigned cell) {
            return cell % board.width == column;
        });
        if (vertical && count == board.height) ++columns[group.color];
        // Classify by how many marked cells occupy each row and column.
        // For five cells the intersection is either at both ends (L),
        // both middles (cross), or one of each (T).
        std::array<unsigned, 6> rows{};
        std::array<unsigned, 7> cols{};
        for (unsigned cell : group.cells) {
            ++rows[cell / board.width];
            ++cols[cell % board.width];
        }
        if (std::count(rows.begin(), rows.end(), board.width)) ++expected.rowGroups[group.color];
        if (count == 9 && std::count(rows.begin(), rows.end(), 3) == 3 &&
            std::count(cols.begin(), cols.end(), 3) == 3) ++expected.squareGroups[group.color];
        if (count == 5) {
            const auto row = std::find(rows.begin(), rows.end(), 3);
            const auto col = std::find(cols.begin(), cols.end(), 3);
            if (row != rows.end() && col != cols.end()) {
                const bool middleRow = row != rows.begin() && row + 1 != rows.end() && row[-1] && row[1];
                const bool middleCol = col != cols.begin() && col + 1 != cols.end() && col[-1] && col[1];
                if (middleRow && middleCol) ++expected.crossGroups[group.color];
                if (!middleRow && !middleCol) ++expected.lGroups[group.color];
            }
        }
        largest[group.color] = std::max(largest[group.color], count);
        if (count == 4) {
            ++fours;
            fourColors |= 1u << group.color;
        }
        if (group.color == 5) {
            ++hearts;
            heartOrbs += count;
            // The oracle emits sorted row-major indices.
            const bool horizontal = group.cells.front() / board.width == group.cells.back() / board.width;
            if (count == 4 && (horizontal || vertical)) ++heartFours;
        }
    }
    Require(std::equal(columns.begin(), columns.end(), stats.colors.pureColumnGroups), "wrong pure column counts");
    Require(!RustShapeMismatch(expected, entry.shapes), "wrong Rust first-wave shape counts");
    PHOrbPhaseShapes fallback{};
    uint8_t fallbackColumns[PHOrbBasicTypes]{};
    Require(PHOrbEvaluateFirstWaveShapes(board, fallbackColumns, fallback) &&
        std::equal(columns.begin(), columns.end(), fallbackColumns) && !RustShapeMismatch(expected, fallback),
        "the frozen C++ fallback disagrees with the independent groups");
    Require(std::equal(largest.begin(), largest.end(), stats.largestGroups), "wrong first-wave group sizes");
    Require(stats.firstWaveFours == fours && stats.firstWaveFourColors == fourColors, "wrong first-wave fours");
    Require(stats.firstWaveHeartOrbs == heartOrbs && stats.heartMatches == hearts && stats.heartFours == heartFours &&
        stats.heartRecoveryUnits == (heartOrbs + hearts) * (oracle.firstCombos + 3), "wrong first-wave heart statistics");
}

// The independent oracle scans whole lines and reconstructs each column.
// Rotate by palette index here, independently of both production phase loops.
static PHOrbRustComparison Compare(const RecordedPuzzle &puzzle, int target = -1) {
    const auto &board = puzzle.board;
    CheckRustInventory(board, puzzle.options.goals);
    const auto report = PHOrbCompareRustSimulation(board, puzzle.options, target);
    if (std::strcmp(report.status, "match")) {
        std::fprintf(stderr, "shared=%d independent=%d wave=%d: %s\n", report.sharedPhase,
            report.independentPhase, report.wave, report.reason);
        Require(false, report.status);
    }
    const auto input = RustBoard(board);
    const auto dynamic = input.spinnerMask & ~input.lockedMask;
    const uint64_t independentBit = target < 0 ? 0 : UINT64_C(1) << target;
    const unsigned variants = ColorCount(board.spinnerColors);
    const unsigned sharedCount = (dynamic & ~independentBit) ? variants : 1;
    const unsigned targetCount = target < 0 ? 1 : variants;
    Require(report.matchedPhases == sharedCount * targetCount, "incomplete phase coverage");
    const auto *summaries = report.summaries.forGrid(sharedCount, targetCount);
    Require(summaries, "complete comparison did not publish its summaries");
    std::vector<uint8_t> palette;
    for (uint8_t color = 0; color < PHOrbTypes; ++color)
        if (board.spinnerColors & (1u << color)) palette.push_back(color);
    unsigned groups = 0, waves = 0;
    for (unsigned shared = 0; shared < sharedCount; ++shared) {
        for (unsigned independent = 0; independent < targetCount; ++independent) {
            const auto rust = ph_orb_simulate_phase_v1(input, target, shared, independent);
            auto frozen = board;
            for (unsigned cell = 0; cell < unsigned(board.width) * board.height; ++cell) {
                if (dynamic & (UINT64_C(1) << cell)) {
                    const unsigned index = ColorCount(board.spinnerColors & ((1u << board.types[cell]) - 1));
                    const unsigned offset = int(cell) == target ? independent : shared;
                    frozen.types[cell] = palette[(index + offset) % palette.size()];
                }
                Require(rust.layouts[0][cell] == frozen.types[cell], "wrong release color");
            }
            frozen.spinnerMask = frozen.spinnerColors = 0;
            std::vector<ColorOracleGroup> details;
            const auto oracle = ColorOracle(frozen, &details);
            CheckPhaseStats(summaries[shared * targetCount + independent], frozen, oracle, details);
            Require(oracle.waveColors.size() == rust.waves, "wrong cascade count");
            unsigned erased = 0, count = 0;
            for (unsigned wave = 0; wave < rust.waves; ++wave) {
                unsigned colors = 0;
                while (count < rust.groupEnds[wave]) {
                    const uint64_t mask = rust.groups[count++];
                    Require(mask != 0, "empty removal group");
                    colors |= 1u << rust.layouts[wave][__builtin_ctzll(mask)];
                    erased += unsigned(__builtin_popcountll(mask));
                }
                Require(colors == oracle.waveColors[wave], "wrong colors in a wave");
            }
            Require(oracle.firstCombos == rust.groupEnds[0] && oracle.combos == count &&
                oracle.erased == erased, "oracle disagrees on removals");
            groups += count;
            waves += rust.waves;
        }
    }
    Require(report.groups == groups && report.waves == waves, "incorrect comparison totals");
    phases += report.matchedPhases;
    ++boards;
    return report;
}

static PHOrbBoard SmallBoard(const char (&digits)[21]) {
    PHOrbBoard board{};
    board.width = 5;
    board.height = 4;
    for (unsigned i = 0; i < 20; ++i) board.types[i] = uint8_t(digits[i] - '0');
    return board;
}

static void InventoryCases() {
    const auto board = RecordedLowHeartG52();
    PHOrbGoalSet recipe{};
    recipe.items[recipe.count++] = {PHOrbGoalPureColumn, 8, 2, 0};
    recipe.items[recipe.count++] = {PHOrbGoalPureColumn, 4, 1, 0};
    recipe.items[recipe.count++] = {PHOrbGoalFour, 32, 1, 0};
    const auto first = CheckRustInventory(board, recipe);
    Require(first.colors[5].minimum == 3 && first.colors[5].maximum == 4 && first.colors[5].orbs == 4 &&
        first.colors[3].minimum == 8 && first.colors[3].orbs == 8 && first.colors[2].orbs == 4,
        "G52 requires one heart exchange despite its possible fourth heart");
    const auto second = CheckRustInventory(RecordedLowHeartG95(), recipe);
    Require(second.colors[5].minimum == 2 && second.colors[5].maximum == 3 && second.colors[5].orbs == 4,
        "G95 requires two exchanges, beyond a single phase's maximum");

    auto threeHearts = SmallBoard("55500" "11111" "22222" "33333");
    PHOrbGoalSet healing{};
    healing.items[healing.count++] = {PHOrbGoalMatch, 32, 1, 3};
    Require(CheckRustInventory(threeHearts, healing).colors[5].orbs == 3, "zero minErase defaults to three");
    threeHearts.minErase = 4;
    const auto heart = CheckRustInventory(threeHearts, healing).colors[5];
    Require(heart.minimum == 3 && heart.orbs == 4 && heart.groups == 1,
        "a four-orb run minimum leaves a one-heart deficit even with minMatch zero");

    const auto late = CompareRustInventory(board, recipe, [](PHOrbRustBoard input, PHOrbRustInventoryGoals goals) {
        auto changed = ph_orb_inventory_v1(input, goals);
        changed.colors[5].orbs = 3;
        return changed;
    });
    Require(!late.usedRust && !std::strcmp(late.status, "mismatch") && !std::strcmp(late.reason, "orbs") &&
        late.color == 5 && late.colors[5].orbs == 4 && late.colors[3].orbs == 8,
        "the last color's mismatch must fall back to the complete C++ inventory");
    const auto rejected = CompareRustInventory(board, recipe, [](PHOrbRustBoard, PHOrbRustInventoryGoals) {
        return PHOrbRustInventoryResult{};
    });
    Require(!rejected.usedRust && !std::strcmp(rejected.reason, "rust-rejected") && rejected.color == -1 &&
        rejected.colors[5].minimum == 3 && rejected.colors[5].orbs == 4, "inventory rejection lost C++ values");

    auto cycle = SmallBoard("05579" "11111" "22222" "33333");
    cycle.spinnerMask = 31;
    cycle.spinnerColors = 1 | 32 | 512;
    cycle.flags[3] = PHOrbFlagLocked;
    const auto shared = CheckRustInventory(cycle, {});
    Require(shared.colors[5].minimum == 1 && shared.colors[5].maximum == 2 && shared.colors[1].minimum == 5,
        "shared spinner offsets retain one heart in every phase");
    cycle.spinnerColors |= 64;
    Require(CheckRustInventory(cycle, {}).colors[5].minimum == 0, "a missing hazard phase can remove all hearts");
    auto raw = RustBoard(cycle);
    raw.lockedMask = 0;
    Require(!ph_orb_inventory_v1(raw, {}).sharedPhases, "unlocked out-of-cycle spinner accepted");
    PHOrbRustInventoryGoals invalid{};
    invalid.count = 1;
    invalid.items[0] = {PHOrbGoalExact, 32, 1, 255};
    Require(!ph_orb_inventory_v1(RustBoard(board), invalid).sharedPhases, "invalid length accepted");
    invalid.count = 2;
    invalid.items[0] = invalid.items[1] = recipe.items[0];
    Require(!ph_orb_inventory_v1(RustBoard(board), invalid).sharedPhases, "duplicate requirement accepted");
    invalid.count = PHOrbMaxGoals + 1;
    Require(!ph_orb_inventory_v1(RustBoard(board), invalid).sharedPhases, "out-of-range goal count accepted");

    recipe.items[recipe.count++] = {PHOrbGoalPureColumn, 32, 1, 0};
    recipe.items[recipe.count++] = {PHOrbGoalMatch, 12, 2, 3};
    recipe.items[recipe.count++] = {PHOrbGoalColors, 12, 2, 0};
    const auto small = CheckRustInventory(board, recipe);
    Require(small.colors[5].shapeOrbs == 4 && small.colors[5].groups == 1 && small.colors[2].groups == 1,
        "a vertical four covers both 5x4 shapes and alternative colors add no fixed demand");

    auto normal = RecordedLowHeartG95();
    PHOrbGoalSet lines{};
    lines.items[lines.count++] = {PHOrbGoalColumn, 8, 1, 0};
    lines.items[lines.count++] = {PHOrbGoalExact, 8, 1, 7};
    Require(CheckRustInventory(normal, lines).colors[3].orbs == 7, "a column can share a seven-orb group");
    lines.bonusFirstWave = true;
    Require(CheckRustInventory(normal, lines).colors[3].orbs == 12, "a bonus column must stay isolated");
    lines.bonusFirstWave = false;
    lines.items[1].length = 6;
    Require(CheckRustInventory(normal, lines).colors[3].orbs == 11, "one side orb cannot extend the column");
    lines.items[1] = {PHOrbGoalRow, 8, 1, 0};
    const auto joined = CheckRustInventory(normal, lines);
    Require(joined.colors[3].shapeOrbs == 10 && joined.colors[3].orbs == 10 && joined.colors[3].groups == 1,
        "ordinary row and column share their intersection");
    lines.items[0].kind = PHOrbGoalPureColumn;
    lines.items[1] = {PHOrbGoalL, 8, 1, 0};
    const auto separate = CheckRustInventory(normal, lines);
    Require(separate.colors[3].shapeOrbs == 10 && separate.colors[3].orbs == 10 && separate.colors[3].groups == 2,
        "a recovery L must be separate from the attack column");

    PHOrbGoalSet mixed{};
    for (uint8_t kind : {PHOrbGoalL, PHOrbGoalCross, PHOrbGoalT, PHOrbGoalSquare})
        mixed.items[mixed.count++] = {kind, 8, 1, 0};
    mixed.items[mixed.count++] = {PHOrbGoalExact, 8, 2, 5};
    mixed.items[mixed.count++] = {PHOrbGoalMatch, 8, 5, 3};
    normal.minMatch = 6;
    const auto larger = CheckRustInventory(normal, mixed);
    Require(larger.colors[3].shapeOrbs == 24 && larger.colors[3].groups == 5 && larger.colors[3].orbs == 33,
        "exact fives can reuse shapes and the group minimum also applies to additional matches");
    mixed.items[4] = {PHOrbGoalExact, 8, 14, PHOrbMaxCells};
    Require(CheckRustInventory(normal, mixed).colors[3].orbs == 615, "large lower bounds must not truncate");
}

static void FishingTimingCases() {
    // All eleven u32 fields, including unused wait slots, form the ABI result.
    const auto same = [](const PHOrbRustFishingReservation &a, const PHOrbRustFishingReservation &b) {
        return !std::memcmp(&a, &b, sizeof(a));
    };
    PHOrbTimedFishingTiming timing{390, 2, 6, 12, 30, 6};
    PHOrbRoute route{};
    route.fishing = true;
    const auto check = [&](uint16_t table, const PHOrbRustFishingReservation &expected, const char *message) {
        const auto report = PHOrbCompareRustFishingTiming(table, route, timing);
        Require(report.usedRust && !std::strcmp(report.status, "match") && same(report.reservation, expected), message);
    };

    // 0.5.114-rust B3 G261. The wood returned at step 8 funds the next wait.
    route.count = 11;
    route.fishingExchangeCount = 2;
    route.fishingExchanges[0] = {7, 8, 5, 2};
    route.fishingExchanges[1] = {9, 10, 5, 0};
    check(63, {{157, 91}, 20, 248, 18, 298, 1}, "G261 uses three enabled ticks for wood to heart");

    // Constructed three-take alternative on G260's board.
    route.count = 27;
    route.fishingExchangeCount = 3;
    route.fishingExchanges[0] = {11, 12, 5, 4};
    route.fishingExchanges[1] = {13, 14, 5, 2};
    route.fishingExchanges[2] = {15, 16, 5, 0};
    const PHOrbRustFishingReservation triple{{157, 31, 91}, 52, 279, 24, 367, 1};
    check(63, triple, "G260 alternative preserves dark then wood donor order");
    timing.remainingFrames = 367;
    check(63, {{157, 31, 91}, 52, 279, 24, 367, 0}, "equal remaining and required frames must refuse the route");
    timing.remainingFrames = 390;
    const auto fallback = [&](decltype(&ph_orb_fishing_timing_v1) reserve, const char *reason, int exchange) {
        const auto report = CompareRustFishingTiming(63, route, timing, reserve);
        Require(!report.usedRust && !std::strcmp(report.status, "mismatch") && !std::strcmp(report.reason, reason) &&
            report.exchange == exchange && same(report.reservation, triple), "mismatch must retain the entire C++ budget");
    };
    fallback([](PHOrbRustFishingTiming) { return PHOrbRustFishingReservation{}; }, "rust-rejected", -1);
    fallback([](PHOrbRustFishingTiming input) {
        auto changed = ph_orb_fishing_timing_v1(input);
        ++changed.waits[2];
        return changed;
    }, "take-wait", 2);
    fallback([](PHOrbRustFishingTiming input) {
        auto changed = ph_orb_fishing_timing_v1(input);
        changed.waits[5] = 1;
        return changed;
    }, "take-wait", 5);
    fallback([](PHOrbRustFishingTiming input) {
        auto changed = ph_orb_fishing_timing_v1(input);
        ++changed.takeWaitFrames;
        ++changed.requiredFrames;
        return changed;
    }, "wait-total", -1);

    // Heart wraps directly to water on the water/wood/heart table.
    route.count = 16;
    route.fishingExchangeCount = 2;
    route.fishingExchanges[0] = {1, 2, 2, 5};
    route.fishingExchanges[1] = {13, 14, 1, 5};
    check(38, {{67, 31}, 30, 98, 18, 158, 1}, "eleven moves fit before the earliest window closes");
    route.fishingExchanges[1] = {14, 15, 1, 5};
    check(38, {{67, 67}, 30, 134, 18, 194, 1}, "twelve moves plus six safe frames require the full bound");

    const PHOrbRustFishingTiming valid{390, 2, 6, 12, 30, 6, 63, 10, 2, {{7, 8, 5, 2}, {9, 10, 5, 0}}};
    const auto reject = [&](auto corrupt, const char *message) {
        auto input = valid;
        corrupt(input);
        Require(same(ph_orb_fishing_timing_v1(input), {}), message);
    };
    reject([](auto &input) { input.minimumTakeCountdown = 0; }, "unsupported countdown accepted");
    reject([](auto &input) { input.exchangeCount = 7; }, "oversized exchange list accepted");
    reject([](auto &input) { input.exchanges[1] = {8, 9, 5, 0}; }, "overlapping exchanges accepted");
    reject([](auto &input) { input.exchanges[1].take = 2; }, "reusing a donor color as a take accepted");
    reject([](auto &input) { input.exchanges[0].leave = 255; }, "invalid donor shift accepted");
    reject([](auto &input) { input.spinnerColors = 33; }, "out-of-table donor accepted");
    reject([](auto &input) { input.framesPerMove = UINT32_MAX; }, "move overflow accepted");
    reject([](auto &input) { input.inputAndCaptureFrames = UINT32_MAX; }, "total overflow accepted");

    // G30 stopped before input. Both schedules are hand-constructed for
    // the 180-frame window after its first-swap debit.
    timing.remainingFrames = 180;
    route.count = 22;
    route.fishingExchangeCount = 1;
    route.fishingExchanges[0] = {14, 15, 0, PHOrbBomb};
    route.hazardTakeColors[0] = 63;
    check(63, {{38}, 42, 38, 12, 104, 1}, "G30 bomb includes the first enabled native tick after its exit");
    route.count = 34;
    route.fishingExchangeCount = 2;
    route.fishingExchanges[1] = {25, 26, 5, PHOrbJammer};
    route.hazardTakeColors[1] = 63;
    check(63, {{38, 38}, 66, 76, 18, 172, 1}, "G30 bomb then jammer charges both conversions");
    timing.remainingFrames = 172;
    check(63, {{38, 38}, 66, 76, 18, 172, 0}, "equal hazard reservation must refuse input");
    timing.remainingFrames = 180;
    route.hazardTakeColors[1] = 42;
    const PHOrbRustFishingReservation restricted{{38, 68}, 66, 106, 18, 202, 0};
    check(63, restricted, "one missed color between allowed entries adds one period to the second wait");
    const auto hazardFallback = [&](decltype(&ph_orb_hazard_fishing_timing_v1) reserve, const char *reason, int exchange) {
        const auto report = CompareRustFishingTiming(63, route, timing, ph_orb_fishing_timing_v1, reserve);
        Require(!report.usedRust && !std::strcmp(report.status, "mismatch") && !std::strcmp(report.reason, reason) &&
            report.exchange == exchange && same(report.reservation, restricted), "hazard mismatch lost the C++ reservation");
    };
    hazardFallback([](PHOrbRustFishingTiming, uint8_t, uint8_t) { return PHOrbRustFishingReservation{}; }, "rust-rejected", -1);
    hazardFallback([](PHOrbRustFishingTiming input, uint8_t first, uint8_t second) {
        auto changed = ph_orb_hazard_fishing_timing_v1(input, first, second);
        ++changed.waits[1];
        return changed;
    }, "take-wait", 1);
    hazardFallback([](PHOrbRustFishingTiming input, uint8_t first, uint8_t second) {
        auto changed = ph_orb_hazard_fishing_timing_v1(input, first, second);
        changed.fits = 1;
        return changed;
    }, "fits", -1);

    route.count = 5;
    route.fishingExchanges[0] = {1, 2, 1, PHOrbMortalPoison};
    route.fishingExchanges[1] = {3, 4, 5, PHOrbPoison};
    route.hazardTakeColors[0] = 6;
    route.hazardTakeColors[1] = 32;
    check(38, {{68, 98}, 8, 166, 18, 204, 0}, "sparse table counts only enabled colors including the last exit");
    // Cover every basic table and every nonempty subset of accepted colors,
    // including the gap from the last accepted rank back to the first.
    route.fishingExchangeCount = 1;
    route.hazardTakeColors[1] = 0;
    unsigned hazardMasks = 0;
    for (unsigned table = 1; table < 64; ++table) {
        if (ColorCount(table) < 2) continue;
        for (unsigned mask = table; mask; mask = (mask - 1) & table) {
            route.hazardTakeColors[0] = uint8_t(mask);
            route.fishingExchanges[0].take = uint8_t(__builtin_ctz(mask));
            Require(PHOrbCompareRustFishingTiming(uint16_t(table), route, timing).usedRust,
                "Rust enabled-rank gaps differ from the C++ circular scan");
            ++hazardMasks;
        }
    }

    const PHOrbRustFishingTiming hazards{180, 2, 6, 12, 30, 6, 63, 33, 2,
        {{14, 15, 0, PHOrbBomb}, {25, 26, 5, PHOrbJammer}}};
    Require(same(ph_orb_fishing_timing_v1(hazards), {}) && same(ph_orb_hazard_fishing_timing_v1(valid, 63, 63), {}),
        "ordinary and hazard ABI inputs must stay distinct");
    Require(same(ph_orb_hazard_fishing_timing_v1(hazards, 0, 63), {}) &&
        same(ph_orb_hazard_fishing_timing_v1(hazards, 63, 31), {}) &&
        same(ph_orb_hazard_fishing_timing_v1(hazards, 127, 63), {}), "invalid take masks accepted");
    auto invalid = hazards;
    invalid.exchangeCount = 1;
    Require(same(ph_orb_hazard_fishing_timing_v1(invalid, 63, 63), {}), "unused second mask accepted");
    invalid.exchangeCount = 3;
    invalid.exchanges[2] = {27, 28, 2, PHOrbPoison};
    Require(same(ph_orb_hazard_fishing_timing_v1(invalid, 63, 63), {}), "third hazard accepted");
    invalid = hazards;
    invalid.exchanges[1].leave = 10;
    Require(same(ph_orb_hazard_fishing_timing_v1(invalid, 63, 63), {}), "unknown hazard accepted");
    std::printf("Rust/C++ hazard timing: %u table and mask pairs\n", hazardMasks);
}

static void RemovalCases() {
    auto board = SmallBoard("12349" "31245" "23881" "77788");
    Compare({board, {}});
    const auto phase = ph_orb_simulate_phase_v1(RustBoard(board), -1, 0, 0);
    Require(phase.waves == 2 && phase.groups[0] == (7u << 15) && phase.groups[1] == (7u << 17) &&
        phase.layouts[1][0] == 255 && phase.layouts[2][9] == PHOrbBomb &&
        phase.layouts[2][18] == PHOrbMortalPoison, "poison fall, mortal cascade and retained bomb");
    int wave = -1;
    auto altered = phase;
    altered.groups[1] ^= 1;
    const char *reason = RustPhaseMismatch(phase, altered, 20, wave);
    Require(reason && !std::strcmp(reason, "group-cells") && wave == 1, "missed second-wave group change");
    altered = phase;
    altered.layouts[1][4] = 0;
    reason = RustPhaseMismatch(phase, altered, 20, wave);
    Require(reason && !std::strcmp(reason, "gravity") && wave == 0, "missed first fall change");
    board.unmatchableColors = 1u << PHOrbMortalPoison;
    Compare({board, {}});

    board = SmallBoard("10034" "10004" "23051" "34512");
    for (unsigned minimum : {5u, 6u}) {
        board.minMatch = uint8_t(minimum);
        Compare({board, {}});
        const auto cross = ph_orb_simulate_phase_v1(RustBoard(board), -1, 0, 0);
        Require(cross.groupEnds[0] == (minimum == 5), "unmarked neighbor joined the cross");
    }
    const auto noMatch = Compare({SmallBoard("12300" "01234" "23451" "34512"), {}});
    const auto &empty = noMatch.summaries.values[0].stats;
    Require(!noMatch.waves && !empty.firstWaveCombos && !empty.allWaveCombos && !empty.cascadeWaves,
        "a run across a row boundary must leave a valid zero-removal phase");
    board = Board(7, 6, 1);
    for (unsigned i = 0; i < 42; ++i) board.types[i] = uint8_t((i % 7) % 2 + 2 * (i / 21));
    Compare({board, {}});
    Require(ph_orb_simulate_phase_v1(RustBoard(board), -1, 0, 0).groupEnds[0] == 14, "full group capacity");
    // Seven independent heart triples and seven water triples exercise the
    // upper byte of the recovery numerator on a full 7x6 board.
    for (unsigned i = 0; i < 42; ++i) board.types[i] = (i % 7) % 2 == i / 21 ? 5 : 1;
    const auto full = Compare({board, {}});
    Require(full.summaries.values[0].stats.heartRecoveryUnits == 476, "heart recovery numerator was truncated");
    std::fill_n(board.types, 42, 2);
    board.minErase = 7;
    board.minMatch = 42;
    Compare({board, {}});
    board.minErase = 4;
    board.minMatch = 0;
    board.spinnerMask = UINT64_C(1) << 41;
    board.spinnerColors = (1u << PHOrbTypes) - 1;
    board.types[41] = PHOrbBomb;
    Compare({board, {}});
}

// The ordinary oracle keeps blocked colors fixed. These fixtures specify the
// expected first removal and post-recovery cascades directly.
static PHOrbPhaseSummaries CompareRecovery(const PHOrbBoard &board, const PHOrbSolveOptions &options,
                                            unsigned variants = 1) {
    CheckRustInventory(board, options.goals);
    const auto report = PHOrbCompareRustSimulation(board, options);
    Require(!std::strcmp(report.status, "match"), report.reason);
    Require(report.matchedPhases == variants && report.summaries.forGrid(variants, 1),
        "incomplete recovery phase grid");
    phases += report.matchedPhases;
    ++boards;
    return report.summaries;
}

template <auto field>
static PHOrbRustPhaseResultV5 OmitLastRecoveryField(PHOrbRustBoard input, int32_t cell,
    uint32_t shared, uint32_t independent, uint8_t providers) {
    auto result = ph_orb_simulate_phase_v5(input, cell, shared, independent, providers);
    if (shared == 5) result.recovery.*field = 0;
    return result;
}

static void RecoveryRejections(const PHOrbBoard &board, const PHOrbSolveOptions &options) {
    const auto rejected = [](const PHOrbBoard &input, const PHOrbSolveOptions &policy, int target = -1) {
        const auto report = PHOrbCompareRustSimulation(input, policy, target);
        return std::strcmp(report.status, "match") && !report.matchedPhases &&
            !report.summaries.sharedCount && !report.summaries.independentCount;
    };
    auto changed = options;
    changed.fishCell = 15;
    Require(rejected(board, changed) && rejected(board, options, 15),
        "single or independent fishing published recovery phases");
    changed = options;
    changed.fixedBoard.unmatchableRecoveryColors = 2;
    Require(rejected(board, changed), "a blocked provider cleared itself");
    changed.fixedBoard = {PHOrbFixedBoardMode::FourAttack, 63, true, 5};
    Require(rejected(board, changed), "fixed recovery accepted multiple blocked colors");
    changed = options;
    changed.activity.firstWaveOnly = true;
    Require(rejected(board, changed), "first-wave activity accepted recovery");
    changed = options;
    changed.goals.bonusFirstWave = true;
    Require(rejected(board, changed), "first-wave bonus accepted recovery");
    auto unsupported = board;
    unsupported.flags[0] = PHOrbFlagNail;
    Require(rejected(unsupported, options), "a native effect missing from the Rust board bypassed validation");
    unsupported = board;
    unsupported.minMatch = 4;
    Require(rejected(unsupported, options), "unsupported match rule accepted recovery");

    const auto input = RustBoard(board);
    Require(!ph_orb_simulate_phase_v5(input, 15, 0, 0, 1).phase.sharedPhases &&
        !ph_orb_simulate_phase_v5(input, -1, 0, 0, 2).phase.sharedPhases &&
        !ph_orb_simulate_phase_v5(RustBoard(unsupported), -1, 0, 0, 1).phase.sharedPhases,
        "v5 accepted independent fishing, a blocked provider or an unsupported match rule");
}

static void RecoveryCases() {
    PHOrbSolveOptions general;
    general.fixedBoard.generalUnmatchableRecovery = true;
    general.fixedBoard.unmatchableRecoveryColors = 1;
    auto column = SmallBoard("23451" "34521" "45231" "00001");
    column.unmatchableColors = 2;
    const auto water = CompareRecovery(column, general).values[0];
    Require(water.recovery.unmatchableRecovered && water.recovery.recoveredColors == 2 &&
        water.stats.colors.firstWaveColors == 1 && water.stats.colors.allWaveColors == 3 &&
        water.stats.firstWaveCombos == 1 && water.stats.allWaveCombos == 2 && !water.stats.colors.pureColumnGroups[1],
        "the recovered water column belongs only to the second removal");
    const auto legacy = ph_orb_simulate_phase_v4(RustBoard(column), -1, 0, 0);
    const auto neutral = Compare({column, {}});
    Require(legacy.phase.waves == 1 && legacy.summary.colors.allWaveColors == 1 &&
        neutral.waves == 1 && neutral.summaries.values[0].stats.colors.allWaveColors == 1,
        "v4 and v5 without a provider must keep water blocked");
    column.types[10] = 0; // An unmarked fifth fire orb touches the marked four.
    const auto attached = CompareRecovery(column, general).values[0];
    Require(attached.stats.firstWaveFours == 1 && !attached.recovery.unmatchableRecovered &&
        attached.stats.colors.allWaveColors == 1, "a non-isolated four unlocked water");

    // The unmarked lower-left water orb places its triple ahead of the fire
    // four in native scan order. Removing that neighbor puts fire first.
    auto order = SmallBoard("23452" "34523" "11132" "10000");
    order.unmatchableColors = 32;
    Require(!CompareRecovery(order, general).values[0].recovery.unmatchableRecovered,
        "native order ignored the unmarked part of a component");
    order.types[15] = 2;
    const auto cleared = CompareRecovery(order, general).values[0].recovery;
    Require(cleared.unmatchableRecovered && !cleared.recoveredColors && !cleared.recoveryHeartFours,
        "clearing the block alone cannot supply a later heart match");

    auto board = SmallBoard("11112" "55553" "23424" "00005");
    board.unmatchableColors = 32;
    PHOrbSolveOptions fixed;
    fixed.fixedBoard = {PHOrbFixedBoardMode::FourAttack, 63, true, 5};
    const auto hearts = CompareRecovery(board, fixed).values[0];
    Require(hearts.recovery.unmatchableRecovered && hearts.recovery.recoveredColors == 32 &&
        hearts.recovery.recoveryHeartFours == 1 && hearts.stats.colors.firstWaveColors == 3 &&
        !hearts.stats.heartMatches && !hearts.stats.heartFours && !hearts.stats.heartRecoveryUnits,
        "a recovered heart four must not contribute to first-wave healing");
    fixed.fixedBoard.unmatchableRecoveryColors = 4;
    Require(!CompareRecovery(board, fixed).values[0].recovery.unmatchableRecovered,
        "fire triggered a wood-only provider");
    board.unmatchableColors = 2;
    const auto early = CompareRecovery(board, general).values[0];
    Require(early.stats.heartFours == 1 && early.stats.heartRecoveryUnits == 25 &&
        early.recovery.recoveredColors == 2 && !early.recovery.recoveryHeartFours,
        "ordinary healing was lost when water recovered");

    // Only the last offset turns the bottom triple into an isolated fire four.
    board.unmatchableColors = 34;
    board.types[15] = 1;
    board.spinnerMask = 1u << 15;
    board.spinnerColors = 63;
    const auto spinner = CompareRecovery(board, general, 6);
    for (unsigned offset = 0; offset < 6; ++offset) {
        const auto &entry = spinner.values[offset];
        const bool fire = offset == 5;
        Require(entry.recovery.unmatchableRecovered == fire && entry.recovery.recoveredColors == (fire ? 34 : 0) &&
            entry.recovery.recoveryHeartFours == fire && entry.stats.colors.firstWaveColors == 1 &&
            entry.stats.colors.allWaveColors == (fire ? 35 : 1) && entry.stats.allWaveCombos == (fire ? 3 : 1),
            "water and hearts must recover only on the fire offset");
    }
    const auto checkMismatch = [&](auto simulate, const char *reason, int wave) {
        const auto report = CompareRustPhases(board, general, -1, simulate);
        Require(!std::strcmp(report.status, "mismatch") && !std::strcmp(report.reason, reason) &&
            report.sharedPhase == 5 && report.independentPhase == -1 && report.wave == wave &&
            report.matchedPhases == 5 && !report.summaries.forGrid(6, 1), reason);
    };
    using Recovery = decltype(PHOrbRustPhaseResultV5::recovery);
    checkMismatch(OmitLastRecoveryField<&Recovery::unmatchableRecovered>, "unmatchable-recovered", 0);
    checkMismatch(OmitLastRecoveryField<&Recovery::recoveredColors>, "recovered-colors", -1);
    checkMismatch(OmitLastRecoveryField<&Recovery::recoveryHeartFours>, "recovery-heart-fours", -1);
    RecoveryRejections(board, general);
}

static void ShapeCases() {
    for (unsigned row = 0; row < 3; ++row) for (unsigned col = 0; col < 3; ++col) {
        auto board = SmallBoard("01234" "12340" "23401" "34012");
        for (unsigned i = 0; i < 3; ++i) {
            board.types[(1 + row) * 5 + 2 + i] = 5;
            board.types[(1 + i) * 5 + 2 + col] = 5;
        }
        const auto shapes = Compare({board, {}}).summaries.values[0].shapes;
        Require(shapes.lGroups[5] == (row != 1 && col != 1) &&
            shapes.crossGroups[5] == (row == 1 && col == 1), "heart L, cross or T at board edge");
    }
    auto board = SmallBoard("22212" "22234" "22201" "45123");
    board.spinnerMask = 1u << 3;
    board.spinnerColors = 6;
    const auto square = Compare({board, {}});
    const auto &phases = square.summaries.values;
    Require(phases[0].shapes.squareGroups[2] == 1 && !phases[0].shapes.rowGroups[2] &&
        !phases[1].shapes.squareGroups[2] && phases[1].shapes.rowGroups[2] == 1,
        "an attached marked branch converts the square into a row-containing group");
    board.unmatchableColors = 4;
    const auto blocked = Compare({board, {}});
    Require(!blocked.summaries.values[0].shapes.squareGroups[2] && !blocked.summaries.values[1].shapes.rowGroups[2],
        "blocked groups cannot receive shape credit");
    const auto rows = Compare({SmallBoard("00000" "00000" "12345" "00000"), {}});
    Require(rows.summaries.values[0].shapes.rowGroups[0] == 2, "adjacent rows form a single connected group");
    const auto cascade = Compare({SmallBoard("12534" "23041" "34012" "55055"), {}});
    Require(cascade.waves == 2 && !cascade.summaries.values[0].shapes.rowGroups[5],
        "heart row after gravity is outside first-wave statistics");
}

static void SummaryCases() {
    const auto cascade = SmallBoard("12349" "31245" "23551" "00055");
    const auto report = Compare({cascade, {}});
    const auto &summary = report.summaries.values[0].stats;
    Require(summary.colors.firstWaveColors == 1 && summary.colors.allWaveColors == 33 &&
        summary.firstWaveCombos == 1 && summary.allWaveCombos == 2 && summary.cascadeWaves == 1 &&
        !summary.heartMatches && !summary.firstWaveHeartOrbs && !summary.largestGroups[5],
        "heart cascade credited to first wave");
    const auto legacy = ph_orb_simulate_phase_v2(RustBoard(cascade), -1, 0, 0);
    Require(legacy.phase.waves == 2 && legacy.summary.firstWaveColors == 1 && legacy.summary.allWaveColors == 33,
        "the v2 entry point lost its original phase or masks");
    const auto legacyStats = ph_orb_simulate_phase_v3(RustBoard(cascade), -1, 0, 0);
    Require(legacyStats.phase.waves == 2 && legacyStats.summary.firstWaveCombos == 1 &&
        legacyStats.summary.allWaveCombos == 2 && legacyStats.summary.cascadeWaves == 1,
        "the v3 entry point lost its original totals");

    auto board = SmallBoard("01234" "02345" "00123" "04512");
    board.spinnerMask = UINT64_C(1) << 12;
    board.spinnerColors = 3;
    const auto columns = Compare({board, {}});
    const auto *shared = columns.summaries.forGrid(2, 1);
    Require(shared && shared[0].stats.colors.pureColumnGroups[0] == 1 && shared[1].stats.colors.pureColumnGroups[0] == 0,
        "only a marked branch can disqualify the full fire column");
    const auto legacyColumn = ph_orb_simulate_phase_v2(RustBoard(board), -1, 0, 0);
    Require(legacyColumn.phase.sharedPhases == 2 && legacyColumn.summary.pureColumnGroups[0] == 1,
        "the v2 entry point must still publish a nonzero pure column count");
    Require(!columns.summaries.forGrid(1, 2), "shared and independent phase grids interchanged");

    auto changed = shared[0].stats;
    Cells layout{};
    std::copy_n(board.types, 20, layout.begin());
    const auto score = EvaluateStatic(layout, MakeContext(board, PHOrbPureColumnGoals(), false));
    const auto checkMismatch = [&](auto &field, const char *expected, int expectedWave) {
        ++field;
        int wave = -2;
        const char *reason = RustSummaryMismatch(score, changed, wave);
        Require(reason && !std::strcmp(reason, expected) && wave == expectedWave, expected);
        --field;
    };
    checkMismatch(changed.colors.firstWaveColors, "first-wave-colors", 0);
    checkMismatch(changed.colors.pureColumnGroups[0], "pure-column-groups", 0);
    checkMismatch(changed.firstWaveCombos, "first-wave-combos", 0);
    checkMismatch(changed.firstWaveFours, "first-wave-fours", 0);
    checkMismatch(changed.firstWaveFourColors, "first-wave-four-colors", 0);
    checkMismatch(changed.firstWaveHeartOrbs, "first-wave-heart-orbs", 0);
    checkMismatch(changed.heartMatches, "heart-matches", 0);
    checkMismatch(changed.heartFours, "heart-fours", 0);
    checkMismatch(changed.heartRecoveryUnits, "heart-recovery-units", 0);
    checkMismatch(changed.largestGroups[5], "largest-groups", 0);
    checkMismatch(changed.colors.allWaveColors, "all-wave-colors", -1);
    checkMismatch(changed.allWaveCombos, "all-wave-combos", -1);
    checkMismatch(changed.cascadeWaves, "cascade-waves", -1);
    auto shapes = shared[0].shapes;
    const auto checkShapeMismatch = [&](uint8_t &counter, const char *expected) {
        ++counter;
        const char *reason = RustShapeMismatch(shared[0].shapes, shapes);
        Require(reason && !std::strcmp(reason, expected), expected);
        --counter;
    };
    checkShapeMismatch(shapes.lGroups[5], "l-groups");
    checkShapeMismatch(shapes.crossGroups[3], "cross-groups");
    checkShapeMismatch(shapes.rowGroups[0], "row-groups");
    checkShapeMismatch(shapes.squareGroups[4], "square-groups");

    board.spinnerMask |= UINT64_C(1) << 19;
    board.spinnerColors = (1u << PHOrbTypes) - 1;
    Compare({board, {}}, 12); // Full capacity, ten shared offsets by ten independent offsets.
    const auto changeLast = [](PHOrbRustBoard input, int32_t cell, uint32_t shared, uint32_t independent, uint8_t providers) {
        auto result = ph_orb_simulate_phase_v5(input, cell, shared, independent, providers);
        if (shared == 9 && independent == 9) ++result.summary.cascadeWaves;
        return result;
    };
    const auto mismatch = CompareRustPhases(board, {}, 12, changeLast);
    Require(!std::strcmp(mismatch.status, "mismatch") && !std::strcmp(mismatch.reason, "cascade-waves") &&
        mismatch.sharedPhase == 9 && mismatch.independentPhase == 9 && mismatch.wave == -1 &&
        mismatch.matchedPhases == 99 && !mismatch.summaries.forGrid(10, 10),
        "a mismatch in the final phase must withhold the entire diagnostic grid");
    const auto changeLastShape = [](PHOrbRustBoard input, int32_t cell, uint32_t shared, uint32_t independent, uint8_t providers) {
        auto result = ph_orb_simulate_phase_v5(input, cell, shared, independent, providers);
        if (shared == 9 && independent == 9) ++result.shapes.lGroups[5];
        return result;
    };
    const auto late = CompareRustPhases(board, {}, 12, changeLastShape);
    Require(!std::strcmp(late.status, "mismatch") && !std::strcmp(late.reason, "l-groups") && late.wave == 0 &&
        late.sharedPhase == 9 && late.independentPhase == 9 && late.matchedPhases == 99 &&
        !late.summaries.forGrid(10, 10), "a late shape mismatch must withhold all v4 statistics");
}

static void SpinnerCases() {
    auto board = SmallBoard("39749" "31245" "23881" "77788");
    board.spinnerMask = 7;
    board.spinnerColors = 1 | 8 | 32 | 512;
    board.flags[2] = PHOrbFlagLocked; // Locked poison lies outside the cycle.
    Compare({board, {}});
    Compare({board, {}}, 0);
    auto input = RustBoard(board);
    const auto rejected = PHOrbCompareRustSimulation(board, {}, 2);
    Require(!std::strcmp(rejected.status, "error") && !rejected.summaries.forGrid(4, 4),
        "an invalid target published phase statistics");
    Require(!ph_orb_simulate_phase_v1(input, 2, 0, 0).sharedPhases, "locked independent source accepted");
    Require(!ph_orb_simulate_phase_v1(input, -1, 4, 0).sharedPhases, "out-of-range shared phase");
    Require(!ph_orb_simulate_phase_v1(input, 0, 0, 4).sharedPhases, "out-of-range target phase");
    input.lockedMask = 0;
    Require(!ph_orb_simulate_phase_v1(input, -1, 0, 0).sharedPhases, "out-of-cycle spinner accepted");
    board.flags[0] = board.flags[1] = PHOrbFlagLocked;
    Compare({board, {}});
    input = RustBoard(board);
    input.minErase = 2;
    Require(!ph_orb_simulate_phase_v1(input, -1, 0, 0).sharedPhases, "unsupported run length accepted");
    input = RustBoard(board);
    input.types[19] = PHOrbTypes;
    Require(!ph_orb_simulate_phase_v1(input, -1, 0, 0).sharedPhases, "invalid cell color accepted");
    input = RustBoard(board);
    input.width = 255;
    Require(!ph_orb_simulate_phase_v1(input, -1, 0, 0).sharedPhases, "invalid dimensions accepted");
    const auto invalid = ph_orb_simulate_phase_v2(input, -1, 0, 0);
    Require(!invalid.phase.sharedPhases && !invalid.phase.independentPhases &&
        !invalid.summary.firstWaveColors && !invalid.summary.allWaveColors, "v2 accepted invalid dimensions");
    const auto invalidStats = ph_orb_simulate_phase_v3(input, -1, 0, 0);
    Require(!invalidStats.phase.sharedPhases && !invalidStats.phase.independentPhases &&
        !invalidStats.summary.firstWaveCombos && !invalidStats.summary.allWaveCombos &&
        !invalidStats.summary.heartRecoveryUnits, "v3 published statistics for invalid dimensions");
    const auto invalidShapes = ph_orb_simulate_phase_v4(input, -1, 0, 0);
    Require(!invalidShapes.phase.sharedPhases && !invalidShapes.phase.independentPhases &&
        !invalidShapes.summary.firstWaveCombos && !RustShapeMismatch({}, invalidShapes.shapes),
        "v4 published a phase or shapes for invalid dimensions");
}

static void RecordedSpinnerReleases() {
    // In these records at most one offset changes these four measurements.
    struct Expected {
        unsigned firstCombos, combos, heartFours;
        std::array<uint8_t, PHOrbBasicTypes> columns;
    };
    struct Release {
        unsigned width, height;
        const char *start, *predicted;
        uint64_t enhanced, blind;
        unsigned spinner, observedPhase, observedColor;
        Expected normal;
        std::vector<uint8_t> path;
        unsigned differentPhase = 6;
        Expected different{};
        uint8_t fixedStart = 0, fishStep = 0, fishColor = 0;
        uint64_t thorns = 0;
    };
    const Release records[] = {
        // 0.5.109-rust solo 7854/1, executionHistory G8, G9, G10 (30a98dae567c).
        {6,5, "225253322533525233353323221232", "232523255553233323232223231523", 1023387134, 0,
            26, 4, 5, {5,5,1, {0,0,1,1,0,0}},
            {10,9,2,8,14,20,21,28,29,23,16,15,14,19,12,7,6,13,7,14,15,
             16,11,5,4,3,10,5,11,16,15,20,19,14,21,27,20,25,18,12,6,1}},
        {6,5, "522323235525535535552323555325", "532322532355532325555325555325", 513626393, 0,
            12, 2, 1, {6,6,1, {0,0,0,1,0,0}},
            {5,10,15,16,23,17,10,9,2,7,8,15,16,9,8,7,2,1,6,13,14,20,13,8,1,6,13}},
        {6,5, "022333535253352335233232525332", "052353352353352323352323522323", 1056899071, 689055112,
            0, 3, 3, {6,6,1, {0,0,1,2,0,0}},
            {24,18,12,7,8,1,6,12,19,26,21,22,29,28,23,16,17,11,4,10,16,9,15,20,25,24}},
        // 0.5.110-rust solo 7842/1 G7, G8 and 7842/2 G11 (8ddfc38689a6).
        {6,5, "232335322532422535225332523353", "223523323253423253223253523553", 926416887, 0,
            12, 4, 2, {5,5,1, {0,0,1,2,0,0}},
            {23,16,15,22,17,10,11,4,10,15,8,3,2,7,0,6,7,1,2,3,4,10,5,4,
             3,2,1,6,13,14,21,20,27,21,15,9,2,7,1,8,3,10,15,8,1,6,0}},
        {6,5, "553222352223235333232522533523", "535232235232235232235332532532", 468712542, 0,
            0, 2, 1, {6,6,1, {0,0,1,2,0,0}},
            {2,7,8,1,6,7,13,19,26,20,21,28,29,22,17,10,11,4,10,15,21}},
        {7,6, "331235535533333222302552235354524203230325", "321235335553503232352325235234523323250304",
            UINT64_C(2674688191455), 0, 29, 4, 2, {7,8,1, {0,0,0,2,0,0}},
            {12,6,13,19,26,27,33,32,26,34,41,33,26,34,40,33,25,18,10,9,15,
             21,14,7,1,9,15,23,22,28,35,36,37,30,22,28,36,35,28,22,16},
            4, {8,8,1, {0,0,0,2,0,0}}},
        // 0.5.110-rust 7842/2 lastFishingSuccess G21, 7842/5 G45-G47 (732804761290).
        // G21 starts at cell 6 and takes a heart at step 5. Offsets apply to the release.
        {5,4, "33223235352313353232", "35223353233522335323", 1028079, 0,
            12, 1, 3, {4,4,1, {0,0,1,2,0,1}},
            {6,10,11,15,16,12,6,5,1,7,3,9,8,7,3,2,6,7,13,17,18,19},
            1, {5,5,1, {0,0,1,2,0,1}}, 7, 5, 5},
        {6,5, "253334555222333252553552535322", "232324535325535325535325532522", 985638511, 0,
            5, 2, 0, {6,6,1, {0,0,1,1,0,0}},
            {15,20,19,12,7,14,8,1,2,9,4,11,16,21,27,28,23,16,17,22,27,26},
            1, {6,6,2, {0,0,1,1,0,0}}},
        {6,5, "232235522523533325322523232532", "532232232532232535232532532532", 670947806, 0,
            17, 3, 2, {5,5,1, {0,0,1,2,0,0}},
            {19,18,12,7,14,9,16,23,22,15,14,9,4,5,10,4,3,9,10,11,4,3,8,1,0,6,1,8,14,20,25,18,24,25,20},
            3, {6,6,1, {0,0,2,2,0,0}}},
        {6,5, "533222533324532337245555333532", "532232532534532537233535334532", 916585385, 0,
            11, 2, 0, {5,5,1, {0,0,0,2,0,0}}, {8,3,10,15,22,16,9,15,20,26,19,13,7,2,3,4}},
        // 0.5.111-rust 7854/1 G46–G48 (72ab2dc0fdae). G46 has separate wood
        // and light L groups. G47 adds a first-wave Combo at observed offset 3.
        {7,6, "055312235324335223543533325253344525532323", "053212335324535232333533445255345325533222",
            UINT64_C(4392096104415), 0, 31, 3, 1, {5,5,1, {0,0,0,1,0,0}},
            {6,12,18,17,25,19,18,24,16,22,29,21,14,8,2,3,10,17,24,32,38,39,33,41,40,32,39}},
        {7,6, "355325525233533233223233235355532533533535", "325325532533533253253352325335532333523553",
            UINT64_C(4393126064126), 0, 30, 3, 2, {8,9,1, {0,0,0,2,0,0}},
            {19,26,33,40,41,33,25,24,23,15,7,14,22,16,15,21,22,28,35,36,37,29,35,36,29,22,16,8,9,1,8,15,22,29,37},
            3, {9,10,1, {0,0,0,2,0,0}}},
        {6,5, "322352033335345255235035302353", "432352032335532355032335532305", 1027341787, 0,
            6, 3, 3, {4,4,1, {0,0,1,2,0,0}}, {14,8,15,22,29,28,21,14,13,18,19,20,13,7,14,8,1,0,7,12,19,18,25,24},
            6, {}, 0, 0, 0, 131592},
    };
    for (const auto &record : records) {
        const unsigned size = record.width * record.height;
        Require(PHOrbDimensionsSupported(record.width, record.height) &&
            std::strlen(record.start) == size && std::strlen(record.predicted) == size &&
            record.spinner < size && record.path.size() >= 2 && record.path.size() <= PHOrbMaxSteps + 1,
            "invalid recorded release");
        auto board = Board(record.width, record.height, 1);
        board.fixedStart = record.fixedStart;
        board.minErase = 3;
        board.spinnerMask = UINT64_C(1) << record.spinner;
        board.spinnerColors = 63;
        for (unsigned i = 0; i < size; ++i) {
            board.types[i] = uint8_t(record.start[i] - '0');
            if (record.enhanced & (UINT64_C(1) << i)) board.enhancement[i] = 1031127695;
            if (record.blind & (UINT64_C(1) << i)) {
                board.flags[i] = PHOrbFlagBlind;
                board.blindTurns[i] = 1;
            }
            if (record.thorns & (UINT64_C(1) << i)) {
                board.flags[i] = PHOrbFlagThorn;
                board.thornDamage[i] = 4;
            }
            if (board.fixedStart && i + 1 != board.fixedStart) board.flags[i] |= PHOrbFlagStartDim;
        }
        PHOrbRoute route{};
        route.diagonal = true;
        if (record.fishStep) {
            Require(record.fishStep < record.path.size() && record.path[record.fishStep] == record.spinner,
                "recorded take is outside the spinner");
            route.fishing = true;
            route.fishCell = uint8_t(record.spinner);
            route.fishColor = record.fishColor;
        }
        route.count = uint8_t(record.path.size());
        std::copy(record.path.begin(), record.path.end(), route.cells);
        PHOrbBoard predicted{}, independent{};
        Require(PHOrbReplay(&board, &route, route.count - 1, &predicted) &&
            ColorSpinnerIndependentReplay(board, route, independent) && PHOrbSameBoard(&predicted, &independent),
            "recorded diagonal swaps disagree");
        for (unsigned i = 0; i < size; ++i)
            Require(predicted.types[i] == record.predicted[i] - '0', "recorded prediction changed");
        Require(PHOrbSpinnerType(&predicted, record.spinner, record.observedPhase) == record.observedColor,
            "observed release offset changed");
        const auto report = Compare({predicted, {}});
        const auto *shared = report.summaries.forGrid(6, 1);
        Require(shared, "recorded six-phase release lost its summaries");
        for (unsigned phase = 0; phase < 6; ++phase) {
            const auto &stats = shared[phase].stats;
            const auto &expected = phase == record.differentPhase ? record.different : record.normal;
            Require(stats.firstWaveCombos == expected.firstCombos && stats.allWaveCombos == expected.combos &&
                stats.heartFours == expected.heartFours, "recorded first-wave Combos, total Combos or heart four changed");
            Require(stats.colors.firstWaveColors == 44 && stats.colors.allWaveColors == 44 &&
                std::equal(expected.columns.begin(), expected.columns.end(), stats.colors.pureColumnGroups),
                "recorded wood, light, heart or pure-column evidence changed");
        }
    }
}

int main() {
    InventoryCases();
    FishingTimingCases();
    RemovalCases();
    RecoveryCases();
    ShapeCases();
    SummaryCases();
    SpinnerCases();
    RecordedSpinnerReleases();
    for (unsigned variant = 0; variant < 3; ++variant)
        Compare({ReportedSpinnerVariant(FourSpinnerThornBoard(), variant), ReportedColorOptions()});
    Compare(RecordedTotalCombo());
    Compare(RecordedFiveGroups(true));
    Compare(RecordedFiveGroups(false));
    Compare(RecordedLightColumn());
    Compare(CoralB15Panel());
    for (const auto &record : RecordedHeartBoards) Compare(RecordedTwoHeartTakes(record), int(record.spinner));
    const auto attack = RecordedSoloSpinnerAttack();
    Compare(attack);
    PHOrbBoard released{};
    Require(ColorSpinnerIndependentReplay(attack.board, RecordedSoloSpinnerRelease(), released), "G19 swap replay");
    Compare({released, attack.options});
    std::printf("Rust/C++ orb inventory: %u inputs\n", inventories);
    std::printf("Rust/C++ orb simulation: %u boards, %u phases\n", boards, phases);
}
