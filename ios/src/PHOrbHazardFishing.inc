// A hazard is displaced into the spinner by the exit. It cannot be the
// dragged orb. Transport uses only fixed cells, followed by exactly two
// spinner moves and a mandatory stationary hold for the native color tick.
namespace {
bool HazardFishingSupported(const PHOrbBoard &board, const PHOrbSolveOptions &options, int fish) {
    return MultiFishingBoardValid(board,fish) && PHOrbGoalsValid(&options.goals) &&
        ActivityObjectiveNeutral(options.activity) && FixedBoardValid(board,options.fixedBoard) &&
        options.fixedBoard.mode == PHOrbFixedBoardMode::Normal && !options.fixedBoard.firstColors &&
        !options.fixedBoard.requireHeartFour && !options.fixedBoard.unmatchableRecoveryColors &&
        !options.fixedBoard.forbiddenMatchColors && !options.allowCascadeShapes &&
        (!board.minErase || board.minErase == 3) && board.minMatch <= 5;
}

// Replay every take pair independently from the original board. This check
// never relies on the search's projected token positions or layout cache.
bool EvaluateHazardTakes(const PHOrbBoard &board, const PHOrbRoute &route,
    const PHOrbSolveOptions &options, PHOrbEvaluation &result) noexcept {
    if (!HazardFishingSupported(board,options,route.fishCell)) return false;
    try {
        auto context = MakeContext(board,options.goals,false,options.allowPoisonWithHeartFour,
            options.diagonal,{},route.fishCell,0,options.fixedBoard,options.healing,options.attack);
        auto trial = route;
        const bool pair = route.fishingExchangeCount == 2;
        bool first = true;
        for (unsigned a = route.hazardTakeColors[0]; a; a &= a - 1) {
            trial.fishColor = trial.fishingExchanges[0].take = uint8_t(__builtin_ctz(a));
            for (unsigned b = pair ? route.hazardTakeColors[1] : 1u; b; b &= b - 1) {
                if (pair) trial.fishingExchanges[1].take = uint8_t(__builtin_ctz(b));
                PHOrbBoard replay{};
                if (!PHOrbReplay(&board,&trial,trial.count - 1,&replay)) return false;
                Cells cells{};
                std::copy_n(replay.types,board.width * board.height,cells.begin());
                const auto value = MultiFishingScore(cells,context,route.fishCell,board.spinnerColors).result;
                if (first) result = value;
                else MergePhaseEvaluation(result,value,context);
                first = false;
            }
        }
        return !first;
    } catch (...) { result = {}; return false; }
}

// Breadth-first transport over (held cell, donor cell). A step onto the
// donor moves it to the previous held cell. Keep the shortest approach for
// each pair of spinner neighbors. A second traversal reverses start order
// and prefers straight moves on ties. This can preserve a different held
// color or board permutation at exactly the same transport cost.
void HazardApproaches(const PHOrbBoard &board, const Context &context, const PHOrbRoute &prefix,
    unsigned hazard, unsigned steps, unsigned limit, const std::atomic_bool &cancel,
    Clock::time_point deadline, std::vector<PHOrbRoute> &paths, bool alternate = false) {
    const unsigned size = board.width * board.height, fish = prefix.fishCell;
    const auto neighbors = MoveNeighbours(Bits(1) << fish,context);
    PHOrbBoard current = board;
    if (prefix.count && !PHOrbReplay(&board,&prefix,prefix.count - 1,&current)) return;
    struct Walk {
        std::array<uint8_t,PHOrbMaxSteps + 1> cells{};
        unsigned count = 0, donor = 0;
    };
    std::vector<Walk> queue;
    queue.reserve(size * size);
    std::array<bool,PHOrbMaxCells * PHOrbMaxCells> seen{};
    for (unsigned donor = 0; donor < size; ++donor) {
        if (current.types[donor] != hazard || !PHOrbCanReturnHazard(&current,donor)) continue;
        for (unsigned index = 0; index < size; ++index) {
            const unsigned start = alternate ? size - index - 1 : index;
            if (prefix.count ? start != prefix.cells[prefix.count - 1] : !PHOrbCanStartAt(&board,start)) continue;
            if (!(board.spinnerColors & (1u << current.types[start]))) continue;
            Walk walk;
            std::copy_n(prefix.cells,prefix.count,walk.cells.begin());
            walk.cells[0] = prefix.count ? prefix.cells[0] : uint8_t(start);
            walk.count = std::max(1u,unsigned(prefix.count)); walk.donor = donor;
            seen[start * size + donor] = true;
            queue.push_back(walk);
        }
    }
    const size_t end = paths.size() + limit;
    for (size_t head = 0; head < queue.size() && paths.size() < end; ++head) {
        if (cancel.load(std::memory_order_relaxed) || Clock::now() >= deadline) return;
        const auto &walk = queue[head];
        if (walk.count + 1 > steps) break;
        const unsigned held = walk.cells[walk.count - 1];
        if ((neighbors & (Bits(1) << held)) && (neighbors & (Bits(1) << walk.donor))) {
            auto path = prefix;
            std::copy_n(walk.cells.begin(),walk.count,path.cells);
            path.cells[walk.count] = uint8_t(fish);
            path.cells[walk.count + 1] = uint8_t(walk.donor);
            path.count = uint8_t(walk.count + 2);
            const unsigned i = path.fishingExchangeCount++;
            path.hazardTakeColors[i] = uint8_t(board.spinnerColors);
            path.fishingExchanges[i] = {uint8_t(walk.count),uint8_t(walk.count + 1),path.fishColor,uint8_t(hazard)};
            paths.push_back(path);
        }
        if (walk.count + 1 == steps) continue;
        Bits next = MoveNeighbours(Bits(1) << held,context) & ~(board.spinnerMask | board.tapeMask);
        const Bits preferred = alternate ? Neighbours(Bits(1) << held,context) : 0;
        while (next) {
            const Bits straight = preferred & next;
            const unsigned cell = unsigned(__builtin_ctzll(straight ? straight : next));
            next &= ~(Bits(1) << cell);
            const unsigned donor = cell == walk.donor ? held : walk.donor;
            auto &visited = seen[cell * size + donor];
            if (visited) continue;
            visited = true;
            Walk child = walk;
            child.cells[child.count++] = uint8_t(cell); child.donor = donor;
            queue.push_back(child);
        }
    }
}

// Row i contains the permitted second takes after taking i. A single
// exchange uses one placeholder column, independent of the spinner table.
using HazardRows = std::array<unsigned,PHOrbBasicTypes>;
struct HazardTakes {
    unsigned first = 0, second = 0, wait = UINT32_MAX, coverage = 0;
};

unsigned HazardExchangeWait(unsigned table, unsigned take, const PHOrbTimedFishingTiming &timing) {
    return PHOrbHazardEntryWaitFrames(table,take,timing) + timing.spinnerPeriodFrames + 1;
}

// Waiting for a superset can only shorten the longest gap. For each first
// mask, intersect its rows to get the widest legal second mask. Selecting
// unrelated passing pairs by union would authorize unverified combinations.
void ChooseHazardTakes(const HazardRows &rows, bool pair, unsigned table,
    const PHOrbTimedFishingTiming &timing, HazardTakes &best) {
    unsigned available = 0;
    for (unsigned i = 0; i < PHOrbBasicTypes; ++i) if (rows[i]) available |= 1u << i;
    for (unsigned first = available; first; first = (first - 1) & available) {
        unsigned second = 0;
        if (pair) {
            second = table;
            for (unsigned bits = first; bits && second; bits &= bits - 1) second &= rows[__builtin_ctz(bits)];
            if (!second) continue;
        }
        unsigned wait = HazardExchangeWait(table,first,timing);
        if (pair) wait += HazardExchangeWait(table,second,timing);
        const unsigned coverage = Count(first) * (pair ? Count(second) : 1u);
        if (wait < best.wait || (wait == best.wait && coverage > best.coverage))
            best = {first,second,wait,coverage};
        if (!pair || (first == table && second == table)) break;
    }
}

struct HazardPlan {
    unsigned first, second;
    HazardRows possible{};
    unsigned representativeSteps[PHOrbBasicTypes][PHOrbBasicTypes]{};
    unsigned steps = 0, restrictedSteps = 0, comboUpper = 0;
};

// A hazard leaves the fixed inventory, a new basic orb enters it, and the
// spinner can still show any enabled color at release. Check this for every
// untouched phase before giving a plan any beam time. A shortage of one or
// two required hearts therefore forces that many heart-only entry masks.
void CheckHazardInventory(HazardPlan &plan, Inventory fixed, const PHOrbBoard &board, const Context &context,
    const PHOrbSolveOptions &options, const PHOrbTimedFishingTiming &timing, const PHOrbEvaluation *baseline,
    const std::atomic_bool &cancel, Clock::time_point deadline) {
    const unsigned table = board.spinnerColors, count = plan.second ? 2 : 1;
    const unsigned fullWait = count * HazardExchangeWait(table,table,timing);
    if (PHOrbFishingStepLimitForWait(count,fullWait,timing,options.steps) < 2 * count) return;
    --fixed[plan.first];
    if (plan.second) --fixed[plan.second];
    for (unsigned a = table; a; a &= a - 1) {
        const unsigned first = unsigned(__builtin_ctz(a));
        const unsigned firstWait = HazardExchangeWait(table,a,timing);
        for (unsigned b = plan.second ? table : 1u; b; b &= b - 1) {
            if (cancel.load(std::memory_order_relaxed) || Clock::now() >= deadline) return;
            const unsigned second = unsigned(__builtin_ctz(b));
            auto taken = fixed;
            ++taken[first];
            if (plan.second) ++taken[second];
            unsigned upper = 0;
            if (!AssistInventoryPasses(taken,board,context,unsigned(options.fishCell),upper) ||
                (baseline && upper < baseline->combos)) continue;
            plan.possible[first] |= 1u << second;
            plan.comboUpper = std::max(plan.comboUpper,upper);
            // The lowest enabled color of every legal mask is sufficient
            // to guide its path. If these colors were the lowest, a and b
            // would be their widest possible masks, even for sparse tables.
            const unsigned wait = firstWait + (plan.second ? HazardExchangeWait(table,b,timing) : 0u);
            plan.representativeSteps[first][second] = PHOrbFishingStepLimitForWait(count,wait,timing,options.steps);
        }
    }
    HazardTakes fastest;
    ChooseHazardTakes(plan.possible,plan.second != 0,table,timing,fastest);
    if (!fastest.coverage) return;
    plan.steps = PHOrbFishingStepLimitForWait(count,fastest.wait,timing,options.steps);
    // Excluding even one enabled color costs at least one extra period.
    // The step limit already enforces requiredFrames < remainingFrames.
    plan.restrictedSteps = PHOrbFishingStepLimitForWait(count,fullWait + timing.spinnerPeriodFrames,
        timing,options.steps);
}

// Follow each taken token from the cell immediately before its entry. It
// can move during transport to the next donor or anywhere in the suffix.
// Neither token can be held or returned as a hazard, so both stay distinct.
using HazardTakeCells = std::array<uint8_t,PHOrbRouteMaxHazardReturns>;
HazardTakeCells HazardTokenPositions(const AssistFishingNode &node) {
    HazardTakeCells cells{};
    for (unsigned i = 0; i < node.entries; ++i) {
        const unsigned entry = node.exchanges[i].entry;
        cells[i] = node.drag.path[entry - 1];
        for (unsigned step = entry + 1; step < node.drag.length; ++step)
            if (node.drag.path[step] == cells[i]) cells[i] = node.drag.path[step - 1];
    }
    return cells;
}

constexpr auto HazardImprovementTime = std::chrono::milliseconds(40);
struct HazardSearch {
    const PHOrbBoard &board;
    const PHOrbSolveOptions &options;
    const PHOrbTimedFishingTiming &timing;
    const std::atomic_bool &cancel;
    Clock::time_point start, deadline;
    MultiFishingScoring &scoring;
    EvaluationCache &projections;
    const Context &context;
    PHOrbRoute &route;
    PHOrbEvaluation &quality;
    const PHOrbEvaluation *baseline;
    uint8_t &depth;
    bool improved = false;

