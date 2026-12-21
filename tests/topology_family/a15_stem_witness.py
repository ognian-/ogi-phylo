"""Exhibit legal named d6 interiors separating every unequal pooled price pair."""

from argparse import ArgumentParser
from collections import defaultdict
import csv
from itertools import combinations
from pathlib import Path
from random import Random

from a13_disjunction import rows
from a13_response_junction import Fitch
from a15_marked import bits
from boxes import constraints
from campaign import table
from independent import hierarchy
from optimal import check
from strassen_regions import inputs


def regions(prior):
    live = defaultdict(list)
    for row in rows(prior / "regional.tsv"):
        if row["status"] == "keep":
            live[row["entry"]].append((int(row["chart"]), int(row["node"])))
    calls = iter(rows(prior / "regional-inputs.tsv"))
    selected = {}
    for row in rows(prior / "regions.tsv"):
        box = int(row["box"])
        for region in row["regions"].split(","):
            entry = next(calls)["entry"]
            if box in (3, 6):
                selected.setdefault(box, {})[int(region, 16)] = live[entry]
    charts = {c for panel in selected.values() for opts in panel.values() for c, _ in opts}
    children = {}
    with (prior / "regional-rules.tsv").open() as stream:
        for row in csv.DictReader(stream, delimiter="\t"):
            chart = int(row["chart"])
            if chart in charts:
                split = row["splits"].partition(",")[0]
                children[chart, int(row["node"])] = (int(row["mask"], 16) if split == "-" else
                                                      tuple(map(int, split.split("/"))))
    return selected, children


def example(rng, parts, local, rules, cut, column):
    named = set()

    def visit(m):
        if m.bit_count() == 1:
            return
        if m in local:
            tips = list(bits(m))
            chart, node = rng.choice(local[m])

            def expand(k):
                pair = rules[chart, k]
                if isinstance(pair, int):
                    return tips[pair.bit_length() - 1]
                x, y = map(expand, pair)
                check(not x & y, "overlap")
                named.add(x | y)
                return x | y

            check(expand(node) == m, "wrong local clade")
            return
        work = parts[m].copy()
        for child in work:
            visit(child)
        # A rare colour is easily erased in an average resolution. Finish
        # a comb with its carriers to make that colour visible at the stem.
        if column and m == cut:
            rng.shuffle(work)
            work.sort(key=lambda t: min(column.count(column[i.bit_length()]) for i in bits(t)))
        while len(work) > 1:
            x = work.pop(-1 if column else rng.randrange(len(work)))
            y = work.pop(-1 if column else rng.randrange(len(work)))
            work.append(x | y)
            named.add(x | y)

    visit(cut)
    return named


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("data", type=Path)
    parser.add_argument("prior", type=Path)
    parser.add_argument("run", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    n, cols, boxes, _, cut = inputs(args.data / "larch3-r21.e5SIe8JE",
                                   args.data / "larch3-A13-B13.Qmik1IPg/run/all")
    fitch = Fitch(cols)
    full = (1 << n) - 1
    result = []
    cases, rules = regions(args.prior / "reroot")
    local = cases[3]
    must, ban = ({m for m in g if m & cut == m} for g in constraints(boxes[3], n))
    parts = hierarchy(n, sorted(must | {full}))
    unequal = set()
    keys = {}
    for mode in ("palette", "reroot"):
        prior = args.prior / mode
        panel, grammar = regions(prior) if mode == "palette" else (cases, rules)
        check(grammar == rules, "different local grammar")
        for r in rows(prior / "pool.tsv"):
            i = int(r["class"])
            if i:
                value = int(r["price"]), int(r["joint_masks"], 16)
                check(keys.setdefault(i, value) == value, "changed price")
        receipts = rows(args.run / mode / "stem-prices.tsv")
        for box in (3, 6):
            conditions = [{m for m in g if m & cut == m} for g in constraints(boxes[box], n)]
            check(conditions == [must, ban], "different interior constraints")
            check(panel[box].keys() == local.keys() and
                  all(set(local[m]) <= set(opts) for m, opts in panel[box].items()), "unavailable regional rule")
            pairs = {(int(r["left"]), int(r["right"])) for r in receipts
                     if int(r["box"]) == box and r["decision"] == "separate"}
            check(len(pairs) == 149 and (not unequal or pairs == unequal), "wrong target")
            unequal = pairs

    check(sorted(keys) == list(range(1, 19)), "incomplete pool")
    sites = {pair: {s for s in range(len(cols))
                    if (keys[pair[0]][1] ^ keys[pair[1]][1]) >> (4 * s) & 15} for pair in unequal}
    check(all(fitch.empty(m) == fitch.empty(keys[1][1]) for _, m in keys.values()), "different stored sites")
    rng = Random(1503)
    samples = {}
    remaining = unequal.copy()
    for trial in range(512):
        targets = sorted(set.union(*(sites[pair] for pair in remaining or unequal)))
        column = cols[-1 - targets[trial % len(targets)]] if targets and trial % 8 else None
        named = example(rng, parts, local, rules, cut, column)
        if named & ban:
            continue
        check(must <= named and len(named) == 94 and cut in named, "incomplete named witness")
        # Reconstruct the binary hierarchy from its clades alone.
        states = fitch.leaves.copy()
        for m, children in hierarchy(n, sorted(named | {full})).items():
            if m != full:
                x, y = children
                states[m], _ = fitch.join(states[x], states[y])
        # Drop unstored coordinates common to every class.
        state = states[cut]
        costs = {i: p + fitch.empty(exterior & state).bit_count() - fitch.empty(exterior).bit_count()
                 for i, (p, exterior) in keys.items()}
        different = frozenset((i, j) for i, j in combinations(sorted(keys), 2) if costs[i] != costs[j])
        check(different <= unequal, "separated a proved equality")
        samples.setdefault(different, (trial, costs, named))
        remaining -= different
    check(not remaining, remaining)

    # Exact set cover over the distinct observed separation patterns only.
    cover = {frozenset(): ()}
    for pattern in samples:
        for covered, picked in list(cover.items()):
            union = covered | pattern
            if union not in cover or len(cover[union]) > len(picked) + 1:
                cover[union] = picked + (pattern,)
    remaining = unequal.copy()
    for pattern in cover[frozenset(unequal)]:
        trial, costs, named = samples[pattern]
        result.append((trial, len(remaining & pattern), ",".join(str(costs[k]) for k in sorted(keys)),
                       ",".join(f"{m:x}" for m in sorted(named))))
        remaining -= pattern
    check(not remaining, remaining)
    print(len(samples), "distinct separation patterns,", len(result), "shared witnesses")
    table(args.out, "trial new prices_by_class interior_clades", result)


if __name__ == "__main__":
    main()
