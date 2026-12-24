"""Paired T30 policy costs, release predictions and donor sensitivity."""
from collections import defaultdict
from itertools import product

from a15_founder import check, table
from a15_founder_native import read
from t28_live_report import ENDPOINT, endpoint, value
from t28_live_run import COST
from t30_forecast import LANES, REPLICATES, CAP
from t30_live_open import GROUPS, FILES, METHODS, save

PUBLISH = [*FILES, 't30-forecast-results.tsv', 't30-forecast-independence.tsv',
           *['t30-live-'+k+'.tsv' for k in ('endpoints', 'audit', 'repairs', 'effects',
                                            'grants', 'budgets', 'summary', 'frontier', 'paired')]]
CAPS = ('quarter', 'half', 'full', 'wait5', 'first', 'all')
KEYS = ('group', 'lane', 'replicate')
BASELINES = ('first', 'second', 'transfer', 'wait5')


def key(r):
    return tuple(int(r[k]) for k in KEYS)


def validate_decisions(rows, offers):
    """Reconstruct the five deployments independently from the frozen masks."""
    seen = set()
    for r in rows:
        g, lane, rep = key(r)
        name = r['method']
        check(name in METHODS and (key(r), name) not in seen, 'extra decision')
        seen.add((key(r), name))
        use = 1-rep if name == 'transfer' else rep
        local = offers[g, lane, rep]
        witness = offers[g, lane, use]
        check([q['mask'] for q in local] == [q['mask'] for q in witness], 'different offers')
        check([q['name'] for q in witness] in (['a'], ['a','b']), 'invalid candidate set')
        selected = '-' if name == 'wait5' else 'a'
        draw = compare = credit = 0
        evidence = '-'
        if len(witness) == 2:
            if name == 'second':
                selected = 'b'
            if name in ('release', 'transfer'):
                evidence = str(use)
                a, b = witness
                if int(b['used'], 16).bit_count() > int(a['used'], 16).bit_count():
                    selected = 'b'
                draw = int(a['sample']) + int(b['sample'])
                compare = 1 + int(a['probes']) + int(b['probes'])
                if name == 'release':
                    credit = int((a if selected == 'a' else b)['sample'])
        check((r['selected'], r['witness']) == (selected, evidence) and
              tuple(int(r[k]) for k in ('draws','probes','screen','credit')) ==
              (draw, compare, draw+compare, credit), 'different decision or cost')
    check(seen == set(product(offers, METHODS)), 'incomplete decisions')


def bill(r, choice):
    # A two-draw decision precedes the selected native installation. At the
    # first grant the source already paid for is credited exactly once.
    extra = int(choice['screen']) if r['stage'] != 'base' else 0
    if r['stage'] in ('grant1', 'repair', 'grant2'):
        extra -= int(choice['credit'])
    return int(r['tbr']), int(r['profile']), int(r['grammar'])+extra


