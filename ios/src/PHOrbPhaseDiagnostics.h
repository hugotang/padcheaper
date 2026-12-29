#pragma once
#include "PHOrbModel.h"

// One frozen prediction. The consumer applies the goal's first-wave policy.
struct PHOrbPhaseSummary {
    uint8_t firstWaveColors, allWaveColors;
    uint8_t pureColumnGroups[PHOrbBasicTypes];
};

// Shared phase is the outer loop, independent source phase the inner loop.
// Publish the dimensions only once every entry has been verified.
struct PHOrbPhaseSummaries {
    unsigned sharedCount = 0, independentCount = 0;
    PHOrbPhaseSummary values[PHOrbTypes * PHOrbTypes]{};

    const PHOrbPhaseSummary *forGrid(unsigned shared, unsigned independent) const noexcept {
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
