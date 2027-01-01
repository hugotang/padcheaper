#pragma once
#include "PHOrbPhaseDiagnostics.h"
#include "PHOrbSolver.h"
#include <cstddef>

// Plain C values shared with orb-rust. Inventory compares the starting board
// once per plan. Simulation compares the replayed board once per phase.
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

// Inventory has its own ABI. Only byte-valued goal fields cross the boundary.
struct PHOrbRustInventoryGoals {
    uint8_t count, bonusFirstWave;
    PHOrbGoal items[PHOrbMaxGoals];
};

struct PHOrbInventoryColor {
    uint32_t minimum, maximum, shapeOrbs, groups, orbs;
};

struct PHOrbRustInventoryResult {
    uint32_t sharedPhases; // Zero indicates invalid input.
    PHOrbInventoryColor colors[PHOrbBasicTypes];
};

static_assert(PHOrbGoalCombo == 0 && PHOrbGoalColors == 1 && PHOrbGoalMatch == 2 && PHOrbGoalL == 3 &&
              PHOrbGoalCross == 4 && PHOrbGoalT == 5 && PHOrbGoalSquare == 6 && PHOrbGoalRow == 7 &&
              PHOrbGoalColumn == 8 && PHOrbGoalFour == 9 && PHOrbGoalExact == 10 && PHOrbGoalPureColumn == 11);
static_assert(sizeof(PHOrbGoal) == 4 && offsetof(PHOrbGoal, colors) == 1 &&
              offsetof(PHOrbGoal, count) == 2 && offsetof(PHOrbGoal, length) == 3);
static_assert(PHOrbMaxGoals == 6 && sizeof(PHOrbRustInventoryGoals) == 26 &&
              offsetof(PHOrbRustInventoryGoals, items) == 2);
static_assert(sizeof(PHOrbInventoryColor) == 20 && offsetof(PHOrbInventoryColor, shapeOrbs) == 8 &&
              offsetof(PHOrbInventoryColor, groups) == 12 && offsetof(PHOrbInventoryColor, orbs) == 16);
static_assert(sizeof(PHOrbRustInventoryResult) == 124 && offsetof(PHOrbRustInventoryResult, colors) == 4);

extern "C" PHOrbRustInventoryResult ph_orb_inventory_v1(PHOrbRustBoard board, PHOrbRustInventoryGoals goals);

struct PHOrbRustInventoryComparison {
    const char *status;
    const char *reason = "";
    int color = -1;
    bool usedRust = false;
    // All six colors come from one implementation. Invalid inputs have no report.
    PHOrbInventoryColor colors[PHOrbBasicTypes]{};
};

PHOrbRustInventoryComparison PHOrbCompareRustInventory(const PHOrbBoard &board,
    const PHOrbGoalSet &goals) noexcept;

// The timing ABI sees only the verified list of exchanges and the frozen
// planning clock. No live state or input permissions cross this boundary.
struct PHOrbRustFishingTiming {
    uint32_t remainingFrames, framesPerMove, settleFramesPerWait, inputAndCaptureFrames;
    uint16_t spinnerPeriodFrames, minimumTakeCountdown, spinnerColors;
    uint8_t moves, exchangeCount;
    PHOrbFishingExchange exchanges[PHOrbRouteMaxFishingExchanges];
};
struct PHOrbRustFishingReservation {
    uint32_t waits[PHOrbRouteMaxFishingExchanges];
    uint32_t moveFrames, takeWaitFrames, settleFrames, requiredFrames, fits;
};
static_assert(PHOrbRouteMaxFishingExchanges == 6 && PHOrbMaxSteps == 48);
static_assert(PHOrbRouteMaxHazardReturns == 2 && PHOrbJammer == 6 && PHOrbBomb == 9);
static_assert(sizeof(PHOrbFishingExchange) == 4 && offsetof(PHOrbFishingExchange, exit) == 1 &&
              offsetof(PHOrbFishingExchange, take) == 2 && offsetof(PHOrbFishingExchange, leave) == 3);
static_assert(sizeof(PHOrbRustFishingTiming) == 48 && offsetof(PHOrbRustFishingTiming, spinnerPeriodFrames) == 16 &&
              offsetof(PHOrbRustFishingTiming, spinnerColors) == 20 && offsetof(PHOrbRustFishingTiming, moves) == 22 &&
              offsetof(PHOrbRustFishingTiming, exchanges) == 24);
static_assert(sizeof(PHOrbRustFishingReservation) == 44 && offsetof(PHOrbRustFishingReservation, moveFrames) == 24 &&
              offsetof(PHOrbRustFishingReservation, requiredFrames) == 36 && offsetof(PHOrbRustFishingReservation, fits) == 40);

extern "C" PHOrbRustFishingReservation ph_orb_fishing_timing_v1(PHOrbRustFishingTiming timing);
// Wait slots include the entry window and a native conversion after each
// exit. A single exchange must have a zero second mask.
extern "C" PHOrbRustFishingReservation ph_orb_hazard_fishing_timing_v1(PHOrbRustFishingTiming timing,
    uint8_t firstTakeColors, uint8_t secondTakeColors);

struct PHOrbRustFishingComparison {
    const char *status;
    const char *reason = "";
    int exchange = -1;
    bool usedRust = false;
    PHOrbRustFishingReservation reservation{};
};
struct PHOrbTimedFishingTiming;
PHOrbRustFishingComparison PHOrbCompareRustFishingTiming(uint16_t table, const PHOrbRoute &route,
    const PHOrbTimedFishingTiming &timing) noexcept;
