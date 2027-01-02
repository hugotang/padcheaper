// Shared bounded multi-take planning. Legacy assist entry points remain
// restricted to their original input contract; native submission is separate.
#include "PHOrbMultiFishing.h"
#include "PHOrbMonochromeTemplate.h"
#include "PHOrbFishingTiming.h"
namespace {
using AssistCounts = std::array<uint8_t, PHOrbBasicTypes>;
#include "PHOrbFishingSeparators.inc"
bool MultiFishingBoardValid(const PHOrbBoard &board, int fish, bool allowThornFishing = false) {
    if (!PHOrbBoardValid(&board) || fish < 0 || unsigned(fish) >= unsigned(board.width) * board.height ||
        !(board.spinnerMask & (Bits(1) << fish)) || (board.spinnerColors & ~63u) ||
        PHOrbSpinnerVariants(&board) < 2 || (board.tapeMask & (Bits(1) << fish))) return false;
    for (unsigned i = 0; i < board.width * board.height; ++i)
        if ((board.flags[i] & PHOrbFlagLocked) || (!allowThornFishing && (board.flags[i] & PHOrbFlagThorn))) return false;
    return true;
}
bool MultiFishingInputValid(const PHOrbBoard &board, const PHOrbSolveOptions &options,
    const PHOrbAssistRecoveryState *recovery, unsigned limit) {
    if (!MultiFishingBoardValid(board,options.fishCell,options.allowThornFishing) || !PHOrbGoalsValid(&options.goals) ||
        !TimedFishingActivitySupported(options.activity) || (!FixedBoardValid(board,options.fixedBoard) || options.fixedBoard.unmatchableRecoveryColors) || limit > PHOrbAssistFishingMaxExchanges ||
        (board.minErase && board.minErase != 3) || board.minMatch > 5) return false;
    if (!recovery) return true;
    if (!recovery->valid || !recovery->turns || (recovery->dungeonFlags & 8u)) return false;
    for (unsigned c = 0; c < 5; ++c)
        if (recovery->perColor[c] && (!recovery->providers[c] || (recovery->providers[c] & ~63u))) return false;
    return true;
}

// The selected spinner may acquire any phase after an exchange. Other
// spinners were never touched, so their relative phases stay correlated.
// Enumerate at most 6 independent target colors x 6 shared untouched phases.
// The working context is local to one search/evaluation and restored on exit.
Score MultiFishingScore(const Cells &cells, Context &context, unsigned fish, unsigned table) {
    if (context.dynamicSpinners == (Bits(1) << fish)) return Evaluate(cells,context);
    uint8_t saved[PHOrbTypes]{};
    for (unsigned p = 0; p < context.variants; ++p) saved[p] = context.spinnerStates[p][fish];
    Score worst; bool first = true;
    for (unsigned color = 0; color < PHOrbBasicTypes; ++color) if (table & (1u << color)) {
        for (unsigned p = 0; p < context.variants; ++p) context.spinnerStates[p][fish] = uint8_t(color);
        Score value = Evaluate(cells,context);
        if (first) { worst = value; first = false; continue; }
        MergePhaseEvaluation(worst.result,value.result,context);
        for (unsigned g = 0; g < context.goals.count; ++g)
            if (value.goalProgress[g] < worst.goalProgress[g]) {
                worst.goalProgress[g] = value.goalProgress[g]; worst.layouts[g] = value.layouts[g];
            }
        worst.fixedProgress = std::min(worst.fixedProgress,value.fixedProgress);
        worst.jointPenalty = std::max(worst.jointPenalty,value.jointPenalty);
        worst.potential = std::min(worst.potential,value.potential);
        worst.matchedColors &= value.matchedColors;
    }
    for (unsigned p = 0; p < context.variants; ++p) context.spinnerStates[p][fish] = saved[p];
    FinishProgress(worst,context);
    return worst;
}

unsigned MultiMinimumSpinnerSupply(const PHOrbBoard &board, unsigned fish, unsigned color) {
    unsigned minimum = PHOrbMaxCells;
    for (unsigned p = 0; p < PHOrbSpinnerVariants(&board); ++p) {
        unsigned count = 0;
        for (unsigned i = 0; i < board.width * board.height; ++i)
            if (i != fish && (board.spinnerMask & (Bits(1) << i)))
                count += PHOrbSpinnerType(&board,i,p) == color;
        minimum = std::min(minimum,count);
    }
    return minimum;
}
bool AssistFishingInputValid(const PHOrbBoard &board, const PHOrbSolveOptions &options,
    const PHOrbAssistRecoveryState &recovery, unsigned limit) {
    if (!TimedFishingBoardValid(board, options.fishCell) || !PHOrbGoalsValid(&options.goals) ||
        !TimedFishingActivitySupported(options.activity) || (!FixedBoardValid(board,options.fixedBoard) || options.fixedBoard.unmatchableRecoveryColors) || limit > PHOrbAssistFishingMaxExchanges ||
        !recovery.valid || !recovery.turns || (recovery.dungeonFlags & 8u) ||
        (board.minErase && board.minErase != 3) || board.minMatch > 5) return false;
    for (unsigned c = 0; c < 5; ++c)
        if (recovery.perColor[c] && (!recovery.providers[c] || (recovery.providers[c] & ~63u))) return false;
    return true;
}
unsigned AssistExistingL(const PHOrbGoalSet &goals, unsigned color) {
    for (unsigned g = 0; g < goals.count; ++g)
        if (goals.items[g].kind == PHOrbGoalL && goals.items[g].colors == (1u << color)) return goals.items[g].count;
    return 0;
}
class MultiFishingScoring {
    const PHOrbBoard &_board;
    const PHOrbSolveOptions &_options;
    EvaluationCache _cache{true};
    std::vector<Context> _contexts;
    size_t _active = 0;
public:
    MultiFishingScoring(const PHOrbBoard &board, const PHOrbSolveOptions &options) : _board(board), _options(options) {}
    unsigned calls() const { return _cache.calls; }
    unsigned hits() const { return _cache.hits; }
    const Context &select(const PHOrbGoalSet &goals) {
        for (_active = 0; _active < _contexts.size(); ++_active)
            if (PHOrbSameSolveGoals(_contexts[_active].goals,goals)) return _contexts[_active];
        _contexts.push_back(MakeContext(_board,goals,true,_options.allowPoisonWithHeartFour,
            _options.diagonal,{},_options.fishCell,0,_options.fixedBoard,_options.healing,_options.attack));
        return _contexts.back();
    }
    Score score(const Cells &cells) {
        return _cache.scoreFor(uint32_t(_active + 1),cells,_board.width * _board.height,[&]() {
            return MultiFishingScore(cells,_contexts[_active],unsigned(_options.fishCell),_board.spinnerColors);
        });
    }
};
unsigned FishingRequiredOrbs(const PHOrbBoard &board, const PHOrbGoalSet &goals, unsigned color) {
    return PHOrbFixedGroupDemand(&goals,color,board.height,std::max(3u,unsigned(board.minMatch))).orbs;
}

bool AssistFishingGoalsFit(const PHOrbBoard &board, const PHOrbGoalSet &goals, PHOrbFixedBoardMode mode) {
    if (mode == PHOrbFixedBoardMode::LOnly && !PHOrbCanShareSingleL(&goals)) return false;
    unsigned required = 0;
    for (unsigned c = 0; c < PHOrbBasicTypes; ++c) required += FishingRequiredOrbs(board,goals,c);
    return required < unsigned(board.width) * board.height && PHOrbGoalsValid(&goals);
}
uint64_t AssistInventoryKey(const Inventory &fixed) {
    uint64_t key = 0;
    for (unsigned c = 0; c < PHOrbBasicTypes; ++c) key |= uint64_t(fixed[c]) << (6 * c);
    return key;
}
uint32_t AssistAllocationKey(const PHOrbAssistFishingPlan &plan) {
    // Geometry packs this 28-bit key above six 6-bit orb counts. At the
    // same group count a fallback can allow a wider set of alternatives.
    uint32_t key = uint32_t(plan.extraSharedL) << 20;
    for (unsigned c = 0; c < 5; ++c) key |= uint32_t(plan.lCounts[c]) << (4 * c);
    for (unsigned g = 0; g < plan.goals.count; ++g) if (plan.goals.items[g].kind == PHOrbGoalL)
        key |= uint32_t(plan.goals.items[g].colors & 31u) << 23;
    return key;
}
std::array<unsigned,PHOrbAssistFishingMaxPlans> FishingSearchWeights(const PHOrbAssistFishingInventory &inventory) {
    std::array<unsigned,PHOrbAssistFishingMaxPlans> weights{};
    if (inventory.count > weights.size() || inventory.geometrySelectedPlans > inventory.count) return weights;
    std::fill(weights.begin(),weights.begin() + inventory.count,1u);
    const unsigned baselineCount = inventory.count - inventory.geometrySelectedPlans;
    if (baselineCount < 4) return weights;
    const uint32_t allocation = AssistAllocationKey(inventory.plans[0]);
    for (unsigned p = 1; p < baselineCount; ++p)
        if (AssistAllocationKey(inventory.plans[p]) != allocation) return weights;
    // Many donor inventories for the same L allocation must not all stop at
    // the same shallow depth. The best-ranked representative gets half of
    // its existing stage budget; every other baseline retains equal shares
    // of the other half. Cross-allocation and geometry shares stay unchanged.
    weights[0] = baselineCount - 1;
    return weights;
}
// A tick-assisted allocation may need just one take while another needs
// several. Give the cheapest allocation the same deep first search it would
// have on its own. Only spend this tier's non-geometry time, after filtering.
void PrioritizeAssistFallback(const PHOrbAssistFishingInventory &inventory, unsigned turns,
    std::array<unsigned,PHOrbAssistFishingMaxPlans> &weights) {
    unsigned eligible = 0, first = 0, cheapestCount = 0;
    bool sameAllocation = true;
    for (unsigned p = 0; p < inventory.count; ++p) {
        const auto &plan = inventory.plans[p];
        if (!weights[p] || plan.geometryExtraExchanges || plan.predictedTurns >= turns) continue;
        ++eligible;
        const auto &best = inventory.plans[first];
        if (!cheapestCount || plan.exchangeCount < best.exchangeCount) {
            first = p; cheapestCount = 1; sameAllocation = true;
        } else if (plan.exchangeCount == best.exchangeCount) {
            ++cheapestCount;
            sameAllocation &= AssistAllocationKey(plan) == AssistAllocationKey(best);
        }
    }
    if (cheapestCount >= 4 && sameAllocation) weights[first] = eligible - 1;
}
bool AssistInventoryPasses(const Inventory &fixed, const PHOrbBoard &board, const Context &context,
    unsigned fish, unsigned &upper, const PHOrbSharedL *shared = nullptr) {
    upper = PHOrbMaxCells;
    const unsigned phases = (board.spinnerMask & ~(Bits(1) << fish)) ? PHOrbSpinnerVariants(&board) : 1;
    for (unsigned p = 0; p < phases; ++p)
        for (unsigned c = 0; c < PHOrbBasicTypes; ++c) if (board.spinnerColors & (1u << c)) {
            auto phase = fixed; ++phase[c]; unsigned phaseUpper = 0;
            for (unsigned i = 0; i < board.width * board.height; ++i)
                if (i != fish && (board.spinnerMask & (Bits(1) << i))) ++phase[PHOrbSpinnerType(&board,i,p)];
            if (shared && shared->colors && !PHOrbSharedLSupplied(shared,phase.data(),&context.goals)) return false;
            if (!TimedInventoryPasses(phase,context,phaseUpper)) return false;
            upper = std::min(upper,phaseUpper);
        }
    return true;
}
// The last exit needs no return. For a single target this is exact at
// immediate re-entry. For mixed targets it can reuse a cheap target, so it
// is only a lower bound for pruning a partially ordered route.
using FishingReturnCosts = std::array<uint32_t,PHOrbBasicTypes>;
template <typename Counts>
uint32_t FishingPendingWait(const Counts &donors, const FishingReturnCosts &costs) {
    uint32_t total = 0, last = 0;
    for (unsigned c = 0; c < PHOrbBasicTypes; ++c) if (donors[c]) {
        total += donors[c] * costs[c];
        last = std::max(last,costs[c]);
    }
    return total - last;
}

// An inventory has no order yet. Its first target pays the all-phase wait,
// and the last donor has no next target. Match the other n-1 donors to n-1
// distinct takes, assuming immediate re-entry. Take and leave colors are
// disjoint, so any such pairing can be ordered before considering geometry.
uint32_t FishingInventoryWait(unsigned table, const PHOrbAssistFishingPlan &plan,
    const PHOrbTimedFishingTiming &timing) {
    const unsigned count = plan.exchangeCount;
    const auto upper = PHOrbFishingWaitUpperFrames(table,timing);
    if (count < 2 || !timing.minimumTakeCountdown || !timing.allowDonorWindow) return count * upper;
    for (unsigned take = 0; take < PHOrbBasicTypes; ++take) if (plan.take[take] == count) {
        FishingReturnCosts costs{};
        for (unsigned c = 0; c < PHOrbBasicTypes; ++c) if (plan.leave[c])
            costs[c] = PHOrbFishingReturnWaitFrames(table,c,take,1,timing);
        return upper + FishingPendingWait(plan.leave,costs);
    }
    unsigned targets[PHOrbAssistFishingMaxExchanges]{}, index = 0;
    for (unsigned color = 0; color < PHOrbBasicTypes; ++color)
        for (unsigned i = 0; i < plan.take[color]; ++i) targets[index++] = color;

    const unsigned all = (1u << count) - 1;
    std::array<uint32_t,1u << PHOrbAssistFishingMaxExchanges> cost;
    std::fill_n(cost.begin(),all + 1,UINT32_MAX);
    cost[0] = upper;
    for (unsigned donor = 0; donor < PHOrbBasicTypes; ++donor) {
        if (!plan.leave[donor]) continue;
        unsigned waits[PHOrbAssistFishingMaxExchanges]{};
        for (unsigned i = 0; i < count; ++i)
            waits[i] = PHOrbFishingReturnWaitFrames(table,donor,targets[i],1,timing);
        for (unsigned n = 0; n < plan.leave[donor]; ++n) {
            // Descending masks let this donor be skipped or used exactly once.
            for (unsigned used = all; used-- > 0;) {
                if (cost[used] == UINT32_MAX) continue;
                for (unsigned left = all ^ used; left; left &= left - 1) {
                    const unsigned target = unsigned(__builtin_ctz(left));
                    auto &next = cost[used | (1u << target)];
                    next = std::min(next,cost[used] + waits[target]);
                }
            }
        }
    }
    uint32_t best = count * upper;
    for (unsigned first = 0; first < count; ++first) best = std::min(best,cost[all ^ (1u << first)]);
    return best;
}

unsigned FishingPlanSteps(const PHOrbAssistFishingPlan &plan, const PHOrbTimedFishingTiming &timing,
    unsigned stepLimit) {
    const auto steps = PHOrbFishingStepLimitForWait(plan.exchangeCount,plan.minimumWaitFrames,timing,stepLimit);
    return steps >= 2u * plan.exchangeCount ? steps : 0;
}

size_t PrioritizeTimedFishingPlans(std::vector<PHOrbAssistFishingPlan> &plans,
    const PHOrbTimedFishingTiming *timing, unsigned stepLimit) {
    if (!timing) return plans.size();
    const auto affordable = std::stable_partition(plans.begin(),plans.end(),[&](const auto &plan) {
        return FishingPlanSteps(plan,*timing,stepLimit) != 0;
    });
    return size_t(affordable - plans.begin());
}

using FishingDistances = std::array<std::vector<unsigned>,PHOrbBasicTypes>;
FishingDistances FishingDonorDistances(const PHOrbBoard &board, const PHOrbSolveOptions &options) {
    FishingDistances distances;
    const unsigned fish = unsigned(options.fishCell), width = board.width;
    // A forced starting orb stays in hand through every donor exit.
    for (unsigned cell = 0; cell < board.width * board.height; ++cell) {
        if (cell + 1 == board.fixedStart || ((board.spinnerMask | board.tapeMask) & (Bits(1) << cell)) ||
            board.types[cell] >= PHOrbBasicTypes) continue;
        const unsigned dx = unsigned(std::abs(int(cell % width) - int(fish % width)));
        const unsigned dy = unsigned(std::abs(int(cell / width) - int(fish / width)));
        distances[board.types[cell]].push_back(options.diagonal ? std::max(dx,dy) : dx + dy);
    }
    for (auto &color : distances) std::sort(color.begin(),color.end());
    return distances;
}
unsigned FishingSupplyCost(const PHOrbAssistFishingPlan &plan, const FishingDistances &distances) {
    unsigned cost = 0;
    for (unsigned c = 0; c < PHOrbBasicTypes; ++c) for (unsigned i = 0; i < plan.leave[c]; ++i)
        cost += i < distances[c].size() ? distances[c][i] : unsigned(PHOrbMaxCells);
    return cost;
}

PHOrbAssistFishingInventory AssistInventoryPlans(const PHOrbBoard &board, const PHOrbSolveOptions &options,
    const PHOrbAssistRecoveryState &recovery, const PHOrbSharedL &shared, unsigned limit, const std::atomic_bool *cancel = nullptr,
    Clock::time_point deadline = Clock::time_point::max(), const PHOrbTimedFishingTiming *timing = nullptr,
    bool requireFullAssist = false) {
    PHOrbAssistFishingInventory out; out.valid = out.enumerationComplete = true;
    const auto interrupted = [&]() {
        out.deadlineReached |= Clock::now() >= deadline;
        if ((cancel && cancel->load(std::memory_order_relaxed)) || out.deadlineReached) {
            out.enumerationComplete = false; return true;
        }
        return false;
    };
    Inventory original{};
    for (unsigned i = 0; i < board.width * board.height; ++i)
        if (!(board.spinnerMask & (Bits(1) << i))) ++original[board.types[i]];
    for (unsigned c = 0; c < PHOrbBasicTypes; ++c) out.fixed[c] = uint8_t(original[c]);
    out.impossibleShape = uint8_t(board.minMatch > 3 ? TimedFishingContext(board,options,false).impossibleShape :
        PHOrbRowColumnConflict(&options.goals));
    if (out.impossibleShape < PHOrbMaxGoals) return out;
    unsigned existing[5]{}, capacity[5]{}; uint8_t counts[5]{};
    for (unsigned c = 0; c < 5; ++c) {
        if (!shared.namedColors[c]) continue;
        existing[c] = AssistExistingL(options.goals,c);
        // A proposed L may cover an existing length goal. Check the combined
        // demand only after adding it to the allocation.
        const unsigned reserved = PHOrbRequiredShapeOrbsForHeight(&options.goals,c,board.height) - 5 * existing[c];
        const bool eligible = recovery.perColor[c] && !(board.unmatchableColors & (1u << c));
        const unsigned possible = original[c] + MultiMinimumSpinnerSupply(board,unsigned(options.fishCell),c) +
            ((board.spinnerColors & (1u << c)) ? limit : 0);
        capacity[c] = eligible && possible >= reserved ? std::min((possible - reserved) / 5,
            (unsigned(board.width) * board.height - 1) / 5) : existing[c];
        capacity[c] = PHOrbNamedLCapacity(&shared,c,capacity[c]);
    }
    struct Allocation { PHOrbAssistFishingPlan plan; unsigned shortage = 0, groups = 0; };
    std::vector<Allocation> allocations;
    const auto addAllocation = [&](unsigned extra, unsigned target) {
        PHOrbAssistLAllocation allocation;
        if (!PHOrbAllocateAssistL(&board,&options.goals,&recovery,&shared,existing,counts,extra,target,true,&allocation)) {
            out.goalLimit |= allocation.goalLimit; return;
        }
        if (!AssistFishingGoalsFit(board,allocation.goals,options.fixedBoard.mode)) return;
        Allocation a;
        a.groups = allocation.groups;
        a.plan.goals = allocation.goals;
        a.plan.predictedTurns = allocation.predictedTurns;
        a.plan.providers = uint8_t(allocation.providers);
        a.plan.extraSharedL = uint8_t(extra);
        std::copy_n(counts,5,a.plan.lCounts);
        for (unsigned c = 0; c < PHOrbBasicTypes; ++c) {
            const unsigned shape = FishingRequiredOrbs(board,a.plan.goals,c);
            const unsigned supplied = MultiMinimumSpinnerSupply(board,unsigned(options.fishCell),c);
            const unsigned required = shape > supplied ? shape - supplied : 0;
            if (required > original[c]) {
                if (!(board.spinnerColors & (1u << c))) return;
                a.shortage += required - original[c];
            }
        }
        if (a.shortage <= limit) allocations.push_back(a);
    };
    const unsigned floor = requireFullAssist ? recovery.turns : PHOrbAssistRecoveryTargetTurns(&recovery);
    const auto allocate = [&](auto &&self, unsigned color, unsigned groups) -> void {
        if (interrupted() || groups * 5 > unsigned(board.width) * board.height - 1) return;
        if (color < 5) {
            for (unsigned n = existing[color]; n <= capacity[color]; ++n) {
                counts[color] = uint8_t(n); self(self,color + 1,groups + n);
                if (!out.enumerationComplete) return;
            }
            return;
        }
        for (unsigned extra = 0; extra <= shared.maxExtra; ++extra)
            for (unsigned target = floor; target <= recovery.turns; ++target) addAllocation(extra,target);
    };
    allocate(allocate,0,0);
    const auto full = [&](const PHOrbAssistFishingPlan &plan) { return plan.predictedTurns >= recovery.turns; };
    std::stable_sort(allocations.begin(),allocations.end(),[&](const auto &a, const auto &b) {
        if (full(a.plan) != full(b.plan)) return full(a.plan);
        if (a.shortage != b.shortage) return a.shortage < b.shortage;
        if (a.groups != b.groups) return a.groups < b.groups;
        return a.plan.predictedTurns < b.plan.predictedTurns;
    });
    std::vector<PHOrbAssistFishingPlan> feasible;
    for (size_t a = 0; a < allocations.size(); ++a) {
        if (interrupted()) break;
        const auto &allocation = allocations[a];
        auto trial = options; trial.goals = allocation.plan.goals;
        const auto context = TimedFishingContext(board,trial,false);
        unsigned required[PHOrbBasicTypes]{};
        for (unsigned c = 0; c < PHOrbBasicTypes; ++c) {
            const unsigned shape = FishingRequiredOrbs(board,trial.goals,c);
            const unsigned supplied = MultiMinimumSpinnerSupply(board,unsigned(options.fishCell),c);
            required[c] = shape > supplied ? shape - supplied : 0;
        }
        // Divide the remaining state allowance among L choices. Breadth-first
        // expansion tries fewer transfers before spending it on longer plans.
        const unsigned remainingStates = PHOrbAssistFishingMaxInventoryStates - out.visitedStates;
        if (!remainingStates) { out.stateLimitReached = true; out.enumerationComplete = false; break; }
        const unsigned allowance = std::max(1u,unsigned(remainingStates / (allocations.size() - a)));
        struct State { Inventory fixed; unsigned depth; };
        std::vector<State> pending{{original,0}};
        std::unordered_set<uint64_t> visited{AssistInventoryKey(original)};
        for (size_t cursor = 0; cursor < pending.size() && !interrupted(); ++cursor) {
            const auto state = pending[cursor]; const auto &fixed = state.fixed; const unsigned depth = state.depth;
            ++out.visitedStates;
            int deficit = -1; unsigned missing = 0;
            for (unsigned c = 0; c < PHOrbBasicTypes; ++c) if (fixed[c] < required[c]) {
                missing += required[c] - fixed[c];
                if (deficit < 0) deficit = int(c);
            }
            if (depth + missing > limit) continue;
            unsigned comboUpper = 0;
            if (deficit < 0 && AssistInventoryPasses(fixed,board,context,unsigned(options.fishCell),comboUpper,&shared)) {
                auto plan = allocation.plan; plan.exchangeCount = uint8_t(depth); plan.comboUpper = comboUpper;
                for (unsigned c = 0; c < PHOrbBasicTypes; ++c) {
                    plan.take[c] = uint8_t(fixed[c] > original[c] ? fixed[c] - original[c] : 0);
                    plan.leave[c] = uint8_t(fixed[c] < original[c] ? original[c] - fixed[c] : 0);
                }
                if (timing) plan.minimumWaitFrames = FishingInventoryWait(board.spinnerColors,plan,*timing);
                feasible.push_back(plan); continue;
            }
            if (depth == limit) continue;
            for (unsigned take = 0; take < PHOrbBasicTypes; ++take) {
                if ((deficit >= 0 && take != unsigned(deficit)) || !(board.spinnerColors & (1u << take)) ||
                    fixed[take] < original[take]) continue;
                for (unsigned leave = 0; leave < PHOrbBasicTypes; ++leave) {
                    if (take == leave || !(board.spinnerColors & (1u << leave)) ||
                        fixed[leave] <= required[leave] || fixed[leave] > original[leave]) continue;
                    auto next = fixed; --next[leave]; ++next[take];
                    const auto key = AssistInventoryKey(next);
                    if (visited.find(key) != visited.end()) continue;
                    if (pending.size() >= allowance) {
                        out.stateLimitReached = true; out.enumerationComplete = false; continue;
                    }
                    visited.insert(key); pending.push_back({next,depth + 1});
                }
            }
        }
    }
    const auto distances = FishingDonorDistances(board,options);
    std::stable_sort(feasible.begin(),feasible.end(),[&](const auto &a, const auto &b) {
        if (a.exchangeCount != b.exchangeCount) return a.exchangeCount < b.exchangeCount;
        // All hard goals already passed the inventory bound. Prefer nearby
        // distinct donors before optional Combo so taped supplies cannot crowd
        // out an easy five-take plan. Distance remains ranking, not reachability.
        const auto costA = FishingSupplyCost(a,distances), costB = FishingSupplyCost(b,distances);
        if (costA != costB) return costA < costB;
        if (a.minimumWaitFrames != b.minimumWaitFrames) return a.minimumWaitFrames < b.minimumWaitFrames;
        if (a.comboUpper != b.comboUpper) return a.comboUpper > b.comboUpper;
        return a.predictedTurns < b.predictedTurns;
    });
    out.feasiblePlans = unsigned(feasible.size());
    if (!feasible.empty()) out.minimumExchanges = feasible.front().exchangeCount;
    std::unordered_set<uint32_t> chosenAllocations; std::vector<bool> selected(feasible.size());
    // Prioritize one plan per L allocation, then distinct take colors and
    // counts. More expensive choices that cannot fit the clock must not
    // displace affordable donor variants. Keep them for diagnostics below.
    const size_t priorityCount = PrioritizeTimedFishingPlans(feasible,timing,options.steps);
    // Keep the true minimum exchange count above. A more expensive full
    // recovery still gets the first slot if the native clock permits it.
    const auto affordableEnd = feasible.begin() + priorityCount;
    const auto fallback = std::stable_partition(feasible.begin(),affordableEnd,full);
    for (size_t p = 0; p < priorityCount && out.count < PHOrbAssistFishingMaxPlans; ++p)
        if (chosenAllocations.insert(AssistAllocationKey(feasible[p])).second) {
            out.plans[out.count++] = feasible[p]; selected[p] = true;
        }
    if (feasible.size() > PHOrbAssistFishingMaxPlans) {
        for (size_t p = 0; p < priorityCount && out.count < PHOrbAssistFishingMaxPlans; ++p) {
            const auto &plan = feasible[p];
            if (std::any_of(out.plans,out.plans + out.count,[&](const auto &prior) {
                return std::equal(std::begin(plan.take),std::end(plan.take),prior.take);
            })) continue;
            out.plans[out.count++] = plan; selected[p] = true;
        }
    }
    for (size_t p = 0; p < feasible.size() && out.count < PHOrbAssistFishingMaxPlans; ++p)
        if (!selected[p]) out.plans[out.count++] = feasible[p];
    if (fallback != affordableEnd && out.count && std::all_of(out.plans,out.plans + out.count,full))
        out.plans[out.count - 1] = *fallback;
    std::stable_partition(out.plans,out.plans + out.count,full);
    out.selectionTruncated = out.count < out.feasiblePlans;
    interrupted();
    return out;
}

// Extend only the already-selected passing inventories. Baseline enumeration
// and its selected order are untouched; geometry consumes leftover slots and
// states, and never licenses a route on inventory alone.
void ExtendFishingGeometry(const PHOrbBoard &board, const PHOrbSolveOptions &options, const PHOrbSharedL &shared,
    unsigned fullTurns, unsigned limit,
    unsigned extraLimit, const std::array<unsigned,PHOrbBasicTypes> &separators,
    PHOrbAssistFishingInventory &out, const std::atomic_bool *cancel = nullptr,
    Clock::time_point deadline = Clock::time_point::max(), const PHOrbTimedFishingTiming *timing = nullptr) {
    out.geometryRequestedExtra = extraLimit;
    if (!extraLimit || !out.valid || !out.count) return;
    const unsigned baselineCount = out.count;
    Inventory original{};
    for (unsigned i = 0; i < board.width * board.height; ++i)
        if (!(board.spinnerMask & (Bits(1) << i))) ++original[board.types[i]];
    // Existing geometry-only callers still explore at most two extra takes.
    // The wider allowance is for a proven exact-shape separator shortage.
    if (!FishingSeparatorDeficit(original,board,unsigned(options.fishCell),separators))
        extraLimit = std::min(extraLimit,2u);
    out.geometryRequestedExtra = extraLimit;
    const unsigned slots = std::min(PHOrbMultiFishingMaxGeometryPlans,PHOrbAssistFishingMaxPlans - baselineCount);
    if (!slots) { out.geometrySlotLimitReached = true; return; }
    const unsigned allowance = std::min(PHOrbMultiFishingMaxGeometryStates,
        PHOrbAssistFishingMaxInventoryStates - out.visitedStates);
    if (!allowance) { out.geometryStateLimitReached = true; return; }
    const auto interrupted = [&]() {
        out.geometryDeadlineReached |= Clock::now() >= deadline;
        return out.geometryDeadlineReached || (cancel && cancel->load(std::memory_order_relaxed));
    };
    if (interrupted()) return;
    const auto fixedFor = [&](const PHOrbAssistFishingPlan &plan) {
        auto fixed = original;
        for (unsigned c = 0; c < PHOrbBasicTypes; ++c) fixed[c] = fixed[c] + plan.take[c] - plan.leave[c];
        return fixed;
    };
    const auto keyFor = [&](const PHOrbAssistFishingPlan &plan, const Inventory &fixed) {
        return AssistInventoryKey(fixed) | (uint64_t(AssistAllocationKey(plan)) << 36);
    };
    struct Extension { PHOrbAssistFishingPlan plan; Inventory fixed; unsigned seed; };
    std::vector<Extension> pending;
    std::vector<Context> contexts;
    std::vector<std::array<unsigned,PHOrbBasicTypes>> requiredBySeed;
    std::unordered_set<uint64_t> visited;
    // Every seed is inserted before its children so a baseline always wins
    // over an identical extension reached from another seed.
    for (unsigned p = 0; p < baselineCount; ++p) {
        if (interrupted()) return;
        const auto &plan = out.plans[p]; const auto fixed = fixedFor(plan);
        auto trial = options; trial.goals = plan.goals;
        contexts.push_back(TimedFishingContext(board,trial,false));
        std::array<unsigned,PHOrbBasicTypes> required{};
        for (unsigned c = 0; c < PHOrbBasicTypes; ++c) {
            const unsigned shape = FishingRequiredOrbs(board,trial.goals,c);
            const unsigned supply = MultiMinimumSpinnerSupply(board,unsigned(options.fishCell),c);
            required[c] = shape > supply ? shape - supply : 0;
        }
        requiredBySeed.push_back(required);
        visited.insert(keyFor(plan,fixed)); pending.push_back({plan,fixed,p});
    }
    std::vector<PHOrbAssistFishingPlan> feasible;
    for (size_t cursor = 0; cursor < pending.size() && !interrupted(); ++cursor) {
        const auto parent = pending[cursor];
        if (parent.plan.geometryExtraExchanges >= extraLimit || parent.plan.exchangeCount >= limit) continue;
        const auto &context = contexts[parent.seed];
        const auto &required = requiredBySeed[parent.seed];
        for (unsigned take = 0; take < PHOrbBasicTypes && !interrupted(); ++take) {
            if (!(board.spinnerColors & (1u << take)) || parent.plan.leave[take]) continue;
            for (unsigned leave = 0; leave < PHOrbBasicTypes && !interrupted(); ++leave) {
                if (take == leave || !(board.spinnerColors & (1u << leave)) || parent.plan.take[leave] ||
                    parent.fixed[leave] <= required[leave]) continue;
                auto child = parent;
                ++child.fixed[take]; --child.fixed[leave];
                ++child.plan.take[take]; ++child.plan.leave[leave];
                ++child.plan.exchangeCount; ++child.plan.geometryExtraExchanges;
                const auto key = keyFor(child.plan,child.fixed);
                if (visited.find(key) != visited.end()) continue;
                if (out.geometryVisitedStates >= allowance) { out.geometryStateLimitReached = true; continue; }
                visited.insert(key); ++out.geometryVisitedStates; ++out.visitedStates;
                unsigned comboUpper = 0;
                const unsigned deficit = FishingSeparatorDeficit(child.fixed,board,unsigned(options.fishCell),separators);
                if (!deficit && AssistInventoryPasses(child.fixed,board,context,unsigned(options.fishCell),comboUpper,&shared)) {
                    child.plan.comboUpper = comboUpper;
                    if (timing) child.plan.minimumWaitFrames = FishingInventoryWait(board.spinnerColors,child.plan,*timing);
                    feasible.push_back(child.plan);
                }
                // Keep deficient intermediate inventories only if the remaining
                // exchange allowance can still supply their missing separators.
                if (deficit <= std::min(extraLimit - child.plan.geometryExtraExchanges,limit - child.plan.exchangeCount))
                    pending.push_back(std::move(child));
            }
        }
    }
    unsigned usefulColors = 0;
    for (unsigned g = 0; g < options.goals.count; ++g) usefulColors |= options.goals.items[g].colors;
    if (!usefulColors) usefulColors = board.spinnerColors; // Pure Combo has no fixed target color.
    const auto distances = FishingDonorDistances(board,options);
    const auto rank = [&](const PHOrbAssistFishingPlan &plan) {
        unsigned irrelevant = 0, colors = usefulColors;
        for (unsigned g = 0; g < plan.goals.count; ++g) colors |= plan.goals.items[g].colors;
        for (unsigned c = 0; c < PHOrbBasicTypes; ++c)
            if (!(colors & (1u << c))) irrelevant += plan.take[c];
        return std::pair<unsigned,unsigned>{irrelevant,FishingSupplyCost(plan,distances)};
    };
    std::stable_sort(feasible.begin(),feasible.end(),[&](const auto &a, const auto &b) {
        if ((a.predictedTurns >= fullTurns) != (b.predictedTurns >= fullTurns)) return a.predictedTurns >= fullTurns;
        const auto rankA = rank(a), rankB = rank(b);
        if (rankA != rankB) return rankA < rankB;
        if (a.comboUpper != b.comboUpper) return a.comboUpper > b.comboUpper;
        return a.exchangeCount < b.exchangeCount;
    });
    const size_t priorityCount = PrioritizeTimedFishingPlans(feasible,timing,options.steps);
    out.geometryFeasiblePlans = unsigned(feasible.size());
    const unsigned pairColors = board.width == 5 && !out.plans[0].predictedTurns ? FishingExactPairColors(board,options) : 0;
    // On a small exact-shape board, more hearts can merge the required Four.
    // Reserve separate lanes for taking goal colors, only separator colors,
    // and mixtures. In particular, two neutral takes must not lose their slot
    // to a one-neutral/one-heart plan solely because hearts are a goal color.
    std::array<std::array<std::vector<size_t>,3>,PHOrbMultiFishingMaxGeometryExtra> depths;
    const auto category = [&](const PHOrbAssistFishingPlan &plan) {
        if (!pairColors) return 0u;
        unsigned colors = 0;
        for (unsigned c = 0; c < PHOrbBasicTypes; ++c) if (plan.take[c]) colors |= 1u << c;
        return !(colors & ~pairColors) ? 0u : !(colors & pairColors) ? 1u : 2u;
    };
    // Group only affordable plans. Otherwise a preferred depth (especially
    // +2 for the last slot) can displace a +1 plan that fits the clock.
    for (size_t p = 0; p < priorityCount; ++p)
        depths[feasible[p].geometryExtraExchanges - 1][category(feasible[p])].push_back(p);
    const auto retain = [&](size_t p) {
        out.plans[out.count++] = feasible[p];
        ++out.geometrySelectedPlans;
        out.geometrySeparatorPlans += category(feasible[p]) == 1;
    };
    // Retain different useful depths. Proven separator shortages have already
    // removed impossible inventories; cheap +1 plans cannot hide +3..+6.
    for (size_t row = 0; out.geometrySelectedPlans < slots; ++row) {
        bool added = false;
        // Goal-only and separator-only lanes alternate by depth first;
        // mixed inventories use remaining slots. Existing non-pair ordering
        // and the single-free-slot preference for two takes are unchanged.
        for (unsigned pass = 0; pass < (pairColors ? 2u : 1u); ++pass)
            for (unsigned lane = 0; lane < extraLimit && out.geometrySelectedPlans < slots; ++lane) {
                const unsigned depth = slots == 1 && extraLimit == 2 ? 1 - lane : lane;
                for (unsigned kind = pass ? 2u : 0u; kind < (pass ? 3u : pairColors ? 2u : 1u) &&
                    out.geometrySelectedPlans < slots; ++kind) {
                    if (row >= depths[depth][kind].size()) continue;
                    retain(depths[depth][kind][row]);
                    added = true;
                }
            }
        if (!added) break;
    }
    // Keep time-rejected plans in any unused slots for diagnostics.
    for (size_t p = priorityCount; p < feasible.size() && out.geometrySelectedPlans < slots; ++p) retain(p);
    out.geometrySelectionTruncated = out.geometrySelectedPlans < out.geometryFeasiblePlans;
    out.feasiblePlans += out.geometryFeasiblePlans;
    out.selectionTruncated |= out.geometrySelectionTruncated;
    interrupted();
}
bool AssistTimingValid(const PHOrbTimedFishingTiming &timing) {
    return timing.remainingFrames && timing.framesPerMove && timing.settleFramesPerWait &&
        timing.inputAndCaptureFrames && timing.spinnerPeriodFrames &&
        timing.minimumTakeCountdown <= timing.spinnerPeriodFrames;
}
bool AssistPlanInventoryValid(const PHOrbBoard &board, const PHOrbAssistFishingRoute &route) {
    unsigned takes = 0, leaves = 0; unsigned fixed[PHOrbBasicTypes]{};
    for (unsigned i = 0; i < board.width * board.height; ++i)
        if (!(board.spinnerMask & (Bits(1) << i)) && board.types[i] < PHOrbBasicTypes) ++fixed[board.types[i]];
    for (unsigned c = 0; c < PHOrbBasicTypes; ++c) {
        const unsigned take = route.plan.take[c], leave = route.plan.leave[c];
        if ((take && leave) || leave > fixed[c] || ((take || leave) && !(board.spinnerColors & (1u << c)))) return false;
        takes += take; leaves += leave;
    }
    return takes == route.exchangeCount && leaves == takes && route.plan.exchangeCount == takes;
}
struct AssistFishingNode {
    Node drag;
    AssistCounts takeLeft{}, leaveLeft{};
    uint32_t waitFrames = 0; // Exact prefix on plans whose order can change feasibility.
    uint8_t entries = 0;
    PHOrbTimedFishingStep exchanges[PHOrbAssistFishingMaxExchanges]{};
};
#include "PHOrbFourTakeGuide.inc"
#include "PHOrbFishingColumnGuide.inc"
uint64_t AssistFishingHash(const AssistFishingNode &node, unsigned size, unsigned pending) {
    uint64_t key = Hash(node.drag,size);
    // Equal boards can have spent different waits or be a different number
    // of steps from the exit that deposited the current spinner token.
    if (node.waitFrames) {
        key ^= node.waitFrames;
        if (pending) key ^= uint64_t(node.exchanges[node.entries - 1].exit) << 32;
        key *= UINT64_C(1099511628211);
    }
    for (unsigned c = 0; c < PHOrbBasicTypes; ++c) {
        key ^= unsigned(node.takeLeft[c]) | (unsigned(node.leaveLeft[c]) << 8); key *= UINT64_C(1099511628211);
    }
    return (key ^ node.entries) * UINT64_C(1099511628211);
}
// One solve owns all candidate storage. Plans reuse capacity, while each
// depth rebuilds its own ordering, visited keys and exchange lanes.
struct AssistFishingScratch {
    static constexpr size_t LaneCount = 2 * (PHOrbAssistFishingMaxExchanges + 1);
    std::vector<AssistFishingNode> beam, next, starts;
    std::vector<size_t> order;
    std::array<std::vector<size_t>,LaneCount> lanes;
    std::vector<uint8_t> selected;
    VisitedSet visited, layouts;

