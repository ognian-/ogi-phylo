"""T32 exact independent rank strata and pre-grant policy choices."""
from collections import Counter, defaultdict
from pathlib import Path
from random import Random
from time import perf_counter_ns, process_time_ns


from a15_founder import check
from a15_founder_native import read
from t19_replan import literal_tree
from t20_menu import encode
from t24_predict import distribution, exposed
from t28_live_open import words
from t29_live_open import save
from t30_forecast import openings
from t30_forecast_neutral import contrast
from t31_forecast_power import labels, unpack
from t31_live_open import before
from u30_payments import digest

T31 = 'larch3-A31-B31.hrSfmI5A'
LANES = ((3, 0), (3, 1), (5, 1))
HERE = Path(__file__).resolve().parent
PUBLIC = HERE.parents[1]/'publication/A32-B32'
PLAN = ('t32-census.tsv', 't32-strata.tsv', 't32-offers.tsv', 't32-decisions.tsv')
CLOCK = 't32-clock.tsv'


def opening(root, g, lane):
    prior = root/T31
    e, base, bank, inherited, row, _ = before(root, prior/'live', g, lane)
    s, pair = openings(e, base, bank)
    check(len(pair) == 2 and len(inherited)+5 <= 16, 'missing eligible state')
    summary, = (r for r in read(prior/'exchange/triggers.tsv') if
                (int(r['group']), int(r['lane'])) == (g, lane))
    check((summary['grammar'], summary['payments'], summary['bank']) ==
          tuple(digest(encode(x)) for x in (base, inherited, bank)), 'wrong paid state')
    return e, base, bank, inherited, row, s, pair, summary


def partition(a, b):
    i, n, _ = unpack(a)
    j, m, _ = unpack(b)
    if i >= j:
        return 'stay'
    return f'{i}{j}'+('v' if n-m >= 2 else 'c')


def ranks(array):
    """Stable linear grouping by label, with rank order inside a label."""
    groups = defaultdict(list)
    for i, v in enumerate(array):
        groups[int(v)].append(i)
    return dict(sorted(groups.items()))


def support(first, second):
    cells = defaultdict(list)
    for x, left in first.items():
        for y, right in second.items():
            cells[partition(x, y)].append((left, right))
    return cells


def measure(cases):
    return sum(len(x)*len(y) for x, y in cases)


def choose(cases, token):
    """Exact cartesian unranking. Return positions in the original sampler."""
    size = measure(cases)
    j = pos = Random('T32/first/'+token).randrange(size)
    for scans, (x, y) in enumerate(cases, 1):
        block = len(x)*len(y)
        if j < block:
            a, b = divmod(j, len(y))
            return (x[a], y[b]), pos, scans+4
        j -= block
    raise AssertionError('outside stratum')


def draw_cost(e, tariff):
    return tariff+e.n*len(e.columns)+(2*e.n-1)*words(e)


def census_fee(e, menu, work, n):
    # Profile joins, two production tests per rotation, menu scan,
    # scalar writes, grouping and indexing, and each block or context.
    return (work['joins']*len(e.columns)+(len(menu)+6*work['moves'])*words(e)+
            work['ranks']+3*n+work['products']+work['contexts'])


