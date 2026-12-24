"""Reconcile all A31 signed parents, dual visits and separate fitting charges."""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from pathlib import Path

from a19_repack import check, records
from a28_reprice import Results
from a29_report import LIMITS, STAGE, PRIORITY, DOMAINS, fmt, percent
from a30_data import ADDR
from a31_audit import reconcile, panel_walks, audit
from a31_follow import selection
from a31_data import Panel
from a31_frontier import MAIN, RESUME
from a31_groups import RANKS, common, ledger
from a31_mass import VOLUME
from a31_moment import alternatives, SCALES
from a31_refine import ACTION, refine
from a31_screen import screen

INTEGER = ('cohort rank box piece path restored visits cuts nodes pivots splits closed '
           'unresolved terminal setup_ns search_ns separation_ns complete')
TARGETS = ('rank box piece path groups pieces incoming integer single common screened repriced moment final')
GROUPS = ADDR+' terms pieces live mass initial integer single common screened repriced moment final'
CHARGES = 'phase action calls refusals products scans slots cpu_ns rows pivots paid_returns'
PRESSURE = 'site ranks rows coefficient addresses'


def owner(row):
    return int(row['rank']), int(row['box']), int(row['piece']), row['parent'], row['path'], int(row['group'])


def integer(panel, walks, resume=None):
    for n, walk in walks.items():
        total = [sum(int(v[k]) for v in walk.visits) for k in ('spent', 'pivots', 'splits', 'closed')]
        cohort = 'main' if n in MAIN else 'extension'
        restored = RESUME.get(n, 0) if resume is None else len(resume[n].pending)
        yield (cohort if resume is None else 'follow', n, *panel.keys[n], restored,
               len(walk.visits), len(walk.bank), *total, len(walk.pending), walk.last['point'],
               *(walk.charges[k] for k in ('setup', 'search', 'separate')), int(not walk.pending))


def pressure(walks):
    site = defaultdict(Counter)
    count = Counter()
    for n, walk in walks.items():
        for body, _ in walk.bank:
            for i, c in body:
                site[i][n] += c
                count[i] += 1
    for i, z in sorted(site.items(), key=lambda p:(-len(p[1]), -count[p[0]], p[0])):
        yield i, len(z), count[i], sum(z.values()), ','.join(map(str, sorted(z)))


def work(root, panel, common, further, screen, fallbacks, elapsed):
    rows = defaultdict(Counter)
    old = records(root/'d10-volume.tsv', VOLUME.split())
    times = records(root/'mass-times.tsv', (ADDR+' cpu_ns').split())
    for g, r, t in zip(panel.groups, old, times, strict=True):
        check(owner(r) == g.address == owner(t) and int(r['mass']) == g.mass and
              len(g.poly) == int(r['terms']) and g.pieces == int(r['regions']) and
              min(int(r['products']), int(r['slots'])) >= 0 and int(t['cpu_ns']) > 0,
              'wrong signed audit ticket')
        rows['mass', 'audit'].update(calls=1, products=int(r['products']),
                                     slots=int(r['slots']), cpu_ns=int(t['cpu_ns']))
    for book in (common, further):
        for *key, phase, label, status, products, scans, slots, ns in book.work:
            q = rows[phase, label]
            q.update(calls=1, refusals=int(status not in ('fit', 'ok')), products=products,
                     scans=scans, slots=slots, cpu_ns=ns)
        for key, phase, (n, pivots, _, _, paid) in book.licences:
            rows[phase, 'fit'].update(rows=n, pivots=pivots, paid_returns=paid)
    for a, all_cells, live, refused, slots, cpu in screen:
        rows['regions', 'condition'].update(calls=all_cells, refusals=refused, slots=slots, cpu_ns=cpu)
    rows['moment', 'bound'].update(calls=fallbacks*len(SCALES), cpu_ns=elapsed)
    for h, row in rows.items():
        yield *h, *(row[k] for k in CHARGES.split()[2:])


def fold(actions, base, extra=None):
    """Independent bottom-up recovery, ignoring all claimed intermediate gains."""
    leaves = {(a, 'r'): v for a, v in base.items()}
    roots = {}
    for r in actions:
        a, t = owner(r), r['route']
        parent = a, t
        check(parent in leaves and parent not in roots and int(r['prior']) == leaves[parent]
              and int(r['members']) > 0, 'foreign action')
        only = r['kind'] == 'restrict'
        check((r['second'] == '-') == only and
              (r['kind'] == 'display') == (int(r['mark']) > 0), 'wrong split')
        kids = [(a, t+'0')] if only else [(a, t+'0'), (a, t+'1')]
        for v, k in zip(('first', 'second'), kids):
            check(k not in leaves and 0 <= int(r[v]) <= leaves[parent], 'bad child cap')
            leaves[k] = int(r[v])
        check(int(r['after']) == min(leaves[parent], sum(leaves[k] for k in kids)), 'wrong split cap')
        roots[parent] = kids
    for k, v in (extra or {}).items():
        check(k in leaves and v >= 0, 'foreign moment')
        leaves[k] = min(leaves[k], v)
    for p in sorted(roots, key=lambda a: -len(a[1])):
        leaves[p] = min(leaves[p], sum(leaves[k] for k in roots[p]))
    return {a: leaves[a, 'r'] for a in base}


