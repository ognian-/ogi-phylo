"""Fix all predictions and tie orders before any branch-dependent proposal."""
from hashlib import sha256
from math import isfinite

from a15_founder import check, table
from a15_founder_native import read
from t28_live_open import GROUPS, load, words

METHODS = ('first', 'last', 'shuffle', 'singles', 'names', 'parent', 'exterior', 'spectral')
FIELDS = ('parent exterior spectral work parent_work exterior_work spectral_work '
          'improving neutral near contexts').split()
FORECASTS = 'group name singles reach_price reach shuffle ' + ' '.join(FIELDS)
SELECTED = 'group method chosen ties work offers'


def scores(r):
    i = int(r['name'][1:])
    return dict(first=-i, last=i, shuffle=int(r['shuffle']), singles=-int(r['singles']),
                names=(-int(r['reach_price']), int(r['reach'])),
                **{k: float(r[k]) for k in ('parent', 'exterior', 'spectral')})


def ties(rows, method):
    best = max(scores(r)[method] for r in rows)
    return [r['name'] for r in rows if scores(r)[method] == best]


def calculate(args):
    from t28_live_forecast import predict
    root, live, g = args
    e, menu, bank, purchases = load(root, live, g)
    forecasts = predict(e, menu, bank, purchases, root, g)
    frame = read(live / 't28-live-groups.tsv')[g]
    rows = []
    check(forecasts.keys() == purchases.keys(), 'forecast coverage')
    for r in read(live / 't28-live-offers.tsv'):
        if int(r['group']) != g or r['matched'] != '1':
            continue
        name = r['name']
        shuffle = int(sha256(f'T28/shuffle/{g}/{name}'.encode()).hexdigest()[:16], 16)
        f = forecasts[name]
        check(all(isfinite(float(f[k])) for k in FIELDS), 'nonfinite prediction')
        rows.append(dict(group=g, name=name, shuffle=shuffle, singles=r['singles'],
                         reach_price=r['reach_price'], reach=r['reach'], **f))
    check(len(rows) == int(frame['match']), 'unmatched prediction')
    selected = []
    for method in METHODS:
        top = ties(rows, method)
        if method in ('parent', 'exterior', 'spectral'):
            work = sum(row[method + '_work'] for row in rows)
        elif method == 'names':
            work = int(frame['reply_work']) + len(rows) * 4 * words(e)
        elif method == 'singles':
            work = len(rows) * 4
        else:
            work = len(rows) if method == 'shuffle' else 0
        selected.append([g, method, top[0], len(top), work, ','.join(top)])
    return [[row[k] for k in FORECASTS.split()] for row in rows], selected


def freeze(root, live, pool, dest):
    rows, selected = zip(*pool.map(calculate, ((root, live, g) for g in range(GROUPS))), strict=True)
    table(dest / 't28-live-forecasts.tsv', FORECASTS, [r for group in rows for r in group])
    table(dest / 't28-live-selected.tsv', SELECTED, [r for group in selected for r in group])
