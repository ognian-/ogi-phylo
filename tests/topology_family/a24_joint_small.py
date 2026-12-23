"""Check the transfer inequality and aggregation against small populations."""
from collections import Counter
from random import Random

from a19_d2_small import all_trees, literal
from a23_joint_small import reject
from a24_joint_cover import solve, verify, vectors, cost
from a24_joint_exchange import residual, replace, check
from a24_joint_report import exchange, verify_exchange, bands


def exercise():
    # One mixed cherry, opposite colors inside, four exterior anchors and two
    # free terminals. Both orientations of the cherry must be supported.
    slots = [1 << i for i in range(8)]
    masks = [1, 2, 1, 1, 2, 2, 3, 3]
    options = residual(slots, masks, 3)
    check(options == residual(slots, masks, 252), 'orientation mismatch')
    check(len(options) == 8, 'incomplete residual')
    row = dict(parts=[(127, slots[:-1])], events=[(127, [(3, 1)])],
               probes=[[1, masks, [3]], [2, masks, []]])
    stages = [dict(mark=(127, 12, 48), remove=[])]
    new = replace(row, stages, [(1, 2)])
    check(set(new['probes'][0][-1]) == options, 'missing compensation')
    reject('double debit', lambda: replace(row, stages, [(1, 2), (1, 2)]))
    reject('no mixed path', lambda: residual(slots, masks, 12))
    reject('invalid transfer', lambda: replace(row, stages, [(2, 1)]))
    totals = Counter()
    for tree in all_trees(127, set()):
        cuts = set()
        score, state, root = literal((tree, 7), 13, 50, cuts)
        trigger, compensation = int(3 in cuts), int(bool(cuts & options))
        if trigger:
            check(score >= 3-compensation, 'conditional undercharge')
        # The second site starts with a two-change charge. When no
        # trigger fires the replacement only makes the test more lenient.
        check(max(2, score) >= 2+trigger-compensation, 'unconditional undercharge')
        totals[trigger, compensation] += 1
    check(len(totals) == 4 and sum(totals.values()) == 10395, 'empty control')
    print('verified 10395 named trees and all four outcomes', sorted(totals.items()))


def pricing():
    rng = Random(247)
    domain = vectors(5)
    for trial in range(8):
        tables = {(k, name, 3): Counter() for k in (0, 1, 2)
                  for name in ('12', '124', '34', '67', '347')}
        bins = {(k, '12', 3): Counter() for k in (0, 1, 2)}
        old, truth = [0]*4, [0]*4
        for q in domain:
            s = rng.randrange(4)
            count = rng.randint(1, 100)
            moved = [s, s+rng.randint(-1, 1), s+rng.randint(-2, 2)]
            old[s] += count
            if min(moved) >= sum(q):
                truth[s] += count
            for key, raw in tables.items():
                k, name, cap = key
                p = cost(q, name)
                if p <= cap:
                    raw[moved[k]+4, p] += count
                    if name == '12':
                        bins[key][moved[k]+4, 2, 2, p] += count
        for s in range(4):
            answer = solve(tables, 4, s, old[s])
            verify(tables, 4, s, old[s], answer)
            check(answer[0] >= truth[s], 'undercover')
        banks = {k: [(h, raw) for (a, _, h), raw in tables.items() if a == k] for k in (1, 2)}
        result = exchange(old, banks, 4)
        verify_exchange(old, banks, 4, result)
        check(sum(truth) <= result[0], 'exchange undercounts')
        reject('wrong objective', lambda: verify_exchange(old, banks, 4, (result[0]+1, result[1])))
        limit = bands(old, bins, 4, 4, 0, dict(prefix=[], bands=[]))
        check(sum(truth) <= limit, 'bad price partition')
    print('verified eight price populations with', len(domain), 'vectors each and eleven rejections')


if __name__ == '__main__':
    exercise()
    pricing()
