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

// The independent oracle scans whole lines and reconstructs each column.
// Rotate by palette index here, independently of both production phase loops.
static void Compare(const RecordedPuzzle &puzzle, int target = -1) {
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
            const auto oracle = ColorOracle(frozen);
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
    Require(PHOrbEvaluateWithOptions(board, recovery, evaluated) && evaluated.unmatchableRecovered &&
        !std::strcmp(PHOrbCompareRustSimulation(board, recovery).status, "skipped"),
        "a policy that clears blocked colors must skip the static simulation");

    board = SmallBoard("10034" "10004" "23051" "34512");
    for (unsigned minimum : {5u, 6u}) {
        board.minMatch = uint8_t(minimum);
        Compare({board, {}});
        const auto cross = ph_orb_simulate_phase_v1(RustBoard(board), -1, 0, 0);
        Require(cross.groupEnds[0] == (minimum == 5), "unmarked neighbor joined the cross");
    }
    Compare({SmallBoard("12300" "01234" "23451" "34512"), {}}); // No row wrapping.
    board = Board(7, 6, 1);
    for (unsigned i = 0; i < 42; ++i) board.types[i] = uint8_t((i % 7) % 2 + 2 * (i / 21));
    Compare({board, {}});
    Require(ph_orb_simulate_phase_v1(RustBoard(board), -1, 0, 0).groupEnds[0] == 14, "full group capacity");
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

static void SpinnerCases() {
    auto board = SmallBoard("39749" "31245" "23881" "77788");
    board.spinnerMask = 7;
    board.spinnerColors = 1 | 8 | 32 | 512;
    board.flags[2] = PHOrbFlagLocked; // Locked poison lies outside the cycle.
    Compare({board, {}});
    Compare({board, {}}, 0);
    auto input = RustBoard(board);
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
}

int main() {
    RemovalCases();
    SpinnerCases();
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
