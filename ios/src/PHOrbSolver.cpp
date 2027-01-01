// Bounded iOS beam-search adaptation of the approach in pazusoba/core.
// See ios/third_party/pazusoba/LICENSE and NOTICE.md for provenance.
#include "PHOrbSolver.h"
#include "PHOrbMultiFishing.h"
#include "PHOrbTimedFishing.h"
#include "PHOrbAssistFishing.h"
#include "PHOrbAttackQuality.h"
#include "PHOrbAttackScore.h"
#include "PHOrbInventory.h"
#include "PHOrbPhaseDiagnostics.h"
#ifdef PH_ORB_RUST_SHADOW
#include "PHOrbRustSimulation.h"
#endif
#include <algorithm>
#include <array>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <functional>
#include <iterator>
#include <mutex>
#include <numeric>
#include <optional>
#include <thread>
#include <unordered_set>
#include <vector>
#if defined(__APPLE__)
#include <sys/utsname.h>
#endif

const char *PHOrbSolverMachine() noexcept {
#if defined(__APPLE__)
    static struct utsname device{};
    static const bool known = uname(&device) == 0;
    if (known) return device.machine;
#endif
    return "unknown";
}

namespace {
using Cells = std::array<uint8_t, PHOrbMaxCells>;
using Bits = uint64_t;
#ifdef PH_ORB_SOLVER_TEST_CLOCK
using Clock = PH_ORB_SOLVER_TEST_CLOCK;
#else
using Clock = std::chrono::steady_clock;
#endif
constexpr uint8_t Empty = 255;
bool ActivityValid(const PHOrbBoard &board, const PHOrbActivityObjective &a) {
    if (a.comboBeforeAttack && (!a.firstWaveOnly || !a.comboPriority || a.preparation)) return false;
    if (a.preferLongMatchAttack && (a.firstWaveOnly || a.comboPriority || a.preparation)) return false;
    if ((a.preferFirstWaveCombos || a.preferHeartFour || a.preferHeartThree || a.preferHeartRecovery) && a.preparation) return false;
    if (a.preferHeartRecovery && (a.preferHeartFour || a.preferHeartThree || board.spinnerMask || board.unmatchableColors ||
        board.width!=6 || board.height!=5 || (board.minErase && board.minErase!=3) || board.minMatch>3 ||
        std::count(board.types,board.types+board.width*board.height,5)<4)) return false;
    if (a.preferHeartThree && (a.preferHeartFour || board.spinnerMask || (board.unmatchableColors&32) ||
        (board.minErase && board.minErase!=3) || board.minMatch>3 ||
        std::count(board.types,board.types+board.width*board.height,5)!=3)) return false;
    if (a.colors > 63 || a.linkLength < 3 || a.linkLength > PHOrbMaxCells || a.linkRewardLimit > 14 ||
        !a.attackLinkMultiplier || a.attackLinkMultiplier > 100 || a.attackLinkComboBonus > 20) return false;
    for (unsigned c = 0; c < 6; ++c) if (a.attackWeights[c] > 1000 || a.attackRowPercent[c] > 10000) return false;
    if (!a.preparation) return true;
    if (!a.firstWaveOnly || !a.colors || a.primaryColor >= 6 || a.primaryMinimum < 3 || a.primaryMinimum > PHOrbMaxCells ||
        board.spinnerMask || board.unmatchableColors || (board.minErase && board.minErase != 3) || board.minMatch > 3) return false;
    for (unsigned c = 0; c < 6; ++c) if (a.conversion[c] >= 6) return false;
    for (unsigned i = 0; i < board.width * board.height; ++i)
        if (board.types[i] >= 6 || (board.flags[i] & (PHOrbFlagLocked | PHOrbFlagThorn | PHOrbFlagCombo))) return false;
    return true;
}

bool ActivityObjectiveNeutral(const PHOrbActivityObjective &a) {
    if (a.firstWaveOnly || a.comboPriority || a.comboBeforeAttack || a.preferFirstWaveCombos ||
        a.preferHeartFour || a.preferHeartThree || a.preferHeartRecovery || a.preferLongMatchAttack ||
        a.preparation || a.colors || a.comboWeight || a.rowWeight || a.linkWeight || a.stepCost ||
        a.linkRewardLimit || a.attackLinkComboBonus || a.primaryColor || a.primaryMinimum != 3 ||
        a.linkLength != 12 || a.attackLinkMultiplier != 1) return false;
    for (unsigned color = 0; color < PHOrbBasicTypes; ++color)
        if (a.attackWeights[color] || a.attackRowPercent[color] || a.conversion[color] != color) return false;
    return true;
}

bool AttackObjectiveNeutral(const PHOrbAttackObjective &attack) {
    if (attack.minimal || attack.roster.known || attack.comboAdjustment || attack.masterTiming.known) return false;
    for (unsigned color = 0; color < 5; ++color) if (attack.four[color] || attack.column[color]) return false;
    return true;
}

bool FixedBoardValid(const PHOrbBoard &board, const PHOrbFixedBoardPolicy &policy) {
    if (policy.unmatchableRecoveryColors) {
        const unsigned mask = board.unmatchableColors;
        if (!mask || mask>63 || (!policy.generalUnmatchableRecovery && ((mask & (mask - 1)) || mask>32)) ||
            (policy.unmatchableRecoveryColors & mask) ||
            (board.spinnerColors & ~63u) || (board.minErase && board.minErase != 3) || board.minMatch > 3) return false;
        for (unsigned i=0;i<unsigned(board.width)*board.height;++i)
            if (board.types[i] >= 6 || (board.flags[i] & (PHOrbFlagThorn | PHOrbFlagNail | PHOrbFlagCombo))) return false;
    }
    return unsigned(policy.mode) <= unsigned(PHOrbFixedBoardMode::LOnly) && policy.forbiddenMatchColors <= 31 &&
        policy.firstColors <= 63 && !(policy.unmatchableRecoveryColors & ~(policy.generalUnmatchableRecovery ? 31u : 5u)) &&
        (!policy.generalUnmatchableRecovery || (policy.mode==PHOrbFixedBoardMode::Normal && policy.unmatchableRecoveryColors)) &&
        (!policy.requireSixColorFours || (policy.mode == PHOrbFixedBoardMode::FourAttack &&
            policy.firstColors == 63 && policy.requireHeartFour && !policy.unmatchableRecoveryColors)) &&
        (!policy.unmatchableRecoveryColors || policy.generalUnmatchableRecovery || (policy.mode == PHOrbFixedBoardMode::FourAttack &&
            policy.firstColors == 63 && policy.requireHeartFour));
}

bool FixedBoardOptionsValid(const PHOrbBoard &board, const PHOrbSolveOptions &options) {
    return FixedBoardValid(board, options.fixedBoard) && (!options.fixedBoard.unmatchableRecoveryColors ||
        (options.fishCell < 0 && !options.activity.firstWaveOnly && !options.goals.bonusFirstWave));
}

unsigned Count(Bits bits) { return unsigned(__builtin_popcountll(bits)); }
const char *ColorRecoveryReason(const PHOrbBoard &board, const PHOrbGoalSet &goals,
    const PHOrbActivityObjective &activity, int fishCell) {
    if (fishCell >= 0) return "fishing";
    if (activity.firstWaveOnly || activity.preparation || activity.comboPriority || activity.colors) return "activity";
    const unsigned run = board.minErase ? board.minErase : 3;
    if (board.minMatch > run) return "match-rule";
    bool multipleColors = false;
    unsigned requiredMatchColors = 0;
    for (unsigned g = 0; g < goals.count; ++g) {
        const auto &goal = goals.items[g];
        if (goal.kind == PHOrbGoalColors) multipleColors |= goal.count > 1;
        else if (goal.kind == PHOrbGoalMatch) {
            // Only a single ordinary minimum run is equivalent to requiring
            // this colour. Larger/multiple groups keep their original search.
            if (!goal.colors || (goal.colors & ~63u) || Count(goal.colors) != 1 ||
                goal.count != 1 || goal.length < 3 || goal.length > run) return "unsupported-goal";
            requiredMatchColors |= goal.colors;
        } else if (goal.kind != PHOrbGoalCombo) return "unsupported-goal";
    }
    return multipleColors || Count(requiredMatchColors) >= 2 ? "eligible" : "no-multicolor-goal";
}
bool ShapeGoal(unsigned kind) { return (kind >= PHOrbGoalL && kind <= PHOrbGoalFour) || kind == PHOrbGoalPureColumn; }
const char *CascadeShapesReason(const PHOrbBoard &board, const PHOrbSolveOptions &options) {
    if (!options.allowCascadeShapes) return "disabled";
    if (board.spinnerMask || options.fishCell >= 0) return "spinner-or-fishing";
    if (options.activity.firstWaveOnly || options.activity.preparation || options.activity.colors || options.activity.comboPriority)
        return "activity";
    const auto &fixed = options.fixedBoard;
    if (fixed.mode != PHOrbFixedBoardMode::Normal || fixed.firstColors || fixed.requireHeartFour ||
        fixed.unmatchableRecoveryColors || fixed.requireSixColorFours || fixed.forbiddenMatchColors || fixed.generalUnmatchableRecovery)
        return "fixed-or-recovery-contract";
    if (options.goals.bonusFirstWave || options.goals.firstWaveHearts) return "first-wave-contract";
    for (unsigned g = 0; g < options.goals.count; ++g)
        if (ShapeGoal(options.goals.items[g].kind) || options.goals.items[g].kind == PHOrbGoalExact) return "eligible";
    return "no-shape-goal";
}
// Only shapes that always specify an entire removed group can replace an
// equal-size Exact goal. A saved ordinary column may include side branches.
bool RemovedGroupShape(unsigned kind) {
    return kind == PHOrbGoalFour || kind == PHOrbGoalT || kind == PHOrbGoalL ||
        kind == PHOrbGoalCross || kind == PHOrbGoalSquare || kind == PHOrbGoalPureColumn;
}
struct Pattern { Bits cells, border; uint16_t stableColors = 63; };
struct Context {
    unsigned width, height;
    PHOrbGoalSet goals;
    std::array<std::vector<Pattern>, PHOrbMaxGoals> patterns;
    std::array<bool, PHOrbMaxGoals> exactShape{};
    std::array<PHOrbGroupDemand, PHOrbBasicTypes> fixedDemand{};
    std::array<std::array<unsigned, PHOrbBasicTypes>, PHOrbMaxGoals> choiceDemand{};
    unsigned minErase = 3, minMatch = 0, variants = 1;
    uint16_t unmatchable = 0;
    Bits dynamicSpinners = 0;
    std::array<Cells, PHOrbTypes> spinnerStates{};
    unsigned shapeGoals = 0;
    unsigned impossibleShape = PHOrbMaxGoals;
    unsigned colorPatternGoal = PHOrbMaxGoals;
    std::array<uint8_t,PHOrbMaxGoals> matchSupplyColors{};
    std::array<uint8_t,PHOrbMaxGoals> longMatchColors{};
    // Ordinary multi-colour recovery may avoid spinner cells. It never opens
    // a spinner or changes exact goals; the primary objective/beam is retained.
    bool colorRecovery = false, colorGuidance = false, thornColorGuidance = false, guideFirstWaveHearts = false;
    // Fixed plans may combine first-removal colours with shapes. Only their
    // existing recovery passes use this hint; ordinary eligibility is unchanged.
    bool fixedColorGuidance = false;
    uint8_t wantedColors = 0, colorFocus = PHOrbBasicTypes, dropColor = PHOrbBasicTypes;
    bool guidance = true, stableHints = true, allowPoisonWithHeartFour = false;
    // Alternate ordinary-shape passes change exploration only. Retained
    // candidates are compared using the primary context's scoring scale.
    bool alternateShapeHints = false;
    bool spinnerLineRepair = false, thornStartDiversity = false;
    std::array<Bits, PHOrbTypes> spinnerGroups{};
    uint16_t spinnerColors = 0;
    bool comboDiversity = false;
    bool repairDiversity = false; // Existing ordinary recovery passes only.
    bool cursorGuidance = false;
    bool squareUniqueSupply = false;
    bool guideHeartMatch = false;
    bool fourStandardBoard = false;
    bool cascadeShapes = false, cascadeGuidance = false;
    unsigned borderRepairWeight = 2;
    unsigned shapeHoleWeight = 2, shapeDistanceWeight = 1;
    std::array<bool, PHOrbMaxGoals> hasStableLayouts{};
    bool diagonal = false;
    PHOrbActivityObjective activity{};
    PHOrbFixedBoardPolicy fixedBoard{};
    PHOrbHealingObjective healing{};
    PHOrbAttackObjective attack{};
    Bits blocked = 0, boardMask = 0, leftEdge = 0, rightEdge = 0;
    int fishColor = -1;
    uint16_t fishColors = 0; // A displaced fixed orb must belong to this table.
    std::array<Bits, 2> runStarts{};
    // Shortest legal-cell distances, shared by all candidates. These guide
    // orb supply only; they are not a claim about a continuous drag route.
    std::array<std::array<Bits, PHOrbMaxCells>, PHOrbMaxCells> distanceMasks{};
    std::array<unsigned, PHOrbMaxCells> distanceDepth{};
    std::array<Bits, PHOrbMaxCells> reachable{};
};
// In a zero-contact search, every thorn except the initially held token
// stays at its original cell. Recovery hints use that start's movement graph;
// exact matching still includes these stationary tokens and all spinner phases.
struct ColorMovement {
    Bits blocked = 0;
    std::array<std::array<Bits, PHOrbMaxCells>, PHOrbMaxCells> distanceMasks{};
    std::array<unsigned, PHOrbMaxCells> distanceDepth{};
    std::array<Bits, PHOrbMaxCells> reachable{};
};
// Only the work on the original layout can be shared by drag endpoints.
struct RepairTarget { Bits holes = 0, donors = 0; };
struct Score {
    PHOrbEvaluation result{};
    RepairTarget repair{};
    unsigned progress = 0, potential = 0, jointPenalty = 0, fixedProgress = 0;
    // Individual hints use the 0..4096 scale. Keep the sums wide and fit
    // the two repair masks without growing the per-layout score on arm64.
    std::array<uint16_t, PHOrbMaxGoals> goalProgress{};
    std::array<uint16_t, PHOrbMaxGoals> layouts{};
    std::array<uint16_t, PHOrbBasicTypes> colorProgress{};
    unsigned colorGuidedProgress = 0;
    uint8_t matchedColors = 0, missingColors = 0, weakestColor = 0;
    uint8_t missing = 0, focus = 0;
    uint8_t heartDistance = 0;
    uint16_t dropProgress = 0;
    uint8_t comboCapacity = 0, settledCluster = 0;
};
struct Node {
    Cells cells{};
    Cells thorns{};
    Bits locked = 0; // Populated only for single-take fishing so locked orbs never enter fishCell.
    std::array<uint8_t, PHOrbMaxSteps + 1> path{};
    uint32_t thornDamage = 0;
    uint8_t thornContacts = 0;
    uint8_t length = 1;
    bool fished = false;
    uint8_t masterTakes = 0; // Multi-take nodes supply their actual exchange count.
    bool masterMulti = false;
    uint8_t repairDistance = PHOrbMaxCells;
    Score score;
};

Bits Neighbours(Bits cells, const Context &context) {
    return ((cells << context.width) | (cells >> context.width) |
        ((cells & ~context.rightEdge) << 1) | ((cells & ~context.leftEdge) >> 1)) & context.boardMask;
}

Bits MoveNeighbours(Bits cells, const Context &context) {
    Bits result = Neighbours(cells, context);
    if (context.diagonal) {
        Bits horizontal = ((cells & ~context.rightEdge) << 1) | ((cells & ~context.leftEdge) >> 1);
        result |= ((horizontal << context.width) | (horizontal >> context.width)) & context.boardMask;
    }
    return result;
}

// Both the ordinary and stationary-thorn graphs are immutable during a pass.
// Save the whole component once so a new endpoint only scans to its first target.
template <typename Movement>
void PrepareDistances(const Context &context, Movement &movement) {
    const unsigned size = context.width * context.height;
    for (unsigned i = 0; i < size; ++i) {
        Bits frontier = Bits(1) << i, seen = frontier;
        if (frontier & movement.blocked) continue;
        for (unsigned distance = 1; distance < size; ++distance) {
            frontier = MoveNeighbours(frontier,context) & ~seen & ~movement.blocked;
            if (!frontier) break;
            movement.distanceMasks[i][distance] = frontier;
            movement.distanceDepth[i] = distance;
            seen |= frontier;
        }
        movement.reachable[i] = seen;
    }
}

ColorMovement MakeColorMovement(const Context &context, Bits stationaryThorns) {
    ColorMovement movement; movement.blocked = context.blocked | stationaryThorns;
    PrepareDistances(context,movement);
    return movement;
}

Bits MarkedRuns(Bits color, const Context &context) {
    Bits marked = 0;
    for (unsigned axis = 0; axis < 2; ++axis) {
        const unsigned stride = axis ? context.width : 1;
        Bits starts = color & context.runStarts[axis];
        for (unsigned k = 1; k < context.minErase; ++k) starts &= color >> (k * stride);
        for (unsigned k = 0; k < context.minErase; ++k) marked |= starts << (k * stride);
    }
    return marked;
}

void AddPattern(std::vector<Pattern> &patterns, Bits cells, unsigned w, unsigned h) {
    Bits border = 0;
    for (unsigned i = 0; i < w * h; ++i) if (cells & (Bits(1) << i)) {
        for (int next : {int(i) - int(w), int(i) + int(w), int(i) - 1, int(i) + 1})
            if (next >= 0 && PHOrbAdjacent(i, unsigned(next), w, h)) border |= Bits(1) << next;
    }
    patterns.push_back({cells, border & ~cells});
}

Context MakeContext(const PHOrbBoard &board, const PHOrbGoalSet &goals, bool guidance = true,
                    bool allowPoisonWithHeartFour = false, bool diagonal = false, PHOrbActivityObjective activity = {},
                    int fishCell = -1, unsigned fishColor = 0, PHOrbFixedBoardPolicy fixedBoard = {},
                    PHOrbHealingObjective healing = {}, PHOrbAttackObjective attack = {}, bool cascadeShapes = false) {
    const unsigned w = board.width, h = board.height;
    Context context{w, h, goals, {}};
    context.allowPoisonWithHeartFour = allowPoisonWithHeartFour;
    context.diagonal = diagonal;
    context.activity = activity;
    context.fixedBoard = fixedBoard;
    context.attack = attack;
    context.cascadeShapes = cascadeShapes;
    context.fourStandardBoard = activity.preferFirstWaveCombos && fishCell < 0 && !cascadeShapes &&
        fixedBoard.mode == PHOrbFixedBoardMode::Normal && !fixedBoard.unmatchableRecoveryColors &&
        PHOrbStandardSixByFive(board);
    // A first-removal baseline cannot rank a latent recovery cascade or an
    // activity's own scoring policy. Retain the existing policy in those cases.
    if (!PHOrbAttackRosterValid(attack.roster) || fixedBoard.unmatchableRecoveryColors ||
        (activity.firstWaveOnly && !activity.comboBeforeAttack) || (board.minErase && board.minErase!=3) || board.minMatch>3 ||
        attack.comboAdjustment < -100 || attack.comboAdjustment>100) context.attack.roster={};
    for (unsigned i=0;i<w*h && context.attack.roster.known;++i) {
        float value=0; std::memcpy(&value,&board.enhancement[i],4);
        if (!std::isfinite(value) || value<0) context.attack.roster={};
    }
    // Positive enhancement is omitted. Any weakened token can change colour
    // during fishing, so disable the estimate for the whole captured board.
    const bool firstWaveHealing = !fixedBoard.unmatchableRecoveryColors ||
        (fixedBoard.generalUnmatchableRecovery && !(board.unmatchableColors & 32u));
    if (PHOrbHealingValid(healing) && !activity.firstWaveOnly && firstWaveHealing) {
        context.healing=healing;
        for (unsigned i=0;i<w*h;++i) {
            float value=0; std::memcpy(&value,&board.enhancement[i],4);
            if (value<0) { context.healing={}; break; }
        }
    }
    context.minErase = board.minErase ? board.minErase : 3;
    context.minMatch = board.minMatch;
    // The required groups are the same for every spinner phase and exchange.
    for (unsigned i = 0; i < goals.count; ++i) {
        const auto &goal = goals.items[i];
        if (!goal.colors || (goal.colors & (goal.colors - 1)) || goal.kind == PHOrbGoalColors) continue;
        const unsigned color = unsigned(__builtin_ctz(goal.colors));
        if (color < PHOrbBasicTypes && !context.fixedDemand[color].groups)
            context.fixedDemand[color] = PHOrbFixedGroupDemand(&goals,color,h,std::max(context.minErase,context.minMatch));
    }
    // Price each alternative against the fixed groups once. A light T and a
    // light-or-dark L need ten light if the L is light. A matching fixed L
    // already covers the choice, and length goals may share the chosen group.
    for (unsigned g = 0; g < goals.count; ++g) {
        const auto &goal = goals.items[g];
        if (goal.count != 1 || !(goal.colors & (goal.colors - 1)) || !RemovedGroupShape(goal.kind)) continue;
        auto trial = goals;
        for (unsigned c = 0; c < PHOrbBasicTypes; ++c) {
            const auto mask = uint8_t(1u << c);
            if (!(goal.colors & mask) || !context.fixedDemand[c].groups) continue;
            if (std::any_of(goals.items,goals.items + goals.count,[&](const auto &other) {
                return other.kind == goal.kind && other.colors == mask;
            })) continue;
            trial.items[g].colors = mask;
            context.choiceDemand[g][c] = PHOrbFixedGroupDemand(&trial,c,h,std::max(context.minErase,context.minMatch)).orbs;
        }
    }
    context.unmatchable = board.unmatchableColors;
    context.variants = PHOrbSpinnerVariants(&board);
    context.spinnerColors = board.spinnerColors;
    context.guidance = guidance;
    context.blocked = PHOrbBlockedCells(&board);
    if (fishCell >= 0) {
        context.blocked &= ~(Bits(1) << fishCell); context.fishColor = int(fishColor);
        context.fishColors = board.spinnerColors;
    }
    context.boardMask = (Bits(1) << (w * h)) - 1;
    for (unsigned i = 0; i < w * h; ++i) {
        const Bits bit = Bits(1) << i;
        if (i % w == 0) context.leftEdge |= bit;
        if (i % w + 1 == w) context.rightEdge |= bit;
        if (i % w + context.minErase <= w) context.runStarts[0] |= bit;
        if (i / w + context.minErase <= h) context.runStarts[1] |= bit;
    }
    for (unsigned i = 0; i < w * h; ++i) if ((board.spinnerMask & (Bits(1) << i)) && !(board.flags[i] & PHOrbFlagLocked)) {
        context.dynamicSpinners |= Bits(1) << i;
        if (context.variants > 1) context.spinnerGroups[board.types[i]] |= Bits(1) << i;
        for (unsigned phase = 0; phase < context.variants; ++phase)
            context.spinnerStates[phase][i] = PHOrbSpinnerType(&board, i, phase);
    }
    context.colorRecovery = !std::strcmp(ColorRecoveryReason(board,goals,activity,fishCell),"eligible");
    for (unsigned g = 0; g < goals.count; ++g) {
        if (goals.items[g].kind == PHOrbGoalColors || (context.colorRecovery && goals.items[g].kind == PHOrbGoalMatch)) {
            context.colorPatternGoal = g;
            break;
        }
    }
    for (unsigned g = 0; g < goals.count; ++g) {
        auto &out = context.patterns[g];
        auto kind = goals.items[g].kind;
        // A conjunction of minimum runs uses the same supply-distance hints
        // as a Colors goal. One shared pattern list covers all named colors.
        if (kind == PHOrbGoalMatch && g == context.colorPatternGoal) kind = PHOrbGoalColors;
        if (kind == PHOrbGoalCombo || kind == PHOrbGoalMatch || kind == PHOrbGoalExact) continue;
        context.shapeGoals += ShapeGoal(kind);
        if (kind == PHOrbGoalColors || kind == PHOrbGoalFour || kind == PHOrbGoalRow || kind == PHOrbGoalColumn || kind == PHOrbGoalPureColumn) {
            for (unsigned axis = 0; axis < 2; ++axis) {
                if ((kind == PHOrbGoalRow && axis) || ((kind == PHOrbGoalColumn || kind == PHOrbGoalPureColumn) && !axis)) continue;
                unsigned length = kind == PHOrbGoalColors ? context.minErase : kind == PHOrbGoalFour ? 4 : axis ? h : w;
                unsigned dx = axis ? 0 : 1, dy = axis ? 1 : 0;
                for (unsigned y = 0; y + dy * (length - 1) < h; ++y)
                    for (unsigned x = 0; x + dx * (length - 1) < w; ++x) {
                        Bits cells = 0;
                        for (unsigned i = 0; i < length; ++i) cells |= Bits(1) << ((y + dy * i) * w + x + dx * i);
                        AddPattern(out, cells, w, h);
                    }
            }
        } else {
            // 3x3 row-major masks: all four L/T rotations, cross, and square.
            std::vector<unsigned> masks;
            if (kind == PHOrbGoalL) masks = {0x1c9, 0x1e4, 0x04f, 0x127};
            else if (kind == PHOrbGoalT) masks = {0x097, 0x1d2, 0x079, 0x13c};
            else if (kind == PHOrbGoalCross) masks = {0x0ba};
            else if (kind == PHOrbGoalSquare) masks = {0x1ff};
            for (unsigned y = 0; y + 2 < h; ++y) for (unsigned x = 0; x + 2 < w; ++x)
                for (unsigned mask : masks) {
                    Bits cells = 0;
                    for (unsigned i = 0; i < 9; ++i) if (mask & (1u << i)) cells |= Bits(1) << ((y + i / 3) * w + x + i % 3);
                    AddPattern(out, cells, w, h);
                }
        }
    }
    // PAD 23.7.0 0x100602580 requires minX == maxX and count >= height for
    // a native column. Use the same strictness for hints and actual hits.
    for (unsigned g = 0; g < goals.count; ++g) {
        const auto kind = goals.items[g].kind;
        if (!ShapeGoal(kind)) continue;
        auto &patterns = context.patterns[g];
        context.exactShape[g] = RemovedGroupShape(kind) || PHOrbIsStrictColumn(&goals, kind);
        if (context.exactShape[g]) {
            patterns.erase(std::remove_if(patterns.begin(), patterns.end(), [&](const Pattern &pattern) {
                return Count(pattern.cells) < context.minMatch || MarkedRuns(pattern.cells, context) != pattern.cells;
            }), patterns.end());
        } else if (context.minErase > w) {
            // Rows and ordinary columns may be part of a larger group. Even
            // stacked horizontal runs can cover a column when minErase > h.
            // Every supported board is wider than tall.
            patterns.clear();
        }
        if (patterns.empty() && context.impossibleShape == PHOrbMaxGoals) context.impossibleShape = g;
    }
    if (context.impossibleShape == PHOrbMaxGoals) context.impossibleShape = PHOrbRowColumnConflict(&goals);
    // Guide toward one layout that can survive every shared phase. The old
    // per-phase minima could keep chasing different, incompatible layouts.
    // These masks affect hints only: exact matches still examine all phases.
    // Only a spinner inside the template is unstable: exact shapes follow the
    // removed group, so a border spinner matters only if it is marked with it.
    if (context.variants > 1) for (unsigned g = 0; g < goals.count; ++g) {
        const auto kind = goals.items[g].kind;
        if (!ShapeGoal(kind)) continue;
        for (auto &pattern : context.patterns[g]) {
            if (pattern.cells & context.dynamicSpinners) pattern.stableColors = 0;
        }
    }
    for (unsigned g = 0; g < goals.count; ++g)
        for (const auto &pattern : context.patterns[g])
            context.hasStableLayouts[g] |= (pattern.stableColors & goals.items[g].colors & ~context.unmatchable) != 0;
    for (unsigned g = 0; g < goals.count; ++g) {
        const auto &goal = goals.items[g];
        // Without a spinner or exchange, an undersupplied colour can never
        // complete a match or exact-size goal. Filtering guidance prevents
        // chasing impossible clusters (e.g. seven hearts for an eight-link).
        if (guidance && !board.spinnerMask && fishCell<0 && !fixedBoard.unmatchableRecoveryColors &&
            (goal.kind==PHOrbGoalMatch || goal.kind==PHOrbGoalExact) && goal.length>=4) {
            for (unsigned c=0;c<PHOrbBasicTypes;++c)
                if ((goal.colors&~context.unmatchable&~fixedBoard.forbiddenMatchColors&(1u<<c)) &&
                    std::count(board.types,board.types+w*h,c)>=goal.length)
                    context.matchSupplyColors[g]|=uint8_t(1u<<c);
        }
        // Only 4P Auto opts into long-match output.
        if (guidance && activity.preferLongMatchAttack && context.attack.roster.known &&
            !board.spinnerMask && fishCell<0 && !fixedBoard.unmatchableRecoveryColors &&
            goal.kind==PHOrbGoalMatch && goal.length>=8 && goal.count==1)
            context.longMatchColors[g]=context.matchSupplyColors[g];
        if (goal.kind == PHOrbGoalColors || (context.colorRecovery && goal.kind == PHOrbGoalMatch))
            context.wantedColors |= goal.colors & ~context.unmatchable;
        if (context.colorRecovery && PHOrbGoalNeedsFirstWaveHearts(&goals,&goal)) context.guideFirstWaveHearts = true;
        // The template explicitly requires every colour in this clause. Do
        // not reinterpret ordinary subset/count goals or activity objectives.
        if (guidance && fixedBoard.firstColors && fishCell < 0 && !activity.firstWaveOnly &&
            !activity.preparation && !activity.comboPriority && !activity.colors &&
            context.minMatch <= context.minErase &&
            goal.kind == PHOrbGoalColors && Count(goal.colors & 63u) == goal.count &&
            (goal.colors & fixedBoard.firstColors) == fixedBoard.firstColors)
            context.fixedColorGuidance = true;
    }
    for (unsigned i = 0; i < w * h; ++i)
        if (board.flags[i] & PHOrbFlagThorn) context.fixedColorGuidance = false;
    if (context.guidance && (context.shapeGoals || context.colorRecovery)) PrepareDistances(context,context);
    return context;
}

bool DerivedCascadeShapes(const Context &base, const PHOrbGoalSet &goals) {
    if (!base.cascadeShapes || goals.bonusFirstWave || goals.firstWaveHearts) return false;
    for (unsigned g = 0; g < goals.count; ++g)
        if (ShapeGoal(goals.items[g].kind) || goals.items[g].kind == PHOrbGoalExact) return true;
    return false;
}

Context MakeContextFromOptions(const PHOrbBoard &board, const PHOrbSolveOptions &options,
                               bool guidance, bool allowFish = true) {
    const bool cascade = std::strcmp(CascadeShapesReason(board, options), "eligible") == 0;
    return MakeContext(board, options.goals, guidance, options.allowPoisonWithHeartFour,
        options.diagonal, options.activity, allowFish ? options.fishCell : -1,
        allowFish ? options.fishColor : 0, options.fixedBoard, options.healing,
        options.attack, cascade);
}

Context MakeDerivedContext(const PHOrbBoard &board, const Context &base, const PHOrbGoalSet &goals,
                           bool guidance = true, int fishCell = -1, unsigned fishColor = 0) {
    return MakeContext(board, goals, guidance, base.allowPoisonWithHeartFour, base.diagonal,
        base.activity, fishCell, fishColor, base.fixedBoard, base.healing, base.attack,
        DerivedCascadeShapes(base, goals));
}

struct SearchPass {
    unsigned firstDepth = 0;
    unsigned focus = PHOrbMaxGoals;
    Clock::time_point deadline{};
    unsigned stepLimit = PHOrbMaxSteps;
    unsigned beamLimit = 512;
    bool saveFrontiers = false;
    bool noContacts = false;
    bool activityRows = false;
    bool qualityGoal = false;
    bool strictDeadline = false;

