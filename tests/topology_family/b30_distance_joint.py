"""Upper bounds for every disjoint family of positive-gain offers.

For one change per clade the exact standalone increase is g. In a
bundle the gains at distinct states of that same clade add, since a
tree visits at most one. Let f be the largest new/old interior volume
ratio of those states. Installing the change after earlier changes
increases the existing extra mass by a factor at most f, and adds g
on the original base. The resulting recurrence never needs a joint
independence assumption.
"""
from collections import Counter, defaultdict
from fractions import Fraction

from b20_distance_report import check


def bound(menu, costs, selected, target, grouped):
    groups = defaultdict(list)
    for i in costs:
        groups[menu[i]['mask'] if grouped else i].append(i)
    offers = []
    for ids in groups.values():
        span = menu[ids[0]]['mask']
        gain = sum(costs[i]['added_last'] for i in ids)
        ratio = max(Fraction(menu[i]['full'],menu[i]['inside']) for i in ids)
        # Interchanging two adjacent factors shows that this order
        # minimizes the upper bound for every subsequence.
        offers.append((gain/(ratio-1),span,tuple(ids),ratio.numerator,ratio.denominator,gain))
    offers.sort()
    size = len(offers)
    names = [v[2] for v in offers]
    chosen = sum(1 << i for i,v in enumerate(names) if set(v) & selected)
    check({t for j,v in enumerate(names) if chosen >> j & 1 for t in v} == selected,
          'partial bundle or missing target')

    # Enumerate each feasible set once by taking only later neighbors.
    # A family may share no named tip. The recursion ends as soon as the
    # compatibility bitset empties, without imposing a size limit.
    spans = [v[1] for v in offers]
    later = [sum(1 << j for j in range(i+1,size) if not spans[i] & spans[j]) for i in range(size)]
    count, best = Counter(), {}
    selected_upper = None

    def visit(remaining, used, depth, p, q):
        nonlocal selected_upper
        while remaining:
            bit = remaining & -remaining
            remaining -= bit
            i = bit.bit_length()-1
            _, _, _, num, den, gain = offers[i]
            # Exact rational upper bound p/q without reductions in this loop.
            bottom = q*den
            top = p*num+bottom*gain
            mask = used | bit
            count[depth] += 1
            if mask == chosen:
                selected_upper = Fraction(top,bottom)
            elif depth not in best or top*best[depth][1] > bottom*best[depth][0]:
                best[depth] = top,bottom,mask
            rest = remaining & later[i]
            if rest:
                visit(rest,mask,depth+1,top,bottom)

    visit((1 << size)-1,0,1,0,1)
    check(selected_upper is not None and selected_upper >= target > 0, 'missing chosen packing')
    label = 'all_states' if grouped else 'single_state'
    rows = []
    for depth in sorted(count):
        p,q,m = best[depth]
        value = Fraction(p,q)
        ids = sorted(t for j,v in enumerate(names) if m >> j & 1 for t in v)
        rows.append(dict(model=label, offers=size, spans=depth, sets=count[depth],
                         selected=','.join(map(str,sorted(selected))), target_gain=target,
                         upper_selected=(selected_upper.numerator//selected_upper.denominator),
                         rival=','.join(map(str,ids)), upper_rival=p//q,
                         numerator=value.numerator, denominator=value.denominator))
    return rows


def audit(out, costs, cuts, tradeoffs):
    from b20_distance_report import records, one
    from b28_distance_report import numbers
    from b29_distance_report import table

    menu = table(out/'V-candidates.tsv')
    directory = out/'residual'
    baseline = tradeoffs[0]['total']
    current = tradeoffs[-1]['total']
    ceiling = records(out/'ceiling.tsv')
    check([r['model'] for r in ceiling] == ['single_state','all_states'], 'missing packing witness')
    bounds, receipts = [], []
    selected = {c['state'] for c in cuts[:3]}
    spans = {menu[i]['mask'] for i in selected}
    bundle = {i for i in costs if menu[i]['mask'] in spans}
    check(bundle == {10240,10241,10242,10330,16114,16115}, 'changed state bundles')
    for row in ceiling:
        grouped = row['model'] == 'all_states'
        value = numbers(row,'model')
        n = value['trees']
        check(n == value['self_pairs'] == value['common_B29'] and value['common_current'] == min(n,current)
              and (value['installed'] == 511 and n > current if grouped
                   else value['installed'] == 119 and n == tradeoffs[7]['total'] < current),
              'physical packing witness')
        exact = n-baseline
        cases = bound(menu,costs,bundle if grouped else selected,exact,grouped)
        check(all(r['upper_rival'] < exact for r in cases), 'joint gain not certified optimal')
        bounds.extend(cases)
        receipts.append(dict(**row, anchor_total=baseline, additional=exact,
                             disjoint_sets=sum(v['sets'] for v in cases),
                             best_rival_bound=max(v['upper_rival'] for v in cases),
                             outside_priced=n-min(n,current)))
    residual = []
    for r in records(directory/'active.tsv'):
        i = int(r['state'])
        gate = one(directory/f'{i}-gate.tsv')
        layers = list(map(numbers,records(directory/f'{i}-local.tsv')))
        check(menu[i]['image'] == int(r['image']) and menu[i]['gain'] == int(r['added']) == gate['added']
              and gate['trees'] == int(r['active_new']) and gate['state'] == i
              and gate['original_exposed'] == gate['miss'] > 0 and gate['minimal_floor'] < 629
              and not gate['eligible'] and [v['budget'] for v in layers] == [0,1,2]
              and layers[0]['missing_open'] > 0 and not layers[0]['missing_closed'],
              'unexercised residual stem')
        for v in layers:
            check(0 <= v['missing_open'] <= v['new_open'] and 0 <= v['missing_closed'] <= v['new_closed']
                  and v['work'] > 0, 'residual forest discrepancy')
            residual.append(dict(state=i, image=r['image'], original=gate['original_exposed'],
                                 floor=gate['minimal_floor'], **v))
    check({v['state'] for v in residual} == {10241,10242} and len(residual) == 6,
          'missing unpriced residual')
    return dict(joint=bounds, ceiling=receipts, residual=residual)
