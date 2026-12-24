"""Audit the exact open boxes and work separately from numerical price replay."""
from collections import Counter, defaultdict
from dataclasses import dataclass

from a19_repack import check, records
from a19_repack_rows import CAP, DEN, parse_terms
from a28_reprice import key
from a31_frontier import BASE, MAIN, NEXT, RESUME, SEED, TIMES, RESULT
from u30_population import partition


@dataclass
class Walk:
    last: dict
    pending: list
    visits: list
    charges: dict
    bank: list


def reconcile(row, trail, todo, prior):
    """Match the actual branch names and count only strict exclusions."""
    partition(row, prior)
    check(int(row['spent']) == len(trail) and trail, 'empty or truncated grant')
    counts = Counter()
    for r in trail:
        check(all(r[k] == row[k] for k in ('wave', 'arm', 'rank', 'box', 'piece', 'path')),
              'misplaced price')
        branch = r['branch']
        check(todo and todo.pop() == branch, 'wrong outstanding branch')
        j, k, pivots, value = (int(r[t]) for t in ('variable', 'cut', 'pivots', 'price'))
        check(pivots >= 0, 'bad pivots')
        counts['pivots'] += pivots
        if j >= 0:
            check(value <= CAP*DEN and k >= 0, 'split after exclusion')
            todo.extend([branch+'R', branch+'L'])
            counts['splits'] += 1
        else:
            check((j, k) == (-1, 0), 'illegal sentinel')
            if value > CAP*DEN:
                counts['closed'] += 1
            else:
                check(r is trail[-1], 'continued past terminal')
                todo.append(branch)
                counts['point'] += 1
    check(all(counts[k] == int(row[k]) for k in ('point', 'splits', 'closed', 'pivots'))
          and len(todo) == int(row['open']) and bool(todo) == (row['complete'] == '0'),
          'wrong box balance')


def audit(root, data, keys, ranks=MAIN, directory='front', resume=None):
    src = root/directory
    visits = defaultdict(list)
    for r in records(src/'visits.tsv', RESULT.split()):
        n = int(r['rank'])
        check(key(r) == keys[n], 'wrong parent')
        visits[n].append(r)
    check(tuple(visits) == ranks, 'changed rank order')
    cut = defaultdict(list)
    for name, body in [('support', 'body'), ('quartets', 'terms')]:
        for r in records(src/(name+'.tsv')):
            v = tuple(parse_terms(r[body]).items()), int(r['rhs'])
            cut[int(r['rank']), int(r['wave'])].append(v)
    bills = {}
    for r in records(src/'times.tsv', TIMES.split()):
        k = int(r['rank']), int(r['wave']), r['phase']
        check(k not in bills and min(int(r[f]) for f in ('cpu_ns', 'wall_ns')) > 0, 'bad time')
        bills[k] = int(r['cpu_ns'])
    points = iter(records(src/'points.tsv'))
    offers = iter(records(src/'offers.tsv'))
    prices = iter(records(src/'prices.tsv', SEED.split()))
    walks = {}
    for n, rows in visits.items():
        stats = Counter()
        todo = ['0']
        prev = None
        restore = n in RESUME or resume is not None
        stats['setup'] += bills.pop((n, 0, 'restore' if restore else 'setup'))
        if resume is not None:
            v = resume[n]
            check(v.pending and len(v.visits) == 1 and v.last['point'] == '0', 'foreign follow-up')
            todo, prev = v.pending.copy(), v.last
        if n in RESUME:
            old = data/BASE/'leaders'
            prev, = (r for r in records(old/'u30-leaders.tsv') if int(r['rank']) == n)
            seed = [r for r in records(old/'prices.tsv') if int(r['rank']) == n]
            reconcile(prev, seed, todo, None)
            check(len(todo) == RESUME[n], 'missing restoration')
        bank = []
        last = 13 if ranks == MAIN else 4
        check(len(rows) <= last, 'too many visits')
        for wave, r in enumerate(rows, 1):
            grant = 255 if wave == 1 or ranks != MAIN else 1023
            if resume is not None:
                grant = 511
            arm = 'seed' if prev is None else 'carry'
            check(int(r['wave']) == wave and r['arm'] == arm and int(r['rows']) == len(bank)
                  and int(r['invalid']) == int(r['recheck']), 'wrong wave or bank')
            cost = int(r['spent'])
            trail = [next(prices) for _ in range(cost)]
            reconcile(r, trail, todo, prev)
            stats['search'] += bills.pop((n, wave, 'search'))
            check(cost <= grant and (r['point'] == '1' or not todo or cost == grant),
                  'partial unexplained grant')
            more = False
            if r['point'] == '1':
                p = next(points)
                check(all(trail[-1][k] == p[k] for k in ('rank', 'wave', 'branch', 'arm', 'box', 'piece', 'path')),
                      'missing integer allocation')
                if wave < last:
                    a = next(offers)
                    check((int(a['rank']), int(a['wave'])) == (n, wave), 'missing separation')
                    x = parse_terms(a['physical'])
                    new = cut.pop((n, wave+1), [])
                    start = len(bank)
                    for body, rhs in new:
                        check(sum(x.get(i, 0)*c for i, c in body) < rhs, 'unproductive return')
                        if (body, rhs) not in bank:
                            bank.append((body, rhs))
                    check(int(a['rows']) == len(new) and int(a['added']) == len(bank)-start,
                          'bad row union')
                    stats['separate'] += bills.pop((n, wave, 'separate'))
                    more = len(bank) > start
            elif todo:
                more = ranks == MAIN and wave < 4
            check(more == (wave < len(rows)), 'lost pending grant')
            prev = r
        walks[n] = Walk(prev, todo, rows, stats, bank)
    check(not cut and not bills and all(next(seq, None) is None for seq in (points, offers, prices)),
          'unmatched ledger entries')
    return walks


def panel_walks(root, data, panel):
    return {**audit(root, data, panel.keys), **audit(root, data, panel.keys, NEXT, 'extension')}