    AssistFishingScratch(size_t parents, size_t candidates) : visited(candidates), layouts(parents) {
        beam.reserve(parents);
        next.reserve(candidates);
        order.reserve(candidates);
    }
};

void SelectAssistFishingBeam(AssistFishingScratch &scratch, unsigned limit, unsigned fish,
    const PHOrbSolveOptions &options, const Context &context, bool shapeDiversity) {
    const auto &next = scratch.next;
    auto &beam = scratch.beam;
    auto &order = scratch.order;
    const size_t keep = std::min(size_t(limit),next.size());
    order.resize(next.size());
    std::iota(order.begin(),order.end(),size_t(0));
    // Equal drags can have different pending takes. Preserve generation
    // order on ties, copying full nodes only once they enter the next beam.
    std::stable_sort(order.begin(),order.end(),[&](size_t a, size_t b) {
        return Better(next[a].drag,next[b].drag,options.thornComboPriority,options.allowPoisonWithHeartFour,
            {},false,options.fixedBoard,options.attack.masterTiming);
    });
    beam.clear();
    const size_t elite = keep < 4 || keep == next.size() ? keep : keep / 2;
    for (size_t rank = 0; rank < elite; ++rank) beam.push_back(next[order[rank]]);
    if (elite == keep) return;

    const auto laneFor = [&](const AssistFishingNode &node) {
        return 2 * node.entries + (node.drag.path[node.drag.length - 1] == fish);
    };
    const auto layoutKey = [&](const AssistFishingNode &node) {
        return LayoutKey(node.drag,context) * 31 + laneFor(node);
    };
    if (shapeDiversity) {
        scratch.selected.assign(next.size(),0);
        scratch.layouts.clear();
        for (const auto &node : beam) scratch.layouts.insert(layoutKey(node));
    }
    for (auto &lane : scratch.lanes) lane.clear();
    for (size_t rank = elite; rank < order.size(); ++rank) {
        const size_t index = order[rank];
        scratch.lanes[laneFor(next[index])].push_back(index);
    }
    std::array<size_t,AssistFishingScratch::LaneCount> cursors{};
    while (beam.size() < keep) {
        const size_t before = beam.size();
        for (size_t l = 0; l < scratch.lanes.size() && beam.size() < keep; ++l) {
            const auto &lane = scratch.lanes[l];
            while (cursors[l] < lane.size()) {
                const size_t index = lane[cursors[l]++];
                if (shapeDiversity) {
                    if (!scratch.layouts.insert(layoutKey(next[index]))) continue;
                    scratch.selected[index] = 1;
                }
                beam.push_back(next[index]);
                break;
            }
        }
        if (beam.size() == before) break;
    }
    if (shapeDiversity) for (size_t rank = elite; rank < order.size() && beam.size() < keep; ++rank) {
        const size_t index = order[rank];
        if (!scratch.selected[index]) beam.push_back(next[index]);
    }
}
PHOrbAssistFishingRoute AssistRoute(const AssistFishingNode &node, const PHOrbAssistFishingPlan &plan,
    unsigned fish, const PHOrbSolveOptions &options) {
    PHOrbAssistFishingRoute route;
    route.count = node.drag.length; route.fishCell = uint8_t(fish); route.diagonal = options.diagonal;
    route.allowThornFishing = options.allowThornFishing;
    route.thornDamage = node.drag.thornDamage; route.thornContacts = node.drag.thornContacts;
    route.exchangeCount = node.entries; route.plan = plan;
    std::copy(node.drag.path.begin(),node.drag.path.begin() + route.count,route.cells);
    std::copy(node.exchanges,node.exchanges + route.exchangeCount,route.exchanges);
    return route;
}
}