    SearchPass &withLimits(unsigned steps, unsigned beam = 512) { stepLimit = steps; beamLimit = beam; return *this; }
    SearchPass &withFrontiers(bool enabled = true) { saveFrontiers = enabled; return *this; }
    SearchPass &withoutContacts() { noContacts = true; return *this; }
    SearchPass &forActivityRows() { activityRows = true; return *this; }
    SearchPass &forQualityGoal(bool enabled = true) { qualityGoal = enabled; return *this; }
    SearchPass &withStrictDeadline(bool enabled = true) { strictDeadline = enabled; return *this; }
};

unsigned Needed(const PHOrbGoal &goal, unsigned w, unsigned h) {
    return std::max(3u,PHOrbGoalGroupLength(&goal,w,h));
}

using Inventory = std::array<unsigned, PHOrbTypes>;

unsigned ComboCapacity(const Inventory &inventory, const Context &context) {
    return PHOrbInventoryComboUpper(inventory,context.goals,context.width,context.height,
        std::max(context.minErase,context.minMatch),context.fixedBoard.unmatchableRecoveryColors ? 0 : context.unmatchable);
}

unsigned FirstWaveComboCapacity(const Inventory &inventory, const Context &context) {
    if (context.fixedBoard.mode == PHOrbFixedBoardMode::OneCombo || context.fixedBoard.mode == PHOrbFixedBoardMode::LOnly)
        return 1;
    PHOrbGoalSet firstWaveShapes{};
    firstWaveShapes.bonusFirstWave = context.goals.bonusFirstWave;
    for (unsigned i = 0; i < context.goals.count; ++i) {
        const auto &goal = context.goals.items[i];
        const bool firstWaveOnly = context.activity.firstWaveOnly || context.goals.bonusFirstWave ||
            PHOrbGoalNeedsFirstWaveHearts(&context.goals,&goal);
        const bool cascadeEligible = context.cascadeShapes && !firstWaveOnly &&
            (ShapeGoal(goal.kind) || goal.kind == PHOrbGoalExact);
        const bool requiredGroup = goal.kind == PHOrbGoalMatch || goal.kind == PHOrbGoalExact || ShapeGoal(goal.kind);
        if (requiredGroup && !cascadeEligible && !(goal.colors & context.unmatchable))
            firstWaveShapes.items[firstWaveShapes.count++] = goal;
    }
    const unsigned firstWaveUpper = PHOrbInventoryComboUpper(inventory,firstWaveShapes,context.width,context.height,
        std::max(context.minErase,context.minMatch),context.unmatchable);
    const unsigned upper = std::min(firstWaveUpper,ComboCapacity(inventory,context));
    return context.fourStandardBoard ? std::min(upper,PHOrbSixByFiveFirstWaveUpper(inventory)) : upper;
}

// Optimistic inventory ceiling for the guaranteed first-removal four count.
// It never promises a layout, damage or a kill. A real take changes inventory,
// so use the wider cell-count ceiling for that search instead of undercounting.
unsigned FixedFourUpperBound(const Cells &cells, const Context &context) {
    if (std::max(context.minErase,context.minMatch) > 4) return 0;
    unsigned upper = context.width * context.height / 4;
    if (context.fishColor >= 0) return upper;
    for (unsigned phase = 0; phase < context.variants; ++phase) {
        Inventory inventory{};
        for (unsigned i = 0; i < context.width * context.height; ++i) {
            const unsigned color = context.dynamicSpinners & (Bits(1) << i) ? context.spinnerStates[phase][i] : cells[i];
            if (color < PHOrbBasicTypes && !(context.unmatchable & (1u << color))) ++inventory[color];
        }
        unsigned count = 0;
        for (unsigned color = 0; color < PHOrbBasicTypes; ++color) count += inventory[color] / 4;
        upper = std::min(upper,count);
    }
    return upper;
}

// One stronger four-count clause gives an already feasible attack a new search
// direction. This is a temporary exploration goal: candidates are normalized
// against the original contract before they can replace the retained route.
bool FixedFourQualityGoal(const Context &context, unsigned achieved, unsigned upper,
    PHOrbGoalSet &goals, unsigned &focus) {
    if (context.fixedBoard.mode != PHOrbFixedBoardMode::FourAttack || achieved >= upper) return false;
    goals = context.goals;
    focus = goals.count;
    for (unsigned g = 0; g < goals.count; ++g)
        if (goals.items[g].kind == PHOrbGoalFour && goals.items[g].colors == 63) { focus = g; break; }
    if (focus == goals.count) {
        if (goals.count == PHOrbMaxGoals) return false;
        goals.items[goals.count++] = {PHOrbGoalFour,63,uint8_t(achieved + 1),0};
    } else goals.items[focus].count = uint8_t(std::max(unsigned(goals.items[focus].count),achieved + 1));
    return true;
}

// An exploration goal only. Leave room for a disjoint mandatory L even if
// its colour mask names an alternative that has too few orbs on this board.
bool RecoveryFourGoals(const PHOrbBoard &board, const PHOrbGoalSet &base, unsigned color,
    PHOrbGoalSet &guided, unsigned &focus) {
    const unsigned mask = 1u << color;
    guided = base;
    focus = guided.count;
    for (unsigned i = 0; i < base.count; ++i) {
        const auto &g = base.items[i];
        if (g.colors != mask) continue;
        if (g.kind == PHOrbGoalFour) return false;
        if (g.kind == PHOrbGoalMatch && g.count == 1 && g.length <= 4) focus = i;
    }
    if (focus == guided.count) {
        if (guided.count == PHOrbMaxGoals) return false;
        ++guided.count;
    }
    guided.items[focus] = {PHOrbGoalFour, uint8_t(mask), 1, 0};
    if (!PHOrbShapeInventoryAvailable(&board, &guided)) return false;
    for (unsigned i = 0; i < base.count; ++i) {
        const auto &g = base.items[i];
        if (g.kind != PHOrbGoalL || !(g.colors & mask) || g.colors == mask) continue;
        const unsigned phases = PHOrbSpinnerVariants(&board);
        for (unsigned phase = 0; phase < phases; ++phase) {
            Inventory counts{};
            for (unsigned cell = 0; cell < unsigned(board.width) * board.height; ++cell)
                ++counts[PHOrbSpinnerType(&board, cell, phase)];
            counts[color] -= 4; // Guaranteed by the singleton four inventory check above.
            unsigned capacity = 0;
            for (unsigned c = 0; c < PHOrbBasicTypes; ++c)
                if (g.colors & (1u << c)) capacity += counts[c] / 5;
            if (capacity < g.count) return false;
        }
    }
    return true;
}

PHOrbInventoryIssue CheckInventory(const Inventory &inventory, const Context &context, unsigned phase,
    unsigned comboUpper, unsigned firstWaveComboUpper) {
    const auto fail = [&](PHOrbInventoryKind kind, unsigned goal, unsigned color, unsigned required, unsigned available) {
        return PHOrbInventoryIssue{kind, goal, color, required, available, phase, context.variants};
    };
    if (context.impossibleShape < PHOrbMaxGoals)
        return fail(PHOrbInventoryKind::ShapeMatchRule,context.impossibleShape,0,0,0);
    PHOrbInventoryIssue jointShortage{};
    for (unsigned color = 0; color < PHOrbBasicTypes; ++color) {
        const auto &demand = context.fixedDemand[color];
        if (demand.shapeOrbs > inventory[color])
            return fail(PHOrbInventoryKind::ShapeOrbs,0,color,demand.shapeOrbs,inventory[color]);
        // Preserve the specific diagnostics for individual length or supply
        // failures. A joint shortage matters even when each clause fits alone.
        if (demand.orbs > inventory[color] && jointShortage.kind == PHOrbInventoryKind::None)
            jointShortage = fail(PHOrbInventoryKind::ShapeOrbs,0,color,demand.orbs,inventory[color]);
    }
    if (firstWaveComboUpper < context.goals.minimumFirstWaveCombos)
        return fail(PHOrbInventoryKind::FirstWaveComboCapacity,0,0,context.goals.minimumFirstWaveCombos,firstWaveComboUpper);
    for (unsigned g = 0; g < context.goals.count; ++g) {
        const auto &goal = context.goals.items[g];
        if (goal.kind == PHOrbGoalCombo) {
            const bool firstOnly = context.goals.comboFirstWave || (context.fourStandardBoard && context.activity.firstWaveOnly);
            const unsigned available = firstOnly ? firstWaveComboUpper : comboUpper;
            if (available < goal.count) return fail(PHOrbInventoryKind::GoalCapacity,g,0,goal.count,available);
            continue;
        }
        if (goal.kind == PHOrbGoalExact && (goal.length < context.minErase || goal.length < context.minMatch))
            return fail(PHOrbInventoryKind::MatchRule, g, 0, std::max(context.minErase, context.minMatch), goal.length);
        unsigned possible = 0, needed = std::max({Needed(goal, context.width, context.height), context.minErase, context.minMatch});
        // With only full-width horizontal runs, every row must be marked
        // in the same color for an ordinary column to survive the run rule.
        if (goal.kind == PHOrbGoalColumn && context.minErase > context.height) needed = context.width * context.height;
        // An alternative may use a different eligible color in each phase.
        for (unsigned c = 0; c < PHOrbBasicTypes; ++c)
            if ((context.fixedBoard.unmatchableRecoveryColors || !(context.unmatchable & (1u << c))) &&
                (goal.colors & (1u << c)) && inventory[c] >= context.choiceDemand[g][c])
                possible += goal.kind == PHOrbGoalColors ? unsigned(inventory[c] >= needed) : inventory[c] / needed;
        if (possible < goal.count) return fail(PHOrbInventoryKind::GoalCapacity, g, 0, goal.count, possible);
    }
    return jointShortage;
}

struct InventoryAnalysis { PHOrbInventoryIssue issue{}; unsigned comboUpper = 0, firstWaveComboUpper = 0; };

InventoryAnalysis InspectInventory(const Cells &cells, const Context &context) {
    std::array<Inventory, PHOrbTypes> phases{};
    Inventory fixed{};
    for (unsigned i = 0; i < context.width * context.height; ++i)
        if (!(context.dynamicSpinners & (Bits(1) << i))) ++fixed[cells[i]];
    for (unsigned phase = 0; phase < context.variants; ++phase) {
        phases[phase] = fixed;
        for (unsigned i = 0; i < context.width * context.height; ++i)
            if (context.dynamicSpinners & (Bits(1) << i)) ++phases[phase][context.spinnerStates[phase][i]];
    }
    InventoryAnalysis result;
    bool possible = false, first = true, sameFailure = true;
    const auto inspect = [&](int displaced) {
        PHOrbInventoryIssue failure;
        unsigned upper = context.width * context.height, firstWaveUpper = context.width * context.height;
        for (unsigned phase = 0; phase < context.variants; ++phase) {
            auto inventory = phases[phase];
            if (displaced >= 0) { --inventory[unsigned(displaced)]; ++inventory[unsigned(context.fishColor)]; }
            const unsigned phaseUpper = ComboCapacity(inventory,context);
            const unsigned phaseFirstWaveUpper = FirstWaveComboCapacity(inventory,context);
            upper = std::min(upper,phaseUpper);
            firstWaveUpper = std::min(firstWaveUpper,phaseFirstWaveUpper);
            // Retain the ordinary check's first failing shared phase.
            if (failure.kind == PHOrbInventoryKind::None)
                failure = CheckInventory(inventory,context,phase,phaseUpper,phaseFirstWaveUpper);
        }
        result.comboUpper = std::max(result.comboUpper, upper);
        result.firstWaveComboUpper = std::max(result.firstWaveComboUpper,firstWaveUpper);
        possible |= failure.kind == PHOrbInventoryKind::None;
        if (first) { result.issue = failure; first = false; }
        else {
            const auto &prior = result.issue;
            sameFailure &= prior.kind == failure.kind && prior.goal == failure.goal &&
                prior.color == failure.color && prior.required == failure.required;
            if (sameFailure && failure.available > prior.available) result.issue = failure;
        }
    };
    inspect(-1); // Fishing is optional: an ordinary route must remain allowed.
    if (context.fishColor >= 0) for (unsigned lost = 0; lost < PHOrbBasicTypes; ++lost)
        if (fixed[lost] && (context.fishColors & (1u << lost))) inspect(int(lost));
    if (possible) result.issue = {};
    else if (context.fishColor >= 0 && result.issue.kind != PHOrbInventoryKind::ShapeMatchRule) {
        if (!sameFailure) result.issue = {PHOrbInventoryKind::FishingExchange, 0, 0, 0, 0, 0, context.variants};
        if (context.goals.minimumFirstWaveCombos > result.firstWaveComboUpper) {
            result.issue = {PHOrbInventoryKind::FirstWaveComboCapacity,0,0,context.goals.minimumFirstWaveCombos,
                result.firstWaveComboUpper,0,context.variants};
            return result;
        }
        for (unsigned g = 0; g < context.goals.count; ++g) {
            const auto &goal = context.goals.items[g];
            const unsigned available = context.goals.comboFirstWave ? result.firstWaveComboUpper : result.comboUpper;
            if (goal.kind == PHOrbGoalCombo && goal.count > available) {
                result.issue = {PHOrbInventoryKind::GoalCapacity,g,0,goal.count,available,0,context.variants};
                break;
            }
        }
    }
    return result; // Necessary inventory bounds, never a route/shape proof.
}

bool FishingOptionsValid(const PHOrbBoard &board, int cell, unsigned color) {
    if (cell < 0) return true;
    // Range-check before shifting. Locked spinners remain fixed inventory.
    const unsigned size = unsigned(board.width) * board.height, fish = unsigned(cell);
    if (fish >= size || !(board.spinnerMask & (Bits(1) << fish)) || (board.flags[fish] & (PHOrbFlagLocked | PHOrbFlagTape)) ||
        (board.spinnerColors & ~63u) || color >= PHOrbBasicTypes || !(board.spinnerColors & (1u << color))) return false;
    for (unsigned i = 0; i < size; ++i)
        if ((board.spinnerMask & (Bits(1) << i)) && i != fish && !(board.flags[i] & PHOrbFlagLocked)) return false;
    return true;
}

bool ShapeMatches(Bits group, unsigned g, const Context &context) {
    // Only marked cells belong to this group. An unmarked neighbour cannot
    // invalidate an exact shape, even when it has the same colour.
    for (const auto &pattern : context.patterns[g]) {
        if (context.exactShape[g] ? group == pattern.cells : (group & pattern.cells) == pattern.cells) return true;
    }
    return false;
}

// Colour goals need only a run. Shape guidance below additionally accounts
// for repairs and competing layouts. Neither heuristic authorizes execution.
unsigned NearColor(Bits color, const std::vector<Pattern> &patterns) {
    unsigned best = 0;
    for (const auto &pattern : patterns) {
        unsigned size = Count(pattern.cells), filled = Count(color & pattern.cells);
        best = std::max(best, 3072 * filled * filled / (size * size));
    }
    return best;
}

// Charge each movable donor at most once. Greedily serve the most distant
// hole first. This cost only orders repairs, never rejects an actual move.
template <typename Movement>
bool DistinctSupplyCost(Bits holes, Bits supply, const Movement &movement, unsigned weight, unsigned &cost) {
    while (holes) {
        unsigned hardest = 0, farthest = 0;
        for (Bits todo = holes; todo; todo &= todo - 1) {
            const unsigned cell = unsigned(__builtin_ctzll(todo));
            unsigned distance = 1;
            while (distance <= movement.distanceDepth[cell] && !(movement.distanceMasks[cell][distance] & supply)) ++distance;
            if (distance > movement.distanceDepth[cell]) return false;
            if (distance > farthest) { farthest = distance; hardest = cell; }
        }
        const Bits nearest = movement.distanceMasks[hardest][farthest] & supply;
        supply &= ~(nearest & (~nearest + 1));
        holes &= ~(Bits(1) << hardest);
        cost += weight * (farthest - 1);
    }
    return true;
}

struct ColorHint { unsigned value = 0; uint16_t tag = 0; };
ColorHint RepairColor(Bits color, const std::vector<Pattern> &patterns, unsigned type, const Context &context,
    const ColorMovement *movement = nullptr, bool distinctSupply = false) {
    ColorHint best;
    const Bits blocked = movement ? movement->blocked : context.blocked;
    const auto &distanceMasks = movement ? movement->distanceMasks : context.distanceMasks;
    const auto &distanceDepth = movement ? movement->distanceDepth : context.distanceDepth;
    for (unsigned p = 0; p < patterns.size(); ++p) {
        const auto &pattern = patterns[p];
        // A fixed-colour repair cannot rely on a spinner's current phase,
        // even when that phase already fills this template's cell.
        if (pattern.cells & context.dynamicSpinners) continue;
        Bits holes = pattern.cells & ~color;
        if (holes & blocked) continue;
        const unsigned size = Count(pattern.cells), missing = Count(holes);
        unsigned cost = 2 * missing;
        if (3072 * size / (size + cost) <= best.value) continue;
        const Bits supply = color & ~pattern.cells & ~blocked;
        if (Count(supply) < missing) continue;
        if (movement && distinctSupply && missing > 1) {
            if (!DistinctSupplyCost(holes,supply,*movement,1,cost)) continue;
            holes = 0;
        }
        bool reachable = true;
        while (holes) {
            const unsigned cell = unsigned(__builtin_ctzll(holes)); holes &= holes - 1;
            unsigned distance = 1;
            while (distance <= distanceDepth[cell] && !(distanceMasks[cell][distance] & supply)) ++distance;
            if (distance > distanceDepth[cell]) { reachable = false; break; }
            cost += distance - 1;
        }
        if (!reachable) continue;
        const unsigned value = 3072 * size / (size + cost);
        if (value > best.value) best = {value, uint16_t(1 + p * PHOrbBasicTypes + type)};
    }
    // Distances order repairs only. A continuous drag still has to move
    // the donors and pass exact release scoring.
    return best;
}

// A required colour may have no fixed triple with all thorns stationary,
// yet become movable when one particular thorn is the initially held token.
// Prefer the colour with the fewest such starts. Cascades and phase-specific
// matches remain possible from every legal start, so never prune by this hint.
unsigned ThornStartColor(const Cells &initial, const Context &context, const std::vector<ColorMovement> &movements) {
    if (movements.size() < 2 || context.colorPatternGoal == PHOrbMaxGoals) return PHOrbBasicTypes;
    unsigned required = 0;
    for (unsigned g = 0; g < context.goals.count; ++g) {
        const auto &goal = context.goals.items[g];
        if ((goal.kind == PHOrbGoalColors && goal.count == Count(goal.colors)) ||
            (goal.kind == PHOrbGoalMatch && Count(goal.colors) == 1)) required |= goal.colors;
    }
    const auto &patterns = context.patterns[context.colorPatternGoal];
    unsigned best = PHOrbBasicTypes;
    size_t fewest = movements.size();
    for (unsigned c = 0; c < PHOrbBasicTypes; ++c) {
        if (!(required & ~context.unmatchable & (1u << c))) continue;
        Bits fixed = 0;
        for (unsigned i = 0; i < context.width * context.height; ++i)
            if (initial[i] == c) fixed |= Bits(1) << i;
        fixed &= ~context.dynamicSpinners;
        if (RepairColor(fixed,patterns,c,context,&movements.front(),true).value) continue;
        size_t choices = 0;
        for (size_t i = 1; i < movements.size(); ++i)
            if (RepairColor(fixed,patterns,c,context,&movements[i],true).value) ++choices;
        if (choices && choices < fewest) { best = c; fewest = choices; }
    }
    return best;
}

// A tag identifies a template on the board before gravity. Keep the actual
// missing cells and unused supply, excluding phase-dependent spinner colours.
RepairTarget LayoutRepair(const Context &context, unsigned goal, uint16_t tag,
    const std::array<Bits, PHOrbTypes> &colors, Bits used = 0) {
    if (!tag) return {};
    const Bits cells = context.patterns[goal][(tag - 1) / PHOrbBasicTypes].cells;
    if (cells & context.dynamicSpinners) return {};
    const Bits color = colors[(tag - 1) % PHOrbBasicTypes];
    return {cells & ~color, color & ~(cells | used | context.blocked)};
}

// Only an endpoint in the same legal component as the holes and enough
// distinct donors can help. A held donor needs to reach a hole. Otherwise
// either end of a transfer can be the next useful swap.
template <typename Movement>
uint8_t CursorRepairDistance(const Node &node, const Movement &movement) {
    const auto &repair = node.score.repair;
    if (node.thornContacts || !repair.holes) return PHOrbMaxCells;
    const unsigned cursor = node.path[node.length - 1];
    const Bits reachable = movement.reachable[cursor];
    const Bits donors = repair.donors & reachable;
    if ((repair.holes & ~reachable) || Count(donors) < Count(repair.holes)) return PHOrbMaxCells;
    const Bits held = Bits(1) << cursor;
    const Bits targets = (donors & held) ? repair.holes : repair.holes | donors;
    if (targets & held) return 0;
    for (unsigned d = 1; d <= movement.distanceDepth[cursor]; ++d)
        if (movement.distanceMasks[cursor][d] & targets) return uint8_t(d);
    return PHOrbMaxCells;
}

void ColorGuidance(Score &score, const std::array<Bits, PHOrbTypes> &colors, const Context &context,
    const ColorMovement *movement = nullptr) {
    if (!context.colorGuidance) return;
    score.colorProgress.fill(0); score.colorGuidedProgress = 0;
    score.missingColors = 0; score.weakestColor = PHOrbBasicTypes;
    // A guaranteed later cascade still satisfies an ordinary colour goal,
    // but cannot fill a fixed plan's first-removal colour requirement. Keep
    // the public hits and exact evaluator unchanged; adjust only these hints.
    const unsigned firstRequired = context.fixedColorGuidance ? context.fixedBoard.firstColors : 0;
    const unsigned matched = (score.matchedColors & ~firstRequired) |
        (score.result.firstWaveColors & firstRequired);
    if (context.colorPatternGoal == PHOrbMaxGoals) return;
    const bool missingFirstHearts = context.guideFirstWaveHearts && !(score.result.firstWaveColors & 32);
    std::array<ColorHint, PHOrbBasicTypes> hints{};
    for (unsigned c = 0; c < PHOrbBasicTypes; ++c) if (context.wantedColors & (1u << c)) {
        if ((matched & (1u << c)) && !(c == 5 && missingFirstHearts)) score.colorProgress[c] = 4096;
        else {
            hints[c] = RepairColor(colors[c] & ~context.dynamicSpinners,context.patterns[context.colorPatternGoal],
                c,context,movement,context.thornStartDiversity);
            if (c == context.dropColor) hints[c].value = std::max(hints[c].value,unsigned(score.dropProgress));
            score.colorProgress[c] = hints[c].value;
        }
    }
    unsigned weakest = 4096, repairColor = PHOrbBasicTypes;
    for (unsigned g = 0; g < context.goals.count; ++g) {
        const auto &goal = context.goals.items[g];
        const bool colorGoal = goal.kind == PHOrbGoalColors || (context.colorRecovery && goal.kind == PHOrbGoalMatch);
        const unsigned hits = goal.kind == PHOrbGoalColors && firstRequired ?
            Count(matched & goal.colors) : score.result.goalHits[g];
        if (colorGoal) score.layouts[g] = 0;
        if (!colorGoal || hits >= goal.count) {
            score.colorGuidedProgress += score.goalProgress[g]; continue;
        }
        std::array<unsigned, PHOrbBasicTypes> order{{0,1,2,3,4,5}};
        const unsigned clauseMatched = PHOrbGoalNeedsFirstWaveHearts(&context.goals,&goal) ? score.result.firstWaveColors : matched;
        const unsigned missing = goal.colors & ~context.unmatchable & ~clauseMatched;
        const auto value = [&](unsigned c) { return missing & (1u << c) ? hints[c].value : 0u; };
        std::sort(order.begin(), order.end(), [&](unsigned a, unsigned b) {
            if (value(a) != value(b)) return value(a) > value(b);
            if (bool(missing & (1u << a)) != bool(missing & (1u << b))) return bool(missing & (1u << a));
            return a < b;
        });
        unsigned near = 0;
        // A subset/count goal needs only its best remaining colours, never
        // every colour named in the mask. No new mandatory goal is added.
        for (unsigned i = 0; i < unsigned(goal.count - hits); ++i) {
            const unsigned c = order[i];
            if (!(missing & (1u << c))) continue;
            near += hints[c].value;
            if (hints[c].value < weakest) {
                weakest = hints[c].value; score.weakestColor = uint8_t(c);
            }
            score.layouts[g] = hints[c].tag;
            // Only choose among the colours needed by this subset. Prefer
            // the pass's focus, then the weakest repair with a fixed layout.
            if (context.cursorGuidance && hints[c].tag &&
                (repairColor == PHOrbBasicTypes || c == context.colorFocus ||
                 (repairColor != context.colorFocus && hints[c].value < hints[repairColor].value))) repairColor = c;
        }
        score.missingColors |= uint8_t(missing);
        score.colorGuidedProgress += (hits * 4096 + near) / goal.count;
    }
    if (context.cursorGuidance) score.repair = repairColor == PHOrbBasicTypes ? RepairTarget{} :
        LayoutRepair(context,context.colorPatternGoal,hints[repairColor].tag,colors);
}

constexpr unsigned HintLimit = 6;
struct ShapeHint {
    Bits cells = 0, border = 0;
    unsigned value = 0;
    uint16_t tag = 0;
    uint8_t color = 0;
    bool exact = false;
};
struct ShapeHints { std::array<ShapeHint, HintLimit> items{}; unsigned count = 0; };

void OfferHint(ShapeHints &hints, const ShapeHint &hint) {
    unsigned at = 0;
    while (at < hints.count && (hints.items[at].value > hint.value ||
        (hints.items[at].value == hint.value && hints.items[at].tag < hint.tag))) ++at;
    if (at == HintLimit) return;
    hints.count = std::min(HintLimit, hints.count + 1);
    for (unsigned i = hints.count - 1; i > at; --i) hints.items[i] = hints.items[i - 1];
    hints.items[at] = hint;
}

// In a shared rotation, cells of one initial colour change together. A
// different initial colour cannot be the same target at the same time. Only
// adjacent *marked* cells merge a filled template into a larger group.
unsigned SpinnerBorderCost(Bits filled, Bits border, unsigned color, const Context &context) {
    unsigned worst = Count(MarkedRuns(filled,context) & border);
    if (!(context.spinnerColors & (1u << color))) return worst;
    for (Bits group : context.spinnerGroups) if (group)
        worst = std::max(worst,Count(MarkedRuns(filled | group,context) & border));
    return worst;
}

bool SpinnerLineGoals(const Context &context) {
    if (context.variants < 2 || !context.dynamicSpinners || !context.shapeGoals) return false;
    // A single spinner can join an otherwise isolated column or heart four.
    // Use the common layout in the existing multi-shape recovery pass only.
    if (Count(context.dynamicSpinners) == 1 && context.shapeGoals < 2) return false;
    for (unsigned g = 0; g < context.goals.count; ++g) {
        const auto &goal = context.goals.items[g];
        if (!ShapeGoal(goal.kind)) continue;
        if (goal.count != 1 || !context.hasStableLayouts[g] ||
            (goal.kind != PHOrbGoalPureColumn && goal.kind != PHOrbGoalFour && goal.kind != PHOrbGoalColumn)) return false;
    }
    return true;
}

ShapeHints FindShapeHints(const std::array<Bits, PHOrbTypes> &colors, Bits used,
                         unsigned hits, unsigned g, const Context &context) {
    ShapeHints hints;
    const auto &goal = context.goals.items[g];
    const bool met = hits >= goal.count;
    if (met && goal.count != 1) return hints;
    const bool exact = context.exactShape[g];
    for (unsigned c = 0; c < PHOrbBasicTypes; ++c) {
        if (!(goal.colors & (1u << c)) || (context.unmatchable & (1u << c))) continue;
        const Bits color = colors[c];
        for (unsigned p = 0; p < context.patterns[g].size(); ++p) {
            const auto &pattern = context.patterns[g][p];
            // Dense spinner masks can remove every stable template of a
            // goal. In that case retain per-phase hints immediately; a zero
            // guidance score must not consume the primary pass's budget.
            if (context.stableHints && context.hasStableLayouts[g] && !(pattern.stableColors & (1u << c))) continue;
            ShapeHint hint{pattern.cells, pattern.border, 4096, uint16_t(1 + p * PHOrbBasicTypes + c), uint8_t(c), exact};
            if (met) {
                const Bits matched = context.spinnerLineRepair ? color : used & color;
                if ((pattern.cells & matched) != pattern.cells) continue;
                if (context.spinnerLineRepair && exact && SpinnerBorderCost(color,pattern.border,c,context)) continue;
                OfferHint(hints, hint);
                continue;
            }
            // Additional groups must not overlap or join already counted
            // groups of this goal. Other goals can reuse a real match.
            if ((pattern.cells & used) || (pattern.border & used & color)) continue;
            const unsigned size = Count(pattern.cells);
            Bits holes = pattern.cells & ~color;
            if (holes & context.blocked) continue;
            const unsigned missing = Count(holes);
            // No repair can score above the cost of filling its holes alone.
            // Discard that upper bound before computing runs and distances.
            if (hints.count == HintLimit && 3072 * size / (size + context.shapeHoleWeight * missing) < hints.items.back().value) continue;
            // Only a neighbouring *marked* orb would merge into an exact
            // shape after filling; unmarked same-colour neighbours are fine.
            unsigned interference = 0;
            if (exact) interference = context.spinnerLineRepair ? SpinnerBorderCost(color | pattern.cells,pattern.border,c,context) :
                Count(MarkedRuns(color | pattern.cells, context) & pattern.border);
            unsigned cost = context.shapeHoleWeight * missing + context.borderRepairWeight * interference;
            hint.value = 3072 * size / (size + cost);
            if (hints.count == HintLimit && hint.value < hints.items.back().value) continue;
            const Bits supply = color & ~pattern.cells & ~used & ~context.blocked;
            if (Count(supply) < missing) continue;
            bool reachable = true;
            if (context.spinnerLineRepair || (context.squareUniqueSupply && goal.kind == PHOrbGoalSquare)) {
                if (!DistinctSupplyCost(holes,supply,context,context.shapeDistanceWeight,cost)) continue;
                holes = 0;
            }
            while (holes && reachable) {
                const unsigned cell = unsigned(__builtin_ctzll(holes)); holes &= holes - 1;
                unsigned distance = 1;
                while (distance <= context.distanceDepth[cell] && !(context.distanceMasks[cell][distance] & supply)) ++distance;
                if (distance > context.distanceDepth[cell]) { reachable = false; break; }
                cost += context.shapeDistanceWeight * (distance - 1);
            }
            if (!reachable) continue;
            // Supply costs are optimistic. Legal swaps and exact evaluation decide hits.
            hint.value = 3072 * size / (size + cost);
            OfferHint(hints, hint);
        }
    }
    return hints;
}

unsigned ShapeNear(const ShapeHints &hints, unsigned remaining) {
    unsigned near = 0, count = 0;
    std::array<unsigned, HintLimit> selected{};
    for (unsigned i = 0; i < hints.count && count < remaining; ++i) {
        const auto &candidate = hints.items[i];
        bool compatible = true;
        for (unsigned k = 0; k < count; ++k) {
            const auto &other = hints.items[selected[k]];
            if ((candidate.cells & other.cells) || (candidate.color == other.color && (candidate.border & other.cells)))
                compatible = false;
        }
        if (compatible) { selected[count++] = i; near += candidate.value; }
    }
    return near;
}

// The best single column may touch both of the next two even though those
// two are compatible with each other. Compare pairs within the retained
// hints, using each donor at most once. A lone hint still counts as progress.
unsigned ShapePairNear(const ShapeHint *hints, unsigned count, const std::array<Bits, PHOrbTypes> &colors,
                       Bits used = 0, Bits blocked = 0, uint16_t *layout = nullptr) {
    unsigned near = 0;
    for (unsigned i = 0; i < count; ++i) {
        const auto &first = hints[i];
        if (first.value > near) {
            near = first.value;
            if (layout) *layout = first.tag;
        }
        for (unsigned j = i + 1; j < count; ++j) {
            const auto &second = hints[j];
            const unsigned sum = first.value + second.value;
            if (sum <= near || (first.cells & second.cells)) continue;
            if (first.color == second.color) {
                if ((first.border & second.cells) || (second.border & first.cells)) continue;
                const Bits cells = first.cells | second.cells;
                const Bits supply = colors[first.color] & ~used & (~blocked | cells);
                if (Count(supply) < Count(cells)) continue;
            }
            near = sum;
            if (layout) *layout = first.tag;
        }
    }
    return near;
}

// Hints on an ACTUALLY simulated gravity board. Coordinates and donors from
// different waves are never combined. No movement-distance claim survives
// gravity; only remaining colour inventory, holes and marked borders guide.
unsigned CascadeShapeNear(const std::array<Bits, PHOrbTypes> &colors, unsigned g,
    unsigned remaining, const Context &context) {
    const auto &goal = context.goals.items[g];
    if (goal.kind == PHOrbGoalExact) {
        unsigned near = 0;
        for (unsigned c = 0; c < PHOrbBasicTypes; ++c) {
            if (!(goal.colors & (1u << c)) || (context.unmatchable & (1u << c))) continue;
            Bits pending = colors[c];
            while (pending) {
                Bits group = pending & (~pending + 1), frontier = group;
                while (frontier) { frontier = Neighbours(frontier,context) & pending & ~group; group |= frontier; }
                pending &= ~group;
                const unsigned size = Count(group), filled = std::min(size,unsigned(goal.length));
                near = std::max(near,3072 * filled / (goal.length + (size > goal.length ? size-goal.length : 0)));
            }
        }
        return near; // One optimistic group only; never double-count its donors.
    }
    if (!ShapeGoal(goal.kind)) return 0;
    ShapeHints hints;
    const bool packSquarePair = goal.kind == PHOrbGoalSquare && remaining == 2;
    const bool exact = context.exactShape[g];
    std::array<ShapeHints, 4> regionalHints{};
    std::array<unsigned, PHOrbBasicTypes> supply{};
    for (unsigned c = 0; c < PHOrbBasicTypes; ++c) {
        if (!(goal.colors & (1u << c)) || (context.unmatchable & (1u << c))) continue;
        const Bits color = colors[c];
        supply[c] = Count(color);
        for (unsigned p = 0; p < context.patterns[g].size(); ++p) {
            const auto &pattern = context.patterns[g][p];
            const unsigned size = Count(pattern.cells);
            if (supply[c] < size) continue;
            const unsigned holes = Count(pattern.cells & ~color);
            const unsigned border = exact ? Count(MarkedRuns(color | pattern.cells,context) & pattern.border) : 0;
            const unsigned value = 3072 * size / (size + context.shapeHoleWeight * holes + context.borderRepairWeight * border);
            const ShapeHint hint{pattern.cells,pattern.border,value,uint16_t(1 + p * PHOrbBasicTypes + c),uint8_t(c),exact};
            if (packSquarePair) {
                const unsigned topLeft = unsigned(__builtin_ctzll(pattern.cells));
                const unsigned centerX = topLeft % context.width + 1;
                const unsigned centerY = topLeft / context.width + 1;
                const unsigned region = 2 * centerX / context.width + 2 * (2 * centerY / context.height);
                OfferHint(regionalHints[region], hint);
            } else {
                OfferHint(hints, hint);
            }
        }
    }
    if (packSquarePair) {
        std::array<ShapeHint, 4 * HintLimit> candidates{};
        unsigned candidateCount = 0;
        for (const auto &region : regionalHints) {
            std::copy_n(region.items.begin(), region.count, candidates.begin() + candidateCount);
            candidateCount += region.count;
        }
        return ShapePairNear(candidates.data(),candidateCount,colors);
    }
    if (remaining == 2 && PHOrbIsStrictColumn(&context.goals,goal.kind))
        return ShapePairNear(hints.items.data(),hints.count,colors);

    unsigned near = 0, selectedCount = 0;
    std::array<unsigned,HintLimit> selected{};
    for (unsigned i = 0; i < hints.count && selectedCount < remaining; ++i) {
        const auto &candidate = hints.items[i];
        const unsigned needed = Count(candidate.cells);
        if (supply[candidate.color] < needed) continue;
        bool compatible = true;
        for (unsigned k = 0; k < selectedCount; ++k) {
            const auto &other = hints.items[selected[k]];
            if ((candidate.cells & other.cells) || (candidate.color == other.color && (candidate.border & other.cells)))
                compatible = false;
        }
        if (!compatible) continue;
        supply[candidate.color] -= needed; selected[selectedCount++] = i; near += candidate.value;
    }
    return near;
}

unsigned LayoutConflict(const ShapeHint &a, const ShapeHint &b) {
    if (a.color != b.color) return Count(a.cells & b.cells);
    // Equal-colour goals may reuse an identical/subset match, e.g. a four
    // and a 5x4 full column. Touching exact templates would merge instead.
    return Count((a.exact ? b.cells & a.border : 0) | (b.exact ? a.cells & b.border : 0));
}

void JointGuidance(Score &score, const std::array<ShapeHints, PHOrbMaxGoals> &hints, const Context &context) {
    unsigned penalty = 0, pairs = 0, largest = 0;
    for (unsigned g = 0; g < context.goals.count; ++g) for (unsigned h = g + 1; h < context.goals.count; ++h) {
        if (context.goals.items[g].count != 1 || context.goals.items[h].count != 1 || !hints[g].count || !hints[h].count) continue;
        const unsigned independent = hints[g].items[0].value + hints[h].items[0].value;
        unsigned joint = 0, ga = 0, hb = 0;
        for (unsigned a = 0; a < hints[g].count; ++a) for (unsigned b = 0; b < hints[h].count; ++b) {
            const unsigned sum = hints[g].items[a].value + hints[h].items[b].value;
            const unsigned value = sum - std::min(sum, 768 * LayoutConflict(hints[g].items[a], hints[h].items[b]));
            if (value > joint) { joint = value; ga = a; hb = b; }
        }
        const unsigned loss = independent - joint;
        penalty += loss; ++pairs;
        if (pairs == 1 || loss > largest) {
            largest = loss;
            score.layouts[g] = hints[g].items[ga].tag; score.layouts[h] = hints[h].items[hb].tag;
        }
    }
    score.jointPenalty = pairs ? penalty / pairs : 0;
}

// Follow the chosen joint layout for the weakest unfinished shape. A group
// already counted for another copy of this shape cannot supply its donors.
RepairTarget ShapeRepair(const Score &score, const Context &context,
    const std::array<Bits, PHOrbTypes> &colors, const std::array<Bits, PHOrbMaxGoals> &used) {
    RepairTarget repair;
    unsigned weakest = 4096;
    for (unsigned g = 0; g < context.goals.count; ++g) {
        if (!ShapeGoal(context.goals.items[g].kind) || score.goalProgress[g] >= weakest) continue;
        const auto target = LayoutRepair(context,g,score.layouts[g],colors,used[g]);
        if (target.holes) { repair = target; weakest = score.goalProgress[g]; }
    }
    return repair;
}

unsigned FirstWaveComboProgress(const Score &score, const Context &context) {
    const unsigned required = context.goals.minimumFirstWaveCombos;
    return required ? 4096u * std::min(required,unsigned(score.result.firstWaveCombos)) / required : 0;
}

void FinishProgress(Score &score, const Context &context) {
    unsigned total = FirstWaveComboProgress(score,context), weakest = 4096;
    score.missing = 0; score.focus = 0;
    for (unsigned g = 0; g < context.goals.count; ++g) {
        total += score.goalProgress[g];
        if (score.goalProgress[g] < weakest) { weakest = score.goalProgress[g]; score.focus = uint8_t(g); }
        if (score.result.goalHits[g] < context.goals.items[g].count) score.missing |= uint8_t(1u << g);
    }
    // A weak remaining condition matters more than surplus combos. Pairwise
    // layout penalties are guidance, never feasibility proofs or goal hits.
    if (context.shapeGoals > 1) total += weakest;
    score.progress = total - std::min(total, score.jointPenalty);
}

// All matches in a wave are marked together. Only existing orbs fall; no
// random skyfall or leader-added combos. Exact shapes require an entire
// first-wave group, so a 3x4 blob is never reported as a 3x3 square.
bool ReleaseHazardsSafe(const PHOrbEvaluation &result, bool allowPoisonWithHeartFour, bool requireHeart = true) {
    return !result.unmatchedBombs &&
        (!result.poisonErased || (allowPoisonWithHeartFour && (!requireHeart || result.heartFours)));
}

using FirstWaveGroups = std::array<Bits, PHOrbMaxCells / 3>;
struct RemovalCapture {
    FirstWaveGroups *first = nullptr;
#ifdef PH_ORB_RUST_SHADOW
    PHOrbRustPhase *phase = nullptr;
#endif
};

// With three donors, the least total grid distance to a straight triple has
// a closed form. Assign sorted coordinates to three consecutive cells. Their
// preferred starting positions have a median that minimizes displacement.
// This guides exploration only. Every swap still follows the captured board.
unsigned ThreeOrbLineDistance(Bits orbs,unsigned width,unsigned height) {
    std::array<int,3> xs{},ys{};
    for (unsigned i=0;i<3;++i) {
        const unsigned cell=unsigned(__builtin_ctzll(orbs)); orbs&=orbs-1;
        xs[i]=int(cell%width); ys[i]=int(cell/width);
    }
    std::sort(xs.begin(),xs.end()); // Bit order already sorts the rows.
    const auto along=[](const std::array<int,3> &p,int span) {
        std::array<int,3> starts{p[0],p[1]-1,p[2]-2};
        std::sort(starts.begin(),starts.end());
        const int start=std::clamp(starts[1],0,span-3);
        return std::abs(starts[0]-start)+std::abs(starts[1]-start)+std::abs(starts[2]-start);
    };
    return unsigned(std::min(along(xs,int(width))+ys[2]-ys[0],along(ys,int(height))+xs[2]-xs[0]));
}

// Geometry after gravity describes a possible next group, not a drag on the
// original board. Measure each orthogonal pair once, without wrapping rows.
unsigned SettledCluster(Bits orbs, unsigned count, unsigned minimum, const Context &context) {
    const Bits pairs[] = {orbs & (orbs >> 1) & ~context.rightEdge, orbs & (orbs >> context.width)};
    const unsigned adjacent = Count(pairs[0]) + Count(pairs[1]);
    if (minimum != 3) return adjacent;
    const unsigned span = context.width + context.height - 2;
    if (count == 3) return adjacent + span - std::min(span,ThreeOrbLineDistance(orbs,context.width,context.height));

    // Larger inventories may contain several pairs. Find the nearest third
    // orb outside a pair, stopping as soon as another pair cannot improve it.
    unsigned nearest = span;
    for (unsigned axis = 0; axis < 2; ++axis) {
        for (Bits starts = pairs[axis]; starts && nearest > 1; starts &= starts - 1) {
            const Bits start = starts & (~starts + 1);
            const Bits pair = start | (start << (axis ? context.width : 1));
            Bits reached = pair;
            for (unsigned d = 1; d < nearest; ++d) {
                reached |= Neighbours(reached,context);
                if (reached & orbs & ~pair) { nearest = d; break; }
            }
        }
    }
    return adjacent + span - nearest;
}

// The ordinary total-Combo rescue has no shape clauses. Charge the actual
// groups already consumed, then count whole groups left per matchable colour.
// Never encourage a future poison or bomb clear to make up a shortfall.
void SettledComboGuidance(Score &score, const std::array<Bits, PHOrbTypes> &settled, const Context &context) {
    if (!context.runStarts[0] && !context.runStarts[1]) return;
    const unsigned minimum = std::max(context.minErase,context.minMatch);
    unsigned capacity = score.result.combos, cluster = 0;
    for (unsigned color = 0; color <= PHOrbJammer; ++color) {
        if (context.unmatchable & (1u << color)) continue;
        const unsigned count = Count(settled[color]);
        if (count < minimum) continue;
        capacity += count / minimum;
        cluster += SettledCluster(settled[color],count,minimum,context);
    }
    score.comboCapacity = uint8_t(capacity);
    // At most 71 adjacent edges plus 7 colour spans of at most 11 on a 7x6.
    score.settledCluster = uint8_t(cluster);
}

// Called only when the first wave has no exact four. A filled window then
// needs separation. A one-hole window needs a spare heart outside the line.
unsigned FourHeartLineDistance(Bits hearts, const Context &context) {
    unsigned distance = 4;
    for (unsigned axis = 0; axis < 2; ++axis) {
        const unsigned stride = axis ? context.width : 1;
        const Bits line = 1 | (Bits(1) << stride) | (Bits(1) << (2 * stride)) | (Bits(1) << (3 * stride));
        Bits starts = context.runStarts[axis] & (context.runStarts[axis] >> stride);
        for (; starts; starts &= starts - 1) {
            const Bits window = line << __builtin_ctzll(starts);
            const Bits missing = window & ~hearts;
            const unsigned holes = Count(missing);
            if (!holes) return 1;
            if (holes == 1) {
                if (!(missing & context.blocked) && (MoveNeighbours(missing,context) & hearts & ~window & ~context.blocked)) return 1;
                distance = std::min(distance,2u);
            } else distance = std::min(distance,holes);
        }
    }
    return distance;
}
unsigned HeartRecoveryLineHoles(Bits hearts, const Context &context) {
    const unsigned donors=Count(hearts), length=donors<6 ? donors : 3;
    unsigned holes=length;
    for (unsigned axis=0;axis<2;++axis) {
        const unsigned stride=axis ? context.width : 1;
        Bits line=0,starts=context.runStarts[axis];
        for (unsigned i=0;i<length;++i) line|=Bits(1)<<(i*stride);
        for (unsigned i=3;i<length;++i) starts&=context.runStarts[axis]>>((i-2)*stride);
        for (;starts && holes;starts&=starts-1) {
            const unsigned cell=unsigned(__builtin_ctzll(starts));
            holes=std::min(holes,length-Count(hearts&(line<<cell)));
        }
    }
    return holes;
}

// Shared by attack scoring and the diagnostic capture of a five-orb group.
unsigned FiveOrbShape(Bits group, unsigned width, unsigned height) {
    unsigned minX = width, minY = height, maxX = 0, maxY = 0;
    for (Bits rest = group; rest; rest &= rest - 1) {
        const unsigned cell = unsigned(__builtin_ctzll(rest));
        minX = std::min(minX, cell % width);
        maxX = std::max(maxX, cell % width);
        minY = std::min(minY, cell / width);
        maxY = std::max(maxY, cell / width);
    }
    if (maxX - minX != 2 || maxY - minY != 2) return PHOrbAttackPlain;
    unsigned mask = 0;
    for (unsigned y = 0; y < 3; ++y) for (unsigned x = 0; x < 3; ++x)
        if (group & (Bits(1) << ((minY + y) * width + minX + x))) mask |= 1u << (y * 3 + x);
    if (mask == 0xba) return PHOrbAttackCross;
    if (mask == 0x1c9 || mask == 0x1e4 || mask == 0x04f || mask == 0x127) return PHOrbAttackL;
    if (mask == 0x097 || mask == 0x1d2 || mask == 0x079 || mask == 0x13c) return PHOrbAttackT;
    return PHOrbAttackPlain;
}

PHOrbPhaseShapes FirstWaveShapes(const PHOrbEvaluation &value, const Cells &layout,
                                 const Bits *groups, const Context &context) {
    PHOrbPhaseShapes shapes{};
    std::copy_n(value.rowGroups, PHOrbBasicTypes, shapes.rowGroups);
    std::copy_n(value.squareGroups, PHOrbBasicTypes, shapes.squareGroups);
    for (unsigned i = 0; i < value.firstWaveCombos; ++i) {
        const Bits group = groups[i];
        if (Count(group) != 5) continue;
        const unsigned color = layout[unsigned(__builtin_ctzll(group))];
        if (color >= PHOrbBasicTypes) continue;
        const unsigned shape = FiveOrbShape(group, context.width, context.height);
        if (shape == PHOrbAttackL) ++shapes.lGroups[color];
        if (shape == PHOrbAttackCross) ++shapes.crossGroups[color];
    }
    return shapes;
}

Score EvaluateStatic(Cells cells, const Context &context, RemovalCapture capture = {}) {
    Score score;
    auto &result = score.result;
    const unsigned width = context.width, height = context.height, size = width * height;
    std::array<Bits, PHOrbTypes> colors{};
    std::array<Bits, PHOrbMaxGoals> used{};
    std::array<ShapeHints, PHOrbMaxGoals> hints{};
    std::array<unsigned, PHOrbMaxGoals> cascadeProgress{};
    result.cascadeShapes = context.cascadeShapes;
    unsigned matchedColors = 0, firstColors = 0, resolvedCombos = 0;
    unsigned unmatchable = context.unmatchable;
    const bool recovery = context.fixedBoard.unmatchableRecoveryColors != 0;
    unsigned firstNativeGroup = size;
    bool firstGroupRecovers = false;
    unsigned attackContribution[6]{};
    double heartEstimate=0;
    PHOrbAttackMatches attackMatches{};
    for (unsigned i = 0; i < size; ++i) {
        colors[cells[i]] |= Bits(1) << i;
        if (i % width + 1 < width && cells[i] == cells[i + 1]) ++score.potential;
        if (i + width < size && cells[i] == cells[i + width]) ++score.potential;
        if (i % width + 2 < width && cells[i] == cells[i + 2]) ++score.potential;
        if (i + 2 * width < size && cells[i] == cells[i + 2 * width]) ++score.potential;
    }
    auto waveColors = colors;
    std::array<Bits,PHOrbBasicTypes> afterClearColors{};
    for (unsigned wave = 0; wave < size / 3; ++wave) {
        // A stationary thorn can participate after gravity even when every
        // first-wave triple is blocked. Rank three donors on the same actual
        // wave, never by combining cells from different boards or phases.
        if (context.dropColor < PHOrbBasicTypes) {
            Bits donors = waveColors[context.dropColor];
            if (!wave) donors &= ~context.dynamicSpinners;
            if (Count(donors) == 3) {
                const unsigned distance = ThreeOrbLineDistance(donors,width,height);
                score.dropProgress = std::max(score.dropProgress,uint16_t(3072 * 3 / (3 + distance)));
            }
        }
        if (wave && context.cascadeGuidance) {
            for (unsigned g = 0; g < context.goals.count; ++g) {
                const unsigned required = context.goals.items[g].count, hits = result.goalHits[g];
                if (hits < required) cascadeProgress[g] = std::max(cascadeProgress[g],
                    (hits * 4096 + CascadeShapeNear(waveColors,g,required-hits,context)) / required);
            }
        }
        // The first board on which a blocked colour can actually form its four.
        if (wave == 1 && context.guidance && context.fixedBoard.generalUnmatchableRecovery && result.unmatchableRecovered)
            std::copy_n(waveColors.begin(),afterClearColors.size(),afterClearColors.begin());
        Bits marked = 0;
        for (unsigned c = 0; c < PHOrbTypes; ++c) {
            if (unmatchable & (1u << c)) continue;
            Bits matches = MarkedRuns(waveColors[c], context);
            if (context.minMatch > context.minErase) {
                Bits pending = matches; matches = 0;
                while (pending) {
                    Bits group = pending & (~pending + 1), frontier = group;
                    while (frontier) { frontier = Neighbours(frontier, context) & pending & ~group; group |= frontier; }
                    pending &= ~group;
                    if (Count(group) >= context.minMatch) matches |= group;
                }
            }
            marked |= matches;
        }
        if (!wave) result.unmatchedBombs = uint8_t(Count(waveColors[PHOrbBomb] & ~marked));
        if (!marked) break;
        if (wave) result.cascadeWaves = uint8_t(wave);
        Bits pending = marked;
        while (pending) {
            const unsigned start = unsigned(__builtin_ctzll(pending)), color = cells[start];
            Bits group = Bits(1) << start, frontier = group;
            while (frontier) { frontier = Neighbours(frontier, context) & pending & waveColors[color] & ~group; group |= frontier; }
            pending &= ~group;
            const unsigned count = Count(group);
            bool row=false,square=false;
            if (!wave && color<6) {
                const Bits rowMask=(Bits(1)<<width)-1;
                if (count>=width) for (unsigned y=0;y<height && !row;++y)
                    row=(group&(rowMask<<(y*width)))==(rowMask<<(y*width));
                if (count==9) {
                    const unsigned x=start%width,y=start/width;
                    if (x+3<=width && y+3<=height) {
                        const Bits mask=(Bits(7)<<(y*width+x))|(Bits(7)<<((y+1)*width+x))|(Bits(7)<<((y+2)*width+x));
                        square=group==mask;
                    }
                }
                result.rowGroups[color]+=row;
                result.squareGroups[color]+=square;
                result.linkGroups[color]+=count>=context.activity.linkLength;
                result.largestGroups[color]=uint8_t(std::max(unsigned(result.largestGroups[color]),count));
            }
            if (!wave && color<5 && context.attack.roster.known) {
                unsigned shape=PHOrbAttackPlain;
                if (count==4) shape=PHOrbAttackFour;
                if (square) shape=PHOrbAttackSquare;
                if (count==5) shape=FiveOrbShape(group,width,height);
                attackMatches.groups[color][shape]+=(count+1)*.25;
                attackMatches.colors|=1u<<color;
                attackMatches.largest[color]=std::max(attackMatches.largest[color],count);
                attackMatches.rows[color]+=row;
                if (count==height) {
                    Bits column=0;
                    for (unsigned y=0;y<height;++y) column|=Bits(1)<<(y*width+start%width);
                    if (column==group) ++attackMatches.columns[color];
                }
            }
            if (color < 5) result.resolvedAttackColors |= uint8_t(1u << color);
            if (recovery && !wave) {
                // Native scan is bottom row first, then left-to-right. Credit
                // only its FIRST actual group, before later queue allocations.
                Bits component = group, edge = group;
                while (edge) { edge = Neighbours(edge,context) & waveColors[color] & ~component; component |= edge; }
                unsigned order = size; Bits members = component;
                while (members) {
                    const unsigned cell = unsigned(__builtin_ctzll(members)); members &= members - 1;
                    order = std::min(order,(height - 1 - cell / width) * width + cell % width);
                }
                if (order < firstNativeGroup) {
                    firstNativeGroup = order;
                    firstGroupRecovers = component == group && count == 4 &&
                        (context.fixedBoard.unmatchableRecoveryColors & (1u << color));
                }
            }
            const bool afterClear = wave && result.unmatchableRecovered && (context.unmatchable & (1u << color));
            if (afterClear) {
                result.recoveredColors |= uint8_t(1u << color);
                if (color == 5 && count == 4) ++result.recoveryHeartFours;
            }
#ifdef PH_ORB_RUST_SHADOW
            if (capture.phase) capture.phase->groups[resolvedCombos] = group;
#endif
            ++resolvedCombos;
            if (color < PHOrbBasicTypes && count == 4) {
                ++result.resolvedFours;
                if (!wave) { ++result.firstWaveFours; result.firstWaveFourColors |= uint8_t(1u << color); }
            }
            if (color < 5 && (!wave || (afterClear && context.fixedBoard.generalUnmatchableRecovery))) {
                if (count == 4 && context.attack.four[color]) {
                    result.attackShapeValue += context.attack.four[color];
                    result.attackFourColors |= uint8_t(1u << color);
                }
                if (count==height) {
                    Bits column=0;
                    for (unsigned y=0;y<height;++y) column|=Bits(1)<<(y*width+start%width);
                    if (column==group) result.attackShapeValue+=context.attack.column[color];
                }
            }
            if (!wave || !context.activity.firstWaveOnly) {
                ++result.combos; result.erased += uint8_t(count); matchedColors |= 1u << color;
            }
            if (!wave) {
                if (capture.first) (*capture.first)[result.firstWaveCombos] = group;
                ++result.firstWaveCombos;
                firstColors |= 1u << color;
            }
            if (context.activity.firstWaveOnly && !wave && color < 6) {
                attackContribution[color] += count + 1;
            }
            if (color == PHOrbPoison || color == PHOrbMortalPoison) result.poisonErased += uint8_t(count);
            if (color == PHOrbMortalPoison) result.mortalPoisonErased += uint8_t(count);
            if (!wave && color == 5) {
                ++result.heartMatches;
                result.firstWaveHeartOrbs+=uint8_t(count);
                heartEstimate+=PHOrbHeartGroupEstimate(context.healing,count);
            }
            if (!wave && color == 5 && count == 4) {
                bool horizontal = true, vertical = true; Bits rest = group & ~(Bits(1) << start);
                while (rest) {
                    unsigned cell = unsigned(__builtin_ctzll(rest)); rest &= rest - 1;
                    horizontal &= cell / width == start / width; vertical &= cell % width == start % width;
                }
                result.heartFours += horizontal || vertical;
            }
            for (unsigned g = 0; g < context.goals.count; ++g) {
                const auto &goal = context.goals.items[g];
                if (wave && (context.activity.firstWaveOnly || context.goals.bonusFirstWave ||
                    PHOrbGoalNeedsFirstWaveHearts(&context.goals,&goal))) continue;
                if (!(goal.colors & (1u << color))) continue;
                const bool recoveredFour = wave && result.unmatchableRecovered && goal.kind == PHOrbGoalFour &&
                    (context.unmatchable & (1u << color)) && count == 4;
                const bool recoveredShape = wave && result.unmatchableRecovered && context.fixedBoard.generalUnmatchableRecovery &&
                    (context.unmatchable & (1u << color)) && ShapeGoal(goal.kind) && ShapeMatches(group, g, context);
                const bool hit = recoveredFour || recoveredShape || (goal.kind == PHOrbGoalMatch ? count >= goal.length :
                    goal.kind == PHOrbGoalExact ? (!wave || context.cascadeShapes) && count == goal.length :
                    (!wave || context.cascadeShapes) && ShapeGoal(goal.kind) && ShapeMatches(group, g, context));
                if (hit) {
                    ++result.goalHits[g]; if (!wave) used[g] |= group;
                    if (wave && context.cascadeShapes && (ShapeGoal(goal.kind) || goal.kind == PHOrbGoalExact))
                        ++result.cascadeGoalHits[g];
                }
            }
        }
        if (recovery && !wave && firstGroupRecovers &&
            (context.fixedBoard.generalUnmatchableRecovery || Count(context.unmatchable & 63u) == 1)) {
            unmatchable = 0;
            result.unmatchableRecovered = true;
        }
        // Activity goals credit first removal only. Retain hypothetical
        // deterministic cascades for conservative poison/bomb safety.
        Bits erased = marked;
        while (erased) { cells[unsigned(__builtin_ctzll(erased))] = Empty; erased &= erased - 1; }
        waveColors.fill(0);
        for (unsigned column = 0; column < width; ++column) {
            int target = int(height) - 1;
            for (int row = int(height) - 1; row >= 0; --row) {
                uint8_t value = cells[unsigned(row) * width + column];
                if (value == Empty) continue;
                unsigned cell = unsigned(target--) * width + column;
                cells[cell] = value; waveColors[value] |= Bits(1) << cell;
            }
            while (target >= 0) cells[unsigned(target--) * width + column] = Empty;
        }
#ifdef PH_ORB_RUST_SHADOW
        if (capture.phase) {
            capture.phase->groupEnds[wave] = uint8_t(resolvedCombos);
            capture.phase->waves = uint8_t(wave + 1);
            std::copy_n(cells.begin(), size, capture.phase->layouts[wave + 1]);
        }
#endif
    }
    result.remainingHazards = uint8_t(Count(waveColors[PHOrbJammer] | waveColors[PHOrbPoison] | waveColors[PHOrbMortalPoison]));
    if (context.comboDiversity) SettledComboGuidance(score,waveColors,context);
    // Sum (count+1)/4 for each first-wave heart group, then multiply by
    // (Combo+3)/4. Keep the integer numerator: this compares ordinary heart
    // recovery without inventing member RCV or crediting future drops/bonuses.
    result.heartRecoveryUnits=uint16_t((result.firstWaveHeartOrbs+result.heartMatches)*(result.firstWaveCombos+3u));
    result.healingEstimate=PHOrbHealingEstimate(heartEstimate,result.firstWaveCombos);
    result.healingProgress=std::min(result.healingEstimate,context.healing.target);
    result.healingTarget=context.healing.target;
    result.minimalRoute=context.attack.minimal;
    attackMatches.combos=result.firstWaveCombos;
    attackMatches.colors|=firstColors&32u;
    result.attackBaseline=PHOrbAttackBaseline(context.attack.roster,attackMatches,context.attack.comboAdjustment);
    result.attackUntimedBaseline=result.masterAttackBaseline=result.attackBaseline;
    if (context.attack.roster.known) {
        for (const auto &member:context.attack.roster.members) result.masterAwakenings+=member.masterRainbow;
        result.masterColors=uint8_t(Count(result.resolvedAttackColors&context.attack.roster.colors));
        if (result.masterAwakenings && result.masterColors>=4)
            result.masterAttackBaseline=PHOrbAttackBaseline(context.attack.roster,attackMatches,context.attack.comboAdjustment,true);
    }
    if (context.guideHeartMatch) {
        if (context.activity.preferHeartThree) score.heartDistance=uint8_t(ThreeOrbLineDistance(colors[5],width,height));
        else if (context.activity.preferHeartRecovery) score.heartDistance=uint8_t(HeartRecoveryLineHoles(colors[5],context));
        else if (!(result.firstWaveFourColors&32)) score.heartDistance=uint8_t(FourHeartLineDistance(colors[5],context));
    }
    result.attackBaselineKnown=context.attack.roster.known;
    result.attackPreference=context.attack.roster.known;
    for (unsigned c=0;c<5;++c) result.attackPreference |= context.attack.four[c] || context.attack.column[c];
    // Partial colour hints must use the same removal scope as exact hits.
    // A cascade-only colour is still missing from a first-wave objective.
    const unsigned goalColors=context.goals.bonusFirstWave ? firstColors : matchedColors;
    if (context.dropColor < PHOrbBasicTypes && (goalColors & (1u << context.dropColor))) score.dropProgress = 4096;
    for (unsigned g = 0; g < context.goals.count; ++g) {
        const auto &goal = context.goals.items[g];
        if (goal.kind == PHOrbGoalCombo) result.goalHits[g] = context.goals.comboFirstWave ? result.firstWaveCombos : result.combos;
        if (goal.kind == PHOrbGoalColors) result.goalHits[g] = uint8_t(Count(goalColors & goal.colors));
        if (result.goalHits[g] >= goal.count) { ++result.matchedGoals; score.goalProgress[g] = 4096; }
        // Public replay validation needs actual hits only. Avoid template
        // repair/distance work on the session's main-thread verification.
        if (!context.guidance) continue;
        if (result.cascadeGoalHits[g]) {
            // Some original donors have already been consumed after gravity.
            // Do not add original-coordinate hints to those later hits.
            if (result.goalHits[g] < goal.count) score.goalProgress[g] =
                std::max(result.goalHits[g] * 4096u / goal.count,cascadeProgress[g]);
            continue;
        }
        // Stable line repair chooses one common template after exact hits
        // have been intersected. Per-phase best hints can refer to different
        // columns that each fail at a different point in the cycle.
        if (context.spinnerLineRepair && ShapeGoal(goal.kind)) continue;
        if (ShapeGoal(goal.kind)) {
            hints[g] = FindShapeHints(colors, used[g], result.goalHits[g], g, context);
            if (hints[g].count) score.layouts[g] = hints[g].items[0].tag;
        }
        if (result.goalHits[g] >= goal.count) continue;
        unsigned near = 0;
        if (goal.kind == PHOrbGoalColors) {
            std::array<unsigned, 6> partial{};
            for (unsigned c = 0; c < 6; ++c) if ((goal.colors & (1u << c)) &&
                !(context.unmatchable & (1u << c)) && !(goalColors & (1u << c)))
                partial[c] = NearColor(colors[c], context.patterns[g]);
            std::sort(partial.begin(), partial.end(), std::greater<unsigned>());
            for (unsigned i = 0; i < unsigned(goal.count - result.goalHits[g]); ++i) near += partial[i];
        } else if (ShapeGoal(goal.kind)) {
            const unsigned remaining = goal.count - result.goalHits[g];
            if (remaining == 2 && PHOrbIsStrictColumn(&context.goals,goal.kind))
                near = ShapePairNear(hints[g].items.data(),hints[g].count,colors,used[g],context.blocked,&score.layouts[g]);
            else near = ShapeNear(hints[g],remaining);
            if (goal.kind == PHOrbGoalFour && goal.count == 1 && result.unmatchableRecovered && context.fixedBoard.generalUnmatchableRecovery) {
                for (unsigned c = 0; c < 5; ++c) if (context.attack.four[c] && (goal.colors & context.unmatchable & (1u << c)))
                    near = std::max(near,NearColor(afterClearColors[c],context.patterns[g]));
            }
        } else if (goal.kind == PHOrbGoalMatch || goal.kind == PHOrbGoalExact) {
            // Largest connected area is only a heuristic; the actual result
            // above still requires marked triples and the requested length.
            const unsigned linkColors=context.longMatchColors[g];
            const unsigned eligible=(linkColors ? linkColors : goal.colors) & ~context.unmatchable;
            for (unsigned c = 0; c < PHOrbTypes; ++c) {
                if (!(eligible & (1u << c))) continue;
                Bits pool = colors[c] & ~used[g];
                while (pool) {
                    Bits component = pool & (~pool + 1);
                    for (;;) {
                        const Bits expanded = component | (Neighbours(component, context) & pool);
                        if (expanded == component) break;
                        component = expanded;
                    }
                    pool &= ~component;
                    const unsigned tail = Count(component);
                    const unsigned filled = std::min(tail, unsigned(goal.length));
                    const unsigned excess = goal.kind == PHOrbGoalExact && tail > goal.length ? tail - goal.length : 0;
                    // For long links give part of the progress to the largest
                    // first-wave removal of this colour. A loose neighbour can
                    // help form a link but cannot itself complete a marked run.
                    const unsigned removed=linkColors ? result.largestGroups[c] : filled;
                    near = std::max(near, (2048 * filled + 1024 * removed) / (goal.length + excess));
                }
            }
        }
        score.goalProgress[g] = std::max((result.goalHits[g] * 4096 + near) / goal.count,cascadeProgress[g]);
    }
    if (context.guidance && context.shapeGoals > 1 && !context.cascadeShapes && !context.spinnerLineRepair)
        JointGuidance(score, hints, context);
    if (context.cursorGuidance && context.shapeGoals && !context.spinnerLineRepair)
        score.repair = ShapeRepair(score,context,colors,used);
    FinishProgress(score, context);
    score.matchedColors = uint8_t(goalColors);
    result.firstWaveColors = uint8_t(firstColors & 63u);
    // Multi-phase hints are computed once, after exact hits and colour masks
    // have been aggregated. A first-phase colour is not a guaranteed match.
    if (context.variants == 1) ColorGuidance(score, colors, context);
    result.fixedBoardSatisfied =
        !(result.resolvedAttackColors & context.fixedBoard.forbiddenMatchColors) &&
        ((result.firstWaveColors | result.recoveredColors) & context.fixedBoard.firstColors) == context.fixedBoard.firstColors &&
        (!context.fixedBoard.requireHeartFour || result.heartFours > 0 || result.recoveryHeartFours > 0) &&
        (!context.fixedBoard.requireSixColorFours || result.firstWaveFourColors == 63) &&
        (!recovery || result.unmatchableRecovered);
    if (context.fixedBoard.mode == PHOrbFixedBoardMode::OneCombo)
        result.fixedBoardSatisfied &= result.firstWaveCombos == 1 && resolvedCombos == 1 && result.erased == 3;
    if (context.fixedBoard.mode == PHOrbFixedBoardMode::SixColorStall)
        result.fixedBoardSatisfied &= result.resolvedFours == 0;
    if (context.fixedBoard.mode == PHOrbFixedBoardMode::LOnly)
        result.fixedBoardSatisfied &= result.firstWaveCombos == 1 && resolvedCombos == 1 && result.erased == 5;
    if (context.fixedBoard.mode == PHOrbFixedBoardMode::OneCombo || context.fixedBoard.mode == PHOrbFixedBoardMode::LOnly) {
        const unsigned required = context.fixedBoard.mode == PHOrbFixedBoardMode::LOnly ? 5 : 3;
        const unsigned excess = resolvedCombos > 1 ? resolvedCombos - 1 : 0;
        const unsigned removedExcess = result.erased > required ? result.erased - required : required - result.erased;
        score.fixedProgress = resolvedCombos ? 4096u / (1 + excess + removedExcess) : 0;
    } else {
        score.fixedProgress = 512u * Count(result.firstWaveColors & context.fixedBoard.firstColors) +
            (context.fixedBoard.requireHeartFour && result.heartFours ? 512u : 0u);
        if (context.fixedBoard.requireSixColorFours) score.fixedProgress += 512u * Count(result.firstWaveFourColors);
        if (recovery) score.fixedProgress += (result.unmatchableRecovered ? 1024u : 0u) +
            512u * Count(result.recoveredColors) + (result.recoveryHeartFours ? 512u : 0u);
        if (context.fixedBoard.mode == PHOrbFixedBoardMode::SixColorStall)
            score.fixedProgress = score.fixedProgress > 256u * result.resolvedFours ?
                score.fixedProgress - 256u * result.resolvedFours : 0;
    }
    result.goalsMet = result.matchedGoals == context.goals.count && result.fixedBoardSatisfied &&
        result.firstWaveCombos >= context.goals.minimumFirstWaveCombos;
    if (context.activity.firstWaveOnly) {
        result.activityValue = result.firstWaveCombos * context.activity.comboWeight;
        unsigned links = 0;
        uint64_t attack = 0;
        for (unsigned c = 0; c < 6; ++c) {
            attack += uint64_t(attackContribution[c]) * context.activity.attackWeights[c] *
                (100u + unsigned(context.activity.attackRowPercent[c]) * result.rowGroups[c]);
            if (context.activity.colors & (1u << c)) {
                result.activityValue += result.rowGroups[c] * context.activity.rowWeight;
                links += result.linkGroups[c];
            }
        }
        if (context.activity.linkRewardLimit) links = std::min(links,unsigned(context.activity.linkRewardLimit));
        result.activityValue += links * context.activity.linkWeight;
        // Opt-in profile assumptions, not an effective native awakening/ATK
        // model. Member-wide link activation applies once to both attributes.
        const unsigned combos = result.firstWaveCombos + (links ? context.activity.attackLinkComboBonus : 0);
        attack = attack * (links ? context.activity.attackLinkMultiplier : 1u) * (3u + combos) / 400u;
        result.activityValue += int32_t(std::min(attack,uint64_t(INT32_MAX) - uint64_t(result.activityValue)));
        if (context.activity.preparation) {
            for (unsigned i = 0; i < size; ++i) if (cells[i] < 6 && context.activity.conversion[cells[i]] < 6)
                ++result.retainedAfterConversion[context.activity.conversion[cells[i]]];
            bool link = false;
            result.activityValue = 0;
            for (unsigned c = 0; c < 6; ++c) {
                if (context.activity.colors & (1u << c))
                    link |= result.retainedAfterConversion[c] >= context.activity.linkLength;
                result.activityValue += result.retainedAfterConversion[c] * context.activity.attackWeights[c];
            }
            result.preparationReady = resolvedCombos == 1 && result.firstWaveCombos == 1 && result.erased == 3 &&
                link && context.activity.primaryColor < 6 &&
                result.retainedAfterConversion[context.activity.primaryColor] >= context.activity.primaryMinimum;
            result.goalsMet &= result.preparationReady;
        }
    }
    result.hazardsSafe = ReleaseHazardsSafe(result, context.allowPoisonWithHeartFour);
    return score;
}

// All comparisons describe the same release under a different spinner phase.
// A forbidden attack colour can occur in any phase; a credited shape or heal
// must be available in every phase. Route timing is applied after aggregation.
void MergePhaseEvaluation(PHOrbEvaluation &a, const PHOrbEvaluation &b, const Context &context) {
    a.combos = std::min(a.combos, b.combos); a.erased = std::min(a.erased, b.erased);
    a.firstWaveCombos = std::min(a.firstWaveCombos,b.firstWaveCombos);
    a.cascadeWaves = std::max(a.cascadeWaves,b.cascadeWaves);
    a.firstWaveColors &= b.firstWaveColors;
    a.resolvedAttackColors |= b.resolvedAttackColors;
    a.firstWaveFourColors &= b.firstWaveFourColors;
    a.attackFourColors &= b.attackFourColors;
    a.recoveredColors &= b.recoveredColors;
    a.recoveryHeartFours = std::min(a.recoveryHeartFours,b.recoveryHeartFours);
    a.unmatchableRecovered &= b.unmatchableRecovered;
    a.firstWaveFours = std::min(a.firstWaveFours,b.firstWaveFours);
    a.resolvedFours = std::max(a.resolvedFours,b.resolvedFours);
    a.fixedBoardSatisfied &= b.fixedBoardSatisfied;
    if (context.activity.firstWaveOnly) {
        a.activityValue = std::min(a.activityValue,b.activityValue);
        a.preparationReady &= b.preparationReady;
        for (unsigned c = 0; c < 6; ++c) {
            a.retainedAfterConversion[c] = std::min(a.retainedAfterConversion[c],b.retainedAfterConversion[c]);
        }
    }
    for (unsigned c=0;c<6;++c) {
        a.rowGroups[c]=std::min(a.rowGroups[c],b.rowGroups[c]);
        a.squareGroups[c]=std::min(a.squareGroups[c],b.squareGroups[c]);
        a.linkGroups[c]=std::min(a.linkGroups[c],b.linkGroups[c]);
        a.largestGroups[c]=std::min(a.largestGroups[c],b.largestGroups[c]);
    }
    a.poisonErased = std::max(a.poisonErased, b.poisonErased);
    a.mortalPoisonErased = std::max(a.mortalPoisonErased, b.mortalPoisonErased);
    a.remainingHazards = std::max(a.remainingHazards,b.remainingHazards);
    a.unmatchedBombs = std::max(a.unmatchedBombs, b.unmatchedBombs);
    a.heartFours = std::min(a.heartFours, b.heartFours);
    a.heartMatches = std::min(a.heartMatches, b.heartMatches);
    a.firstWaveHeartOrbs=std::min(a.firstWaveHeartOrbs,b.firstWaveHeartOrbs);
    a.heartRecoveryUnits=std::min(a.heartRecoveryUnits,b.heartRecoveryUnits);
    a.healingEstimate=std::min(a.healingEstimate,b.healingEstimate);
    a.healingProgress=std::min(a.healingProgress,b.healingProgress);
    a.attackShapeValue=std::min(a.attackShapeValue,b.attackShapeValue);
    a.attackBaseline=std::min(a.attackBaseline,b.attackBaseline);
    a.attackUntimedBaseline=std::min(a.attackUntimedBaseline,b.attackUntimedBaseline);
    a.masterAttackBaseline=std::min(a.masterAttackBaseline,b.masterAttackBaseline);
    a.masterColors=std::min(a.masterColors,b.masterColors);
    a.matchedGoals = 0;
    for (unsigned g = 0; g < context.goals.count; ++g) {
        a.goalHits[g] = std::min(a.goalHits[g],b.goalHits[g]);
        a.cascadeGoalHits[g] = std::min(a.cascadeGoalHits[g],b.cascadeGoalHits[g]);
        a.matchedGoals += a.goalHits[g] >= context.goals.items[g].count;
    }
    a.goalsMet = a.matchedGoals == context.goals.count && a.fixedBoardSatisfied &&
        a.firstWaveCombos >= context.goals.minimumFirstWaveCombos &&
        (!context.activity.preparation || a.preparationReady);
    a.hazardsSafe = ReleaseHazardsSafe(a,context.allowPoisonWithHeartFour);
}

Score Evaluate(Cells cells, const Context &context) {
    if (context.variants == 1) return EvaluateStatic(cells, context);
    Score worst;
    // The native spinner updater advances every settled, unlocked spinner by
    // one color on the same countdown. Routes never disturb these cells, except
    // a fishing route's only spinner, whose phases still cover its whole table.
    // Preserve their relative phases, including multiple/custom-color cells.
    for (unsigned phase = 0; phase < context.variants; ++phase) {
        for (unsigned i = 0; i < context.width * context.height; ++i)
            if (context.dynamicSpinners & (Bits(1) << i)) cells[i] = context.spinnerStates[phase][i];
        Score variant = EvaluateStatic(cells, context);
        if (!phase) { worst = variant; continue; }
        MergePhaseEvaluation(worst.result,variant.result,context);
        worst.fixedProgress = std::min(worst.fixedProgress,variant.fixedProgress);
        for (unsigned g = 0; g < context.goals.count; ++g) {
            if (variant.goalProgress[g] < worst.goalProgress[g]) {
                worst.goalProgress[g] = variant.goalProgress[g]; worst.layouts[g] = variant.layouts[g];
            }
        }
        worst.jointPenalty = std::max(worst.jointPenalty, variant.jointPenalty);
        worst.dropProgress += variant.dropProgress;
        worst.potential = std::min(worst.potential, variant.potential);
        worst.matchedColors &= variant.matchedColors;
        if (context.comboDiversity) {
            // Take the minimum of each phase's complete estimate. Inventory
            // from one phase cannot supplement matches from another phase.
            worst.comboCapacity = std::min(worst.comboCapacity,variant.comboCapacity);
            worst.settledCluster = std::min(worst.settledCluster,variant.settledCluster);
        }
        if (context.cursorGuidance && context.shapeGoals) {
            // Retain only work with the same holes and common donors.
            if (worst.repair.holes != variant.repair.holes) worst.repair = {};
            worst.repair.donors &= variant.repair.donors;
        }
    }
    // Partial phase coverage is a search hint. Only the intersection above
    // can give a required colour full credit.
    if (context.dropColor < PHOrbBasicTypes) worst.dropProgress /= context.variants;
    if (context.spinnerLineRepair) {
        std::array<Bits, PHOrbTypes> fixed{};
        for (Bits rest = context.boardMask & ~context.dynamicSpinners; rest; rest &= rest - 1) {
            const unsigned cell = unsigned(__builtin_ctzll(rest));
            fixed[cells[cell]] |= Bits(1) << cell;
        }
        std::array<ShapeHints, PHOrbMaxGoals> hints{};
        for (unsigned g = 0; g < context.goals.count; ++g) {
            if (!ShapeGoal(context.goals.items[g].kind)) continue;
            const unsigned hits = worst.result.goalHits[g];
            // Each clause requests one line. A phase-dependent solution is
            // still a hit even if no fixed template can explain all phases.
            hints[g] = FindShapeHints(fixed,0,hits,g,context);
            if (hints[g].count) worst.layouts[g] = hints[g].items[0].tag;
            if (!hits) worst.goalProgress[g] = ShapeNear(hints[g],1);
        }
        if (context.shapeGoals > 1) JointGuidance(worst,hints,context);
        if (context.cursorGuidance) worst.repair = ShapeRepair(worst,context,fixed,{});
    }
    FinishProgress(worst, context);
    if (context.colorGuidance) {
        std::array<Bits, PHOrbTypes> colors{};
        for (unsigned i = 0; i < context.width * context.height; ++i) colors[cells[i]] |= Bits(1) << i;
        // goalHits remain per-goal minima: a subset may be satisfied in all
        // phases by different colours. The intersection only guides unmet
        // clauses, never adds mandatory colours or changes release results.
        ColorGuidance(worst,colors,context);
    }
    return worst;
}

// Final-route cleanup only: an identical color layout is not enough. Equal
// synthetic token permutations and drag endpoints prove the removed walk
// leaves every orb in place, including its enhancement and native identity.
// Never remove a fishing wait/entry, touch effect, thorn contact or activity
// gesture. Those can depend on history even when their final colors match.
bool SameCycleEvaluation(const PHOrbEvaluation &a, const PHOrbEvaluation &b) {
    const auto same = [](const auto &left, const auto &right) {
        return std::equal(std::begin(left), std::end(left), std::begin(right));
    };
    return a.combos == b.combos && a.erased == b.erased && same(a.goalHits,b.goalHits) &&
        a.matchedGoals == b.matchedGoals && a.firstWaveCombos == b.firstWaveCombos &&
        a.firstWaveColors == b.firstWaveColors && a.resolvedAttackColors == b.resolvedAttackColors && a.firstWaveFours == b.firstWaveFours &&
        a.firstWaveFourColors == b.firstWaveFourColors && a.attackFourColors == b.attackFourColors &&
        a.resolvedFours == b.resolvedFours && a.fixedBoardSatisfied == b.fixedBoardSatisfied &&
        a.recoveredColors == b.recoveredColors && a.recoveryHeartFours == b.recoveryHeartFours &&
        a.unmatchableRecovered == b.unmatchableRecovered &&
        same(a.rowGroups,b.rowGroups) && same(a.squareGroups,b.squareGroups) && same(a.linkGroups,b.linkGroups) && same(a.largestGroups,b.largestGroups) &&
        a.activityValue == b.activityValue && same(a.retainedAfterConversion,b.retainedAfterConversion) &&
        a.preparationReady == b.preparationReady && a.poisonErased == b.poisonErased && a.remainingHazards == b.remainingHazards &&
        a.unmatchedBombs == b.unmatchedBombs && a.heartFours == b.heartFours && a.heartMatches == b.heartMatches &&
        a.firstWaveHeartOrbs==b.firstWaveHeartOrbs && a.heartRecoveryUnits==b.heartRecoveryUnits &&
        a.goalsMet == b.goalsMet && a.hazardsSafe == b.hazardsSafe && a.mortalPoisonErased == b.mortalPoisonErased &&
        a.healingEstimate == b.healingEstimate && a.healingProgress == b.healingProgress && a.healingTarget == b.healingTarget &&
        a.attackShapeValue==b.attackShapeValue && a.attackBaseline==b.attackBaseline && a.attackBaselineKnown==b.attackBaselineKnown &&
        a.attackUntimedBaseline==b.attackUntimedBaseline && a.masterAttackBaseline==b.masterAttackBaseline &&
        a.masterAwakenings==b.masterAwakenings && a.masterColors==b.masterColors &&
        a.minimalRoute==b.minimalRoute && a.attackPreference==b.attackPreference;
}

bool SimplifyIdentityCycles(const PHOrbBoard &board, const PHOrbSolveOptions &options, const Context &context,
    const std::atomic_bool &cancel, Clock::time_point deadline, Node &best) {
    const auto interrupted = [&]() { return cancel.load(std::memory_order_relaxed) || Clock::now() >= deadline; };
    const auto &activity = options.activity;
    if (best.length < 3 || best.length > PHOrbMaxSteps + 1 || best.fished || options.fishCell >= 0 ||
        activity.firstWaveOnly || activity.comboPriority || activity.colors || activity.linkLength != 12 ||
        activity.comboWeight || activity.rowWeight || activity.linkWeight || activity.stepCost || activity.linkRewardLimit ||
        activity.attackLinkMultiplier != 1 || activity.attackLinkComboBonus || activity.preparation ||
        activity.primaryColor || activity.primaryMinimum != 3 || best.thornContacts || best.thornDamage ||
        !best.score.result.goalsMet || !best.score.result.hazardsSafe || interrupted()) return false;
    for (unsigned color = 0; color < PHOrbBasicTypes; ++color)
        if (activity.attackWeights[color] || activity.attackRowPercent[color] || activity.conversion[color] != color) return false;
    const unsigned size = unsigned(board.width) * board.height;
    // Keep this first implementation to basic-color boards with no effects.
    // Untouched basic spinners remain valid in every phase of their table.
    if (!size || size > PHOrbMaxCells || (board.spinnerColors & ~63u)) return false;
    for (unsigned i = 0; i < size; ++i)
        if (board.types[i] >= PHOrbBasicTypes || board.flags[i] || board.blindTurns[i] || board.thornDamage[i]) return false;

    PHOrbRoute original{}; original.count = best.length; original.diagonal = options.diagonal;
    std::copy(best.path.begin(), best.path.begin() + best.length, original.cells);
    PHOrbBoard before{};
    if (!PHOrbReplay(&board,&original,original.count - 1,&before) || interrupted()) return false;

    PHOrbRoute shortened = original; shortened.count = 1;
    std::array<Cells,PHOrbMaxSteps + 1> states{};
    for (unsigned i = 0; i < size; ++i) states[0][i] = uint8_t(i);
    for (unsigned step = 1; step < original.count; ++step) {
        if (interrupted()) return false;
        const unsigned last = shortened.count - 1, next = original.cells[step];
        Cells state = states[last];
        std::swap(state[shortened.cells[last]],state[next]);
        unsigned repeated = shortened.count;
        for (unsigned previous = 0; previous < shortened.count; ++previous)
            if (shortened.cells[previous] == next && states[previous] == state) { repeated = previous; break; }
        if (repeated < shortened.count) shortened.count = uint8_t(repeated + 1);
        else {
            shortened.cells[shortened.count] = uint8_t(next);
            states[shortened.count] = state; ++shortened.count;
        }
    }
    // Do not turn a move request into an empty gesture. Exact endpoint and
    // permutation checks also protect repeated same-color cells and loops
    // which return to their start but still rotate the other tokens.
    if (shortened.count < 2 || shortened.count >= original.count ||
        shortened.cells[0] != original.cells[0] ||
        shortened.cells[shortened.count - 1] != original.cells[original.count - 1] || interrupted()) return false;
    PHOrbBoard after{};
    if (!PHOrbReplay(&board,&shortened,shortened.count - 1,&after) ||
        !PHOrbSameBoard(&before,&after) || std::memcmp(after.types,best.cells.data(),size) || interrupted()) return false;
    Cells cells{}; std::copy(after.types,after.types + size,cells.begin());
    const auto checked = Evaluate(cells,context);
    if (!SameCycleEvaluation(checked.result,best.score.result) || interrupted()) return false;
    best.length = shortened.count;
    std::copy(shortened.cells,shortened.cells + shortened.count,best.path.begin());
    return true;
}

// A score depends on the color layout and this pass's immutable context, not
// the drag endpoint or path. Reuse it across those candidates, but compare
// every cell so a hash collision can only cost a cache miss. Thorn damage and
// contact-dependent heart requirements are applied to a copy by the caller.
bool UseEvaluationCache(const Context &context) {
    if (context.variants <= 1) return false;
    if (context.shapeGoals || context.colorRecovery) return true;
    // Single-take colour searches use the same phase evaluator even though
    // their movement rules exclude ordinary colour-recovery guidance. Cache
    // only the context's colour-layout score; fished/held/path state remains
    // in the search node and its visited key. Capacity and deadlines do not grow.
    if (context.fishColor >= 0) for (unsigned g = 0; g < context.goals.count; ++g)
        if (context.goals.items[g].kind == PHOrbGoalColors && context.goals.items[g].count > 1) return true;
    return false;
}

class EvaluationCache {
    struct Entry { Cells cells{}; Score score{}; uint32_t pass = 0; };
    std::vector<Entry> _entries;
    std::vector<Entry> _canonical;
    uint32_t _pass = 0;
    template <typename Evaluator> Score lookup(std::vector<Entry> &entries, uint32_t scope,
            const Cells &cells, unsigned size, Evaluator &&evaluate, bool *wasHit) {
        if (entries.empty()) { if (wasHit) *wasHit = false; ++calls; return evaluate(); }
        uint64_t hash = 14695981039346656037ULL;
        for (unsigned i = 0; i < size; ++i) { hash ^= cells[i]; hash *= 1099511628211ULL; }
        Entry &entry = entries[(hash + scope) & (entries.size() - 1)];
        if (entry.pass == scope && entry.cells == cells) { if (wasHit) *wasHit = true; ++hits; return entry.score; }
        if (wasHit) *wasHit = false;
        ++calls;
        entry.cells = cells; entry.score = evaluate(); entry.pass = scope;
        return entry.score;
    }
public:
    unsigned calls = 0, hits = 0;
    explicit EvaluationCache(bool enabled, size_t capacity = 4096) : _entries(enabled ? capacity : 0) {}
    void nextPass() { ++_pass; }
    // The original solve context is immutable across all optional directions.
    // Keep its unmodified layout scores separate from per-pass guidance.
    void enableCanonical(size_t capacity) { _canonical.resize(capacity); }
    Score canonicalScore(const Cells &cells, const Context &original, bool *wasHit = nullptr) {
        return lookup(_canonical, 1, cells, original.width * original.height,
            [&]() { return Evaluate(cells, original); }, wasHit);
    }
    // evaluate() must depend only on the color layout for the current pass.
    // Call nextPass() before the first lookup and whenever that changes.
    template <typename Evaluator> Score scoreFor(uint32_t scope, const Cells &cells, unsigned size,
                                                 Evaluator &&evaluate, bool *wasHit = nullptr) {
        return lookup(_entries, scope, cells, size, std::forward<Evaluator>(evaluate), wasHit);
    }
    template <typename Evaluator> Score score(const Cells &cells, unsigned size, Evaluator &&evaluate,
                                              bool *wasHit = nullptr) {
        return scoreFor(_pass, cells, size, std::forward<Evaluator>(evaluate), wasHit);
    }
    Score score(const Cells &cells, const Context &context, bool *wasHit = nullptr) {
        return score(cells, context.width * context.height, [&]() { return Evaluate(cells, context); }, wasHit);
    }
};

// routeOrder selects the route to return; the default orders beam candidates.
// The two differ only after Combo ties: a returned ordinary route prefers the
// shorter gesture, while the beam keeps exploring layouts that clear more.
// Keep this policy explicit even though candidates in a beam layer normally
// have equal lengths. Recovery may also retain candidates from earlier layers.
bool Better(const Node &a, const Node &b, bool thornComboPriority, bool allowPoisonWithHeartFour,
            const PHOrbActivityObjective &activity, bool routeOrder = false, PHOrbFixedBoardPolicy fixedBoard = {},
            const PHOrbMasterTiming &masterTiming = {}) {
    const auto &ar = a.score.result, &br = b.score.result;
    if (ar.hazardsSafe != br.hazardsSafe) return ar.hazardsSafe;
    if (ar.unmatchedBombs != br.unmatchedBombs) return ar.unmatchedBombs < br.unmatchedBombs;
    if (!allowPoisonWithHeartFour && ar.poisonErased != br.poisonErased) return ar.poisonErased < br.poisonErased;
    if (ar.goalsMet != br.goalsMet) return ar.goalsMet;
    if (!ar.goalsMet && (fixedBoard.mode != PHOrbFixedBoardMode::Normal || fixedBoard.unmatchableRecoveryColors) &&
        a.score.fixedProgress != b.score.fixedProgress) return a.score.fixedProgress > b.score.fixedProgress;
    if (!ar.goalsMet && a.score.progress != b.score.progress) return a.score.progress > b.score.progress;
    if (fixedBoard.forbiddenMatchColors && ar.fixedBoardSatisfied != br.fixedBoardSatisfied) return ar.fixedBoardSatisfied;
    if (!thornComboPriority && a.thornDamage != b.thornDamage) return a.thornDamage < b.thornDamage;
    if (activity.preferHeartFour && ar.goalsMet && br.goalsMet &&
        bool(ar.firstWaveFourColors&32)!=bool(br.firstWaveFourColors&32))
        return (ar.firstWaveFourColors&32)!=0; // Any exact four-heart group, including a bent group.
    if (activity.preferHeartThree && ar.goalsMet && br.goalsMet && bool(ar.heartMatches)!=bool(br.heartMatches))
        return ar.heartMatches!=0;
    if (activity.preferHeartRecovery && ar.goalsMet && br.goalsMet && ar.heartRecoveryUnits!=br.heartRecoveryUnits)
        return ar.heartRecoveryUnits>br.heartRecoveryUnits;
    const bool longMatchAttack=activity.preferLongMatchAttack && ar.goalsMet && br.goalsMet &&
        ar.attackBaselineKnown && br.attackBaselineKnown;
    if (!longMatchAttack && (activity.comboBeforeAttack || activity.preferFirstWaveCombos) && ar.firstWaveCombos!=br.firstWaveCombos)
        return ar.firstWaveCombos>br.firstWaveCombos;
    // Healing is a capped preference between complete legal candidates.
    // It cannot compensate for a missing mechanic/leader/user clause, nor
    // authorize more poison or thorn damage under Combo-priority policies.
    if (ar.goalsMet && br.goalsMet && ((ar.healingTarget && ar.healingTarget == br.healingTarget) ||
        ar.minimalRoute || br.minimalRoute || ar.attackPreference || br.attackPreference)) {
        const auto quality=[&](const Node &node) {
            const auto &value=node.score.result;
            if (!value.masterAwakenings) return PHOrbTeamTurnQuality(value,node.thornDamage);
            const auto output=PHOrbMasterOutputForRoute(value,masterTiming,node.length-1,
                node.masterMulti ? node.masterTakes : unsigned(node.fished),node.masterMulti);
            return PHOrbTeamTurnQuality(value,node.thornDamage,output.baseline,output.followUpBasisPoints);
        };
        const auto left = quality(a);
        const auto right = quality(b);
        if (left != right) return left > right;
    }
    if (longMatchAttack && ar.firstWaveCombos!=br.firstWaveCombos)
        return ar.firstWaveCombos>br.firstWaveCombos;
    if (ar.goalsMet && br.goalsMet && ar.minimalRoute && br.minimalRoute && a.length != b.length)
        return a.length < b.length;
    if (fixedBoard.mode == PHOrbFixedBoardMode::FourAttack && ar.firstWaveFours != br.firstWaveFours)
        return ar.firstWaveFours > br.firstWaveFours;
    if (fixedBoard.mode == PHOrbFixedBoardMode::SixColorStall && ar.resolvedFours != br.resolvedFours)
        return ar.resolvedFours < br.resolvedFours;
    if (activity.firstWaveOnly) {
        if (activity.comboPriority) {
            if (ar.firstWaveCombos != br.firstWaveCombos) return ar.firstWaveCombos > br.firstWaveCombos;
            if (ar.erased != br.erased) return ar.erased > br.erased;
        }
        const int av = ar.activityValue - int(a.length - 1) * activity.stepCost;
        const int bv = br.activityValue - int(b.length - 1) * activity.stepCost;
        if (av != bv) return av > bv;
    }
    if (ar.combos != br.combos) return ar.combos > br.combos;
    if (thornComboPriority && a.thornDamage != b.thornDamage) return a.thornDamage < b.thornDamage;
    if (allowPoisonWithHeartFour && ar.poisonErased != br.poisonErased) return ar.poisonErased < br.poisonErased;
    // Erased orbs then only break ties between equal lengths. Activity
    // profiles price steps with their own stepCost and keep erased first.
    if (routeOrder && !activity.firstWaveOnly && a.length != b.length) return a.length < b.length;
    if (ar.erased != br.erased) return ar.erased > br.erased;
    if (a.length != b.length) return a.length < b.length;
    if (a.score.potential != b.score.potential) return a.score.potential > b.score.potential;
    return std::lexicographical_compare(a.path.begin(), a.path.begin() + a.length, b.path.begin(), b.path.begin() + b.length);
}

bool InferiorHeartRecoveryCandidate(const Node &candidate, const Node &retained,
                                   const PHOrbActivityObjective &activity) {
    const auto &best=retained.score.result;
    // Optional goals do not change the removed groups or ordinary heart
    // factor. With a complete, hazard-free and zero-damage route retained,
    // a smaller factor cannot win even if every original goal were met.
    // Keep the node in the guided beam; skip only redundant release scoring.
    return activity.preferHeartRecovery && best.goalsMet && best.hazardsSafe &&
        !best.unmatchedBombs && !best.poisonErased && !retained.thornDamage &&
        candidate.score.result.heartRecoveryUnits<best.heartRecoveryUnits;
}

constexpr unsigned kMaxSolverWorkers = 8;

unsigned AutomaticWorkerLimit(unsigned available, const char *machine) {
    unsigned limit = 4;
    if (machine && std::strcmp(machine, "iPhone18,1") == 0) limit = 6;
    else if (machine && std::strcmp(machine, "iPhone11,2") == 0) limit = 2;
    return std::clamp(available, 1u, limit);
}

unsigned SolverWorkerLimit(unsigned requested) {
    if (requested) return requested;
    return AutomaticWorkerLimit(std::thread::hardware_concurrency(), PHOrbSolverMachine());
}

// Reusable worker pool for parallel beam expansion. Helper threads start lazily
// on the first multi-worker call, and an atomic lease ensures concurrent
// PHOrbSolve() calls never race on shared pool state (a second concurrent solve
// falls back cleanly to single-threaded execution on its caller thread).
class SolverThreadPool {
    std::vector<std::thread> _threads;
    std::mutex _mtx;
    std::condition_variable _cvStart;
    std::condition_variable _cvDone;
    std::function<void(unsigned)> _task;
    std::exception_ptr _error;
    unsigned _activeWorkers = 0;
    unsigned _remaining = 0;
    uint64_t _generation = 0;
    bool _stop = false;
    std::atomic_bool _inUse{false};

