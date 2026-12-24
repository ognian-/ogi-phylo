"""Price named dormant-right purchases on the locked T28 two-probe prefix."""
from collections import Counter, defaultdict
from pathlib import Path

from a15_founder import Experiment, check, table
from a15_founder_native import read
from t18_policy import price
from t19_replan import merged
from t20_live import argmax
from t20_menu import encode
from t21_menu import uncode
from t22_audit import native, physical
from t26_acquire import BINARY, GROUPS, TOOL
import t26_live

HERE = Path(__file__).resolve().parent
LIMIT = 5
SCREEN = 24
TAKE = 8
OFFERS = ('group name score count size native singles reach target key matched mask rights')
FRAME = ('group start score count pending extras joins products unions subsets normalized '
         'screened match quote charts base_tbr base_profile base_grammar ancestry')
EMPTY = frozenset()


def words(e):
    return (e.n + 63) // 64


def put(row, key, p, n):
    old = row.get(key)
    if old is None or old[0] > p:
        row[key] = p, n
    elif p == old[0]:
        row[key] = p, old[1] + n


def footprints(e, menu, bank, flags, work, cap):
    """Minimum and exact mass for each named permission footprint, even if suboptimal."""
    dp = {m: {x.profile: {0: (0, 1)}} for m, x in e.tips.items()}
    for rule in sorted(menu | bank):
        m, (a, b) = rule
        if a not in dp or b not in dp:
            continue
        dest = dp.setdefault(m, {})
        bit = 0 if rule in menu else flags[rule]
        for x, left in dp[a].items():
            for y, right in dp[b].items():
                z, delta = e.fitch.join(x, y)
                work['joins'] += 1
                row = dest.setdefault(z, {})
                work['products'] += len(left) * len(right)
                for i, (p, n) in left.items():
                    for j, (q, k) in right.items():
                        key = i | j | bit
                        if key.bit_count() <= cap:
                            put(row, key, p + q + delta, n * k)
    result = {}
    for z, row in dp[e.full].items():
        _, delta = e.fitch.join(z, e.fitch.leaves[0])
        work['joins'] += 1
        for key, (p, n) in row.items():
            put(result, key, p + delta, n)
    return result


def submasks(x):
    original = x
    while True:
        yield x
        if not x:
            break
        x = (x - 1) & original


def rank(pair):
    return pair[0], -pair[1]


class Surface:
    """All useful purchases for one fixed physical menu through five slots."""
    def __init__(self, e, menu, bank, flags, cap=LIMIT):
        self.flags = flags
        self.free = self.mask(bank & menu)
        self.work = Counter()
        self.cap = cap
        self.hist = footprints(e, menu, bank, flags, self.work, cap)
        base = self.hist[0][0]
        # At a given winning price, only the union of footprints at that
        # price has to be bought. Cheaper subsets invalidate a proposed price.
        by_price = defaultdict(list)
        for mask, (p, n) in self.hist.items():
            if mask and p <= base:
                by_price[p].append(mask)
        self.values = {}
        self.useful = {0}
        for p, masks in by_price.items():
            closure = {0}
            for y in sorted(masks):
                self.work['unions'] += len(closure)
                closure |= {x | y for x in closure if (x | y).bit_count() <= cap}
            self.useful.update(x for x in closure if self.value(x)[0] == p)
        self.value(0)
        self.scan = len(menu | bank)
        self.e = e

    def mask(self, rules):
        return sum(self.flags.get(r, 0) for r in rules)

    def decode(self, x):
        return frozenset(r for r, b in self.flags.items() if b & x)

    def value(self, x):
        check(x.bit_count() <= self.cap and not x & self.free, 'illegal purchase')
        if x not in self.values:
            best, count = self.hist[0]
            self.work['subsets'] += 1 << x.bit_count()
            for y in submasks(x):
                if y and y in self.hist:
                    p, n = self.hist[y]
                    if p < best:
                        best, count = p, n
                    elif p == best:
                        count += n
            self.values[x] = best, count
        return self.values[x]

    def singles(self, x):
        p, _ = self.value(x)
        n = 0
        while x:
            y = x & -x
            if y in self.hist and self.hist[y][0] == p:
                n += self.hist[y][1]
            x ^= y
        return n

    def fix(self, held=0, drop=0, cap=None):
        """Keep held rights except for at most one withdrawal. Never require a drop."""
        cap = self.cap if cap is None else cap
        check(drop in (0, 1) and not held & self.free and held.bit_count() <= cap <= self.cap,
              'invalid repair budget')
        options = set()
        for x in self.useful:
            y = x | held
            self.work['unions'] += 1
            if y.bit_count() <= cap:
                options.add(y)
            elif drop and y.bit_count() == cap + 1:
                # Any omitted permission must lie outside the winning footprint union.
                removable = held & ~x
                while removable:
                    b = removable & -removable
                    options.add(y ^ b)
                    removable ^= b
                    self.work['unions'] += 1
        return min(options, key=lambda x: (rank(self.value(x)), (held & ~x).bit_count(),
                                           (x & ~held).bit_count(), x))

    def tariff(self):
        w = self.work
        return (w['joins'] * len(self.e.columns) + self.scan * words(self.e) +
                w['products'] + w['subsets'] + w['unions'])