def damage(root, walks, actions, screened):
    def reject(f):
        try:
            f()
        except AssertionError:
            return 1
        raise AssertionError('accepted damaged receipt')

    head = walks[1632].visits[0]
    prices = [r for r in records(root/'front/prices.tsv') if r['rank'] == '1632' and r['wave'] == '1']
    tested = 0
    cases = [prices[:-1], [dict(prices[0], branch='0R'), *prices[1:]],
             [dict(prices[0], piece='0'), *prices[1:]], [dict(prices[0], pivots='-1'), *prices[1:]]]
    for trail in cases:
        tested += reject(lambda: reconcile(head, trail, ['0'], None))
    for k in ('spent', 'closed', 'splits', 'complete', 'open'):
        altered = dict(head, **{k:str(int(head[k])+1)})
        tested += reject(lambda: reconcile(altered, prices, ['0'], None))
    if actions:
        for k, v in [('prior', '-1'), ('after', '-1'), ('route', 'r00'), ('first', '-1')]:
            changed = [dict(actions[0], **{k:v})]+actions[1:]
            tested += reject(lambda: fold(changed, screened))
    return tested


def run(root, data, replay):
    p = Panel(data, RANKS)
    walks = panel_walks(root, data, p)
    entries, book = common(root, data, p, walks, 'ledger')
    cells, caps, costs = screen(root, p, entries, 'ledger')
    totals, nodes = refine(root, data, p, walks, entries, cells, caps, 'ledger')
    signed = {a: e.cap for a, e in entries.items()}
    screened = {**signed, **caps}
    actions = list(records(root/'actions.tsv', ACTION.split()))
    check(fold(actions, screened) == totals, 'different recombination')
    rejected = damage(root, walks, actions, screened)
    old = p.limits
    first = ledger(p, {n:walks[n] for n in MAIN}, {})
    full = ledger(p, walks, {})
    single = ledger(p, walks, {a: e.single for a, e in entries.items()})
    combined = ledger(p, walks, signed)
    forbidden = ledger(p, walks, screened)
    repriced = ledger(p, walks, totals)
    updates, ns = alternatives(root, 'ledger')
    best = fold(actions, screened, updates)
    moment = ledger(p, walks, best)
    extra = audit(root, data, p.keys, selection(walks), 'follow', walks)
    final = ledger(p, {**walks, **extra}, best)
    stages = [('U30', old), ('primary', first), ('extension', full), ('single', single),
              ('common', combined), ('screened', forbidden), ('repriced', repriced), ('moment', moment), ('A31', final)]
    rank_rows, group_rows = [], []
    for n in RANKS:
        groups = [g for g in p.groups if g.address[0] == n]
        rank_rows.append((n, *p.keys[n], len(groups), sum(g.pieces for g in groups), old[n], full[n],
                          single[n], combined[n], forbidden[n], repriced[n], moment[n], final[n]))
        for g in groups:
            a = g.address
            m = p.initial[a] if walks[n].pending else 0
            counts = ((entries[a].single, signed[a], screened[a], totals[a], best[a])
                      if a in entries else (0, 0, 0, 0, 0))
            check(0 <= counts[4] <= counts[3] <= counts[2] <= counts[1] <= counts[0] <= m,
                  'lost group incumbent')
            group_rows.append((*a, len(g.poly), g.pieces, len(cells.get(a, ())), g.mass,
                               p.initial[a], m, *counts, 0 if n in extra and not extra[n].pending else counts[-1]))
        check(final[n] == min(old[n], sum(c[-1] for c in group_rows if c[0] == n)), 'bad parent sum')
    stats = []
    last = old
    for label, bank in stages:
        check(old.keys() == bank.keys() and all(0 <= bank[n] <= last[n] <= old[n] and
              (n in RANKS or bank[n] == old[n]) for n in bank), 'unlicensed stage')
        stats.append((label, sum(bank[n] < old[n] for n in RANKS), sum(bank[n] == 0 for n in RANKS),
                      sum(bank[n] for n in RANKS), sum(bank.values())))
        print(label, fmt(stats[-1][-1]), 'closed', stats[-1][2], 'reduction',
              percent(stats[-1][-1], sum(old.values())))
        last = bank

    def write(name, columns, rows):
        out = Results(root/(name+'.tsv'), columns, replay)
        for line in rows:
            out.add(line)
        out.finish()

    write('d10-stages', STAGE, stats)
    write('d10-targets', TARGETS, rank_rows)
    write('d10-groups', GROUPS, group_rows)
    write('d10-integer', INTEGER, [*integer(p, walks), *integer(p, extra, walks)])
    write('d10-pressures', PRESSURE, pressure({**walks, **extra}))
    write('d10-work', CHARGES, work(root, p, book, nodes, costs, len(updates), ns))
    write('limits', LIMITS, ((n, *p.keys[n], old[n], v) for n, v in final.items()))
    live = sorted([n for n, v in final.items() if v], key=lambda n:(-final[n], p.keys[n]))
    position = {n:i for i, n in enumerate(live, 1)}
    domains, counts = [], Counter()
    for r in p.domains:
        n = int(r['rank'])
        if n in position:
            check(p.keys[n] == (int(r['box']), int(r['piece']), r['parent']), 'wrong child parent')
            counts[n] += 1
            domains.append((position[n], n, r['box'], r['piece'], r['parent'], r['path'], r['arithmetic']))
    check(counts.keys() == position.keys(), 'missing domain')
    write('domains', DOMAINS, domains)
    total = sum(final.values())
    write('d10-priorities', PRIORITY,
          ((position[n], n, *p.keys[n], counts[n], percent(total-final[n], total),
            percent(total-sum(final[j] for j in live[:position[n]]), total), final[n]) for n in live[:32]))
    print(len(live), 'positive parents', len(domains), 'signed addresses', rejected, 'corruptions rejected')


if __name__ == '__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('out', type=Path)
    cli.add_argument('data', type=Path)
    cli.add_argument('--check', action='store_true')
    a = cli.parse_args()
    run(a.out, a.data, a.check)