    bool stopped() const {
        return cancel.load(std::memory_order_relaxed) || Clock::now() >= deadline;
    }
    bool eligible(const PHOrbEvaluation &value) const {
        return value.goalsMet && value.hazardsSafe && (!baseline || PHOrbImprovesHazards(value,*baseline)) &&
            (!improved || (value.combos > quality.combos && value.remainingHazards <= quality.remainingHazards &&
                PHOrbPreservesHazardQuality(value,quality)));
    }
};

// Each passing product needs a common poison policy (no poison or a heart
// four throughout) and, for an optional return, one common strict improvement.
// Phase maxima may occur on different takes. Testing each pair alone would
// let different improvements disappear when those pairs are combined.
struct HazardOutcomes {
    HazardRows poisonFree{}, heartFour{}, fewerRemaining{}, lessPoison{}, lessMortal{};
    std::array<HazardRows,PHOrbMaxCells / 3 + 1> byCombo{};
    unsigned levels = 0;

    void include(const HazardSearch &search, const PHOrbEvaluation &value, unsigned first, unsigned second) {
        const unsigned bit = 1u << second;
        if (!value.poisonErased) poisonFree[first] |= bit;
        if (value.heartFours) heartFour[first] |= bit;
        const auto *baseline = search.baseline;
        if (!baseline || value.remainingHazards < baseline->remainingHazards) fewerRemaining[first] |= bit;
        if (baseline && value.poisonErased < baseline->poisonErased) lessPoison[first] |= bit;
        if (baseline && value.mortalPoisonErased < baseline->mortalPoisonErased) lessMortal[first] |= bit;
        const unsigned combos = search.options.goals.count ? 0 : value.combos;
        byCombo[combos][first] |= bit;
        levels |= 1u << combos;
    }

