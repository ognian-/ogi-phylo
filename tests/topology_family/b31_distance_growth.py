"""Reconcile fixed, reopened and matched-source nested interventions."""
from collections import defaultdict
from fractions import Fraction
from itertools import combinations
from math import prod

from b20_distance_report import check, one, records
from b28_distance_report import numbers
from b29_distance_report import multiplicity, table
from b30_distance_cost import tip_bound
from b30_distance_joint import bound
from b30_distance_volume import contexts, split

CHOSEN = {'V': [10240,10330,16114,16115,1437,5737,18444,10241,10242],
          'U': [11602,11604,17252,17253,1484,6855,24492],
          'J': [11602,11604,17252,17253,1484,6855,24492]}


def recount(path, menu, ids):
    # Direct substitution on the named grammar, used only for the
    # exceptional competitors whose independent growth bound survives.
    replacements = {i:menu[i]['full'] for i in ids}
    values = []
    with path.open() as stream:
        next(stream)
        for line in stream:
            i, _, n, pairs = line.strip().split('\t')
            i = int(i)
            check(i == len(values), 'out-of-order state')
            if i in replacements:
                total = replacements[i]
            elif pairs == '-':
                total = 1
            else:
                total = 0
                for pair in pairs.split(','):
                    x,y = map(int,pair.split('/'))
                    total += values[x]*values[y]
            check(total >= int(n), 'loss in a disjoint substitution')
            values.append(total)
    return values[-1]


def bipartite(path, label, menu, costs, grouped, selected, target, baseline):
    # Every feasible set here has at most one offer per side. Verify
    # this property on all pairs before relying on it for optimality.
    groups = defaultdict(list)
    for i in costs:
        groups[menu[i]['mask'] if grouped else i].append(i)
    choices = []
    for ids in groups.values():
        m = menu[ids[0]]['mask']
        left = bool(m & menu[11602]['mask'])
        right = bool(m & menu[17252]['mask'])
        check(left != right, 'intervention lacks a unique side')
        gain = sum(costs[i]['added_last'] for i in ids)
        delta = max(Fraction(menu[i]['full']-menu[i]['inside'],menu[i]['inside']) for i in ids)
        choices.append((ids,m,left,gain,delta))
    left = sum(c[2] for c in choices)
    right = len(choices)-left
    check(left and right, 'empty candidate side')
    model = 'all_states' if grouped else 'single_state'
    coarse,corrected = (0,[]),(0,[])
    survivors = []
    pair_count = 0
    chosen_upper = None
    for a,b in combinations(choices,2):
        check(bool(a[1] & b[1]) == (a[2] == b[2]), 'wrong conflict graph')
        if a[2] == b[2]:
            continue
        pair_count += 1
        ids = sorted(a[0]+b[0])
        cross = min(a[3]*b[4],b[3]*a[4])
        value = a[3]+b[3]+cross.numerator//cross.denominator
        if set(ids) == selected:
            chosen_upper = value
            continue
        coarse = max(coarse,(value,ids))
        if value >= target:
            actual = recount(path, menu, ids+CHOSEN[label][4:7])-baseline
            check(a[3]+b[3] <= actual <= value and actual < target, 'unresolved competitor')
            survivors.append(dict(panel=label, model=model, states=','.join(map(str,ids)),
                                  marginal=a[3]+b[3], upper=value, direct=actual,
                                  target=target, margin=target-actual))
            value = actual
        corrected = max(corrected,(value,ids))
    best_one = max((a[3],a[0]) for a in choices)
    check(best_one[0] < target <= chosen_upper and corrected[0] < target and pair_count == left*right,
          'joint comparison failed')
    report = []
    for n,count,raw,final in ((1,len(choices),best_one,best_one),(2,pair_count,coarse,corrected)):
        report.append(dict(panel=label,model=model,spans=n,left=left,right=right,
                           sets=count,selected=','.join(map(str,sorted(selected))),
                           target_gain=target, upper_selected=chosen_upper,
                           largest_initial=raw[0], exact_recounts=len(survivors) if n==2 else 0,
                           rival=','.join(map(str,final[1])),upper_rival=final[0]))
    return report,survivors


