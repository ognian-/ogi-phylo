"""Evolve each purchased grammar using its own current winners. Reuse only literal proposals."""
from collections import Counter, defaultdict
from dataclasses import dataclass, replace
from random import Random

from a15_founder import check, parse, proper, table
from a15_founder_native import digest, read
from t18_policy import price
from t19_replan import literal_tree
from t20_live import argmax
from t21_live import get_donor
from t22_audit import native, physical
from t24_predict import distribution
from t25_install import DONORS
from t26_acquire import BINARY
from t28_live_open import EMPTY, Surface, before, flags_for, words

COST = 'tbr profile sample quote screen rollback charts'.split()
ACTIONS = ('group arm offer stage price count key held pending fresh released drop buy '
           'source source_price rank donor donor_price ' + ' '.join(COST) + ' grammar')
PROPOSALS = 'source rank count menu_score draw_work'
REPAIRS = ('group offer stage held cap drops target_price target_count price count '
           'added withdrawn quote joins products unions subsets')


def units(c):
    return sum(c[k] for k in COST[2:])


@dataclass(frozen=True)
class State:
    base: frozenset
    held: int
    score: int
    count: int
    key: str
    bill: Counter
    fresh: int = 0
    released: int = 0
    dropped: int = 0
    bought: int = 0
    details: tuple = ('-', '-', '-', '-', '-')