    HazardTakes choose(const HazardSearch &search, unsigned moves, unsigned count) const {
        HazardRows enough{};
        for (unsigned level = byCombo.size(); level-- > 0;) {
            if (!(levels & (1u << level))) continue;
            for (unsigned i = 0; i < PHOrbBasicTypes; ++i) enough[i] |= byCombo[level][i];
            HazardTakes best;
            for (const auto *safe : {&poisonFree,&heartFour}) {
                for (const auto *better : {&fewerRemaining,&lessPoison,&lessMortal}) {
                    HazardRows allowed{};
                    for (unsigned i = 0; i < PHOrbBasicTypes; ++i) allowed[i] = enough[i] & (*safe)[i] & (*better)[i];
                    ChooseHazardTakes(allowed,count == 2,search.board.spinnerColors,search.timing,best);
                }
            }
            if (best.coverage && PHOrbFishingBudget(moves,count,best.wait,search.timing).fits) return best;
        }
        return {};
    }
};

bool CertifyHazardPath(HazardSearch &search, const AssistFishingNode &node, const HazardTakes &takes) {
    PHOrbRoute trial{};
    trial.count = node.drag.length; trial.diagonal = search.options.diagonal;
    std::copy_n(node.drag.path.begin(),trial.count,trial.cells);
    trial.fishing = true; trial.fishCell = uint8_t(search.options.fishCell); trial.fishingExchangeCount = node.entries;
    for (unsigned i = 0; i < node.entries; ++i) {
        const auto &change = node.exchanges[i];
        const unsigned colors = i ? takes.second : takes.first;
        trial.hazardTakeColors[i] = uint8_t(colors);
        trial.fishingExchanges[i] = {change.entry,change.exit,uint8_t(__builtin_ctz(colors)),change.leave};
    }
    trial.fishColor = trial.fishingExchanges[0].take;
    PHOrbEvaluation checked{};
    if (!PHOrbHazardFishingReservation(search.board.spinnerColors,trial,search.timing).fits || search.stopped() ||
        !PHOrbEvaluateRoute(search.board,trial,search.options,checked,trial.thornDamage,trial.thornContacts) ||
        !search.eligible(checked) || search.stopped()) return false;
    PHOrbApplyAttackQualityEvaluation(trial,checked,search.options.goals);
    const auto now = Clock::now();
    const auto elapsed = uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(now - search.start).count());
    trial.firstSolutionMicros = search.route.count ? search.route.firstSolutionMicros : elapsed;
    trial.lastImprovementMicros = elapsed;
    search.route = trial;
    search.quality = checked;
    if (!search.improved) search.deadline = std::min(search.deadline,now + HazardImprovementTime);
    search.improved = true;
    return true;
}

