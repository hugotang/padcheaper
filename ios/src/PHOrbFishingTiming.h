#pragma once
#include "PHOrbTimedFishing.h"
#include <climits>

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

// Only use observed phase at the next entry, after motion has settled. A
// source in motion or one reached after more moves uses the bound above.
inline uint32_t PHOrbFishingObservedWaitFrames(unsigned table, unsigned color, unsigned target,
    unsigned countdown, const PHOrbTimedFishingTiming &timing) {
    if (!PHOrbFishingWaitUpperFrames(table,timing) || !timing.minimumTakeCountdown ||
        countdown > timing.spinnerPeriodFrames || color >= 6 || target >= 6 ||
        !(table & (1u << color)) || !(table & (1u << target))) return UINT32_MAX;
    if (color == target && countdown >= timing.minimumTakeCountdown) return 0;
    unsigned ticks = 0;
    do {
        do { color = (color + 1) % 6; } while (!(table & (1u << color)));
        ++ticks;
    } while (color != target);
    return countdown + (ticks - 1) * timing.spinnerPeriodFrames + 1;
}

inline PHOrbTimedFishingReservation PHOrbFishingReservation(unsigned table, unsigned moves,
    unsigned takes, const PHOrbTimedFishingTiming &timing) {
    const uint32_t waitUpper = PHOrbFishingWaitUpperFrames(table,timing);
    if (!waitUpper || !timing.remainingFrames || !timing.framesPerMove || !timing.settleFramesPerWait ||
        !timing.inputAndCaptureFrames || takes > PHOrbRouteMaxFishingExchanges) return {};
    const uint64_t move = uint64_t(moves) * timing.framesPerMove;
    const uint64_t wait = uint64_t(takes) * waitUpper;
    const uint64_t settle = (uint64_t(takes) + 1) * timing.settleFramesPerWait;
    const uint64_t required = move + wait + settle + timing.inputAndCaptureFrames;
    if (required > UINT32_MAX) return {};
    return {true,required < timing.remainingFrames,uint32_t(move),uint32_t(wait),0,
        uint32_t(settle),uint32_t(required)};
}
