"""Fresh proposals after the T29 lock. Each branch pays its own complete calls."""
from collections import Counter, defaultdict

from a15_founder import check, table
from a15_founder_native import read
from t25_install import DONORS
from t28_live_open import EMPTY, BINARY, flags_for
from t28_live_run import ExperimentRun, State, PROPOSALS
from t29_live_open import before, sample


class Run(ExperimentRun):
    """Reuse the T28 native receipts, release rules, tariffs and price checks."""

    def __init__(self, root, live, g, audit):
        self.tool = root / BINARY
        self.group = g
        self.folder = live / f'donors-{g}'
        self.audit = audit
        self.memo, self.charts, self.paths, self.cases = {}, {}, {}, {}
        self.donors, self.proposals, self.repairs = [], [], []
        self.samples = defaultdict(set)
        self.e, base, self.bank, self.pending, job, _ = before(root, live, g)
        self.flags = flags_for(base, self.bank)
        self.original = State(base, 0, int(job['price']), int(job['count']), job['key'], Counter())
        self.frame = read(live / 't29-live-groups.tsv')[g]
        self.offers = [r for r in read(live / 't29-forecast-offers.tsv') if int(r['group']) == g]
        if audit:
            self.saved = {r['source']: r for r in read(self.folder / 'donors.tsv')}
        else:
            self.folder.mkdir()

    def draw(self, state, step):
        t, j, fee = sample(self.e, self.group, step, self.menu(state), (state.score, state.count))
        self.proposals.append([self.remember(t), j, state.count, state.score, fee])
        return t, j, fee

    def execute(self):
        start = self.original
        base = ('base', start, EMPTY)
        first, grant = self.advance(start, self.draw(start, 1))
        second, last = self.advance(first, self.draw(first, 2))
        self.save('skip', '-', [base, ('grant1', first, grant), ('grant2', second, last)])
        paid = self.quote(first, 'wait5', 5, 0)
        end, last = self.advance(paid, self.draw(paid, 2))
        self.save('wait5', '-', [base, ('grant1', first, grant), ('repair', paid, EMPTY),
                                ('grant2', end, last)])
        paid = self.quote(start, 'buy5', 5, 0)
        self.repairs[-1][2] = 'opening'
        first, grant = self.advance(paid, self.draw(paid, 1))
        end, last = self.advance(first, self.draw(first, 2))
        self.save('buy5', '-', [base, ('install', paid, EMPTY), ('grant1', first, grant),
                               ('grant2', end, last)])

        for r in self.offers:
            # Standalone bill. Matching and prediction surcharges, including
            # credit for using the frozen draw, are added only by the policy.
            mask = int(r['mask'], 16)
            p, n, key, work = self.chart(start.base | self.unpack(mask))
            check((p, n) == (int(r['initial_price']), int(r['initial_count'])), 'offer price')
            if r['key'] != '-':
                check((key, work) == (r['key'], int(r['chart'])), 'different screened install')
            costs = Counter(quote=int(self.frame['quote']), charts=work)
            installed = State(start.base, mask, p, n, key, costs, bought=mask)
            draw = self.draw(installed, 1)
            t, j, fee = draw
            check((t.key.hex(), j, fee) == (r['source'], int(r['rank']), int(r['sample'])),
                  'first winner changed after lock')
            one, grant = self.advance(installed, draw)
            path = [base, ('install', installed, EMPTY), ('grant1', one, grant)]
            if r['direct'] == '1':
                end, last = self.advance(one, self.draw(one, 2))
                self.save('hold', '-', path + [('grant2', end, last)])
            paid = self.quote(one, r['name'], 5, 0)
            end, last = self.advance(paid, self.draw(paid, 2))
            self.save('refill', r['name'], path + [('repair', paid, EMPTY), ('grant2', end, last)])

        if self.audit:
            check(len(self.memo) == len(self.saved), 'unused donor receipt')
            old = [list(r.values()) for r in read(self.folder / 'draws.tsv')]
            check(old == [list(map(str, r)) for r in self.proposals], 'sampling drift')
        else:
            self.e.verify(self.samples)
            table(self.folder / 'donors.tsv', DONORS, self.donors)
            table(self.folder / 'draws.tsv', PROPOSALS, self.proposals)
        print('T29 live', self.group, len(self.paths), len(self.memo), len(self.charts), flush=True)
