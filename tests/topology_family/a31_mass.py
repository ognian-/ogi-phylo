"""Audit signed term volumes jointly for every group sharing a required hierarchy."""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from functools import lru_cache
from pathlib import Path
from time import process_time_ns

from a19_repack import check, crosses
from a24_volume import Factors
from a28_reprice import Results
from a29_signed import partition
from a30_data import ADDR
from a31_data import Panel
from a31_groups import RANKS
from joint import resolutions

VOLUME = ADDR+' terms regions products slots mass'


def separate(cells):
    """For every earlier region, find opposite signs or a crossed requirement."""
    xs = frozenset.union(*(u for u, v in cells))
    conflicts = {x:[y for y in xs if crosses(x, y)] for x in xs}
    yes, no = Counter(), Counter()
    for j, (u, v) in enumerate(cells):
        absent = 0
        for x in u:
            absent |= no[x]
            for y in conflicts[x]:
                absent |= yes[y]
        for x in v:
            absent |= yes[x]
        check(not u&v and absent == (1<<j)-1, 'overlapping signed regions')
        for x in u:
            yes[x] |= 1<<j
        for x in v:
            no[x] |= 1<<j


def local(size, terms, work):
    xs = sorted(set().union(*terms), key=lambda x:(x.bit_count(), x))
    check(all(1 < x.bit_count() < size for x in xs), 'invalid local ban')
    step = {x: 1<<i for i, x in enumerate(xs)}
    overlap = [sum(step[y] for y in xs if x&y) for x in xs]
    inner = [sum(step[y] for y in xs if x&y == y) for x in xs]

    @lru_cache(maxsize=16384)
    def poly(bits):
        if not bits:
            return ((0, 1),)
        i = bits.bit_length()-1
        component = 0
        todo = 1<<i
        while todo:
            b = todo&-todo
            component |= b
            todo = (todo|overlap[b.bit_length()-1]&bits)&~component
        value = defaultdict(int)
        if component != bits:
            a = poly(component)
            b = poly(bits^component)
            for x, u in a:
                for y, v in b:
                    value[x+y] += u*v
            work['products'] += len(a)*len(b)
        else:
            # Excluding the largest ban leaves its polynomial unchanged.
            # Including it contracts its tips in the outside calculation.
            others = bits^(1<<i)
            value.update(poly(others))
            width = xs[i].bit_count()
            weight = evaluate(width, others&inner[i])
            outer = poly(others&~overlap[i])
            for degree, coefficient in outer:
                value[degree+width-1] -= weight*coefficient
            work['products'] += len(outer)
        work['slots'] += len(value)
        return tuple((d, x) for d, x in value.items() if x)

    @lru_cache(maxsize=8192)
    def evaluate(n, bits):
        p = poly(bits)
        work['products'] += len(p)
        return sum(x*resolutions(n-d) for d, x in p)

    try:
        return [evaluate(size, sum(step[x] for x in bans)) for bans in terms]
    finally:
        evaluate.cache_clear()
        poly.cache_clear()


def count(g, work):
    free = Factors(297, g.need, frozenset())
    grouped = defaultdict(lambda: [set() for _ in g.poly])
    for i, (z, mass, u, v) in enumerate(g.poly):
        check(u == g.need and not u&v, 'different term hierarchy')
        for x in v:
            center, mark = free.locate(x)
            if mark:
                grouped[center][i].add(mark)
    result = [free.total]*len(g.poly)
    for center, terms in sorted(grouped.items()):
        n = len(free.parts[center])
        for j, number in enumerate(local(n, terms, work)):
            q, r = divmod(result[j], resolutions(n))
            check(not r and 0 <= number <= resolutions(n), 'invalid local factor')
            result[j] = q*number
            work['products'] += 1
    check(result == [m for z, m, u, v in g.poly], 'wrong inherited term count')
    return sum(z*v for v, (z, _, _, _) in zip(result, g.poly, strict=True))


def run(out, panel, replay):
    audit = Results(out/'d10-volume.tsv', VOLUME, replay)
    if not replay:
        times = Results(out/'mass-times.tsv', ADDR+' cpu_ns', False)
    active = defaultdict(list)
    for g in panel.groups:
        start = process_time_ns()
        pieces = partition(g.poly)[1]
        check(len(pieces) == g.pieces and all(z == 1 for z, u, v in pieces), 'nonpositive group')
        active[g.address[:5]].extend((u, v|g.ban) for z, u, v in pieces)
        work = Counter()
        amount = count(g, work)
        check(amount == g.mass, 'wrong signed total')
        audit.add((*g.address, len(g.poly), len(pieces), work['products'], work['slots'], amount))
        if not replay:
            times.add((*g.address, process_time_ns()-start))
    for cells in active.values():
        separate(cells)
    audit.finish()
    if not replay:
        times.finish()
    print('signed child supports', len(active), 'verified positive regions', sum(map(len, active.values())))


if __name__ == '__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('out', type=Path)
    cli.add_argument('data', type=Path)
    cli.add_argument('--check', action='store_true')
    a = cli.parse_args()
    run(a.out, Panel(a.data, RANKS), a.check)
