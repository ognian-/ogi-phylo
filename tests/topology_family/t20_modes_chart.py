"""Price and count the four purchase-use events before outcome acquisition.

The exact event tags are part of the DP key. In particular a more expensive
route at the same response can be the best witness for a currently dormant
pair. Unaffected spans reuse the current chart.
"""
from collections import Counter, defaultdict
from functools import lru_cache
from itertools import product
from math import inf

from optimal import check


def rules(text):
    """Named split pair keys with numerically ordered children."""
    out = set()
    for part in text.split(','):
        l, r = (int(m, 16) for m in part.split('/'))
        check(l and r and not l & r, 'malformed named split')
        out.add((l | r, (min(l, r), max(l, r))))
    return frozenset(out)


def form(menu):
    parents, choices = defaultdict(set), defaultdict(dict)
    for m, (l, r) in sorted(menu):
        check(l < r and not l & r and m == l | r, 'invalid clade')
        parents[l].add(m)
        parents[r].add(m)
        choices[m][l, r] = 0
    return parents, choices


class Tagged:
    def __init__(self, e, active):
        self.e = e
        self.parents, self.choices = form(active)
        self.meter = Counter()
        self.combine = lru_cache(12000)(e.fitch.join)
        self.base = {m: {(leaf.profile, 0): (0, 1)} for m, leaf in e.tips.items()}
        for m in sorted(self.choices):
            self.base[m] = self.price(self.choices[m], {})
        self.price0, self.count0, _ = self.finish(self.base[e.full])[0]
        self.meter['build'] = self.meter['products']

    def price(self, choices, changed):
        table = {}
        products = 0
        for (l, r), use in choices.items():
            left = changed.get(l, self.base.get(l))
            right = changed.get(r, self.base.get(r))
            if not left or not right:
                continue
            products += len(left) * len(right)
            for ((x, a), (u, n)), ((y, b), (v, k)) in product(left.items(), right.items()):
                z, delta = self.combine(x, y)
                score = u + v + delta
                key = z, a | b | use
                old = table.get(key)
                if old is None or old[0] > score:
                    table[key] = score, n * k
                elif old[0] == score:
                    table[key] = score, old[1] + n * k
        self.meter['products'] += products
        self.meter['tags'] += len(table)
        return table

    def finish(self, table):
        result = [(inf, 0, 0)] * 4
        self.meter['roots'] += len(table)
        for (x, use), (u, n) in table.items():
            value = u + self.combine(x, self.e.fitch.leaves[0])[1]
            best, count, width = result[use]
            if value < best:
                result[use] = value, n, 1
            elif value == best:
                result[use] = best, count + n, width + 1
        return tuple(result)

    def evaluate(self, a, b):
        # Even an existing split must be tagged if it belongs to a bundle.
        # Overlap can occur in an earlier snapshot of the same acquisition.
        overrides = {}
        for use, bundle in ((1, a), (2, b)):
            for m, pair in bundle:
                if m not in overrides:
                    overrides[m] = self.choices.get(m, {}).copy()
                overrides[m][pair] = use
        seen = set(overrides)
        queue = list(overrides)
        for m in queue:
            for parent in self.parents.get(m, ()):
                if parent not in seen:
                    queue.append(parent)
                    seen.add(parent)
        changed = {}
        for m in sorted(queue):
            opts = overrides[m] if m in overrides else self.choices[m]
            changed[m] = self.price(opts, changed)
        return self.finish(changed.get(self.e.full, self.base[self.e.full]))

    def bill(self):
        cache = self.combine.cache_info()
        return dict(self.meter, joins=cache.misses, cached=cache.hits)


def best(values):
    score = min(x for x, _, _ in values)
    return score, sum(n for x, n, _ in values if x == score)


def check_tagged(e, active, a, b, values):
    """Control by literal named overlays on a few small menus."""
    from t18_policy import price
    for permitted, bank in ((0, active), (1, active | a), (2, active | b), (3, active | a | b)):
        score, count, _ = price(e, bank)
        # This control is valid only when both purchases are absent in active.
        selected = [v for i, v in enumerate(values) if not i & ~permitted]
        check(best(selected) == (score, count), 'independent omission price or count differs')


