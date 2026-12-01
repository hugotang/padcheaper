#!/usr/bin/env python3
"""Independently replay the captured assist-void ordinary-search paths."""
import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
PREFIX = 'Assist recovery acceptance: '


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


def verify(log):
    rows = [json.loads(line.split(PREFIX, 1)[1]) for line in log.splitlines() if PREFIX in line]
    assert len(rows) == 2 and {r['injured'] for r in rows} == {False, True}
    board = json.loads((ROOT / 'ios/research/assist-recovery-turn-20261201.json').read_text(encoding='utf-8'))['reportedTurn']['board']
    width, height = board['width'], board['height']
    assert (width, height) == (6, 5) and board['spinnerColors'] == 50
    shapes = [{(0, 0), (0, 1), (0, 2), (1, 2), (2, 2)},
              {(2, 0), (2, 1), (0, 2), (1, 2), (2, 2)},
              {(0, 0), (1, 0), (2, 0), (0, 1), (0, 2)},
              {(0, 0), (1, 0), (2, 0), (2, 1), (2, 2)}]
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
            found_l = False
            for color, g in first:
                if color not in (1, 3) or len(g) != 5:
                    continue
                x, y = min(i % width for i in g), min(i // width for i in g)
                shape = {(i % width - x, i // width - y) for i in g}
                if shape in shapes:
                    found_l = True
                    # Native exact shapes use the complete marked group;
                    # an unmarked neighbouring orb is not part of that group.
            assert found_l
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
    print('Assist recovery independent replay: ' + json.dumps(verify(Path(sys.argv[1]).read_text(encoding='utf-8'))))