def scan(out, label, path, menu, targets):
    cuts = [menu[i] for i in CHOSEN[label]]
    occupied = 0
    for r in cuts[4:7]:
        check(not occupied & r['mask'], 'overlapping anchors')
        occupied |= r['mask']
    candidates = {i for i,r in menu.items() if not r['mask'] & occupied}
    counts = multiplicity(path)
    rows = list(map(numbers,records(out/f'{label}-costs.tsv')))
    costs = {r['state']:r for r in rows}
    check(len(costs) == len(rows) and costs.keys() == candidates
          and all(v['anchor_total'] == targets[0] for v in rows), 'incomplete menu prices')
    for i,c in costs.items():
        r = menu[i]
        check(c['image'] == r['image'] and c['tips'] == r['tips'] and c['multiplicity'] == counts[r['mask']]
              and 0 < c['first'] <= c['last'] and c['after'] >= c['before'] == r['exterior']
              and c['added_first'] == r['gain'] and c['added_last'] == (r['full']-r['inside'])*c['after'],
              'changed exterior or gain')
    ranked = sorted(costs,key=lambda i:(-Fraction(costs[i]['added_last'],costs[i]['first']),i))
    by_gain = sorted(costs,key=lambda i:(-costs[i]['added_last'],i))
    chosen = []
    used = 0
    for i in ranked:
        if not menu[i]['mask'] & used:
            used |= menu[i]['mask']
            chosen.append(i)
    check(chosen == ([10240,16114,10330] if label=='V' else [11602,17252]), 'wrong leading cuts')
    chosen_masks = {menu[i]['mask'] for i in chosen}
    bundle = {i for i in costs if menu[i]['mask'] in chosen_masks}
    check(bundle == set(CHOSEN[label])-set(CHOSEN[label][4:7]), 'incomplete bundle')
    screen = [dict(panel=label, positive=len(menu), disjoint=len(costs),
                   distinct_spans=len({menu[i]['mask'] for i in costs}),
                   distinct_images=len({r['image'] for r in rows}), anchor_total=targets[0])]
    shortlist = [dict(panel=label,rank=j+1,gain_rank=by_gain.index(i)+1,selected=int(i in bundle),**costs[i])
                 for j,i in enumerate(ranked) if j<10 or i in bundle]
    results = dict(screen=screen,costs=shortlist,joint=[],recounts=[])
    if label=='V':
        results['charges'], results['packing'] = tip_bound(menu,costs,chosen)
    for grouped,selected in ((False,set(chosen)),(True,bundle)):
        goal = targets[1+int(grouped)] - targets[0]
        if label == 'V':
            orders = bound(menu,costs,selected,goal,grouped)
            check(all(r['upper_rival'] < goal for r in orders), 'unresolved fixed choice')
            for r in orders:
                results['joint'].append(dict(panel=label,model=r['model'],spans=r['spans'],left='-',right='-',
                                         sets=r['sets'],selected=r['selected'],target_gain=r['target_gain'],
                                         upper_selected=r['upper_selected'],largest_initial=r['upper_rival'],
                                         exact_recounts=0,rival=r['rival'],upper_rival=r['upper_rival']))
        else:
            report,survivors = bipartite(path,label,menu,costs,grouped,selected,goal,targets[0])
            results['joint'].extend(report)
            results['recounts'].extend(survivors)
    return cuts,costs,results


def marked(label, path, cuts, costs, targets, steps):
    common,hist = contexts(path,cuts)
    extra = split(common,cuts)
    end = (1 << len(cuts))-1
    anchors = 112
    single = 119 if label=='V' else 117

    def size(mask):
        return sum(n for k,n in extra.items() if not k & ~mask)

    check((size(anchors),size(single),size(end)) == targets and size(0) == sum(hist.values()),
          'wrong marked panel count')
    for j,c in enumerate(cuts):
        if not anchors >> j & 1:
            check(costs[c['state']]['added_last'] == size(anchors | 1 << j)-size(anchors),
                  'wrong anchored gain')
    for i,j in combinations(range(len(cuts)),2):
        if cuts[i]['mask'] & cuts[j]['mask']:
            check(cuts[i]['mask'] == cuts[j]['mask']
                  and not any(k >> i & k >> j & 1 for k in hist), 'overlapping visits')
    if label=='J':
        active = 0
        for stage in steps:
            j, = [j for j,c in enumerate(cuts) if c['state'] == stage['state']]
            check(not active >> j & 1 and stage['before'] == size(active), 'incorrect active order')
            active |= 1 << j
            check(stage['after'] == size(active), 'incorrect marked prefix')
        check(active == end, 'incomplete nested plan')

    def names(k):
        return ','.join(str(c['state']) for j,c in enumerate(cuts) if k >> j & 1) or '-'

    distribution = [dict(panel=label, mask=k, states=names(k), contexts=common.get(k,0),
                         visits=hist.get(k,0), replacements=extra[k]) for k in range(end+1)
                    if k in hist or k in extra]
    parts = [dict(panel=label, states=names(k), cuts=k.bit_count(),
                  starts=sum(v for i,v in extra.items() if i & (end^anchors) == k))
             for k in range(end+1) if not k & anchors]
    check(parts[0]['starts'] == targets[0] and sum(v['starts'] for v in parts) == targets[-1],
          'incomplete partition by changed interiors')
    return common,hist,distribution,parts