def projection(e, packets):
    """Three-way conditional site excess and supported central bases.

    A row extracts the central mask at the strongest split of one packet.
    The sitewise excess channel takes the envelope over all its splits.
    Normalize each kernel after subtracting the menu mean site vector.
    """
    import numpy as np
    from t19_replan import Projection
    project = Projection(e)
    size = project.sites
    pop = np.array([i.bit_count() for i in range(16)], dtype=np.int16)
    shifts = np.array([1, 2, 4, 8])
    terminal = e.full | (1 << e.n)
    records, responses, floors = [], [], []

    @lru_cache(None)
    def vector(m):
        raw = np.frombuffer(project.subtree(m).to_bytes((size+1)//2, 'little'), dtype=np.uint8)
        return np.column_stack((raw & 15, raw >> 4)).ravel()[:size]

    @lru_cache(None)
    def split(rule):
        parent, (x, y) = rule
        a, b, c = vector(x), vector(y), vector(terminal ^ parent)
        triple = a & b & c
        pair = (a & b) | (b & c) | (a & c)
        central = np.where(triple, triple, np.where(pair, pair, a | b | c))
        excess = pop[a] + pop[b] + pop[c] - 2 + (triple == 0) + (pair == 0) - pop[vector(terminal)]
        floor, fixed, signature = project.split(rule)
        check(excess.min() >= 0 and int(excess.sum()) + project.base == floor and
              fixed == (pop[central] == 1).sum(), 'invalid projected sites')
        packed = np.pad(central, (0, len(central) % 2))
        check(int.from_bytes((packed[::2] | (packed[1::2] << 4)).tobytes(), 'little') == int(signature, 16),
              'projected center drift')
        return floor, excess, (shifts & central[:, None]) > 0

    for packet in packets:
        info = [split(r) for r in sorted(packet)]
        selected = max(info, key=lambda x: x[0])
        records.append(np.maximum.reduce([r[1] for r in info]))
        responses.append(selected[2].ravel())
        floors.append(selected[0])

    def gram(rows):
        x = np.asarray(rows, dtype=float)
        x -= x.mean(0)
        x /= np.maximum(1e-10, np.linalg.norm(x, axis=1))[:, None]
        return x @ x.T

    project.split.cache_clear()
    return dict(sites=size, projections=project.work, burden=gram(records).tolist(),
                palette=gram(responses).tolist(), floor=floors,
                excess=[int(row.sum()) for row in records], distinct=project.base)


def assemble(root, archive, held, output):
    import json
    from t20_menu import PREVIOUS, SETS, Alignment, read, records, merged, digest
    folder = archive / ('held' if held else 'train')
    packets, pairs = defaultdict(list), defaultdict(list)
    for name, book in (('nodes', packets), ('pairs', pairs)):
        for r in read(folder/f'{name}.tsv'):
            book[r['case']].append(r)
    bills = Counter()
    with output.open('x') as out:
        for panel in SETS:
            e = Alignment(root, panel)
            supply = records(e, archive if held else root/PREVIOUS, panel, held)
            for g in range(4 if held else 6):
                case = f'{panel}-{g}'
                nodes, links = packets[case], pairs[case]
                check(list(range(len(nodes))) == [int(n['id']) for n in nodes], 'packet IDs')
                bank = [rules(n['rules']) for n in nodes]
                projected = projection(e, bank)
                quotes, history = [], []
                bill = Counter()
                for j, t in enumerate((-4, -2, 0)):
                    active = merged(supply(g, t)[:3])
                    chart = Tagged(e, active)
                    quotes.append((chart.price0, chart.count0))
                    banks = [a - active for a in bank]
                    trial = []
                    for row, key, bundle, floor in zip(nodes, bank, banks, projected['floor'], strict=True):
                        check(int(row[f'active{j}']) == len(key) - len(bundle), 'wrong active right')
                        if j == 2:
                            check(key == bundle and chart.price0 - floor == int(row['slack']), 'wrong slack')
                    for k, edge in enumerate(links):
                        i, q = int(edge['a']), int(edge['b'])
                        a, b = banks[i], banks[q]
                        check(not (a & b), 'shared purchase')
                        values = chart.evaluate(a, b)
                        if j == 2:
                            check(best(values) == (int(edge['price']), int(edge['count'])), 'quote drift')
                            check(values[3][1] * (values[3][0] == int(edge['price'])) == int(edge['shared']),
                                  'joint mass drift')
                            for z, h in ((1, i), (2, q)):
                                check(best([values[0], values[z]]) ==
                                      (int(nodes[h]['price']), int(nodes[h]['count'])), 'omission mismatch')
                        if k == 0:
                            check_tagged(e, active, a, b, values)
                        trial.append([(-1 if p == inf else p, count, width) for p, count, width in values])
                    bill.update(chart.bill())
                    history.append(trial)
                bills.update(bill)
                record = dict(case=case, witness=digest(e.path), nodes=nodes, pairs=links, bill=bill,
                              history=history, quotes=quotes, **projected)
                out.write(json.dumps(record, separators=(',', ':')) + '\n')
            print(panel, 'cumulative products', bills['products'], flush=True)
    check(sum(map(len, pairs.values())) == sum(len(json.loads(r)['pairs']) for r in output.read_text().splitlines()),
          'missing case')


if __name__ == '__main__':
    from pathlib import Path
    import sys
    root, archive, output = map(Path, sys.argv[1:4])
    assemble(root, archive, sys.argv[4] == 'held', output)
