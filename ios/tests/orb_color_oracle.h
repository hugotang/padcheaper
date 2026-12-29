// Independent swap, run, connectivity and gravity checks for tests and probes.
#pragma once
#include "PHOrbModel.h"
#include <algorithm>
#include <cstdlib>
#include <numeric>
#include <set>
#include <vector>

struct ColorOracleResult {
    unsigned combos = 0, erased = 0, firstCombos = 0;
    unsigned colors = 0, firstColors = 0;
    std::vector<unsigned> waveColors;
};

static unsigned ColorCount(unsigned mask) {
    unsigned count = 0;
    while (mask) { count += mask & 1u; mask >>= 1; }
    return count;
}

struct ColorOracleGroup {
    unsigned color;
    bool first;
    std::vector<unsigned> cells;
};

// Whole-line scans, orthogonal components, minimum connected removal, then
// column reconstruction. No production evaluator, matcher or gravity helper.
static ColorOracleResult ColorOracle(const PHOrbBoard &board, std::vector<ColorOracleGroup> *details = nullptr) {
    ColorOracleResult result;
    const unsigned w = board.width, h = board.height, n = w * h;
    const unsigned run = board.minErase ? board.minErase : 3;
    std::vector<int> cells(board.types, board.types + n);
    for (;;) {
        std::set<unsigned> marked;
        for (unsigned axis = 0; axis < 2; ++axis) {
            const unsigned lines = axis ? w : h, length = axis ? h : w;
            for (unsigned line = 0; line < lines; ++line) {
                auto at = [&](unsigned position) { return axis ? position * w + line : line * w + position; };
                for (unsigned begin = 0; begin < length;) {
                    unsigned end = begin + 1;
                    while (end < length && cells[at(begin)] == cells[at(end)]) ++end;
                    const int color = cells[at(begin)];
                    if (color >= 0 && !(board.unmatchableColors & (1u << color)) && end - begin >= run)
                        for (unsigned position = begin; position < end; ++position) marked.insert(at(position));
                    begin = end;
                }
            }
        }
        std::vector<unsigned> parent(n), sizes(n);
        std::iota(parent.begin(), parent.end(), 0);
        auto root = [&](unsigned cell) { while (parent[cell] != cell) cell = parent[cell]; return cell; };
        for (unsigned a : marked) for (unsigned b : marked)
            if (a < b && cells[a] == cells[b] &&
                ((a / w == b / w && b == a + 1) || b == a + w)) parent[root(b)] = root(a);
        for (unsigned cell : marked) ++sizes[root(cell)];
        for (auto it = marked.begin(); it != marked.end();)
            if (sizes[root(*it)] < board.minMatch) it = marked.erase(it); else ++it;
        if (marked.empty()) return result;
        std::set<unsigned> groups;
        unsigned colors = 0;
        for (unsigned cell : marked) {
            groups.insert(root(cell)); colors |= 1u << cells[cell];
        }
        if (details) for (unsigned group : groups) {
            details->push_back({unsigned(cells[group]),result.waveColors.empty(),{}});
            for (unsigned cell : marked) if (root(cell) == group) details->back().cells.push_back(cell);
        }
        for (unsigned cell : marked) cells[cell] = -1;
        if (result.waveColors.empty()) {
            result.firstCombos = unsigned(groups.size()); result.firstColors = colors;
        }
        result.waveColors.push_back(colors); result.colors |= colors;
        result.combos += unsigned(groups.size()); result.erased += unsigned(marked.size());
        for (unsigned x = 0; x < w; ++x) {
            std::vector<int> survivors;
            for (unsigned y = 0; y < h; ++y) if (cells[y * w + x] >= 0) survivors.push_back(cells[y * w + x]);
            survivors.insert(survivors.begin(), h - survivors.size(), -1);
            for (unsigned y = 0; y < h; ++y) cells[y * w + x] = survivors[y];
        }
    }
}

static bool ColorSpinnerIndependentReplay(const PHOrbBoard &board, const PHOrbRoute &route, PHOrbBoard &released,
    unsigned *thornContacts = nullptr) {
    const unsigned width = board.width, cells = width * board.height;
    if (route.count < 2 || route.count > PHOrbMaxSteps + 1 || route.fishingExchangeCount ||
        (board.fixedStart && unsigned(route.cells[0]) + 1 != board.fixedStart)) return false;
    if (route.fishing && (route.fishCell >= cells || route.fishColor >= 6 ||
        !(board.spinnerMask & (UINT64_C(1) << route.fishCell)) ||
        (board.flags[route.fishCell] & PHOrbFlagLocked) || !(board.spinnerColors & (1u << route.fishColor)))) return false;
    if (thornContacts) *thornContacts = 0;
    bool took = false;
    released = board;
    for (unsigned step = 0; step < route.count; ++step) {
        const unsigned target = route.cells[step];
        if (target >= cells || (board.tapeMask & (UINT64_C(1) << target))) return false;
        if (!step) {
            if (board.spinnerMask & (UINT64_C(1) << target)) return false;
            continue;
        }
        const unsigned previous = route.cells[step-1];
        const int dx = std::abs(int(previous % width) - int(target % width));
        const int dy = std::abs(int(previous / width) - int(target / width));
        if (route.diagonal ? (dx > 1 || dy > 1 || !(dx || dy)) : dx + dy != 1) return false;
        if (board.spinnerMask & (UINT64_C(1) << target)) {
            if (!route.fishing || took || target != route.fishCell ||
                !(board.spinnerColors & (1u << released.types[previous]))) return false;
            took = true; released.types[target] = route.fishColor;
        } else if (route.fishing && previous == route.fishCell &&
            !(board.spinnerColors & (1u << released.types[target]))) return false;
        if (thornContacts && (released.flags[target] & PHOrbFlagThorn)) ++*thornContacts;
        std::swap(released.types[previous],released.types[target]);
        std::swap(released.tokens[previous],released.tokens[target]);
        std::swap(released.flags[previous],released.flags[target]);
        std::swap(released.enhancement[previous],released.enhancement[target]);
        std::swap(released.blindTurns[previous],released.blindTurns[target]);
        std::swap(released.thornDamage[previous],released.thornDamage[target]);
        released.flags[previous] &= ~PHOrbFlagBlindTouch;
        released.flags[target] &= ~PHOrbFlagBlindTouch;
    }
    return took == route.fishing;
}