    void ensureStarted(unsigned workers) {
        const unsigned needed = workers > 1 ? std::min(workers, kMaxSolverWorkers) - 1u : 0u;
        while (_threads.size() < needed) {
            const unsigned tid = unsigned(_threads.size()) + 1u;
            _threads.emplace_back([this, tid]() {
                uint64_t seenGen = 0;
                for (;;) {
                    std::function<void(unsigned)> fn;
                    {
                        std::unique_lock<std::mutex> lock(_mtx);
                        _cvStart.wait(lock, [&]() { return _stop || _generation != seenGen; });
                        if (_stop) return;
                        seenGen = _generation;
                        if (tid >= _activeWorkers) continue;
                        fn = _task;
                    }
                    std::exception_ptr caught;
                    try { fn(tid); } catch (...) { caught = std::current_exception(); }
                    {
                        std::lock_guard<std::mutex> lock(_mtx);
                        if (caught && !_error) _error = caught;
                        if (--_remaining == 0) _cvDone.notify_one();
                    }
                }
            });
        }
    }
public:
    struct Lease {
        SolverThreadPool *pool = nullptr;
        Lease() = default;
        explicit Lease(SolverThreadPool *p) : pool(p) {}
        Lease(const Lease &) = delete;
        Lease &operator=(const Lease &) = delete;
        Lease(Lease &&o) noexcept : pool(o.pool) { o.pool = nullptr; }
        Lease &operator=(Lease &&o) noexcept {
            if (this != &o) { if (pool) pool->release(); pool = o.pool; o.pool = nullptr; }
            return *this;
        }
        ~Lease() { if (pool) pool->release(); }
        explicit operator bool() const noexcept { return pool != nullptr; }
        SolverThreadPool *operator->() const noexcept { return pool; }
    };

