"""Issue and verify conditional clade prices on a surviving signed parent."""
from time import process_time_ns, monotonic_ns

from a19_repack import check, records, masks
from a19_repack_rows import terms, parse_terms
from a24_volume import Factors
from a27_entropy import Price
from a27_events import coupling
from a27_soft import Layers, strengthen
from a28_cut_round import scheme
from a28_reprice import Results
from a28_tail import Budget
from a28_tight import verify_rows
from a30_data import ADDR
from a30_measure import Queries, READING
from a30_price import Fits, FEE, STAMP
from a31_frontier import model
from a30_read import Reader, aligned

KEY = ADDR+' cell route'
RIGHTS = KEY+' required forbidden'
WORK = KEY+' phase action status products scans slots cpu_ns'


class Quotes(Fits):
    """Reuse the A30 proof format. 'gains' counts the appended return bank."""

    def __init__(self, panel, data, root, prefix, key, replay):
        self.panel = panel
        self.s = model(data)
        self.replay = replay
        self.model = Layers(297, {i:self.s.b.proof.cols[i-1] for i in self.s.b.copies})
        path = root/(prefix+'prices.tsv')
        columns = key+' '+FEE
        self.prior = iter(records(path, columns.split())) if replay else None
        self.fees = Results(path, columns, replay)
        if not replay:
            self.times = Results(root/(prefix+'fit-times.tsv'), key+' '+STAMP, False)

    def post(self, address, need, ban, rows):
        s, panel = self.s, self.panel
        n = address[0]
        parent = panel.keys[n]
        outer = s.panel[parent]
        check(outer[0][0] <= need and outer[0][1] <= ban and not need&ban, 'foreign subdomain')
        start, wall = process_time_ns(), monotonic_ns()
        marks = set(Price(s.b, panel.parents[n]).bits)
        s.panel[parent] = ((need, ban, *outer[0][2:]), *outer[1:])
        s.setup(n)
        check(s.k == parent, 'wrong address')
        q, _ = (verify_rows if self.replay else coupling)(s)
        check(q.bits.keys() <= marks, 'new physical display')
        strengthen(q, self.model, s.b, need)
        index = {i:j for j, i in enumerate(s.b.copies)}
        first = len(q.rows)
        for body, rhs in rows:
            q.rows.append((tuple((index[i], c) for i, c in body), rhs))
        if self.replay:
            row = next(self.prior)
            weights, pivots = parse_terms(row['weights']), int(row['pivots'])
        else:
            weights, pivots = q.propose()
        cert = q.prove(weights)
        extra = sum(k >= first for k in weights)
        self.fees.add((*address, 'local', len(q.bits), 0, len(rows), len(q.rows), pivots,
                       len(weights), extra, cert[0], terms(cert[1]), terms(weights)))
        s.panel[parent] = outer
        if not self.replay:
            self.times.add((*address, process_time_ns()-start, monotonic_ns()-wall))
        return cert


class Tickets:
    """The light ledger replays arithmetic and charges but trusts pinned dual and tail receipts."""

    def __init__(self, root, data, panel, walks, prefix, mode):
        self.walks = walks
        self.mode = mode
        self.work = []
        self.licences = []
        self.rights = Results(root/(prefix+'rights.tsv'), RIGHTS, mode in ('check', 'ledger'))
        if mode == 'ledger':
            self.old = Reader(root, prefix, KEY)
            self.prices = iter(records(root/(prefix+'prices.tsv'), (KEY+' '+FEE).split()))
            self.cards = iter(records(root/(prefix+'readings.tsv'), (KEY+' '+READING).split()))
        else:
            self.fits = Quotes(panel, data, root, prefix, KEY, mode != 'fit')
            self.queries = Queries(root, prefix, KEY, mode == 'check')

    def finish(self):
        self.rights.finish()
        if self.mode == 'ledger':
            self.old.finish()
            check(next(self.prices, None) is None and next(self.cards, None) is None, 'unused price')
        else:
            self.queries.finish()
            self.fits.finish()

    def charge(self, key, phase, action, result):
        self.work.append((*key, phase, action, result.status, *result.work))

    def rounded(self, key, name, need, cert):
        if self.mode != 'ledger':
            return self.queries.round(key, name, need, cert, 8)
        row = next(self.cards)
        _, h, w, loss = scheme(Factors(297, need, frozenset()), cert, 8, Budget())
        aligned(row, KEY+' '+READING, (*key, name, 8, h, loss, terms(w)))
        return h, w

    def post(self, key, phase, need, ban):
        self.rights.add((*key, masks(need), masks(ban)))
        rows = self.walks[key[0]].bank
        if self.mode == 'ledger':
            fit = self.old.fit(key)
            self.charge(key, phase, 'fit', fit)
            row = next(self.prices)
            aligned(row, KEY+' bank', (*key, 'local'))
            summary = tuple(int(row[k]) for k in ('rows', 'pivots', 'used', 'gains', 'active'))
            total, pivots, used, added, paid = summary
            w = parse_terms(row['weights'])
            check(added == len(rows) and 0 <= paid <= added <= total and pivots >= 0
                  and len(w) == used and all(0 <= j < total for j in w)
                  and sum(j >= total-added for j in w) == paid, 'wrong price charges')
            self.licences.append((key, phase, summary))
            cert = int(row['floor']), parse_terms(row['fee'])
        else:
            cert = self.fits.post(key, need, ban, rows)
        return self.rounded(key, 'local', need, cert)

    def issue(self, key, phase, action, u, preds, cap, poly=None, mass=None):
        if poly is None:
            poly = [(1, None, u, frozenset())]
        if self.mode == 'ledger':
            result = self.old.read(key, phase, action, poly, mass, cap)
            self.charge(key, phase, action, result)
            return result.value
        return self.queries.issue(key, phase, action, poly, mass, preds, cap)[0]
