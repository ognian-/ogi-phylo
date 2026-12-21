"""Recount selected A15 d6 overlap cells in the audited A14 regional grammar.

Use a14_regions.py for the input proof. The pair recurrence below reuses
the Python A13 ban algebra. Pair witnesses carry both raw root masks.
"""

from argparse import ArgumentParser
from collections import Counter
from functools import cache
from itertools import groupby
from pathlib import Path

from a13_disjunction import rows
from a13_weighted import resolve_banned
from a14_regions import active, bits, grammar, inputs, select
from boxes import constraints
from independent import hierarchy
from optimal import check
from projections import records
from strassen_regions import inputs as panel

P, Q, R = 0x10100000000000, 0x1000000000000000, 0x4000000
SITES = (735, 891, 1170, 1692, 1455)
MASKS = ({1}, {5}, {1, 9}, {1, 5}, {1})


class Joint(tuple):
    """Fitch join at all sites. A nonempty tuple is always true, so the
    expression (x & y) or (x | y) in a13_weighted only calls this method.
    """
    @cache
    def __and__(self, other):
        return Joint((x & y) or (x | y) for x, y in zip(self, other, strict=True))


def profiles(out, n, columns, sites=SITES):
    calls = inputs(out, n)
    views = {}
    rules = groupby(records(out / "regional-rules.tsv"), key=lambda r: int(r["chart"]))
    charts = {}
    index = 1
    for entry, group in groupby(records(out / "regional.tsv"), key=lambda r: int(r["entry"])):
        data = list(group)
        chart = int(data[0]["chart"])
        w = int(data[0]["cut"], 16)
        varied = active(w, columns)
        if chart not in charts:
            chart_id, g = next(rules)
            check(chart == chart_id, "wrong local chart")
            charts[chart], count, _ = grammar(g, index, w, varied, *calls[entry][0])
            index += count
        hist = Counter()
        rank = next(iter(bits(w))).bit_length()
        for row in data:
            if row["status"] != "keep":
                continue
            (_, vector), ways = charts[chart][int(row["node"])]
            check(int(row["trees"]) == ways, "wrong local count")
            cols = [columns[s-1] for s in sites]
            hist[tuple(vector[varied.index(c)] if c in varied else c[rank] for c in cols)] += ways
        for need, ban in calls[entry]:
            views[need, ban, w] = hist
    return views


def counts(n, cols, cut, need, ban, local, placed, indices):
    extra = need | {cut ^ placed} if placed else need
    h = hierarchy(n, sorted(extra | {(1 << n) - 1}))
    dist = {t: {Joint(cols[SITES[i]-1][t.bit_length()] for i in indices): 1} for t in bits(cut)}
    for m, children in h.items():
        if m & cut != m:
            continue
        if m in local:
            hist = Counter()
            for row, ways in local[m].items():
                hist[Joint(row[i] for i in indices)] += ways
            dist[m] = hist
        elif not any(m & w == m for w in local):
            here = frozenset(x for x in ban if x & m == x and all(x & c in (0, c) for c in children))
            dist[m] = resolve_banned(children, dist, here)
    hits = Counter()
    for states, count in dist[cut].items():
        matches = tuple(x in MASKS[i] for i, x in zip(indices, states, strict=True))
        hits[matches] += count
    return sum(hits.values()), hits[(True,) * len(indices)]


def main():
    parser = ArgumentParser(description=__doc__)
    for name in ("data", "a14", "out"):
        parser.add_argument(name, type=Path)
    parser.add_argument("--boxes", type=int, nargs="+", default=[4, 7])
    args = parser.parse_args()
    n, cols, boxes, _, cut = panel(args.data / "larch3-r21.e5SIe8JE",
                                   args.data / "larch3-A13-B13.Qmik1IPg/run/all")
    views = profiles(args.a14, n, cols)
    projections = {}
    checked = set()
    for item in rows(args.out / "overlaps.tsv"):
        d = {k: int(v) for k, v in item.items()}
        b = d["box"]
        if b not in args.boxes:
            continue
        a, raw = map(frozenset, constraints(boxes[b], n))
        need, ban = (frozenset(x for x in group if x & cut == x) for group in (a, raw))
        local = {m: views[a, raw, m] for m in select(cut, need)}
        basis = need, ban, tuple((m, tuple(sorted(hist.items()))) for m, hist in sorted(local.items()))
        query = {"e12": (0, (0, 1)), "e14": (0, (0, 3)), "e24": (0, (1, 3)),
                 "e4w": (0, (3, 4)), "e1w": (0, (0, 4)), "e2w": (0, (1, 4))}
        if d["l13"]:
            query["l13"] = P, (0,)
        if d["r_total"]:
            query["r_hit"] = R, (3, 4)
            query["r_total"] = R, (1,)
        if d["q_total"]:
            query["q_three"] = Q, (2,)
            query["q_loss"] = Q, (3, 4)
        for label, (placed, indices) in query.items():
            key = basis, placed, indices
            if key not in projections:
                projections[key] = counts(n, cols, cut, need, ban, local, placed, indices)
            total, hit = projections[key]
            if placed != P:
                field = "q_total" if placed == Q else "r_total" if placed == R else "total"
                check(total == d[field], f"box {b} {label} denominator")
            value = total - hit if label == "q_loss" else hit
            check(value == d["l12" if label == "e12" else label], f"box {b} {label} disagreement")
        checked.add(b)
    check(checked == set(args.boxes), "missing requested boxes")
    print(len(checked), "boxes,", len(projections), "distinct joint and placement queries")


if __name__ == "__main__":
    main()
