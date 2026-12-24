"""Prospective decision, independent of all T30 physical results."""
from random import Random

from a15_founder import check
from t19_replan import literal_tree
from t24_predict import distribution
from t28_live_open import Surface, flags_for, words

LANES = REPLICATES = 2
SOURCES = ('t30_live_protocol.txt', 't30_forecast.py', 't28_live_open.py',
           't24_predict.py', 't19_replan.py', 'a15_founder.py')
CAP = (4000000, 3000000, 64000000)


def openings(e, menu, bank):
    flags = flags_for(menu, bank)
    s = Surface(e, menu, bank, flags, 4)
    first = s.fix()
    best = s.value(first)
    pair = sorted(x for x in s.useful if x.bit_count() == first.bit_count()
                  and s.value(x) == best)[:2]
    check(pair[0] == first, 'inconsistent mask order')
    return s, pair


def sample(e, g, lane, rep, step, menu, expected):
    p, n, build, fee = distribution(e, menu)
    check((p, n) == expected, 'sampling chart changed')
    rank = Random(f'T30/live/{g}/{lane}/{rep}/{step}').randrange(n)
    t = build(rank)
    check(e.score(t) == p and literal_tree(t) <= menu, 'source outside current winners')
    fee += e.n*len(e.columns)+(2*e.n-1)*words(e)
    return t, rank, fee


def screen(e, g, lane, rep, menu, surface, pair):
    predictions = []
    for x in pair:
        purchase = surface.decode(x)
        t, j, fee = sample(e, g, lane, rep, 1, menu | purchase, surface.value(x))
        released = surface.mask(purchase & literal_tree(t))
        # Test the parent mask and both daughter masks for each paid rule.
        predictions.append(dict(source=t.key.hex(), rank=j, sample=fee,
                                used=format(released, 'x'), released=released.bit_count(),
                                probes=3*words(e)*len(purchase)))
    check(len({q['rank'] for q in predictions}) == 1, 'unpaired rank')
    return predictions


def choose(predictions):
    check(1 <= len(predictions) <= 2, 'expected at most two offers')
    return max(range(len(predictions)), key=lambda j: int(predictions[j]['released']))


def fees(predictions, reuse):
    """Deployment surcharge at installation and credit at the first grant."""
    if len(predictions) == 1:
        return 0, 0, 0
    draws = sum(int(q['sample']) for q in predictions)
    probes = 1+sum(int(q['probes']) for q in predictions)
    credit = int(predictions[choose(predictions)]['sample']) if reuse else 0
    return draws, probes, credit