class ExperimentRun:
    """One group's histories. State.base includes the immutable pre-trigger paid rights."""

    def __init__(self, root, live, g, audit):
        self.tool = root / BINARY
        self.group = g
        self.folder = live / f'donors-{g}'
        self.audit = audit
        self.memo = {}
        self.donors = []
        self.proposals = []
        self.repairs = []
        self.samples = defaultdict(set)
        self.charts = {}
        self.paths = {}
        self.e, base, self.bank, self.pending, job, _ = before(root, live, g)
        self.flags = flags_for(base, self.bank)
        self.original = State(base, 0, int(job['price']), int(job['count']), job['key'], Counter())
        self.frame = read(live / 't28-live-groups.tsv')[g]
        self.offers = [r for r in read(live / 't28-live-offers.tsv')
                       if int(r['group']) == g and r['matched'] == '1']
        self.cases = {}
        if audit:
            self.saved = {r['source']: r for r in read(self.folder / 'donors.tsv')}
        else:
            self.folder.mkdir()

    def menu(self, state):
        return state.base | self.unpack(state.held)

    def unpack(self, x):
        return frozenset(r for r, b in self.flags.items() if b & x)

    def marks(self, base):
        return sum(self.flags.get(r, 0) for r in base)

    def remember(self, tree):
        self.samples[self.e.score(tree)].add(proper(tree))
        return tree.key.hex()

    def chart(self, menu):
        if menu not in self.charts:
            e, i = self.e, len(self.charts)
            if self.audit:
                rules, bought, p, work = native(e, self.folder, 'install', i,
                                               {'job': (menu, EMPTY, 0)})['job']
                t = e.read(frozenset(m for m, ab in rules if m != e.full))
                check(not bought and p == e.score(t), 'unrequested rights or chart price')
                q, n, _ = price(e, menu)
                check(q == p, 'wrong installation price')
            else:
                t, p, n, _, work, _ = argmax(self.tool, self.folder, f'install-{i}',
                                             e, {'job': menu})['job']
            check(literal_tree(t) <= menu, 'chart outside grammar')
            self.charts[menu] = p, n, self.remember(t), work
        return self.charts[menu]

    def quote(self, state, name, cap, allow_drop):
        # The underlying tariff is charged independently for each stream.
        key = state.base, state.held, cap, allow_drop
        if key not in self.cases:
            s = Surface(self.e, state.base, self.bank, self.flags, cap)
            check(s.value(state.held) == (state.score, state.count), 'bad incumbent')
            x = s.fix(state.held, allow_drop)
            w = s.work.copy()
            fee = s.tariff()
            target = s.value(s.fix())
            self.cases[key] = x, s.value(x), w, fee, target
        x, chosen, w, fee, target = self.cases[key]
        old = state.held
        drop, buy = old & ~x, x & ~old
        check(drop.bit_count() <= allow_drop and x.bit_count() <= cap, 'excess repair')
        costs = state.bill.copy()
        costs.update(quote=fee)
        if drop:
            *_, rollback = self.chart(state.base | self.unpack(old & ~drop))
            costs.update(rollback=rollback)
        if x != old:
            p, n, trace, work = self.chart(state.base | self.unpack(x))
            costs.update(charts=work)
        else:
            p, n, trace = state.score, state.count, state.key
        check(chosen == (p, n) and (p, -n) <= (state.score, -state.count), 'bad repair')
        self.repairs.append([self.group, name, 'repair' if state.held or name != 'direct4'
                             else 'opening', format(old, 'x'), cap, allow_drop, *target,
                             p, n, format(buy, 'x'), format(drop, 'x'), fee,
                             *(w[k] for k in ('joins', 'products', 'unions', 'subsets'))])
        return State(state.base, x, p, n, trace, costs, dropped=drop, bought=buy)

    def draw(self, state, step):
        menu = self.menu(state)
        p, n, build, fee = distribution(self.e, menu)
        check((p, n) == (state.score, state.count), 'draw population drift')
        rank = Random(f'T28/live/{self.group}/{step}').randrange(n)
        t = build(rank)
        check(self.e.score(t) == p and literal_tree(t) <= menu, 'illegal draw')
        fee += self.e.n * len(self.e.columns) + (2*self.e.n-1)*words(self.e)
        self.proposals.append([self.remember(t), rank, n, p, fee])
        return t, rank, fee

    def physical(self, t):
        if self.audit and t.key not in self.memo:
            r = self.saved[t.key.hex()]
            v = self.e.read(parse(r['clades']))
            d = self.folder / 'donor' / r['source']
            check(r['start_pb'] == digest(d / 'start.pb') and
                  r['witness_pb'] == digest(d / 'offer/witness.pb') and
                  physical(self.e, r) == literal_tree(v) and
                  self.e.score(t) == int(r['price']) and self.e.score(v) == int(r['after']),
                  'changed physical proposal')
            self.memo[t.key] = v, int(r['profile']), int(r['tbr'])
        return get_donor(self.e, self.tool, t, self.folder, self.memo, self.donors)

    def advance(self, state, draw):
        source, rank, fee = draw
        v, profile, tbr = self.physical(source)
        grant = literal_tree(v)
        base = state.base | grant
        paid = state.held & ~self.marks(grant)
        menu = base | self.unpack(paid)
        p, n, trace, work = self.chart(menu)
        check(p <= min(state.score, self.e.score(v)), 'lost physical witness')
        costs = state.bill.copy()
        costs.update(charts=work, sample=fee, profile=profile, tbr=tbr)
        details = source.key.hex(), self.e.score(source), rank, self.remember(v), self.e.score(v)
        # Prefix rights already paid before the trigger remain in base. Their
        # first grant releases a slot. The history-specific set is recorded below.
        return State(base, paid, p, n, trace, costs, len(grant - self.menu(state)),
                     details=details), grant

    def save(self, arm, name, states):
        pending = self.pending
        path = []
        for stage, cur, grant in states:
            paid = (path[-1][1].held ^ cur.held).bit_count() if grant else 0
            released = paid + len(grant & pending)
            pending = pending - grant
            cur = replace(cur, released=released)
            seats = cur.held.bit_count() + len(pending)
            check(seats <= 16 and not cur.held & self.marks(cur.base), 'paid overlap')
            path.append((stage, cur, seats))
        self.paths[arm, name] = path

    def execute(self):
        start = self.original
        initial = ('base', start, EMPTY)
        first = self.draw(start, 1)
        one, a = self.advance(start, first)
        second = self.draw(one, 2)
        two, b = self.advance(one, second)
        self.save('skip', '-', [initial, ('grant1', one, a), ('grant2', two, b)])
        for k in (4, 5):
            arm = f'wait{k}'
            now = self.quote(one, arm, k, 0)
            end, grant = self.advance(now, self.draw(now, 2))
            self.save(arm, '-', [initial, ('grant1', one, a), ('repair', now, EMPTY),
                                 ('grant2', end, grant)])
        direct = self.quote(start, 'direct4', 4, 0)
        d1, d = self.advance(direct, self.draw(direct, 1))
        d2, f = self.advance(d1, self.draw(d1, 2))
        self.save('direct4', '-', [initial, ('install', direct, EMPTY), ('grant1', d1, d),
                                   ('grant2', d2, f)])
        for r in self.offers:
            name = r['name']
            held = int(r['mask'], 16)
            check(held.bit_count() == 4, 'wrong early size')
            cost = Counter(screen=int(self.frame['charts']), quote=int(self.frame['quote']))
            x = State(start.base, held, int(r['score']), int(r['count']), r['key'], cost, bought=held)
            common = [initial, ('install', x, EMPTY)]
            control, grant = self.advance(x, first)
            end, last = self.advance(control, second)
            self.save('fixed', name, common + [('grant1', control, grant), ('grant2', end, last)])
            live, grant = self.advance(x, self.draw(x, 1))
            opening = common + [('grant1', live, grant)]
            end, last = self.advance(live, self.draw(live, 2))
            self.save('live', name, opening + [('grant2', end, last)])
            for arm, withdraw in [('append', 0), ('swap', 1)]:
                paid = self.quote(live, name, 5, withdraw)
                end, last = self.advance(paid, self.draw(paid, 2))
                self.save(arm, name, opening + [('repair', paid, EMPTY), ('grant2', end, last)])
        if self.audit:
            check(len(self.memo) == len(self.saved), 'unused physical proposal')
        else:
            self.e.verify(self.samples)
            table(self.folder / 'donors.tsv', DONORS, self.donors)
        print('T28 live', self.group, len(self.paths), len(self.memo), len(self.charts), flush=True)

    def actions(self):
        for (arm, offer), path in self.paths.items():
            for stage, s, pending in path:
                yield [self.group, arm, offer, stage, s.score, s.count, s.key, format(s.held, 'x'),
                       pending, s.fresh, s.released, format(s.dropped, 'x'), format(s.bought, 'x'),
                       *s.details, *(s.bill[k] for k in COST), units(s.bill)]