PHOrbMultiFishingInventory PHOrbPlanMultiFishing(const PHOrbBoard &board, const PHOrbSolveOptions &options,
    const PHOrbAssistRecoveryState *recovery, unsigned maxExchanges, unsigned geometryExtraExchanges) noexcept {
    if (!MultiFishingInputValid(board,options,recovery,maxExchanges) ||
        geometryExtraExchanges > PHOrbMultiFishingMaxGeometryExtra) return {};
    try {
        const PHOrbAssistRecoveryState ordinary{};
        const auto shared = PHOrbSharedRecoveryL(&board,&options.goals,recovery);
        auto inventory = AssistInventoryPlans(board,options,recovery ? *recovery : ordinary,shared,maxExchanges);
        const auto separators = geometryExtraExchanges ? FishingSeparatorMinimum(board,options) :
            std::array<unsigned,PHOrbBasicTypes>{};
        ExtendFishingGeometry(board,options,shared,recovery ? recovery->turns : 0,maxExchanges,geometryExtraExchanges,separators,inventory);
        return inventory;
    }
    catch (...) { return {}; }
}

bool PHOrbReplayMultiFishing(const PHOrbBoard &board, const PHOrbMultiFishingRoute &route,
    unsigned through, PHOrbBoard &result) noexcept {
    const auto initial = board; result = {};
    if (!MultiFishingBoardValid(initial,route.fishCell,route.allowThornFishing) || !PHOrbGoalsValid(&route.plan.goals) ||
        route.count < 2 || route.count > PHOrbMaxSteps + 1 || through >= route.count ||
        route.exchangeCount > PHOrbAssistFishingMaxExchanges || !PHOrbCanStartAt(&initial,route.cells[0]) ||
        route.cells[route.count - 1] == route.fishCell || !AssistPlanInventoryValid(initial,route)) return false;
    auto replay = initial, prefix = initial;
    unsigned visits = 0; AssistCounts takes{}, leaves{};
    for (unsigned step = 1; step < route.count; ++step) {
        const unsigned a = route.cells[step - 1], b = route.cells[step];
        if (!PHOrbMoveAdjacent(a,b,initial.width,initial.height,route.diagonal) ||
            ((initial.tapeMask | (initial.spinnerMask & ~(Bits(1) << route.fishCell))) & (Bits(1) << b))) return false;
        if (b == route.fishCell) {
            if (visits == route.exchangeCount || !(initial.spinnerColors & (1u << replay.types[a]))) return false;
            const auto &exchange = route.exchanges[visits++];
            if (exchange.entry != step || exchange.exit != step + 1 || exchange.exit >= route.count ||
                exchange.take >= PHOrbBasicTypes || exchange.leave >= PHOrbBasicTypes ||
                exchange.take == exchange.leave || !(initial.spinnerColors & (1u << exchange.take)) ||
                !(initial.spinnerColors & (1u << exchange.leave))) return false;
            replay.types[b] = exchange.take; ++takes[exchange.take];
        } else if (a == route.fishCell) {
            if (!visits || replay.types[b] != route.exchanges[visits - 1].leave) return false;
            ++leaves[replay.types[b]];
        }
#define PH_ASSIST_FISH_SWAP(field) std::swap(replay.field[a],replay.field[b])
        PH_ASSIST_FISH_SWAP(types); PH_ASSIST_FISH_SWAP(flags); PH_ASSIST_FISH_SWAP(enhancement);
        PH_ASSIST_FISH_SWAP(tokens); PH_ASSIST_FISH_SWAP(blindTurns); PH_ASSIST_FISH_SWAP(thornDamage);
#undef PH_ASSIST_FISH_SWAP
        replay.flags[a] &= ~PHOrbFlagBlindTouch; replay.flags[b] &= ~PHOrbFlagBlindTouch;
        if (step == through) prefix = replay;
    }
    if (visits != route.exchangeCount) return false;
    for (unsigned c = 0; c < PHOrbBasicTypes; ++c)
        if (takes[c] != route.plan.take[c] || leaves[c] != route.plan.leave[c]) return false;
    result = prefix; return true;
}

