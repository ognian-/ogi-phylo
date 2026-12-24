"""Held-group evaluation. Give each arm its own complete post-trigger bill."""
from collections import defaultdict
from fractions import Fraction
from itertools import combinations

from a15_founder import check, table
from a15_founder_native import read
from t28_live_freeze import METHODS, scores, ties
from t28_live_run import COST

CONTROLS = ('skip', 'direct4', 'wait4', 'wait5')
ARMS = ('live', 'fixed', 'append', 'swap')
BUDGETS = [('quarter', 1), ('half', 2), ('full', 4), ('all', None)]
PUBLISH = ['t28-live-' + stem + '.tsv' for stem in
           'groups offers forecasts selected audit repairs replies endpoints panel budgets summary'.split()]
BUDGET = ('cap arm method group chosen stage price count best_price best_count hit '
          'lost_score lost_count ties expected informative ranking_pairs agreement '
          'forecast tbr profile grammar')
SUMMARY = ('cap arm method complete price at629 hits expected informative hits_informative '
           'lost_score lost_count ranking_pairs agreement forecast tbr profile grammar')
ENDPOINT = ('group arm offer base_price base_count first_price first_count final_price final_count '
            'earliest_gain gain_stage fresh released bought dropped pending '
            'new_installed kept_installed new_endpoint blockers added lost '
            'tbr profile sample quote screen rollback charts grammar')
REPLY = ('group offers price count slots chart next_price next_count reachable '
         'unreachable conditional_shared target_hits shared_bits')
PANEL = ('group matches arm sources1 sources2 donors1 donors2 price_count_pairs '
         'score_min score_max count_min_at_best count_max_at_best distinct_blocker_sets '
         'kept_all_initial_extras positive_grants released withdrawals')


def data(live, stem):
    return read(live / ('t28-live-' + stem + '.tsv'))


def value(row):
    return -int(row['price']), int(row['count'])


def bill(row, charge):
    return (int(row['tbr']), int(row['profile']),
            int(row['grammar']) + (charge if row['stage'] != 'base' else 0))


def pick(path, charge, quarters):
    if quarters is None:
        return path[-1]
    result = path[0]
    for r in path:
        if all(c <= quarters*k for c, k in zip(bill(r, charge), (1000000, 750000, 16000000))):
            result = r
    return result


def compare(paths, g, arm, method, selection, forecast, quarters):
    charge = int(selection['work'])
    name = selection['chosen']
    top = selection['offers'].split(',')
    final = {k: pick(paths[g, arm, k], charge, quarters) for k in forecast}
    values = {k: value(v) for k, v in final.items()}
    row = final[name]
    best = max(values.values())
    chosen = values[name]
    expected = Fraction(sum(values[k] == best for k in top), len(top))
    agreement = Fraction()
    pairs = 0
    if method in METHODS:
        for i, j in combinations(values, 2):
            if values[i] != values[j]:
                a, b = scores(forecast[i])[method], scores(forecast[j])[method]
                agreement += Fraction(1, 2) if a == b else int((a > b) == (values[i] > values[j]))
                pairs += 1
    return [arm, method, g, name, row['stage'], -chosen[0], chosen[1], -best[0], best[1],
            int(chosen == best), best[0]-chosen[0], best[1]-chosen[1] if chosen[0] == best[0] else 0,
            len(top), expected, int(len(set(values.values())) > 1), pairs, agreement,
            charge, *bill(row, charge)]


def brief(rows):
    # Budget table columns, including the leading cap.
    entries = [dict(zip(BUDGET.split(), row, strict=True)) for row in rows]
    def total(k):
        return sum(r[k] for r in entries)
    n = total('ranking_pairs')
    return [*rows[0][:3], sum(r['stage'] == 'grant2' for r in entries),
            total('price'), sum(r['price'] == 629 for r in entries), total('hit'),
            total('expected'), total('informative'),
            sum(r['hit'] for r in entries if r['informative']), total('lost_score'),
            total('lost_count'), n, total('agreement') / n if n else '-',
            *(total(k) for k in ('forecast', 'tbr', 'profile', 'grammar'))]


def reply(g, rows):
    check(len({(r['score'], r['count'], r['size'], r['native']) for r in rows}) == 1, 'unmatched offers')
    first = rows[0]
    target = int(first['target_price']), int(first['target'])
    possible = []
    actions = []
    for r in rows:
        check((int(r['target_price']), int(r['target'])) == target, 'changed target')
        possible.append((int(r['reach_price']), int(r['reach'])) == target)
        actions.append(set(map(int, r['best_bits'].split(','))))
    hits = max(sum(ok and b in choices for ok, choices in zip(possible, actions))
               for b in set.union(*actions))
    shared = set.intersection(*actions)
    return [g, len(rows), first['score'], first['count'], first['size'], first['native'], *target,
            sum(possible), len(rows)-sum(possible), len(shared), hits,
            ','.join(map(str, sorted(shared))) or '-']


