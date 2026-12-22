// 4P first-wave Combo recovery on a standard 6x5 board. Five disjoint
// triples of a single colour force alternating half-rows. The other halves
// can each supply one triple. The guide proposes drags, never release scores.
unsigned FiveGroupColor(const Cells &cells, const Context &context, const PHOrbSolveOptions &options) {
    if (!context.fourStandardBoard || !options.recoveryPasses || options.steps < 12 ||
        context.activity.preferLongMatchAttack || context.healing.target) return PHOrbBasicTypes;
    for (unsigned i = 0; i < context.goals.count; ++i) {
        const auto &goal = context.goals.items[i];
        if (goal.kind == PHOrbGoalCombo || goal.kind == PHOrbGoalColors) continue;
        if ((goal.kind != PHOrbGoalMatch && goal.kind != PHOrbGoalExact) || goal.length != 3) return PHOrbBasicTypes;
    }
    std::array<unsigned, PHOrbBasicTypes> counts{};
    for (unsigned i = 0; i < 30; ++i) ++counts[cells[i]];
    const auto most = std::max_element(counts.begin(), counts.end());
    return *most >= 15 && *most <= 19 ? unsigned(most - counts.begin()) : unsigned(PHOrbBasicTypes);
}

class FiveGroupGuide {
    using Layout = std::array<uint32_t, PHOrbBasicTypes>;
    struct Target { Layout colors; unsigned cost; };
    struct Drag {
        Layout colors;
        std::array<uint8_t, PHOrbMaxSteps + 1> path;
        unsigned held, cost, order;
    };
    struct DistanceEntry { uint32_t mask = UINT32_MAX; unsigned cost = 0; };
    const unsigned _color;
    const Context &_context;
    const std::atomic_bool &_cancel;
    const Clock::time_point _deadline;
    Layout _initial{};
    uint32_t _moves[30]{};
    unsigned _distance[30][30]{};
    std::vector<Target> _targets[2];
    std::vector<DistanceEntry> _cache;

    bool interrupted() const {
        return _cancel.load(std::memory_order_relaxed) || Clock::now() >= _deadline;
    }

    // Once the five triples are in place, the other colours may occupy
    // different half-rows than the target. Count aligned triples as a cheap
    // replay filter, leaving group connectivity and all goals to Evaluate.
    static unsigned filledHalfRows(const Layout &colors) {
        constexpr uint32_t starts = ((1u << 30) - 1) / 7; // Bits 0, 3, ..., 27.
        uint32_t triples = 0;
        for (uint32_t mask : colors) triples |= mask & (mask >> 1) & (mask >> 2);
        return Count(triples & starts);
    }

    // Already correct cells need no assignment. Use distinct donors, with
    // exact minimum distance for small sets and a bounded greedy prefix for
    // larger ones. Distances rank exploration only, even on taped boards.
    unsigned transport(uint32_t holes, uint32_t donors) const {
        if (!holes) return 0;
        const unsigned cell = unsigned(__builtin_ctz(holes));
        // Holes and donors are disjoint, so each transfer costs at least one.
        const unsigned minimum = Count(holes);
        holes &= holes - 1;
        const bool greedy = Count(donors) > 5;
        unsigned best = UINT32_MAX;
        uint32_t nearest = 0;
        for (uint32_t rest = donors; rest; rest &= rest - 1) {
            const uint32_t bit = rest & -rest;
            unsigned cost = _distance[cell][__builtin_ctz(rest)];
            if (!greedy && cost + minimum - 1 >= best) continue;
            if (!greedy) cost += transport(holes, donors ^ bit);
            if (cost < best) { best = cost; nearest = bit; }
            if (best == (greedy ? 1u : minimum)) break;
        }
        return greedy ? best + transport(holes, donors ^ nearest) : best;
    }

