"""Audit conditional covers, all forest weights and A15 d6 composition.

python3 -B tests/topology_family/a15_events.py A14_REPLAY EVENT_RUN OUT_DIR
Use a15_events_check.py to reconstruct pair and placement counts directly.
"""

from argparse import ArgumentParser
from collections import Counter
from functools import cache
from hashlib import sha256
from itertools import combinations
from pathlib import Path

from a6_report import ratio
from a13_cross import feasible
from a13_disjunction import rows
from boxes import constraints
from campaign import table
from joint import read
from optimal import check
from strassen_placement import read_cross
from strassen_regions import inputs

EDGES = tuple(combinations(range(1, 5), 2))


def forest(flags):
    # A forest on every nonempty vertex subset has fewer edges than vertices.
    for subset in range(1, 16):
        present = {i + 1 for i in range(4) if subset >> i & 1}
        if sum(1 for j, edge in enumerate(EDGES) if flags >> j & 1 and set(edge) <= present) >= len(present):
            return False
    return True


FORESTS = [f for f in range(64) if forest(f)]


def strict_price(data):
    a13 = data / "larch3-A13-B13.Qmik1IPg"
    n, cols, boxes, _, cut = inputs(data / "larch3-r21.e5SIe8JE", a13 / "run/all")
    sites, classes, _ = read_cross(a13 / "junction/final")
    tips = [1 << i for i in range(n) if cut >> i & 1]
    sig = [tuple(cols[s-1][t.bit_length()] for t in tips) for s in sites]
    rival_cost, rival = classes[3]
    disabled = {735: {1}, 891: {5}, 1170: {1, 9}, 1455: {1}}

    @cache
    def margin(b, c):
        need, _ = constraints(boxes[b], n)
        need = frozenset(x for x in need if x & cut == x)
        domains = feasible(n, cut, tips, need, sig)
        cost, target = classes[c]
        saving = sum(max(int(not m & y) - int(not m & x) for m in set(domain) - disabled.get(s, set()))
                     for s, x, y, domain in zip(sites, target, rival, domains, strict=True))
        return cost - rival_cost - saving

    return margin


def audit(old, path, output, mode, margin):
    source, current = old / mode, path / mode
    for name in ("events", "pool", "regions", "regional", "regional-inputs", "regional-rules", "replacements"):
        f = name + ".tsv"
        check(sha256((source / f).read_bytes()).digest() == sha256((current / f).read_bytes()).digest(),
              f"different A14 premise {f}")
    stages = rows(current / "uppers.tsv")
    check(stages[:15] == rows(source / "uppers.tsv") and stages[15]["method"] == "overlap_forest",
          "changed A14 baseline")
    events = {int(r["box"]): r for r in rows(current / "events.tsv")}
    mass = {int(r["box"]): int(r["cut_kept"]) for r in rows(current / "regions.tsv")}
    overlaps, labels, bins = {}, set(), Counter()
    for item in rows(current / "overlaps.tsv"):
        d = {k: int(v) for k, v in item.items()}
        b, c = d["box"], d["class"]
        check((b, c) not in overlaps and c in (9, 10), "duplicate or untested claim")
        labels.add(b)
        check(d["total"] == mass[b], "different interior")
        base = [int(events[b][s]) for s in ("735", "891", "1170", "1692")]
        check(base == [d[f"e{i}"] for i in range(1, 5)], "changed events")
        h = int(events[b]["H"]) if b in (4, 7) else 0
        check(d["previous"] == sum(base) - h and d["gap"] > 0, "missing strict price")
        check(d["gap"] == margin(b, c), "wrong conditional exclusion")
        check(0 <= d["e4w"] <= base[3] and d["before"] == sum(base[:3]) + d["e4w"],
              "incorrectly adjusted fourth event")
        gains = [d[f"l{i}{j}"] for i, j in EDGES]
        narrow = [*base[:3], d["e4w"]]
        for (i, j), value in zip(EDGES, gains, strict=True):
            check(0 <= value <= min(narrow[i-1], narrow[j-1]), "oversized overlap")
        check(d["l14"] == max(0, d["e14"] - d["e1"] + d["e1w"]) and
              d["l24"] == max(d["r_hit"], d["e24"] - d["e2"] + d["e2w"]) and
              d["l34"] == max(0, d["q_three"] - d["q_loss"]), "bad projection lower bound")
        check(d["q_three"] <= d["q_total"] and d["q_loss"] <= d["q_total"] and
              d["r_hit"] <= d["r_total"], "bad placement bound")
        prices = {f: sum(v for i, v in enumerate(gains) if f >> i & 1) for f in FORESTS}
        check(d["forest"] in prices and prices[d["forest"]] == d["deduction"] == max(prices.values()),
              "cyclic or suboptimal deduction")
        check(d["upper"] == min(d["previous"], d["before"] - d["deduction"]), "union mismatch")
        overlaps[b, c] = d
        bins[d["forest"]] += 1
    check((len(overlaps), len(labels)) == (176, 152), "wrong panel")
    previous, conditional, final, adaptive, changed = 0, 0, 0, 0, 0
    for entry in rows(current / "refined.tsv"):
        v = {k: int(x) for k, x in entry.items()}
        b, c, w = v["box"], v["class"], v["ways"]
        expected = before = by_placement = v["previous"]
        if c in (9, 10):
            data = overlaps.pop((b, c))
            expected = min(expected, data["upper"])
            before = min(before, data["before"])
            # Optional refinement. Keep the two heaviest edges among
            # 1,2,4. Attach vertex 3 to 1 only beneath P and to 4 only
            # beneath Q. P and Q cannot both be immediate root children.
            triangle = sorted(data[k] for k in ("l12", "l14", "l24"))
            credit = sum(triangle[1:]) + data["l13"] + data["l34"]
            by_placement = min(expected, data["before"] - credit)
            check(0 <= by_placement <= expected, "impossible conditional forest")
            output.append([mode, b, c, w, v["previous"], before, expected, data["forest"], by_placement])
            changed += expected < v["previous"]
        check(v["forest"] == expected, "improper restriction")
        previous += v["previous"] * w
        conditional += before * w
        final += expected * w
        adaptive += by_placement * w
    check(not overlaps and previous == int(stages[14]["upper"]) and final == int(stages[15]["upper"]),
          "joint totals differ")
    denominator = int(stages[15]["denominator"])
    report = read(current / "regions.json")
    check((report["method"] == "overlap_forest" and final == int(report["upper"])) or
          (report["method"] == "intersection" and stages[-1]["method"] == "intersection" and
           int(report["upper"]) == int(stages[-1]["upper"]) <= final), "wrong final report")
    print(mode, "forest frequencies", bins)
    return [mode, previous, conditional, final, denominator, ratio(final, denominator),
            ratio(previous - final, previous), changed, adaptive, ratio(adaptive, denominator)]


def main():
    parser = ArgumentParser(description=__doc__)
    for name in ("prior", "run", "out"):
        parser.add_argument(name, type=Path)
    parser.add_argument("--data", type=Path, default=Path(__file__).resolve().parents[3] / "ogi-phylo-results")
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    by_box, summary = [], []
    margin = strict_price(args.data)
    for mode in ("palette", "reroot"):
        summary.append(audit(args.prior, args.run, by_box, mode, margin))
    table(args.out / "d6-events.tsv", "mode previous fourth_refined forest denominator fraction reduction improved "
          "optional_placement_forest optional_fraction",
          summary)
    table(args.out / "d6-event-classes.tsv",
          "mode box class ways previous fourth_refined forest edge_mask optional_placement_forest", by_box)


if __name__ == "__main__":
    main()
