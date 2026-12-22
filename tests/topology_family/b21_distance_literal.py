"""Small physical controls for two adjacent rooted NNIs and compact expansion."""
import argparse
import csv
from pathlib import Path
import subprocess

from b20_distance_literal import check, encode, score


def trees(tips):
    if len(tips) == 1:
        return [tips[0]]
    out = []
    for mask in range(1, (1 << len(tips))-1, 2):
        x = [v for j, v in enumerate(tips) if mask >> j & 1]
        y = [v for j, v in enumerate(tips) if not mask >> j & 1]
        out.extend((a, b) for a in trees(x) for b in trees(y))
    return out


def clades(t):
    if isinstance(t, int):
        return 1 << t, set()
    a, left = clades(t[0])
    b, right = clades(t[1])
    return a | b, left | right | {a | b}


def choices():
    # A rooted four-tip resolution has two proper internal clades.
    # An NNI preserves precisely one. Two moves on different edges
    # preserve neither and have a unique intermediate resolution.
    pool = trees(range(4))
    cuts = {t: clades(t)[1]-{15} for t in pool}
    near = {t: {u for u in pool if len(cuts[u] & cuts[t]) == 1} for t in pool}
    result = {}
    check(len(pool) == len(cuts) == 15, 'incomplete four-tip enumeration')
    for t in pool:
        paths = [(u, v) for u in near[t] for v in near[u] if not cuts[t] & cuts[v]]
        check(len(near[t]) == 4 and len(paths) == len({v for _, v in paths}) == 8,
              'wrong two-edge neighborhood')
        result[t] = paths
    return result


def tally(binary, args):
    p = subprocess.run([binary, *args], stdout=subprocess.PIPE, text=True, check=True)
    return list(csv.DictReader(p.stdout.splitlines(), delimiter='\t'))


def expansion(expand, source, out):
    # The chain and one equally priced NNI share a compact state on {0,1,2}.
    # The literal alternatives have different inside response vectors.
    path = source/'grammar.tsv'
    rows = {int(r['mask'], 16): r for r in csv.DictReader(path.read_text().splitlines(), delimiter='\t')}
    m = {int(r['state']): key for key, r in rows.items()}
    keys = sorted(set(rows) | {5})
    ids = {x: j for j, x in enumerate(keys)}
    with (out/'two.tsv').open('w') as stream:
        print('state\tmask\tnamed_count\tchildren', file=stream)
        for mask in keys:
            if mask == 5:
                branches = [(1, 4)]
            elif mask == 7:
                branches = [(3, 4), (2, 5)]
            else:
                clause = rows[mask]['children']
                branches = [tuple(m[int(v)] for v in clause.split('/'))] if clause != '-' else []
            rhs = ','.join(f'{ids[a]}/{ids[b]}' for a, b in branches) or '-'
            print(ids[mask], f'{mask:x}', 2 if mask & 7 == 7 else 1, rhs, sep='\t', file=stream)
    row, = tally(expand, [source/'obs.txt', out/'two.tsv', '2', out/'raw.tsv'])
    check(int(row['states']) > int(row['compact_states']) and row['trees'] == '2', 'missing refinement')
    bad = out/'duplicate.tsv'
    lines = path.read_text().splitlines()
    last = lines[-1].split('\t')
    last[0] = str(int(last[0])+1)
    bad.write_text('\n'.join(lines+['\t'.join(last)])+'\n')
    p = subprocess.run([expand, source/'obs.txt', bad, '2', out/'rejected.tsv'],
                       stderr=subprocess.PIPE, text=True)
    check(p.returncode == 1 and 'ambiguous compact transition' in p.stderr, 'ambiguous tree credited')
    return row


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('reference', 'classes', 'expand', 'out'):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    patterns = choices()
    b = ((0, 1), (2, 3))
    c = (((0, 1), 2), 3)
    cases = dict(chain=(c, (3, 5, 10)), balanced=(b, (3, 5, 13)),
                 uphill_chain=(c, (3, 9, 9)*2), uphill_balanced=(b, (3, 5, 5)*2),
                 stable_chain=(c, (3, 7)), stable_balanced=(b, (3, 12)))
    report = []
    for name, (t, masks) in cases.items():
        path = args.out/name
        path.mkdir()
        encode(path, t, masks)
        base = score(t, masks)
        prices = [(score(u, masks)-base, score(v, masks)-base) for u, v in patterns[t]]
        check(min(x for x, _ in prices) >= 0, 'strict singleton')
        expected = sum(y < 0 for _, y in prices)
        uphill = sum(y < 0 and x >= 2 for x, y in prices)
        check(('stable' in name) == (expected == 0) and ('uphill' in name) == bool(uphill),
              'literal outcome')
        request = [path/'obs.txt', path/'grammar.tsv', '1']
        direct, = tally(args.reference, request)
        coarse = tally(args.classes, request)
        negative = int(direct['negative_bounds'])
        relaxed = sum(int(r['negative']) for r in coarse)
        check(negative == expected, 'reference misses a physical endpoint')
        check(not negative or relaxed, 'profile filter loses a strict gain')
        report.append((name, len(prices), expected, uphill, negative, relaxed))
    row = expansion(args.expand, args.out/'chain', args.out)
    with (args.out/'literal.tsv').open('w') as stream:
        print('case\tpaths\tstrict\tvia_631\treference_negative\tclass_negative', file=stream)
        for r in report:
            print(*r, sep='\t', file=stream)
    with (args.out/'two-summary.tsv').open('w') as stream:
        print(*row.keys(), sep='\t', file=stream)
        print(*row.values(), sep='\t', file=stream)


if __name__ == '__main__':
    main()
