"""Replay the d2 block campaign, its fresh prices, and full-tree placement trials.

python3 -B tests/topology_family/a14_blocks.py RESULTS_ROOT BLOCKS_DIR
Use a14_regions.py separately for the regional split DAG and all the strict rivals.
"""

import argparse
import csv
from collections import Counter, defaultdict
from functools import cache, reduce
from fractions import Fraction
from itertools import combinations
from pathlib import Path

from a13_response_junction import Fitch
from adaptive import premises, price
from best import literal
from grammar import PUBLICATION
from implications import family
from independent import hierarchy
from joint import read
from optimal import check
from pair_residual import count
from profiles import classify
from projections import Panel, records
from resumed import terminals
from strassen_d2 import chart, classes, exterior, inside, quantity
from wide import WidePricing, price_rows


def placements(folder, panel, box):
    need, ban, _ = box
    parts = panel.profile(need, ban).parts
    wide = max(parts, key=lambda x: len(parts[x]))
    units = parts[wide]
    _, _, _, _, _, sig = classify(parts, panel.columns)
    check(sig[units[40]] == sig[units[43]], "different source signatures")
    goals = list(records(PUBLICATION / "strassen/d2-responses.tsv"))
    actual = list(records(folder / "block-responses.tsv"))
    cut = int(actual[0]["cut"], 16)
    for row, expected in zip(actual, goals, strict=True):
        check(row.pop("box") == "107" and int(row.pop("cut"), 16) == cut, "wrong local experiment")
        if expected["scope"] == "box107":
            expected["scope"] = "hierarchy"
        check(row == expected, "different local response statistics")

    # Read a representative by following one named split from each state
    # of the published chart. The separate grammar test inspects every tie.
    local = [r for r in records(folder / "regional.tsv")
             if int(r["cut"], 16) == cut and r["mode"] == "hierarchy"]
    selected = {int(r["row"]): int(r["node"]) for r in local
                if r["entry"] == local[-1]["entry"] and r["status"] == "keep"}
    check(len(selected) == 7, "unexpected profile filter")
    f = Fitch(panel.columns)

    def join(x, y):
        m, delta = f.join(x[0], y[0])
        return m, x[1] + y[1] + delta, x[2] | y[2]

    tip = {m: (v, 0, m) for m, v in f.leaves.items()}
    ranks = [x for x in tip if x & cut]
    nodes = {}
    for r in records(folder / "regional-rules.tsv"):
        if r["chart"] != local[-1]["chart"]:
            continue
        mask = int(r["mask"], 16)
        absolute = sum(x for i, x in enumerate(ranks) if mask >> i & 1)
        if r["splits"] == "-":
            state = tip[absolute]
        else:
            a, b = map(int, r["splits"].split(",")[0].split("/"))
            state = join(nodes[a], nodes[b])
        check(state[2] == absolute and state[1] == int(r["score"]), "invalid local resolution")
        nodes[int(r["node"])] = state

    # Collapse fixed resolutions below the large junction. The exterior
    # to the cut is computed by rerooting a left comb through the reference.
    fixed = dict(tip)
    fixed[cut] = nodes[next(iter(selected.values()))]

    def merge(a, b):
        result = join(a, b)
        check(result[2] not in ban, "fixed comb hits ban")
        return result

    # Reconstruct the binary exterior with a hole at the target. For every
    # sibling encountered above it, orient the edge toward the hole.
    ancestors = []
    for c, children in parts.items():
        if c & cut == c:
            continue
        if c == wide:
            continue
        if c & wide == wide:
            i, = [j for j, x in enumerate(children) if x & wide == wide]
            if i:
                ancestors.append(reduce(merge, [fixed[x] for x in children[:i]]))
            ancestors.extend(fixed[x] for x in children[i+1:])
        else:
            fixed[c] = reduce(merge, [fixed[x] for x in children])
    incoming = reduce(join, reversed(ancestors), tip[0])
    rows = defaultdict(dict)
    bans = {}
    for r in records(folder / "block-placements.tsv"):
        check(r["box"] == "107" and int(r["cut"], 16) == cut, "foreign test placement")
        row = int(r["row"])
        x, y = int(r["first"]), int(r["second"])
        if r["kind"] == "ban":
            check((x, y) not in bans, "repeated separation test")
            bans[x, y] = (int(r["ban_hits"]), r["score"])
        else:
            check(r["kind"] == "context" and r["ban_hits"] == "0" and row not in rows[x, y],
                  "invalid placement")
            rows[x, y][row] = int(r["score"])
    check(set(bans) == {(40, 42), (43, 42)}, "missing ban distinction")
    for pair, (hits, score) in bans.items():
        first = [units[i] for i in pair]
        branch, encountered = fixed[first[0]], []
        for x in [first[1]] + [x for x in units if x not in first]:
            branch = join(branch, fixed[x])
            if branch[2] in ban:
                encountered.append(branch[2])
        check(hits == len(encountered) and score == ("-" if hits else str(join(branch, incoming)[1])),
              "incorrect separation score")
        check(encountered == ([] if pair[0] == 40 else [units[43] | units[42]]),
              "incorrect separating ban")
    comparisons = Counter()
    for x, y in combinations([i for i, child in enumerate(units) if child != cut], 2):
        neighbours = [units[x], units[y]]
        order = neighbours + [c for c in units if c not in neighbours and c != cut]
        prefix = cut
        for c in order:
            prefix |= c
            if prefix in ban:
                break
        else:
            exterior = reduce(join, (fixed[c] for c in reversed(order)), incoming)
            scores = {i: join(nodes[j], exterior)[1] for i, j in selected.items()}
            check(rows.pop((x, y)) == scores, "wrong full-tree scores")
            comparisons[tuple(i for i, v in scores.items() if v == min(scores.values()))] += 1
    check(not rows, "unexpected placement")
    print("Placement winners", {tuple(sorted(k)): v for k, v in comparisons.items()})


