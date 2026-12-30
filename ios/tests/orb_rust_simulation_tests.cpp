// Use the solver's private capture and comparison code, as in the shape tests.
// Link only the model objects and the host Rust static library.
#define PH_ORB_RUST_SHADOW 1
#include "../src/PHOrbSolver.cpp"
#include "orb_history_fixtures.h"
#include "orb_color_oracle.h"
#include <cstdio>

static unsigned boards, phases;

static void Require(bool condition, const char *message) {
    if (condition) return;
    std::fprintf(stderr, "board %u: %s\n", boards + 1, message);
    std::exit(1);
}

static void CheckPhaseStats(const PHOrbPhaseStats &stats, const PHOrbBoard &board,
                            const ColorOracleResult &oracle, const std::vector<ColorOracleGroup> &details) {
    Require(stats.colors.firstWaveColors == (oracle.firstColors & 63u) &&
        stats.colors.allWaveColors == (oracle.colors & 63u), "wrong first or combined basic-color mask");
    const auto cascades = oracle.waveColors.empty() ? 0 : oracle.waveColors.size() - 1;
    Require(stats.firstWaveCombos == oracle.firstCombos && stats.allWaveCombos == oracle.combos &&
        stats.cascadeWaves == cascades, "wrong Combo or cascade totals");

    std::array<unsigned, PHOrbBasicTypes> columns{}, largest{};
    unsigned fours = 0, fourColors = 0, heartOrbs = 0, hearts = 0, heartFours = 0;
    for (const auto &group : details) {
        if (!group.first || group.color >= PHOrbBasicTypes) continue;
        const unsigned count = unsigned(group.cells.size());
        const unsigned column = group.cells.front() % board.width;
        const bool vertical = std::all_of(group.cells.begin(), group.cells.end(), [&](unsigned cell) {
            return cell % board.width == column;
        });
        if (vertical && count == board.height) ++columns[group.color];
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
    Require(std::equal(largest.begin(), largest.end(), stats.largestGroups), "wrong first-wave group sizes");
    Require(stats.firstWaveFours == fours && stats.firstWaveFourColors == fourColors, "wrong first-wave fours");
    Require(stats.firstWaveHeartOrbs == heartOrbs && stats.heartMatches == hearts && stats.heartFours == heartFours &&
        stats.heartRecoveryUnits == (heartOrbs + hearts) * (oracle.firstCombos + 3), "wrong first-wave heart statistics");
}

// The independent oracle scans whole lines and reconstructs each column.
// Rotate by palette index here, independently of both production phase loops.
static PHOrbRustComparison Compare(const RecordedPuzzle &puzzle, int target = -1) {
    const auto &board = puzzle.board;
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

    board = SmallBoard("12345" "23451" "34512" "00004");
    board.unmatchableColors = 1u << 5;
    PHOrbSolveOptions recovery;
    recovery.fixedBoard.generalUnmatchableRecovery = true;
    recovery.fixedBoard.unmatchableRecoveryColors = 1;
    PHOrbEvaluation evaluated{};
    const auto skipped = PHOrbCompareRustSimulation(board, recovery);
    Require(PHOrbEvaluateWithOptions(board, recovery, evaluated) && evaluated.unmatchableRecovered &&
        !std::strcmp(skipped.status, "skipped") && !skipped.summaries.forGrid(1, 1),
        "a policy that clears blocked colors must skip the static simulation");

    board = SmallBoard("10034" "10004" "23051" "34512");
    for (unsigned minimum : {5u, 6u}) {
        board.minMatch = uint8_t(minimum);
        Compare({board, {}});
        const auto cross = ph_orb_simulate_phase_v1(RustBoard(board), -1, 0, 0);
        Require(cross.groupEnds[0] == (minimum == 5), "unmarked neighbor joined the cross");
    }
    const auto noMatch = Compare({SmallBoard("12300" "01234" "23451" "34512"), {}});
    const auto &empty = noMatch.summaries.values[0];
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
    Require(full.summaries.values[0].heartRecoveryUnits == 476, "heart recovery numerator was truncated");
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

static void SummaryCases() {
    const auto cascade = SmallBoard("12349" "31245" "23551" "00055");
    const auto report = Compare({cascade, {}});
    const auto &summary = report.summaries.values[0];
    Require(summary.colors.firstWaveColors == 1 && summary.colors.allWaveColors == 33 &&
        summary.firstWaveCombos == 1 && summary.allWaveCombos == 2 && summary.cascadeWaves == 1 &&
        !summary.heartMatches && !summary.firstWaveHeartOrbs && !summary.largestGroups[5],
        "heart cascade credited to first wave");
    const auto legacy = ph_orb_simulate_phase_v2(RustBoard(cascade), -1, 0, 0);
    Require(legacy.phase.waves == 2 && legacy.summary.firstWaveColors == 1 && legacy.summary.allWaveColors == 33,
        "the v2 entry point lost its original phase or masks");

    auto board = SmallBoard("01234" "02345" "00123" "04512");
    board.spinnerMask = UINT64_C(1) << 12;
    board.spinnerColors = 3;
    const auto columns = Compare({board, {}});
    const auto *shared = columns.summaries.forGrid(2, 1);
    Require(shared && shared[0].colors.pureColumnGroups[0] == 1 && shared[1].colors.pureColumnGroups[0] == 0,
        "only a marked branch can disqualify the full fire column");
    const auto legacyColumn = ph_orb_simulate_phase_v2(RustBoard(board), -1, 0, 0);
    Require(legacyColumn.phase.sharedPhases == 2 && legacyColumn.summary.pureColumnGroups[0] == 1,
        "the v2 entry point must still publish a nonzero pure column count");
    Require(!columns.summaries.forGrid(1, 2), "shared and independent phase grids interchanged");

    auto changed = shared[0];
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

    board.spinnerMask |= UINT64_C(1) << 19;
    board.spinnerColors = (1u << PHOrbTypes) - 1;
    Compare({board, {}}, 12); // Full capacity, ten shared offsets by ten independent offsets.
    const auto changeLast = [](PHOrbRustBoard input, int32_t cell, uint32_t shared, uint32_t independent) {
        auto result = ph_orb_simulate_phase_v3(input, cell, shared, independent);
        if (shared == 9 && independent == 9) ++result.summary.cascadeWaves;
        return result;
    };
    const auto mismatch = CompareRustPhases(board, {}, 12, changeLast);
    Require(!std::strcmp(mismatch.status, "mismatch") && !std::strcmp(mismatch.reason, "cascade-waves") &&
        mismatch.sharedPhase == 9 && mismatch.independentPhase == 9 && mismatch.wave == -1 &&
        mismatch.matchedPhases == 99 && !mismatch.summaries.forGrid(10, 10),
        "a mismatch in the final phase must withhold the entire diagnostic grid");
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
            const auto &stats = shared[phase];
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
    RemovalCases();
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
    std::printf("Rust/C++ orb simulation: %u boards, %u phases\n", boards, phases);
}