bool PHOrbEvaluateMultiFishing(const PHOrbBoard &board, const PHOrbMultiFishingRoute &route,
    const PHOrbSolveOptions &options, const PHOrbAssistRecoveryState *recovery, PHOrbEvaluation &result) noexcept {
    result = {};
    if (!MultiFishingInputValid(board,options,recovery,PHOrbAssistFishingMaxExchanges) ||
        options.fishCell != route.fishCell || options.diagonal != route.diagonal ||
        (route.allowThornFishing && !options.allowThornFishing)) return false;
    PHOrbAssistLAllocation expected;
    const PHOrbAssistRecoveryState ordinary{};
    const auto &evidence = recovery ? *recovery : ordinary;
    const unsigned target = route.plan.predictedTurns >= evidence.turns ? evidence.turns : PHOrbAssistRecoveryTargetTurns(&evidence);
    const auto shared = PHOrbSharedRecoveryL(&board,&options.goals,recovery);
    unsigned existing[5]{};
    for (unsigned c = 0; c < 5; ++c) existing[c] = AssistExistingL(options.goals,c);
    if (!PHOrbAllocateAssistL(&board,&options.goals,&evidence,&shared,existing,route.plan.lCounts,
            route.plan.extraSharedL,target,false,&expected) || !AssistFishingGoalsFit(board,expected.goals,options.fixedBoard.mode) ||
        !PHOrbSameSolveGoals(expected.goals,route.plan.goals) || expected.predictedTurns != route.plan.predictedTurns ||
        expected.providers != route.plan.providers) return false;
    PHOrbBoard replay;
    if (!PHOrbReplayMultiFishing(board,route,route.count - 1,replay)) return false;
    auto finalOptions = options; finalOptions.goals = expected.goals;
    if (!PHOrbEvaluateMultiFishingBoard(replay,route.fishCell,finalOptions,result)) return false;
    PHOrbRoute path{}; path.count = route.count; path.diagonal = route.diagonal;
    std::copy(route.cells,route.cells + route.count,path.cells);
    uint32_t damage = 0; uint8_t contacts = 0;
    result.hazardsSafe &= PHOrbRemainingThornBudget(&board,&path,0,&options.thorns,&damage,&contacts);
    if (contacts) result.hazardsSafe &= PHOrbThornRecoverySatisfied(result,options);
    PHOrbApplyMasterRoute(result,options.attack.masterTiming,route.count-1,route.exchangeCount,true);
    return true;
}

