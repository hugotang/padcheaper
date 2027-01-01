// Guide a real take toward a straight four and isolated columns of another
// color. A per-goal hint cannot see where the missing orbs will come from,
// or that the two best columns might occupy the only usable four.
class FishingColumnGuide {
    struct Layout { Bits four, columns, border; };
    std::vector<Layout> _layouts;
    const Context &_context;
    unsigned _source, _fourColor = 0, _columnColor = 0;
    bool _packed = false, _needsExtraGroup = false;

    unsigned distance(unsigned from, Bits targets) const {
        if (targets & (Bits(1) << from)) return 0;
        for (unsigned d = 1; d <= _context.distanceDepth[from]; ++d)
            if (_context.distanceMasks[from][d] & targets) return d;
        return PHOrbMaxCells;
    }

    // Wrong cells already pay for one move. The nearest hole is only a
    // ranking hint. Several donors may point at the same hole here.
    unsigned extraDistance(Bits donors, Bits holes) const {
        unsigned extra = 0;
        for (; donors; donors &= donors - 1) extra += distance(unsigned(__builtin_ctzll(donors)),holes) - 1;
        return extra;
    }

    unsigned pendingDistance(Bits holes, unsigned pending) const {
        unsigned extra = 0;
        for (unsigned d = 1; d <= _context.distanceDepth[_source] && pending; ++d) {
            const unsigned filled = std::min(pending,Count(_context.distanceMasks[_source][d] & holes));
            extra += (d - 1) * filled;
            pending -= filled;
        }
        return extra;
    }

public:
    FishingColumnGuide(const Context &context, const PHOrbBoard &board, const PHOrbAssistFishingPlan &plan,
        const Inventory &original, unsigned source, const std::atomic_bool &cancel, Clock::time_point deadline,
        PHOrbMultiFishingResult &stats) : _context(context), _source(source) {
        if (!plan.exchangeCount || plan.geometryExtraExchanges || Count(context.dynamicSpinners) != 1 ||
            context.unmatchable || context.fixedBoard.mode != PHOrbFixedBoardMode::Normal) return;
        auto remaining = original;
        for (unsigned c = 0; c < PHOrbBasicTypes; ++c) remaining[c] = original[c] + plan.take[c] - plan.leave[c];
        unsigned four = PHOrbMaxGoals, column = PHOrbMaxGoals, count = 0;
        for (unsigned g = 0; g < plan.goals.count; ++g) {
            const auto &goal = plan.goals.items[g];
            if (Count(goal.colors) != 1) continue;
            const unsigned c = unsigned(__builtin_ctz(goal.colors));
            if (goal.kind == PHOrbGoalFour && goal.count == 1 && plan.take[c] && remaining[c] == 4) {
                four = g; _fourColor = c;
            }
            if (PHOrbIsStrictColumn(&plan.goals,goal.kind) && goal.count > count) {
                column = g; _columnColor = c; count = goal.count;
            }
        }
        if (four == PHOrbMaxGoals || column == PHOrbMaxGoals || _fourColor == _columnColor) return;
        _needsExtraGroup = context.fixedDemand[_columnColor].groups > count;
        remaining[_fourColor] -= 4;
        if (remaining[_columnColor] < count * context.height) return;
        remaining[_columnColor] -= count * context.height;
        unsigned fill = 0, colors = 0;
        for (unsigned c = 0; c < PHOrbTypes; ++c) if (remaining[c]) { fill = c; ++colors; }
        _packed = colors <= 1 && !remaining[_columnColor];

        // Every exchange path stays in the source's connected component.
        // Taped cells and disconnected pockets must keep their original orbs.
        const Bits fixed = context.boardMask & ~context.reachable[source];
        Bits fixedFours = 0, fixedColumns = 0;
        for (Bits mask = fixed; mask; mask &= mask - 1) {
            const unsigned cell = unsigned(__builtin_ctzll(mask));
            if (board.types[cell] == _fourColor) fixedFours |= Bits(1) << cell;
            if (board.types[cell] == _columnColor) fixedColumns |= Bits(1) << cell;
        }

        // At most seven column positions. When the residual inventory is one
        // color the masks determine the whole board, including any other
        // required columns. Discard projections that fail a release phase.
        const auto &columns = context.patterns[column];
        if (columns.size() > context.width) return;
        for (unsigned subset = 1; subset < (1u << columns.size()); ++subset) {
            if (Count(subset) != count) continue;
            Bits cells = 0, border = 0;
            for (unsigned i = 0; i < columns.size(); ++i) if (subset & (1u << i)) {
                cells |= columns[i].cells; border |= columns[i].border;
            }
            if (cells & (context.dynamicSpinners | border)) continue;
            if ((cells & fixed & ~fixedColumns) || (_packed && (fixedColumns & ~cells))) continue;
            for (const auto &line : context.patterns[four]) {
                if (line.cells & (cells | context.dynamicSpinners)) continue;
                if ((line.cells & fixed) != fixedFours) continue;
                if (cancel.load(std::memory_order_relaxed)) return;
                if (Clock::now() >= deadline) { stats.columnGuideDeadlineReached = true; return; }
                if ((context.spinnerColors & (1u << _fourColor)) &&
                    (MarkedRuns(line.cells | context.dynamicSpinners,context) & line.border)) continue;
                if (_packed) {
                    Cells projected{};
                    for (unsigned i = 0; i < context.width * context.height; ++i) {
                        const Bits bit = Bits(1) << i;
                        projected[i] = uint8_t(bit & cells ? _columnColor : bit & line.cells ? _fourColor : fill);
                    }
                    ++stats.columnGuideProjections;
                    if (!Evaluate(projected,context).result.goalsMet) continue;
                }
                _layouts.push_back({line.cells,cells,border});
            }
        }
    }

