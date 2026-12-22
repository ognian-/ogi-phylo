#!/usr/bin/env python3
"""Literal binary trees with two nested credit explanations and repeated marks."""
from collections import Counter
from itertools import permutations

from a19_d2_small import all_trees, literal
from a20_d2 import check, schedules, geometry
from a20_d2_direct import direct
from a20_d2_once import transfers as once_transfers


def main():
    n = 7
    full = (1 << n)-1
    all_slots = 2*full+1
    # The first mark can use either of two nested cuts. Its fourth
    # terminal is indifferent. The third mark represents two sites.
    marks = [(7, all_slots ^ 15, [7, 15]), (60, all_slots ^ 60, [60]),
             (67, all_slots ^ 67, [67]), (3, all_slots ^ 3, [3]), (31, 96, [31, 96])]
    groups = [[1], [2], [3, 4], [5], [6]]
    sizes = [len(g) for g in groups]
    base = 2
    probes = [(s, 0, mark[2]) for group, mark in zip(groups, marks) for s in group]
    weights = Counter(x for s, m, cuts in probes for x in cuts)
    row = dict(parts=[(full, [1 << j for j in range(n)])], factor=1,
               target=base, events=[(full, list(weights.items()))], probes=probes)
    stages = [dict(remove=g, mark=[full, l, r], row=[1, j, g[0], base])
              for j, (g, (l, r, _)) in enumerate(zip(groups[:3], marks), 1)]
    stages.append(dict(remove=[], mark=[0, 0, 0]))
    check(geometry(row, stages) == 5, "wrong incidence count")
    altered = [dict(stages[0], mark=[full, 23, all_slots ^ 23]), *stages[1:]]
    try:
        geometry(row, altered)
    except AssertionError as error:
        check(str(error) == "charged cut does not separate colors", "unexpected rejection")
    else:
        raise AssertionError("accepted a nonseparating cut")
    transfers = {}
    modes = {q: {} for q in ("once", "sites", "absent")}
    for order in permutations(range(1, 4)):
        for mask, j, t, *data in direct(row, stages, order):
            key = mask, j, t
            check(transfers.setdefault(key, tuple(data)) == tuple(data), "different same-prefix totals")
        for mode, totals in modes.items():
            for mask, j, t, *data in once_transfers(row, stages, order, mode):
                key = mask, j, t
                check(totals.setdefault(key, tuple(data)) == tuple(data), "different prefix totals")
    observed = {k: Counter() for k in transfers}
    distinct = {q: {k: Counter() for k in transfers} for q in modes}
    count = passed = overlap = 0
    for tree in all_trees(full, set()):
        count += 1
        cuts = set()
        scores = []
        for l, r, opts in marks:
            cost, state, _ = literal(tree, l, r, cuts)
            ext = 1 if l >> n else 2 if r >> n else 3
            scores.append(cost+(not state & ext))
            check(not cuts.intersection(opts) or scores[-1] == 1, "charged cut outside singleton bin")
        passed += sum(m*s for m, s in zip(sizes, scores)) <= 2*sum(sizes)-base
        overlap += 7 in cuts and 15 in cuts
        credit = [m*len(cuts.intersection(opts)) for m, (l, r, opts) in zip(sizes, marks)]
        for mask in range(8):
            paid = sum(v for i, v in enumerate(credit) if not mask >> i & 1)
            eligible = all(s >= 2 or not mask >> i & 1 for i, s in enumerate(scores))
            exact = sum(sizes[i] for i, v in enumerate(credit) if v and not mask >> i & 1)
            limit = base+2*sum(v for i, v in enumerate(sizes) if mask >> i & 1)
            for j in range(1, 4) if mask < 7 else (0,):
                if j and mask >> (j-1) & 1:
                    continue
                score = scores[j-1] if j else 0
                need = sizes[j-1] if score == 3 else 0
                if score <= 3:
                    for t in range(base, min(limit, paid-need)+1):
                        observed[mask, j, t][score] += 1
                        if eligible:
                            distinct["absent"][mask, j, t][score] += 1
                        if t+need <= exact:
                            distinct["sites"][mask, j, t][score] += 1
                            if eligible:
                                distinct["once"][mask, j, t][score] += 1
    check(all(tuple(obs[k] for k in range(4)) == transfers[key] for key, obs in observed.items()),
          "literal transfer disagreement")
    for mode, totals in modes.items():
        check(all(tuple(obs[k] for k in range(4)) == totals[key] for key, obs in distinct[mode].items()),
              "literal transfer disagreement for "+mode)
    plans = list(schedules(stages, transfers))
    once_plans = list(schedules(stages, modes["once"]))
    check(passed <= min(once_plans)[0] < min(plans)[0], "no one-credit improvement")
    check(0 < passed <= min(plans)[0] < max(plans)[0] and overlap, "invalid containment")
    print("verified", count, "trees,", overlap, "with nested explanations,", len(transfers), "transfers,",
          len(plans), "policies,", passed, "true qualifying trees, best", *min(plans))
    print("rejected nonseparating credit, best after one-credit restriction", *min(once_plans))


if __name__ == "__main__":
    main()