    unsigned cost(const Layout &colors, const Layout &goal, int cursor = -1, unsigned held = 0) {
        unsigned missing = 0, distance = 0;
        for (unsigned c = 0; c < PHOrbBasicTypes; ++c) {
            const uint32_t holes = goal[c] & ~colors[c];
            if (!holes) continue;
            missing += Count(holes);
            if (c == _color) distance += Count(holes);
            else {
                // Ranking layouts fixes the source. Searching one layout
                // fixes the destination. Cache only the side that varies.
                const uint32_t mask = cursor < 0 ? goal[c] : colors[c];
                auto &entry = _cache[512 * c + ((mask * 2654435761u) >> 23)];
                if (entry.mask != mask) entry = {mask, transport(holes, colors[c] & ~goal[c])};
                distance += entry.cost;
            }
        }
        if (!missing) return 0;
        unsigned cursorDistance = 0;
        if (cursor >= 0) {
            cursorDistance = _context.diagonal ? 6 : 10;
            for (uint32_t rest = goal[held] & ~colors[held]; rest; rest &= rest - 1)
                cursorDistance = std::min(cursorDistance, _distance[cursor][__builtin_ctz(rest)]);
        }
        return 4 * distance + missing + cursorDistance;
    }

    void offer(unsigned mirror, const Layout &goal) {
        for (unsigned c = 0; c < PHOrbBasicTypes; ++c)
            if (goal[c] & _context.blocked & ~_initial[c]) return;
        auto &targets = _targets[mirror];
        const unsigned merit = cost(_initial, goal);
        const auto position = std::upper_bound(targets.begin(), targets.end(), merit,
            [](unsigned value, const Target &target) { return value < target.cost; });
        if (position == targets.end() && targets.size() == 4) return;
        targets.insert(position, {goal, merit});
        if (targets.size() > 4) targets.pop_back();
    }

    void fillSpares(unsigned mirror, const Layout &goal) {
        // Large sets of leftover orbs have no further required groups. Leave
        // them free instead of enumerating their permutations.
        uint32_t empty = uint32_t(_context.boardMask);
        for (uint32_t mask : goal) empty &= ~mask;
        std::array<unsigned, 6> spare{};
        if (Count(empty) > spare.size()) { offer(mirror, goal); return; }
        unsigned count = 0;
        for (unsigned c = 0; c < PHOrbBasicTypes; ++c) {
            const unsigned remaining = Count(_initial[c]) - Count(goal[c]);
            if (remaining > spare.size() - count) return;
            std::fill_n(spare.begin() + count, remaining, c);
            count += remaining;
        }
        if (count != Count(empty)) return;
        do {
            if (interrupted()) return;
            Layout full = goal;
            unsigned i = 0;
            for (uint32_t rest = empty; rest; rest &= rest - 1) full[spare[i++]] |= rest & -rest;
            offer(mirror, full);
        } while (std::next_permutation(spare.begin(), spare.begin() + count));
    }

    void placeRows(unsigned mirror, unsigned row, unsigned triples, Layout &goal) {
        if (interrupted() || triples > 5 - row) return;
        if (!triples) { fillSpares(mirror, goal); return; }
        const uint32_t gap = 7u << (6 * row + ((row + mirror) % 2 ? 0 : 3));
        if (!(gap & goal[_color])) {
            for (unsigned c = 0; c < PHOrbBasicTypes; ++c) {
                if (c == _color || Count(goal[c]) + 3 > Count(_initial[c])) continue;
                goal[c] |= gap;
                placeRows(mirror, row + 1, triples - 1, goal);
                goal[c] ^= gap;
            }
        }
        placeRows(mirror, row + 1, triples, goal);
    }

public:
    FiveGroupGuide(const Cells &initial, unsigned color, const Context &context,
                   const std::atomic_bool &cancel, Clock::time_point deadline)
        : _color(color), _context(context), _cancel(cancel), _deadline(deadline), _cache(512 * PHOrbBasicTypes) {
        for (unsigned i = 0; i < 30; ++i) {
            _initial[initial[i]] |= 1u << i;
            _moves[i] = uint32_t(MoveNeighbours(Bits(1) << i, context) & ~context.blocked);
            for (unsigned j = 0; j < 30; ++j) {
                const unsigned dx = unsigned(std::abs(int(i % 6) - int(j % 6)));
                const unsigned dy = unsigned(std::abs(int(i / 6) - int(j / 6)));
                _distance[i][j] = context.diagonal ? std::max(dx, dy) : dx + dy;
            }
        }
    }