    Lease tryAcquire() noexcept {
        return !_inUse.exchange(true, std::memory_order_acquire) ? Lease(this) : Lease{};
    }
    void release() noexcept { _inUse.store(false, std::memory_order_release); }

    ~SolverThreadPool() {
        if (_threads.empty()) return;
        {
            std::lock_guard<std::mutex> lock(_mtx);
            _stop = true;
            ++_generation;
        }
        _cvStart.notify_all();
        for (auto &th : _threads) if (th.joinable()) th.join();
    }

    template <typename Fn>
    void run(unsigned workers, Fn &&fn) {
        const unsigned clamped = std::min(workers, kMaxSolverWorkers);
        if (clamped <= 1) { fn(0); return; }
        ensureStarted(clamped);
        {
            std::lock_guard<std::mutex> lock(_mtx);
            _task = std::ref(fn);
            _error = nullptr;
            _activeWorkers = clamped;
            _remaining = clamped - 1u;
            ++_generation;
        }
        _cvStart.notify_all();
        std::exception_ptr callerError;
        try { fn(0); } catch (...) { callerError = std::current_exception(); }
        std::exception_ptr workerError;
        {
            std::unique_lock<std::mutex> lock(_mtx);
            _cvDone.wait(lock, [&]() { return _remaining == 0; });
            _task = nullptr;
            workerError = _error;
            _error = nullptr;
        }
        if (callerError) std::rethrow_exception(callerError);
        if (workerError) std::rethrow_exception(workerError);
    }
};

SolverThreadPool &SharedSolverPool() {
    static SolverThreadPool pool;
    return pool;
}

// Exact membership of 64-bit candidate keys within one depth. Unlike
// std::unordered_set it does not allocate per insert, and clear() is O(1).
class VisitedSet {
    std::vector<uint64_t> _keys;
    std::vector<uint32_t> _stamps;
    uint32_t _generation = 1;
    size_t _count = 0;
    static size_t Slot(uint64_t key, size_t mask) { return size_t(key ^ (key >> 31)) & mask; }
    void grow() {
        std::vector<uint64_t> keys(_keys.size() * 2);
        std::vector<uint32_t> stamps(_keys.size() * 2, 0);
        const size_t mask = keys.size() - 1;
        for (size_t i = 0; i < _keys.size(); ++i) if (_stamps[i] == _generation) {
            size_t j = Slot(_keys[i], mask);
            while (stamps[j]) j = (j + 1) & mask;
            stamps[j] = 1; keys[j] = _keys[i];
        }
        _keys.swap(keys); _stamps.swap(stamps); _generation = 1;
    }
public:
    explicit VisitedSet(size_t expected) {
        size_t capacity = 64;
        while (capacity < expected * 2) capacity <<= 1;
        _keys.resize(capacity); _stamps.assign(capacity, 0);
    }
    void clear() {
        _count = 0;
        if (++_generation == 0) { std::fill(_stamps.begin(), _stamps.end(), 0); _generation = 1; }
    }
    // Returns false when the key was already present in this generation.
    bool insert(uint64_t key) {
        if ((_count + 1) * 2 > _keys.size()) grow();
        const size_t mask = _keys.size() - 1;
        for (size_t i = Slot(key, mask);; i = (i + 1) & mask) {
            if (_stamps[i] != _generation) { _stamps[i] = _generation; _keys[i] = key; ++_count; return true; }
            if (_keys[i] == key) return false;
        }
    }
    bool contains(uint64_t key) const {
        const size_t mask = _keys.size() - 1;
        for (size_t i = Slot(key, mask);; i = (i + 1) & mask) {
            if (_stamps[i] != _generation) return false;
            if (_keys[i] == key) return true;
        }
    }
};

uint64_t Hash(const Node &node, unsigned size) {
    uint64_t hash = 14695981039346656037ULL;
    for (unsigned i = 0; i < size; ++i) {
        hash ^= node.cells[i] | (unsigned(node.thorns[i]) << 8); hash *= 1099511628211ULL;
    }
    hash ^= node.thornDamage; hash *= 1099511628211ULL;
    hash ^= node.path[node.length - 1]; hash *= 1099511628211ULL;
    // The forbidden immediate reverse depends on the preceding position.
    // An otherwise identical layout has different successors after the one
    // allowed spinner entry. Preserve ordinary keys when fished is false.
    hash ^= (node.length > 1 ? node.path[node.length - 2] : 255) | (unsigned(node.fished) << 8);
    if (node.locked) { hash *= 1099511628211ULL; hash ^= node.locked; }
    return hash * 1099511628211ULL;
}

uint64_t LayoutKey(const Node &node, const Context &context) {
    if (context.comboDiversity) {
        uint64_t key = Hash(node,context.width * context.height);
        key ^= uint64_t(node.path[0]) << 48;
        key ^= uint64_t(node.score.result.combos) << 40;
        key ^= uint64_t(node.score.result.firstWaveCombos) << 32;
        return key;
    }
    uint64_t key = 14695981039346656037ULL;
    for (unsigned g = 0; g < context.goals.count; ++g) { key ^= node.score.layouts[g]; key *= 1099511628211ULL; }
    key ^= node.path[0]; key *= 1099511628211ULL;
    // Distinct current regions can approach the same target from different
    // sides without reserving every near-identical endpoint as its own lane.
    const unsigned current = node.path[node.length - 1];
    key ^= (current % context.width) * 2 / context.width + 2 * ((current / context.width) * 2 / context.height);
    key *= 1099511628211ULL;
    if (context.colorRecovery) {
        key ^= node.score.matchedColors & context.wantedColors; key *= 1099511628211ULL;
        if (context.colorGuidance) { key ^= node.score.weakestColor; key *= 1099511628211ULL; }
    }
    return key ^ node.score.missing ^ (unsigned(node.score.focus) << PHOrbMaxGoals) ^
        (uint64_t(node.fished) << (2 * PHOrbMaxGoals));
}

bool BetterForSearch(const Node &a, const Node &b, unsigned focus, bool thornComboPriority, bool allowPoisonWithHeartFour,
                     const Context &context) {
    if (context.guideHeartMatch && a.score.result.hazardsSafe==b.score.result.hazardsSafe) {
        // The legal release is already retained. Allow the beam to trade a
        // temporary Combo for moving a heart closer, and keep aligned pairs
        // that can rebuild the link or form another Combo on the next swap.
        const auto merit=[&](const Score &s) {
            return int(s.progress) + 512 * (int(s.result.firstWaveCombos) - 3 * int(s.heartDistance)) +
                16 * int(s.potential) + (context.activity.preferHeartRecovery ? 128 * int(s.result.heartRecoveryUnits) : 0);
        };
        const int left=merit(a.score), right=merit(b.score);
        if (left!=right) return left>right;
    }
    const auto &ar = a.score.result, &br = b.score.result;
    if ((context.colorGuidance || focus < PHOrbMaxGoals || context.comboDiversity || context.cursorGuidance) &&
        ar.hazardsSafe == br.hazardsSafe && !ar.goalsMet && !br.goalsMet &&
        (allowPoisonWithHeartFour || ar.poisonErased == br.poisonErased) && ar.unmatchedBombs == br.unmatchedBombs) {
        if (context.comboDiversity && ar.hazardsSafe) {
            // A large merged group can spend the last triple needed for the
            // target. Preserve that capacity, then favour actual Combo first.
            const uint8_t required = context.goals.items[0].count;
            const auto left = std::min(required,a.score.comboCapacity);
            const auto right = std::min(required,b.score.comboCapacity);
            if (left != right) return left > right;
            if (ar.combos != br.combos) return ar.combos > br.combos;
            if (a.thornDamage == b.thornDamage && a.score.settledCluster != b.score.settledCluster)
                return a.score.settledCluster > b.score.settledCluster;
        }
        if (context.colorGuidance) {
            const unsigned color = context.colorFocus;
            const unsigned av = a.score.colorGuidedProgress + FirstWaveComboProgress(a.score,context) +
                (color < PHOrbBasicTypes ? 3 * a.score.colorProgress[color] : 0);
            const unsigned bv = b.score.colorGuidedProgress + FirstWaveComboProgress(b.score,context) +
                (color < PHOrbBasicTypes ? 3 * b.score.colorProgress[color] : 0);
            if (av != bv) return av > bv;
        }
        if (focus < PHOrbMaxGoals) {
            const unsigned av = a.score.progress + 3 * a.score.goalProgress[focus];
            const unsigned bv = b.score.progress + 3 * b.score.goalProgress[focus];
            if (av != bv) return av > bv;
        }
        // Keep the ordinary progress and damage order, including Combo
        // before damage for boards that explicitly request that priority.
        if (context.cursorGuidance && ar.hazardsSafe && a.score.progress == b.score.progress &&
            (!thornComboPriority || ar.combos == br.combos) && a.thornDamage == b.thornDamage &&
            a.repairDistance != b.repairDistance)
            return a.repairDistance < b.repairDistance;
    }
    return Better(a, b, thornComboPriority, allowPoisonWithHeartFour, context.activity, false, context.fixedBoard,context.attack.masterTiming);
}

#include "PHOrbBeamSelection.inc"
#include "PHOrbAttackAlternatives.inc"
#include "PHOrbSixFourRepair.inc"
#include "PHOrbSixFourGuide.inc"
#include "PHOrbFiveGroupGuide.inc"

bool CanSkipAttackDirections(const PHOrbSolveOptions &options, const Node &best,
                             const std::vector<AttackAlternative> &targets, unsigned next) {
    const auto &value = best.score.result;
    if (!options.stopStalledAttackAlternatives || next >= targets.size() || !value.goalsMet || !value.hazardsSafe ||
        value.unmatchedBombs || value.poisonErased || best.thornContacts || best.thornDamage ||
        value.healingProgress < options.healing.target || options.attack.minimal ||
        !ActivityObjectiveNeutral(options.activity)) return false;
    // A Combo awakening threshold is a priority even when it was generated
    // separately from the explicit first-wave Combo refinement.
    return std::none_of(targets.begin() + next, targets.end(), [](const AttackAlternative &target) {
        if (target.focus >= target.goals.count) return true;
        const auto &goal = target.goals.items[target.focus];
        return target.comboRefinement || target.masterRainbow || target.longMatchShape ||
            goal.kind == PHOrbGoalCombo || (goal.kind == PHOrbGoalMatch && goal.length >= 8);
    });
}
}

