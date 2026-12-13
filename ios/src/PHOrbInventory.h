#pragma once
#include "PHOrbModel.h"
#include <algorithm>
#include <iterator>

// Upper bound on actual groups of existing orbs, conditional on the required
// group sizes. The caller separately checks each goal's supply and geometry.
template<class Counts>
inline unsigned PHOrbInventoryComboUpper(const Counts &counts, const PHOrbGoalSet &goals,
    unsigned width, unsigned height, unsigned minimum, unsigned blockedColors = 0) {
    unsigned raw = 0;
    for (unsigned c = 0; c < std::size(counts); ++c)
        if (!(blockedColors & (1u << c))) raw += counts[c] / minimum;

    unsigned singleExtra[PHOrbBasicTypes]{}, distinctExtra[PHOrbBasicTypes]{};
    unsigned distinctGroups[PHOrbBasicTypes][PHOrbMaxCells + 1]{};
    unsigned alternativeLoss = 0;
    for (unsigned i = 0; i < goals.count; ++i) {
        const auto &goal = goals.items[i];
        const unsigned length = PHOrbGoalGroupLength(&goal,width,height);
        if (length <= minimum) continue;
        unsigned eligible = 0, spare = 0, largestRemainder = 0, supply = 0;
        for (unsigned c = 0; c < PHOrbBasicTypes; ++c) {
            if (!(goal.colors & ~blockedColors & (1u << c)) || counts[c] < length) continue;
            eligible |= 1u << c;
            const unsigned remainder = counts[c] % minimum;
            spare += remainder;
            largestRemainder = std::max(largestRemainder,remainder);
            supply += counts[c] / length;
        }
        if (!eligible || supply < goal.count) continue; // Report the missing shape/group in its own units.
        const unsigned extra = (length - minimum) * goal.count;
        if (!(eligible & (eligible - 1))) {
            const unsigned c = unsigned(__builtin_ctz(eligible));
            singleExtra[c] = std::max(singleExtra[c],extra);
            // Equal-length fixed-colour clauses may share a removed group;
            // required groups of different lengths cannot overlap.
            const bool fixedColorGroups = goal.colors == eligible &&
                (goal.kind == PHOrbGoalExact || goal.kind == PHOrbGoalL || goal.kind == PHOrbGoalT ||
                    goal.kind == PHOrbGoalCross || goal.kind == PHOrbGoalSquare || goal.kind == PHOrbGoalFour);
            if (fixedColorGroups) {
                distinctGroups[c][length] = std::max(distinctGroups[c][length],unsigned(goal.count));
            }
            if (goal.colors == eligible && (goal.kind == PHOrbGoalL || goal.kind == PHOrbGoalT ||
                goal.kind == PHOrbGoalCross || goal.kind == PHOrbGoalSquare || goal.kind == PHOrbGoalFour))
                distinctExtra[c] += extra;
        } else {
            // Each hit uses a single colour. It cannot pool leftover orbs
            // from two colours, even if either colour alone has the supply.
            const unsigned usableSpare = std::min(spare,goal.count * largestRemainder);
            const unsigned pooledLoss = extra > usableSpare ? (extra - usableSpare + minimum - 1) / minimum : 0;
            alternativeLoss = std::max({alternativeLoss, pooledLoss, goal.count * (length / minimum - 1)});
        }
    }
    unsigned singleLoss = 0;
    for (unsigned c = 0; c < PHOrbBasicTypes; ++c) {
        const unsigned extra = std::max(singleExtra[c],distinctExtra[c]), spare = counts[c] % minimum;
        const unsigned shapeLoss = extra > spare ? (extra - spare + minimum - 1) / minimum : 0;
        unsigned reservedOrbs = 0, reservedGroups = 0;
        for (unsigned length = minimum; length <= PHOrbMaxCells; ++length) {
            reservedOrbs += length * distinctGroups[c][length];
            reservedGroups += distinctGroups[c][length];
        }
        unsigned distinctGroupLoss = 0;
        if (reservedGroups) {
            const unsigned fixedGroupComboUpper = reservedOrbs <= counts[c] ?
                reservedGroups + (counts[c] - reservedOrbs) / minimum : 0;
            const unsigned rawColor = counts[c] / minimum;
            distinctGroupLoss = rawColor > fixedGroupComboUpper ? rawColor - fixedGroupComboUpper : 0;
        }
        singleLoss += std::max(shapeLoss,distinctGroupLoss);
    }
    // Different clauses may reuse equal-sized groups; only unavoidable costs
    // on different colours are additive. Alternatives remain conservative.
    const unsigned loss = std::max(singleLoss,alternativeLoss);
    return raw > loss ? raw - loss : 0;
}
