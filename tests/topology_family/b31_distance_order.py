"""Reconcile exterior prices with the old and new shared productions."""
from collections import Counter
from itertools import combinations, permutations

from b20_distance_report import check
from b30_distance_cost import shared_donor


def retired(path, cuts):
    labels = {c['state']: 1 << j for j,c in enumerate(cuts)}
    bypass = 1 << len(cuts)
    with path.open() as stream:
        next(stream)
        pairs = [line.strip().split('\t')[-1] for line in stream]
    # Each root-to-production path encounters at most one of the
    # antichain cuts. Any bypass leaves the production live. Otherwise
    # all of its owners must be switched before it can disappear.
    via = [0]*len(pairs)
    via[-1] = bypass
    old = Counter()
    for i in reversed(range(len(pairs))):
        check(via[i], 'unreachable source state')
        if i in labels:
            check(via[i] == bypass, 'nested source states')
            via[i] = labels[i]
        if pairs[i] == '-':
            continue
        if not via[i] & bypass:
            old[via[i]] += 1+pairs[i].count(',')
        for pair in pairs[i].split(','):
            a,b = map(int,pair.split('/'))
            via[a] |= via[i]
            via[b] |= via[i]
    return old


def predict(source, donor, cuts, visits, edge):
    size = len(cuts)
    old = retired(source,cuts)
    new = Counter({1 << i:edge[0,i]['donor_rules'] for i in range(size)})
    joint = [0]*size
    pairs = []
    for i,j in combinations(range(size),2):
        bits = (1 << i) | (1 << j)
        n = sum(v for k,v in visits.items() if k & bits == bits)
        same = cuts[i]['mask'] == cuts[j]['mask']
        if same:
            check(not n, 'simultaneous states at the same span')
            a,b,shared = shared_donor(donor,cuts[i]['image'],cuts[j]['image'])
            check(new[1 << i] == a and new[1 << j] == b and 0 < shared <= min(a,b),
                  'inconsistent donor overlap')
            new[bits] = -shared
        else:
            check(n > 0, 'disjoint choices have no common visit')
        if n:
            joint[i] |= 1 << j
            joint[j] |= 1 << i
        pairs.append(dict(left=cuts[i]['state'], right=cuts[j]['state'], same_span=int(same),
                          same_image=int(cuts[i]['image'] == cuts[j]['image']), common=n,
                          shared_donor=-new[bits], joint_retirement=old[bits]))
    check(old[3] > 0 and not old[12] and {v for v in old if v.bit_count() > 1} == {3},
          'missing shared old productions')
    models = ('all_pairs','reachable','shared_donor','joint_retirement')
    prices = {}
    for (prior,i),r in edge.items():
        first = edge[0,i]['exterior']
        single = lambda k: sum(new[1 << j]-old[1 << j] for j in range(size) if k >> j & 1)
        available = prior & joint[i]
        retained = first-sum(v for k,v in old.items() if not k & ~available)
        imported = sum(v for k,v in new.items() if not k & ~available)
        check((retained,imported) == (r['base'],r['donors']), 'wrong cost decomposition')
        naive = first+single(prior)
        reachable = first+single(available)
        sharing = first+imported-sum(old[1 << j] for j in range(size) if available >> j & 1)
        prices[prior,i] = naive,reachable,sharing,retained+imported

    orders = []
    for seq in permutations(range(size)):
        prior,path = 0,[]
        for i in seq:
            path.append(prices[prior,i])
            prior |= 1 << i
        scores = tuple((sum(v),max(v)) for v in zip(*path))
        orders.append((scores,tuple(cuts[i]['state'] for i in seq)))
    report = []
    for j,label in enumerate(models):
        scores, order = min(orders,key=lambda row:(row[0][j],row[1]))
        differences = [s[j][0]-s[-1][0] for s,_ in orders]
        check(min(differences) >= 0, 'underpriced order')
        report.append(dict(model=label, edges=len(prices), wrong_edges=sum(v[j]!=v[-1] for v in prices.values()),
                           orders=len(orders), tied_minima=sum(s[j] == scores[j] for s,_ in orders),
                           wrong_totals=sum(x != 0 for x in differences),
                           maximum_error=max(differences), order=','.join(map(str,order)),
                           predicted=scores[j][0], actual=scores[-1][0], actual_peak=scores[-1][1]))
    return pairs, report
