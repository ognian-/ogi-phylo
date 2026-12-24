"""Exact paired neutral NNI contrast after inspecting the T30 strict-NNI test.

This is retrospective. The two thresholds were chosen on these observations.
"""
from collections import Counter, defaultdict

from a15_founder import check
from a15_founder_native import read
from t20_menu import decode
from t24_predict import contexts, triples
from t28_live_open import words
from t28_live_report import value
from t30_forecast import sample
from t30_live_open import dataset, save
from t30_live_report import affordable, bill, key

FILES = ('t30-forecast-neutral.tsv', 't30-forecast-neutral-prices.tsv')
PINS = 't30-forecast-neutral.sha256'


def contrast(e, pair):
    """Cancel identical local terms. Keep exterior incidence and multiplicity."""
    signatures = Counter()
    meter = Counter()
    for sign, (t, menu) in zip((1,-1), pair, strict=True):
        _, exterior = contexts(e, t, meter)
        for p, c, s in triples(t):
            d, _ = exterior(p.mask)
            for x, y in ((c.left,c.right), (c.right,c.left)):
                m = x.mask | s.mask
                lower = (m, tuple(sorted((x.mask,s.mask))))
                upper = (p.mask, tuple(sorted((m,y.mask))))
                meter['moves'] += 1
                if lower in menu and upper in menu:
                    continue
                meter['outside'] += 1
                signatures[x.profile,y.profile,s.profile,d] += sign
    check(meter['moves'] == 4*(e.n-2), 'incomplete paired rotation scan')

    def price(a, b, c, d):
        u, p = e.fitch.join(a,b)
        v, q = e.fitch.join(c,d)
        return p+q+e.fitch.join(u,v)[1]

    delta = 0
    for (x,y,s,d), weight in signatures.items():
        if weight:
            meter['prices'] += 1
            if price(x,y,s,d) == price(x,s,y,d):
                delta += weight
    # Charge both production probes, the four packed profiles read for
    # every signature, and six joins per surviving signed term.
    width = len(e.columns)
    cost = ((meter['joins']+6*meter['prices'])*width +
            (meter['scans']+6*meter['moves'])*words(e) +
            4*meter['outside']*((4*width+63)//64) + 1)
    return dict(delta=delta, outside=meter['outside'], signatures=len(signatures),
                prices=meter['prices'], exterior_joins=meter['joins'], fee=cost)


def diagnostics(root, live):
    e = dataset(root)
    exchange = live.parent / 'exchange'
    triggers = {(r['group'],r['lane']): r['grammar'] for r in read(exchange / 'triggers.tsv')}
    menus = {r['grammar']: decode(r['names']) for r in read(exchange / 'menus.tsv')
             if r['grammar'] in triggers.values()}
    draws = defaultdict(list)
    for r in read(live / 't30-forecast-offers.tsv'):
        g,lane,rep = ids = key(r)
        menu = menus[triggers[r['group'],r['lane']]] | decode(r['rights'])
        t, j, _ = sample(e,g,lane,rep,1,menu,(int(r['price']),int(r['count'])))
        check((t.key.hex(),j) == (r['source'],int(r['rank'])) and
              r['name'] == 'ab'[len(draws[ids])], 'different winning pair')
        draws[ids].append((t,menu))
    return {ids: contrast(e, pair) for ids, pair in draws.items()}


def evaluate(root, live, dest):
    contrasts = diagnostics(root,live)
    benchmark = {(key(r),r['offer']): r for r in read(live / 'followup/t30-forecast-nni.tsv')}
    decision = {key(r): r for r in read(live / 't30-forecast-choices.tsv') if r['method']=='release'}
    paths = defaultdict(list)
    for r in read(live / 't30-live-actions.tsv'):
        if r['arm'] == 'refill':
            paths[key(r),r['offer']].append(r)
    rows, bills = [], []
    for ids, info in contrasts.items():
        head = dict(group=ids[0], lane=ids[1], replicate=ids[2])
        a,b = (benchmark[ids,i] for i in 'ab')
        check(info['delta'] == int(a['neutral'])-int(b['neutral']) and
              info['outside'] == int(a['outside'])+int(b['outside']), 'wrong paired NNI contrast')
        delta = int(a['native_gain']) - int(b['native_gain'])
        full = int(a['fee'])+int(b['fee'])+1
        ref = decision[ids]
        release = ref['selected']
        rows.append(dict(**head, **info, full_fee=full, native_delta=delta, release=release))
        first = paths[ids,'a'][-1]
        cap = tuple(int(first[k]) for k in ('tbr','profile','grammar'))
        for threshold in (1,2):
            veto = release == 'b' and info['delta'] >= threshold
            selected = 'a' if veto else release
            path = paths[ids,selected]
            extra = info['fee'] if release == 'b' else 0
            policy = dict(ref, screen=int(ref['screen'])+extra, credit=int(path[2]['sample']))
            tbr, profile, grammar = bill(path[-1],policy)
            limited = affordable(policy,path,cap)
            old, new = value(first), value(path[-1])
            limited_value = value(limited)
            bills.append(dict(**head, threshold=threshold, extra=extra, veto=int(veto),
                              selected=selected, price=-new[0], count=new[1],
                              hit=int(new == max(value(paths[ids,i][-1]) for i in 'ab')),
                              result=(new>old)-(new<old), tbr=tbr, profile=profile, grammar=grammar,
                              capped_stage=limited['stage'], capped_price=-limited_value[0],
                              capped_result=(limited_value>old)-(limited_value<old)))
    save(dest / FILES[0], rows)
    save(dest / FILES[1], bills)
    print('T30 retrospective neutral differences', len(rows), 'paired checks',
          sum(r['fee'] for r in rows if r['release']=='b'), 'extra units', flush=True)