// All variants of this layout share the same two token positions. After
// one full path replay, only those cells vary with the take colors. The
// projected release phase is a necessary condition, never the proof.
bool CheckHazardLayout(HazardSearch &search, const HazardPlan &plan, const AssistFishingNode &node,
    const HazardTakeCells &positions, bool fullOnly) {
    HazardOutcomes passing;
    auto cells = node.drag.cells;
    for (unsigned first = 0; first < PHOrbBasicTypes; ++first) {
        if (!plan.possible[first]) continue;
        cells[positions[0]] = uint8_t(first);
        for (unsigned bits = plan.possible[first]; bits; bits &= bits - 1) {
            if (search.stopped()) return false;
            const unsigned second = unsigned(__builtin_ctz(bits));
            if (plan.second) cells[positions[1]] = uint8_t(second);
            const auto value = search.scoring.score(cells).result;
            if (search.eligible(value)) {
                if (!fullOnly) passing.include(search,value,first,second);
            } else if (fullOnly) return false;
        }
    }
    const auto table = search.board.spinnerColors;
    const auto takes = fullOnly ? HazardTakes{table,plan.second ? table : 0u} :
        passing.choose(search,node.drag.length - 1,node.entries);
    return takes.first && CertifyHazardPath(search,node,takes);
}

