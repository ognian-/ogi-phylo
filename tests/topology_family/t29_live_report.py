"""Audit costs and compare the prospective policies within each held group."""
from collections import defaultdict
from fractions import Fraction
from itertools import combinations

from a15_founder import check, table
from a15_founder_native import read
from t28_live_report import ENDPOINT, endpoint, value
from t28_live_run import COST
from t29_live_open import GROUPS, save
from t29_forecast import MATCHED, CONTROLS, FILES, metric

PUBLISH = [*FILES, 't29-forecast-results.tsv', 't29-forecast-accuracy.tsv',
           't29-forecast-comparison.tsv', 't29-live-frontier.tsv',
           *['t29-live-'+k+'.tsv' for k in ('endpoints', 'audit', 'repairs', 'effects',
                                            'grants', 'budgets', 'summary')]]
METHODS = (*CONTROLS, *MATCHED)
CAPS = ('quarter', 'half', 'full', 'wait5', 'direct', 'all')


def quote(row, choice):
    # The raw path paid for its selected installation, two draws, proposals,
    # refill and actual charts. It reused the first precomputed draw if present.
    pre = row['stage'] != 'base'
    drawn = row['stage'] in ('grant1', 'repair', 'grant2')
    extra = sum(int(choice[k]) for k in ('screen', 'prediction', 'samples')) if pre else 0
    if drawn:
        extra -= int(choice['reused'])
    return int(row['tbr']), int(row['profile']), int(row['grammar'])+extra


def budget(name, group):
    if name == 'all':
        return None
    if name in ('wait5', 'direct'):
        policy, path = group[name]
        return quote(path[-1], policy)
    n = {'quarter': 1, 'half': 2, 'full': 4}[name]
    return (n*1000000, n*750000, n*16000000)


def affordable(path, choice, cap):
    last = path[0]
    prior = (0, 0, 0)
    for r in path:
        bill = quote(r, choice)
        check(all(a <= b for a,b in zip(prior, bill)), 'nonmonotone policy bill')
        prior = bill
        if cap is None or all(x <= y for x,y in zip(bill, cap)):
            last = r
    return last


def compare(g, name, group):
    cap = budget(name, group)
    reached = {k: affordable(path, c, cap) for k,(c,path) in group.items()}
    for k in METHODS:
        c, path = group[k]
        r = reached[k]
        tbr, profile, grammar = quote(r, c)
        out = dict(group=g, cap=name, method=k, chosen=c['chosen'], stage=r['stage'],
                   price=r['price'], count=r['count'], tbr=tbr, profile=profile, grammar=grammar,
                   complete=int(r['stage'] == 'grant2'), key=r['key'])
        for baseline in ('first', 'wait5', 'direct'):
            x, y = value(r), value(reached[baseline])
            out[baseline+'_price'] = x[0]-y[0]
            out[baseline+'_result'] = (x > y)-(x < y)
            out[baseline+'_volume'] = x[1]-y[1] if x[0] == y[0] else '-'
        yield out


def brief(rows):
    def total(k):
        return sum(int(r[k]) for r in rows)
    out = dict(cap=rows[0]['cap'], method=rows[0]['method'], complete=total('complete'),
               score=total('price'), at629=sum(int(r['price']) == 629 for r in rows),
               tbr=total('tbr'), profile=total('profile'), grammar=total('grammar'))
    for b in ('first', 'wait5', 'direct'):
        out[b+'_price'] = total(b+'_price')
        outcomes = [r[b+'_result'] for r in rows]
        out[b+'_wtl'] = '/'.join(str(outcomes.count(x)) for x in (1, 0, -1))
        out[b+'_volume'] = sum(r[b+'_volume'] for r in rows if r[b+'_volume'] != '-')
    return out


