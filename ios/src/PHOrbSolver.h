#pragma once
#include "PHOrbModel.h"
#include "PHOrbMasterRainbow.h"
#include <atomic>
#include <tuple>

inline bool PHOrbSameSolveGoals(const PHOrbGoalSet &a, const PHOrbGoalSet &b) {
    if (a.count > PHOrbMaxGoals || a.count != b.count || a.comboFirstWave != b.comboFirstWave ||
        a.bonusFirstWave != b.bonusFirstWave || a.firstWaveHearts != b.firstWaveHearts ||
        a.minimumFirstWaveCombos != b.minimumFirstWaveCombos) return false;
    for (unsigned i = 0; i < a.count; ++i) {
        const auto &x = a.items[i], &y = b.items[i];
        if (x.kind != y.kind || x.colors != y.colors || x.count != y.count || x.length != y.length) return false;
    }
    return true;
}

struct PHOrbActivityObjective {
    bool firstWaveOnly = false;
    bool comboPriority = false; // Maximize actual first-removal Combo before style/step cost.
    bool comboBeforeAttack = false; // 4P shortage only; safety and required goals still lead.
    bool preferFirstWaveCombos = false; // Rank full-goal routes without changing cascade accounting.
    bool preferHeartFour = false; // Low HP with effective heal awakenings; optional, never a survival bound.
    bool preferHeartThree = false; // Low HP with exactly three available hearts on the current 4P board.
    bool preferHeartRecovery = false; // Low HP and no separate effective heart-four match available; relative factor only.
    bool preferLongMatchAttack = false; // 4P eight-plus goals: effective member output before optional Combo.
    uint8_t colors = 0, linkLength = 12;
    uint16_t comboWeight = 0, rowWeight = 0, linkWeight = 0, stepCost = 0;
    uint8_t linkRewardLimit = 0; // Zero retains the legacy per-group heuristic.
    uint16_t attackWeights[6]{}; // Relative orb contribution, not native damage.
    uint16_t attackRowPercent[6]{};
    uint8_t attackLinkMultiplier = 1, attackLinkComboBonus = 0;
    bool preparation = false; // Exactly one three-orb removal, with no existing-orb cascades.
    uint8_t conversion[6]{0,1,2,3,4,5};
    uint8_t primaryColor = 0, primaryMinimum = 3;
};

// Stage-scoped fixed-team puzzle contracts, separate from positive orb goals.
// Every contract applies to every validated spinner phase and is replayed
// before native input. Counts never predict future skyfall drops or damage.
enum class PHOrbFixedBoardMode { Normal, OneCombo, SixColorStall, FourAttack, LOnly };
struct PHOrbFixedBoardPolicy {
    PHOrbFixedBoardMode mode = PHOrbFixedBoardMode::Normal;
    uint8_t firstColors = 0; // Required basic-color mask in the first removal.
    bool requireHeartFour = false;
    // Fresh native latent41/TPA evidence authorizes these provider colours.
    // Fixed B2 permits fire/wood and one blocked colour/turn. Common solo
    // recovery requires the first native-order four to cover the full effect.
    uint8_t unmatchableRecoveryColors = 0;
    // Explicit burst contract: one first-removal four in EACH basic colour.
    // A total of six fours, or six colours plus only a heart four, is not enough.
    bool requireSixColorFours = false;
    uint8_t forbiddenMatchColors = 0;
    bool generalUnmatchableRecovery = false; // Common solo recovery, separate from the fixed B2 contract.
};

struct PHOrbAttackObjective {
    uint8_t four[5]{}, column[5]{}; // Effective provider weights, not damage.
    bool minimal = false; // Recovery turn: shorten after healing and effective attack shapes tie.
    PHOrbAttackRoster roster{};
    int comboAdjustment=0; // Only bonuses proved by mandatory first-wave goals, minus native debits.
    PHOrbMasterTiming masterTiming{};
};