def before(root, live, g):
    from t28_founders import START
    t26_live.START = START
    e = Experiment(root)
    e.active = range(len(e.columns))
    folder = live.parent / 'temporal'
    frame = t26_live.timeline(e, folder, g)[-1]
    check(frame['row']['stall'] == '1', 'missing stall')
    _, history = t26_live.prefix(e, folder, g, 'shortcut')
    bank = merged(history[-2:])
    menu, held = frame['menu'], frame['held']
    branch = folder / f'branches-{g}'
    probes = read(branch / 'runs.tsv')
    receipts = {r['source']: r for r in read(branch / 'donors.tsv')}
    check(len(probes) == 2, 'expected exactly two prefix probes')
    for i, job in enumerate(probes, 1):
        donor = receipts[job['source']]
        check(int(job['wave']) == i and job['donor'] == donor['key'], 'probe stream')
        rules = physical(e, donor)
        menu = menu | rules
        held = held - rules
        check((len(menu), len(held), *price(e, menu)[:2]) ==
              tuple(int(job[k]) for k in ('rules', 'pending', 'price', 'count')), 'probe drift')
    check(len(held) + LIMIT <= t26_live.SEATS, 'insufficient additional slots at trigger')
    ancestry = ','.join(t.key.hex() for t in history)
    return e, menu, bank, held, job, ancestry


def load(root, live, g):
    """Public input to prospective scoring. Do not inspect any continuation file."""
    e, menu, bank, _, _, _ = before(root, live, g)
    choices = {r['name']: uncode(r['rights']) for r in read(live / 't28-live-offers.tsv')
               if int(r['group']) == g and r['matched'] == '1'}
    check(choices and all(v <= bank - menu for v in choices.values()), 'frozen matches')
    return e, menu, bank, choices


def controls(surface, x):
    # All actions use the original bit alphabet. Requesting an installed
    # right is harmless. Zero is the distinct idle command.
    choices = {b: surface.value(x | b) for b in [0, *surface.flags.values()]}
    best = min(choices.values(), key=rank)
    return best, {b for b, value in choices.items() if value == best}


def flags_for(menu, bank):
    return {r: 1 << i for i, r in enumerate(sorted(bank - menu))}


def screen(args):
    from t28_founders import START
    root, live, g, audit = args
    e, menu, bank, held, job, ancestry = before(root, live, g)
    flags = flags_for(menu, bank)
    s = Surface(e, menu, bank, flags)
    candidates = [m for m in s.useful if m.bit_count() == 4]
    check(candidates, 'no supported four-right menu')
    sample = sorted(candidates, key=lambda m: (rank(s.value(m)), m))[:SCREEN]
    folder = live / f'screen-{g}'
    jobs = {m: menu | s.decode(m) for m in sample}
    if audit:
        charts = {}
        raw = native(e, folder, 'chart', 0, {m: (active, EMPTY, 0) for m, active in jobs.items()})
        for m, (rules, used, p, work) in raw.items():
            t = e.read(frozenset(a for a, _ in rules if a != e.full))
            q, n, _ = price(e, jobs[m])
            check(not used and p == q == e.score(t), 'screen price')
            charts[m] = t, q, n, 0, work, 0
    else:
        folder.mkdir()
        charts = argmax(root / BINARY, folder, 'chart-0', e, jobs)
    classes = defaultdict(list)
    for m, (t, p, n, joins, cost, _) in charts.items():
        check((p, n) == s.value(m), 'native chart disagrees with footprint polynomial')
        classes[p, n, cost].append(m)
    # Choose the best price and count with a real comparison, then maximize
    # the number of matches and prefer lower fees. Keep singleton fallback.
    key = min(classes, key=lambda k: (len(classes[k]) < 2, rank(k[:2]), -len(classes[k]), k[2]))
    matched = classes[key][:TAKE]
    target = s.value(s.fix())
    quote = s.tariff()
    offers = []
    for i, m in enumerate(sample):
        t, p, n, _, work, _ = charts[m]
        (q, v), wins = controls(s, m)
        name = f'p{i:02}'
        offers.append([g, name, p, n, m.bit_count(), work, s.singles(m), v, target[1],
                       t.key.hex(), int(m in matched), format(m, 'x'), encode(s.decode(m)), q,
                       target[0], ','.join(str(b.bit_length() - 1) for b in sorted(wins))])
    grammar = sum(int(job[k]) for k in ('chart', 'quotes', 'screen', 'probe'))
    summary = [g, START + 4*g, job['price'], job['count'], len(held), len(flags),
               *(s.work[k] for k in ('joins', 'products', 'unions', 'subsets')), len(s.useful),
               len(sample), len(matched), quote, sum(v[4] for v in charts.values()),
               job['tbr'], job['profile'], grammar, ancestry, s.tariff() - quote]
    print('T28 matched', g, len(sample), len(matched), key, flush=True)
    return summary, offers


def freeze_screen(root, live, pool, dest=None):
    cases = pool.map(screen, ((root, live, g, dest is not None) for g in range(GROUPS)))
    dest = dest or live
    frames, offers = zip(*cases, strict=True)
    table(dest / 't28-live-groups.tsv', FRAME + ' reply_work', frames)
    table(dest / 't28-live-offers.tsv', OFFERS + ' reach_price target_price best_bits',
          [r for group in offers for r in group])
