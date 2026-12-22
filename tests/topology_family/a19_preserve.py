"""Combine independent refinements only at common fixed47 parent addresses."""
import argparse
from collections import defaultdict
from pathlib import Path

from a19_binary import independent
from a19_repack import ARCHIVES, check, table
from a19_repack_branch import Queue, ledger
from a19_repack_rows import Bank


def summarize(run, name, data):
    groups = defaultdict(list)
    for k, v in data.items():
        groups[k[0]].append(v)
    summary = sorted(((i, len(v), max(x[3] for x in v), sum(x[2] for x in v))
                      for i, v in groups.items()), key=lambda x: (-x[-1], x[0]))
    table(run / name, "box pieces max_cells mass", summary)


def coarsen(run, source):
    plans = {a: ledger(source, a) for a in ("direct", "product")}
    keys = sorted({k[:2] for p in plans.values() for k in p})
    summary = []
    outgoing = {}
    for key in keys:
        stats = []
        for arm, plan in plans.items():
            items = {k: v for k, v in plan.items() if k[:2] == key}
            mass = sum(v[2] for v in items.values())
            peak = max((v[3] for v in items.values()), default=0)
            stats.append((mass, peak, len(items), arm, items))
        best = min(stats)
        outgoing.update(best[-1])
        summary.append((*key, stats[0][0], stats[1][0], best[3], *best[:3]))
    table(run / "d10-choice.tsv", "box piece direct product selected mass max_cells pieces", summary)
    return outgoing


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument("--data", type=Path, default=ARCHIVES)
    parser.add_argument("--verify", action="store_true")
    args = parser.parse_args()
    base = args.out
    run = base / "preserve"
    bank = Bank(args.data)
    if args.verify:
        fit = None
    else:
        from a19_repack_fit import Fit
        fit = Fit(bank, "trees")
        run.mkdir()
    current = coarsen(run, base / "follow")
    stats = []
    for wave in range(5, 8):
        updated, summary = Queue(bank, run, fit, wave).process(current, 48)
        if args.verify:
            for addr, (must, ban, mass, cells) in updated.items():
                if addr not in current:
                    check(independent(bank.proof.n, must, ban) == mass, "wave child count")
        current = updated
        stats.append(summary)
    if args.verify:
        table(run / "d10-preserve.tsv", "wave incoming visits marginals full prefix trim first strict "
              "pivots outgoing fraction_prev max_cells mass", stats)
        summarize(run, "d10-frontier.tsv", current)


if __name__ == "__main__":
    main()
