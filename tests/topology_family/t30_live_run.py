"""Evolve each T30 purchase on its own donors after the forecast lock."""
from collections import Counter, defaultdict

from a15_founder import check, table
from a15_founder_native import read
from t19_replan import literal_tree
from t25_install import DONORS
from t28_live_open import BINARY, EMPTY, flags_for
from t28_live_run import ExperimentRun, State, PROPOSALS
from t30_forecast import sample, LANES
from t30_live_open import before, FILES


class Run(ExperimentRun):
    """Reuse the T28 physical, receipt and transaction primitives."""

    def __init__(self, root, live, g, lane, audit):
        self.tool = root / BINARY
        self.group = g
        self.lane = lane
        self.folder = live / f'donors-{g}-{lane}'
        self.audit = audit
        self.memo, self.charts, self.cases = {}, {}, {}
        self.donors, self.proposals = [], []
        self.samples = defaultdict(set)
        self.e, base, self.bank, self.pending, job, _ = before(root, live, g, lane)
        self.flags = flags_for(base, self.bank)
        self.original = State(base, 0, int(job['price']), int(job['count']), job['key'], Counter())
        self.frame = read(live / FILES[0])[LANES*g+lane]
        self.offers = [r for r in read(live / FILES[1])
                       if (int(r['group']), int(r['lane'])) == (g, lane)]
        if audit:
            self.saved = {r['source']: r for r in read(self.folder / 'donors.tsv')}
        else:
            self.folder.mkdir()

    def draw(self, state, step):
        t, j, fee = sample(self.e, self.group, self.lane, self.rep, step,
                           self.menu(state), (state.score, state.count))
        self.proposals.append([self.remember(t), j, state.count, state.score, fee])
        return t, j, fee

    def execute(self, rep):
        self.paths, self.repairs, self.rep = {}, [], rep
        start = self.original
        base = ('base', start, EMPTY)
        first, grant = self.advance(start, self.draw(start, 1))
        paid = self.quote(first, 'wait5', 5, 0)
        end, last = self.advance(paid, self.draw(paid, 2))
        self.save('wait5', '-', [base, ('grant1', first, grant), ('repair', paid, EMPTY),
                                ('grant2', end, last)])
        for r in self.offers:
            if int(r['replicate']) != rep:
                continue
            mask = int(r['mask'], 16)
            p, n, key, work = self.chart(start.base | self.unpack(mask))
            check((p, n) == (int(r['price']), int(r['count'])), 'offer price')
            costs = Counter(quote=int(self.frame['quote']), charts=work)
            installed = State(start.base, mask, p, n, key, costs, bought=mask)
            draw = self.draw(installed, 1)
            t, j, fee = draw
            check((t.key.hex(), j, fee) == (r['source'], int(r['rank']), int(r['sample'])),
                  'first winner changed after lock')
            used = self.marks(literal_tree(t)) & mask
            check((int(r['used'], 16), int(r['released']), int(r['probes'])) ==
                  (used, used.bit_count(), 3*((self.e.n+63)//64)*mask.bit_count()),
                  'wrong release or lookup fee')
            one, grant = self.advance(installed, draw)
            paid = self.quote(one, r['name'], 5, 0)
            end, last = self.advance(paid, self.draw(paid, 2))
            self.save('refill', r['name'], [base, ('install', installed, EMPTY),
                      ('grant1', one, grant), ('repair', paid, EMPTY), ('grant2', end, last)])
        check(len(self.paths) == int(self.frame['offers'])+1, 'missing offer')

    def finish(self):
        if self.audit:
            check(len(self.memo) == len(self.saved), 'unused donor receipt')
            old = [list(r.values()) for r in read(self.folder / 'draws.tsv')]
            check(old == [list(map(str, r)) for r in self.proposals], 'sampling drift')
        else:
            self.e.verify(self.samples)
            table(self.folder / 'donors.tsv', DONORS, self.donors)
            table(self.folder / 'draws.tsv', PROPOSALS, self.proposals)
        print('T30 live', self.group, self.lane, len(self.memo), len(self.charts), flush=True)
