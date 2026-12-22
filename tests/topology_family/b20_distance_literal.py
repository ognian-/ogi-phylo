"""Small exact controls. Every single NNI is harmless. One separated pair improves by one."""
import argparse
import csv
from itertools import combinations
from pathlib import Path
import subprocess


def check(ok, error):
    if not ok:
        raise ValueError(error)


def edges(tree, path=()):
    if isinstance(tree, int):
        return
    for side in range(2):
        if not isinstance(tree[side], int):
            yield path, side
            yield from edges(tree[side], path + (side,))


def rotate(tree, path, side, choice):
    if path:
        q = list(tree)
        q[path[0]] = rotate(q[path[0]], path[1:], side, choice)
        return tuple(q)
    return ((tree[side][choice], tree[1-side]), tree[side][1-choice])


def fitch(tree, mask):
    if isinstance(tree, int):
        return 1 << (mask >> tree & 1), 0
    a, x = fitch(tree[0], mask)
    b, y = fitch(tree[1], mask)
    return a & b or a | b, x+y+int(not a & b)


def score(tree, masks):
    return sum(c+int(not a & 1) for a, c in (fitch(tree, m) for m in masks))


def literal(tree, masks):
    single = list(edges(tree))
    base = score(tree, masks)
    for p, side in single:
        for i in range(2):
            check(score(rotate(tree, p, side, i), masks) >= base, 'strict singleton')
    improvements = []
    for p, side in single:
        for r, alt in single:
            if len(r) > len(p) or (len(r) == len(p) and r >= p):
                continue
            if {p, p+(side,)} & {r, r+(alt,)}:
                continue
            for i in range(2):
                v = rotate(tree, p, side, i)
                for j in range(2):
                    cost = score(rotate(v, r, alt, j), masks)
                    if cost < base:
                        improvements.append((base-cost, score(v, masks)-base,
                                             score(rotate(tree, r, alt, j), masks)-base))
    return improvements


def encode(root, tree, masks):
    # The test reuses the A17 d10 reader. Extra tips all have the reference
    # value on the test characters. Each padding column gives a distinct
    # singleton state to one to three other tips, hence a constant cost.
    n = len(list(edges(tree))) + 2
    residual = 629-score(tree, masks)
    pad, last = divmod(residual, 3)
    columns = [3]*pad + ([last] if last else [])
    observations = []
    for i in range(-1, 297):
        row = ''.join('2' if i >= 0 and mask & (1 << i) else '1' for mask in masks)
        row += ''.join(str(2 << (i-n)) if n <= i < n+k else '1' for k in columns)
        observations.append(row)
    (root/'obs.txt').write_text(f'297 {len(observations[0])}\n'+'\n'.join(observations)+'\n')
    body = {}

    def add(t):
        if isinstance(t, int):
            body[1 << t] = None
            return 1 << t
        a, b = map(add, t)
        body[a | b] = tuple(sorted((a, b)))
        return a | b

    for j in range(n, 297):
        tree = tree, j
    add(tree)
    ids = {m: k for k, m in enumerate(sorted(body))}
    with (root/'grammar.tsv').open('w') as stream:
        print('state\tmask\tnamed_count\tchildren', file=stream)
        for mask, k in ids.items():
            rule = '/'.join(str(ids[t]) for t in body[mask]) if body[mask] else '-'
            print(k, f'{mask:x}', 1, rule, sep='\t', file=stream)
    return tree


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('screen', type=Path)
    parser.add_argument('pair', type=Path)
    parser.add_argument('volume', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    cases = dict(chain=(((((0, 1), 2), 3), 4), (5, 19)),
                 sibling=((((0, 1), 2), (3, 4)), (5, 11)),
                 fork=((((0, 1), 2), ((3, 4), 5)), (45,)),
                 chain_long=((((((0, 1), 2), 3), 4), 5), (1, 41)),
                 fork_long=(((((0, 1), 2), (3, 4)), ((5, 6), 7)), (24, 173)),
                 chain_uphill=(((((0, 1), 2), 3), 4), (5, 19)*3+(3, 15)),
                 fork_uphill=((((0, 1), 2), ((3, 4), 5)), (3, 24)*2+(45,)*5),
                 control=((((0, 1), 2), ((3, 4), 5)), (3, 7, 24, 56)))
    report = []
    for name, (tree, masks) in cases.items():
        changes = literal(tree, masks)
        diff = [d for d, _, _ in changes]
        check(diff == ([] if name == 'control' else [1]), 'wrong literal neighborhood')
        path = args.output/name
        path.mkdir()
        padded = encode(path, tree, masks)
        subprocess.run([args.screen, path/'obs.txt', path/'grammar.tsv', '1', path], check=True)
        subprocess.run([args.pair, path], check=True)
        with (path/'volume.tsv').open('w') as stream:
            subprocess.run([args.volume, path, '1'], check=True, stdout=stream)
        with (path/'volume.tsv').open() as stream:
            volume, = csv.DictReader(stream, delimiter='\t')
        incident = [{q, q+(side,)} for q, side in edges(padded)]
        touching = sum(bool(a & b) for a, b in combinations(incident, 2))
        separated = len(incident)*(len(incident)-1)//2-touching
        check(2*len(incident) == int(volume['single']) and
              8*touching == int(volume['adjacent']) and 4*separated == int(volume['separated']),
              'physical marked count')
        with (path/'unresolved.tsv').open() as stream:
            rows = list(csv.DictReader(stream, delimiter='\t'))
        check([r['shape'] for r in rows] == [name.split('_')[0]]*len(diff), 'wrong surviving shape')
        check([-int(r['lower']) for r in rows] == diff, 'wrong surviving saving')
        first, second = changes[0][1:] if changes else (0, 0)
        if name.endswith('_uphill'):
            check(first == second > 0, 'expected both halves uphill')
        report.append((name, len(diff), len(rows), first, second, sum(diff)))
        (path/'cache.bin').unlink()
    with (args.output/'literal.tsv').open('w') as stream:
        print('case\tliteral\treported\tfirst_excess\tsecond_excess\tsaving', file=stream)
        for row in report:
            print(*row, sep='\t', file=stream)


if __name__ == '__main__':
    main()
