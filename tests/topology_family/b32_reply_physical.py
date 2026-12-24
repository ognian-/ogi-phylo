"""A separate Python replay of d10 after the simultaneous joint purchases."""
from array import array
from collections import defaultdict
from pathlib import Path
import sys
from typing import NamedTuple

from b29_reply_verify import emit, rows


PHYSICAL = 'stage states products rights active_menus distinct_roles role_occurrences placements count'.split()


class Physical(NamedTuple):
    paid: tuple
    lower: dict
    upper: dict


def recount(source, rights, total, active, board):
    # The native index stores (parent,left). Index by the opposite daughter,
    # including her full mask and checking the complementary left mask on use.
    unpaid = defaultdict(dict)
    seen = set()
    with (source/'claims.tsv').open('rb') as f:
        assert next(f) == b'parent\tleft\tright\n'
        for i, line in enumerate(f, 1):
            p, a, b = line.split()
            assert b not in unpaid[p] and int(a, 16) + int(b, 16) == int(p, 16)
            assert int(a, 16) & int(b, 16) == 0
            unpaid[p][b] = (i, a)
    assert all(1 <= right <= i for right in rights)
    wanted = {k for model in board.values() for k in (*model.lower, *model.upper)}
    assert wanted.isdisjoint(rights)
    placements = defaultdict(list)
    lo, hi = array('I'), array('I')
    first, labels, inside, ends = {}, [], [], [0]
    tips = 0
    with (source/'full/restricted.tsv').open('rb') as f:
        assert next(f) == b'state\tmask\tnamed_count\tchildren\n'
        for row in f:
            node, label, _, items = row.split()
            i = len(labels)
            assert i == int(node)
            first.setdefault(label, i)
            labels.append(label)
            k = 0
            if items == b'-':
                k = 1
                tips += 1
            else:
                extra = unpaid.get(label, {})
                for raw in items.split(b','):
                    a, b = map(int, raw.split(b'/'))
                    record = extra.get(labels[b])
                    if record is not None:
                        name, mask = record
                        assert labels[a] == mask
                        seen.add(name)
                        if name not in rights:
                            if name in wanted:
                                placements[name].append((i, a, b))
                            continue
                    lo.append(a)
                    hi.append(b)
                    k += inside[a]*inside[b]
            inside.append(k)
            ends.append(len(lo))
    assert tips == 297 and sum(map(len, unpaid.values())) == len(seen)
    assert inside[-1] == total and len(lo) == len(hi) == active
    assert placements.keys() == wanted
    del unpaid, seen
    outside = [0]*len(labels)
    outside[-1] = 1
    for p in reversed(range(len(labels))):
        out = outside[p]
        if out:
            for j in range(ends[p], ends[p+1]):
                a, b = lo[j], hi[j]
                outside[a] += out*inside[b]
                outside[b] += out*inside[a]
    assert sum(i*o for i, o in zip(inside, outside, strict=True)) == (2*tips-1)*total
    claims = positions = 0
    for m, model in board.items():
        key = m.encode()
        base = first[key]
        width = len(model.paid[0])
        assert all(u == key for u in labels[base:base+width]) and labels[base+width] != key
        for axis, vector in zip((inside, outside), model.paid, strict=True):
            assert tuple(axis[base:base+width]) == vector
        for side in model.lower, model.upper:
            for slot, price in side.items():
                claims += 1
                mass = [0]*width
                for p, a, b in placements[slot]:
                    positions += 1
                    if side is model.lower:
                        assert labels[p] == key
                        mass[p-base] += inside[a]*inside[b]
                    else:
                        if labels[b] == key:
                            a, b = b, a
                        assert labels[a] == key
                        mass[a-base] += outside[p]*inside[b]
                assert tuple(mass) == price
    return ['joint', len(labels), active, len(rights), len(board), len(wanted), claims, positions, total]


def audit(work):
    # This pass requires only the physical chart, named claims and the joint
    # transaction. The main verifier separately reconstructs the exact bill
    # from all prices, paths and conflict reservations.
    output = work/'B32'
    receipt, = [r for r in rows(output/'flow.tsv') if r['stage'] == 'joint']
    assert receipt['from'] == 'start'
    rights = set()
    for r in rows(output/'basket.tsv'):
        if r['stage'] == 'joint':
            for name in 'l0', 'u0', 'l1', 'u1':
                k = int(r[name])
                assert k not in rights
                rights.add(k)
    assert len(rights) == int(receipt['added'])
    board = {}

    def vector(v):
        return tuple(map(int, v.split(',')))

    def split(t):
        return {int(k): vector(v) for k, v in (s.split(':') for s in t.split('|') if s)}

    for r in rows(output/'vectors.tsv'):
        if r['stage'] == 'joint':
            assert r['middle'] not in board
            board[r['middle']] = Physical((vector(r['inside']), vector(r['outside'])),
                                           split(r['lower']), split(r['upper']))
        elif board:
            break
    assert board
    q = recount(work.parent/'enrichment', rights, int(receipt['new']), int(receipt['active']), board)
    emit(work/'reply-physical.tsv', PHYSICAL, [q], False)
    print('Independent physical recount checked', q[4], 'live menus and', q[7], 'role placements', flush=True)


if __name__ == '__main__':
    if not __debug__:
        raise RuntimeError('checking requires Python assertions')
    audit(Path(sys.argv[1]))
