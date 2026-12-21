"""Audit mixed contrasts. Charge all additional complete-parse replays.

Sample one neutral cube per start where all pair faces commute but at least
one is nonadditive. Compare the three-way residual only on a common endpoint.
"""

from argparse import ArgumentParser
from collections import Counter, defaultdict
from itertools import combinations, permutations
from pathlib import Path

from a15_founder import Experiment, check, parse, proper, table, tags
from a15_founder_native import read


def main(source, out, publish):
    e = Experiment(source)
    clades = {r["start"]: parse(r["clades"]) for r in read(out / "starts.tsv")}
    cases = defaultdict(dict)
    for row in read(out / "orders.tsv"):
        i, j = int(row["a"]), int(row["b"])
        if j < 18 and row["key"]:
            cases[row["start"]][i, j] = row
    examples = []
    audit = defaultdict(set)
    counts = Counter()
    for name, rows in cases.items():
        faces = {}
        for (i, j), row in rows.items():
            if (j, i) in rows and row["key"] == rows[j, i]["key"]:
                faces[i, j] = int(row["after_ab"])
        score = int(next(iter(rows.values()))["score"])
        single = {i: int(r["after_a"]) for (i, j), r in rows.items()}
        selected = False
        for axes in combinations(range(18), 3):
            pairs = list(combinations(axes, 2))
            if not all(pair in faces for pair in pairs):
                continue
            counts["pair_faces_agree"] += 1
            tails = {rows[i, j]["prices"].split(",")[k] for i, j, k in permutations(axes)}
            if "-" in tails or len(tails) != 1:
                continue
            counts["price_agreement"] += 1
            value = int(next(iter(tails)))
            third = value - sum(faces[x] for x in pairs) + sum(single[i] for i in axes) - score
            if third:
                counts["candidate_nonzero_third"] += 1
            if selected or not (all(single[i] == score for i in axes) and any(faces[x] != score for x in pairs)):
                continue
            base = e.read(clades[name])
            actions = {i: (int(r["cut_a"], 16), int(r["graft_a"], 16)) for (i, _), r in rows.items()}
            ends = set()
            for order in permutations(axes):
                tree = base
                for d, i in enumerate(order):
                    tree = e.move(tree, actions[i])
                    expected = [single[i], faces[order[:2]], value][d]
                    check(tree is not None and e.score(tree) == expected, "noncoherent bundle")
                    audit[expected].add(proper(tree))
                ends.add(proper(tree))
            check(len(ends) == 1, "different triple endpoints")
            end, = ends
            check(all((actions[i][0] | actions[i][1]) in end for i in axes), "missing requested split")
            examples.append([name, *axes, score, *[faces[x] for x in pairs], value, third,
                             tags(clades[name] - end), tags(end - clades[name])])
            selected = True
    e.verify(audit)
    table(publish / "d10-founder-bundles.tsv", "start i j k baseline ij ik jk ijk third removed added", examples)
    table(out / "bundle-cost.tsv", "metric count", sorted((counts + e.work).items()))


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("source", type=Path)
    p.add_argument("out", type=Path)
    p.add_argument("publish", type=Path)
    args = p.parse_args()
    main(args.source, args.out, args.publish)
