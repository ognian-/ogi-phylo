"""Frozen T31 decision. No physical outcomes enter this module."""
from random import Random
from time import perf_counter_ns, process_time_ns

from a15_founder import check
from t19_replan import literal_tree
from t24_predict import distribution, exposed
from t28_live_open import words
from t30_forecast import openings, CAP
from t30_forecast_neutral import contrast

LANES = 2
REPLICATES = 4
SOURCES = ('t31_live_protocol.txt', 't31_forecast.py', 't30_forecast.py',
           't30_forecast_neutral.py', 't28_live_open.py', 't24_predict.py',
           't19_replan.py', 'a15_founder.py')
METHODS = ('first','second','low','high','release','veto','full','reverse','wait5')


def order(g, lane, rep):
    coin = Random(f'T31/order/{g}/{lane}/{rep//2}').randrange(2)
    return coin ^ (rep % 2)


def sample(e, g, lane, rep, step, menu, expected, mask):
    p, n, build, fee = distribution(e, menu)
    check((p, n) == expected, 'sampling chart changed')
    stream = 'common' if rep < 2 else mask
    rank = Random(f'T31/live/{g}/{lane}/{rep}/{step}/{stream}').randrange(n)
    t = build(rank)
    check(e.score(t) == p and literal_tree(t) <= menu, 'source outside current winners')
    fee += e.n*len(e.columns)+(2*e.n-1)*words(e)
    return t, rank, fee


def measured(fn):
    start, cpu = perf_counter_ns(), process_time_ns()
    v = fn()
    return v, (perf_counter_ns()-start, process_time_ns()-cpu)


def screen(e, g, lane, rep, menu, surface, pair):
    predictions, inputs = [], []
    def draws():
        for i, x in enumerate(pair):
            purchase = surface.decode(x)
            origin = 'low' if not i else 'high'
            t, j, fee = sample(e, g, lane, rep, 1, menu | purchase, surface.value(x), origin)
            released = surface.mask(purchase & literal_tree(t))
            inputs.append((t,menu | purchase))
            predictions.append(dict(origin=origin, source=t.key.hex(), rank=j, sample=fee,
                                    used=format(released, 'x'), released=released.bit_count(),
                                    probes=3*words(e)*len(purchase)))
    _, duration = measured(draws)
    if rep < 2:
        check(len({q['rank'] for q in predictions}) == 1, 'unpaired rank')
    if order(g,lane,rep):
        predictions.reverse()
        inputs.reverse()
    def scans():
        return [exposed(e,t,e.score(t),m,set()) for t,m in inputs]
    def delta():
        return contrast(e,inputs) if len(inputs)==2 else dict.fromkeys(
            ('delta','outside','signatures','prices','exterior_joins','fee'), 0)
    # Alternate which census sees the profile tuples first.
    if rep % 2:
        by, hours = measured(delta)
        full, clock = measured(scans)
    else:
        full, clock = measured(scans)
        by, hours = measured(delta)
    for r, (gain,strict,neutral,outside,cost) in zip(predictions,full,strict=True):
        r.update(gain=gain, strict=strict, neutral=neutral, outside=outside, full_fee=cost)
    check(by['delta'] == full[0][2]-full[-1][2], 'different neutral counts')
    check(len(pair)==1 or by['outside']==sum(v[3] for v in full), 'different exterior')
    return predictions, by, (*duration,*clock,*hours)


def choice(rows, method, contrast):
    """Return positional action, switch attempt and veto flag."""
    reverse = method == 'reverse'
    i, j = (len(rows)-1,0) if reverse else (0,len(rows)-1)
    if method == 'wait5':
        return '-', False, False
    if method in ('first','second','low','high'):
        position = {'first':i, 'second':j}.get(method)
        if position is None:
            position = next((k for k,q in enumerate(rows) if q['origin']==method), 0)
        return rows[position]['name'], False, False
    switch = int(rows[j]['released']) > int(rows[i]['released'])
    d = int(contrast['delta'])*(-1 if reverse else 1)
    if method == 'full':
        d = int(rows[i]['neutral'])-int(rows[j]['neutral'])
    veto = method != 'release' and switch and d >= 2
    return rows[j if switch and not veto else i]['name'], switch, veto


def decisions(g, lane, rep, rows, contrast):
    for method in METHODS:
        selected, switch, veto = choice(rows,method,contrast)
        draw = probes = credit = nni = 0
        if len(rows)>1 and method in ('release','veto','full','reverse'):
            draw = sum(r['sample'] for r in rows)
            probes = 1+sum(r['probes'] for r in rows)
            credit = next(r['sample'] for r in rows if r['name']==selected)
            if switch and method != 'release':
                nni = 1+sum(r['full_fee'] for r in rows) if method=='full' else contrast['fee']
        yield dict(group=g,lane=lane,replicate=rep,method=method,selected=selected,
                   switch=int(switch),veto=int(veto),draws=draw,probes=probes,nni=nni,
                   screen=draw+probes+nni,credit=credit)