// The caller opts in only for the current 4P Auto board. A long leader clause
// does not itself supply a useful awakening or authorize a new release goal.
inline bool PHOrbLongMatchAttackPreferred(const PHOrbBoard &board, const PHOrbGoalSet &goals, const PHOrbAttackRoster &roster) {
    if (!roster.known || !roster.signature || !PHOrbGoalsValid(&goals) || !PHOrbDimensionsSupported(board.width,board.height) ||
        board.spinnerMask || (board.minErase && board.minErase!=3) || board.minMatch>3) return false;
    unsigned counts[5]{};
    for (unsigned i=0;i<unsigned(board.width)*board.height;++i)
        if (board.types[i]<5 && !(board.unmatchableColors&(1u<<board.types[i]))) ++counts[board.types[i]];
    for (unsigned g=0;g<goals.count;++g) {
        const auto &goal=goals.items[g];
        if ((goal.kind!=PHOrbGoalMatch && goal.kind!=PHOrbGoalExact) || goal.length<8) continue;
        for (unsigned c=0;c<5;++c) if ((goal.colors&(1u<<c)) && counts[c]>=goal.length) {
            for (const auto &member:roster.members) if (member.attribute[c]>0) {
                if ((roster.rowBonus[c]>0 && counts[c]>=board.width && goal.length>=board.width) ||
                    (member.square>1 && counts[c]>=9 && (goal.kind==PHOrbGoalExact ? goal.length==9 : goal.length<=9)) ||
                    (member.link12>1 && counts[c]>=12 && (goal.kind==PHOrbGoalMatch || goal.length>=12))) return true;
            }
        }
    }
    return false;
}

// Compare only fully replayed routes that satisfy the same turn's requirements.
// Recovery L allocations may express those requirements with different goal lists.
inline auto PHOrbTeamTurnQuality(const PHOrbEvaluation &value, uint32_t thornDamage,
    double baseline, unsigned followUpBasisPoints) {
    return std::make_tuple(-int64_t(thornDamage), -int(value.poisonErased), -int(value.mortalPoisonErased),
        value.healingProgress, baseline, followUpBasisPoints, value.attackShapeValue);
}
inline auto PHOrbTeamTurnQuality(const PHOrbEvaluation &value, uint32_t thornDamage) {
    return PHOrbTeamTurnQuality(value,thornDamage,value.attackBaseline,value.masterFollowUpBasisPoints);
}

struct PHOrbSolveOptions {
    unsigned steps = 32;
    unsigned beam = 256;
    unsigned milliseconds = 350;
    PHOrbGoalSet goals{};
    PHOrbThornState thorns{};
    unsigned recoveryPasses = 1;
    unsigned backtrackLimit = 0;
    bool thornComboPriority = false; // Rank Combo ahead of damage within the same strict survival gates.
    bool allowPoisonWithHeartFour = false; // Team policy: poison and mortal poison may clear with a first-wave heart four in every phase.
    bool allowThornsWithHeartMatch = false; // Team policy: any valid first-wave heart match suffices; never credits healing to the HP budget.
    bool allowThornFishing = false; // Opt-in single-player multi-take planner; same HP/recovery gates.
    bool diagonal = false; // Eight-way gesture moves; never diagonal matching.
    PHOrbActivityObjective activity{}; // Heuristic weights, separate from native scoring.
    PHOrbFixedBoardPolicy fixedBoard{}; // Fixed stage or a fresh common latent-recovery contract.
    // May route through the board's only unlocked spinner once, taking out
    // fishColor. fishCell < 0 keeps every spinner cell closed.
    int fishCell = -1;
    unsigned fishColor = 0;
    // Ordinary explicit goals only: finish on the first safe complete route,
    // without spending the remaining search on extra Combo. All release
    // goals/hazards still apply; this is not a globally shortest-path proof.
    bool stopAtFirstSolution = false;
    unsigned retryFocusGoal = PHOrbMaxGoals;
    PHOrbHealingObjective healing{}; // Optional supported solo baseline; hard goals/hazards always win.
    PHOrbAttackObjective attack{};
    // Session-only effective opt-in: simulate existing orbs, never new drops.
    // A normal board's later shapes are predictions, not a guarantee against
    // new skyfall joining them. Fixed/first-wave/fishing contracts stay strict.
    bool allowCascadeShapes = false;
    // Diagnostic/execution contract: a prediction made with unknown refill
    // does not acquire a native no-skyfall lease. The solver uses known orbs.
    bool cascadeRefillPossible = false;
    // Includes the caller. 0 = auto (2 on iPhone XS, 6 on iPhone 17 Pro, otherwise 4),
    // 1 = serial, 2..8 = explicit upper bound. A busy shared pool uses the caller alone.
    unsigned threads = 0;
    // Session opt-in for ordinary solo Auto after a safe route is retained.
    bool stopStalledAttackAlternatives = false;
};