PHOrbSolveOptions PHOrbOptionsForQuality(PHOrbSearchQuality quality) noexcept {
    switch (quality) {
        case PHOrbSearchQuality::Fast: return {24, 128, 120, {}};
        case PHOrbSearchQuality::Thorough: return {48, 512, 800, {}, {}, 1, 2};
        case PHOrbSearchQuality::Balanced: return {};
    }
    return {};
}

const char *PHOrbColorRecoveryEligibilityReason(const PHOrbBoard &board, const PHOrbSolveOptions &options) noexcept {
    if (!PHOrbBoardValid(&board) || !PHOrbGoalsValid(&options.goals)) return "invalid-input";
    return ColorRecoveryReason(board,options.goals,options.activity,options.fishCell);
}

const char *PHOrbCascadeShapesEligibilityReason(const PHOrbBoard &board, const PHOrbSolveOptions &options) noexcept {
    if (!PHOrbBoardValid(&board) || !PHOrbGoalsValid(&options.goals)) return "invalid-input";
    return CascadeShapesReason(board,options);
}

PHOrbInventoryIssue PHOrbInspectInventory(const PHOrbBoard &board, const PHOrbGoalSet &goals) noexcept {
    PHOrbSolveOptions options; options.goals = goals;
    return PHOrbInspectInventory(board, options);
}

PHOrbInventoryIssue PHOrbInspectInventory(const PHOrbBoard &board, const PHOrbSolveOptions &options) noexcept {
    if (!PHOrbBoardValid(&board) || !PHOrbGoalsValid(&options.goals) ||
        !FixedBoardValid(board,options.fixedBoard) || (options.fixedBoard.unmatchableRecoveryColors && options.fishCell>=0) ||
        !FishingOptionsValid(board, options.fishCell, options.fishColor)) return {PHOrbInventoryKind::Invalid};
    try {
        Cells cells{};
        std::copy(board.types, board.types + board.width * board.height, cells.begin());
        return InspectInventory(cells,MakeContextFromOptions(board,options,false)).issue;
    } catch (...) { return {PHOrbInventoryKind::Invalid}; }
}

PHOrbFishingPlan PHOrbPlanFishing(const PHOrbBoard &board, const PHOrbSolveOptions &options) noexcept {
    if (!PHOrbBoardValid(&board) || !PHOrbGoalsValid(&options.goals) || options.fishCell < 0 ||
        !ActivityValid(board, options.activity) || !FixedBoardValid(board, options.fixedBoard) ||
        options.fixedBoard.unmatchableRecoveryColors) return {};
    const unsigned table = board.spinnerColors & 63u;
    if (!table || !FishingOptionsValid(board, options.fishCell, unsigned(__builtin_ctz(table)))) return {};
    try {
        PHOrbFishingPlan plan; plan.valid = true;
        unsigned wanted = 0; bool comboGoal = options.goals.minimumFirstWaveCombos != 0;
        for (unsigned g = 0; g < options.goals.count; ++g) {
            wanted |= options.goals.items[g].colors;
            comboGoal |= options.goals.items[g].kind == PHOrbGoalCombo;
        }
        if (comboGoal) wanted |= table;
        Cells cells{}; Inventory fixed{};
        std::copy(board.types, board.types + board.width * board.height, cells.begin());
        for (unsigned i = 0; i < board.width * board.height; ++i)
            if (i != unsigned(options.fishCell)) ++fixed[cells[i]];
        auto context = MakeContextFromOptions(board, options, false);
        for (unsigned color = 0; color < PHOrbBasicTypes; ++color) if ((wanted & table) & (1u << color)) {
            context.fishColor = int(color);
            const auto analysis = InspectInventory(cells, context);
            plan.candidates[plan.count++] = {color,analysis.comboUpper,analysis.firstWaveComboUpper,analysis.issue};
        }
        const auto gap = [&](unsigned color) {
            return int(context.fixedDemand[color].shapeOrbs) - int(fixed[color]);
        };
        std::stable_sort(plan.candidates, plan.candidates + plan.count, [&](const auto &a, const auto &b) {
            const bool aPass = a.inventory.kind == PHOrbInventoryKind::None, bPass = b.inventory.kind == PHOrbInventoryKind::None;
            if (aPass != bPass) return aPass;
            const int aShortage = std::max(0, gap(a.color)), bShortage = std::max(0, gap(b.color));
            if (aShortage != bShortage) return aShortage > bShortage;
            if (comboGoal && a.comboUpper != b.comboUpper) return a.comboUpper > b.comboUpper;
            return gap(a.color) > gap(b.color);
        });
        while (plan.selectedCount < std::min(2u, plan.count) &&
            plan.candidates[plan.selectedCount].inventory.kind == PHOrbInventoryKind::None) ++plan.selectedCount;
        return plan;
    } catch (...) { return {}; }
}

