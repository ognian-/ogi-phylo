"""Find and independently rescore full 107 resolutions witnessing missing couplings."""
from random import Random
from pathlib import Path

from a15_d2_report import table
from a20_d2_once import setup, forbids
from a21_joint_run import marked_tips, check
from a23_joint_mixed import basis


def projected(data):
    row, groups = basis(data, 107)
    groups[0]['mark'][2] &= ~(1 << 5)
    groups[3]['mark'][1] &= ~(1 << 11)
    marked_tips(row, groups)
    return row, groups


def build(n, cuts, rng):
    """Refine the hierarchy given by a compatible set of candidate clades."""
    full = (1 << n)-1
    nodes = {1 << i: i for i in range(n)}
    for cut in sorted(cuts | {full}, key=lambda x: (x.bit_count(), x)):
        inside = [nodes.pop(x) for x in list(nodes) if not x & ~cut]
        while len(inside) > 1:
            a = inside.pop(rng.randrange(len(inside)))
            b = inside.pop(rng.randrange(len(inside)))
            inside.append((a, b))
        nodes[cut] = inside[0]
    return nodes[full], n


def evaluate(n, tree, marks, grants):
    clades = set()
    def visit(t):
        if type(t) is int:
            check(0 <= t <= n, 'invalid tip')
            return 1 << t, [1 if a >> t & 1 else 2 if b >> t & 1 else 3 for a, b in marks], [0]*len(marks)
        a, b = map(visit, t)
        check(not a[0] & b[0], 'repeated tip')
        cut = a[0] | b[0]
        clades.add(cut)
        sets, costs = [], []
        for x, y, i, j in zip(a[1], b[1], a[2], b[2]):
            sets.append(x & y or x | y)
            costs.append(i+j+(not x & y))
        return cut, sets, costs
    full, _, score = visit(tree)
    check(full == (1 << (n+1))-1 and tree[1] == n, 'wrong root or missing tip')
    sites = 0
    for cut in clades:
        sites |= grants.get(cut, 0)
    return sites, tuple(score)


def witness(data, out):
    row, groups = projected(data)
    marks = [groups[i]['mark'][1:] for i in (0, 1, 3)]
    owner = groups[0]['mark'][0]
    n, _, grants = setup(row)[owner]
    check(len(row['parts']) == 1, 'need all owners')
    rng = Random(107)
    wanted = {(True, False), (False, True), (True, True)}
    found = {}
    options = [sorted(forbids(n, *mark)) for mark in marks]
    def compatible(x, y):
        return not x & y or not x & ~y or not y & ~x
    for it in range(80):
        chosen = set()
        for j in ((0, 1), (2,), (0, 1, 2))[it%3]:
            valid = [x for x in options[j] if all(compatible(x, y) for y in chosen)]
            if valid:
                chosen.add(rng.choice(valid))
        order = sorted(grants, key=lambda x: (-grants[x].bit_count(), rng.random()))
        paid = 0
        for x in chosen:
            paid |= grants.get(x, 0)
        for x in order:
            if it%3 == 0 and min(x.bit_count(), n+1-x.bit_count()) >= 19:
                continue
            if paid.bit_count() >= row['target']:
                break
            if all(compatible(x, y) for y in chosen):
                chosen.add(x)
                paid |= grants[x]
        tree = build(n, chosen, rng)
        sites, (a, b, d) = evaluate(n, tree, marks, grants)
        c = sites.bit_count()
        case = (max(a, b) <= 2, d <= 2)
        if c == row['target'] and case in wanted:
            ids = ','.join(str(s) for i, (s, t, z) in enumerate(row['probes']) if sites >> i & 1)
            found[case] = c, a, b, d, ids, str(tree).replace(' ', '')
            wanted.remove(case)
            print('witness', case, c, a, b, d, it, flush=True)
        if not wanted:
            break
    check(not wanted, 'missing witness')
    table(out/'d2-joint-witness.tsv', 'credit first second fourth sites resolution', [found[k] for k in sorted(found)])


if __name__ == '__main__':
    import sys
    witness(*map(Path, sys.argv[1:]))
