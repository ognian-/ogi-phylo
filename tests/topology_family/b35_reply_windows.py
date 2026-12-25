"""Recover narrower banks from full physical vectors, then audit cached queries."""
from collections import Counter

from b29_reply_verify import key_table, record, rows
from b32_reply_quote import quote
from b32_reply_shape import reservation, screen
from b33_reply_books import gate
from b33_reply_verify import purchases
from b34_reply_physical import marks


METHODS = ('dense', 'envelope', 'minimal', 'growing')
SEQUENCES = ('011202', '211020')
BANKS = 'stage bank live eligible purchases requested marked outside missed_if_carried'.split()
SCHEDULE = ('stage sequence method queries hits quoted reads_up reads_down mark_reads total_reads '
            'inside outside products probes restored final_valid').split()
TIMING = ('stage sequence method activate_ns identity_ns filter_ns target_ns mark_ns extend_ns '
          'price_ns reserve_ns initial_ns setup_ns total_ns dense_ppm').split()
NEED = bytes(int(bool(i & 3)) for i in range(256))


def fixture():
    # One paid inside/outside basis. Adding the missing intact offer
    # removes the previously legal crossing, even at fixed permissions.
    before = {(1, 3), (1, 4), (2, 3)}
    for offered, expected in ((before, 1), (before | {(2, 4)}, 0)):
        board = {'a': quote((1,), (1,), {1: (1,), 2: (1,)}, {3: (1,), 4: (2,)}, offered)}
        keep, _, _, _ = screen({'a': offered})
        _, selected = reservation(board, board)
        assert len(keep) == len(selected) == expected
        assert reservation(board, keep)[1] == selected
        if expected:
            assert board['a'].leads == ((1, 4), (2, 4)) and selected[0][-1] == 11


def restrict(board, stock):
    """Removing a proposed offer never changes a paid role vector."""
    active, models = {}, {}
    for m, z in board.items():
        subset = stock[m].intersection(z.intact)
        if len(subset) < 2:
            continue
        active[m] = subset
        if len(subset) == len(z.intact):
            models[m] = z
        else:
            models[m] = quote(*z.paid, {x: z.lower[x] for x, _ in subset}, {y: z.upper[y] for _, y in subset}, subset)
    return active, models


def request(block):
    return int.from_bytes(block.translate(NEED), 'little')