bool PHOrbEvaluateMultiFishingBoard(const PHOrbBoard &board, unsigned fishCell,
    const PHOrbSolveOptions &options, PHOrbEvaluation &result) noexcept {
    result = {};
    if (!MultiFishingBoardValid(board,int(fishCell),options.allowThornFishing) || !PHOrbGoalsValid(&options.goals) ||
        !TimedFishingActivitySupported(options.activity) || (!FixedBoardValid(board,options.fixedBoard) || options.fixedBoard.unmatchableRecoveryColors)) return false;
    try {
        auto context = MakeContext(board,options.goals,false,options.allowPoisonWithHeartFour,options.diagonal,{},int(fishCell),0,options.fixedBoard,options.healing,options.attack);
        Cells cells{}; std::copy(board.types,board.types + board.width * board.height,cells.begin());
        result = MultiFishingScore(cells,context,fishCell,board.spinnerColors).result;
        return true;
    } catch (...) { return false; }
}

PHOrbTimedFishingReservation PHOrbReserveMultiFishing(const PHOrbBoard &board,
    const PHOrbMultiFishingRoute &route, const PHOrbTimedFishingTiming &timing) noexcept {
    PHOrbBoard replay;
    if (!PHOrbReplayMultiFishing(board,route,route.count - 1,replay)) return {};
    return PHOrbFishingRouteReservation(board.spinnerColors,route.count - 1,route.exchanges,route.exchangeCount,timing);
}