def prefixes(old, cuts, common, steps, panels):
    # V uses the same states before any interventions. The new 31-tip
    # donors strictly contain the old ones, so change their volumes
    # again after the two remaining 36-tip states have been installed.
    now = [c['inside'] for c in cuts]
    prior = [old[c['state']] for c in cuts]
    for j in (0,1,2,3):
        now[j] = prior[j]['full']

    def number(bit=0):
        return sum(v*prod(n for i,n in enumerate(now) if k >> i & 1)
                   for k,v in common.items() if not bit or k & bit)

    for step,j in zip(steps,(7,8,2,3),strict=True):
        check(step['before'] == number() and step['active_old'] == number(1 << j)
              and step['mask'] == cuts[j]['mask'], 'old prefix or active branch')
        now[j] = cuts[j]['full']
        check(step['after'] == number() and step['active_new'] == number(1 << j),
              'new prefix or active branch')
    check(number() == panels['same_prefix'], 'changed fresh prefix')
    # Predict intersections with all three fixed-menu families. Each
    # installed volume in the common grammar is capped at that family's
    # interior volume. The nested changes add no in-menu starts.
    caps = {
        'common_M': [r['full' if j < 7 else 'inside'] for j,r in enumerate(prior)],
        'common_C': [r['full'] for r in prior],
        'common_fixed': [r['full'] for r in cuts],
    }
    for j,c in enumerate(cuts):
        check(c['mask'] == prior[j]['mask'] and c['inside'] == prior[j]['inside']
              and caps['common_M'][j] <= caps['common_C'][j] <= caps['common_fixed'][j],
              'wrong common volume cap')
    expected = []
    for key,cap in caps.items():
        now[:] = [r['full' if j < 4 else 'inside'] for j,r in enumerate(prior)]
        for k,j in enumerate((7,8,2,3,None,None,None,None,4,5,6)):
            if j is not None:
                now[j] = cap[j]
            if len(expected) <= k:
                expected.append({})
            expected[k][key] = number()
    return expected


def next_round(out, steps):
    """The next fixed menu is a look-ahead. Its volume stays outside the proof."""
    pre = out/'plan/17253-all.tsv'
    menu = table(out/'K-candidates.tsv')
    anchors = [1530,7458,26220]
    check(all(menu[i]['mask'] == r['mask'] and menu[i]['image'] == r['image']
              for i,r in zip(anchors,steps[8:],strict=True)), 'missing next anchor')
    occupied = sum(menu[i]['mask'] for i in anchors)
    counts = multiplicity(pre)
    rows = list(map(numbers,records(out/'K-costs.tsv')))
    costs = {r['state']:r for r in rows}
    previous = steps[-1]['after']
    check(len(costs) == len(rows) and costs.keys() == {i for i,v in menu.items() if not v['mask'] & occupied},
          'incomplete look-ahead')
    for i,c in costs.items():
        v = menu[i]
        check(c['anchor_total'] == previous and c['image'] == v['image'] and c['tips'] == v['tips']
              and c['multiplicity'] == counts[v['mask']] and 0 < c['first'] <= c['last']
              and c['before'] == v['exterior'] <= c['after'] and c['added_first'] == v['gain']
              and c['added_last'] == (v['full']-v['inside'])*c['after'], 'next prices or gains')
    picked = sorted(costs,key=lambda i:(-Fraction(costs[i]['added_last'],costs[i]['first']),i))[:2]
    check(picked == [18939,25818] and not menu[picked[0]]['mask'] & menu[picked[1]]['mask']
          and menu[picked[0]]['mask'] & steps[6]['mask'] == menu[picked[0]]['mask']
          and menu[picked[1]]['mask'] & steps[4]['mask'] == steps[4]['mask'], 'unexpected next nesting')
    cases = []
    total = recount(pre,menu,picked+anchors)
    _,visits = contexts(pre,[menu[i] for i in picked])
    check(not visits.get(3,0) and total == previous + sum(costs[i]['added_last'] for i in picked),
          'unexpected next co-occurrence')
    for grouped in (False,True):
        data = bound(menu,costs,set(picked),total-previous,grouped)
        check(all(r['upper_rival'] < total-previous for r in data),'unresolved next competitor')
        cases.extend(data)
    result = []
    for i,v in zip(picked,records(out/'next/active.tsv'),strict=True):
        gate = one(out/f'next/{i}-gate.tsv')
        c = costs[i]
        m = menu[i]
        check(int(v['state']) == gate['state'] == i and int(v['mask'],16) == m['mask']
              and all(int(v[k]) == c[k] for k in ('tips','image','first','last'))
              and int(v['common_priced']) == previous and int(v['common_B30']) == int(v['self_pairs']) == total
              and int(v['active_new']) == gate['trees'] and gate['added'] == m['gain']
              and int(v['active_old']) == gate['trees']-gate['added']
              and gate['original_exposed'] == gate['miss'] > 0 and gate['minimal_floor'] < 629
              and not gate['eligible'], 'incorrect look-ahead comparison')
        result.append(dict(**v, anchored_gain=c['added_last'], joint_gain=total-previous, visits_both=visits.get(3,0),
                           original_exposed=gate['original_exposed'], floor=gate['minimal_floor'],
                           miss=gate['miss'], eligible=gate['eligible'], priced=0))
    return {'next': result, 'next-joint':cases}
