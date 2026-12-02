#!/usr/bin/env python3
"""Independently replay the captured assist-void ordinary-search paths."""
import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
PREFIX = 'Assist recovery acceptance: '
B5_PREFIX = 'Magnard B5 recovery search: '
L_SHAPES = [{(0, 0), (0, 1), (0, 2), (1, 2), (2, 2)},
            {(2, 0), (2, 1), (0, 2), (1, 2), (2, 2)},
            {(0, 0), (1, 0), (2, 0), (0, 1), (0, 2)},
            {(0, 0), (1, 0), (2, 0), (2, 1), (2, 2)}]


def groups(cells, width, height):
    marked = set()
    for i, color in enumerate(cells):
        if color < 0:
            continue
        for stride, valid in ((1, i % width <= width - 3), (width, i // width <= height - 3)):
            if valid and color == cells[i + stride] == cells[i + 2 * stride]:
                marked.update((i, i + stride, i + 2 * stride))
    result = []
    while marked:
        i = marked.pop()
        group, todo = {i}, [i]
        while todo:
            j = todo.pop()
            for k in (j - width, j + width, j - 1, j + 1):
                if k in marked and abs(k % width - j % width) + abs(k // width - j // width) == 1 and cells[k] == cells[i]:
                    marked.remove(k)
                    group.add(k)
                    todo.append(k)
        result.append((cells[i], group))
    return result


def is_l(group, width):
    x = min(i % width for i in group)
    y = min(i // width for i in group)
    return {(i % width - x, i // width - y) for i in group} in L_SHAPES


def verify_b5(log):
    rows = [json.loads(line.split(B5_PREFIX, 1)[1]) for line in log.splitlines() if B5_PREFIX in line]
    assert len(rows) == 2 and {r['missingHP'] for r in rows} == {115533, 33885}
    results = []
    for r in rows:
        assert r['replayed'] and r['budgetMS'] == 800
        board = [1,5,0,1,1,1, 1,1,5,5,5,0, 1,1,0,1,0,1, 1,5,0,0,5,0, 5,1,1,1,0,1]
        path = r['path']
        assert 2 <= len(path) <= 49 and all(0 < i < 29 for i in path)
        for a, b in zip(path, path[1:]):
            assert max(abs(a % 6 - b % 6), abs(a // 6 - b // 6)) == 1
            board[a], board[b] = board[b], board[a]
        phases = []
        for spinner in (1, 4, 5):
            board[0] = board[29] = spinner
            first = groups(board, 6, 5)
            assert any(c == 0 for c, _ in first) and any(c == 1 and is_l(g, 6) for c, g in first)
            hearts = [len(g) for c, g in first if c == 5]
            assert 4 in hearts
            base = sum((12048.1875 if n == 4 else 6381) * (1 + .25 * (n - 3)) for n in hearts)
            healing = min(r['missingHP'], int(base * (1 + .25 * (len(first) - 1))))
            phases.append(dict(spinner=spinner, combos=len(first), healing=healing,
                               waterFour=any(c == 1 and len(g) == 4 for c, g in first)))
        assert min(p['combos'] for p in phases) == r['firstWaveCombos']
        assert min(p['healing'] for p in phases) == r['healing'] >= 33885
        assert all(p['waterFour'] for p in phases) == r['waterFour']
        assert r['waterFour'] or r['healing'] > 33885
        results.append(dict(**r, phases=phases))
    return results


def verify(log):
    rows = [json.loads(line.split(PREFIX, 1)[1]) for line in log.splitlines() if PREFIX in line]
    assert len(rows) == 2 and {r['injured'] for r in rows} == {False, True}
    board = json.loads((ROOT / 'ios/research/assist-recovery-turn-20261201.json').read_text(encoding='utf-8'))['reportedTurn']['board']
    width, height = board['width'], board['height']
    assert (width, height) == (6, 5) and board['spinnerColors'] == 50
    phases = 0
    for row in rows:
        assert row['status'] == 0 and row['replayed'] and row['goalsMet'] and row['hazardsSafe']
        assert row['budgetMS'] == 800
        route = row['path']
        assert 2 <= len(route) <= 49
        cells = board['types'].copy()
        for i in route:
            assert 0 <= i < width * height and not (board['spinnerMask'] & (1 << i))
        for a, b in zip(route, route[1:]):
            assert max(abs(a % width - b % width), abs(a // width - b // width)) == 1
            cells[a], cells[b] = cells[b], cells[a]
        cycle = (1, 4, 5)
        for phase in range(len(cycle)):
            layout = cells.copy()
            for i in range(width * height):
                if board['spinnerMask'] & (1 << i):
                    layout[i] = cycle[(cycle.index(cells[i]) + phase) % len(cycle)]
            first = groups(layout, width, height)
            assert {0, 1} <= {color for color, _ in first}
            heart_four = any(color == 5 and len(g) == 4 and
                             (len({i % width for i in g}) == 1 or len({i // width for i in g}) == 1)
                             for color, g in first)
            assert not row['injured'] or heart_four
            assert any(color in (1, 3) and is_l(g, width) for color, g in first)
            current = first
            while current:
                assert heart_four or not any(color in (7, 8) for color, _ in current)
                for _, g in current:
                    for i in g:
                        layout[i] = -1
                for x in range(width):
                    column = [layout[y * width + x] for y in range(height) if layout[y * width + x] >= 0]
                    column = [-1] * (height - len(column)) + column
                    for y, color in enumerate(column):
                        layout[y * width + x] = color
                current = groups(layout, width, height)
            phases += 1
    return {'passed': True, 'routes': len(rows), 'phases': phases,
            'scope': 'captured ordinary paths, first-removal fire/water/recovery L, injured heart four and hazards; device unverified'}


if __name__ == '__main__':
    log = Path(sys.argv[1]).read_text(encoding='utf-8')
    print('Assist recovery independent replay: ' + json.dumps(verify(log)))
    print('Magnard B5 independent replay: ' + json.dumps(verify_b5(log)))
