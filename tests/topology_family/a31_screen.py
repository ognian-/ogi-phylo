"""Restrict each positive piece by all licensed common predicates before any refit."""
from argparse import ArgumentParser
from dataclasses import dataclass
from functools import lru_cache
from pathlib import Path
from time import process_time_ns, monotonic_ns

from a19_repack import check, records, masks, parse, crosses
from a24_volume import Factors
from a28_reprice import Results
from a28_tail import Overflow
from a29_signed import partition
from a29_tail import Meter
from a30_data import ADDR
from a30_read import aligned
from a31_audit import panel_walks
from a31_data import Panel
from a31_groups import RANKS, common, ledger

COLUMNS = ADDR+' cell status slots forced volume'
TIMES = ADDR+' cells cpu_ns wall_ns'
SLOTS = 20000


@dataclass
class Piece:
    index: int
    need: frozenset
    ban: frozenset
    upper: int


class Screen:
    """Maximum compatible mark fees, shared across every piece of one group.

    Required priced marks remain in the graph. Their neighbors are removed.
    Nonnegative weights let every maximum include such an isolated mark.
    """

    def __init__(self, prices):
        self.xs = sorted(set().union(*(w.keys() for h, w in prices)))
        self.mask = {x: 1<<j for j, x in enumerate(self.xs)}
        self.conflicts = lru_cache(8192)(self._conflicts)
        self.top = lru_cache(100000)(self._top)
        self.tested = lru_cache(100000)(self._tested)
        axes = [tuple(i for i in range(len(prices)) if bits>>i&1)
                for bits in range(1, 1<<len(prices))]

        def expand(row):
            return tuple(sum(row[i] for i in selected) for selected in axes)

        self.goal = expand([h for h, w in prices])
        self.weight = [expand([w.get(x, 0) for h, w in prices]) for x in self.xs]

    def _conflicts(self, x):
        return sum(self.mask[y] for y in self.xs if crosses(x, y))

    def _top(self, bits):
        if not bits:
            return (0,)*len(self.goal)
        self.bill.allocate(1)
        j = bits.bit_length()-1
        skip = bits^(1<<j)
        take = skip & ~self.conflicts(self.xs[j])
        value = tuple(x+y for x, y in zip(self.weight[j], self.top(take), strict=True))
        return value if skip == take else tuple(map(max, value, self.top(skip)))

    def _tested(self, bits):
        return all(s >= t for s, t in zip(self.top(bits), self.goal, strict=True))

    def restrict(self, u, v):
        self.bill = Meter(0, 0, SLOTS)
        bits = (1<<len(self.xs))-1
        for x in u:
            bits &= ~self.conflicts(x)
        for x in v:
            bits &= ~self.mask.get(x, 0)
        fixed = set()
        try:
            while self.tested(bits):
                before, todo = bits, bits
                while todo:
                    bit = todo & -todo
                    todo ^= bit
                    x = self.xs[bit.bit_length()-1]
                    if not self.tested(bits^bit):
                        fixed.add(x)
                        bits &= ~self.conflicts(x)
                        if bits != before:
                            break
                    elif not self.tested(bits & ~self.conflicts(x)):
                        bits ^= bit
                if before == bits:
                    return 'live', self.bill.slots, frozenset(fixed-u)
            return 'empty', self.bill.slots, frozenset()
        except Overflow:
            return 'slots', self.bill.slots, frozenset()


def screen(root, panel, entries, mode):
    path = root/'pieces.tsv'
    times = root/'screen-times.tsv'
    if mode == 'ledger':
        old = iter(records(path, COLUMNS.split()))
        stamps = iter(records(times, TIMES.split()))
    else:
        sheet = Results(path, COLUMNS, mode == 'check')
        if mode == 'measure':
            clock = Results(times, TIMES, False)
    active, cap, work = {}, {}, []
    for g in panel.groups:
        a = g.address
        if a not in entries or not entries[a].cap:
            continue
        cpu, wall = process_time_ns(), monotonic_ns()
        prices = Screen(entries[a].joint) if mode != 'ledger' else None
        cells = partition(g.poly)[1]
        check(g.pieces == len(cells), 'different signed partition')
        live = active[a] = []
        verified = declared = 0
        for j, (sign, u, v) in enumerate(cells, 1):
            v = v|g.ban
            check(sign == 1 and g.need <= u and not u&v, 'invalid positive support')
            if mode != 'ledger':
                status, slots, forced = prices.restrict(u, v)
            else:
                row = next(old)
                aligned(row, ADDR+' cell', (*a, j))
                status, slots, forced = row['status'], int(row['slots']), parse(row['forced'])
            check(status in ('empty', 'live', 'slots') and 0 <= slots <= SLOTS
                  and (status == 'live' or not forced) and not forced&(u|v)
                  and all(not crosses(x, y) for x in forced for y in u|forced),
                  'foreign forced display')
            amount = 0
            if status != 'empty':
                u = u|forced
                amount = Factors(297, u, frozenset()).total
                live.append(Piece(j, u, v, amount))
            verified += slots
            declared += status == 'slots'
            if mode == 'ledger':
                check(amount == int(row['volume']), 'wrong piece volume')
            else:
                sheet.add((*a, j, status, slots, masks(forced), amount))
        cap[a] = min(entries[a].cap, sum(c.upper for c in live))
        if mode == 'measure':
            clock.add((*a, len(cells), process_time_ns()-cpu, monotonic_ns()-wall))
        if mode == 'ledger':
            stamp = next(stamps)
            aligned(stamp, ADDR+' cells', (*a, len(cells)))
            check(int(stamp['cpu_ns']) > 0 and int(stamp['wall_ns']) > 0, 'bad screen time')
            work.append((a, g.pieces, len(live), declared, verified, int(stamp['cpu_ns'])))
        else:
            print(a[0], a[-1], 'live', len(live), 'of', len(cells), 'slots', declared, flush=True)
    if mode == 'ledger':
        check(next(old, None) is None and next(stamps, None) is None, 'unused piece')
    else:
        sheet.finish()
        if mode == 'measure':
            clock.finish()
    return active, cap, work


if __name__ == '__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('out', type=Path)
    cli.add_argument('data', type=Path)
    cli.add_argument('mode', choices=('measure', 'check', 'ledger'))
    args = cli.parse_args()
    p = Panel(args.data, RANKS)
    walks = panel_walks(args.out, args.data, p)
    entries, _ = common(args.out, args.data, p, walks, 'ledger')
    cells, bounds, _ = screen(args.out, p, entries, args.mode)
    current = ledger(p, walks, {a:bounds.get(a, e.cap) for a, e in entries.items()})
    print('positive parents', sum(current[n] > 0 for n in RANKS), 'total', sum(current.values()))