bool PHOrbEvaluate(const PHOrbBoard &board, const PHOrbGoalSet &goals, PHOrbEvaluation &result,
                   bool allowPoisonWithHeartFour) noexcept {
    result = {};
    if (!PHOrbBoardValid(&board) || !PHOrbGoalsValid(&goals)) return false;
    try {
        Cells cells{};
        std::copy(board.types, board.types + board.width * board.height, cells.begin());
        result = Evaluate(cells, MakeContext(board, goals, false, allowPoisonWithHeartFour)).result;
        return true;
    } catch (...) { return false; }
}

bool PHOrbEvaluate(const PHOrbBoard &board, const PHOrbGoalSet &goals, PHOrbEvaluation &result) noexcept {
    return PHOrbEvaluate(board, goals, result, false);
}

bool PHOrbEvaluateFirstWaveShapes(const PHOrbBoard &board, uint8_t (&columns)[PHOrbBasicTypes],
                                 PHOrbPhaseShapes &shapes) noexcept {
    if (board.spinnerMask || !PHOrbBoardValid(&board)) return false;
    try {
        Cells layout{};
        std::copy_n(board.types, board.width * board.height, layout.begin());
        const auto context = MakeContext(board, PHOrbPureColumnGoals(), false);
        FirstWaveGroups groups{};
        const auto value = EvaluateStatic(layout, context, {&groups}).result;
        std::copy_n(value.goalHits, PHOrbBasicTypes, columns);
        shapes = FirstWaveShapes(value, layout, groups.data(), context);
        return true;
    } catch (...) { return false; }
}

bool PHOrbEvaluateWithOptions(const PHOrbBoard &board, const PHOrbSolveOptions &options, PHOrbEvaluation &result) noexcept {
    result = {};
    if (!PHOrbBoardValid(&board) || !PHOrbGoalsValid(&options.goals) || !ActivityValid(board,options.activity) ||
        !FixedBoardOptionsValid(board, options)) return false;
    try {
        Cells cells{}; std::copy(board.types,board.types + board.width * board.height,cells.begin());
        result = Evaluate(cells,MakeContextFromOptions(board,options,false,false)).result;
        return true;
    } catch (...) { return false; }
}

namespace {
bool EvaluateHazardTakes(const PHOrbBoard &board, const PHOrbRoute &route,
    const PHOrbSolveOptions &options, PHOrbEvaluation &result) noexcept;
}

bool PHOrbEvaluateRoute(const PHOrbBoard &board, const PHOrbRoute &route, const PHOrbSolveOptions &options,
                        PHOrbEvaluation &result, uint32_t &thornDamage, uint8_t &thornContacts) noexcept {
    result = {}; thornDamage = 0; thornContacts = 0;
    if (options.fixedBoard.unmatchableRecoveryColors && (route.fishing || route.fishingExchangeCount)) return false;
    PHOrbBoard replay{};
    if (!route.count || route.diagonal != options.diagonal || !PHOrbReplay(&board, &route, route.count - 1, &replay)) return false;
    if (route.hazardTakeColors[0]) {
        if (!EvaluateHazardTakes(board,route,options,result)) return false;
    } else if (!(route.fishingExchangeCount ? PHOrbEvaluateMultiFishingBoard(replay,route.fishCell,options,result) :
        PHOrbEvaluateWithOptions(replay,options,result))) return false;
    if (route.allowThornFishing && !options.allowThornFishing) return false;
    result.hazardsSafe &= PHOrbRemainingThornBudget(&board,&route,0,&options.thorns,&thornDamage,&thornContacts);
    if (thornContacts) result.hazardsSafe &= PHOrbThornRecoverySatisfied(result,options);
    // The ordinary per-take bound omits the final native conversion. Only a
    // caller with the actual hazard reservation may credit a timed awakening.
    auto masterTiming = options.attack.masterTiming;
    if (route.hazardTakeColors[0]) masterTiming.known = false;
    PHOrbApplyMasterRoute(result,masterTiming,route.count-1,
        route.fishingExchangeCount ? route.fishingExchangeCount : unsigned(route.fishing),route.fishingExchangeCount!=0);
    return true;
}

