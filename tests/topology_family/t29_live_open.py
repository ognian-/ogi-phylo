"""Read only the sealed two-probe prefix, and sample an exact winning rank."""
from pathlib import Path
from random import Random

from a15_founder import Experiment, check, table
from a15_founder_native import read
from t18_policy import price
from t19_replan import literal_tree, merged
from t22_audit import physical
from t24_predict import distribution
from t28_live_open import words
import t29_founders as founders

HERE = Path(__file__).resolve().parent
TABLES = HERE.parents[1] / 'publication/A29-B29'
GROUPS = founders.GROUPS


def save(path, rows):
    fields = list(rows[0])
    check(all(list(row) == fields for row in rows), 'inconsistent table fields')
    table(path, ' '.join(fields), [list(row.values()) for row in rows])


def before(root, live, g):
    founders.select()
    folder = live.parent / 'temporal'
    e = Experiment(root)
    last = founders.timeline(e, folder, g)[-1]
    check(last['row']['stall'] == '1', 'incomplete gated prefix')
    _, history = founders.prefix(e, folder, g, 'shortcut')
    bank = merged(history[-2:])
    menu, held = last['menu'], last['held']
    branch = folder / f'branches-{g}'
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


def sample(e, g, step, menu, expected):
    p, n, build, fee = distribution(e, menu)
    check((p, n) == expected, 'sampling chart changed')
    rank = Random(f'T29/live/{g}/{step}').randrange(n)
    t = build(rank)
    check(e.score(t) == p and literal_tree(t) <= menu, 'source outside current winners')
    fee += e.n*len(e.columns)+(2*e.n-1)*words(e)
    return t, rank, fee