def freeze(root, out, observe=False):
    census, strata, offers, votes, times = [], [], [], [], []
    prior = read(root/T31/'live/t31-forecast-offers.tsv')
    matched = 0
    for g, lane in LANES:
        begin, clock = perf_counter_ns(), process_time_ns()
        e, base, bank, held, job, surface, pair, trigger = opening(root, g, lane)
        source = [r for r in prior if (r['group'],r['lane']) == (str(g),str(lane))]
        order = ['low', 'high']
        maps, streams, indices = {}, {}, {}
        fee = 0
        for side, mask in zip(order, pair, strict=True):
            right = surface.decode(mask)
            menu = base | right
            check({int(r['mask'], 16) for r in source if r['origin']==side} == {mask}, 'offer drift')
            p, a, w = labels(e, menu, right)
            q, n, build, tariff = distribution(e, menu)
            check((p, len(a)) == (q, n) == surface.value(mask), 'bad ranks')
            groups = ranks(a)
            bill = census_fee(e, menu, w, n)
            fee += bill
            maps[side], indices[side] = groups, a
            streams[side] = mask, menu, build, draw_cost(e, tariff)
            census.append(dict(group=g, lane=lane, trigger=trigger['trigger'], side=side,
                               base=trigger['grammar'], payments=trigger['payments'],
                               bank=trigger['bank'], mask=format(mask,'x'), names=encode(right),
                               price=p, count=n, labels=len(groups), quote=surface.tariff(),
                               contexts=w['contexts'], products=w['products'], moves=w['moves'],
                               joins=w['joins'], writes=w['ranks'], bill=bill))
        built = (perf_counter_ns()-begin, process_time_ns()-clock)
        extract, cpu = perf_counter_ns(), process_time_ns()
        for first, second in (order, order[::-1]):
            blocks = support(maps[first], maps[second])
            total = sum(measure(v) for v in blocks.values())
            check(total == n*n, 'incomplete independent partition')
            cost = fee+len(maps[first])*len(maps[second])+len(blocks)
            for cell, cases in sorted(blocks.items()):
                mass = measure(cases)
                mate = '-'
                if cell.endswith('v'):
                    mate = cell[:2]+'c'
                    matched += 1
                    check(mate in blocks, 'unmatched veto')
                elif cell.endswith('c') and cell[:2]+'v' in blocks:
                    mate = cell[:2]+'v'
                strata.append(dict(group=g, lane=lane, first=first, cell=cell, mate=mate,
                                   blocks=len(cases), mass=mass, total=total, setup=cost))
                for repeat in range(2):
                    token = f'{g}.{lane}.{first}.{cell}.{repeat}'
                    xy, pos, overhead = choose(cases, token)
                    pair_vote(e, offers, votes, streams, indices, surface, g, lane, first,
                              second, token, cell, xy, repeat, pos, mass, total, cost+overhead)
        if g == 3:
            history = [r for r in source if r['replicate']=='3']
            check([r['name'] for r in history] == ['a','b'], 'wrong sentinel')
            sides = [r['origin'] for r in history]
            xy = [int(r['rank']) for r in history]
            pair_vote(e, offers, votes, streams, indices, surface, g, lane, *sides,
                      f'{g}.{lane}.sentinel', 'sentinel', xy, 0, '-', 0, 0, 0)
            check([r['source'] for r in offers[-2:]] == [r['source'] for r in history],
                  'wrong sentinel anchors')
        times.append(dict(group=g,lane=lane,setup_wall_ns=built[0],setup_cpu_ns=built[1],
                          plan_wall_ns=perf_counter_ns()-extract,plan_cpu_ns=process_time_ns()-cpu))
    check((matched,len(strata),len(votes)) == (14,38,78), 'unexpected support')
    for f, data in zip(PLAN, (census,strata,offers,votes), strict=True):
        save(out/f, data)
    if observe:
        save(out/CLOCK,times)


def pair_vote(e, offers, votes, streams, indices, surf, g, lane, first, second,
              token, cell, xy, repeat, pos, mass, total, setup):
    sample, items, inputs = 0, [], []
    for side, rank, name in zip((first,second), xy, 'ab', strict=True):
        mask, menu, build, fee = streams[side]
        t = build(rank)
        p, n = surf.value(mask)
        rules = literal_tree(t)
        check(e.score(t)==p and rules<=menu, 'wrong offer sample')
        used = surf.mask(rules) & mask
        _, strict, neutral, outside, cost = exposed(e,t,p,menu,set())
        check((used.bit_count(), neutral, strict) == unpack(indices[side][rank]), 'wrong label')
        items.append(dict(trial=token,offer=name,side=side,mask=format(mask,'x'),
                          rank=rank,source=t.key.hex(),price=p,count=n,draw=fee,
                          probes=3*words(e)*mask.bit_count(),used=format(used,'x'),
                          releases=used.bit_count(),neutral=neutral,strict=strict,
                          outside=outside,full=cost))
        inputs.append((t,menu))
        sample += fee
    a,b = items
    delta = contrast(e, inputs)
    check(delta['delta']==a['neutral']-b['neutral'], 'incorrect contrast')
    switch = b['releases'] > a['releases']
    veto = switch and delta['delta'] >= 2
    expected = f"{a['releases']}{b['releases']}"+('v' if veto else 'c') if switch else 'stay'
    check(cell in ('sentinel',expected), 'wrong stratum')
    offers.extend(items)
    votes.append(dict(trial=token,group=g,lane=lane,first=first,cell=cell,repeat=repeat,
                      position=pos,mass=mass,total=total,setup=setup,switch=int(switch),veto=int(veto),
                      release='b' if switch else 'a',choice='b' if switch and not veto else 'a',
                      delta=delta['delta'],quotes=surf.tariff(),draws=sample,
                      probes=1+a['probes']+b['probes'],paired=delta['fee'] if switch else 0,
                      full=a['full']+b['full']+1 if switch else 0,
                      seconds=8 if cell=='sentinel' else 4))