def audit(results, folder):
    csv.field_size_limit(1 << 28)
    prior = results / "larch3-A7-B7.0SleUZVm/run/plan-d2"
    source = results / "larch3-A13-B13.Qmik1IPg/run/plan-d2"
    archive = results / "larch3-r21.e5SIe8JE"
    _, columns, pricing, perfect, positive, candidates = premises(
        archive, prior, prior, "d2", False, WidePricing)
    panel = Panel(columns)
    roots = {i: family(panel.n, r) for i, r in terminals(source).items()}
    report = read(folder / "blocks.json")
    check(report["ceiling"] == 493 and report["local_focus"] in ("107", ""), "different experiment")
    for k in ("blocks", "boxes", "required"):
        path = folder / ("blocks.tsv" if k == "blocks" else "block-" + k + ".tsv")
        check(path.read_bytes() == (PUBLICATION / f"strassen/d2-{k}.tsv").read_bytes(),
              "different d2 experimental baseline")
    required = {int(r["mask"], 16) for r in records(folder / "block-required.tsv")}
    menu = {(int(r["site"]), int(r["states"])): int(r["mask"], 16) for r in records(source / "common.tsv")}
    upper = {int(r["box"]): int(r["upper"]) for r in records(folder / "block-boxes.tsv")
             if r["box"] != "total"}
    proofs = {}
    common = set.intersection(*(a for a, _, _ in roots.values()))
    parts = hierarchy(panel.n, sorted(common))
    cuts = {int(r["cut"], 16) for r in records(folder / "blocks.tsv")}

    @cache
    def filtered(cut, need, ban):
        cols = [c for c in columns if len({x for t, x in enumerate(c[1:]) if (cut >> t) & 1}) > 1]
        original = chart(panel.n, cols, cut, inside(cut, common), set())
        rows = chart(panel.n, cols, cut, need, ban)
        live = classes(original, [exterior(cut, parts, c) for c in cols])[-1]
        return quantity(rows, rows.keys() & live)

    priority = {tuple(map(int, t.split("/"))) for t in report["priority"].split(",") if t}
    expected = {(i, q) for q in priority for i, (a, b, m) in roots.items()
                if menu[q] not in a and count(panel.n, a, b | {menu[q]})}
    counterexamples = defaultdict(set)
    for r in records(folder / "block-counterexamples.tsv"):
        i = int(r["box"])
        q = int(r["site"]), int(r["states"])
        a, b, m = roots[i]
        key = menu[q]
        expected.remove((i, q))
        mass = count(panel.n, a, b | {key})
        test = Fraction(upper[i] * mass, m)
        # A question inside a required cut changes the local shape mix.
        # Everywhere else, the modified ban affects only the exterior.
        for cut in cuts:
            if upper[i] and key & cut == key:
                need, ban = inside(cut, a), inside(cut, b)
                test = Fraction(upper[i] * filtered(cut, need, ban | {key}), filtered(cut, need, ban))
        check(int(r["candidates"]) == mass and int(r["upper"]) == test, "wrong opposing count")
        if not int(r["excluded"]):
            counterexamples[q].add(i)
        if r["proof"] != "-":
            proofs[int(r["proof"])] = (r, a | required, b | {key})
        else:
            check(test == 0 and r["excluded"] == "1", "missing price")
    check(not expected, "missing opposing boxes")
    for q, ids in (((313, 1), {7, 126}), ((433, 4), {10, 52, 53}), ((908, 2), set())):
        if q in priority:
            check(counterexamples[q] == ids, "unexpected counterexamples")
    total = 0
    for r in records(folder / "block-repriced.tsv"):
        i = int(r["box"])
        a, b, _ = roots[i]
        proofs[int(r["proof"])] = (r, a | required, b)
        check(int(r["upper"]) == upper[i], "unexpected fresh exclusion")
        total += upper[i]
    check(len(proofs) == report["proofs"] and
          total == int(report["repriced_upper"]) == int(report["optimal_upper"]), "wrong proof ledger")
    stream = price_rows(folder / "block-prices.tsv")
    for i, raw in enumerate(stream, 1):
        r, a, b = proofs.pop(i)
        mode = int(r["mode"])
        check(mode in range(4) and literal(raw) == (int(r["numerator"]), int(r["denominator"])),
              "wrong selected fraction")
        pricing.condition(columns, hierarchy(panel.n, sorted(a)), b)
        pricing.pooled = pricing.pool if mode & 1 else None
        pricing.triangles = bool(mode & 2)
        check(price(iter([raw]), pricing, perfect, positive, candidates, a, b) ==
              int(r.get("excluded", r.get("rejected"))),
              "wrong repricing decision")
    check(not proofs, "unused prices")
    print("Checked regional baseline,", report["opposing"], "counterexamples and", i, "exact prices")
    if report["local_focus"]:
        placements(folder, panel, roots[107])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("results", type=Path)
    parser.add_argument("folder", type=Path)
    args = parser.parse_args()
    audit(args.results, args.folder)