// A completed delivery itself can be the solution. Otherwise extend the
// same drag, keeping the spinner closed and all original goal predicates.
void SearchHazardSuffix(HazardSearch &search, const HazardPlan &plan,
    const std::vector<PHOrbRoute> &paths, AssistFishingScratch &scratch) {
    const auto &board = search.board;
    const auto &options = search.options;
    const unsigned size = board.width * board.height;
    auto &next = scratch.next;
    // Selection and expansion use these sets at disjoint times. During
    // expansion, try all colors only once for a common projected layout.
    auto &visited = scratch.visited;
    auto &certified = scratch.layouts;
    const auto consider = [&](AssistFishingNode &child) {
        auto &drag = child.drag;
        const unsigned moves = drag.length - 1;
        const unsigned first = child.exchanges[0].take;
        const unsigned second = plan.second ? child.exchanges[1].take : 0u;
        if (moves > plan.representativeSteps[first][second]) return false;
        const auto positions = HazardTokenPositions(child);
        const bool fullOnly = moves > plan.restrictedSteps;
        // Equal visible colors do not identify which orb can vary. Include
        // both displaced positions in order, and preserve different clocks
        // when approaches of unequal length share a suffix depth.
        const unsigned tokenKey = (unsigned(positions[0]) << 8) | (unsigned(positions[1]) << 16);
        const auto key = (Hash(drag,size) ^ tokenKey ^ moves) * UINT64_C(1099511628211);
        if (!visited.insert(key)) return false;
        search.depth = std::max(search.depth,uint8_t(moves));
        drag.score = search.projections.scoreFor(1,drag.cells,size,[&] { return EvaluateStatic(drag.cells,search.context); });
        if (search.eligible(drag.score.result)) {
            auto common = drag;
            for (unsigned i = 0; i < child.entries; ++i) common.cells[positions[i]] = 0;
            const auto layout = (Hash(common,size) ^ tokenKey ^ moves) * UINT64_C(1099511628211);
            if (certified.insert(layout) && CheckHazardLayout(search,plan,child,positions,fullOnly) &&
                (options.goals.count || search.quality.combos >= plan.comboUpper)) return true;
        }
        if (moves < std::min(plan.steps,plan.representativeSteps[first][second])) next.push_back(child);
        return false;
    };
    next.clear(); visited.clear(); certified.clear();
    for (const auto &path : paths) {
        if (search.stopped()) return;
        PHOrbBoard replay{};
        if (!PHOrbReplay(&board,&path,path.count - 1,&replay)) continue;
        AssistFishingNode child;
        child.entries = path.fishingExchangeCount;
        for (unsigned i = 0; i < child.entries; ++i) {
            const auto &change = path.fishingExchanges[i];
            child.exchanges[i] = {change.entry,change.exit,change.take,change.leave};
        }
        auto &drag = child.drag;
        drag.length = path.count;
        drag.fished = drag.masterMulti = true; drag.masterTakes = child.entries;
        std::copy_n(replay.types,size,drag.cells.begin());
        std::copy_n(path.cells,path.count,drag.path.begin());
        const auto positions = HazardTokenPositions(child);
        for (unsigned first = 0; first < PHOrbBasicTypes; ++first) {
            if (!plan.possible[first]) continue;
            drag.cells[positions[0]] = child.exchanges[0].take = uint8_t(first);
            for (unsigned bits = plan.possible[first]; bits; bits &= bits - 1) {
                if (plan.second) drag.cells[positions[1]] = child.exchanges[1].take = uint8_t(__builtin_ctz(bits));
                if (search.stopped() || consider(child)) return;
            }
        }
    }
    while (!next.empty() && !search.stopped()) {
        SelectAssistFishingBeam(scratch,options.beam,unsigned(options.fishCell),options,search.context,true);
        next.clear(); visited.clear(); certified.clear();
        for (const auto &parent : scratch.beam) {
            const auto &drag = parent.drag;
            const unsigned held = drag.path[drag.length - 1];
            Bits moves = MoveNeighbours(Bits(1) << held,search.context) & ~(board.spinnerMask | board.tapeMask);
            for (; moves; moves &= moves - 1) {
                if (search.stopped()) return;
                const unsigned target = unsigned(__builtin_ctzll(moves));
                if (target == drag.path[drag.length - 2]) continue;
                auto child = parent;
                std::swap(child.drag.cells[held],child.drag.cells[target]);
                child.drag.path[child.drag.length++] = uint8_t(target);
                if (consider(child)) return;
            }
        }
    }
}