def forecast(g, offer, selection, paths):
    method = selection['method']
    names = selection['choices'].split(',')
    best = min(metric(method, offer[i]) for i in names)
    top = [i for i in names if metric(method, offer[i]) == best]
    check(top == selection['ties'].split(',') and top[0] == selection['chosen'], 'forecast lock')
    paths = {i: paths[g, 'refill', i] for i in names}
    observed = {i: value(path[-1]) for i,path in paths.items()}
    peak = max(observed.values())
    got = observed[top[0]]
    pairs = 0
    agreed = Fraction()
    for i, j in combinations(names, 2):
        if observed[i] != observed[j]:
            a, b = metric(method, offer[i]), metric(method, offer[j])
            agreed += Fraction(1,2) if a == b else int((a < b) == (observed[i] > observed[j]))
            pairs += 1
    return dict(group=g, method=method, offers=len(names), chosen=top[0], ties=len(top),
                final_price=-got[0], final_count=got[1], best_price=-peak[0], best_count=peak[1],
                hit=int(got == peak), tie_expectation=Fraction(sum(observed[i] == peak for i in top),len(top)),
                uniform=Fraction(sum(v == peak for v in observed.values()),len(names)),
                informative=int(pairs > 0), unequal_pairs=pairs, agreement=agreed/pairs if pairs else '-',
                lost_score=peak[0]-got[0], lost_count=peak[1]-got[1] if got[0] == peak[0] else 0,
                forecast_work=int(selection['prediction'])+int(selection['samples'])-int(selection['reused']))


def accuracy(g, rows):
    def pair(r, key):
        return -int(r[key+'_price']), int(r[key+'_count'])
    def improved(a, b):
        return sum(pair(r, a) > pair(r, b) for r in rows)
    def exact(k):
        return sum(pair(r, 'predicted') == pair(r, k) for r in rows)
    for r in rows:
        check(pair(r, 'both') >= max(pair(r, 'release'), pair(r, 'addition')) and
              min(pair(r, 'release'), pair(r, 'addition')) >= pair(r, 'neither'),
              'inconsistent component values')
    return dict(group=g, offers=len(rows), unchanged=sum(int(r['unchanged']) for r in rows),
                new_rules=sum(int(r['fresh']) for r in rows), released=sum(int(r['freed']) for r in rows),
                changed_grammar=sum(int(r['fresh']) > 0 for r in rows),
                paid_only=sum(not int(r['fresh']) and int(r['freed']) > 0 for r in rows),
                correct_release=sum(r['freed'] == r['predicted_freed'] for r in rows),
                correct_score=sum(r['predicted_price'] == r['both_price'] for r in rows),
                correct_repair=exact('both'), correct_final=exact('final'),
                release_help=improved('both', 'addition'), fresh_help=improved('both', 'release'),
                strict_release=sum(int(r['both_price']) < int(r['addition_price']) for r in rows),
                strict_fresh=sum(int(r['both_price']) < int(r['release_price']) for r in rows))


def chance(method, rows):
    # Descriptive uniform-selection control on the fixed achieved outcomes.
    mass = [Fraction(1)]
    for row in rows:
        prob = row['uniform']
        result = [Fraction()] * (len(mass)+1)
        for i, n in enumerate(mass):
            result[i] += n*(1-prob)
            result[i+1] += n*prob
        mass = result
    check(sum(mass) == 1, 'wrong selection distribution')
    def total(k):
        return sum(row[k] for row in rows)
    hit = total('hit')
    informative = [r for r in rows if r['informative']]
    macro = sum(r['agreement'] for r in informative)/len(informative) if informative else '-'
    return dict(method=method, hits=hit, expected_under_ties=total('tie_expectation'),
                informative=len(informative), informative_hits=sum(r['hit'] for r in informative),
                macro=macro, uniform=total('uniform'), uniform_tail=sum(mass[hit:]),
                lost_score=total('lost_score'), lost_count=total('lost_count'),
                forecast_work=total('forecast_work'))


