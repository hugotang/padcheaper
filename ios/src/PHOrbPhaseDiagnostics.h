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

// Shared phase is the outer loop, independent source phase the inner loop.
// Publish the dimensions only once every entry has been verified.
struct PHOrbPhaseSummaries {
    unsigned sharedCount = 0, independentCount = 0;
    PHOrbPhaseStats values[PHOrbTypes * PHOrbTypes]{};

    const PHOrbPhaseStats *forGrid(unsigned shared, unsigned independent) const noexcept {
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
