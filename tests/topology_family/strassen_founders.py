#!/usr/bin/env python3
"""Reprice d10 founders, locate displayed clades and count a seven-tree recombination grammar.

Run python3 -B tests/topology_family/strassen_founders.py [RESULTS_ROOT] > founders.tsv.
This retrospective uses the archived A4, A13 and ATG horizons experiments, with no search.
"""

import argparse
import csv
import json
from collections import Counter, defaultdict
from fractions import Fraction
from hashlib import sha256
from itertools import combinations, product
from pathlib import Path
from statistics import median

from boxes import constraints
from independent import dataset, sankoff
from optimal import check
from resumed import checked_digest, terminals
from signals import measurements

ROOT = Path(__file__).resolve().parents[2]
PUB = ROOT / "publication"
SIGNAL_PIN = "a97aeebfa40a29a75dd3347d2170419f3408acfa7aef93fd8e8658db2a7746b1"


def emit(panel, sample, **metrics):
    for metric, value in metrics.items():
        print(panel, sample, metric, value, sep="\t")


def starts(search, measure):
    rows = defaultdict(list)
    with (PUB / "A4-B4/optimize.tsv").open() as source:
        for r in csv.DictReader(source, delimiter="\t"):
            base = search / r["case"] / r["seed"] / r["mode"] / "search"
            before = measure(base / "source.pb", r["start_sha256"])
            after = measure(base / "witness.pb", r["witness_sha256"])
            for phase, observed in (("before", before), ("after", after)):
                check(observed[:2] == (int(r[phase]), int(r[phase + "_ua"])), "A4 score or UA")
            group = "control" if r["mode"] in ("natural", "original") else "released"
            box = "42" if before[2] == 42 else "other"
            for key in ("all", r["case"], f"{r['case']}-{group}-{box}"):
                rows[key].append((r["start_sha256"], before[0], after[0], after[2]))
    for key, cases in sorted(rows.items()):
        emit("A4", key, starts=len(cases), unique_bytes=len({s for s, *_ in cases}),
             start629=sum(p == 629 for _, p, _, _ in cases), finish629=sum(q == 629 for _, _, q, _ in cases),
             finish42=sum(b == 42 for *_, b in cases),
             finish629_in42=sum(q == 629 and b == 42 for _, _, q, b in cases))


def anchors(folder, measure):
    raw = (folder / "anchors.json").read_bytes()
    entries = json.loads(raw)
    paths = [(folder / "refined" / r["name"] / "paid.json").read_bytes() for r in entries]
    check(sha256(raw + b"".join(paths)).hexdigest() == SIGNAL_PIN, "changed anchor or path ledger")
    points, winners = [], []
    for entry, path in zip(entries, paths, strict=True):
        name = entry["name"]
        rows = json.loads(path)
        current = measure(folder / (name + ".pb"), rows[0]["input"])
        start = current[0]
        points.append(current)
        for i, step in enumerate(rows):
            check(step["step"] == i and step["name"] == name and step["before"] == current[0]
                  and (not i or step["input"] == rows[i - 1]["witness"]), "broken TBR trajectory")
            current = measure(folder / "refined" / name / f"{i:02d}" / "witness.pb", step["witness"])
            check(current[0] == step["best"], "TBR score")
            points.append(current)
        score, _, _, tree, costs = current
        check(rows[-1]["witness"] == entry["sha256"] and score == entry["score"]
              and costs == tuple(entry["absolute"]), "changed endpoint")
        if score == 629:
            winners.append(tree)
        emit("TBR", name, start=start, scans=len(rows), end=score)
    emit("TBR", "paths", observations=len(points), in42=sum(p[2] == 42 for p in points),
         trees=len({p[3] for p in points}), vectors=len({p[4] for p in points}),
         min_score=min(p[0] for p in points), max_score=max(p[0] for p in points))
    check(len(set(winners)) == len(winners) == 7, "unexpected anchor set")
    return winners


def signatures(trees):
    """Keep distinct incidence columns. A set bit names an endpoint in the printed order."""
    union, common = frozenset.union(*trees), frozenset.intersection(*trees)
    gaps = [len(a - b) for a, b in combinations(trees, 2)]
    columns = {}
    for c in sorted(union - common, key=lambda x: (x.bit_count(), x)):
        columns.setdefault(sum(1 << i for i, t in enumerate(trees) if c in t), c)
    holes = [(a, b, c) for a, b, c in combinations(sorted(columns), 3)
             if a & b and b & c and a & c and not a & b & c]
    triple = holes[0]
    emit("TBR", "score629", union=len(union), common=len(common), min_lost=min(gaps),
         median_lost=median(gaps), max_lost=max(gaps), signatures=len(columns),
         missing_triples=len(holes), supports=",".join(map(str, triple)),
         clades=",".join(hex(columns[i]) for i in triple))
    return {columns[i] for i in triple}


