#pragma once
#include "PHOrbSolver.h"
#include <algorithm>

// Session search-attempt policy only. This never changes goals, authorizes input or
// infers a deadline from wall time when the solver returned no candidate.
enum class PHOrbSoloRetryDecision { Ineligible, SearchCompleted, Retry };

// Each approved solo Auto tier has a fresh ordinary search. Only the time
// beyond that base draws on the same turn's remaining supplement. Use actual
// elapsed worker time, so inventory rejections leave time for real exchanges.
struct PHOrbSoloSearchBudget {
    unsigned baseMS;
    unsigned supplementMS;
    bool reserveForFallback = false;

    // Keep the next tier able to fish even after its full ordinary search.
    // A further tier can reserve at most half of the remaining supplement.
    unsigned fallbackMS() const {
        return reserveForFallback ? std::min(baseMS, supplementMS) / 2 : 0;
    }
    unsigned remainingMS(uint64_t elapsedMS) const {
        const unsigned total = baseMS + supplementMS - fallbackMS();
        return elapsedMS < total ? total - unsigned(elapsedMS) : 0;
    }
    unsigned carryMS(uint64_t elapsedMS) const {
        const unsigned total = baseMS + supplementMS;
        return elapsedMS < total ? std::min(supplementMS, total - unsigned(elapsedMS)) : 0;
    }
    // Retrying restarts the beam. A few ms of rounding or unused time at a
    // deadline should not buy a near-identical pass at the expense of takes.
    static unsigned minimumRetryMS(unsigned previousMS) {
        return previousMS + (previousMS + 3) / 4;
    }
    // Reserve one initial share for each pending colour and the multi-take
    // stage. Cells in that last stage still split one shared pass deadline.
    unsigned initialMS(uint64_t elapsedMS, unsigned pending) const {
        const unsigned left = remainingMS(elapsedMS);
        // A final fishing pass with no room for a longer retry can use its
        // whole balance at once instead of stranding up to one base slice.
        if (!pending && left < baseMS + minimumRetryMS(baseMS)) return std::min(left, PHOrbSoloRetryMilliseconds);
        return std::min(baseMS, left / (1 + pending));
    }
    unsigned retryMS(uint64_t elapsedMS, unsigned previousMS, unsigned pending) const {
        const unsigned left = remainingMS(elapsedMS);
        const unsigned reserved = pending * std::min(baseMS, left / (1 + pending));
        const unsigned limit = std::min(PHOrbSoloRetryMilliseconds, left - reserved);
        return limit >= minimumRetryMS(previousMS) ? limit : 0;
    }
};

static inline bool PHOrbHasSearchCandidate(PHOrbSolveStatus status, const PHOrbRoute &route) {
    return route.count >= 2 && route.count <= PHOrbMaxSteps + 1 &&
        (status == PHOrbSolveStatus::Solved || status == PHOrbSolveStatus::GoalsUnmet || status == PHOrbSolveStatus::Unsafe);
}

static inline PHOrbSoloRetryDecision PHOrbDecideSoloRetry(bool solo, bool assistCandidates,
    bool cancelled, unsigned initialBudgetMS, PHOrbSolveStatus status, const PHOrbRoute &route) {
    if (!solo || assistCandidates || cancelled || initialBudgetMS >= PHOrbSoloRetryMilliseconds ||
        (status != PHOrbSolveStatus::GoalsUnmet && status != PHOrbSolveStatus::Unsafe) ||
        route.count < 2 || route.count > PHOrbMaxSteps + 1) return PHOrbSoloRetryDecision::Ineligible;
    return route.deadlineReached ? PHOrbSoloRetryDecision::Retry : PHOrbSoloRetryDecision::SearchCompleted;
}

static inline unsigned PHOrbScarceFourRetryFocus(const PHOrbBoard &board, const PHOrbGoalSet &goals, const PHOrbRoute &prior) {
    if (goals.count != PHOrbBasicTypes || prior.goalCount != goals.count || !prior.hazardsSafe || prior.goalsMet ||
        !board.spinnerMask || (board.spinnerMask & (board.spinnerMask - 1)) || !PHOrbBoardValid(&board) ||
        PHOrbSpinnerVariants(&board) <= 1 || board.unmatchableColors) return PHOrbMaxGoals;
    unsigned seen = 0, focus = PHOrbMaxGoals, widest = 0;
    for (unsigned index = 0; index < goals.count; ++index) {
        const auto &goal = goals.items[index];
        if (goal.kind != PHOrbGoalFour || goal.count != 1 || goal.length || !goal.colors || goal.colors > 32 ||
            (goal.colors & (goal.colors - 1)) || (seen & goal.colors)) return PHOrbMaxGoals;
        seen |= goal.colors;
        if (prior.goalHits[index]) continue;
        unsigned count = 0, left = board.width, right = 0, top = board.height, bottom = 0;
        for (unsigned cell = 0; cell < unsigned(board.width) * board.height; ++cell) {
            if ((board.spinnerMask & (UINT64_C(1) << cell)) || (1u << board.types[cell]) != goal.colors) continue;
            ++count;
            left = std::min(left,cell % board.width); right = std::max(right,cell % board.width);
            top = std::min(top,cell / board.width); bottom = std::max(bottom,cell / board.width);
        }
        if (count != 4) continue;
        const unsigned spread = (right - left) + (bottom - top);
        if (focus == PHOrbMaxGoals || spread > widest) { focus = index; widest = spread; }
    }
    return focus;
}