def budget(name, group):
    if name == 'all':
        return None
    if name in ('wait5', 'first'):
        choice, path = group[name]
        return bill(path[-1], choice)
    divisor = {'quarter': 4, 'half': 2, 'full': 1}[name]
    return tuple(x//divisor for x in CAP)


def affordable(choice, path, cap):
    last = path[0]
    prior = (0, 0, 0)
    for r in path:
        q = bill(r, choice)
        check(all(a <= b for a,b in zip(prior, q)), 'nonmonotone policy bill')
        prior = q
        if cap is None or all(x <= y for x,y in zip(q, cap)):
            last = r
    return last


def compare(ids, name, group):
    cap = budget(name, group)
    reached = {k: affordable(*pair, cap) for k, pair in group.items()}
    for k in METHODS:
        c, path = group[k]
        r = reached[k]
        tbr, profile, grammar = bill(r, c)
        out = dict(zip(KEYS, ids, strict=True))
        out.update(cap=name, method=k, chosen=c['selected'], stage=r['stage'],
                   price=r['price'], count=r['count'], tbr=tbr, profile=profile, grammar=grammar,
                   net_screen=grammar-int(r['grammar']), complete=int(r['stage'] == 'grant2'),
                   key=r['key'])
        for baseline in BASELINES:
            a, b = value(r), value(reached[baseline])
            out[baseline+'_price'] = b[0]-a[0]
            out[baseline+'_result'] = (a > b)-(a < b)
            out[baseline+'_volume'] = a[1]-b[1] if a[0] == b[0] else '-'
        yield out


def brief(rows):
    def total(k):
        return sum(int(r[k]) for r in rows)
    out = dict(cap=rows[0]['cap'], method=rows[0]['method'], complete=total('complete'),
               score=total('price'), at629=sum(int(r['price']) == 629 for r in rows),
               tbr=total('tbr'), profile=total('profile'), grammar=total('grammar'),
               net_screen=total('net_screen'))
    for b in BASELINES:
        out[b+'_price'] = total(b+'_price')
        outcomes = [r[b+'_result'] for r in rows]
        out[b+'_wtl'] = '/'.join(str(outcomes.count(x)) for x in (1, 0, -1))
        out[b+'_volume'] = sum(r[b+'_volume'] for r in rows if r[b+'_volume'] != '-')
    return out


def frontier(groups):
    # One common clock for all three resource caps. Compress adjacent intervals
    # with the same aggregate comparison.
    cap = 192000000
    check(tuple(cap//x for x in CAP) == (48,64,3), 'different clock')
    def ticks(c, path):
        out = {}
        for r in path:
            t, p, g = bill(r, c)
            out[max(48*t, 64*p, 3*g)] = value(r)
        return out
    def at(events, t):
        return events[max(k for k in events if k <= t)]
    for m, ref in [('release', 'first'), ('release', 'transfer'), ('release', 'wait5'),
                   ('first', 'wait5'), ('second', 'first')]:
        both = [(ticks(*g[m]), ticks(*g[ref])) for g in groups]
        bounds = sorted({t for pair in both for path in pair for t in path if t <= cap} | {cap+1})
        previous = None
        for lo, hi in zip(bounds, bounds[1:]):
            endpoints = [(at(a, lo), at(b, lo)) for a,b in both]
            result = dict(score_gain=sum(a[0]-b[0] for a,b in endpoints),
                          wins=sum(a>b for a,b in endpoints), losses=sum(a<b for a,b in endpoints),
                          score_wins=sum(a[0]>b[0] for a,b in endpoints),
                          score_losses=sum(a[0]<b[0] for a,b in endpoints),
                          volume_gain=sum(a[1]-b[1] for a,b in endpoints if a[0]==b[0]))
            if previous != result:
                if previous is not None:
                    yield dict(method=m, reference=ref, first_tick=start, last_tick=lo-1, **previous)
                start, previous = lo, result
        yield dict(method=m, reference=ref, first_tick=start, last_tick=cap, **previous)


def forecast(ids, offers, group, effects):
    out = dict(zip(KEYS, ids, strict=True))
    a, b = offers[0], offers[-1]
    check((a['rank'], a['price'], a['count'], a['size']) ==
          (b['rank'], b['price'], b['count'], b['size']), 'unmatched pair')
    peak = max(value(group[k][1][-1]) for k in ('first','second'))
    unequal = value(group['first'][1][-1]) != value(group['second'][1][-1])
    out.update(offers=len(offers), first=a['released'], second=b['released'],
               choice=group['release'][0]['selected'], transfer=group['transfer'][0]['selected'],
               informative=int(unequal), different=int(a['released'] != b['released']),
               actual_different=int(effects[0]['freed'] != effects[-1]['freed']),
               best_price=-peak[0], best_count=peak[1])
    for k in ('first','second','release','transfer'):
        out[k+'_hit'] = int(value(group[k][1][-1]) == peak)
    for r, eff in zip(offers, effects, strict=True):
        check((r['name'], r['used'], r['released']) == (eff['name'], eff['predicted_mask'],
              eff['predicted']), 'misaligned prediction')
        check(int(r['selected']) == int(r['name'] == out['choice']), 'wrong offer flag')
    return out


def independence(groups, offers):
    """Distinguish changes of prefix from a fresh draw on an identical state."""
    for g in range(GROUPS):
        for kind in ('replicate', 'lane'):
            for z in range(2):
                a, b = ((g,z,0),(g,z,1)) if kind == 'replicate' else ((g,0,z),(g,1,z))
                ca, cb = groups[a]['release'][0], groups[b]['release'][0]
                out = dict(group=g, varying=kind, fixed=z,
                           same_pair=int([r['rights'] for r in offers[a]] ==
                                         [r['rights'] for r in offers[b]]),
                           same_choice=int(ca['selected'] == cb['selected']))
                for k in ('first', 'second', 'release', 'wait5'):
                    p, q = ({r['stage']: r for r in groups[x][k][1]} for x in (a, b))
                    for stage in ('grant1','grant2'):
                        for field in ('source','donor'):
                            out[f'{k}_{stage}_{field}'] = int(p[stage][field] == q[stage][field])
                    out[k+'_value'] = int(value(p['grant2']) == value(q['grant2']))
                yield out


def summarize(live, dest):
    def data(stem):
        return read(live / ('t30-'+stem+'.tsv'))
    offers, effects, paths = defaultdict(list), defaultdict(list), defaultdict(list)
    for r in data('forecast-offers'):
        offers[key(r)].append(r)
    for r in data('live-effects'):
        effects[key(r)].append(r)
    decisions_read = data('forecast-choices')
    validate_decisions(decisions_read, offers)
    choice = {(key(r), r['method']): r for r in decisions_read}
    for r, tag in zip(data('live-actions'), data('live-labels'), strict=True):
        check(all(r[k] == tag[k] for k in (*KEYS,'arm','offer','stage','price','count')),
              'inconsistent label')
        check(int(r['grammar']) == sum(int(r[k]) for k in COST[2:]), 'chart or sampling bill')
        path = paths[key(r), r['arm'], r['offer']]
        check(not path or value(r) >= value(path[-1]), 'uphill path')
        path.append(r | tag)
    check(len(paths) == GROUPS*LANES*REPLICATES+sum(len(v) for v in offers.values()),
          'incomplete controls')
    endpoints = []
    for ((g, lane, rep), arm, name), path in paths.items():
        record = endpoint(g, arm, name, path)
        endpoints.append([g,lane,rep,*record[1:]])
    table(dest / 't30-live-endpoints.tsv', ENDPOINT.replace('group ', 'group lane replicate '), endpoints)
    groups, results, budgets, totals = {}, [], [], []
    for ids in product(range(GROUPS), range(LANES), range(REPLICATES)):
        group = groups[ids] = {}
        for k in METHODS:
            c = choice[ids,k]
            arm = 'wait5' if k == 'wait5' else 'refill'
            group[k] = c, paths[ids, arm, c['selected']]
            check(group[k][1][-1]['stage'] == 'grant2', 'incomplete horizon')
        results.append(forecast(ids, offers[ids], group, effects[ids]))
        for cap in CAPS:
            budgets.extend(compare(ids, cap, group))
    by_group = []
    for cap, method in product(CAPS, METHODS):
        part = [r for r in budgets if r['cap'] == cap and r['method'] == method]
        check(len(part) == GROUPS*LANES*REPLICATES, 'missing trajectory')
        totals.append(brief(part))
        if method == 'release':
            for g in range(GROUPS):
                by_group.append(dict(group=g, **brief([r for r in part if r['group'] == g])))
    for name, body in [('live-frontier', list(frontier(groups.values()))),
                       ('forecast-results', results), ('forecast-independence', list(independence(groups, offers))),
                       ('live-budgets', budgets), ('live-summary', totals), ('live-paired', by_group)]:
        save(dest / f't30-{name}.tsv', body)
