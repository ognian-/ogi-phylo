"""Joint visitation counts on the unchanged named grammar.

Each disjoint state marks one variable. Multiplication is square-free since
the same clade cannot occur below two distinct children. Conditioning on
the complete visitation set makes the occupied interiors independent.
"""
from collections import Counter
from math import prod

from b20_distance_report import check


def visitation(path, cuts):
    labels = {r['state']: 1 << j for j, r in enumerate(cuts)}
    occupied = 0
    for v in cuts:
        check(not occupied & v['mask'], 'intersecting marked cuts')
        occupied |= v['mask']
    chart = []
    with path.open() as stream:
        next(stream)
        for line in stream:
            i, span, n, pairs = line.strip().split('\t')
            i, n = int(i), int(n)
            check(i == len(chart), 'state order')
            if i in labels:
                r = cuts[labels[i].bit_length()-1]
                check(n == r['inside'] and int(span, 16) == r['mask'], 'wrong marked state')
                row = {labels[i]: n}
            elif pairs == '-':
                row = {0: 1}
            else:
                row = {}
                for pair in pairs.split(','):
                    x, y = map(int, pair.split('/'))
                    for a, first in chart[x].items():
                        for b, second in chart[y].items():
                            check(not a & b, 'repeated graft')
                            row[a | b] = row.get(a | b, 0) + first*second
            check(sum(row.values()) == n, 'wrong marked cardinality')
            chart.append(row)
    return chart[-1]


def volume(path, cuts, stages, edges):
    hist = visitation(path, cuts)
    fresh = Counter()
    end = (1 << len(cuts))-1

    def labels(mask):
        return ','.join(str(r['tips']) for j,r in enumerate(cuts) if mask >> j & 1) or '-'

    for visited, trees in hist.items():
        inside = prod(r['inside'] for j,r in enumerate(cuts) if visited >> j & 1)
        contexts, rem = divmod(trees, inside)
        check(contexts > 0 and not rem, 'nonintegral joint exterior')
        for changed in range(end+1):
            if changed & ~visited:
                continue
            fresh[changed] += contexts*prod(
                r['full']-r['inside'] if changed >> j & 1 else r['inside']
                for j,r in enumerate(cuts) if visited >> j & 1)

    def number(choices):
        return sum(n for k,n in fresh.items() if not k & ~choices)

    active = 0
    for stage in stages:
        i, = [j for j,r in enumerate(cuts) if r['state'] == stage['state']]
        bit = 1 << i
        check(not active & bit and stage['before'] == number(active)
              and stage['exterior'] == edges[active, i]['exterior'], 'unpriced prefix')
        active |= bit
        check(stage['after'] == number(active), 'named prefix discrepancy')
    check(active == end and fresh[0] == sum(hist.values()), 'missing marked edit')
    anchors = sum(1 << j for j,r in enumerate(cuts) if r['tips'] in (20,33,70))
    check(anchors.bit_count() == 3, 'missing ancestors')
    extra = end^anchors
    distribution = [dict(mask=k, tips=labels(k), visits=hist.get(k, 0), replacements=fresh[k])
                    for k in range(end+1)]
    increments = []
    for k in range(end+1):
        if k & anchors:
            continue
        n = sum(v for i,v in fresh.items() if i & extra == k)
        increments.append(dict(tips=labels(k), cuts=k.bit_count(), starts=n))
    check(number(anchors) == increments[0]['starts']
          and number(end) == sum(v['starts'] for v in increments), 'increment partition')
    return distribution, increments
