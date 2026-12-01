#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <math.h>

// Baseline heart-heal estimate, not a native receipt or a survival bound.
// normal/four are the sums of each member's own effective RCV contribution;
// the four coefficient includes ONLY that owner's heart-four awakenings.
// Positive orb enhancement, badge bonuses, skyfall and auto-heal are omitted.
typedef struct {
    double normal, four;
    uint64_t signature;
    bool known;
} PHOrbHealingState;

typedef struct {
    double normal, four;
    uint32_t target; // Missing HP, a capped preference; never a release goal.
} PHOrbHealingObjective;

static inline bool PHOrbHealingValid(PHOrbHealingObjective h) {
    return h.target && isfinite(h.normal) && isfinite(h.four) &&
        h.normal >= 0 && h.four >= h.normal && h.four <= 1e15;
}

static inline double PHOrbHeartGroupEstimate(PHOrbHealingObjective h, unsigned count) {
    if (!PHOrbHealingValid(h) || count < 3 || count > 42) return 0;
    return (count == 4 ? h.four : h.normal) * (1.0 + .25 * (count - 3));
}

static inline uint32_t PHOrbHealingEstimate(double groups, unsigned combos) {
    if (!combos || !isfinite(groups) || groups <= 0) return 0;
    const double value = groups * (1.0 + .25 * (combos - 1));
    return value >= UINT32_MAX ? UINT32_MAX : (uint32_t)floor(value);
}