def productions(trees, n):
    """Recover unordered immediate splits, identifying only equal named clades."""
    full = (1 << n) - 1
    rules = defaultdict(set)
    for tree in trees:
        check(len(tree) == n - 2, "expected a resolved anchor")
        front = {1 << i: 1 << i for i in range(n)}
        for c in sorted(tree | {full}):
            a = front.pop(c & -c)
            b = c ^ a
            check(b and (a | b) == c, "invalid first child")
            check(front.pop(b & -b, 0) == b, "invalid second child")
            rules[c].add((a, b))
            front[c & -c] = c
    return rules


def chart(rules, columns, n, require):
    """Exact (root masks, internal cost) histogram with one Sankoff witness per state."""
    full = (1 << n) - 1
    ref = bytes(col[0] for col in columns)
    inside = {1 << i: {(bytes(col[i + 1] for col in columns), 0): (1, ())} for i in range(n)}
    count = {1 << i: 1 for i in range(n)}
    joins = 0
    for c in sorted(rules):
        states = inside[c] = {}
        count[c] = 0
        for a, b in sorted(rules[c]):
            if any(r != c and r & c == r and r & a != r and r & b != r for r in require):
                continue
            count[c] += count[a] * count[b]
            for ((x, u), (p, tx)), ((y, v), (q, ty)) in product(inside[a].items(), inside[b].items()):
                joins += 1
                overlap = bytes(i & j for i, j in zip(x, y))
                root = bytes(h or i | j for h, i, j in zip(overlap, x, y))
                key = root, u + v + overlap.count(0)
                total, sample = states.get(key, (0, ()))
                states[key] = total + p * q, sample or (tx + ty + (c,))
        check(sum(m for m, _ in states.values()) == count[c], "profile and structural counts differ")
    scores = Counter()
    for (profile, internal), (m, sample) in inside[full].items():
        score = internal + sum(not (x & y) for x, y in zip(profile, ref))
        sankoff(n, columns, require, [sample], score)
        scores[score] += m
    return scores, joins


def main(root):
    plan = root / "larch3-A13-B13.Qmik1IPg/run/broad/target-d10"
    search = root / "larch3-A4-B4.VoyOAP9S/run/search"
    checked_digest(plan, ("RESULT.json", "hierarchy.tsv", "disjoint.json", "boxes.tsv", "visits.tsv",
                   "trials.tsv"), PUB / "benchmark-a13-b13.sha256", "broad/target-d10")
    names, columns, _, upper, identity = dataset(search / "warm/original/search/source.pb", plan)
    ranks = {name.encode(): i for i, name in enumerate(names)}
    n = len(names)
    boxes = {i: constraints(row, n) for i, row in terminals(plan).items()}
    check(len(boxes) == 134 and upper == 629, "wrong d10 premise")
    cache = {}

    def measure(path, key):
        check(sha256(path.read_bytes()).hexdigest() == key, f"digest mismatch at {path}")
        if key not in cache:
            score, ua, present, costs = measurements(path, ranks, identity, columns)
            matches = [i for i, (need, ban) in boxes.items() if need <= present and not ban & present]
            check(len(matches) <= 1, "overlapping boxes")
            proper = frozenset(c for c in present if 1 < c.bit_count() < n)
            cache[key] = score, ua, next(iter(matches), None), proper, tuple(costs[1:])
        return cache[key]

    print("panel", "sample", "metric", "value", sep="\t")
    starts(search, measure)
    trees = anchors(root / "atg-horizons.MyeWrJQf/signal", measure)
    triple = signatures(trees)
    required, banned = boxes[42]
    emit("TBR", "box42", tips=n, required=len(required), forbidden=len(banned))
    check(all(required <= t and not banned & t for t in trees), "anchor outside box 42")
    rules = productions(trees, n)
    emit("grammar", "rules", parents=len(rules), splits=sum(map(len, rules.values())))
    histograms = {}
    for key, extra in (("all", set()), ("triple", triple)):
        scores, joins = chart(rules, columns, n, extra)
        histograms[key] = scores
        emit("grammar", key, joins=joins, trees=sum(scores.values()), best=min(scores))
        for score, value in sorted(scores.items()):
            emit("grammar", key, **{f"score{score}": value})
    for score, total in sorted(histograms["all"].items()):
        emit("grammar", "triple_share", **{f"score{score}": Fraction(histograms["triple"][score], total)})


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("results", nargs="?", type=Path, default=ROOT.parent / "ogi-phylo-results")
    main(parser.parse_args().results)
