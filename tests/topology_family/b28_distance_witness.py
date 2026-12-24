"""Reconstruct the physical donor trees without the quotient or the C++ profile IDs."""
from collections import Counter

from b20_distance_report import check, records


def observations(path):
    with path.open() as stream:
        n, width = map(int, stream.readline().split())
        rows = [list(map(lambda x: int(x, 16), row.strip())) for row in stream]
    check(n == 297 and len(rows) == n+1 and all(len(r) == width for r in rows), 'observations')
    offset = 0
    for i, column in enumerate(zip(*rows)):
        counts = Counter(column)
        check(set(counts) <= {1, 2, 4, 8}, 'ambiguous observation')
        repeated = sum(x for x, k in counts.items() if k > 1)
        for j, x in enumerate(column):
            if counts[x] == 1:
                rows[j][i] = repeated
                offset += 1
    check(offset == 149, 'private offset')
    return rows


def replay(path, sequences, mask, tips):
    selected = {i for seq in sequences for i in seq}
    chart = {}
    with path.open() as stream:
        next(stream)
        for line in stream:
            i, span, _, pairs = line.strip().split('\t')
            if int(i) in selected:
                chart[int(i)] = (int(span, 16), set(pairs.split(',')))
    result = []
    for seq in sequences:
        stack = []
        check(len(seq) == 2*mask.bit_count()-1 and len(set(seq)) == len(seq), 'donor order')
        for i in seq:
            span, children = chart[i]
            if children == {'-'}:
                check(span.bit_count() == 1, 'tip mask')
                price, profile = 0, tuple(tips[span.bit_length()])
            else:
                y, right, d, b = stack.pop()
                x, left, c, a = stack.pop()
                check(not left & right and left | right == span and f'{x}/{y}' in children,
                      'unlicensed physical donor')
                price = c + d + sum(not u & v for u, v in zip(a, b))
                profile = tuple(u & v or u | v for u, v in zip(a, b))
            stack.append((i, span, price, profile))
        (_, root, price, profile), = stack
        check(root == mask, 'wrong stem')
        result.append((price, profile))
    return result


def donors(out, mask, a, b, tips, proof):
    rows = records(out/'donors.tsv')
    old = replay(a, [list(map(int, r['old_tree'].split(','))) for r in rows], mask, tips)
    new = replay(b, [list(map(int, r['new_tree'].split(','))) for r in rows], mask, tips)
    check(len(rows) == proof['new_profiles'] == len(set(new)) and
          sum(int(r['literal']) for r in rows) == proof['literal'], 'donor coverage')
    choices = {}
    sites = {}
    for i, (row, (c, p), (d, q)) in enumerate(zip(rows, new, old)):
        j = int(row['donor'])
        check(int(row['candidate']) == i and 0 <= j < proof['prior_profiles']
              and choices.setdefault(j, row['old_tree']) == row['old_tree']
              and c == int(row['cost']) and d == int(row['price'])
              and (p == q) == bool(int(row['literal'])), 'inconsistent donor identity or price')
        domains = {} if row['domains'] == '-' else dict(tuple(map(int, v.split('=')))
                                                        for v in row['domains'].split(','))
        check(set(domains) == {t for t, (u, v) in enumerate(zip(p, q)) if u & ~v},
              'omitted or superfluous projection')
        charge = 0
        for t, options in domains.items():
            check(0 < options < 65536 and options % 2 == 0 and sites.setdefault(t, options) == options,
                  'invalid exterior mask domain')
            charge += any(p[t] & e and not q[t] & e for e in range(1, 16) if options >> e & 1)
        check(charge == int(row['penalty']) and d+charge <= c, 'joint donor failed')
    return rows
