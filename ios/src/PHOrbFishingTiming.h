#pragma once
#include "PHOrbTimedFishing.h"
#include <algorithm>
#include <climits>
#include <numeric>

constexpr unsigned PHOrbFishingMinimumCountdown = 6;

// A stable source can be sampled every native frame. If the desired color is
// absent, at most N-1 ticks remain. If it is present but its safe input window
// has just closed, at most minimumCountdown-1 frames plus N-1 periods remain.
// One extra frame covers the tick/read boundary (plus one conservative frame).
// This bound holds for EVERY source color, including a newly settled donor;
// it never projects a stale phase across travel or relies on a future donor.
// Settling, moves, input and release are charged separately by the caller.
inline uint32_t PHOrbFishingWaitUpperFrames(unsigned table, const PHOrbTimedFishingTiming &timing) {
    if (!table || (table & ~63u) || !timing.spinnerPeriodFrames ||
        timing.minimumTakeCountdown > timing.spinnerPeriodFrames) return 0;
    unsigned colors = 0;
    for (unsigned c = 0; c < 6; ++c) colors += (table >> c) & 1u;
    if (colors < 2) return 0;
    if (!timing.minimumTakeCountdown) return colors * timing.spinnerPeriodFrames;
    return (colors - 1) * timing.spinnerPeriodFrames + timing.minimumTakeCountdown + 1;
}

// A hazard exit can accept several proved entry colors. Count enabled but
// unusable colors across the wrap, including a just-closed input window.
inline uint32_t PHOrbHazardEntryWaitFrames(unsigned table, unsigned takeColors,
    const PHOrbTimedFishingTiming &timing) {
    if (!timing.allowDonorWindow || !timing.minimumTakeCountdown || !takeColors ||
        (takeColors & ~table) || !PHOrbFishingWaitUpperFrames(table,timing)) return 0;
    unsigned gap = 0, longest = 0;
    for (unsigned i = 0; i < 2 * PHOrbBasicTypes; ++i) {
        const auto bit = 1u << (i % PHOrbBasicTypes);
        if (!(table & bit)) continue;
        gap = (takeColors & bit) ? 0 : gap + 1;
        longest = std::max(longest,gap);
    }
    return longest * timing.spinnerPeriodFrames + timing.minimumTakeCountdown + 1;
}

// The native color table advances to the next set bit, wrapping at heart.
// Equal colors mean a complete cycle when the current window has closed.
inline unsigned PHOrbFishingTicks(unsigned table, unsigned color, unsigned target) {
    if (color >= PHOrbBasicTypes || target >= PHOrbBasicTypes ||
        !(table & (1u << color)) || !(table & (1u << target))) return 0;
    unsigned ticks = 0;
    do {
        color = (color + 1) % PHOrbBasicTypes;
        if (table & (1u << color)) ++ticks;
    } while (color != target);
    return ticks;
}

// Live, settled source only. During a return the token can already have
// advanced. If the remaining moves could miss this window, reserve all phases.
inline uint32_t PHOrbFishingObservedWaitFrames(unsigned table, unsigned color, unsigned target,
    unsigned countdown, const PHOrbTimedFishingTiming &timing, unsigned movesToEntry = 0) {
    const auto upper = PHOrbFishingWaitUpperFrames(table,timing);
    const unsigned ticks = PHOrbFishingTicks(table,color,target);
    if (!upper || !ticks || !timing.minimumTakeCountdown || countdown > timing.spinnerPeriodFrames) return UINT32_MAX;
    const uint64_t needed = uint64_t(movesToEntry) * timing.framesPerMove + timing.minimumTakeCountdown;
    if (color == target && countdown >= timing.minimumTakeCountdown) return needed <= countdown ? 0 : upper;
    const unsigned untilTarget = countdown + (ticks - 1) * timing.spinnerPeriodFrames;
    if (movesToEntry && needed >= untilTarget + timing.spinnerPeriodFrames) return upper;
    return untilTarget + 1;
}

