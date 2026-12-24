"""Map the two probe streams to locked T30 decisions, with no physical calls."""
from functools import lru_cache
from pathlib import Path
from time import perf_counter_ns, process_time_ns

from a15_founder import Experiment, check
from a15_founder_native import read
from t18_policy import price
from t19_replan import merged
from t20_menu import encode
from t22_audit import physical
from t29_live_open import save
from t30_forecast import LANES, REPLICATES, openings, screen, choose, fees
import t30_founders as founders

HERE = Path(__file__).resolve().parent
TABLES = HERE.parents[1] / 'publication/A30-B30'
GROUPS = founders.GROUPS
FILES = ('t30-live-groups.tsv', 't30-forecast-offers.tsv', 't30-forecast-choices.tsv')
TIMES = 't30-forecast-measured.tsv'
METHODS = ('first', 'second', 'release', 'transfer', 'wait5')


@lru_cache(maxsize=1)
def dataset(root):
    # All streams use the same fixed alignment and literal tip records.
    return Experiment(root)


def before(root, live, g, lane):
    founders.select()
    folder = live.parent / 'temporal'
    e = dataset(root)
    e.work.clear()
    last = founders.timeline(e, folder, g, lane)[-1]
    check(last['row']['stall'] == '1', 'incomplete gated prefix')
    _, history = founders.prefix(e, folder, g, 'shortcut')
    bank = merged(history[-2:])
    menu, held = last['menu'], last['held']
    branch = founders.branch(folder, g, lane)
    probes = read(branch / 'runs.tsv')
    receipts = {r['source']: r for r in read(branch / 'donors.tsv')}
    check(len(probes) == len(receipts) == 2, 'expected exactly two probes')
    for i, job in enumerate(probes, 1):
        donor = receipts.pop(job['source'])
        check(int(job['wave']) == i and job['donor'] == donor['key'], 'probe stream')
        rules = physical(e, donor)
        menu = menu | rules
        held = held - rules
        check((len(menu), len(held), *price(e, menu)[:2]) ==
              tuple(int(job[k]) for k in ('rules', 'pending', 'price', 'count')), 'probe drift')
    check(len(held)+5 <= 16, 'insufficient additional slots at trigger')
    return e, menu, bank, held, job, ','.join(t.key.hex() for t in history)


def decisions(g, lane, draws):
    for rep, local in enumerate(draws):
        other = 1-rep
        for method in METHODS:
            use = other if method == 'transfer' else rep
            rows = draws[use]
            check([r['mask'] for r in rows] == [r['mask'] for r in local], 'different offers')
            draw = probes = credit = 0
            selected = '-'
            if method in ('release', 'transfer'):
                selected = rows[choose(rows)]['name']
                draw, probes, credit = fees(rows, method == 'release')
            elif method in ('first', 'second'):
                selected = rows[-int(method == 'second')]['name']
            yield dict(group=g, lane=lane, replicate=rep, method=method, selected=selected,
                       witness=use if draw else '-', draws=draw, probes=probes,
                       screen=draw+probes, credit=credit)


def freeze(root, live, dest):
    frames, offers, choices, times = [], [], [], []
    for g in range(GROUPS):
        for lane in range(LANES):
            e, menu, bank, held, job, ancestry = before(root, live, g, lane)
            surface, pair = openings(e, menu, bank)
            draws = []
            grammar = sum(int(job[k]) for k in ('chart', 'quotes', 'screen', 'probe'))
            frames.append(dict(group=g, lane=lane, start=founders.START+4*g, score=job['price'],
                               count=job['count'], pending=len(held), extras=len(surface.flags),
                               supported=len(surface.useful), offers=len(pair), quote=surface.tariff(),
                               base_tbr=job['tbr'], base_profile=job['profile'], base_grammar=grammar,
                               key=job['key'], ancestry=ancestry))
            for rep in range(REPLICATES):
                start, cpu = perf_counter_ns(), process_time_ns()
                obtained = screen(e, g, lane, rep, menu, surface, pair)
                best = choose(obtained)
                cpu = process_time_ns()-cpu
                elapsed = perf_counter_ns()-start
                times.append(dict(group=g, lane=lane, replicate=rep, offers=len(pair),
                                  wall_ns=elapsed, cpu_ns=cpu))
                rows = []
                for i, (q, mask) in enumerate(zip(obtained, pair, strict=True)):
                    p, n = surface.value(mask)
                    rows.append(dict(group=g, lane=lane, replicate=rep, name='ab'[i],
                                     mask=format(mask, 'x'), price=p, count=n, size=mask.bit_count(),
                                     selected=int(i == best), rights=encode(surface.decode(mask)) or '-',
                                     **q))
                offers.extend(rows)
                draws.append(rows)
            choices.extend(decisions(g, lane, draws))
            print('T30 frozen', g, lane, len(pair), flush=True)
    for name, items in zip(FILES, (frames, offers, choices), strict=True):
        save(dest / name, items)
    if live == dest:
        save(dest / TIMES, times)