PHOrbSolveStatus PHOrbSolveMultiFishing(const PHOrbBoard &board, const PHOrbSolveOptions &options,
    const PHOrbAssistRecoveryState *recovery, const PHOrbTimedFishingTiming &timing, unsigned maxExchanges,
    const std::atomic_bool &cancel, PHOrbMultiFishingResult &out, unsigned geometryExtraExchanges, bool requireFullAssist) noexcept {
    out = {};
    if (!MultiFishingInputValid(board,options,recovery,maxExchanges) || !AssistTimingValid(timing) ||
        !options.steps || options.steps > PHOrbMaxSteps || !options.beam || options.beam > 512 ||
        !options.milliseconds || options.milliseconds > PHOrbMaxSearchMilliseconds ||
        geometryExtraExchanges > PHOrbMultiFishingMaxGeometryExtra) return PHOrbSolveStatus::Invalid;
    if (cancel.load(std::memory_order_relaxed)) return PHOrbSolveStatus::Cancelled;
    if (!recovery) {
        const auto geometry = PHOrbInspectMonochromeTemplate(board,options);
        if (geometry.eligible && maxExchanges < geometry.minimumExchanges) {
            out.exactGeometryBound = true;
            out.minimumExchangesLowerBound = geometry.minimumExchanges;
            return PHOrbSolveStatus::NoRoute;
        }
    }
    try {
        const auto started = Clock::now(), deadline = started + std::chrono::milliseconds(options.milliseconds);
        const auto reserve = std::chrono::milliseconds(std::min(25u,std::max(1u,options.milliseconds / 20)));
        const auto searchDeadline = deadline - reserve;
        // A score depends on the color layout and the plan's goals, not on the
        // drag endpoint, remaining takes or path. Each candidate costs one
        // evaluation per selected color and shared phase. Equal goals share
        // that score; completion and route-specific gates stay outside the cache.
        MultiFishingScoring scoring(board,options);
        const auto stamp = [&]() {
            const auto now = Clock::now();
            out.elapsedMS = uint32_t(std::chrono::duration_cast<std::chrono::milliseconds>(now - started).count());
            out.deadlineReached = now >= deadline;
            out.evaluationCalls = scoring.calls(); out.evaluationCacheHits = scoring.hits();
        };
        const auto cancelled = [&]() {
            if (!cancel.load(std::memory_order_relaxed)) return false;
            out.route = {}; out.evaluation = {}; out.reservation = {}; stamp(); return true;
        };
        const auto inventoryDeadline = std::min(searchDeadline,
            started + std::chrono::milliseconds(std::min(100u,std::max(1u,options.milliseconds / 4))));
        const PHOrbAssistRecoveryState ordinary{};
        const auto shared = PHOrbSharedRecoveryL(&board,&options.goals,recovery);
        out.inventory = AssistInventoryPlans(board,options,recovery ? *recovery : ordinary,shared,maxExchanges,&cancel,inventoryDeadline,&timing,
            requireFullAssist);
        if (out.inventory.impossibleShape < PHOrbMaxGoals) {
            if (cancelled()) return PHOrbSolveStatus::Cancelled;
            stamp(); return PHOrbSolveStatus::IncompatibleGoals;
        }
        const auto separators = FishingSeparatorMinimum(board,options,&cancel,inventoryDeadline);
        ExtendFishingGeometry(board,options,shared,recovery ? recovery->turns : 0,maxExchanges,geometryExtraExchanges,
            separators,out.inventory,&cancel,inventoryDeadline,&timing);
        if (cancelled()) return PHOrbSolveStatus::Cancelled;
        if (!out.inventory.count || Clock::now() >= searchDeadline) {
            out.searchBudgetExhausted = Clock::now() >= searchDeadline; stamp(); return PHOrbSolveStatus::NoRoute;
        }
        const unsigned size = board.width * board.height, fish = unsigned(options.fishCell);
        out.shapeDiversity = !recovery && board.width == 5 && FishingExactPairColors(board,options);
        Inventory original{};
        for (unsigned i = 0; i < size; ++i) if (!(board.spinnerMask & (Bits(1) << i))) ++original[board.types[i]];
        out.separatorMinimumExchanges = FishingSeparatorDeficit(original,board,fish,separators);
        Cells initialThorns{};
        for (unsigned i = 0; i < size; ++i)
            initialThorns[i] = board.flags[i] & PHOrbFlagThorn ? board.thornDamage[i] : 0;
        const auto &t = options.thorns;
        const bool budgetKnown = t.known && t.hp > 0 && t.hp <= t.maximumHP && t.maximumHP <= INT32_MAX && t.pendingDamage < t.hp;
        const uint32_t thornBudget = budgetKnown ? t.hp - t.pendingDamage - 1 : 0;
        std::array<uint32_t,128> damageTable{};
        for (unsigned percent = 1; percent < damageTable.size(); ++percent)
            damageTable[percent] = PHOrbThornDamage(percent,t.maximumHP);
        auto searchWeights = FishingSearchWeights(out.inventory);
        std::array<unsigned,PHOrbAssistFishingMaxPlans> planSteps{};
        std::array<bool,PHOrbAssistFishingMaxPlans> separatorRejected{};
        // Keep the published baseline/geometry layout intact. Search each
        // recovery tier in that order, including geometry before a weaker L.
        std::array<unsigned,PHOrbAssistFishingMaxPlans> order{}, stage{};
        std::array<unsigned,4> stageWeight{};
        for (unsigned p = 0; p < out.inventory.count; ++p) {
            const auto &plan = out.inventory.plans[p]; auto fixed = original;
            for (unsigned c = 0; c < PHOrbBasicTypes; ++c) fixed[c] = fixed[c] + plan.take[c] - plan.leave[c];
            separatorRejected[p] = FishingSeparatorDeficit(fixed,board,fish,separators) != 0;
            planSteps[p] = FishingPlanSteps(plan,timing,options.steps);
            // Impossible inventories and native-time failures consume no beam
            // share; deeper useful plans stay within the same total deadline.
            if (separatorRejected[p] || !planSteps[p]) searchWeights[p] = 0;
            order[p] = p;
            stage[p] = (recovery && plan.predictedTurns < recovery->turns ? 2u : 0u) + unsigned(plan.geometryExtraExchanges != 0);
        }
        if (recovery) PrioritizeAssistFallback(out.inventory,recovery->turns,searchWeights);
        for (unsigned p = 0; p < out.inventory.count; ++p) stageWeight[stage[p]] += searchWeights[p];
        if (recovery) std::stable_partition(order.begin(),order.begin() + out.inventory.count,
            [&](unsigned p) { return stage[p] < 2; });
        const auto searchStart = Clock::now();
        const bool hasFull = stageWeight[0] || stageWeight[1], hasFallback = stageWeight[2] || stageWeight[3];
        // Reserve one third for a feasible fallback and, within each tier,
        // one third for geometry. Earlier finishes lend their unused time.
        const auto fullDeadline = !hasFull ? searchStart : hasFallback ?
            searchDeadline - (searchDeadline - searchStart) / 3 : searchDeadline;
        const std::array<Clock::time_point,4> deadlines = {
            stageWeight[1] ? fullDeadline - (fullDeadline - searchStart) / 3 : fullDeadline, fullDeadline,
            stageWeight[3] ? searchDeadline - (searchDeadline - fullDeadline) / 3 : searchDeadline, searchDeadline};
        AssistFishingNode best; PHOrbAssistFishingPlan bestPlan; bool found = false, solved = false;
        uint64_t firstSolutionMicros = 0;
        const unsigned fourGoal = recovery ? unsigned(PHOrbMaxGoals) : FourTakeGoal(board,options,original);
        std::optional<FourTakeGuide> fourGuide;
        std::optional<AssistFishingScratch> scratch;
        for (unsigned index = 0; index < out.inventory.count && !solved; ++index) {
            if (cancelled()) return PHOrbSolveStatus::Cancelled;
            const auto now = Clock::now();
            if (now >= searchDeadline) {
                out.searchBudgetExhausted = true;
                for (unsigned skipped = index; skipped < out.inventory.count; ++skipped) {
                    ++out.plansBudgetSkipped;
                    out.geometryPlansBudgetSkipped += out.inventory.plans[order[skipped]].geometryExtraExchanges != 0;
                }
                break;
            }
            const unsigned p = order[index];
            const auto &plan = out.inventory.plans[p];
            const bool geometry = plan.geometryExtraExchanges != 0;
            if (separatorRejected[p]) { ++out.separatorPlansRejected; continue; }
            const unsigned steps = planSteps[p];
            if (!steps) {
                ++out.plansTimeRejected; out.geometryPlansTimeRejected += geometry; continue;
            }
            const auto stageDeadline = deadlines[stage[p]];
            const auto planStart = Clock::now();
            if (planStart >= stageDeadline) { ++out.plansBudgetSkipped; out.geometryPlansBudgetSkipped += geometry; continue; }
            ++out.plansSearched; out.geometryPlansSearched += geometry;
            auto &remainingWeight = stageWeight[stage[p]];
            const auto planDeadline = planStart + (stageDeadline - planStart) * searchWeights[p] / remainingWeight;
            remainingWeight -= searchWeights[p];
            const auto &context = scoring.select(plan.goals);
            // Only distinguish paths by time if a slow ordering could run
            // past the native clock at this depth. Keep the layout cache
            // independent of all route-specific timing.
            const bool orderMatters = steps > PHOrbFishingStepLimit(board.spinnerColors,plan.exchangeCount,timing,options.steps);
            const auto upper = PHOrbFishingWaitUpperFrames(board.spinnerColors,timing);
            FishingReturnCosts fastestReturn{};
            if (orderMatters) {
                fastestReturn.fill(upper);
                for (unsigned leave = 0; leave < PHOrbBasicTypes; ++leave) if (plan.leave[leave]) {
                    for (unsigned take = 0; take < PHOrbBasicTypes; ++take) if (plan.take[take]) {
                        const auto wait = PHOrbFishingReturnWaitFrames(board.spinnerColors,leave,take,1,timing);
                        fastestReturn[leave] = std::min(fastestReturn[leave],wait);
                    }
                }
            }
            const bool tryFourTake = fourGoal < PHOrbMaxGoals && plan.exchangeCount == 4 &&
                plan.take[unsigned(__builtin_ctz(plan.goals.items[fourGoal].colors))] == 4;
            const auto guideDeadline = planStart + (planDeadline - planStart) * 2 / 3;
            std::optional<FishingColumnGuide> columnGuide;
            if (tryFourTake && !fourGuide) fourGuide.emplace(context,fourGoal,fish);
            if (!tryFourTake && !recovery) columnGuide.emplace(context,board,plan,original,fish,cancel,guideDeadline,out);
            const bool tryGuide = tryFourTake || (columnGuide && columnGuide->available());
            if (!scratch) {
                // Only the selected spinner direction can branch by take color.
                // Defer allocation until a plan passes the timing checks.
                const size_t parents = std::max(options.beam,size);
                const size_t directions = options.diagonal ? 8 : 4;
                scratch.emplace(parents,parents * (directions - 1 + PHOrbBasicTypes));
            }
            auto &beam = scratch->beam;
            auto &next = scratch->next;
            auto &visited = scratch->visited;
            beam.clear();
            for (unsigned cell = 0; cell < size; ++cell) if (PHOrbCanStartAt(&board,cell) &&
                (!plan.exchangeCount || (board.spinnerColors & (1u << board.types[cell])))) {
                AssistFishingNode node; std::copy(board.types,board.types + size,node.drag.cells.begin());
                node.drag.thorns = initialThorns;
                std::copy(plan.take,plan.take + PHOrbBasicTypes,node.takeLeft.begin());
                std::copy(plan.leave,plan.leave + PHOrbBasicTypes,node.leaveLeft.begin());
                node.drag.path[0] = uint8_t(cell); beam.push_back(node);
            }
            if (tryGuide) scratch->starts = beam;
            const auto scoreCandidate = [&](AssistFishingNode &child, bool complete) {
                child.drag.score = scoring.score(child.drag.cells); ++out.evaluated;
                child.drag.masterTakes=child.entries; child.drag.masterMulti=true;
                child.drag.score.result.goalsMet &= complete;
                const bool heartPending = (child.drag.thornContacts && !PHOrbThornRecoverySatisfied(child.drag.score.result,options)) ||
                    (options.allowPoisonWithHeartFour && child.drag.score.result.poisonErased && !child.drag.score.result.heartFours);
                if (heartPending) child.drag.score.result.hazardsSafe = false;
                if (complete && (!found || Better(child.drag,best.drag,options.thornComboPriority,
                        options.allowPoisonWithHeartFour,{},true,options.fixedBoard,options.attack.masterTiming))) {
                    best = child; bestPlan = plan; found = true;
                    solved = child.drag.score.result.goalsMet && child.drag.score.result.hazardsSafe;
                    if (solved) firstSolutionMicros = uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(
                        Clock::now() - started).count());
                }
                if (heartPending) child.drag.score.result.hazardsSafe =
                    ReleaseHazardsSafe(child.drag.score.result,options.allowPoisonWithHeartFour,false);
            };
            for (unsigned pass = tryGuide ? 0u : 1u; pass < 2 && !solved; ++pass) {
                const bool guided = pass == 0;
                const auto sliceDeadline = guided ? guideDeadline : planDeadline;
                if (!guided && tryGuide) beam = scratch->starts;
                bool ended = false;
                for (unsigned depth = 0; depth < steps && !beam.empty() && !ended && !solved; ++depth) {
                    next.clear(); visited.clear();
                    for (const auto &parent : beam) {
                        const unsigned current = parent.drag.path[parent.drag.length - 1];
                        Bits neighbors = MoveNeighbours(Bits(1) << current,context) &
                            ~(board.tapeMask | (board.spinnerMask & ~(Bits(1) << fish)));
                        while (neighbors && !ended && !solved) {
                            const unsigned target = unsigned(__builtin_ctzll(neighbors)); neighbors &= neighbors - 1;
                            const bool entry = target == fish, leaving = current == fish;
                            if (parent.drag.length > 1 && target == parent.drag.path[parent.drag.length - 2] && !entry && !leaving) continue;
                            if (entry && (parent.entries == plan.exchangeCount ||
                                !(board.spinnerColors & (1u << parent.drag.cells[current])))) continue;
                            const unsigned sacrifice = parent.drag.cells[target];
                            if (leaving && (!parent.entries || sacrifice >= PHOrbBasicTypes || !parent.leaveLeft[sacrifice])) continue;
                            for (unsigned take = 0; take < (entry ? unsigned(PHOrbBasicTypes) : 1u); ++take) {
                                if (entry && !parent.takeLeft[take]) continue;
                                if (cancelled()) return PHOrbSolveStatus::Cancelled;
                                const auto candidateTime = Clock::now();
                                if (candidateTime >= sliceDeadline) {
                                    ended = true;
                                    if (!guided) { ++out.planSlicesExpired; out.geometryPlanSlicesExpired += geometry; }
                                    else if (!tryFourTake) out.columnGuideDeadlineReached = true;
                                    out.searchBudgetExhausted |= candidateTime >= searchDeadline; break;
                                }
                                AssistFishingNode child = parent;
                                if (child.drag.thorns[target]) {
                                    const uint32_t damage = damageTable[child.drag.thorns[target]];
                                    if (!budgetKnown || uint64_t(child.drag.thornDamage) + damage > thornBudget) continue;
                                    child.drag.thornDamage += damage; ++child.drag.thornContacts;
                                }
                                if (entry) {
                                    if (orderMatters) {
                                        uint32_t wait = upper;
                                        if (child.entries) {
                                            const auto &prior = child.exchanges[child.entries - 1];
                                            wait = PHOrbFishingReturnWaitFrames(board.spinnerColors,prior.leave,take,
                                                child.drag.length - prior.exit,timing);
                                        }
                                        child.waitFrames += wait;
                                    }
                                    auto &exchange = child.exchanges[child.entries++];
                                    exchange.entry = child.drag.length; exchange.exit = child.drag.length + 1; exchange.take = uint8_t(take);
                                    --child.takeLeft[take]; child.drag.cells[fish] = uint8_t(take); child.drag.fished = true;
                                }
                                if (leaving) {
                                    child.exchanges[child.entries - 1].leave = uint8_t(sacrifice); --child.leaveLeft[sacrifice];
                                }
                                child.drag.path[child.drag.length++] = uint8_t(target);
                                std::swap(child.drag.cells[current],child.drag.cells[target]);
                                std::swap(child.drag.thorns[current],child.drag.thorns[target]);
                                const unsigned pending = plan.exchangeCount - child.entries;
                                const unsigned minimumMoves = depth + 1 + 2 * pending + unsigned(entry);
                                if (minimumMoves > steps) continue;
                                if (orderMatters && child.entries) {
                                    // A deposited donor must fund the next entry. Only
                                    // an unused donor can be the final, free exit.
                                    unsigned wait = child.waitFrames;
                                    if (pending) {
                                        wait += FishingPendingWait(child.leaveLeft,fastestReturn);
                                        if (!entry) wait += fastestReturn[child.drag.cells[fish]];
                                    }
                                    if (!PHOrbFishingBudget(minimumMoves,plan.exchangeCount,wait,timing).fits) continue;
                                }
                                if (!visited.insert(AssistFishingHash(child,size,pending))) continue;
                                const bool complete = !pending && !entry;
                                out.exploredDepth = uint8_t(std::max(unsigned(out.exploredDepth),depth + 1));
                                if (guided) {
                                    const bool hit = tryFourTake ? fourGuide->rank(child,context) : columnGuide->rank(child);
                                    if (tryFourTake) ++out.fourTakeGuideCandidates;
                                    else ++out.columnGuideCandidates;
                                    if (hit && complete) {
                                        if (tryFourTake) ++out.fourTakeGuideChecks;
                                        else ++out.columnGuideChecks;
                                        auto terminal = child; scoreCandidate(terminal,true);
                                    }
                                } else scoreCandidate(child,complete);
                                next.push_back(std::move(child));
                                if (solved) break;
                            }
                        }
                        if (ended || solved) break;
                    }
                    if (!next.empty() && !ended && !solved && depth + 1 < steps)
                        SelectAssistFishingBeam(*scratch,guided && tryFourTake ? std::min(128u,options.beam) : options.beam,
                            fish,options,context,(guided && tryFourTake) || out.shapeDiversity);
                    else break;
                }
            }
        }
        if (cancelled()) return PHOrbSolveStatus::Cancelled;
        out.searchBudgetExhausted |= Clock::now() >= searchDeadline;
        if (!found || Clock::now() >= deadline) { stamp(); return PHOrbSolveStatus::NoRoute; }
        const auto route = AssistRoute(best,bestPlan,fish,options);
        PHOrbBoard replay; PHOrbEvaluation checked;
        if (!PHOrbReplayMultiFishing(board,route,route.count - 1,replay) ||
            std::memcmp(replay.types,best.drag.cells.data(),size) ||
            !PHOrbEvaluateMultiFishing(board,route,options,recovery,checked)) { stamp(); return PHOrbSolveStatus::Failed; }
        PHOrbRoute path{}; path.count = route.count; path.diagonal = route.diagonal;
        std::copy(route.cells,route.cells + route.count,path.cells);
        uint32_t damage = 0; uint8_t contacts = 0;
        const bool budget = PHOrbRemainingThornBudget(&board,&path,0,&options.thorns,&damage,&contacts);
        if (damage != route.thornDamage || contacts != route.thornContacts ||
            (checked.hazardsSafe && !budget)) { stamp(); return PHOrbSolveStatus::Failed; }
        for (unsigned i = 0; i < size; ++i)
            if ((replay.flags[i] & PHOrbFlagThorn ? replay.thornDamage[i] : 0) != best.drag.thorns[i]) {
                stamp(); return PHOrbSolveStatus::Failed;
            }
        const auto reservation = PHOrbReserveMultiFishing(board,route,timing);
        if (cancelled()) return PHOrbSolveStatus::Cancelled;
        stamp();
        if (out.deadlineReached || !reservation.valid || !reservation.fits) return PHOrbSolveStatus::NoRoute;
        out.route = route; out.evaluation = checked; out.reservation = reservation;
        if (!checked.hazardsSafe) return PHOrbSolveStatus::Unsafe;
        if (!checked.goalsMet) return PHOrbSolveStatus::GoalsUnmet;
        out.firstSolutionMicros = firstSolutionMicros;
        return PHOrbSolveStatus::Solved;
    } catch (...) { out = {}; return PHOrbSolveStatus::Failed; }
}

