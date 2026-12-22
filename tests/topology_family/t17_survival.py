"""Descriptive donor turnover, after all forecasts and horizon labels are sealed."""

from argparse import ArgumentParser
from collections import defaultdict
from pathlib import Path
from statistics import fmean

from a15_temporal import rows
from campaign import table
from optimal import check


def audit(out):
    labels = defaultdict(dict)
    for r in rows(out/"subsets.tsv"):
        labels[int(r["group"]), int(r["target"])][int(r["mask"])] = int(r["score"])
    good = {}
    groups = defaultdict(list)
    for (g, t), panel in sorted(labels.items()):
        check(set(panel) == set(range(1, 64)) and min(panel.values()) == panel[63], "incomplete panel")
        groups[g].append(t)
        good[g, t] = {m for m, v in panel.items() if v == panel[63]}
    turnover = []
    for g, times in groups.items():
        survivors = set(range(1, 64))
        previous = set()
        for t in times:
            now = good[g, t]
            survivors &= now
            for k in range(1, 7):
                panel = {s for s in now if s.bit_count() == k}
                old = {s for s in previous if s.bit_count() == k}
                turnover.append([g, t, k, len(panel), len(old & panel), len(old-panel),
                                 len(panel-old), len(panel & survivors), min(map(int.bit_count, survivors))])
            previous = now
    table(out/"turnover.tsv", "group target budget winning retained lost acquired cumulative minimum", turnover)

    # Given an archive of optimistic (unpaid) choices ranked using the
    # frozen prefix, how far down the ranking is the first winning set?
    counts = defaultdict(list)
    for r in rows(out/"forecasts.tsv"):
        g, t, k = (int(r[a]) for a in ("group", "step", "budget"))
        target = min(t+12, max(groups[g]))
        winners = good[g, target]
        order = list(map(int, r["ranking"].split(",")))
        active = [s for s in order if s in winners]
        if not active or len(active) == len(order):
            continue
        first = order.index(active[0])+1
        # The ranking is the exact order including deterministic tie breaks.
        pos = {p: i for i, p in enumerate(order)}
        auc = fmean(pos[s] < pos[u] for s in active for u in order if u not in winners)
        counts[k, r["arm"]].append((first, auc))
    table(out/"ranks.tsv", "budget arm informative first_hit second_hit fourth_hit mean_first ordered_auc",
          ([k, arm, len(data), *(sum(p <= i for p, _ in data) for i in (1, 2, 4)),
            round(fmean(p for p, _ in data), 6), round(fmean(a for _, a in data), 6)]
           for (k, arm), data in counts.items()))


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("out", type=Path)
    audit(cli.parse_args().out)
