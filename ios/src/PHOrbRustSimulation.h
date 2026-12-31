#pragma once
#include "PHOrbPhaseDiagnostics.h"
#include "PHOrbSolver.h"
#include <cstddef>

// Plain C values shared with orb-rust/src/lib.rs. One call per phase, never
// per cell. The comparison runs after route replay on the session worker.
struct PHOrbRustBoard {
    uint64_t spinnerMask, lockedMask;
    uint16_t spinnerColors, unmatchableColors;
    uint8_t width, height, minErase, minMatch;
    uint8_t types[PHOrbMaxCells];
};

struct PHOrbRustPhase {
    uint64_t groups[PHOrbMaxCells / 3];
    // Layout 0 includes spinner offsets. Layout k follows k removals and falls.
    uint8_t layouts[PHOrbMaxCells / 3 + 1][PHOrbMaxCells];
    uint8_t groupEnds[PHOrbMaxCells / 3]; // Exclusive cumulative group counts.
    uint8_t waves, sharedPhases, independentPhases;
};

struct PHOrbRustPhaseResult {
    PHOrbRustPhase phase;
    PHOrbPhaseSummary summary;
};

struct PHOrbRustPhaseResultV3 {
    PHOrbRustPhase phase;
    PHOrbPhaseStats summary;
};

struct PHOrbRustPhaseResultV4 {
    PHOrbRustPhase phase;
    PHOrbPhaseStats summary;
    PHOrbPhaseShapes shapes;
};

struct PHOrbRustPhaseResultV5 {
    PHOrbRustPhase phase;
    PHOrbPhaseStats summary;
    PHOrbPhaseShapes shapes;
    PHOrbPhaseRecovery recovery;
};

static_assert(PHOrbTypes == 10 && PHOrbBasicTypes == 6 && PHOrbMaxCells == 42);
static_assert(sizeof(PHOrbRustBoard) == 72 && offsetof(PHOrbRustBoard, types) == 24);
static_assert(sizeof(PHOrbRustPhase) == 760 && offsetof(PHOrbRustPhase, groupEnds) == 742);
static_assert(sizeof(PHOrbPhaseSummary) == 8 && offsetof(PHOrbPhaseSummary, pureColumnGroups) == 2);
static_assert(sizeof(PHOrbRustPhaseResult) == 768 && offsetof(PHOrbRustPhaseResult, summary) == 760);
static_assert(sizeof(PHOrbPhaseStats) == 24 && offsetof(PHOrbPhaseStats, firstWaveCombos) == 8 &&
              offsetof(PHOrbPhaseStats, largestGroups) == 16 && offsetof(PHOrbPhaseStats, heartRecoveryUnits) == 22);
static_assert(sizeof(PHOrbRustPhaseResultV3) == 784 && offsetof(PHOrbRustPhaseResultV3, summary) == 760);
static_assert(sizeof(PHOrbPhaseShapes) == 24 && offsetof(PHOrbPhaseShapes, crossGroups) == 6 &&
              offsetof(PHOrbPhaseShapes, rowGroups) == 12 && offsetof(PHOrbPhaseShapes, squareGroups) == 18);
static_assert(sizeof(PHOrbRustPhaseResultV4) == 808 && offsetof(PHOrbRustPhaseResultV4, summary) == 760 &&
              offsetof(PHOrbRustPhaseResultV4, shapes) == 784);
static_assert(sizeof(PHOrbPhaseRecovery) == 3 && offsetof(PHOrbPhaseRecovery, recoveredColors) == 1 &&
              offsetof(PHOrbPhaseRecovery, recoveryHeartFours) == 2);
static_assert(sizeof(PHOrbRustPhaseResultV5) == 816 && offsetof(PHOrbRustPhaseResultV5, summary) == 760 &&
              offsetof(PHOrbRustPhaseResultV5, shapes) == 784 && offsetof(PHOrbRustPhaseResultV5, recovery) == 808);

// -1 keeps all spinners correlated. Zero phase counts indicate rejected input.
extern "C" PHOrbRustPhase ph_orb_simulate_phase_v1(PHOrbRustBoard board, int32_t independentCell,
                                                 uint32_t shared, uint32_t independent);
extern "C" PHOrbRustPhaseResult ph_orb_simulate_phase_v2(PHOrbRustBoard board, int32_t independentCell,
                                                        uint32_t shared, uint32_t independent);
extern "C" PHOrbRustPhaseResultV3 ph_orb_simulate_phase_v3(PHOrbRustBoard board, int32_t independentCell,
                                                          uint32_t shared, uint32_t independent);
extern "C" PHOrbRustPhaseResultV4 ph_orb_simulate_phase_v4(PHOrbRustBoard board, int32_t independentCell,
                                                          uint32_t shared, uint32_t independent);
// Zero preserves the static blocked mask. Otherwise C++ supplies only the
// provider colors already eligible to clear the full effect this turn.
extern "C" PHOrbRustPhaseResultV5 ph_orb_simulate_phase_v5(PHOrbRustBoard board, int32_t independentCell,
                                                          uint32_t shared, uint32_t independent, uint8_t recoveryColors);

struct PHOrbRustComparison {
    const char *status;
    const char *reason = "";
    unsigned matchedPhases = 0, waves = 0, groups = 0;
    int sharedPhase = -1, independentPhase = -1, wave = -1;
    PHOrbPhaseSummaries summaries{};
};

PHOrbRustComparison PHOrbCompareRustSimulation(const PHOrbBoard &released,
    const PHOrbSolveOptions &options, int independentCell = -1) noexcept;
