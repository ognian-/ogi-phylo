"""Minimum donor sets in the common grammar, without counting ownership routes."""

from argparse import ArgumentParser
from collections import defaultdict
from itertools import product
from pathlib import Path

from a15_founder import Experiment, parse
from a15_founder_grammar import literal, chart, add
from a15_temporal import rows
from campaign import table
from optimal import check


def feasible(e, trees):
    # Bit S, for 0 <= S < 64, means that the entire derivation can use
    # only founders in S. Repeated ownership must never add another tree.
    owners = defaultdict(lambda: defaultdict(int))
    for k, tree in enumerate(trees):
        available = sum(1 << subset for subset in range(64) if subset & (1 << k))
        for c, split in tree.items():
            owners[c][split] |= available
    dp = {c: {x.profile: (0, (1 << 64)-1)} for c, x in e.tips.items()}
    for parent, alternatives in sorted(owners.items()):
        best = dp[parent] = {}
        for (a, b), cover in alternatives.items():
            for (p, (x, xs)), (q, (y, ys)) in product(dp[a].items(), dp[b].items()):
                r, delta = e.fitch.join(p, q)
                cost, support = x+y+delta, cover & xs & ys
                if r not in best or cost < best[r][0]:
                    best[r] = cost, support
                elif cost == best[r][0]:
                    best[r] = cost, best[r][1] | support
    roots = [(x + e.fitch.join(p, e.fitch.leaves[0])[1], bits) for p, (x, bits) in dp[e.full].items()]
    answer = min(v for v, _ in roots)
    valid = 0
    for v, bits in roots:
        if v == answer:
            valid |= bits
    return answer, {i for i in range(64) if valid & (1 << i)}


def run(e, held, out):
    series = defaultdict(list)
    for r in rows(held/"parent-history.tsv"):
        if r["phase"] == "tbr" and r["lineage"].endswith("-de-novo"):
            series[r["lineage"]].append(literal(e.read(parse(r["clades"]))))
    check(len(series) == 6, "wrong panel")
    all_sets, report = [], []
    for step in range(max(map(len, series.values()))):
        trees = [line[min(step, len(line)-1)] for _, line in sorted(series.items())]
        answer, valid = feasible(e, trees)
        values = {}
        for subset in range(1, 64):
            rules = defaultdict(set)
            for i, t in enumerate(trees):
                if subset & (1 << i):
                    for c, (a, b) in t.items():
                        add(rules, c, a, b)
            score, count, _, _, work, _ = chart(e, rules, limit=50000)
            check(score is not None and score >= answer and (score == answer) == (subset in valid),
                  "wrong donor truth table")
            values[subset] = score
            all_sets.append([step, subset, subset.bit_count(), score, count, work])
        minimal = sorted(s for s in valid if not any(t != s and t & s == t for t in valid))
        mandatory = [i for i in range(6) if all(s & (1 << i) for s in valid)]
        report.append([step, answer, min(map(int.bit_count, valid)), len(valid), len(minimal),
                       ",".join(map(str, minimal)), ",".join(str(32101+i) for i in mandatory) or "-",
                       *(min(s for k, s in values.items() if k.bit_count() == h) for h in range(1, 7))])
    table(out/"subsets.tsv", "step mask size score count joins", all_sets)
    table(out/"owners.tsv", "step best size covers minimal masks required one two three four five six", report)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for name in ("source", "held", "out"):
        cli.add_argument(name, type=Path)
    args = cli.parse_args()
    run(Experiment(args.source), args.held, args.out)
