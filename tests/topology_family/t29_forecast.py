"""Price a frozen sampled winner as if it were the entire first grant."""
from collections import Counter, defaultdict
from fractions import Fraction

from a15_founder import check
from t18_policy import price
from t19_replan import literal_tree
from t20_live import argmax
from t20_menu import encode
from t22_audit import native
from t28_live_open import BINARY, EMPTY, SCREEN, TAKE, Surface, flags_for, rank, submasks
from t29_live_open import before, founders, GROUPS, sample, save

FILES = ['t29-live-groups.tsv', 't29-live-screen.tsv', 't29-forecast-offers.tsv',
         't29-forecast-choices.tsv']
MATCHED = ('first', 'draw', 'average', 'released')
CONTROLS = ('skip', 'hold', 'buy5', 'wait5', 'direct', 'pair')


def predict(e, g, start, bank, flags, surface, mask):
    """Use only the draw, the pre-acquired bank and the installed grammar."""
    rights = surface.decode(mask)
    menu = start | rights
    p, n = surface.value(mask)
    t, j, fee = sample(e, g, 1, menu, (p, n))
    used = surface.mask(literal_tree(t) & rights)
    k = used.bit_count()
    size = len(rights)
    mass = Counter()
    for x in submasks(mask):
        q, v = surface.hist.get(x, (None, 0))
        if p == q:
            mass[x.bit_count()] += v
    check(mass.total() == n and mass[k] > 0, 'purchase usage histogram')
    # A returned winner adds no productions. Only paid occupancy changes.
    # Price all possible releases without observing the actual donation.
    extra = Surface(e, menu, bank, flags)
    curve = []
    for m in range(size+1):
        more = extra.fix(cap=5-size+m)
        outcome = extra.value(more)
        check(price(e, menu | extra.decode(more))[:2] == outcome, 'refill witness')
        curve.append(outcome)
    def mean(i):
        return Fraction(sum(mass[k]*v[i] for k, v in enumerate(curve)), n)
    return dict(rank=j, source=t.key.hex(), used=format(used, 'x'), released=k,
                price=curve[k][0], count=curve[k][1],
                average_price=mean(0), average_count=mean(1),
                masses=','.join(str(mass[k]) for k in range(size+1)),
                prices=','.join(str(p) for p, n in curve),
                counts=','.join(str(n) for p, n in curve),
                sample=fee, forecast=extra.tariff(), histogram=1 << size)


def metric(method, row):
    if method in ('pair', 'draw'):
        return int(row['price']), -int(row['count'])
    if method == 'average':
        return Fraction(row['average_price']), -Fraction(row['average_count'])
    if method == 'released':
        return -int(row['released'])
    return row['name']


def decisions(g, offers, chart_work):
    direct, = [r for r in offers if r['direct']]
    for arm in ('skip', 'hold', 'buy5', 'wait5'):
        yield dict(group=g, method=arm, arm=arm, chosen='-', choices='-', ties='-',
                   screen=0, prediction=0, samples=0, reused=0)
    for method in ('direct', 'pair', *MATCHED):
        if method == 'direct':
            options = [direct]
        else:
            field = 'pair' if method == 'pair' else 'matched'
            options = [r for r in offers if r[field]]
        best = min(metric(method, r) for r in options)
        ties = [r for r in options if metric(method, r) == best]
        chosen = ties[0]
        screen = chart_work - chosen['chart'] if method in MATCHED else 0
        prediction = samples = reused = 0
        if method in ('draw', 'average') or (method == 'pair' and len(options) > 1):
            prediction = sum(r['forecast'] for r in options)
            if method == 'average':
                prediction += sum(r['histogram'] for r in options)
        if method in ('draw', 'released') or (method == 'pair' and len(options) > 1):
            samples = sum(r['sample'] for r in options)
            reused = chosen['sample']
        yield dict(group=g, method=method, arm='refill', chosen=chosen['name'],
                   choices=','.join(r['name'] for r in options),
                   ties=','.join(r['name'] for r in ties), screen=screen, prediction=prediction,
                   samples=samples, reused=reused)


def panels(root, live, g, audit):
    e, start, bank, held, job, ancestry = before(root, live, g)
    flags = flags_for(start, bank)
    s = Surface(e, start, bank, flags, 4)
    direct = s.fix()
    best = s.value(direct)
    pair = sorted(x for x in s.useful if x.bit_count() == direct.bit_count()
                  and s.value(x) == best)[:2]
    check(pair[0] == direct, 'direct order')
    four = [x for x in s.useful if x.bit_count() == 4] or [direct]
    test = sorted(four, key=lambda x: (rank(s.value(x)), x))[:SCREEN]
    folder = live / f'screen-{g}'
    jobs = {x: start | s.decode(x) for x in test}
    if audit:
        charts = {}
        raw = native(e, folder, 'screen', 0, {x: (m, EMPTY, 0) for x, m in jobs.items()})
        for x, (rules, used, p, work) in raw.items():
            t = e.read(frozenset(a for a, _ in rules if a != e.full))
            q, n, _ = price(e, jobs[x])
            check(not used and p == q == e.score(t), 'screen receipt')
            charts[x] = t, q, n, 0, work, 0
    else:
        folder.mkdir()
        charts = argmax(root / BINARY, folder, 'screen-0', e, jobs)
    cells = defaultdict(list)
    for x, (_, p, n, _, work, _) in charts.items():
        check(s.value(x) == (p, n), 'screen price/count mismatch')
        cells[p, n, work].append(x)
    key = min(cells, key=lambda r: (len(cells[r]) < 2, rank(r[:2]), -len(cells[r]), r[2]))
    matched = cells[key][:TAKE]
    names = {x: f'p{i:02}' for i, x in enumerate(test)}
    for i, x in enumerate(pair):
        names.setdefault(x, f'u{i}')
    screen = [dict(group=g, name=names[x], mask=format(x, 'x'), size=x.bit_count(),
                   price=p, count=n, chart=work, key=t.key.hex(), matched=int(x in matched))
              for x, (t, p, n, _, work, _) in charts.items()]
    offers = []
    for x, name in names.items():
        if x not in pair and x not in matched:
            continue
        p, n = s.value(x)
        row = dict(group=g, name=name, mask=format(x, 'x'), size=x.bit_count(),
                   direct=int(x == direct), pair=int(x in pair), matched=int(x in matched),
                   initial_price=p, initial_count=n, chart=charts[x][4] if x in test else 0,
                   key=charts[x][0].key.hex() if x in test else '-',
                   rights=encode(s.decode(x)) or '-')
        offers.append(row | predict(e, g, start, bank, flags, s, x))
    charts_work = sum(r['chart'] for r in screen)
    grammar = sum(int(job[k]) for k in ('chart', 'quotes', 'screen', 'probe'))
    frame = dict(group=g, start=founders.START+4*g, score=job['price'], count=job['count'],
                 pending=len(held), extras=len(flags), supported=len(s.useful), screened=len(screen),
                 matches=len(matched), offers=len(offers), quote=s.tariff(), charts=charts_work,
                 base_tbr=job['tbr'], base_profile=job['profile'], base_grammar=grammar,
                 ancestry=ancestry)
    print('T29 frozen panel', g, len(screen), len(matched), len(offers), flush=True)
    return [frame], screen, offers, list(decisions(g, offers, charts_work))


def freeze(root, live, dest, audit=False):
    results = [panels(root, live, g, audit) for g in range(GROUPS)]
    for name, items in zip(FILES, zip(*results, strict=True), strict=True):
        save(dest / name, [r for group in items for r in group])