// Structural gate only; solo/recovery eligibility and optional native
// no-skyfall evidence belong to the session. Ineligible shapes stay strict.
const char *PHOrbCascadeShapesEligibilityReason(const PHOrbBoard &board, const PHOrbSolveOptions &options) noexcept;

enum class PHOrbSearchQuality { Fast, Balanced, Thorough };
PHOrbSolveOptions PHOrbOptionsForQuality(PHOrbSearchQuality quality) noexcept;
// Hardware model used by the automatic worker policy, or "unknown".
const char *PHOrbSolverMachine() noexcept;
// Structural eligibility for colour-guided recovery, not evidence that a
// recovery pass ran or a route exists. Pass/frontier settings and the remaining
// original deadline still apply. Returns eligible, invalid-input, fishing,
// activity, match-rule, unsupported-goal or no-multicolor-goal.
const char *PHOrbColorRecoveryEligibilityReason(const PHOrbBoard &board, const PHOrbSolveOptions &options) noexcept;

enum class PHOrbSolveStatus { Solved, GoalsUnmet, Unsafe, InsufficientOrbs, Cancelled, Invalid, NoRoute, Failed, IncompatibleGoals };
// Explains the necessary inventory check used by search. None does not prove
// a route exists. Fishing includes the unchanged board and one exchange of a
// fixed orb for fishColor; the same exchange must pass every spinner phase.
enum class PHOrbInventoryKind { None, Invalid, ShapeOrbs, MatchRule, GoalCapacity, FishingExchange, ShapeMatchRule, FirstWaveComboCapacity };
struct PHOrbInventoryIssue {
    PHOrbInventoryKind kind = PHOrbInventoryKind::None;
    // phase identifies the first ordinary failure. Fishing may combine
    // different failing phases for different exchanges; it has no one witness.
    unsigned goal = 0, color = 0, required = 0, available = 0, phase = 0, variants = 0;
};
PHOrbInventoryIssue PHOrbInspectInventory(const PHOrbBoard &board, const PHOrbGoalSet &goals) noexcept;
PHOrbInventoryIssue PHOrbInspectInventory(const PHOrbBoard &board, const PHOrbSolveOptions &options) noexcept;
struct PHOrbFishingCandidate {
    unsigned color = 0, comboUpper = 0, firstWaveComboUpper = 0;
    PHOrbInventoryIssue inventory{};
};
struct PHOrbFishingPlan {
    bool valid = false;
    unsigned count = 0, selectedCount = 0;
    PHOrbFishingCandidate candidates[PHOrbBasicTypes]{};
};
// Caller supplies the eligible fishCell; native timing/solo gates stay in the
// session. Consider all goal colours (all table colours for Combo), put those
// passing the exchange bound first, and select at most two. fishColor is output
// here, not an input filter. comboUpper reserves required group sizes and
// ignores placement and route geometry.
PHOrbFishingPlan PHOrbPlanFishing(const PHOrbBoard &board, const PHOrbSolveOptions &options) noexcept;
// Re-evaluate a released board. Shape goals default to the first removal wave;
// WithOptions may opt into predicted cascades of the existing orbs.
// combos/colors/connected-match counts may include deterministic cascades.
// Four means exactly four marked, connected orbs in a line; unmarked same-
// colour neighbours are allowed for all shapes. Ordinary rows and columns may
// include removed branches. Pure and bonus columns require a single column.
// Poison/mortal-poison matches are forbidden by default. An explicit team
// policy permits both poisons when every phase has a first-wave heart four;
// this accepts the team's recovery without estimating healing or poison damage.
// Every bomb must participate in the first removal wave. Spinners share a
// native clock; enumerate every common phase of their validated color cycle
// (up to ten phases), requiring
// every result to meet the goals and hazard policy. Native unmatchable colors,
// minimum runs and minimum connected matches apply to every cascade.
// Routes respect tape/fixed start and avoid spinners. Damaging thorn swaps
// require verified HP, a strict damage budget and a first-wave heart four
// (or a valid heart match in every phase under the explicit team policy).
// The budget ignores healing and resistance; these may improve real outcomes.
bool PHOrbEvaluate(const PHOrbBoard &board, const PHOrbGoalSet &goals, PHOrbEvaluation &result) noexcept;
bool PHOrbEvaluate(const PHOrbBoard &board, const PHOrbGoalSet &goals, PHOrbEvaluation &result,
                   bool allowPoisonWithHeartFour) noexcept;