void SearchHazardOrder(HazardSearch &search, const HazardPlan &plan, AssistFishingScratch &scratch, uint8_t &passes) {
    const auto &board = search.board;
    PHOrbRoute seed{};
    seed.diagonal = search.options.diagonal; seed.fishing = true; seed.fishCell = uint8_t(search.options.fishCell);
    seed.fishColor = uint8_t(__builtin_ctz(board.spinnerColors));
    std::vector<PHOrbRoute> paths;
    const unsigned firstSteps = plan.steps - (plan.second ? 2 : 0);
    // At most eight distinct neighbors give 56 ordered pairs.
    HazardApproaches(board,search.context,seed,plan.first,firstSteps,56,search.cancel,search.deadline,paths);
    if (!plan.second && firstSteps > 2 && !paths.empty())
        HazardApproaches(board,search.context,seed,plan.first,firstSteps,56,search.cancel,search.deadline,paths,true);
    if (plan.second) {
        std::vector<PHOrbRoute> pairs;
        const auto extend = [&](const PHOrbRoute &prefix) {
            HazardApproaches(board,search.context,prefix,plan.second,plan.steps,3,search.cancel,search.deadline,pairs);
        };
        if (search.route.count && unsigned(search.route.count) + 1 <= plan.steps) extend(search.route);
        for (const auto &path : paths) {
            if (search.stopped()) return;
            extend(path);
        }
        paths.swap(pairs);
    }
    if (paths.empty() || search.stopped()) return;
    ++passes;
    SearchHazardSuffix(search,plan,paths,scratch);
}
}

