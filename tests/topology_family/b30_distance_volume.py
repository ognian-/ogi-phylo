"""Count exact joint visits, allowing different states of the same clade.

Reconstruct the same final population via three certified histories. At
each prefix independently predict its overlap with the old final grammar.
"""
from collections import Counter
from math import prod

from b20_distance_report import check


def contexts(path, cuts):
    labels = {r['state']: 1 << j for j, r in enumerate(cuts)}
    check(len(labels) == len(cuts), 'duplicate marked state')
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
    hist = chart[-1]
    result = {}
    for visited, trees in hist.items():
        inside = prod(r['inside'] for j,r in enumerate(cuts) if visited >> j & 1)
        n, rem = divmod(trees, inside)
        check(n > 0 and not rem, 'nonintegral joint exterior')
        result[visited] = n
    for j,r in enumerate(cuts):
        marginal = sum(v for k,v in hist.items() if k >> j & 1)
        check(marginal == r['inside']*r['exterior']
              and (marginal == sum(hist.values())) == bool(r['mandatory_state']),
              'wrong visitation marginal')
    return result, hist


def split(counts, cuts):
    # Each entry records exactly those interiors using the enlarged
    # grammar outside the old one. A visit alone need not be new.
    fresh = Counter()
    for visited, count in counts.items():
        subset = visited
        while True:
            fresh[subset] += count*prod(
                r['full']-r['inside'] if subset >> j & 1 else r['inside']
                for j,r in enumerate(cuts) if visited >> j & 1)
            if not subset:
                break
            subset = (subset-1) & visited
    return fresh


def volume(paths, selections, stages, edges, costs):
    base, middle, old = (selections[k] for k in ('V','pre70','N'))
    ties = [(i,j) for i,a in enumerate(base) for j,b in enumerate(base)
            if i < j and a['mask'] & b['mask']]
    check(ties == [(2,3)] and base[2]['mask'] == base[3]['mask'], 'unexpected nested cuts')
    exclusive = sum(1 << i for i in ties[0])
    for v,m,n in zip(base,middle,old,strict=True):
        check(all(v[k] == m[k] == n[k] for k in ('tips','image','mask','full')),
              'changed graft identity')
        if v['tips'] in (20,33):
            check(v['inside'] < m['inside'] == n['inside'], 'missing old optional donor')
        elif v['tips'] == 70:
            check(v['inside'] == m['inside'] < n['inside'], 'missing old required donor')
        else:
            check(v['inside'] == m['inside'] == n['inside'], 'changed disjoint interior')

    shared = None
    profiles, extra = {}, {}
    for tag in ('V','pre70','N'):
        counts, hist = contexts(paths[tag], selections[tag])
        if shared is None:
            shared = counts
        check(counts == shared and all(k & exclusive != exclusive for k in hist), 'changed joint exteriors')
        profiles[tag] = hist
        extra[tag] = split(shared,selections[tag])
        check(extra[tag][0] == sum(hist.values()) and all(k & exclusive != exclusive for k in extra[tag]),
              'double use of a span')
    end = (1 << len(base))-1

    def labels(mask):
        return ','.join(str(r['state']) for j,r in enumerate(base) if mask >> j & 1) or '-'

    def number(tag, installed):
        return sum(n for k,n in extra[tag].items() if not k & ~installed)

    # Every old N tree remains in the final grammar. Before a given
    # intervention only the old V interior is possible there. Afterwards,
    # for the intersection with N, choose precisely its N interior.
    overlap = []
    active = 0
    for s in stages:
        i, = [j for j,r in enumerate(base) if r['state'] == s['state']]
        bit = 1 << i
        check(not active & bit and s['before'] == number('V',active)
              and s['exterior'] == edges[active, i]['exterior'], 'unpriced prefix')
        active |= bit
        common, after, before = 0, 0, 0
        for visited, c in shared.items():
            present = [j for j in range(len(base)) if visited >> j & 1]
            common += c*prod((old if active >> j & 1 else base)[j]['inside'] for j in present)
            mass = c*prod(base[j]['full' if active >> j & 1 else 'inside'] for j in present)
            after += mass
            if visited & bit:
                before += mass//base[i]['full']*base[i]['inside']
        check(s['after'] == after == number('V',active) and s['active_old'] == before,
              'wrong marked prefix')
        overlap.append(common)

    check(active == end and overlap[-1] == number('N',0)
          and all(number(t,end) == stages[-1]['after'] for t in profiles), 'different final populations')
    anchors = sum(1 << j for j,r in enumerate(base) if r['tips'] in (20,33,70))
    check(anchors.bit_count() == 3 and all(number(t,anchors) == costs[base[0]['state']]['anchor_total']
          for t in profiles), 'inherited recovery')
    for i,r in enumerate(base):
        if anchors >> i & 1:
            continue
        c = costs[r['state']]
        check(c['added_first'] == extra['V'][1 << i]
              and c['added_last'] == number('V',anchors | 1 << i)-number('V',anchors)
              and c['first'] == edges[0,i]['exterior'] and c['last'] == edges[anchors,i]['exterior'],
              'wrong first or last price')

    distribution = [dict(mask=k, states=labels(k), contexts=shared.get(k,0),
                         **{f'visits_{t}': h.get(k,0) for t,h in profiles.items()},
                         **{f'replacements_{t}': h[k] for t,h in extra.items()}) for k in range(end+1)]
    increments = []
    for k in range(end+1):
        if k & anchors:
            continue
        n = sum(v for i,v in extra['N'].items() if i & (end^anchors) == k)
        old_n = extra['N'][0] if not k else 0
        historical = extra['N'][k]
        check(n >= historical >= old_n, 'joint contribution')
        increments.append(dict(states=labels(k), cuts=k.bit_count(), starts=n,
                               previous=old_n, added=n-old_n, prior_interiors=historical,
                               changed_inherited=n-historical))
    check(sum(v['added'] for v in increments) == stages[-1]['after']-overlap[-1],
          'increment partition')
    return distribution, increments, overlap