static PHOrbSolveStatus Solve(const PHOrbBoard &board, PHOrbSolveOptions options,
    const std::atomic_bool &cancel, PHOrbRoute &route, const PHOrbRoute *attackPrefix) noexcept {
    route = {};
    if (!PHOrbBoardValid(&board) || !PHOrbGoalsValid(&options.goals) || !options.steps || options.steps > PHOrbMaxSteps ||
        !options.beam || options.beam > 512 || !options.milliseconds || options.milliseconds > PHOrbMaxSearchMilliseconds ||
        options.recoveryPasses > 1 || options.backtrackLimit > 2 || options.threads > kMaxSolverWorkers ||
        !ActivityValid(board,options.activity) || !FixedBoardOptionsValid(board, options)) return PHOrbSolveStatus::Invalid;
    if (!FishingOptionsValid(board, options.fishCell, options.fishColor)) return PHOrbSolveStatus::Invalid;
    if (attackPrefix && (options.fixedBoard.mode != PHOrbFixedBoardMode::FourAttack || options.fishCell >= 0 ||
        attackPrefix->fishing || attackPrefix->fishingExchangeCount || attackPrefix->diagonal != options.diagonal ||
        attackPrefix->count < 2 || attackPrefix->count > options.steps)) return PHOrbSolveStatus::Invalid;
    if (cancel.load(std::memory_order_relaxed)) return PHOrbSolveStatus::Cancelled;
    try {
        const auto start = Clock::now(), deadline = start + std::chrono::milliseconds(options.milliseconds);
        const auto comboReserve = std::chrono::milliseconds(options.milliseconds >= 20 ?
            std::max(1u,options.milliseconds / 20) : 0u);
        const unsigned size = board.width * board.height;
        Cells initial{};
        std::copy(board.types, board.types + size, initial.begin());
        const Bits fishBit = options.fishCell >= 0 ? Bits(1) << options.fishCell : 0;
        if (fishBit) initial[options.fishCell] = uint8_t(options.fishColor);
        Cells initialThorns{};
        Bits initialLocked = 0;
        for (unsigned i = 0; i < size; ++i) {
            initialThorns[i] = board.flags[i] & PHOrbFlagThorn ? board.thornDamage[i] : 0;
            if (fishBit && (board.flags[i] & PHOrbFlagLocked)) initialLocked |= Bits(1) << i;
        }
        const auto &t = options.thorns;
        const bool budgetKnown = t.known && t.hp > 0 && t.hp <= t.maximumHP && t.maximumHP <= INT32_MAX && t.pendingDamage < t.hp;
        const uint32_t thornBudget = budgetKnown ? t.hp - t.pendingDamage - 1 : 0;
        std::array<uint32_t, 128> damageTable{};
        for (unsigned p = 1; p < damageTable.size(); ++p) damageTable[p] = PHOrbThornDamage(p, t.maximumHP);
        const Context context = MakeContextFromOptions(board, options, true);
        const Bits blocked = PHOrbBlockedCells(&board);
        // Shape guidance and shared spinner phases cost more than combo-only
        // evaluation. Check the clock between each such candidate.
        const unsigned deadlineMask = context.variants > 1 || context.shapeGoals || context.colorRecovery ? 0u : options.goals.count ? 7u : 31u;
        const auto inventory = InspectInventory(initial,context);
        if (inventory.issue.kind == PHOrbInventoryKind::ShapeMatchRule) return PHOrbSolveStatus::IncompatibleGoals;
        if (inventory.issue.kind != PHOrbInventoryKind::None) return PHOrbSolveStatus::InsufficientOrbs;
        std::vector<Node> starts, beam, next;
        starts.reserve(size); beam.reserve(std::max(size, options.beam)); next.reserve(options.beam * (options.diagonal ? 8 : 4));
        const unsigned startDepth = attackPrefix ? unsigned(attackPrefix->count - 1) : 0;
        if (attackPrefix) {
            // The prefix is part of the same drag, including displaced thorns, spent HP and the previous cell.
            Node node; PHOrbBoard replay{};
            if (!PHOrbReplay(&board,attackPrefix,startDepth,&replay) || !PHOrbRemainingThornBudget(&board,attackPrefix,0,
                &options.thorns,&node.thornDamage,&node.thornContacts)) return PHOrbSolveStatus::Invalid;
            node.length = attackPrefix->count;
            std::copy_n(attackPrefix->cells,node.length,node.path.begin());
            std::copy_n(replay.types,size,node.cells.begin());
            for (unsigned i = 0; i < size; ++i) node.thorns[i] = replay.flags[i] & PHOrbFlagThorn ? replay.thornDamage[i] : 0;
            starts.push_back(node);
        } else for (unsigned i = 0; i < size; ++i) {
            if (!PHOrbCanStartAt(&board, i)) continue;
            Node node; node.cells = initial; node.thorns = initialThorns; node.locked = initialLocked; node.path[0] = uint8_t(i); starts.push_back(node);
        }
        std::vector<ColorMovement> colorMovements;
        std::array<unsigned,PHOrbMaxCells> colorMovementIndex{};
        Bits thornCells = 0;
        for (unsigned i = 0; i < size; ++i) if (initialThorns[i]) thornCells |= Bits(1) << i;
        const auto prepareThornMovements = [&]() {
            if (!thornCells || !colorMovements.empty()) return true;
            // At most one shared graph plus one per legal thorn start. These
            // bounded setup costs are charged to the original search deadline.
            colorMovements.reserve(1 + Count(thornCells));
            colorMovements.push_back(MakeColorMovement(context,thornCells));
            for (const auto &node : starts) {
                if (cancel.load(std::memory_order_relaxed)) return false;
                const unsigned cell = node.path[0];
                if (!(thornCells & (Bits(1) << cell))) continue;
                colorMovementIndex[cell] = unsigned(colorMovements.size());
                colorMovements.push_back(MakeColorMovement(context,thornCells & ~(Bits(1) << cell)));
            }
            return true;
        };
        const bool thornRecovery = context.colorRecovery && !budgetKnown && thornCells &&
            (options.recoveryPasses || options.backtrackLimit);
        if (thornRecovery && !prepareThornMovements()) return PHOrbSolveStatus::Cancelled;
        const auto movementFor = [&](const Node &node) -> const ColorMovement * {
            return colorMovements.empty() ? nullptr : &colorMovements[colorMovementIndex[node.path[0]]];
        };
        struct Frontier { unsigned depth; std::vector<Node> nodes; };
        std::vector<Frontier> saved;
        Node best;
        bool found = false, timedOut = false, hadContactCandidates = false;
        unsigned evaluated = 0, passes = 0, backtracks = 0, exploredDepth = 0, squarePasses = 0, cascadePasses = 0;
        unsigned comboDiversityPasses = 0;
        uint32_t comboDiversityCandidates = 0, comboDiversityRounds = 0;
        unsigned sixFourRepairPasses = 0, sixFourRepairCandidates = 0;
        unsigned sixFourGuidePasses = 0, sixFourGuideCandidates = 0;
        std::array<PHOrbAttackDirection, PHOrbAttackDirectionLimit> attackDirections{};
        unsigned attackDirectionCount = 0;
        bool attackAlternativesStoppedEarly = false;
        std::optional<uint64_t> firstSolutionMicros;
        uint64_t lastImprovementMicros = 0;
        unsigned heartGuidePasses=0;
        const bool sixFourRepair = !attackPrefix && SixFourRepairEligible(board,options);
        const bool sixFourPanel = !attackPrefix && SixFourPanelGuideEligible(board,options);
        SixFourSeeds repairSeeds(sixFourRepair);
        bool collectRepairSeeds = sixFourRepair;
        EvaluationCache evaluationCache(UseEvaluationCache(context));
        // A beam holds at most max(beam, starts, saved frontier) parents.
        const size_t maxLayerCandidates = size_t(std::max<unsigned>({options.beam, size, 128u})) * (options.diagonal ? 8 : 4);
        VisitedSet visited(maxLayerCandidates);
        BeamSelectionScratch selection(maxLayerCandidates);
        const unsigned desiredWorkers = SolverWorkerLimit(options.threads);
        SolverThreadPool::Lease poolLease = desiredWorkers > 1 ? SharedSolverPool().tryAcquire() : SolverThreadPool::Lease{};
        const unsigned maxWorkers = poolLease ? desiredWorkers : 1u;
        PHOrbExpansionDiagnostics expansion{};
        expansion.workerLimit = uint8_t(desiredWorkers);
        expansion.poolBusy = desiredWorkers > 1 && !poolLease;
        unsigned creditedWorkerCalls = 0, creditedWorkerHits = 0;
        const auto creditWorkerScore = [&](bool hit) {
            if (hit) {
                ++evaluationCache.hits;
                ++creditedWorkerHits;
            } else {
                ++evaluationCache.calls;
                ++creditedWorkerCalls;
            }
        };
        struct WorkerCandidate {
            Node node;
            Score canonical;
            uint64_t key = 0;
            bool primaryHit = false;
            bool hasCanonical = false;
            bool canonicalHit = false;
        };
        std::vector<std::vector<WorkerCandidate>> workerCands;
        std::vector<VisitedSet> workerVisited;
        std::vector<EvaluationCache> workerCaches;
        if (maxWorkers > 1) {
            const size_t perWorkerCap = maxLayerCandidates / maxWorkers + 64;
            const size_t workerCacheSize = UseEvaluationCache(context) ? 2048u : 0u;
            workerCands.resize(maxWorkers);
            workerVisited.reserve(maxWorkers);
            workerCaches.reserve(maxWorkers);
            for (unsigned w = 0; w < maxWorkers; ++w) {
                workerCands[w].reserve(perWorkerCap);
                workerVisited.emplace_back(perWorkerCap);
                workerCaches.emplace_back(workerCacheSize != 0, workerCacheSize);
            }
        }
        const auto met = [&]() { return found && best.score.result.goalsMet && best.score.result.hazardsSafe; };
        // Time only retained, canonically scored solutions on the caller.
        // An early solution can legitimately round down to zero microseconds.
        const auto recordSolution = [&]() {
            if (!met()) return;
            lastImprovementMicros = uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - start).count());
            if (!firstSolutionMicros) firstSolutionMicros = lastImprovementMicros;
        };
        const auto betterRoute = [&](const Node &child, const Node &retained) {
            return Better(child, retained, options.thornComboPriority, options.allowPoisonWithHeartFour,
                          options.activity, true, options.fixedBoard, options.attack.masterTiming);
        };
        const unsigned fourUpper = context.fixedBoard.mode == PHOrbFixedBoardMode::FourAttack ?
            FixedFourUpperBound(initial,context) : 0;
        const auto improveFours = [&]() {
            return met() && context.fixedBoard.mode == PHOrbFixedBoardMode::FourAttack &&
                best.score.result.firstWaveFours < fourUpper;
        };
        const bool recover = (context.shapeGoals || context.colorRecovery) && options.recoveryPasses;
        const bool ordinaryShapeRecovery = context.shapeGoals && !board.spinnerMask &&
            options.fishCell < 0 && !context.activity.firstWaveOnly;
        const bool comboSearch = context.activity.firstWaveOnly && context.activity.comboPriority;
        bool comboGoal=context.goals.minimumFirstWaveCombos!=0;
        for (unsigned g=0;g<context.goals.count;++g) comboGoal |= context.goals.items[g].kind==PHOrbGoalCombo;
        const unsigned remainingSteps = options.steps - startDepth;
        const bool retain = (context.shapeGoals || context.colorRecovery || comboSearch || comboGoal) && options.backtrackLimit && remainingSteps >= 12;
        const bool ordinary = options.fishCell < 0 && !context.activity.firstWaveOnly &&
            context.fixedBoard.mode == PHOrbFixedBoardMode::Normal;
        const bool ordinaryRecovery = ordinary && !context.fixedBoard.unmatchableRecoveryColors &&
            !context.fixedBoard.firstColors && !context.fixedBoard.requireHeartFour &&
            !context.fixedBoard.forbiddenMatchColors && ActivityObjectiveNeutral(context.activity);
        const bool cursorRecovery = ordinaryRecovery && !context.cascadeShapes && (context.colorRecovery || context.shapeGoals);
        const bool comboOnlyDiversity = ordinaryRecovery && context.goals.count == 1 &&
            context.goals.items[0].kind == PHOrbGoalCombo && !context.goals.bonusFirstWave &&
            !context.goals.comboFirstWave && !context.goals.minimumFirstWaveCombos &&
            !context.healing.target && AttackObjectiveNeutral(context.attack) &&
            options.milliseconds >= 20 && options.recoveryPasses && options.backtrackLimit &&
            options.beam >= 4 && remainingSteps >= 12;
        const auto primarySearchDeadline = comboOnlyDiversity ? deadline - comboReserve : deadline;
        const bool attackAlternatives=AttackAlternativesEligible(context,options);
        std::vector<AttackAlternative> attackTargets;
        bool attackTargetsPrepared=false;
        bool attackPreference=context.attack.roster.known;
        for (unsigned c=0;c<5;++c) attackPreference |= context.attack.four[c] || context.attack.column[c];
        struct FourTarget { unsigned color, focus; PHOrbGoalSet goals; };
        std::array<FourTarget,5> targets{};
        unsigned targetCount = 0, targetColors = 0;
        if (ordinary && options.attack.minimal && options.recoveryPasses) {
            for (unsigned c = 0; c < targets.size(); ++c) {
                if (!options.attack.four[c] || (context.fixedBoard.forbiddenMatchColors & (1u << c)) ||
                    ((context.unmatchable & (1u << c)) && !context.fixedBoard.generalUnmatchableRecovery)) continue;
                FourTarget target{c, 0, {}};
                if (RecoveryFourGoals(board, context.goals, c, target.goals, target.focus)) {
                    targets[targetCount++] = target;
                    targetColors |= 1u << c;
                }
            }
            std::stable_sort(targets.begin(), targets.begin() + targetCount, [&](const FourTarget &a, const FourTarget &b) {
                return options.attack.four[a.color] > options.attack.four[b.color];
            });
        }
        const auto missingRecoveryFour = [&](const PHOrbEvaluation &result) {
            return (targetColors & ~result.attackFourColors) != 0;
        };
        const bool firstSolution = options.stopAtFirstSolution && ordinary && options.goals.count && !attackPrefix &&
            !context.healing.target && !attackPreference && !context.activity.preferLongMatchAttack && !context.activity.preferFirstWaveCombos &&
            !context.activity.preferHeartFour && !context.activity.preferHeartThree && !context.activity.preferHeartRecovery;
        const unsigned ordinaryUpper = context.fourStandardBoard ? inventory.firstWaveComboUpper : inventory.comboUpper;
        const unsigned comboUpper = context.variants > 1 && !ordinary ?
            size / std::max(context.minErase,context.minMatch) : ordinaryUpper;
        const unsigned availableHearts=unsigned(std::count(initial.begin(),initial.begin()+size,5));
        const unsigned heartRecoveryUpper=(availableHearts+availableHearts/3)*(comboUpper+3);
        const bool guideHearts = context.activity.preferHeartThree || context.activity.preferHeartRecovery || (context.activity.preferHeartFour && ordinary &&
            !board.spinnerMask && !(context.unmatchable & 32) && context.minErase == 3 && context.minMatch <= 3 &&
            std::count(initial.begin(), initial.begin() + size, 5) >= 4);
        PHOrbFiveGroupDiagnostics fiveGroups{};
        PHOrbSpinnerGuideDiagnostics spinnerGuide{};
        const unsigned groupColor = FiveGroupColor(initial, context, options);
        bool reserveFiveGroups = groupColor < PHOrbBasicTypes && comboUpper >= 6;
        if (reserveFiveGroups) fiveGroups.targetCombos = uint8_t(comboUpper);
        // Once a legal low-HP route exists the reserved time belongs to the
        // heart passes. A missing mandatory leader goal still needs a rescue.
        const auto needsFiveGroups = [&](const Node *solution) {
            return !solution || (!guideHearts && solution->score.result.firstWaveCombos < comboUpper);
        };
        const auto missingHeartGroup = [&](const PHOrbEvaluation &result) {
            return context.activity.preferHeartThree || context.activity.preferHeartRecovery ? !result.heartMatches : !(result.firstWaveFourColors & 32);
        };
        const auto canImproveHearts = [&](const PHOrbEvaluation &result) {
            return guideHearts && (missingHeartGroup(result) ||
                (context.activity.preferHeartRecovery && (attackAlternatives ?
                    result.firstWaveHeartOrbs+result.heartMatches<availableHearts+availableHearts/3 :
                    result.heartRecoveryUnits<heartRecoveryUpper)) || (context.activity.preferHeartThree &&
                !context.activity.preferLongMatchAttack && result.firstWaveCombos < comboUpper));
        };
        const auto improveHeartRoute = [&] { return met() && canImproveHearts(best.score.result); };
        // An improved full-length route is still eligible for release. Keep a
        // shorter legal seed for the extension if the winner uses its headroom.
        std::optional<Node> heartSeed;
        // A lone L can be trapped by phase-specific hints just like two shapes.
        // Keep a stable-layout repair pass for either case; exact evaluation
        // still requires every original goal in every spinner phase.
        bool singleLRecovery = false;
        for (unsigned g = 0; g < options.goals.count; ++g)
            if (options.goals.items[g].kind == PHOrbGoalL && options.goals.items[g].count == 1)
                singleLRecovery = ordinary && context.shapeGoals == 1;
        const bool spinnerRecovery = recover && ordinary && !options.fixedBoard.unmatchableRecoveryColors && context.variants > 1;
        const bool spinnerLines = spinnerRecovery && SpinnerLineGoals(context);
        // Only a mandatory colour that gains a repair from a held thorn
        // warrants reserving time. Subset goals keep their full main beam.
        const unsigned scarce = spinnerRecovery && context.colorRecovery && Count(context.dynamicSpinners) >= 2 ?
            ThornStartColor(initial,context,colorMovements) : unsigned(PHOrbBasicTypes);
        const bool repairThornStarts = scarce < PHOrbBasicTypes;
        bool stableShapeRecovery = context.variants > 1 && (context.shapeGoals > 1 || singleLRecovery || spinnerLines);
        for (unsigned g = 0; g < options.goals.count; ++g)
            if (ShapeGoal(options.goals.items[g].kind) && !context.hasStableLayouts[g]) stableShapeRecovery = false;
        // Non-strict fixed attacks keep their full primary opportunity.
        // Strict six-four attacks first use cached colour-template beams;
        // the general beam and segment repair share the remaining deadline.
        const auto twoThirds = start + (deadline - start) * 2 / 3;
        // Ordinary recovery has a combined Combo/heart direction to explore
        // after retaining a legal release. Reserve its time earlier on slow
        // hosts; three-/four-heart policies retain their established split.
        const auto heartGuideStart = start + (deadline - start) / (context.activity.preferHeartRecovery ? 4 : 2);
        // Once an exact-size leader route is legal, its next priority can be
        // first-wave Combo. Leave time for that search before output shapes.
        const bool preferExactCombo=attackAlternatives && context.activity.preferFirstWaveCombos &&
            !context.activity.preferLongMatchAttack && !guideHearts && !board.spinnerMask && HasExactGroupGoal(context.goals);
        const auto attackGuideStart=context.activity.preferHeartRecovery ? heartGuideStart :
            preferExactCombo ? start+(deadline-start)/3 : twoThirds;
        bool linkRescueEligible = false;
        if (options.recoveryPasses && options.fishCell < 0 &&
            context.fixedBoard.mode == PHOrbFixedBoardMode::Normal && !context.fixedBoard.unmatchableRecoveryColors)
            for (unsigned g = 0; g < context.goals.count; ++g) {
                const auto &goal = context.goals.items[g];
                linkRescueEligible |= context.longMatchColors[g] != 0 ||
                    (goal.kind == PHOrbGoalMatch && goal.length >= context.width && goal.length >= 8 && goal.count == 1 &&
                     context.matchSupplyColors[g] != 0);
            }
        const auto primaryDeadline = std::min(primarySearchDeadline,
            linkRescueEligible ? start + (deadline - start) / 2 :
            (context.cascadeShapes && options.recoveryPasses) || sixFourRepair ||
            (recover && (!context.colorRecovery || repairThornStarts) &&
            context.fixedBoard.mode != PHOrbFixedBoardMode::FourAttack) ? twoThirds : deadline);
        const auto colorFocus = [&](const Context &scoring) {
            if (!found || !scoring.colorGuidance) return unsigned(PHOrbBasicTypes);
            Score hints = best.score;
            hints.colorGuidedProgress = 0; hints.missingColors = 0;
            hints.colorProgress.fill(0);
            std::array<Bits, PHOrbTypes> colors{};
            for (unsigned i = 0; i < size; ++i) colors[best.cells[i]] |= Bits(1) << i;
            ColorGuidance(hints, colors, scoring, scoring.thornColorGuidance ? movementFor(best) : nullptr);
            return hints.missingColors ? unsigned(hints.weakestColor) : unsigned(PHOrbBasicTypes);
        };
        bool contactsPossible = false;
        for (unsigned i = 0; i < size; ++i) contactsPossible |= budgetKnown && initialThorns[i] != 0;
        // Deeper candidates are longer than best. When best already holds the
        // maximum of every route-order Better() key ranked above length, they
        // can only lose. Erased orbs rank below length for a returned ordinary
        // route, so the Combo bound (no skyfall: at most count/group per colour)
        // is the last such key.
        // Activity scores have no known bound and are excluded. Requiring
        // contact candidates to have been seen keeps the later contact pass
        // gated exactly as before.
        const auto cannotImprove = [&](unsigned depth) {
            if (!found || context.activity.firstWaveOnly || context.activity.preferLongMatchAttack || context.activity.preferFirstWaveCombos ||
                context.activity.preferHeartFour || context.activity.preferHeartThree || context.activity.preferHeartRecovery || best.score.result.attackPreference ||
                context.fixedBoard.mode == PHOrbFixedBoardMode::FourAttack || depth + 2 <= best.length) return false;
            const auto &r = best.score.result;
            return r.hazardsSafe && r.goalsMet && !r.unmatchedBombs && !r.poisonErased && !best.thornDamage &&
                r.combos >= comboUpper && r.healingProgress >= context.healing.target && (hadContactCandidates || !contactsPossible);
        };
        auto search = [&](const Context &scoring, const SearchPass &pass, PHOrbAttackDirection *boundedAttack = nullptr) {
            // Defer shape/known-HP graph construction until recovery really runs.
            if (scoring.cursorGuidance && !prepareThornMovements()) return;
            ++passes;
            // Recovery changes hint policy/repair weights, so it must not
            // inherit another pass's scores. Exact validation is unchanged.
            evaluationCache.nextPass();
            for (auto &wc : workerCaches) wc.nextPass();
            if (pass.qualityGoal && attackAlternatives && context.variants > 1) {
                // Allocate on the caller before dispatch. The caller and all
                // workers together get at most 2,048 entries, in power-of-two
                // tables. Re-enabling the same size preserves prior scores.
                constexpr size_t budget = 2048;
                size_t capacity = budget;
                while (capacity * (workerCaches.size() + 1) > budget) capacity /= 2;
                evaluationCache.enableCanonical(capacity);
                for (auto &wc : workerCaches) wc.enableCanonical(capacity);
            }
            Context cachedScoring = scoring;
            // These starts have different stationary-thorn graphs. Cache only
            // their common evaluation, then compute the appropriate hints once.
            if (scoring.thornColorGuidance) cachedScoring.colorGuidance = false;
            const bool alternateShapeHints = scoring.alternateShapeHints || (context.shapeGoals && (
                scoring.shapeHoleWeight != context.shapeHoleWeight ||
                scoring.shapeDistanceWeight != context.shapeDistanceWeight ||
                scoring.borderRepairWeight != context.borderRepairWeight ||
                (context.variants > 1 && scoring.stableHints != context.stableHints) ||
                scoring.squareUniqueSupply != context.squareUniqueSupply ||
                scoring.cascadeGuidance != context.cascadeGuidance));
            const auto heartPending = [&](const Node &child, const PHOrbEvaluation &result) {
                return (child.thornContacts && !PHOrbThornRecoverySatisfied(result, options)) ||
                    (options.allowPoisonWithHeartFour && result.poisonErased && !result.heartFours);
            };
            // Workers pause at the next decision point. Only the caller can end a
            // pass, after considering the candidates already found at that depth.
            const bool fixedShare = pass.activityRows || pass.qualityGoal || scoring.cascadeGuidance || scoring.guideHeartMatch;
            const bool watchGuides = !scoring.guideHeartMatch && !pass.qualityGoal && !pass.noContacts;
            const unsigned passClockMask = pass.strictDeadline || fixedShare || scoring.shapeGoals || scoring.colorRecovery ? 0u : deadlineMask;
            const unsigned beamWidth = std::min({options.beam, pass.beamLimit, scoring.guideHeartMatch ? 128u : 512u});
            Clock::time_point pauseAt;
            const auto checkMainClock = [&](unsigned pausedWorkers = 0) {
                if (cancel.load(std::memory_order_relaxed)) return false;
                const auto now = Clock::now();
                if (now >= deadline) { timedOut = true; return false; }
                // A soft cutoff can fall inside a partition. Inspect complete
                // routes without consuming any moves out of parent order. Only
                // the original release goals can have a conditional share.
                const Node *solution = met() ? &best : nullptr;
                bool haveCandidate = found;
                if (pausedWorkers && !fixedShare) {
                    for (unsigned tid = 0; tid < pausedWorkers; ++tid) {
                        haveCandidate |= !workerCands[tid].empty();
                        for (const auto &candidate : workerCands[tid]) {
                            if (!visited.insert(candidate.key)) continue;
                            const Node &child = candidate.node;
                            const auto &r = child.score.result;
                            if (r.goalsMet && r.hazardsSafe && !heartPending(child, r) &&
                                (!solution || betterRoute(child, *solution))) solution = &child;
                        }
                    }
                    visited.clear(); // The final ordered merge owns the real membership and counters.
                }
                pauseAt = deadline;
                // A successful main pass can still improve Combo. Optional
                // directions always pay for their own share of the budget.
                const bool waitForFirstCandidate = pass.strictDeadline && !haveCandidate && now >= pass.deadline;
                if (fixedShare || (!solution && !waitForFirstCandidate))
                    pauseAt = std::min(pauseAt, pass.deadline);
                if (!watchGuides) return now < pauseAt;
                // A solution may first appear between now and a guide's
                // scheduled start. Recheck it there even for a wide layer.
                if (reserveFiveGroups && needsFiveGroups(solution))
                    pauseAt = std::min(pauseAt, start + (deadline - start) / 2);
                if (targetColors && (now < twoThirds || (solution && missingRecoveryFour(solution->score.result))))
                    pauseAt = std::min(pauseAt, twoThirds);
                if (guideHearts && (now < heartGuideStart || (solution && canImproveHearts(solution->score.result))))
                    pauseAt = std::min(pauseAt, heartGuideStart);
                if (now >= pauseAt) return false;
                if (attackAlternatives && now < attackGuideStart) {
                    pauseAt = std::min(pauseAt, attackGuideStart);
                } else if (attackAlternatives && solution) {
                    if (!attackTargetsPrepared) {
                        attackTargets = AttackAlternatives(board, context, *solution, cancel, deadline, &evaluationCache.calls);
                        attackTargetsPrepared = true;
                        if (cancel.load(std::memory_order_relaxed)) return false;
                        if (Clock::now() >= deadline) { timedOut = true; return false; }
                    }
                    // With no feasible target the current beam can continue.
                    if (!attackTargets.empty()) return false;
                }
                return true;
            };
            const unsigned directionCount = options.diagonal ? 8u : 4u;
            const int width = int(board.width);
            const int offsets[] = {-width, width, -1, 1, -width-1, -width+1, width-1, width+1};
            std::array<std::array<int8_t, 8>, PHOrbMaxCells> nextCell{};
            for (unsigned cell = 0; cell < size; ++cell) {
                for (unsigned dir = 0; dir < directionCount; ++dir) {
                    const int to = int(cell) + offsets[dir];
                    nextCell[cell][dir] = (to >= 0 && PHOrbMoveAdjacent(cell, unsigned(to), board.width, board.height, options.diagonal))
                        ? int8_t(to) : int8_t(-1);
                }
            }
            const auto expandMove = [&](const Node &parent, unsigned direction, unsigned depth,
                                        VisitedSet &seen, EvaluationCache &cache, WorkerCandidate &candidate) {
                const unsigned current = parent.path[parent.length - 1];
                const int cell = nextCell[current][direction];
                if (cell < 0 || (parent.length > 1 && unsigned(cell) == parent.path[parent.length - 2])) return false;
                const bool entersFish = fishBit && (fishBit & (Bits(1) << cell)) && !parent.fished &&
                    !(parent.locked & (Bits(1) << current)) && (board.spinnerColors & (1u << parent.cells[current]));
                if ((blocked & (Bits(1) << cell)) && !entersFish) return false;
                if (fishBit && (fishBit & (Bits(1) << current)) &&
                    ((parent.locked & (Bits(1) << cell)) || !(board.spinnerColors & (1u << parent.cells[cell])))) return false;
                Node &child = candidate.node;
                child = parent;
                child.fished |= entersFish;
                if (child.thorns[cell]) {
                    const uint32_t damage = damageTable[child.thorns[cell]];
                    if (pass.noContacts || !budgetKnown || uint64_t(child.thornDamage) + damage > thornBudget) return false;
                    child.thornDamage += damage;
                    ++child.thornContacts;
                }
                child.path[child.length++] = uint8_t(cell);
                std::swap(child.cells[current], child.cells[cell]);
                std::swap(child.thorns[current], child.thorns[cell]);
                if (child.locked) {
                    const Bits aBit = Bits(1) << current, bBit = Bits(1) << cell;
                    if (bool(child.locked & aBit) != bool(child.locked & bBit)) child.locked ^= aBit | bBit;
                }
                candidate.key = Hash(child, size);
                if (!seen.insert(candidate.key)) return false;
                if (depth > pass.firstDepth && child.cells[current] == child.cells[cell]) {
                    // The parent's score belongs to this pass. Restore the exact
                    // hazard gate that a pending heart repair may have relaxed.
                    child.score.result.hazardsSafe = ReleaseHazardsSafe(child.score.result, scoring.allowPoisonWithHeartFour);
                    candidate.primaryHit = true;
                    ++cache.hits;
                } else {
                    child.score = cache.score(child.cells, cachedScoring, &candidate.primaryHit);
                }
                if (scoring.colorGuidance && scoring.thornColorGuidance) {
                    std::array<Bits,PHOrbTypes> colors{};
                    for (unsigned i = 0; i < size; ++i) colors[child.cells[i]] |= Bits(1) << i;
                    // Hint fields depend on the held thorn even after a cache hit.
                    ColorGuidance(child.score, colors, scoring, movementFor(child));
                }
                if (scoring.cursorGuidance) {
                    // Refresh even on identical-colour swaps. Once a contact
                    // moves another thorn the original graph no longer applies.
                    const auto *movement = movementFor(child);
                    child.repairDistance = movement ? CursorRepairDistance(child,*movement) :
                        CursorRepairDistance(child,scoring);
                }
                return true;
            };
            // Both contexts evaluate the same first-wave output across all spinner
            // offsets. Freeze this floor for workers and the ordered merge. Keep
            // lower-output nodes in the guided beam so later swaps can still win.
            const double attackFloor = boundedAttack ? best.score.result.attackBaseline : 0;
            const auto inferiorQuality = [&](const Node &child) {
                if (boundedAttack) return child.score.result.attackBaseline < attackFloor;
                return pass.qualityGoal && found && InferiorHeartRecoveryCandidate(child, best, context.activity);
            };
            const auto needsCanonical = [&](const Node &child, bool inferior) {
                return pass.activityRows || (pass.qualityGoal && !inferior) ||
                    (alternateShapeHints && (child.score.result.goalsMet ? firstSolution : !met()));
            };
            // Only the caller updates the retained route. A worker's speculative
            // release score is usable only if the current best still needs it.
            const auto accept = [&](WorkerCandidate &candidate, unsigned depth) {
                Node &child = candidate.node;
                const Score guidedScore = child.score;
                const bool inferior = inferiorQuality(child);
                const auto normalize = [&]() {
                    if (candidate.hasCanonical) {
                        child.score = candidate.canonical;
                        creditWorkerScore(candidate.canonicalHit);
                    } else child.score = evaluationCache.canonicalScore(child.cells, context);
                };
                const bool normalized = needsCanonical(child, inferior);
                if (normalized) normalize();
                else if (boundedAttack && inferior) ++boundedAttack->skippedRescores;
                hadContactCandidates |= child.thornContacts != 0;
                ++evaluated;
                exploredDepth = std::max(exploredDepth, depth + 1);
                const bool pending = heartPending(child, child.score.result);
                if (pending) child.score.result.hazardsSafe = false;
                if (firstSolution && child.score.result.goalsMet && child.score.result.hazardsSafe) {
                    best = child;
                    found = true;
                    recordSolution();
                    return true;
                }
                if (!inferior && (!found || betterRoute(child, best))) {
                    if (alternateShapeHints && !normalized) {
                        normalize();
                        if (pending) child.score.result.hazardsSafe = false;
                    }
                    best = child;
                    found = true;
                    recordSolution();
                    if (guideHearts && !scoring.guideHeartMatch && best.length-1u <= options.steps*3/4 && met()) heartSeed = best;
                }
                if (collectRepairSeeds) repairSeeds.offer(child, context);
                if (pass.activityRows || pass.qualityGoal || alternateShapeHints) child.score = guidedScore;
                // A branch can still complete its required heart group later.
                if (pending) child.score.result.hazardsSafe = ReleaseHazardsSafe(child.score.result, options.allowPoisonWithHeartFour, false);
                next.push_back(child);
                return false;
            };
            for (unsigned depth = pass.firstDepth; depth < std::min(options.steps, pass.stepLimit) && !timedOut; ++depth) {
                if (cannotImprove(depth)) break;
                next.clear();
                visited.clear();
                const size_t beamSize = beam.size();
                const unsigned workers = std::clamp(unsigned(beamSize / 8), 1u, maxWorkers);
                if (workers == 1) {
                    WorkerCandidate candidate;
                    for (const Node &parent : beam) {
                        for (unsigned direction = 0; direction < directionCount; ++direction) {
                            if (cancel.load(std::memory_order_relaxed)) return;
                            if ((evaluated & passClockMask) == 0 && !checkMainClock()) return;
                            if (!expansion.peakWorkers) expansion.peakWorkers = 1;
                            if (expandMove(parent, direction, depth, visited, evaluationCache, candidate) &&
                                accept(candidate, depth)) return;
                        }
                    }
                } else {
                    if (!checkMainClock()) return;
                    expansion.peakWorkers = std::max(expansion.peakWorkers, uint8_t(workers));
                    ++expansion.parallelLayers;
                    // Save the exact next direction in each contiguous partition.
                    // Local deduplication and candidate order survive a soft pause.
                    std::array<size_t, kMaxSolverWorkers> nextMove{};
                    for (unsigned tid = 0; tid < workers; ++tid) {
                        nextMove[tid] = (beamSize * tid / workers) * directionCount;
                        workerVisited[tid].clear();
                        workerCands[tid].clear();
                    }
                    bool resumed = false;
                    bool stopAfterMerge = false;
                    for (;;) {
                        std::atomic_bool paused{false};
                        const auto workerFn = [&](unsigned tid) {
                            const size_t end = (beamSize * (tid + 1) / workers) * directionCount;
                            size_t move = nextMove[tid];
                            auto &out = workerCands[tid];
                            auto &cache = workerCaches[tid];
                            WorkerCandidate candidate;
                            while (move < end) {
                                if (cancel.load(std::memory_order_relaxed) || paused.load(std::memory_order_relaxed)) break;
                                if ((out.size() & passClockMask) == 0 && Clock::now() >= pauseAt) {
                                    paused.store(true, std::memory_order_relaxed);
                                    break;
                                }
                                const Node &parent = beam[move / directionCount];
                                const unsigned direction = unsigned(move % directionCount);
                                ++move;
                                if (!expandMove(parent, direction, depth, workerVisited[tid], cache, candidate)) continue;
                                const Node &child = candidate.node;
                                candidate.hasCanonical = needsCanonical(child, inferiorQuality(child));
                                if (candidate.hasCanonical) {
                                    candidate.canonical = cache.canonicalScore(child.cells, context, &candidate.canonicalHit);
                                }
                                out.push_back(candidate);
                                // A local solution can only truncate this partition.
                                // Earlier partitions must still find their first legal swap.
                                if (firstSolution) {
                                    const auto &r = (candidate.hasCanonical ? candidate.canonical : child.score).result;
                                    if (r.goalsMet && r.hazardsSafe && !heartPending(child, r)) {
                                        move = end;
                                        break;
                                    }
                                }
                            }
                            nextMove[tid] = move;
                        };
                        const auto started = Clock::now();
                        poolLease->run(workers, workerFn);
                        expansion.parallelMicros += uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - started).count());
                        if (cancel.load(std::memory_order_relaxed)) return;
                        if (!paused.load(std::memory_order_relaxed)) break;
                        if (!checkMainClock(workers)) {
                            stopAfterMerge = true;
                            break;
                        }
                        if (!resumed) ++expansion.resumedLayers;
                        resumed = true;
                    }
                    // Merge exactly once. A later partition may have reached a
                    // duplicate before its earlier parent had a chance to resume.
                    for (unsigned tid = 0; tid < workers; ++tid) {
                        for (auto &candidate : workerCands[tid]) {
                            if (cancel.load(std::memory_order_relaxed)) return;
                            if (!visited.insert(candidate.key)) {
                                ++expansion.duplicateCandidates;
                                continue;
                            }
                            creditWorkerScore(candidate.primaryHit);
                            if (accept(candidate, depth)) return;
                        }
                    }
                    if (stopAfterMerge) return;
                }
                if (next.empty() || timedOut || depth + 1 == std::min(options.steps,pass.stepLimit)) break;
                // Keep at most two small frontiers from early and middle
                // depths. These are genuinely discarded nodes, not copies
                // of the beam that the first pass already expanded.
                const bool checkpoint = pass.saveFrontiers && (pass.qualityGoal || !met() || comboSearch || improveFours()) &&
                    saved.size()+(pass.qualityGoal ? backtracks : 0)<options.backtrackLimit &&
                    (depth + 1 == startDepth + remainingSteps / 4 || depth + 1 == startDepth + remainingSteps / 2);
                if (checkpoint) {
                    Frontier frontier{depth + 1, {}};
                    SelectBeam(next, beam, beamWidth, depth, scoring, pass.focus, options.thornComboPriority, selection, &frontier.nodes, passes);
                    if (!frontier.nodes.empty()) saved.push_back(std::move(frontier));
                } else SelectBeam(next, beam, beamWidth, depth, scoring, pass.focus, options.thornComboPriority, selection, nullptr, passes);
            }
        };
        // A spinner board can make an early easy four crowd out the
        // harder exact shape. Start with that shape's progress while keeping
        // every original goal and release gate. Other passes retain the
        // ordinary objective, so the focused score does not authorize a move.
        unsigned primaryFocus = options.retryFocusGoal < options.goals.count ? options.retryFocusGoal : unsigned(PHOrbMaxGoals);
        unsigned largestShape = 0;
        if (primaryFocus == PHOrbMaxGoals && context.variants > 1 && context.shapeGoals > 1) {
            for (unsigned g = 0; g < options.goals.count; ++g) {
                const auto &goal = options.goals.items[g];
                if (!ShapeGoal(goal.kind) || goal.kind == PHOrbGoalFour ||
                    goal.kind == PHOrbGoalRow || goal.kind == PHOrbGoalColumn || goal.kind == PHOrbGoalPureColumn) continue;
                const unsigned needed = Needed(goal, board.width, board.height) * goal.count;
                if (needed > largestShape) { largestShape = needed; primaryFocus = g; }
            }
        }
        if (comboSearch) {
            // Keep the compact baseline beam as a candidate source before
            // adding diverse starts. Both passes share the original deadline,
            // and final selection always uses the strict Combo-first order.
            // Diversity must not discard a route the ordinary beam can find.
            Context baseline = context; baseline.activity.comboPriority = false;
            beam = starts;
            search(baseline, SearchPass{startDepth, primaryFocus, primaryDeadline});
        }
        bool guidedSolution = false;
        if ((sixFourRepair || sixFourPanel) && !(board.spinnerColors & ~63u)) {
            guidedSolution = SearchSixFourGuide(board,options,context,cancel,start,deadline,
                best,found,evaluated,exploredDepth,passes,sixFourGuidePasses,sixFourGuideCandidates,evaluationCache,
                recordSolution,sixFourPanel);
            hadContactCandidates |= found && best.thornContacts;
        }
        if (!guidedSolution) {
            beam = starts;
            const auto now = Clock::now();
            const auto mainDeadline = sixFourRepair ? now + (deadline-now)*2/3 : primaryDeadline;
            search(context, SearchPass{startDepth, primaryFocus, mainDeadline}
                .withFrontiers(retain).withStrictDeadline(comboOnlyDiversity));
        }
        collectRepairSeeds = false;
        // Try the constrained layouts before a failed leader search can fall
        // back to a weaker tier. Retain time for normal recovery and attack.
        reserveFiveGroups = false;
        if (fiveGroups.targetCombos && needsFiveGroups(met() ? &best : nullptr) &&
            !timedOut && !cancel.load(std::memory_order_relaxed)) {
            const auto now = Clock::now();
            const auto until = now + (deadline - now) * 2 / 3;
            FiveGroupGuide guide(initial, groupColor, context, cancel, until);
            guide.search(starts, options, fiveGroups, [&](const auto &path, unsigned steps) {
                if (cancel.load(std::memory_order_relaxed) || Clock::now() >= until) return true;
                PHOrbRoute proposal{};
                proposal.diagonal = options.diagonal;
                proposal.count = uint8_t(steps + 1);
                std::copy_n(path.begin(), proposal.count, proposal.cells);
                PHOrbBoard replay{};
                if (!PHOrbReplay(&board, &proposal, steps, &replay)) return false;
                Node candidate;
                candidate.length = proposal.count;
                candidate.path = path;
                std::copy_n(replay.types, size, candidate.cells.begin());
                candidate.score = Evaluate(candidate.cells, context);
                ++evaluationCache.calls;
                ++evaluated;
                exploredDepth = std::max(exploredDepth, steps);
                const auto &result = candidate.score.result;
                if (!result.goalsMet || !result.hazardsSafe || result.firstWaveCombos < comboUpper ||
                    (found && !betterRoute(candidate, best))) return false;
                best = candidate;
                found = true;
                recordSolution();
                fiveGroups.improved = true;
                return true;
            });
            passes += fiveGroups.passes;
        }
        // Explicit cascade mode reserves two bounded explorations before
        // ordinary recovery spends the remainder. They observe real gravity
        // states and focus all missing shape copies, including square count>1.
        // Each uses half the remaining ORIGINAL deadline and original steps.
        for (unsigned pass = 0; pass < 2 && context.cascadeShapes && options.recoveryPasses &&
                !met() && !timedOut && !cancel.load(std::memory_order_relaxed); ++pass) {
            const auto now = Clock::now();
            if (now >= deadline) break;
            unsigned focus = PHOrbMaxGoals, missing = 0;
            for (unsigned g = 0; g < options.goals.count; ++g) {
                const auto &goal = options.goals.items[g];
                if (!ShapeGoal(goal.kind) && goal.kind != PHOrbGoalExact) continue;
                const unsigned hits = found ? best.score.result.goalHits[g] : 0;
                if (goal.count > hits && goal.count - hits > missing) { focus = g; missing = goal.count - hits; }
            }
            if (focus == PHOrbMaxGoals) break;
            Context attempt = context; attempt.cascadeGuidance = true; attempt.alternateShapeHints = true;
            attempt.shapeHoleWeight = pass ? 8 : 4; attempt.borderRepairWeight = pass ? 1 : 3;
            beam = starts; ++cascadePasses;
            search(attempt, SearchPass{startDepth, focus, now + (deadline - now) / 2});
        }
        if (sixFourRepair && found && !met() && !timedOut) {
            RepairSixFours(options,context,repairSeeds,cancel,deadline,best,evaluationCache,
                evaluated,exploredDepth,passes,sixFourRepairPasses,sixFourRepairCandidates);
            recordSolution(); // Repair returns as soon as it meets the original goals.
            timedOut = Clock::now() >= deadline;
        }
        if (!guidedSolution && recover && (!met() || improveFours()) && !timedOut && !cancel.load(std::memory_order_relaxed)) {
            Context recovery = context;
            PHOrbGoalSet qualityGoals{}; unsigned qualityFocus = PHOrbMaxGoals;
            const bool qualityGoal = improveFours() && FixedFourQualityGoal(context,
                best.score.result.firstWaveFours,fourUpper,qualityGoals,qualityFocus);
            if (qualityGoal) recovery = MakeDerivedContext(board,context,qualityGoals,true,options.fishCell,options.fishColor);
            recovery.colorGuidance = context.colorRecovery || context.fixedColorGuidance;
            recovery.repairDiversity = ordinary && !options.fixedBoard.unmatchableRecoveryColors;
            recovery.cursorGuidance = cursorRecovery;
            // Start with the full set of legal origins before pruning can
            // lose the only thorn that frees a scarce colour. A saved frontier
            // still explores the normal, phase-dependent colour direction.
            recovery.thornColorGuidance = recovery.thornStartDiversity = repairThornStarts;
            recovery.colorFocus = uint8_t(repairThornStarts ? scarce : colorFocus(recovery));
            if (repairThornStarts && recovery.minErase == 3 && !recovery.goals.bonusFirstWave &&
                !(recovery.fixedBoard.firstColors & (1u << scarce)) && !(scarce == 5 && recovery.guideFirstWaveHearts))
                recovery.dropColor = uint8_t(scarce);
            // Alternate layouts can collectively satisfy all phases even
            // when no single layout is phase-independent. Never delete those
            // possibilities from exact evaluation or the recovery search.
            recovery.stableHints = false;
            if (context.shapeGoals && context.variants > 1) recovery.alternateShapeHints = true;
            if (ordinaryShapeRecovery) {
                recovery.alternateShapeHints = true;
                // One shape clause (including multiple copies) can get stuck
                // chasing nearby fragments: emphasize legal supply distance.
                // Different shape clauses compete for space: emphasize filled
                // templates instead. Neither strategy changes exact matches.
                recovery.shapeHoleWeight = context.shapeGoals > 1 ? 4 : 2;
                recovery.shapeDistanceWeight = context.shapeGoals > 1 ? 1 : 2;
            }
            if (stableShapeRecovery) {
                // Moving an interfering border orb can fill a hole in the
                // same drag. Try a lower repair cost while retaining stable
                // layouts; otherwise an easy phase-specific shape can crowd
                // out that repair again. This affects guidance only.
                recovery.stableHints = true;
                recovery.borderRepairWeight = 1;
                if (spinnerLines) {
                    recovery.spinnerLineRepair = true;
                    recovery.borderRepairWeight = 3;
                }
                if (singleLRecovery) {
                    // One L has no competing shape to separate its edge.
                    // Prefer clearing marked neighbours over filling another
                    // tempting fragment that still merges in a spinner phase.
                    recovery.alternateShapeHints = true;
                    recovery.shapeDistanceWeight = 2;
                    recovery.borderRepairWeight = 4;
                }
            }
            const auto now = Clock::now();
            // Stable spinner repair needs enough depth to finish its shapes.
            // Halving its remaining time can interrupt a solvable recovery,
            // then spend more work on shallower discarded frontiers. Let it
            // use the original deadline; completed unsuccessful passes still
            // leave their unused time for the existing bounded backtracks.
            const auto recoveryDeadline = stableShapeRecovery || saved.empty() ? deadline : now + (deadline - now) / 2;
            const unsigned beforeRecovery = evaluated;
            beam = starts;
            search(recovery, SearchPass{startDepth, qualityGoal ? qualityFocus : found ? best.score.focus : 0,
                recoveryDeadline}.forQualityGoal(qualityGoal));
            if (recovery.spinnerLineRepair || recovery.thornStartDiversity) {
                spinnerGuide.lineRepair = recovery.spinnerLineRepair;
                spinnerGuide.thornStarts = recovery.thornStartDiversity;
                spinnerGuide.solved = met();
                spinnerGuide.candidates = evaluated - beforeRecovery;
                if (recovery.dropColor < PHOrbBasicTypes) spinnerGuide.dropColorMask = uint8_t(1u << recovery.dropColor);
            }
        }
        // A minimum link alone has no shape-recovery pass. Try one supported
        // row/square/link direction before the remaining backtracks, while
        // there is still time to improve hearts on a newly legal route.
        // When no long-match awakening applies, a horizontal row on a supplied
        // colour still provides template/BFS guidance to assemble the link
        // cleanly along an edge with room left for companion Combo/heart goals.
        unsigned missingLinkColors=0, suppliedLinkColors=0;
        if (found && !met() && options.recoveryPasses && options.fishCell<0 &&
            context.fixedBoard.mode==PHOrbFixedBoardMode::Normal && !context.fixedBoard.unmatchableRecoveryColors)
            for (unsigned g=0;g<context.goals.count;++g) {
                const auto &goal=context.goals.items[g];
                if (!best.score.result.goalHits[g]) missingLinkColors|=context.longMatchColors[g];
                if (goal.kind==PHOrbGoalMatch && goal.length>=context.width && goal.length>=8 && goal.count==1)
                    suppliedLinkColors|=context.matchSupplyColors[g];
            }
        bool linkRescued=false;
        if (attackAlternatives && missingLinkColors && !timedOut && !cancel.load(std::memory_order_relaxed) && Clock::now()<deadline) {
            const auto now=Clock::now();
            const auto until=now+(deadline-now)*2/3;
            const auto choices=AttackAlternatives(board,context,best,cancel,until,&evaluationCache.calls);
            for (const auto &target:choices) {
                if (!target.longMatchShape || !(target.goals.items[target.focus].colors&missingLinkColors)) continue;
                if (cancel.load(std::memory_order_relaxed) || Clock::now()>=until) break;
                const auto guided=MakeDerivedContext(board,context,target.goals);
                if (cancel.load(std::memory_order_relaxed) || Clock::now()>=until) break;
                beam=starts;
                const unsigned before=evaluated;
                auto &direction = attackDirections[attackDirectionCount++];
                direction.goal = target.goals.items[target.focus];
                direction.linkRescue = true;
                // qualityGoal normalizes every candidate against the original
                // goals. A six-cell row cannot substitute for an eight-link.
                search(guided, SearchPass{startDepth, target.focus, until}.forQualityGoal().withLimits(options.steps, 256));
                direction.candidates = evaluated - before;
                direction.improved = met();
                linkRescued=true;
                break;
            }
        }
        if (!linkRescued && !met() && suppliedLinkColors && !timedOut && !cancel.load(std::memory_order_relaxed) && Clock::now()<deadline) {
            AttackAlternative row{};
            if (AttackAlternativeGoals(context,{PHOrbGoalRow,uint8_t(suppliedLinkColors),1,0},row)) {
                const auto rowNow=Clock::now();
                const auto rowUntil=rowNow+(deadline-rowNow)/2;
                auto guided=MakeDerivedContext(board,context,row.goals);
                for (unsigned g=0;g<context.goals.count;++g) {
                    const auto &goal=context.goals.items[g];
                    if (goal.kind==PHOrbGoalMatch && goal.length>=context.width && goal.length>=8 && goal.count==1)
                        guided.longMatchColors[g]=context.matchSupplyColors[g];
                }
                if (guided.impossibleShape == PHOrbMaxGoals && !cancel.load(std::memory_order_relaxed) && Clock::now()<rowUntil) {
                    beam=starts;
                    search(guided, SearchPass{startDepth, row.focus, rowUntil}.forQualityGoal().withLimits(options.steps, 128));
                }
            }
            if (!met() && !timedOut && !cancel.load(std::memory_order_relaxed) && Clock::now()<deadline) {
                const auto now=Clock::now();
                const auto linkUntil=guideHearts ? now+(deadline-now)*2/3 : deadline;
                Context linkGuided=context;
                for (unsigned g=0;g<context.goals.count;++g) {
                    const auto &goal=context.goals.items[g];
                    if (goal.kind==PHOrbGoalMatch && goal.length>=context.width && goal.length>=8 && goal.count==1)
                        linkGuided.longMatchColors[g]=context.matchSupplyColors[g];
                }
                beam=starts;
                search(linkGuided, SearchPass{startDepth, primaryFocus, linkUntil}.withLimits(options.steps, options.beam));
            }
        }
        while (!saved.empty() && (!met() || improveFours() || (comboSearch && best.score.result.firstWaveCombos < comboUpper)) &&
               !timedOut && !cancel.load(std::memory_order_relaxed)) {
            auto frontier = std::move(saved.back()); saved.pop_back();
            const auto now = Clock::now();
            const auto frontierDeadline = comboOnlyDiversity && !found ? deadline : primarySearchDeadline;
            if (now >= frontierDeadline) {
                if (!comboOnlyDiversity) timedOut = true;
                break;
            }
            const auto passDeadline = saved.empty() ? frontierDeadline : now + (frontierDeadline - now) / 2;
            beam = std::move(frontier.nodes); ++backtracks;
            Context revisit = context;
            PHOrbGoalSet qualityGoals{}; unsigned qualityFocus = PHOrbMaxGoals;
            const bool qualityGoal = improveFours() && FixedFourQualityGoal(context,
                best.score.result.firstWaveFours,fourUpper,qualityGoals,qualityFocus);
            if (qualityGoal) revisit = MakeDerivedContext(board,context,qualityGoals,true,options.fishCell,options.fishColor);
            revisit.colorGuidance = context.colorRecovery || context.fixedColorGuidance;
            revisit.repairDiversity = ordinary && !options.fixedBoard.unmatchableRecoveryColors;
            revisit.cursorGuidance = cursorRecovery;
            revisit.thornColorGuidance = thornRecovery && !(repairThornStarts && saved.empty());
            if (ordinaryShapeRecovery) {
                revisit.alternateShapeHints = true;
                // Saved frontiers already provide a different starting beam;
                // revisit their incomplete layouts with hole-focused scoring.
                revisit.shapeHoleWeight = 4;
            }
            // One revisit favors balanced colour progress, the other the
            // remaining bottleneck; neither repeats the completed baseline.
            if (revisit.colorGuidance && saved.empty()) revisit.colorFocus = uint8_t(colorFocus(revisit));
            // Keep a phase-specific alternative when the whole-board
            // recovery used stable templates. Do not add passes or time.
            if (stableShapeRecovery && saved.empty()) {
                revisit.stableHints = false;
                revisit.alternateShapeHints = true;
            }
            search(revisit, SearchPass{frontier.depth, qualityGoal ? qualityFocus : found ? best.score.focus : 0,
                passDeadline}.forQualityGoal(qualityGoal).withStrictDeadline(comboOnlyDiversity));
        }
        if (comboOnlyDiversity && retain && options.recoveryPasses && options.beam >= 4 && found && !met() &&
            !timedOut && !cancel.load(std::memory_order_relaxed) && Clock::now() < deadline) {
            Context alternate = context;
            alternate.comboDiversity = true;
            beam = starts;
            const unsigned evaluatedBefore = evaluated;
            const uint32_t roundsBefore = selection.diagnostics.rounds;
            ++comboDiversityPasses;
            search(alternate, SearchPass{startDepth, primaryFocus, deadline}
                .withLimits(options.steps, options.beam).withStrictDeadline());
            comboDiversityCandidates = evaluated - evaluatedBefore;
            comboDiversityRounds = selection.diagnostics.rounds - roundsBefore;
        }
        // Keep every earlier opportunity and result. Only an unsuccessful
        // ordinary, thorn-free square search may spend its remaining deadline
        // on at most two complementary full-depth beams. No extra wall budget.
        if (!met() && ordinaryShapeRecovery && options.recoveryPasses && !thornCells && !timedOut) {
            unsigned squareGoal = PHOrbMaxGoals;
            unsigned missingSquares = 0;
            for (unsigned g = 0; g < options.goals.count; ++g) {
                const auto &goal = options.goals.items[g];
                const unsigned hits = found ? best.score.result.goalHits[g] : 0;
                if (goal.kind == PHOrbGoalSquare && goal.count > hits && goal.count-hits > missingSquares) {
                    squareGoal = g; missingSquares = goal.count-hits;
                }
            }
            // Preserve the established alternative-layout opportunity when a
            // square is already present but a companion goal is still missing.
            if (squareGoal == PHOrbMaxGoals) for (unsigned g = 0; g < options.goals.count; ++g)
                if (options.goals.items[g].kind == PHOrbGoalSquare) { squareGoal = g; break; }
            for (unsigned pass = 0; pass < 2 && squareGoal < PHOrbMaxGoals && !met() && !timedOut &&
                    !cancel.load(std::memory_order_relaxed); ++pass) {
                const auto now = Clock::now();
                if (now >= deadline) break;
                Context attempt = context; attempt.alternateShapeHints = true;
                attempt.squareUniqueSupply = pass == 0;
                attempt.shapeHoleWeight = pass ? 8 : 4; attempt.shapeDistanceWeight = pass ? 1 : 2;
                // The second pass temporarily tolerates bordering donors;
                // they can be moved away later. The actual removed group
                // must still be an isolated nine-cell square in evaluation.
                attempt.borderRepairWeight = pass ? 0 : 1;
                beam = starts; ++squarePasses;
                search(attempt, SearchPass{startDepth, squareGoal, now + (deadline - now) / (2 - pass)});
            }
        }
        if (improveHeartRoute() && !timedOut && !cancel.load(std::memory_order_relaxed) && Clock::now()<deadline) {
            // The guide changes only beam ordering. Each candidate competes
            // for best with the original goals, hazards and exact release rank.
            // A new start can still work when the retained drag is at its cap.
            Context guided=context; guided.guideHeartMatch=true;
            const auto now=Clock::now();
            const auto until=attackAlternatives && !missingHeartGroup(best.score.result) ?
                now+(deadline-now)/(context.activity.preferHeartRecovery ? 4 : 2) : deadline;
            const Node &seed=heartSeed && best.length-1u>options.steps*3/4 ? *heartSeed : best;
            if (seed.length<=options.steps) {
                const unsigned depth=seed.length-1;
                beam.assign(1,seed); ++heartGuidePasses;
                search(guided, SearchPass{depth, primaryFocus, now + (until - now) / 2});
            }
            if (improveHeartRoute() && !timedOut && !cancel.load(std::memory_order_relaxed) && Clock::now()<until) {
                // Two separated triples may need a different starting orb to
                // keep the leader group while assembling a four. Search both
                // clauses from every legal start in the remaining heart share.
                // A long row can split three hearts across opposite sides of
                // the board. Rebuild that row and the heart line together
                // from every legal start, using the remaining heart pass.
                PHOrbGoalSet paired{};
                AttackAlternative four;
                if (context.activity.preferHeartThree && context.activity.preferLongMatchAttack && missingHeartGroup(best.score.result) &&
                    LongRowWithHearts(context,best.score.result,paired)) {
                    auto joint=MakeDerivedContext(board,context,paired);
                    // Reach distant triples early with the heart-distance hint.
                    // Use the remaining time for layouts the narrow beam pruned.
                    joint.guideHeartMatch=true;
                    beam=starts; ++heartGuidePasses;
                    search(joint, SearchPass{startDepth, primaryFocus, until}.forQualityGoal().withLimits(options.steps, 64));
                    if (!timedOut && !cancel.load(std::memory_order_relaxed) && Clock::now()<until) {
                        joint.guideHeartMatch=false;
                        beam=starts; ++heartGuidePasses;
                        search(joint, SearchPass{startDepth, primaryFocus, until}.forQualityGoal());
                    }
                } else if (context.activity.preferHeartFour && missingHeartGroup(best.score.result) &&
                    AttackAlternativeGoals(context,{PHOrbGoalFour,32,1,0},four)) {
                    four.goals.firstWaveHearts=true;
                    auto joint=MakeDerivedContext(board,context,four.goals);
                    const bool allowHeartStarts=best.score.result.heartMatches<2;
                    if (InspectInventory(best.cells,joint).issue.kind==PHOrbInventoryKind::None && Clock::now()<until) {
                        const auto jointNow=Clock::now();
                        const auto jointUntil=allowHeartStarts ? jointNow+(until-jointNow)/2 : until;
                        beam=starts; ++heartGuidePasses;
                        const unsigned focus=allowHeartStarts ? unsigned(PHOrbMaxGoals) : four.focus;
                        search(joint, SearchPass{startDepth, focus, jointUntil}.forQualityGoal().withLimits(options.steps, 128));
                        if (missingHeartGroup(best.score.result) && !timedOut && !cancel.load(std::memory_order_relaxed) && Clock::now()<until) {
                            joint.guideHeartMatch=true;
                            beam=starts; ++heartGuidePasses;
                            search(joint, SearchPass{startDepth, unsigned(PHOrbMaxGoals), until}.forQualityGoal().withLimits(options.steps, 128));
                        }
                    }
                    if (allowHeartStarts && missingHeartGroup(best.score.result) && !timedOut && !cancel.load(std::memory_order_relaxed) &&
                        Clock::now()<until) {
                        // Carrying a heart can still bridge a distant pair when
                        // the narrower joint search misses.
                        beam.clear();
                        std::copy_if(starts.begin(), starts.end(), std::back_inserter(beam), [](const Node &node) {
                            return node.cells[node.path[0]] == 5;
                        });
                        if (beam.empty()) beam=starts;
                        ++heartGuidePasses;
                        search(guided, SearchPass{startDepth, primaryFocus, until});
                    }
                } else {
                    // Carrying a heart can bridge a distant pair in one drag.
                    // Keep a fixed non-heart start when that is the only choice.
                    beam.clear();
                    std::copy_if(starts.begin(), starts.end(), std::back_inserter(beam), [](const Node &node) {
                        return node.cells[node.path[0]] == 5;
                    });
                    if (beam.empty()) beam=starts;
                    ++heartGuidePasses;
                    search(guided, SearchPass{startDepth, primaryFocus, until});
                }
            }
        }
        // Preserve the established recovery-four opportunity, while reserving
        // half of its remainder for native member alternatives when available.
        // A heuristic-only recovery keeps its previous full share.
        if (attackAlternatives && met() && !timedOut && !attackTargetsPrepared &&
            !cancel.load(std::memory_order_relaxed)) {
            attackTargets=AttackAlternatives(board,context,best,cancel,deadline,&evaluationCache.calls);
            attackTargetsPrepared=true;
        }
        const auto fourSearchStart=Clock::now();
        const auto fourSearchDeadline=!attackTargets.empty() ? fourSearchStart+(deadline-fourSearchStart)/2 : deadline;
        // Once recovery is executable, guide the beam toward a missing effective
        // four. Only the original goals, healing and attack order can change best.
        if (met() && missingRecoveryFour(best.score.result)) {
            for (unsigned i = 0; i < targetCount; ++i) {
                const auto &target = targets[i];
                const auto now = Clock::now();
                if (now >= fourSearchDeadline || timedOut || cancel.load(std::memory_order_relaxed)) break;
                if (best.score.result.attackFourColors & (1u << target.color)) continue;
                const auto remaining = std::count_if(targets.begin() + i, targets.begin() + targetCount, [&](const FourTarget &t) {
                    return !(best.score.result.attackFourColors & (1u << t.color));
                });
                const auto until = now + (fourSearchDeadline - now) / remaining;
                const auto guided = MakeDerivedContext(board, context, target.goals);
                // Try extending the actual retained drag, then allow a different
                // start. Both searches use the same per-colour share and step cap.
                if (best.length <= options.steps && Clock::now() < until) {
                    const unsigned depth = best.length - 1;
                    beam.assign(1, best);
                    search(guided, SearchPass{depth, target.focus, now + (until - now) / 2}.forQualityGoal());
                }
                if (!(best.score.result.attackFourColors & (1u << target.color)) && Clock::now() < until &&
                    !timedOut && !cancel.load(std::memory_order_relaxed)) {
                    beam = starts;
                    search(guided, SearchPass{startDepth, target.focus, until}.forQualityGoal());
                }
            }
        }
        if (attackAlternatives && met() && !timedOut && !cancel.load(std::memory_order_relaxed)) {
            if (!attackTargetsPrepared) attackTargets=AttackAlternatives(board,context,best,cancel,deadline,&evaluationCache.calls);
            // The earlier link rescue counts toward the same four directions.
            const unsigned remaining = PHOrbAttackDirectionLimit - attackDirectionCount;
            if (attackTargets.size() > remaining) attackTargets.resize(remaining);
            unsigned stalledDirections = 0;
            bool pastOneStallStop = false;
            for (unsigned i=0;i<attackTargets.size();++i) {
                const auto now=Clock::now();
                if (now>=deadline || timedOut || cancel.load(std::memory_order_relaxed)) break;
                const auto &target=attackTargets[i];
                const unsigned shares=unsigned(attackTargets.size()-i);
                // When healing or Combo ranks ahead of output, let its
                // direction use the remaining time. Shapes can still use
                // any time left after this direction and its two revisits.
                const auto until=target.comboRefinement && (context.activity.preferHeartRecovery || preferExactCombo) ? deadline :
                    target.comboRefinement && shares>1 ? now+(deadline-now)*3/4 :
                    target.longMatchShape && i==0 && shares>2 ? now+(deadline-now)/2 : now+(deadline-now)/shares;
                auto targetGoals=target.goals;
                if (context.activity.preferFirstWaveCombos && !context.activity.preferLongMatchAttack &&
                    !target.comboRefinement && best.score.result.firstWaveCombos>targetGoals.minimumFirstWaveCombos) {
                    targetGoals.minimumFirstWaveCombos=uint8_t(best.score.result.firstWaveCombos);
                    if (InspectInventory(best.cells,MakeDerivedContext(board,context,targetGoals,false)).issue.kind!=PHOrbInventoryKind::None)
                        continue;
                }
                const auto guided=MakeDerivedContext(board,context,targetGoals);
                // Context setup and the retained-route check consume this
                // direction's share too; an expired share starts no beam.
                if (cancel.load(std::memory_order_relaxed) || Clock::now()>=until) continue;
                ++evaluationCache.calls;
                if (Evaluate(best.cells,guided).result.goalsMet && unsigned(best.length-1)<=target.stepLimit) continue;
                const auto directionStart = Clock::now();
                if (cancel.load(std::memory_order_relaxed) || directionStart >= until) continue;
                const bool canStop = CanSkipAttackDirections(options, best, attackTargets, i);
                if (stalledDirections >= 2 && canStop) {
                    attackAlternativesStoppedEarly = true;
                    break;
                }
                const unsigned before=evaluated;
                const Node retained=best;
                auto &direction = attackDirections[attackDirectionCount++];
                direction.goal = targetGoals.items[target.focus];
                // Mark the entire suffix that a one-stall policy would have lost,
                // even if a later improvement resets the real stall counter.
                pastOneStallStop |= canStop && stalledDirections > 0;
                direction.pastOneStallStop = pastOneStallStop;
                // An already connected long group is often closer to a row or
                // square than a fresh start. Spend at most half this existing
                // direction's share extending its actual legal drag, then try
                // the original starts. Neither path gets a new deadline/cap.
                if (target.longMatchShape && retained.length<=std::min(options.steps,target.stepLimit)) {
                    const auto seedStart=Clock::now();
                    const unsigned seedDivisor=retained.length-1u>options.steps*3/4 ? 4u : 2u;
                    beam.assign(1,retained);
                    search(guided, SearchPass{retained.length - 1u, target.focus, seedStart + (until - seedStart) / seedDivisor}
                        .forQualityGoal().withLimits(target.stepLimit));
                }
                if (!timedOut && !cancel.load(std::memory_order_relaxed) && Clock::now()<until) {
                    const bool comboFrontiers=target.comboRefinement && backtracks<options.backtrackLimit;
                    if (target.comboRefinement) saved.clear();
                    const unsigned searchFocus=target.comboRefinement &&
                        (context.activity.preferHeartRecovery || (context.activity.preferHeartFour && target.goals.firstWaveHearts)) ?
                        unsigned(PHOrbMaxGoals) : target.focus;
                    // For split hearts, reach the middle checkpoint early so
                    // the wider revisits can finish a second triple and Combo.
                    const bool splitHearts=comboFrontiers && context.activity.preferHeartRecovery &&
                        target.goals.firstWaveHearts && availableHearts>=6;
                    const unsigned refinementBeam=preferExactCombo || splitHearts ? 64u : 256u;
                    // canStop requires a safe, complete route with maximal healing
                    // credit and no outstanding priority. Without timed awakenings,
                    // a strictly lower baseline loses even if all original goals hit.
                    // Equal output still needs the original goals and tie-breaks.
                    const auto &value = retained.score.result;
                    const bool boundOutput = canStop && context.variants > 1 && value.attackBaselineKnown &&
                        !value.masterAwakenings && value.attackBaseline > 0;
                    const auto freshStart=Clock::now();
                    beam=starts;
                    search(guided, SearchPass{startDepth, searchFocus, comboFrontiers ? freshStart + (until - freshStart) * 2 / 3 : until}
                        .withFrontiers(comboFrontiers).forQualityGoal()
                        .withLimits(target.stepLimit, target.comboRefinement ? refinementBeam : options.beam),
                        boundOutput ? &direction : nullptr);
                    // The optional combined Combo/heart goal can need a
                    // temporarily weaker layout even though the original
                    // leader route is already legal. Revisit discarded beams
                    // within this share and the existing total backtrack cap.
                    while (comboFrontiers && !saved.empty() && !timedOut && !cancel.load(std::memory_order_relaxed)) {
                        const auto revisitStart=Clock::now(); if (revisitStart>=until) break;
                        auto frontier=std::move(saved.back()); saved.pop_back();
                        Context revisit=guided; revisit.colorGuidance=guided.colorRecovery || guided.fixedColorGuidance;
                        const unsigned revisitFocus=Evaluate(best.cells,revisit).focus; ++evaluationCache.calls;
                        const auto revisitUntil=revisitStart+(until-revisitStart)/(saved.size()+1);
                        beam=std::move(frontier.nodes); ++backtracks;
                        search(revisit, SearchPass{frontier.depth, revisitFocus, revisitUntil}
                            .forQualityGoal().withLimits(target.stepLimit, 256));
                    }
                }
                direction.elapsedMicros = uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - directionStart).count());
                direction.candidates = evaluated - before;
                direction.improved = betterRoute(best, retained);
                if (direction.improved) stalledDirections = 0;
                else if (direction.candidates) ++stalledDirections;
            }
        }
        // A feasible link/Combo route can crowd out incomplete, stronger row
        // layouts. Keep that route and use only the remaining original time
        // for at most two missing attack-color rows. Extra goals guide the
        // beam; released candidates still use the original goals and ranking.
        if (met() && context.activity.firstWaveOnly && !context.activity.comboPriority &&
            !context.activity.preparation && context.variants == 1 && options.recoveryPasses &&
            context.goals.count < PHOrbMaxGoals) {
            // Choose candidates up front so the first color cannot consume
            // the time reserved for the second; each pass gets an equal share
            // of what remains (a pass that finishes early leaves its time).
            unsigned rowColors[2], rowCount = 0;
            Inventory comboCounts{};
            for (unsigned cell = 0; cell < size; ++cell)
                if (!(context.unmatchable & (1u << initial[cell]))) ++comboCounts[initial[cell]];
            for (unsigned color = 0; color < 6 && rowCount < 2; ++color)
                if (context.activity.attackWeights[color] && context.activity.attackRowPercent[color] &&
                    (context.activity.colors & (1u << color)) && comboCounts[color] >= board.width &&
                    !best.score.result.rowGroups[color]) rowColors[rowCount++] = color;
            for (unsigned i = 0; i < rowCount; ++i) {
                const unsigned color = rowColors[i];
                const auto now = Clock::now();
                if (timedOut || cancel.load(std::memory_order_relaxed) || now >= deadline) break;
                // An earlier row pass may already have produced this row.
                if (best.score.result.rowGroups[color]) continue;
                const auto passDeadline = now + (deadline - now) / (rowCount - i);
                PHOrbGoalSet goals = context.goals;
                goals.items[goals.count++] = {PHOrbGoalRow,uint8_t(1u << color),1,0};
                auto activity = context.activity; activity.comboPriority = true;
                const Context rows = MakeContext(board,goals,true,options.allowPoisonWithHeartFour,options.diagonal,activity);
                beam = starts;
                search(rows, SearchPass{startDepth, goals.count - 1u, passDeadline}.forActivityRows());
            }
        }
        // Permitting survivable thorn contacts changes beam competition even
        // if the final best path has no damage: temporary complete shapes can
        // crowd out contact-free paths with better eventual combos. Explore
        // that subspace separately using only the original remaining budget.
        // Keep the selected final ordering and the unchanged survival gates.
        // Skip the duplicate pass if blocked or unaffordable thorns never
        // admitted a contact candidate into any of the preceding beams.
        if (!(firstSolution && met()) && hadContactCandidates && !starts.front().thornContacts && !timedOut && !cancel.load(std::memory_order_relaxed) && Clock::now() < deadline) {
            beam = starts;
            search(context, SearchPass{startDepth, PHOrbMaxGoals, deadline}.withoutContacts());
        }
        if (cancel.load(std::memory_order_relaxed)) return PHOrbSolveStatus::Cancelled;
        if (!found) return PHOrbSolveStatus::NoRoute;
        // Use only the original remaining budget. An interrupted cleanup
        // leaves the searched route intact; cancellation still publishes none.
        if (!attackPrefix && SimplifyIdentityCycles(board,options,context,cancel,deadline,best)) recordSolution();
        if (cancel.load(std::memory_order_relaxed)) return PHOrbSolveStatus::Cancelled;
        route.count = best.length;
        route.diagonal = options.diagonal;
        route.fishing = best.fished;
        route.fishCell = best.fished ? uint8_t(options.fishCell) : 0;
        route.fishColor = best.fished ? uint8_t(options.fishColor) : 0;
        std::copy(best.path.begin(), best.path.begin() + best.length, route.cells);
        route.combos = best.score.result.combos; route.erased = best.score.result.erased;
        route.firstWaveCombos = best.score.result.firstWaveCombos;
        route.comboDiversityPasses = uint8_t(comboDiversityPasses);
        route.comboDiversityCandidates = comboDiversityCandidates;
        route.comboDiversityRounds = comboDiversityRounds;
        route.goalCount = options.goals.count; route.matchedGoals = best.score.result.matchedGoals;
        route.goalsMet = best.score.result.goalsMet;
        route.hazardsSafe = best.score.result.hazardsSafe;
        route.poisonErased = best.score.result.poisonErased; route.unmatchedBombs = best.score.result.unmatchedBombs;
        route.mortalPoisonErased = best.score.result.mortalPoisonErased;
        route.thornDamage = best.thornDamage; route.thornContacts = best.thornContacts;
        route.heartFours = best.score.result.heartFours;
        route.heartMatches = best.score.result.heartMatches;
        std::copy(std::begin(best.score.result.goalHits), std::end(best.score.result.goalHits), route.goalHits);
        const auto finished = Clock::now();
        route.evaluated = evaluated; route.deadlineReached = timedOut || finished >= deadline;
        route.evaluationCalls = evaluationCache.calls; route.evaluationCacheHits = evaluationCache.hits;
        route.elapsedMS = uint32_t(std::chrono::duration_cast<std::chrono::milliseconds>(finished - start).count());
        route.searchPasses = uint8_t(passes); route.backtracks = uint8_t(backtracks); route.exploredDepth = uint8_t(exploredDepth);
        route.squareRecoveryPasses = uint8_t(squarePasses);
        route.cascadeRecoveryPasses = uint8_t(cascadePasses);
        route.attackAlternativePasses = uint8_t(attackDirectionCount);
        for (unsigned i = 0; i < attackDirectionCount; ++i) {
            const auto &direction = attackDirections[i];
            route.attackDirections[i] = direction;
            route.attackAlternativeCandidates += direction.candidates;
            route.attackAlternativeImprovements += direction.improved;
            route.attackAlternativeMicros += direction.elapsedMicros;
        }
        route.firstSolutionMicros = firstSolutionMicros.value_or(0);
        route.lastImprovementMicros = lastImprovementMicros;
        route.attackAlternativesStoppedEarly = attackAlternativesStoppedEarly;
        route.heartThreeGuidePasses=context.activity.preferHeartThree ? uint8_t(heartGuidePasses) : 0;
        route.heartFourGuidePasses=context.activity.preferHeartFour ? uint8_t(heartGuidePasses) : 0;
        route.heartRecoveryGuidePasses=context.activity.preferHeartRecovery ? uint8_t(heartGuidePasses) : 0;
        route.sixFourRepairPasses = uint8_t(sixFourRepairPasses);
        route.sixFourRepairCandidates = sixFourRepairCandidates;
        route.sixFourGuidePasses = uint8_t(sixFourGuidePasses);
        route.sixFourGuideCandidates = sixFourGuideCandidates;
        route.beamSelection = selection.diagnostics;
        // A worker may score the same move as a different partition, normalize
        // a now-inferior candidate, or finish after an earlier first solution.
        // Keep the existing candidate accounting and report the extra work too.
        for (const auto &cache : workerCaches) {
            expansion.extraEvaluationCalls += cache.calls;
            expansion.extraCacheHits += cache.hits;
        }
        expansion.extraEvaluationCalls -= creditedWorkerCalls;
        expansion.extraCacheHits -= creditedWorkerHits;
        route.beamExpansion = expansion;
        route.fiveGroupGuide = fiveGroups;
        route.spinnerGuide = spinnerGuide;
        PHOrbBoard replay{};
        const bool replayed = PHOrbReplay(&board, &route, route.count - 1, &replay);
        // A route that never entered keeps the board colour in the spinner.
        // The search's copy holds fishColor there; evaluation reads phases.
        if (replayed && fishBit && !best.fished) replay.types[options.fishCell] = uint8_t(options.fishColor);
        if (!replayed || std::memcmp(replay.types, best.cells.data(), size)) {
            route = {}; return PHOrbSolveStatus::Failed;
        }
        if (!route.hazardsSafe) return PHOrbSolveStatus::Unsafe;
        return route.goalsMet ? PHOrbSolveStatus::Solved : PHOrbSolveStatus::GoalsUnmet;
    } catch (...) { route = {}; return PHOrbSolveStatus::Failed; }
}