def frontier(groups):
    # The same proportion of all three full caps becomes available. All
    # comparisons can change only when one more checkpoint is affordable.
    cap = 192000000
    def ticks(c, path):
        out = {}
        for r in path:
            t, p, g = quote(r, c)
            out[max(48*t, 64*p, 3*g)] = value(r)
        return out
    def endpoint_at(events, t):
        return events[max(k for k in events if k <= t)]
    for m, ref in [('draw','first'), ('draw','direct'), ('draw','wait5'),
                   ('pair','direct'), ('pair','wait5'), ('direct','wait5'), ('buy5','wait5')]:
        both = [(ticks(*g[m]), ticks(*g[ref])) for g in groups]
        bounds = sorted({t for pair in both for path in pair for t in path if t <= cap} | {cap+1})
        for lo, hi in zip(bounds, bounds[1:]):
            endpoints = [(endpoint_at(a, lo), endpoint_at(b, lo)) for a,b in both]
            yield dict(method=m, reference=ref, first_tick=lo, last_tick=hi-1,
                       score_gain=sum(a[0]-b[0] for a,b in endpoints),
                       wins=sum(a>b for a,b in endpoints), losses=sum(a<b for a,b in endpoints),
                       score_wins=sum(a[0]>b[0] for a,b in endpoints),
                       score_losses=sum(a[0]<b[0] for a,b in endpoints),
                       volume_gain=sum(a[1]-b[1] for a,b in endpoints if a[0]==b[0]))


def summarize(live, dest):
    def data(stem):
        return read(live / ('t29-'+stem+'.tsv'))
    offers = defaultdict(dict)
    for r in data('forecast-offers'):
        offers[int(r['group'])][r['name']] = r
    choices = {(int(r['group']),r['method']): r for r in data('forecast-choices')}
    effects = defaultdict(list)
    for r in data('live-effects'):
        if r['matched'] == '1':
            effects[int(r['group'])].append(r)
    paths = defaultdict(list)
    for r, tag in zip(data('live-actions'), data('live-labels'), strict=True):
        check(all(r[k] == tag[k] for k in ('group','arm','offer','stage','price','count')),
              'inconsistent label')
        check(int(r['grammar']) == sum(int(r[k]) for k in COST[2:]), 'chart or sampling bill')
        path = paths[int(r['group']), r['arm'], r['offer']]
        check(not path or value(r) >= value(path[-1]), 'uphill path')
        path.append(r | tag)
    check(len(paths) == 4*GROUPS+sum(len(v) for v in offers.values()), 'incomplete controls')
    endpoints = [endpoint(g, arm, name, path) for (g, arm, name), path in paths.items()]
    table(dest / 't29-live-endpoints.tsv', ENDPOINT, endpoints)
    groups, results, measures, budgets, totals = [], [], [], [], []
    for g in range(GROUPS):
        group = {}
        for k in METHODS:
            c = choices[g, k]
            group[k] = c, paths[g, c['arm'], c['chosen']]
            check(group[k][1][-1]['stage'] == 'grant2', 'incomplete horizon')
            if k in MATCHED or k == 'pair':
                results.append(forecast(g, offers[g], c, paths))
        groups.append(group)
        measures.append(accuracy(g, effects[g]))
        for cap in CAPS:
            budgets.extend(compare(g, cap, group))
    for cap in CAPS:
        for method in METHODS:
            part = [r for r in budgets if r['cap'] == cap and r['method'] == method]
            check(len(part) == GROUPS, 'missing trajectory')
            totals.append(brief(part))
    analyses = [chance(k, [r for r in results if r['method'] == k]) for k in (*MATCHED, 'pair')]
    for name, body in [('live-frontier', list(frontier(groups))), ('forecast-comparison', analyses),
                       ('forecast-results', results), ('forecast-accuracy', measures),
                       ('live-budgets', budgets), ('live-summary', totals)]:
        save(dest / f't29-{name}.tsv', body)