    bool available() const { return !_layouts.empty(); }

    bool rank(AssistFishingNode &node) const {
        const auto &drag = node.drag;
        const unsigned current = drag.path[drag.length - 1], pending = node.takeLeft[_fourColor];
        const Bits cursor = Bits(1) << current;
        Bits fours = 0, columns = 0;
        for (Bits cells = _context.boardMask & ~_context.dynamicSpinners; cells; cells &= cells - 1) {
            const unsigned cell = unsigned(__builtin_ctzll(cells));
            if (drag.cells[cell] == _fourColor) fours |= Bits(1) << cell;
            if (drag.cells[cell] == _columnColor) columns |= Bits(1) << cell;
        }
        // The held orb can fill the last hole for free. Count it for a real
        // terminal check, but keep it out of the stationary donor estimate.
        bool hit = false;
        unsigned best = UINT_MAX;
        for (const auto &layout : _layouts) {
            hit |= !(layout.four & ~fours) && !(layout.columns & ~columns);
            const Bits holes = layout.four & ~(fours & ~cursor);
            const Bits off = fours & ~cursor & ~layout.four;
            const Bits gaps = layout.columns & ~(columns & ~cursor);
            unsigned cost = 4 * (Count(off) + Count(gaps));
            if (cost >= best) continue;
            if (_packed) {
                if (gaps) cost += 3 * extraDistance(columns & ~cursor & ~layout.columns,gaps);
            } else {
                Bits projected = (columns & ~cursor & ~layout.four) | layout.columns;
                if (_context.spinnerColors & (1u << _columnColor)) projected |= _context.dynamicSpinners;
                cost += 2 * Count(MarkedRuns(projected,_context) & layout.border);
                // A second same-color group must survive outside the isolated
                // column. Give no credit here for a transient spinner color.
                if (_needsExtraGroup && !MarkedRuns(columns & ~(layout.columns | layout.border | layout.four),_context))
                    cost += 2;
            }
            if (cost >= best) continue;
            cost += 3 * (extraDistance(off,holes) + pendingDistance(holes,pending));
            if (pending) cost += distance(_source,cursor);
            else {
                if (drag.cells[current] == _fourColor) cost += distance(current,holes);
                if (off) cost += 2 * distance(current,off | gaps);
            }
            best = std::min(best,cost);
        }
        node.drag.score.progress = UINT_MAX - best;
        return hit;
    }
};
