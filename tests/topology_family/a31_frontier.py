"""Continue the U30 integer partition on selected wave-19 parents."""
from argparse import ArgumentParser
from collections import Counter
from functools import lru_cache
from pathlib import Path
from tempfile import TemporaryDirectory
from time import process_time_ns, monotonic_ns

from a19_repack import check, pin, records
from a19_repack_rows import terms
from a27_events import coupling
from a27_modes_base import current
from a27_soft import strengthen
from a28_cut_branch import Memory, stream
from a28_cut_display import PROOF
from a28_cut_support import Support, CUT
from a28_tight import install, verify_rows
from campaign import table
from u29_exchange import A28
from u30_frontier import Cover, QUARTET, RESULT, physical_nonzero, separate
from u30_population import partition

BASE = 'larch3-A30-B30.H0IyfLus/unified'
MAIN = (1241, 163, 1632, 159, 1095)
NEXT = (368, 1107, 1194, 391, 374, 41, 952, 198, 1303, 29, 726, 477, 499, 435, 1201)
RESUME = {1241: 8, 163: 2}
SEED = 'wave arm '+PROOF
POINT = 'wave arm rank box piece path branch vector'
TIMES = 'rank wave phase cpu_ns wall_ns'


@lru_cache(maxsize=1)
def model(data):
    """Reusable bank. Each visit still installs a fresh, addressed domain."""
    with TemporaryDirectory() as tmp:
        s = current(Path(tmp), data)
    install(s.b)
    return s


def imports(data):
    src = data/BASE
    pin(src/'limits.tsv', '3b7bc146dae602604611bfbb356eab62aed480f7d637a494df1a7b54c3b2c4f2')
    pin(src/'domains.tsv', '03dab2101ab072a0f27ddf4d83ad84e074bc793f975998519bb57099e32206ab')
    limits = list(records(src/'limits.tsv'))
    domains = list(records(src/'domains.tsv'))
    check(len(limits) == 2092 and len(domains) == 1802, 'wrong U30 baseline')
    return limits, domains


def seed(data, n, s, p, prior, cover):
    src = data/BASE/'leaders'
    pin(src/'prices.tsv', '7c81cec89171cf381795587600f1510c28ab9c22ecc65d14a7fbdc03be7f20a7')
    pin(src/'u30-leaders.tsv', 'e9c0d512ac046c3cb99ad253c7c8bc990c62f3d2cef2ac1912af78682cd19119')
    prices = (r for r in records(src/'prices.tsv', SEED.split()) if int(r['rank']) == n)
    row, = (r for r in records(src/'u30-leaders.tsv', RESULT.split()) if int(r['rank']) == n)
    result = cover.visit(s, p, prior, n, 0, 'seed', 0, False, prices, iter(()), 255)
    check(next(prices, None) is None and tuple(map(str, result)) == tuple(row.values()) and
          len(cover.stack) == RESUME[n] and cover.terminal is None, 'incomplete U30 restoration')
    partition(row)
    return row


def recovered_seed(root, n, s, p, prior, cover):
    src = root/'extension'
    prices = (r for r in records(src/'prices.tsv', SEED.split()) if int(r['rank']) == n)
    row, = (r for r in records(src/'visits.tsv', RESULT.split()) if int(r['rank']) == n)
    old = cover.visit(s, p, prior, n, 1, 'seed', 0, False, prices, iter(()), 255)
    check(next(prices, None) is None and tuple(map(str, old)) == tuple(row.values()) and
          cover.stack and cover.terminal is None, 'incomplete A31 restoration')
    return row


def run(root, data, fit, panel=MAIN, name='front'):
    out = root/name
    out.mkdir(exist_ok=not fit)
    limits, _ = imports(data)
    parent = {int(r['rank']): (int(r['box']), int(r['piece']), r['path']) for r in limits}
    s = model(data)
    prior = Memory(data/A28/'cuts/first/memory.tsv', None)
    prices = stream(out/'prices.tsv', SEED, fit)
    points = stream(out/'points.tsv', POINT, fit)
    traces, support, steps, details, offers, times = [], [], [], [], [], []

    def stamp(phase):
        times.append((n, wave, phase, process_time_ns()-cpu, monotonic_ns()-wall))

    for n in panel:
        wave = 0
        cpu, wall = process_time_ns(), monotonic_ns()
        s.setup(n)
        check(s.k == parent[n], 'foreign parent')
        g = Support(s)
        p, events = verify_rows(s)
        if not fit:
            independent, count = coupling(s)
            check(count == events and independent.rows == p.rows and independent.bounds == p.bounds
                  and independent.bits == p.bits, 'different event coupling')
        strengthen(p, g.model, s.b, s.c.need)
        index = {i: j for j, i in enumerate(s.b.copies)}
        cover = Cover(p)
        prev = seed(data, n, s, p, prior, cover) if n in RESUME else None
        if name == 'follow':
            prev = recovered_seed(root, n, s, p, prior, cover)
        stamp('restore' if prev else 'setup')
        bank = []
        # First visit is a short grant, including on the two restored covers.
        # Later grants carry the unfinished branch stack across new cuts.
        last = 13 if panel == MAIN else 4
        for wave in range(1, last+1):
            cpu, wall = process_time_ns(), monotonic_ns()
            grant = 255 if wave == 1 or panel != MAIN else 1023
            if name == 'follow':
                grant = 511
            arm = 'seed' if prev is None else 'carry'
            result = cover.visit(s, p, prior, n, wave, arm, len(bank), fit, prices, points, grant)
            stamp('search')
            print(*result, 'cpu', round(times[-1][-2]/1e9, 2), flush=True)
            traces.append(result)
            row = dict(zip(RESULT.split(), map(str, result), strict=True))
            partition(row, prev)
            prev = row
            if not cover.stack or wave == last:
                break
            if cover.terminal is None:
                if wave >= 4 or panel != MAIN:
                    break
                continue
            cpu, wall = process_time_ns(), monotonic_ns()
            fresh = separate(g, s, cover.terminal, Counter(), n, wave+1, support, steps, details)
            start = len(bank)
            for body, rhs in fresh:
                if (body, rhs) not in bank:
                    bank.append((body, rhs))
                    p.rows.append((tuple((index[i], c) for i, c in body), rhs))
            offers.append((n, wave, terms(physical_nonzero(s, cover.terminal)), len(fresh), len(bank)-start))
            stamp('separate')
            if len(bank) == start:
                break
            check(not cover.valid(p, cover.terminal), 'terminal survives its separation')
    if not fit:
        check(next(prices, None) is None and next(points, None) is None, 'unused dual or terminal')
    else:
        table(out/'times.tsv', TIMES, times)
    for filename, keys, rows in (
            ('visits', RESULT, traces), ('support', CUT, support),
            ('quartets', 'rank wave '+QUARTET, steps),
            ('cases', 'rank wave hub i j option need a b center quartet', details),
            ('offers', 'rank wave physical rows added', offers)):
        path = out/(filename+'.tsv')
        if fit:
            table(path, keys, rows)
        else:
            check([tuple(r.values()) for r in records(path, keys.split())] ==
                  [tuple(map(str, r)) for r in rows], 'changed '+filename)


if __name__ == '__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('out', type=Path)
    cli.add_argument('data', type=Path)
    cli.add_argument('--fit', action='store_true')
    cli.add_argument('--extend', action='store_true')
    a = cli.parse_args()
    if a.extend:
        run(a.out, a.data, a.fit, NEXT, 'extension')
    else:
        run(a.out, a.data, a.fit)
