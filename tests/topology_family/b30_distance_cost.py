"""Measure the error of charging each changed exterior independently."""
from itertools import combinations, permutations

from b20_distance_report import check


def shared_donor(path, a, b):
    # Count shared productions directly in the licensed grammar. Do not
    # infer this number from the planner's joint prices.
    rows = []
    with path.open() as stream:
        next(stream)
        for line in stream:
            i, _, _, pairs = line.strip().split('\t')
            check(int(i) == len(rows), 'wrong donor order')
            rows.append(pairs)
            if int(i) == max(a,b):
                break

    def closure(start):
        todo, seen = [start], set()
        while todo:
            i = todo.pop()
            if i in seen:
                continue
            seen.add(i)
            if rows[i] != '-':
                for p in rows[i].split(','):
                    todo.extend(map(int,p.split('/')))
        return seen

    def products(states):
        return sum(1+rows[i].count(',') for i in states if rows[i] != '-')

    first, second = closure(a), closure(b)
    return products(first), products(second), products(first & second)


def compare(grammar, cuts, visits, edge):
    size = len(cuts)
    states = [r['state'] for r in cuts]

    def first(i):
        return edge[0,i]['exterior']

    def shift(i,j):
        return edge[1 << j,i]['exterior'] - first(i)

    # Reachability comes from the independently marked old charts.
    # Measure each previously installed change at a reachable receiver.
    delta = [max(shift(i,j) for i in range(size) if i != j) for j in range(size)]
    check(min(delta) > 0, 'unobservable increment')
    joint = [0]*size
    pairs, shared = [], []
    for i,j in combinations(range(size),2):
        bits = (1 << i) | (1 << j)
        common = [v for v in visits if v['mask'] & bits == bits]
        counts = {t:sum(v[f'visits_{t}'] for v in common) for t in ('V','N')}
        check(bool(counts['V']) == bool(counts['N']), 'changed joint availability')
        seen = bool(counts['V'])
        if seen:
            joint[i] |= 1 << j
            joint[j] |= 1 << i
        check(shift(i,j) == seen*delta[j] and shift(j,i) == seen*delta[i], 'nonuniform first increment')
        identical = cuts[i]['mask'] == cuts[j]['mask']
        overlap = 0
        if identical:
            a,b,overlap = shared_donor(grammar,cuts[i]['image'],cuts[j]['image'])
            check(not seen and a == edge[0,i]['donor_rules'] and b == edge[0,j]['donor_rules']
                  and 0 < overlap < min(a,b), 'wrong common production count')
            shared.append((bits,overlap))
        pairs.append(dict(left=states[i], right=states[j], same_span=int(identical),
                          visits_V=counts['V'], visits_N=counts['N'], add_left=shift(j,i),
                          add_right=shift(i,j), shared_rules=overlap))
    check(len(shared) == 1 and sum(not p['visits_V'] for p in pairs) == 2,
          'missing same-span or disjoint exclusion')

    def prediction(i, prior):
        changes = sum(v for j,v in enumerate(delta) if prior >> j & 1)
        available = prior & joint[i]
        reachable = sum(v for j,v in enumerate(delta) if available >> j & 1)
        correction = sum(n for bits,n in shared if available & bits == bits)
        return first(i)+changes, first(i)+reachable, first(i)+reachable-correction

    costs = {k:prediction(k[1],k[0]) for k in edge}
    check(all(v[2] == edge[k]['exterior'] for k,v in costs.items()), 'unexplained exterior interactions')
    orders = []
    for order in permutations(range(size)):
        prior, path = 0, []
        for i in order:
            path.append(costs[prior,i])
            prior |= 1 << i
        scores = tuple((sum(v),max(v)) for v in zip(*path))
        orders.append((scores,tuple(states[i] for i in order)))
    report = []
    for j,label in enumerate(('all_pairs','reachable','shared_donor')):
        scores, order = min(orders,key=lambda row:(row[0][j],row[1]))
        differences = [s[j][0]-s[2][0] for s,_ in orders]
        check(min(differences) >= 0, 'underpriced order')
        report.append(dict(model=label, edges=len(costs), wrong_edges=sum(v[j]!=v[2] for v in costs.values()),
                           orders=len(orders), tied_minima=sum(s[j] == scores[j] for s,_ in orders),
                           wrong_totals=sum(x != 0 for x in differences),
                           maximum_error=max(differences), order=','.join(map(str,order)),
                           predicted=scores[j][0], actual=scores[2][0], actual_peak=scores[2][1]))
    return pairs, report


def tip_bound(menu, costs, selected):
    """Certify additive upper bounds for arbitrary disjoint offer sets."""
    from collections import Counter
    from fractions import Fraction

    # Charge each named tip at most once in a feasible disjoint packing.
    # Allocate only on the proposed spans so that the sum of all charges
    # can meet the selected total exactly.
    owners = {}
    for i in selected:
        for t in range(297):
            if menu[i]['mask'] >> t & 1:
                check(t not in owners, 'non-disjoint selection')
                owners[t] = i
    present = {i: sorted(t for t in owners if menu[i]['mask'] >> t & 1) for i in costs}
    check(all(present.values()), 'selected packing is not maximal')
    result, totals = [], []
    for model in ('gain','gain_per_product'):
        weight = {i: Fraction(c['added_last'], 1 if model == 'gain' else c['first'])
                  for i,c in costs.items()}
        remaining = {i: weight[i] for i in selected}
        charge = Counter()
        for i in sorted(costs, key=lambda i:(-weight[i],i)):
            if i in selected:
                continue
            # One extra unit on each rival makes the witness strict.
            need = weight[i]+1-sum(charge[t] for t in present[i])
            for t in present[i]:
                if need <= 0:
                    break
                j = owners[t]
                increment = min(need,remaining[j])
                charge[t] += increment
                remaining[j] -= increment
                need -= increment
            check(need <= 0, 'greedy tip bound did not close')
        for i in selected:
            charge[present[i][0]] += remaining[i]

        # Verify the witness directly against all named offers. The
        # heuristic used to find the charges is irrelevant here.
        for t,p in sorted(charge.items()):
            check(p >= 0, 'negative dual charge')
            if p:
                result.append(dict(model=model, tip=t, state=owners[t],
                                   numerator=p.numerator, denominator=p.denominator))
        paid = {i: sum(p for t,p in charge.items() if menu[i]['mask'] >> t & 1) for i in costs}
        objective = sum(weight[i] for i in selected)
        check(sum(charge.values()) == objective and
              all(paid[i] == weight[i] if i in selected else paid[i] > weight[i] for i in costs),
              'uncovered rival or incorrect dual total')
        totals.append(dict(model=model, candidates=len(costs), strict=len(costs)-len(selected),
                           chosen=','.join(map(str,selected)), tips=sum(p > 0 for p in charge.values()),
                           numerator=objective.numerator, denominator=objective.denominator))
    return result, totals