PHOrbSolveStatus PHOrbSolveHazardFishing(const PHOrbBoard &board, const PHOrbSolveOptions &options,
    const PHOrbTimedFishingTiming &timing, const std::atomic_bool &cancel, PHOrbRoute &route,
    const PHOrbEvaluation *baseline) noexcept {
    route = {};
    if (!HazardFishingSupported(board,options,options.fishCell) || !AssistTimingValid(timing) ||
        !options.steps || options.steps > PHOrbMaxSteps || !options.beam || options.beam > 512 ||
        !options.milliseconds || options.milliseconds > PHOrbMaxSearchMilliseconds ||
        !PHOrbHazardEntryWaitFrames(board.spinnerColors,board.spinnerColors,timing)) return PHOrbSolveStatus::Invalid;
    if (cancel.load(std::memory_order_relaxed)) return PHOrbSolveStatus::Cancelled;
    if (baseline && (!baseline->goalsMet || !baseline->hazardsSafe ||
        (!baseline->remainingHazards && !baseline->poisonErased))) return PHOrbSolveStatus::NoRoute;
    try {
        const auto start = Clock::now(), deadline = start + std::chrono::milliseconds(options.milliseconds);
        const unsigned size = board.width * board.height;
        Inventory fixed{}, donors{};
        for (unsigned i = 0; i < size; ++i) {
            if (!(board.spinnerMask & (Bits(1) << i))) ++fixed[board.types[i]];
            if (PHOrbCanReturnHazard(&board,i)) ++donors[board.types[i]];
        }
        auto ranking = options;
        ranking.attack.masterTiming.known = false;
        MultiFishingScoring scoring(board,ranking);
        const auto &context = scoring.select(options.goals);
        if (context.impossibleShape < PHOrbMaxGoals) return PHOrbSolveStatus::IncompatibleGoals;
        // A residual shortage of bombs cannot be fixed by a suffix. Within
        // each priority try returning one first, then a second if worthwhile.
        constexpr unsigned returns[] = {0,PHOrbBomb,PHOrbMortalPoison,PHOrbPoison,PHOrbJammer};
        std::vector<HazardPlan> plans;
        for (unsigned first : returns) if (first && donors[first]) {
            for (unsigned second : returns) {
                if (second > first || (second && donors[second] <= unsigned(first == second))) continue;
                if (cancel.load(std::memory_order_relaxed)) return PHOrbSolveStatus::Cancelled;
                if (Clock::now() >= deadline) break;
                const unsigned left = fixed[PHOrbBomb] - unsigned(first == PHOrbBomb) - unsigned(second == PHOrbBomb);
                if (left && (left < std::max(3u,unsigned(board.minMatch)) || (board.unmatchableColors & (1u << PHOrbBomb)))) continue;
                HazardPlan plan{first,second};
                CheckHazardInventory(plan,fixed,board,context,ranking,timing,baseline,cancel,deadline);
                if (plan.steps >= (second ? 4u : 2u)) plans.push_back(plan);
            }
        }
        if (cancel.load(std::memory_order_relaxed)) return PHOrbSolveStatus::Cancelled;
        if (plans.empty()) {
            const auto end = Clock::now();
            route.elapsedMS = uint32_t(std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count());
            route.deadlineReached = end >= deadline;
            return PHOrbSolveStatus::NoRoute;
        }
        EvaluationCache projections(true);
        AssistFishingScratch scratch(options.beam,options.beam * (options.diagonal ? 8 : 4));
        PHOrbEvaluation quality{};
        uint8_t depth = 0, passes = 0;
        auto searchDeadline = deadline;
        for (size_t p = 0; p < plans.size(); ++p) {
            const auto now = Clock::now();
            if (cancel.load(std::memory_order_relaxed) || now >= searchDeadline) break;
            const auto &plan = plans[p];
            if (route.count && (plan.first != route.fishingExchanges[0].leave || !plan.second ||
                (!quality.remainingHazards && !quality.poisonErased))) break;
            if (route.count && plan.comboUpper < quality.combos) continue;
            const auto until = p + 1 == plans.size() ? searchDeadline : now + (searchDeadline - now) / 2;
            const auto retained = quality;
            HazardSearch search{board,ranking,timing,cancel,start,until,scoring,projections,context,route,quality,
                route.count ? &retained : baseline,depth};
            // Priority ranks inventories, but a fixed start or tape can
            // force the lower-priority exit first. Reuse the same inventory
            // and reserve a quarter of this slice only until a route exists.
            const bool tryReverse = !route.count && plan.second && plan.first != plan.second;
            if (tryReverse) search.deadline -= (until - now) / 4;
            SearchHazardOrder(search,plan,scratch,passes);
            if (tryReverse && !search.improved) {
                auto reverse = plan;
                std::swap(reverse.first,reverse.second);
                search.deadline = until;
                if (!search.stopped()) SearchHazardOrder(search,reverse,scratch,passes);
            }
            if (search.improved && plan.second) break;
            // Empty-goal Combo improvements and all optional second donors
            // share one short tail, inside the original search deadline.
            if (search.improved) searchDeadline = std::min(deadline,
                start + std::chrono::microseconds(route.firstSolutionMicros) + HazardImprovementTime);
        }
        if (cancel.load(std::memory_order_relaxed)) { route = {}; return PHOrbSolveStatus::Cancelled; }
        const auto end = Clock::now();
        route.elapsedMS = uint32_t(std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count());
        route.deadlineReached = end >= deadline; route.searchPasses = passes; route.exploredDepth = depth;
        route.evaluationCalls = scoring.calls() + projections.calls;
        route.evaluationCacheHits = scoring.hits() + projections.hits;
        route.evaluated = route.evaluationCalls + route.evaluationCacheHits;
        return route.count ? PHOrbSolveStatus::Solved : PHOrbSolveStatus::NoRoute;
    } catch (...) { route = {}; return PHOrbSolveStatus::Failed; }
}