PHOrbSolveStatus PHOrbSolve(const PHOrbBoard &board, PHOrbSolveOptions options,
    const std::atomic_bool &cancel, PHOrbRoute &route) noexcept {
    return Solve(board,options,cancel,route,nullptr);
}

PHOrbSolveStatus PHOrbSolveFixedAttackSuffix(const PHOrbBoard &board, PHOrbSolveOptions options,
    const PHOrbRoute &prefix, const std::atomic_bool &cancel, PHOrbRoute &route) noexcept {
    return Solve(board,options,cancel,route,&prefix);
}

bool PHOrbAddsOrdinaryAttackCombo(const PHOrbBoard &board, const PHOrbRoute &baseline,
    const PHOrbRoute &candidate) noexcept {
    if (!PHOrbBoardValid(&board) || candidate.count < 2 || candidate.count > baseline.count ||
        candidate.diagonal != baseline.diagonal || baseline.fishing || candidate.fishing ||
        baseline.fishingExchangeCount || candidate.fishingExchangeCount) return false;
    try {
        const unsigned size = board.width * board.height;
        PHOrbBoard indexed = board, before{}, after{};
        for (unsigned cell = 0; cell < size; ++cell) indexed.tokens[cell] = cell;
        if (!PHOrbReplay(&indexed,&baseline,baseline.count-1,&before) ||
            !PHOrbReplay(&indexed,&candidate,candidate.count-1,&after)) return false;
        const auto context = MakeContext(board,{},false);
        struct Group {
            unsigned color;
            Bits tokens, shape;
            bool operator==(const Group &other) const {
                return color == other.color && tokens == other.tokens && shape == other.shape;
            }
        };
        struct Wave {
            std::vector<Group> groups;
            unsigned poisonErased, mortalPoisonErased;
        };
        const auto groupsForPhase = [&](const PHOrbBoard &layout, unsigned phase) {
            Cells colors{};
            for (unsigned cell = 0; cell < size; ++cell) {
                colors[cell] = (context.dynamicSpinners & (Bits(1) << cell)) ? context.spinnerStates[phase][cell] : layout.types[cell];
            }
            FirstWaveGroups removed{};
            const auto score = EvaluateStatic(colors, context, {&removed}).result;
            Wave wave{{}, score.poisonErased, score.mortalPoisonErased};
            wave.groups.reserve(score.firstWaveCombos);
            for (unsigned index = 0; index < score.firstWaveCombos; ++index) {
                const Bits group = removed[index];
                const unsigned first = unsigned(__builtin_ctzll(group));
                unsigned left = first % board.width;
                Bits members = 0;
                for (Bits rest = group; rest; rest &= rest - 1) {
                    const unsigned cell = unsigned(__builtin_ctzll(rest));
                    members |= Bits(1) << layout.tokens[cell];
                    left = std::min(left, cell % board.width);
                }
                const unsigned origin = first - first % board.width + left;
                wave.groups.push_back({colors[first], members, group >> origin});
            }
            return wave;
        };
        for (unsigned phase = 0; phase < context.variants; ++phase) {
            const auto previous = groupsForPhase(before, phase);
            auto next = groupsForPhase(after, phase);
            if (previous.groups.empty() || next.groups.size() <= previous.groups.size() ||
                next.poisonErased > previous.poisonErased || next.mortalPoisonErased > previous.mortalPoisonErased) return false;
            for (const auto &group : previous.groups) {
                const auto match = std::find(next.groups.begin(), next.groups.end(), group);
                if (match == next.groups.end()) return false;
                next.groups.erase(match);
            }
            if (std::any_of(next.groups.begin(), next.groups.end(), [](const Group &group) { return group.color >= PHOrbBasicTypes; })) return false;
        }
        return true;
    } catch (...) { return false; }
}

#include "PHOrbTimedFishing.inc"
#include "PHOrbAssistFishing.inc"
#include "PHOrbHazardFishing.inc"
#include "PHOrbMonochromeTemplate.inc"
#ifdef PH_ORB_RUST_SHADOW
#include "PHOrbRustSimulation.inc"
#endif
