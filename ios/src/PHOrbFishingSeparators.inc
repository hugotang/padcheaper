// Necessary first-removal separator counts, not a layout or route proof.
// An exact T cannot touch another marked orb of its own color. Every native
// triple touching its border must therefore contain a different color.
// Reserve the requested other-color Four, then pack disjoint remaining triple
// clauses: each needs a distinct additional separator. Take the weakest bound
// over ALL T/Four placements; ignoring movement/spinner restrictions is safe.
unsigned FishingExactPairColors(const PHOrbBoard &board, const PHOrbSolveOptions &options) {
    if (!((board.width == 6 && board.height == 5) || (board.width == 5 && board.height == 4)) ||
        (board.minErase && board.minErase != 3) || board.minMatch > 3 || options.goals.count != 2) return 0;
    int t = -1, four = -1;
    for (unsigned g = 0; g < options.goals.count; ++g) {
        const auto &goal = options.goals.items[g];
        if (goal.count != 1 || goal.length || Count(goal.colors) != 1 || goal.colors > 32) return 0;
        if (goal.kind == PHOrbGoalT) t = int(g);
        else if (goal.kind == PHOrbGoalFour) four = int(g);
    }
    return t >= 0 && four >= 0 && options.goals.items[t].colors != options.goals.items[four].colors ?
        options.goals.items[t].colors | options.goals.items[four].colors : 0;
}
std::array<unsigned,PHOrbBasicTypes> FishingSeparatorMinimum(const PHOrbBoard &board,
    const PHOrbSolveOptions &options, const std::atomic_bool *cancel = nullptr,
    Clock::time_point deadline = Clock::time_point::max()) {
    std::array<unsigned,PHOrbBasicTypes> minimum{};
    if (!FishingExactPairColors(board,options)) return minimum;
    const unsigned t = options.goals.items[0].kind == PHOrbGoalT ? 0 : 1, four = 1 - t;
    const auto context = MakeContext(board,options.goals,false);
    std::vector<Bits> triples;
    for (unsigned axis = 0; axis < 2; ++axis) {
        Bits starts = context.runStarts[axis]; const unsigned stride = axis ? board.width : 1;
        while (starts) {
            const Bits first = starts & (~starts + 1); starts &= starts - 1;
            triples.push_back(first | (first << stride) | (first << (2 * stride)));
        }
    }
    unsigned weakest = PHOrbMaxCells;
    for (const auto &shape : context.patterns[t]) for (const auto &heart : context.patterns[four]) {
        // An incomplete minimum over placements could be too strong. Publish
        // no bound if cancelled/expired; never prune with partial evidence.
        if ((cancel && cancel->load(std::memory_order_relaxed)) || Clock::now() >= deadline) return {};
        if (shape.cells & heart.cells) continue;
        std::vector<Bits> clauses;
        for (Bits run : triples) if ((run & shape.border) && !(run & heart.cells))
            clauses.push_back(run & ~shape.cells);
        std::sort(clauses.begin(),clauses.end(),[](Bits a, Bits b) {
            return Count(a) != Count(b) ? Count(a) < Count(b) : a < b;
        });
        Bits used = 0; unsigned extra = 0;
        for (Bits clause : clauses) if (!(clause & used)) { used |= clause; ++extra; }
        weakest = std::min(weakest,4 + extra);
    }
    if (weakest < PHOrbMaxCells) minimum[unsigned(__builtin_ctz(options.goals.items[t].colors))] = weakest;
    return minimum;
}

unsigned FishingSeparatorDeficit(const Inventory &fixed, const PHOrbBoard &board, unsigned fish,
    const std::array<unsigned,PHOrbBasicTypes> &minimum) {
    unsigned deficit = 0, total = 0;
    for (unsigned n : fixed) total += n;
    for (unsigned color = 0; color < PHOrbBasicTypes; ++color) if (minimum[color]) {
        unsigned otherSpinners = PHOrbMaxCells;
        for (unsigned phase = 0; phase < PHOrbSpinnerVariants(&board); ++phase) {
            unsigned count = 0;
            for (unsigned i = 0; i < board.width * board.height; ++i)
                if (i != fish && (board.spinnerMask & (Bits(1) << i)))
                    count += PHOrbSpinnerType(&board,i,phase) != color;
            otherSpinners = std::min(otherSpinners,count);
        }
        const unsigned available = total - fixed[color] + otherSpinners +
            ((board.spinnerColors & (1u << color)) ? 0u : 1u);
        if (minimum[color] > available) deficit = std::max(deficit,minimum[color] - available);
    }
    return deficit;
}
