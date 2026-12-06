#pragma once
#include "PHOrbModel.h"
#include <algorithm>
#include <cmath>
#include <climits>

struct PHOrbMasterOutput {
    double baseline=0;
    unsigned followUpBasisPoints=0;
    uint32_t requiredFrames=0;
    bool timingKnown=false, active=false;
};

// Called outside layout caches. Identical final boards reached by different
// drags must not share a time-qualified multiplier. Five-color gravity damage
// stays in its own unit; it is never added to ATK or used as a kill proof.
inline PHOrbMasterOutput PHOrbMasterOutputForFrames(const PHOrbEvaluation &value,
    const PHOrbMasterTiming &timing, uint32_t frames, bool durationKnown=true) {
    PHOrbMasterOutput out;
    out.baseline=value.attackUntimedBaseline;
    out.requiredFrames=frames;
    out.timingKnown=durationKnown && timing.known && timing.limitFrames>0 && timing.limitFrames<=600;
    out.active=out.timingKnown && value.masterAwakenings && value.masterColors>=4 && frames<=timing.limitFrames;
    if (out.active) {
        out.baseline=value.masterAttackBaseline;
        if (value.masterColors==5) out.followUpBasisPoints=std::min(10000u,500u*value.masterAwakenings);
    }
    return out;
}

inline PHOrbMasterOutput PHOrbMasterOutputForRoute(const PHOrbEvaluation &value,
    const PHOrbMasterTiming &timing, unsigned moves, unsigned takes=0, bool multi=false) {
    const unsigned wait=multi ? timing.multiWaitFrames : timing.singleWaitFrames;
    const uint64_t frames=uint64_t(timing.elapsedFrames)+uint64_t(moves)*timing.framesPerMove+
        uint64_t(takes)*wait+(multi ? (uint64_t(takes)+1)*timing.settleFrames : 0)+timing.releaseFrames;
    return PHOrbMasterOutputForFrames(value,timing,uint32_t(std::min(uint64_t(UINT32_MAX),frames)),
        timing.framesPerMove && timing.releaseFrames && (!takes || wait) && (!multi || timing.settleFrames) &&
        moves<=PHOrbMaxSteps && takes<=PHOrbRouteMaxFishingExchanges && frames<=UINT32_MAX);
}

inline void PHOrbApplyMasterOutput(PHOrbEvaluation &value, const PHOrbMasterTiming &timing,
    const PHOrbMasterOutput &out) {
    value.attackBaseline=out.baseline;
    value.masterRequiredFrames=out.requiredFrames; value.masterLimitFrames=timing.limitFrames;
    value.masterTimingKnown=out.timingKnown; value.masterActive=out.active;
    value.masterFollowUpBasisPoints=uint16_t(out.followUpBasisPoints);
}

inline void PHOrbApplyMasterRoute(PHOrbEvaluation &value, const PHOrbMasterTiming &timing,
    unsigned moves, unsigned takes=0, bool multi=false) {
    if (!value.masterAwakenings) return;
    PHOrbApplyMasterOutput(value,timing,PHOrbMasterOutputForRoute(value,timing,moves,takes,multi));
}

// Live boundary: take the more conservative native and monotonic elapsed
// times, then reserve release acknowledgement. Loss of this optional benefit
// does not weaken hard goals or interrupt an otherwise legal gesture.
inline void PHOrbApplyMasterRelease(PHOrbEvaluation &value, const PHOrbMasterClock &clock,
    unsigned fps, double elapsedSeconds, unsigned releaseFrames) {
    PHOrbMasterTiming timing{}; timing.limitFrames=clock.limitFrames;
    timing.known=clock.known && !clock.finalized && fps>=15 && fps<=120 &&
        std::isfinite(elapsedSeconds) && elapsedSeconds>=0 && elapsedSeconds<=500 && releaseFrames>0;
    const unsigned wall=timing.known ? unsigned(std::ceil(elapsedSeconds*fps)) : 0;
    const unsigned frames=std::max(unsigned(clock.elapsedFrames),wall)+releaseFrames;
    if (value.masterAwakenings) PHOrbApplyMasterOutput(value,timing,PHOrbMasterOutputForFrames(value,timing,frames));
}