// Multi-take fishing splits one budget across spinner cells, inventory plans
// and a geometry reserve, so a short slice can stop a plan's beam before it
// reaches full depth (2026-11-08 Himmel log: 400 ms per cell failed, the same
// board solved in ~250 ms once a plan had the time). A solo board, whose move
// timer starts only at the grab, may retry the cells once with a longer share
// when any attempt was cut by time. Completed searches, cancelled
// or multiplayer searches and an already extended budget never retry.
static inline bool PHOrbShouldRetryMultiFishing(bool solo, bool cancelled, unsigned initialBudgetMS,
    bool solved, bool timeLimited) {
    return solo && !cancelled && !solved && timeLimited && initialBudgetMS < PHOrbSoloRetryMilliseconds;
}

// A required-take baseline keeps its full retry share (the Himmel regression).
// A zero-take baseline does not repair inventory or geometry by itself: retain
// interrupted layout alternatives instead of retrying only ordinary movement.
// This is per spinner entry, so one entry cannot suppress another's plans.
static inline bool PHOrbRetryFishingGeometry(unsigned minimumExchanges, unsigned geometryExpired,
    unsigned geometrySkipped, bool geometryDeadline) {
    return minimumExchanges == 0 && (geometryExpired || geometrySkipped || geometryDeadline);
}

// Keep a useful failed candidate for diagnostics, without treating it as an
// executable result. The session still replays it and checks all input gates.
// On equal progress retain the later attempt so an extended search is visible.
// When both attempts use identical goals, compare progress within each clause
// too: four of five colours must not be replaced by three merely because both
// candidates completed the separate heart clause.
static inline bool PHOrbComparableSearchGoals(const PHOrbGoalSet &a, const PHOrbGoalSet &b) {
    return a.count && PHOrbSameSolveGoals(a,b) &&
        std::all_of(a.items,a.items+a.count,[](const auto &g) { return g.count != 0; });
}
static inline unsigned PHOrbSearchFirstWaveComboProgress(const PHOrbRoute &route, const PHOrbGoalSet &goals) {
    const unsigned required = goals.minimumFirstWaveCombos;
    return required ? 4096u * (route.firstWaveCombos < required ? route.firstWaveCombos : required) / required : 0;
}
static inline unsigned PHOrbSearchGoalProgress(const PHOrbRoute &route, const PHOrbGoalSet &goals) {
    if (goals.count > PHOrbMaxGoals) return 0;
    unsigned progress = PHOrbSearchFirstWaveComboProgress(route,goals);
    for (unsigned g = 0; g < goals.count; ++g) {
        const unsigned required = goals.items[g].count, hits = route.goalHits[g];
        if (!required) return 0;
        progress += 4096u * (hits < required ? hits : required) / required;
    }
    return progress;
}
static inline bool PHOrbPreferSearchCandidate(PHOrbSolveStatus status, const PHOrbRoute &candidate,
    PHOrbSolveStatus selectedStatus, const PHOrbRoute &selected,
    const PHOrbGoalSet *candidateGoals = nullptr, const PHOrbGoalSet *selectedGoals = nullptr) {
    if (!PHOrbHasSearchCandidate(status, candidate)) return false;
    if (status == PHOrbSolveStatus::Solved && candidate.goalsMet && candidate.hazardsSafe) return true;
    if (selectedStatus == PHOrbSolveStatus::Solved && selected.goalsMet && selected.hazardsSafe) return false;
    if (!PHOrbHasSearchCandidate(selectedStatus, selected)) return true;
    if (candidate.hazardsSafe != selected.hazardsSafe) return candidate.hazardsSafe;
    if (candidateGoals && selectedGoals && PHOrbComparableSearchGoals(*candidateGoals,*selectedGoals) &&
        candidate.goalCount == candidateGoals->count && selected.goalCount == selectedGoals->count &&
        candidateGoals->minimumFirstWaveCombos) {
        const unsigned a = PHOrbSearchFirstWaveComboProgress(candidate,*candidateGoals);
        const unsigned b = PHOrbSearchFirstWaveComboProgress(selected,*selectedGoals);
        if (a != b) return a > b;
    }
    if (candidate.matchedGoals != selected.matchedGoals) return candidate.matchedGoals > selected.matchedGoals;
    if (candidateGoals && selectedGoals && PHOrbComparableSearchGoals(*candidateGoals,*selectedGoals) &&
        candidate.goalCount == candidateGoals->count && selected.goalCount == selectedGoals->count) {
        const unsigned a = PHOrbSearchGoalProgress(candidate,*candidateGoals);
        const unsigned b = PHOrbSearchGoalProgress(selected,*selectedGoals);
        if (a != b) return a > b;
    }
    return true;
}

// Each fishing colour gets its own deadline decision. A failed ordinary
// inventory check says nothing about whether the later fishing search timed
// out. The callback records/selects each attempt with these exact options.
template <typename Attempt, typename RetryBudget = unsigned (*)()>
static inline void PHOrbSearchWithSoloRetry(PHOrbSolveOptions options, bool solo, bool assistCandidates,
    const std::atomic_bool &cancel, Attempt attempt, RetryBudget retryBudget = [] { return PHOrbSoloRetryMilliseconds; }) {
    if (cancel.load(std::memory_order_relaxed)) return;
    PHOrbRoute candidate{};
    const auto status = attempt(options, candidate, false);
    if (PHOrbDecideSoloRetry(solo, assistCandidates, cancel.load(std::memory_order_relaxed),
            options.milliseconds, status, candidate) != PHOrbSoloRetryDecision::Retry) return;
    const unsigned extended = retryBudget();
    if (extended <= options.milliseconds || cancel.load(std::memory_order_relaxed)) return;
    options.milliseconds = extended;
    candidate = {};
    attempt(options, candidate, true);
}
