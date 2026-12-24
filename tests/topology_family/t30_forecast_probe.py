"""Exploratory T30 follow-up. Score the actual first sample's exterior NNI moves.

This is never an input to the live choices. Its own receipts are outside the
two prospective locks, the deployment ledgers and the U30 exchange.
"""
from collections import defaultdict
from shutil import copyfile
from tempfile import TemporaryDirectory
from pathlib import Path

from a15_founder import check
from a15_founder_native import read
from t20_menu import decode
from t24_predict import exposed
from t28_founders import manifest, seal
from t28_live_report import value
from t30_forecast import sample
from t30_live_open import dataset, save, TABLES
from t30_live_report import affordable, bill, key

FILES = ('t30-forecast-nni.tsv', 't30-forecast-nni-pairs.tsv')
PINS = 't30-forecast-nni.sha256'


def features(e, start, r):
    """No donor, refill, or second sample is available to this query."""
    menu = start | decode(r['rights'])
    g, lane, rep = key(r)
    p, n = int(r['price']), int(r['count'])
    t, rank, work = sample(e, g, lane, rep, 1, menu, (p,n))
    check((t.key.hex(), rank, work) == (r['source'], int(r['rank']), int(r['sample'])),
          'different pregrant winner')
    gain, strict, neutral, size, fee = exposed(e, t, p, menu, set())
    check((gain > 0) == bool(strict) and 0 <= neutral+strict <= size <= 2*(e.n-2),
          'damaged NNI exposure')
    return dict(group=g, lane=lane, replicate=rep, offer=r['name'], source=r['source'],
                price=p, released=int(r['released']), gain=gain, strict=strict,
                neutral=neutral, outside=size, fee=fee)


def propose(root, live):
    e = dataset(root)
    exchange = live.parent / 'exchange'
    triggers = {(r['group'],r['lane']): r['grammar'] for r in read(exchange / 'triggers.tsv')}
    menus = {r['grammar']: decode(r['names']) for r in read(exchange / 'menus.tsv')
             if r['grammar'] in triggers.values()}
    grouped = defaultdict(dict)
    for r in read(live / 't30-forecast-offers.tsv'):
        start = menus[triggers[r['group'],r['lane']]]
        grouped[key(r)][r['name']] = features(e,start,r)
    proposals = {}
    for ids, options in grouped.items():
        a, b = options['a'], options['b']
        preferred = 'b' if b['released'] > a['released'] else 'a'
        # Only the decision to leave First can trigger this diagnostic.
        veto = preferred == 'b' and a['gain'] > max(0, b['gain'])
        fee = (a['fee']+b['fee']+1) if preferred == 'b' else 0
        proposals[ids] = preferred, 'a' if veto else preferred, fee
    return grouped, proposals


def evaluate(root, live, dest):
    # Finish every proposal before joining to the observed physical receipts.
    grouped, proposals = propose(root, live)
    choices = {key(r): r for r in read(live / 't30-forecast-choices.tsv') if r['method']=='release'}
    paths = defaultdict(list)
    for r in read(live / 't30-live-actions.tsv'):
        if r['arm'] == 'refill':
            paths[key(r),r['offer']].append(r)
    rows, pairs = [], []
    for ids, (prior, selected, fee) in proposals.items():
        decision = choices[ids]
        check(decision['selected'] == prior, 'different reference policy')
        for q in grouped[ids].values():
            path = paths[ids, q['offer']]
            grant = path[2]
            check(grant['stage']=='grant1' and q['source']==grant['source'], 'wrong primary donor')
            rows.append(dict(**q, donor=grant['donor'], native_gain=q['price']-int(grant['donor_price']),
                             fresh=grant['fresh'], final_price=path[-1]['price'], final_count=path[-1]['count']))
        current = paths[ids,selected]
        first, old = paths[ids,'a'][-1], paths[ids,prior][-1]
        proposed = dict(decision, selected=selected, screen=int(decision['screen'])+fee,
                        credit=int(current[2]['sample']))
        cap = tuple(int(first[k]) for k in ('tbr','profile','grammar'))
        affordable_state = affordable(proposed, current, cap)
        tbr, profile, grammar = bill(current[-1], proposed)
        pairs.append(dict(group=ids[0], lane=ids[1], replicate=ids[2],
                          release=prior, hypothesis=selected, extra=fee,
                          veto=int(selected!=prior), score_change=int(current[-1]['price'])-int(old['price']),
                          hit=int(value(current[-1]) == max(value(paths[ids,k][-1]) for k in 'ab')),
                          price=current[-1]['price'], count=current[-1]['count'],
                          tbr=tbr, profile=profile, grammar=grammar, stage=affordable_state['stage'],
                          capped_price=affordable_state['price'], capped_count=affordable_state['count']))
    save(dest / FILES[0], rows)
    save(dest / FILES[1], pairs)
    print('T30 post hoc NNI',len(rows),'samples',sum(r['strict']>0 for r in rows),
          'improving',sum(r['veto'] for r in pairs),'vetoes',sum(r['extra'] for r in pairs),'extra units',
          flush=True)


def receipt(root, live, mode, compute, names, pin):
    folder = live / 'followup'
    if mode in ('run','continue','report','publish'):
        folder.mkdir(exist_ok=True)
        compute(root, live, folder)
        seal(folder / pin, manifest(folder, names))
    if mode == 'publish':
        for name in (*names, pin):
            copyfile(folder / name, TABLES / name)
    if mode in ('check','audit'):
        with TemporaryDirectory() as name:
            dest = Path(name)
            compute(root, live, dest)
            check(manifest(dest,names) == (folder / pin).read_text(), 'NNI reconstruction drift')
    if mode in ('publish','check','audit'):
        check(manifest(TABLES,names) == manifest(folder,names) ==
              (folder / pin).read_text() == (TABLES / pin).read_text(), 'NNI receipt drift')


def followup(root, live, mode):
    import t30_forecast_neutral as neutral
    receipt(root,live,mode,evaluate,FILES,PINS)
    receipt(root,live,mode,neutral.evaluate,neutral.FILES,neutral.PINS)