def endpoint(g, arm, name, path):
    start, end = path[0], path[-1]
    first = next(r for r in path if r['stage'] == 'grant1')
    strict = next((r['stage'] for r in path if int(r['price']) < int(start['price'])), '-')
    wave = {'-': '-', 'install': 0, 'grant1': 1, 'repair': 1, 'grant2': 2}[strict]
    install = next((r for r in path if r['stage'] in ('install', 'repair')), None)
    return [g, arm, name, start['price'], start['count'], first['price'], first['count'],
            end['price'], end['count'], wave, strict,
            *(sum(int(r[k]) for r in path) for k in ('fresh', 'released')),
            *(sum(int(r[k], 16).bit_count() for r in path) for k in ('buy', 'drop')),
            end['pending'], int(install['entered']) if install else 0,
            int(install['persist']) if install else 0, end['current_new'], end['blockers'],
            end['new_since_base'], end['lost_since_base'], *(end[k] for k in COST), end['grammar']]


def panel(paths, g, arm, names):
    seq = [{r['stage']: r for r in paths[g, arm, k]} for k in names]
    signatures = {value(d['grant2']) for d in seq}
    best = max(signatures)[0]
    volume = [n for p, n in signatures if p == best]
    return [g, len(seq), arm,
            *(len({r[s][k] for r in seq}) for k in ('source', 'donor') for s in ('grant1', 'grant2')),
            len(signatures), -best, -min(signatures)[0], min(volume), max(volume),
            len({r['grant2']['label'] for r in seq}),
            sum(r['install']['persist'] == r['install']['entered'] for r in seq),
            sum(int(r['fresh']) > 0 for path in seq for r in path.values()),
            sum(int(r['released']) for path in seq for r in path.values()),
            sum(int(r['drop'], 16).bit_count() for path in seq for r in path.values())]


def summarize(live, dest):
    actions, labels = data(live, 'actions'), data(live, 'labels')
    choices = {(int(r['group']), r['method']): r for r in data(live, 'selected')}
    paths, forecasts, offers = defaultdict(list), defaultdict(dict), defaultdict(list)
    for r in data(live, 'forecasts'):
        forecasts[int(r['group'])][r['name']] = r
    for r in data(live, 'offers'):
        if r['matched'] == '1':
            offers[int(r['group'])].append(r)
    for r, label in zip(actions, labels, strict=True):
        check(all(r[k] == label[k] for k in ('group', 'arm', 'offer', 'stage', 'price', 'count')),
              'label keys')
        check(int(r['grammar']) == sum(int(r[k]) for k in COST[2:]), 'bill')
        key = int(r['group']), r['arm'], r['offer']
        path = paths[key]
        if path:
            check(value(r) >= value(path[-1]) and all(int(r[k]) >= int(path[-1][k]) for k in COST),
                  'nonmonotone response or counters')
        path.append(r | label)
    endpoints, replies, panels, budgets, summary = [], [], [], [], []
    for (g, arm, name), path in paths.items():
        check(path[0]['stage'] == 'base' and path[-1]['stage'] == 'grant2', 'incomplete history')
        endpoints.append(endpoint(g, arm, name, path))
    for g in range(10):
        check(list(forecasts[g]) == [r['name'] for r in offers[g]], 'forecast support')
        for method in METHODS:
            top = ties(list(forecasts[g].values()), method)
            r = choices[g, method]
            check(top[0] == r['chosen'] and top == r['offers'].split(','), 'choice replay')
        replies.append(reply(g, offers[g]))
        for arm in ARMS:
            panels.append(panel(paths, g, arm, forecasts[g]))
        fixed = {r['stage']: r['donor'] for r in paths[g, 'skip', '-']}
        for name in forecasts[g]:
            for r in paths[g, 'fixed', name]:
                if r['stage'].startswith('grant'):
                    check(r['donor'] == fixed[r['stage']], 'common physical control')
    check(len(paths) == 40 + 4*sum(len(v) for v in offers.values()), 'missing branches')
    for cap, quarters in BUDGETS:
        for arm in (*CONTROLS, *ARMS):
            for method in (METHODS if arm in ARMS else ('direct',)):
                rows = []
                for g in range(10):
                    selected = choices.get((g, method), dict(chosen='-', work=0, offers='-'))
                    forecast = forecasts[g] if arm in ARMS else {'-': {}}
                    rows.append([cap, *compare(paths, g, arm, method, selected, forecast, quarters)])
                budgets.extend(rows)
                summary.append(brief(rows))
    for name, head, values in [('endpoints', ENDPOINT, endpoints), ('summary', SUMMARY, summary),
                               ('budgets', BUDGET, budgets), ('replies', REPLY, replies),
                               ('panel', PANEL, panels)]:
        check(all(len(x) == len(head.split()) for x in values), f'width {name}')
        table(dest / f't28-live-{name}.tsv', head, values)