// Compatibility entry points retain the old offline model's strict board and
// active-recovery preconditions. General native planning uses MultiFishing.
PHOrbAssistFishingInventory PHOrbPlanAssistFishing(const PHOrbBoard &board, const PHOrbSolveOptions &options,
    const PHOrbAssistRecoveryState &recovery, unsigned maxExchanges) noexcept {
    if (!AssistFishingInputValid(board,options,recovery,maxExchanges)) return {};
    return PHOrbPlanMultiFishing(board,options,&recovery,maxExchanges);
}
bool PHOrbReplayAssistFishing(const PHOrbBoard &board, const PHOrbAssistFishingRoute &route,
    unsigned through, PHOrbBoard &result) noexcept {
    const bool valid = TimedFishingBoardValid(board,route.fishCell);
    if (!valid) { result = {}; return false; }
    return PHOrbReplayMultiFishing(board,route,through,result);
}
bool PHOrbEvaluateAssistFishing(const PHOrbBoard &board, const PHOrbAssistFishingRoute &route,
    const PHOrbSolveOptions &options, const PHOrbAssistRecoveryState &recovery, PHOrbEvaluation &result) noexcept {
    if (!AssistFishingInputValid(board,options,recovery,PHOrbAssistFishingMaxExchanges)) { result = {}; return false; }
    return PHOrbEvaluateMultiFishing(board,route,options,&recovery,result);
}
PHOrbTimedFishingReservation PHOrbReserveAssistFishing(const PHOrbBoard &board,
    const PHOrbAssistFishingRoute &route, const PHOrbTimedFishingTiming &timing) noexcept {
    if (!TimedFishingBoardValid(board,route.fishCell)) return {};
    return PHOrbReserveMultiFishing(board,route,timing);
}
PHOrbSolveStatus PHOrbSolveAssistFishing(const PHOrbBoard &board, const PHOrbSolveOptions &options,
    const PHOrbAssistRecoveryState &recovery, const PHOrbTimedFishingTiming &timing, unsigned maxExchanges,
    const std::atomic_bool &cancel, PHOrbAssistFishingResult &result) noexcept {
    if (!AssistFishingInputValid(board,options,recovery,maxExchanges)) { result = {}; return PHOrbSolveStatus::Invalid; }
    return PHOrbSolveMultiFishing(board,options,&recovery,timing,maxExchanges,cancel,result);
}
