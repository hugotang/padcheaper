#pragma once
#include "PHOrbModel.h"

// The original v2 color summary is also the prefix of the v3 statistics.
struct PHOrbPhaseSummary {
    uint8_t firstWaveColors, allWaveColors;
    uint8_t pureColumnGroups[PHOrbBasicTypes];
};

// One frozen prediction. Combo counts include all ten orb types. The group
// sizes, fours and heart counters are from the first removal only.
struct PHOrbPhaseStats {
    PHOrbPhaseSummary colors;
    uint8_t firstWaveCombos, allWaveCombos, cascadeWaves;
    uint8_t firstWaveFours, firstWaveFourColors;
    uint8_t firstWaveHeartOrbs, heartMatches, heartFours;
    uint8_t largestGroups[PHOrbBasicTypes];
    uint16_t heartRecoveryUnits;
};

// v4 counts marked, connected groups on the first removal, once per shape
// and group. Adjacent full rows of a single color can form one group.
struct PHOrbPhaseShapes {
    uint8_t lGroups[PHOrbBasicTypes], crossGroups[PHOrbBasicTypes];
    uint8_t rowGroups[PHOrbBasicTypes], squareGroups[PHOrbBasicTypes];
};

// The first group may unblock colors even when none match after gravity.
// Later heart fours are separate from the first-wave healing counters.
struct PHOrbPhaseRecovery {
    uint8_t unmatchableRecovered, recoveredColors, recoveryHeartFours;
};

// C++ fallback for a frozen spinner offset. Keep extra counters out of
// PHOrbEvaluation, which the beam copies for every candidate.
bool PHOrbEvaluateFirstWaveShapes(const PHOrbBoard &board, uint8_t (&columns)[PHOrbBasicTypes],
                                 PHOrbPhaseShapes &shapes) noexcept;

// Shared phase is the outer loop, independent source phase the inner loop.
// Publish the dimensions only once every entry has been verified.
struct PHOrbPhaseSummaries {
    struct Entry {
        PHOrbPhaseStats stats;
        PHOrbPhaseShapes shapes;
        PHOrbPhaseRecovery recovery;
    };
    unsigned sharedCount = 0, independentCount = 0;
    Entry values[PHOrbTypes * PHOrbTypes]{};

    const Entry *forGrid(unsigned shared, unsigned independent) const noexcept {
        if (!shared || !independent || shared > PHOrbTypes || independent > PHOrbTypes ||
            shared != sharedCount || independent != independentCount) return nullptr;
        return values;
    }
};

inline PHOrbGoalSet PHOrbPureColumnGoals() {
    PHOrbGoalSet columns{};
    columns.count = PHOrbBasicTypes;
    for (unsigned c = 0; c < PHOrbBasicTypes; ++c)
        columns.items[c] = {PHOrbGoalPureColumn, uint8_t(1u << c), 1, 0};
    return columns;
}