bool PHOrbEvaluateWithOptions(const PHOrbBoard &board, const PHOrbSolveOptions &options, PHOrbEvaluation &result) noexcept;
inline bool PHOrbThornRecoverySatisfied(const PHOrbEvaluation &result, const PHOrbSolveOptions &options) noexcept {
    return options.allowThornsWithHeartMatch ? result.heartMatches > 0 : result.heartFours > 0;
}
// Explicit multi-exchange routes enumerate the selected spinner independently
// of the untouched cells' common phase; ordinary routes use the shared clock.
// Hazard returns additionally replay the Cartesian product of the declared
// take masks. A representative take alone cannot authorize the route.
bool PHOrbEvaluateRoute(const PHOrbBoard &board, const PHOrbRoute &route, const PHOrbSolveOptions &options,
                        PHOrbEvaluation &result, uint32_t &thornDamage, uint8_t &thornContacts) noexcept;
// Immutable input. The caller owns the search and merge, with optional shared
// helpers for beam expansion. No native/game calls or process exit.
// Recovery passes and at most two saved, discarded frontiers share the original
// deadline; neither changes exact evaluation or the maximum gesture length.
// Intermediate shape repairs may defer their required heart four, but every
// returned candidate still applies the complete release/survival policy.
// Spinner shape searches reuse color-layout scores in a bounded per-pass
// cache. Guided attack directions share a separate original-goal cache within
// this solve, up to 2048 entries across the caller and workers. Contact damage
// and final uncached release checks remain route-specific.
// IncompatibleGoals identifies an impossible shape under the native match
// rules or incompatible row and column requirements. InsufficientOrbs covers
// fixed-color groups, shared lengths and Combo capacity.
// Ordinary quality budgets stay at or below 800 ms. Solo boards may retry a
// timed-out failed search with a longer budget: the solo move timer starts at
// the grab. Completed deterministic passes are not retried just for more time.
// Beam pruning sorts reusable indices and copies only retained/discarded nodes.
// Existing ordinary recovery passes keep their elite quota and may reserve up
// to six diversity slots for strictly better missing-goal progress. This does
// not change the primary beam, release ranking, passes, steps or deadline.
// beamSelection records the last 16 generic pruning rounds (including ordinary
// one-entry fishing, excluding specialised guides/multi-fishing); progress hints
// do not establish solvability.
// beamExpansion reports actual concurrency and extra speculative work. Add
// extraEvaluationCalls/extraCacheHits to the corresponding candidate counts
// when comparing search work across worker limits.
// The 4P first-wave preference enables a geometric bound on ordinary 6x5
// boards. For 15..19 orbs of one colour, fiveGroupGuide can explore up to
// four layouts per orientation inside the same deadline. Only replayed,
// canonically evaluated proposals count toward evaluated/evaluationCalls.
//
// Ordinary multi-colour goals can include single-colour minimum-run Match
// clauses. Spinner cells stay closed. Repairs use fixed donors and aggregate
// shared phases before selecting missing colours. With multiple spinners and
// unknown thorn HP, reserve the final third of an unsuccessful search only
// when holding a thorn opens a fixed run for a required colour. Explore
// distinct starts and scarce-colour progress on simulated gravity boards.
// The hints neither require optional colours nor satisfy exact release goals.
// With an unknown thorn budget, colour recovery uses a separate legal-distance
// graph per initially held thorn; all other thorns stay stationary. Exact
// matching still counts stationary colours and deterministic cascades. Cached
// colour-layout scores are independent of these route-specific hints.
// Multiple spinners with single column/four clauses can use one common
// repair layout per clause, penalizing only marked, phase-compatible borders.
// Ordinary spinner-free shape recovery alternates supply-distance and hole
// priorities within the existing pass budget; best candidates retain primary
// scoring. Evaluation calls can exceed candidate counts when scores are checked
// under both guidance policies. Shape-specific spinner, fishing and activity
// policies remain separate from ordinary colour recovery.
// After ordinary thorn-free square goals fail, up to two extra beams
// use distinct-donor and filled-template guidance in the original remaining
// deadline, focusing the largest remaining group deficit (including count>1).
// squareRecoveryPasses is included in searchPasses, not backtracks.
// Explicit verified no-skyfall shape mode may reserve at most two additional
// beams for actual gravity-board hints. They share the original deadline and
// step limit; cascadeRecoveryPasses is also included in searchPasses.
// Strict six-colour-four ordinary attacks first use at most 48 beams of
// cached per-colour template hints, normally within two thirds of the same
// deadline. Orthogonal exactly-four transport may use the whole original
// budget, including table construction, without extending that deadline.
// A swap updates only its two colours. Stable templates, distinct donor
// costs and layout diversity guide exploration; a winner still requires
// full original shared-phase evaluation and normal route replay. No recorded
// boards or precomputed paths are used.
// Orthogonal passes also reserve endpoint diversity and, for exactly four
// fixed orbs of the rarest colour, use a relaxed continuous-drag distance
// table. Held-colour and other-colour starts have separate tables; construction
// is bounded, cancellable and charged to the original deadline. Other colours
// are interchangeable only in this hint. Full phase evaluation stays exact.
// The general beam gets two thirds of the remaining time, followed by at most
// two segment-repair rounds. Different missing-colour sets supply seeds;
// each edit joins the original endpoints and
// replays its suffix. Tape/spinners remain closed, steps stay bounded, and all
// original phase/release conditions still apply. No thorn/special-orb recovery
// or fishing enters this repair. A missed search remains GoalsUnmet.
// With a validated member baseline, an already complete ordinary route may
// spend the remaining original budget on at most four attack directions.
// Exact/minimum groups may refine to useful shapes; Combo/color triggers also
// participate. Temporary goals guide exploration only. Canonical original
// goals, hazards, healing and full-board output always decide the winner.
// Fishing, latent recovery and activity contracts keep their existing policy.
constexpr unsigned PHOrbMaxSearchMilliseconds = 2500, PHOrbSoloRetryMilliseconds = 2000;
PHOrbSolveStatus PHOrbSolve(const PHOrbBoard &board, PHOrbSolveOptions options,
                           const std::atomic_bool &cancel, PHOrbRoute &route) noexcept;
PHOrbSolveStatus PHOrbSolveFixedAttackSuffix(const PHOrbBoard &board, PHOrbSolveOptions options,
    const PHOrbRoute &prefix, const std::atomic_bool &cancel, PHOrbRoute &route) noexcept;
bool PHOrbAddsOrdinaryAttackCombo(const PHOrbBoard &board, const PHOrbRoute &baseline,
    const PHOrbRoute &candidate) noexcept;
