#pragma once
#include "PHOrbAssistFishing.h"

// Shared ordinary/recovery multi-take planner. One selected spinner is used
// per route; other spinner cells remain blocked. The selected cell's color is
// evaluated independently of the untouched cells' shared phase, so no stale
// pre-exchange phase correlation authorizes native input. A result alone is
// not device timing evidence: every exchange still needs live confirmation.
using PHOrbMultiFishingPlan = PHOrbAssistFishingPlan;
using PHOrbMultiFishingInventory = PHOrbAssistFishingInventory;
using PHOrbMultiFishingRoute = PHOrbAssistFishingRoute;
using PHOrbMultiFishingResult = PHOrbAssistFishingResult;
constexpr unsigned PHOrbMultiFishingMaxExchanges = PHOrbAssistFishingMaxExchanges;
constexpr unsigned PHOrbMultiFishingMaxGeometryExtra = 6, PHOrbMultiFishingMaxGeometryPlans = 4;
constexpr unsigned PHOrbMultiFishingMaxGeometryStates = 512;

// nullptr keeps the complete ordinary goal set; a non-null recovery must be
// valid and active, and adds only currently eligible recovery L allocations.
// Nonbasic stationary/moved tokens are retained and evaluated under the normal
// poison/bomb policy, never treated as donors or allowed to enter the spinner.
// Thorns require options.allowThornFishing. Their metadata follows tokens,
// including basic-color spinner changes. Every target contact consumes the
// current HP budget; all terminal phases must satisfy the chosen heart policy.
// Session authorizes this opt-in only in ordinary single-player.
// Optional geometry expansion normally adds up to two exchanges per selected
// passing inventory. A proven exact-T/Four separator shortage may use the wider
// allowance, still within six total. Baseline order/slots stay intact; extras
// share the original state/time limits and use at most four free slots.
// 5x4 exact T + other-color Four reserves lanes for goal-only and neutral-only
// takes, and keeps distinct shape layouts within exchange-stage beam lanes.
// Neither heuristic proves reachability; final replay/all-phase checks decide.
PHOrbMultiFishingInventory PHOrbPlanMultiFishing(const PHOrbBoard &board, const PHOrbSolveOptions &options,
    const PHOrbAssistRecoveryState *recovery = nullptr,
    unsigned maxExchanges = PHOrbMultiFishingMaxExchanges, unsigned geometryExtraExchanges = 0) noexcept;
bool PHOrbReplayMultiFishing(const PHOrbBoard &board, const PHOrbMultiFishingRoute &route,
    unsigned through, PHOrbBoard &result) noexcept;
bool PHOrbEvaluateMultiFishing(const PHOrbBoard &board, const PHOrbMultiFishingRoute &route,
    const PHOrbSolveOptions &options, const PHOrbAssistRecoveryState *recovery,
    PHOrbEvaluation &result) noexcept;
// A fully replayed final board no longer preserves the selected spinner's
// original phase relation. Evaluate every selected color against every shared
// phase of untouched spinners, retaining the complete supplied goal set.
// This is route verification, not proof of live settling or input permission.
bool PHOrbEvaluateMultiFishingBoard(const PHOrbBoard &board, unsigned fishCell,
    const PHOrbSolveOptions &options, PHOrbEvaluation &result) noexcept;
// The first take uses the all-phase bound. Directed returns depend on the
// verified exchange order and travel. Zero minimumTakeCountdown retains the
// legacy full-cycle assumption for offline callers.
PHOrbTimedFishingReservation PHOrbReserveMultiFishing(const PHOrbBoard &board,
    const PHOrbMultiFishingRoute &route, const PHOrbTimedFishingTiming &timing) noexcept;
// Time-feasible retained geometry plans reserve one third of the remaining
// search time after inventory planning. Baseline plans run first; unused time
// is lent to geometry. This reallocates the same deadline, not extra CPU time.
// For the narrow monochrome T + donor Four case, a static exact-group proof
// can return NoRoute before search with exactGeometryBound and a necessary
// minimumExchangesLowerBound. This does not raise the six-exchange limit.
// If a valid tick-assisted route is already in hand, search only for a full
// L recovery. The original native evidence remains authoritative at replay.
PHOrbSolveStatus PHOrbSolveMultiFishing(const PHOrbBoard &board, const PHOrbSolveOptions &options,
    const PHOrbAssistRecoveryState *recovery, const PHOrbTimedFishingTiming &timing, unsigned maxExchanges,
    const std::atomic_bool &cancel, PHOrbMultiFishingResult &result, unsigned geometryExtraExchanges = 0,
    bool requireFullAssist = false) noexcept;

// A second return or an optional detour must preserve the already proved
// safety, Combo, first-wave healing and effective member attack quality.
inline bool PHOrbPreservesHazardQuality(const PHOrbEvaluation &candidate, const PHOrbEvaluation &retained) {
    return candidate.goalsMet && candidate.hazardsSafe && retained.goalsMet && retained.hazardsSafe &&
        candidate.poisonErased <= retained.poisonErased && candidate.mortalPoisonErased <= retained.mortalPoisonErased &&
        candidate.combos >= retained.combos && candidate.firstWaveCombos >= retained.firstWaveCombos &&
        candidate.heartFours >= retained.heartFours && candidate.heartMatches >= retained.heartMatches &&
        candidate.heartRecoveryUnits >= retained.heartRecoveryUnits && candidate.healingProgress >= retained.healingProgress &&
        (!retained.attackPreference || (candidate.attackBaseline >= retained.attackBaseline &&
            candidate.masterFollowUpBasisPoints >= retained.masterFollowUpBasisPoints &&
            candidate.attackShapeValue >= retained.attackShapeValue));
}

inline bool PHOrbImprovesHazards(const PHOrbEvaluation &candidate, const PHOrbEvaluation &retained) {
    return PHOrbPreservesHazardQuality(candidate,retained) &&
        (candidate.remainingHazards < retained.remainingHazards || candidate.poisonErased < retained.poisonErased ||
            candidate.mortalPoisonErased < retained.mortalPoisonErased);
}

// Ordinary solo only. Carry up to two eligible hazards to options.fishCell,
// reserving a settled native conversion after every exit. Each take mask is
// valid in combination with every other take and every independent release
// phase. An optional baseline requires a strict improvement over an already
// safe route. Only a complete, safe, time-feasible result supplies a route.
PHOrbSolveStatus PHOrbSolveHazardFishing(const PHOrbBoard &board, const PHOrbSolveOptions &options,
    const PHOrbTimedFishingTiming &timing, const std::atomic_bool &cancel, PHOrbRoute &route,
    const PHOrbEvaluation *baseline = nullptr) noexcept;
