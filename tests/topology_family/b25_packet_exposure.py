"""Exploratory B25 comparisons, selected after inspecting the locked forecasts."""
from collections import Counter, defaultdict
from fractions import Fraction

from a15_founder import check, table
from a15_founder_native import read


def exposure(detail, destination):
    """Match a drifting offer with stable alternatives on the same prefix."""
    source = {(r["case"], r["offer"]): r["source"] for r in read(detail/"offers.tsv")}
    paths = defaultdict(list)
    for r in read(detail/"history.tsv"):
        if r["offer"] == "0":
            continue
        key = r["case"], r["offer"]
        n = int(r["winners"])
        z = {int(m): Fraction(int(v), n) for m, v in
             (part.split("=") for part in r["bins"].split(","))}
        check(0 in z and sum(z.values()) == 1, "exposure requires comparable neutral volumes")
        paths[key].append((int(r["wave"]), int(r["missing"]), z))
    names = ("volume", "exposure", "support", "fourth", "two_pieces", "diversity")
    totals = defaultdict(Counter)
    for h in (1, 2):
        groups = defaultdict(list)
        for (case, oid), path in paths.items():
            for (wave, missing, z), (end, _, future) in zip(path, path[h:]):
                check(end == wave+h, "missing historical wave")
                # Exposure is the slope at 1 of sum p^|J| Pr(required=J).
                scores = (1-z[0], sum(k.bit_count()*v for k, v in z.items()), len(z),
                          z.get(15, 0), int(source[case, oid] != "whole"),
                          1-sum(v*v for v in z.values()))
                groups[case, wave].append((scores, missing, z != future, z[0] < future[0]))
        for (case, _), group in groups.items():
            for x, missing, changed, drop in group:
                if not changed:
                    continue
                for y, remaining, also_changed, _ in group:
                    if also_changed:
                        continue
                    for condition, eligible in (("wave", True), ("volume", x[0] == y[0]),
                                                ("four", x[0] == y[0] and missing == remaining == 4)):
                        if not eligible:
                            continue
                        for label in (case, "all"):
                            c = totals[h, condition, label]
                            c.update(pairs=1, drop=int(drop))
                            for k, a, b in zip(names, x, y, strict=True):
                                c[k+"_wins"] += int(a > b)
                                c[k+"_ties"] += int(a == b)
    fields = ["pairs", "drop", *(k+t for k in names for t in ("_wins", "_ties"))]
    table(destination, "horizon matched case "+" ".join(fields),
          [[*key, *(c[f] for f in fields)] for key, c in sorted(totals.items())])
