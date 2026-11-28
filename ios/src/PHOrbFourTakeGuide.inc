unsigned FourTakeGoal(const PHOrbBoard &board, const PHOrbSolveOptions &options, const Inventory &fixed) {
    const unsigned colors = FishingExactPairColors(board,options);
    if (!colors || !(board.spinnerColors & ~colors) || Count(board.spinnerMask) > 2 || board.unmatchableColors ||
        options.fixedBoard.mode != PHOrbFixedBoardMode::Normal || options.fixedBoard.firstColors ||
        options.fixedBoard.requireHeartFour) return PHOrbMaxGoals;
    for (unsigned cell = 0; cell < unsigned(board.width) * board.height; ++cell)
        if (board.types[cell] >= PHOrbBasicTypes || (board.flags[cell] & (PHOrbFlagThorn | PHOrbFlagLocked))) return PHOrbMaxGoals;
    const unsigned goal = options.goals.items[0].kind == PHOrbGoalFour ? 0 : 1;
    const unsigned color = unsigned(__builtin_ctz(options.goals.items[goal].colors));
    return !fixed[color] && (board.spinnerColors & (1u << color)) ? goal : unsigned(PHOrbMaxGoals);
}

class FourTakeGuide {
    struct Hint { unsigned value = 0; uint16_t layout = 0; bool neutralHit = false; };
    struct Entry { Bits mask = UINT64_MAX; Hint hint{}; };
    static constexpr unsigned Slots = 512;
    unsigned _four, _colors[2];
    std::array<uint8_t,PHOrbMaxCells> _sourceDistance{};
    std::vector<Entry> _cache;

    Hint hint(const Context &context, unsigned goal, Bits mask) {
        const unsigned slot = unsigned(((mask ^ (mask >> 19)) * UINT64_C(0x9e3779b97f4a7c15)) >> 55);
        auto &entry = _cache[goal * Slots + slot];
        if (entry.mask == mask) return entry.hint;
        Hint best;
        const Bits marked = MarkedRuns(mask,context);
        const Bits possibleSpinners = (context.fishColors & (1u << _colors[goal])) ? context.dynamicSpinners : 0;
        const bool four = goal == _four, pending = four && Count(mask) < 4;
        const unsigned size = four ? 4 : 5;
        for (unsigned index = 0; index < context.patterns[goal].size(); ++index) {
            const auto &pattern = context.patterns[goal][index];
            if (pattern.cells & context.dynamicSpinners) continue;
            const Bits holes = pattern.cells & ~mask;
            if (holes & context.blocked) continue;
            best.neutralHit |= !holes && !(marked & pattern.border);
            unsigned cost = 3 * Count(holes);
            if (holes && 3072 * size / (size + cost) <= best.value) continue;
            const Bits worstMarked = MarkedRuns(mask | pattern.cells | possibleSpinners,context);
            cost += 2 * Count(worstMarked & pattern.border);
            if (four) {
                const Bits donors = mask & ~pattern.cells & ~context.blocked;
                for (Bits left = holes; left; left &= left - 1) {
                    const unsigned cell = unsigned(__builtin_ctzll(left));
                    unsigned distance = pending ? _sourceDistance[cell] - 1u : unsigned(PHOrbMaxCells);
                    for (unsigned step = 1; step < distance && step <= context.distanceDepth[cell]; ++step)
                        if (context.distanceMasks[cell][step] & donors) { distance = step; break; }
                    cost += distance;
                }
            }
            const unsigned value = cost ? 3072 * size / (size + cost) : 4096;
            if (value > best.value) { best.value = value; best.layout = uint16_t(index + 1); }
            if (best.value == 4096) break;
        }
        entry = {mask,best}; return best;
    }
public:
    FourTakeGuide(const Context &context, unsigned four, unsigned fish) : _four(four), _cache(2 * Slots) {
        for (unsigned goal = 0; goal < 2; ++goal) _colors[goal] = unsigned(__builtin_ctz(context.goals.items[goal].colors));
        _sourceDistance.fill(PHOrbMaxCells); _sourceDistance[fish] = 0;
        for (unsigned step = 1; step <= context.distanceDepth[fish]; ++step)
            for (Bits cells = context.distanceMasks[fish][step]; cells; cells &= cells - 1)
                _sourceDistance[unsigned(__builtin_ctzll(cells))] = uint8_t(step);
    }
    bool rank(AssistFishingNode &node, const Context &context) {
        Bits masks[2]{};
        for (Bits fixed = context.boardMask & ~context.dynamicSpinners; fixed; fixed &= fixed - 1) {
            const unsigned cell = unsigned(__builtin_ctzll(fixed));
            for (unsigned goal = 0; goal < 2; ++goal)
                if (node.drag.cells[cell] == _colors[goal]) masks[goal] |= Bits(1) << cell;
        }
        const auto first = hint(context,0,masks[0]), second = hint(context,1,masks[1]);
        const unsigned pending = node.takeLeft[_colors[_four]], current = node.drag.path[node.drag.length - 1];
        const unsigned travel = pending ? _sourceDistance[current] : 0;
        auto &score = node.drag.score; score = {};
        score.layouts[0] = first.layout; score.layouts[1] = second.layout;
        score.progress = first.value + second.value + std::min(first.value,second.value) +
            192 * (4 - pending) + 24 * (PHOrbMaxCells - travel);
        return first.neutralHit && second.neutralHit;
    }
};