// The exit installs a known donor, without resetting the shared countdown.
// It can skip ticks while moving. After settling, d enabled ticks take at
// most d periods. Even if the first tick occurs immediately, the target
// window stays open through d periods minus the input margin. Charge travel
// and settling separately and use the shorter wait only inside that window.
inline uint32_t PHOrbFishingReturnWaitFrames(unsigned table, unsigned leave, unsigned take,
    unsigned returnMoves, const PHOrbTimedFishingTiming &timing) {
    const auto upper = PHOrbFishingWaitUpperFrames(table,timing);
    if (!upper || !timing.allowDonorWindow || !timing.minimumTakeCountdown || leave == take || !returnMoves) return upper;
    const unsigned window = PHOrbFishingTicks(table,leave,take) * timing.spinnerPeriodFrames;
    const uint64_t needed = uint64_t(returnMoves) * timing.framesPerMove + timing.minimumTakeCountdown;
    return needed < window ? window + 1 : upper;
}

inline PHOrbTimedFishingReservation PHOrbFishingBudget(unsigned moves, unsigned takes,
    uint32_t wait, const PHOrbTimedFishingTiming &timing) {
    if ((takes && !wait) || !timing.remainingFrames || !timing.framesPerMove || !timing.settleFramesPerWait ||
        !timing.inputAndCaptureFrames || takes > PHOrbRouteMaxFishingExchanges) return {};
    const uint64_t move = uint64_t(moves) * timing.framesPerMove;
    if (move > UINT32_MAX) return {};
    const uint64_t settle = (uint64_t(takes) + 1) * timing.settleFramesPerWait;
    const uint64_t required = move + wait + settle + timing.inputAndCaptureFrames;
    if (required > UINT32_MAX) return {};
    return {true,required < timing.remainingFrames,uint32_t(move),uint32_t(wait),0,
        uint32_t(settle),uint32_t(required)};
}

// Without an exchange list there is no verified donor order.
inline PHOrbTimedFishingReservation PHOrbFishingReservation(unsigned table, unsigned moves,
    unsigned takes, const PHOrbTimedFishingTiming &timing) {
    const auto upper = PHOrbFishingWaitUpperFrames(table,timing);
    if (!upper || takes > PHOrbRouteMaxFishingExchanges) return {};
    return PHOrbFishingBudget(moves,takes,takes * upper,timing);
}

// The wait schedule depends on the verified exchanges and pacing, not the
// remaining clock. Session still needs it to explain an exhausted clock.
template <typename Exchange>
inline bool PHOrbFishingRouteWaits(unsigned table, unsigned moves, const Exchange *exchanges,
    unsigned takes, const PHOrbTimedFishingTiming &timing, uint32_t (&waits)[PHOrbRouteMaxFishingExchanges]) {
    const auto upper = PHOrbFishingWaitUpperFrames(table,timing);
    if (!upper || !exchanges || moves > PHOrbMaxSteps || takes > PHOrbRouteMaxFishingExchanges) return false;
    unsigned taken = 0, returned = 0, previousExit = 0;
    for (unsigned i = 0; i < takes; ++i) {
        const auto &change = exchanges[i];
        if (change.entry <= previousExit || change.exit != change.entry + 1 || change.exit > moves ||
            change.take >= PHOrbBasicTypes || change.leave >= PHOrbBasicTypes) return false;
        taken |= 1u << change.take;
        returned |= 1u << change.leave;
        if ((taken & returned) || ((taken | returned) & ~table)) return false;
        waits[i] = i ? PHOrbFishingReturnWaitFrames(table,exchanges[i-1].leave,change.take,
            change.entry - previousExit,timing) : upper;
        previousExit = change.exit;
    }
    return true;
}