    template<typename Accept>
    void search(const std::vector<Node> &starts, const PHOrbSolveOptions &options,
                PHOrbFiveGroupDiagnostics &stats, Accept accept) {
        const unsigned extra = Count(_initial[_color]) - 15;
        for (unsigned mirror : {0u, 1u}) {
            Layout goal{};
            for (unsigned row = 0; row < 5; ++row)
                goal[_color] |= 7u << (6 * row + 3 * ((row + mirror) % 2));
            const uint32_t edge = mirror ? 3u : 3u << 4;
            const uint32_t ends = edge | (edge << 24);
            for (uint32_t subset = ends;; subset = (subset - 1) & ends) {
                if (Count(subset) == extra) {
                    goal[_color] |= subset;
                    placeRows(mirror, 0, stats.targetCombos - 5, goal);
                    goal[_color] ^= subset;
                }
                if (!subset || interrupted()) break;
            }
        }
        if (interrupted() || (_targets[0].empty() && _targets[1].empty())) return;
        // Keep both orientations represented, spending the first attempts on
        // the closest layouts when the two transport costs are very different.
        std::vector<Target> targets;
        std::merge(_targets[0].begin(), _targets[0].end(), _targets[1].begin(), _targets[1].end(),
            std::back_inserter(targets), [](const Target &a, const Target &b) { return a.cost < b.cost; });
        const unsigned width = std::min(options.beam, 256u);
        std::vector<Drag> beam, next;
        beam.reserve(std::max(width, 30u));
        next.reserve(beam.capacity() * (options.diagonal ? 8 : 4));
        VisitedSet seen(width * options.steps * 4);
        for (const auto &target : targets) {
            if (interrupted()) return;
            const auto &goal = target.colors;
            ++stats.passes;
            std::fill(_cache.begin(), _cache.end(), DistanceEntry{});
            seen.clear();
            beam.clear();
            for (const auto &start : starts)
                beam.push_back({_initial, start.path, start.cells[start.path[0]], 0, 0});
            for (unsigned depth = 0; depth < options.steps && !beam.empty(); ++depth) {
                next.clear();
                for (const Drag &parent : beam) {
                    if (interrupted()) return;
                    const unsigned current = parent.path[depth];
                    uint32_t moves = _moves[current];
                    if (depth) moves &= ~(1u << parent.path[depth - 1]);
                    for (; moves; moves &= moves - 1) {
                        const unsigned cell = unsigned(__builtin_ctz(moves));
                        Drag child = parent;
                        child.path[depth + 1] = uint8_t(cell);
                        const uint32_t swap = (1u << current) | (1u << cell);
                        for (auto &mask : child.colors)
                            if ((mask & swap) && (mask & swap) != swap) mask ^= swap;
                        // No time-dependent cells or contact damage here. A
                        // shorter visit to the same layout and held cell suffices.
                        uint64_t key = cell;
                        for (uint32_t mask : child.colors) key = (key ^ mask) * UINT64_C(1099511628211);
                        if (!seen.insert(key)) continue;
                        child.cost = cost(child.colors, goal, int(cell), child.held);
                        child.order = ++stats.candidates;
                        if (child.colors[_color] == goal[_color] && filledHalfRows(child.colors) >= stats.targetCombos &&
                            accept(child.path, depth + 1)) return;
                        next.push_back(child);
                    }
                }
                const auto end = next.begin() + std::min<size_t>(width, next.size());
                const auto better = [](const Drag &a, const Drag &b) {
                    return a.cost != b.cost ? a.cost < b.cost : a.order < b.order;
                };
                if (end != next.end()) std::nth_element(next.begin(), end, next.end(), better);
                std::sort(next.begin(), end, better);
                beam.assign(next.begin(), end);
            }
        }
    }
};