class WindowAudit:
    def __init__(self, output, plan, proof, strata):
        fixture()
        self.plan, self.proof, self.strata = plan, proof, strata
        self.n = record(output/'build.tsv')['states']
        self.envelope = record(output/'envelope.tsv')
        self.paid = rows(output/'window-buys.tsv')
        self.records = key_table(output/'queries.tsv', 'stage', 'sequence', 'step', 'method')
        self.costs = key_table(output/'latency.tsv', 'stage', 'sequence', 'step', 'method')
        self.clocks = key_table(output/'time.tsv', 'stage', 'part', 'method')
        self.jobs = key_table(output/'work.tsv', 'stage', 'method')
        self.banks, self.schedule, self.times = [], [], []

    def next(self, stage, mids, links, catalog, board, envelope, full, file):
        old = set()
        held, covers, targets, charges = [], [], [], []
        for bank, stock in enumerate(self.plan.banks):
            active, models = restrict(board, stock)
            eligible, core, effort = gate(stock, active, links, False)
            allowed, selected = reservation(models, models)
            assert reservation(models, eligible) == (allowed & eligible, selected)
            assert {m for m, z in models.items() if z.sides and all(z.sides)} <= core
            label = stage+'-'+str(bank)
            purchases(self.paid, label, selected, mids)
            _, carried = reservation(models, eligible & old)
            loss = len(set(selected)-set(carried)) if bank else 0
            old = eligible
            held.append(len(selected))
            charges.append((effort['scans'], effort['degree_tests'], sum(len(stock[m]) for m in eligible), len(eligible)))
            block = full if bank == 2 else file.read(self.n)
            tags = Counter(block)
            counts = dict(middle=tags[5]+tags[7], parents=tags[6]+tags[7],
                          requested=tags[5]+tags[6]+tags[7], marked=self.n-tags[0])
            uppers = {(m, x) for m in eligible for _, x in active[m]}
            local = dict(upper_names=len(uppers), upper_terms=sum(len(catalog[1][k]) for k in uppers))
            cover = marks(block, self.n, catalog, active, eligible, counts, envelope, local)
            targets.append(request(block))
            covers.append(cover)
            physical = self.proof[stage if bank == 2 else label]
            assert physical['active'] == self.proof[stage]['active']
            self.banks.append([stage, bank, len(active), len(eligible), len(selected), counts['requested'],
                               counts['marked'], physical['outside'], loss])
        # Exact membership in all three masks, without assuming nesting.
        all_bits = int.from_bytes(bytes([1])*self.n, 'little')
        for k in range(8):
            part = all_bits
            for b in range(3):
                part &= covers[b] if k & (1 << b) else ~covers[b]
            assert part.bit_count() == self.strata[stage, str(k)]['states']
        for seq in SEQUENCES:
            for method in METHODS:
                self.replay(stage, seq, method, covers, targets, held, charges)

    def replay(self, stage, seq, method, cover, targets, held, charges):
        def ns(part, key):
            return self.clocks[stage, part, key]['cpu_ns']

        n = self.n
        start = self.jobs[stage, 'full']
        up, inside = start['read_up'], start['inside']
        opening = ns('local', 'inside')
        down = mark = terms = 0
        setup = 0
        # Both fixed snapshots use the complete measured count pass.
        # The envelope index is included once for an isolated sequence.
        if method in ('dense', 'envelope'):
            label = 'full' if method == 'dense' else 'envelope'
            job = self.jobs[stage, label]
            down, terms = job['read_down'], job['outside']
            opening = ns('counts', label)
            if method == 'envelope':
                setup = self.clocks['start', 'setup', 'envelope']['cpu_ns']
                mark = self.envelope['reads']
        old, mask, previous = 0, 0, None
        effort, latency = Counter(), Counter()
        for step, code in enumerate(seq):
            b = int(code)
            key = stage, seq, str(step), method
            item, times = self.records.pop(key), self.costs.pop(key)
            assert item.pop('bank') == times.pop('bank') == b
            hit = previous == b
            previous = b
            assert item.pop('hit') == hit
            assert item.pop('purchases') == held[b]
            assert [item.pop(k) for k in ('filter_scans', 'degree_tests', 'request_scans', 'retained')] == (
                [0]*4 if hit else list(charges[b]))
            effort.update(hits=int(hit), quoted=held[b])
            probes = visits = read = products = added = 0
            closure = False
            if method == 'dense':
                valid = n
            elif method == 'envelope':
                valid = self.envelope['marked']
            else:
                growing = method == 'growing'
                if not hit:
                    missing = targets[b] & ~old
                    if growing:
                        probes = (missing & -missing).bit_length()//8+1 if missing else n
                    closure = bool(missing) or not growing
                    if closure:
                        physical = self.proof[stage if b == 2 else stage+'-'+str(b)]
                        visits = physical['mark_reads'] if targets[b] else 0
                        required = (old | cover[b]) if growing else cover[b]
                        current = (mask if growing else 0) | (1 << b)
                        added = (required & ~old).bit_count()
                        if added:
                            for group in range(8):
                                ledger = self.strata[stage, str(group)]
                                if group & current:
                                    read += ledger['visits']
                                    if not group & mask:
                                        products += ledger['terms']
                        mask, old = current, required
                    else:
                        assert cover[b] & ~old == 0
                valid = old.bit_count()
            assert item == dict(probes=probes, mark_reads=visits, read_down=read, products=products,
                                added=added, valid=valid), (key, item)
            assert all(x >= 0 for x in times.values()) and times['identity'] > 0
            for k in ('filter', 'target', 'price', 'reserve'):
                assert (times[k] > 0) == (not hit)
            assert (times['mark'] > 0) == closure
            assert (times['extend'] > 0) == (not hit and method in ('minimal', 'growing'))
            effort.update(item)
            latency.update(times)
        down += effort['read_down']
        mark += effort['mark_reads']
        terms += effort['products']
        if method == 'growing':
            # A child incurs each incoming product exactly once on its
            # first request or on the first request of any descendant.
            assert terms == sum(self.strata[stage, str(i)]['terms'] for i in range(1, 8))
            assert effort['added'] == valid == (cover[0] | cover[1] | cover[2]).bit_count()
        self.schedule.append([stage, seq, method, len(seq), effort['hits'], effort['quoted'], up, down, mark,
                              up+down+mark, inside, terms, inside+terms, effort['probes'], effort['added'], valid])
        activation = ns('local', 'activate')
        total = activation+latency.total()+opening+setup
        if method == 'dense':
            self.base = total
        self.times.append([stage, seq, method, activation, *(latency[k] for k in
                           ('identity', 'filter', 'target', 'mark', 'extend', 'price', 'reserve')),
                           opening, setup, total, round(1_000_000*total/self.base)])

    def finish(self):
        assert not self.records and not self.costs and next(self.paid, None) is None
        return dict(banks=self.banks, schedule=self.schedule, windows=self.times)