template <typename Exchange>
inline PHOrbTimedFishingReservation PHOrbFishingRouteReservation(unsigned table, unsigned moves,
    const Exchange *exchanges, unsigned takes, const PHOrbTimedFishingTiming &timing) {
    uint32_t waits[PHOrbRouteMaxFishingExchanges]{};
    if (!PHOrbFishingRouteWaits(table,moves,exchanges,takes,timing,waits)) return {};
    const uint32_t total = std::accumulate(waits,waits + takes,0u);
    auto result = PHOrbFishingBudget(moves,takes,total,timing);
    if (result.valid) std::copy_n(waits,takes,result.waitFramesByTake);
    return result;
}

// Each returned hazard must settle and enter the color table on a native
// tick, even at the last exit. Reserve that tick separately from the entry
// window. The common budget covers one settle per donor plus final capture.
inline PHOrbTimedFishingReservation PHOrbHazardFishingReservation(unsigned table, const PHOrbRoute &route,
    const PHOrbTimedFishingTiming &timing) {
    const unsigned takes = route.fishingExchangeCount;
    if (!takes || takes > PHOrbRouteMaxHazardReturns || route.count < 3 || route.count > PHOrbMaxSteps + 1 ||
        (takes == 1 && route.hazardTakeColors[1])) return {};
    uint32_t waits[PHOrbRouteMaxHazardReturns]{};
    unsigned previousExit = 0;
    for (unsigned i = 0; i < takes; ++i) {
        const auto &change = route.fishingExchanges[i];
        const unsigned colors = route.hazardTakeColors[i];
        if (change.entry <= previousExit || change.exit != change.entry + 1 || change.exit >= route.count ||
            change.take >= PHOrbBasicTypes || !(colors & (1u << change.take)) ||
            change.leave < PHOrbJammer || change.leave > PHOrbBomb) return {};
        const auto entry = PHOrbHazardEntryWaitFrames(table,colors,timing);
        if (!entry) return {};
        waits[i] = entry + timing.spinnerPeriodFrames + 1;
        previousExit = change.exit;
    }
    const auto total = std::accumulate(waits,waits + takes,0u);
    auto result = PHOrbFishingBudget(route.count - 1,takes,total,timing);
    if (result.valid) std::copy_n(waits,takes,result.waitFramesByTake);
    return result;
}

inline unsigned PHOrbFishingStepLimitForWait(unsigned takes, uint32_t wait,
    const PHOrbTimedFishingTiming &timing, unsigned stepLimit) {
    const auto fixed = PHOrbFishingBudget(0,takes,wait,timing);
    if (!fixed.fits) return 0;
    return std::min(stepLimit,(timing.remainingFrames - fixed.requiredFrames - 1) / timing.framesPerMove);
}

inline unsigned PHOrbFishingStepLimit(unsigned table, unsigned takes,
    const PHOrbTimedFishingTiming &timing, unsigned stepLimit) {
    const auto upper = PHOrbFishingWaitUpperFrames(table,timing);
    if (!upper || takes > PHOrbRouteMaxFishingExchanges) return 0;
    return PHOrbFishingStepLimitForWait(takes,takes * upper,timing,stepLimit);
}

// Count-only admission is optimistic. The first take pays all phases, each
// return needs at least one enabled tick. This never authorizes a gesture.
inline unsigned PHOrbFishingExchangeLimit(unsigned table, const PHOrbTimedFishingTiming &timing, unsigned stepLimit) {
    const auto upper = PHOrbFishingWaitUpperFrames(table,timing);
    if (!upper) return 0;
    unsigned fastest = upper;
    if (timing.allowDonorWindow && timing.minimumTakeCountdown) {
        const uint64_t needed = uint64_t(timing.framesPerMove) + timing.minimumTakeCountdown;
        const uint64_t ticks = needed / timing.spinnerPeriodFrames + 1;
        fastest = unsigned(std::min<uint64_t>(upper,ticks * timing.spinnerPeriodFrames + 1));
    }
    for (unsigned n = PHOrbRouteMaxFishingExchanges; n; --n) {
        const unsigned wait = upper + (n - 1) * fastest;
        if (2 * n <= stepLimit && PHOrbFishingBudget(2 * n,n,wait,timing).fits) return n;
    }
    return 0;
}
