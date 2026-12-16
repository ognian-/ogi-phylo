"""Cross adjacent outer pairs and compare to complete NNI balls and strict paths."""

import argparse
import csv
import hashlib
from collections import defaultdict
from functools import cache
from pathlib import Path

import geo_panel as ep
import phase_carrier as carrier
import phase_refine as study
from directed_geometry import check


def crossings(t):
    """Five arms AB,C,DE. Keep C in the middle, pair AD|BE and AE|BD."""
    if isinstance(t, str):
        return
    left, right = t
    # The reference belongs to the middle arm.
    if not isinstance(left, str) and not isinstance(right, str):
        (a, b), (d, e) = left, right
        yield (a, d), (b, e)
        yield (a, e), (b, d)
    # The reference belongs to an end pair, here the sister of d.
    for center, d in (t, t[::-1]):
        if isinstance(center, str):
            continue
        for cherry, c in (center, center[::-1]):
            if not isinstance(cherry, str):
                a, b = cherry
                yield ((a, d), c), b
                yield ((b, d), c), a
    for other in crossings(left):
        yield other, right
    for other in crossings(right):
        yield left, other


def shells():
    def key(t):
        return t if isinstance(t, str) else frozenset(map(key, t))

    all_trees = list(study.binary_resolutions("ABCD"))
    check(len(set(map(key, all_trees))) == 15, "missing local shape")
    for start in all_trees:
        ball = {key(start)}
        sizes = []
        for _ in range(3):
            new = {
                key(other)
                for t in all_trees
                if key(t) in ball
                for other in study.neighbors(t)
            }
            sizes.append(len(new - ball))
            if len(sizes) == 3:
                check(
                    new - ball == set(map(key, crossings(start))), "crossing distance"
                )
            ball.update(new)
        check(sizes == [4, 8, 2], "wrong NNI shells")


def evaluate(case, action, original, x):
    calc = study.packed.packed(x)
    score = study.score_function(x)
    names = {k: i for i, k in enumerate(x["leaves"])}

    @cache
    def key(t):
        if isinstance(t, str):
            return names[t]
        a, b = map(key, t)
        return names.setdefault((min(a, b), max(a, b)), len(names))

    def price(t):
        _, cost_ua, base = calc(t)
        return base + cost_ua.bit_count()

    start = price(original)
    check(start == score(original), "binary origin")
    wide = full = start
    first = list(study.neighbors(original))
    ball = {key(original), *map(key, first)}
    check(len(ball) == len(first) + 1, "bad single NNI")
    for a in first:
        middle = price(a)
        wide = min(wide, middle)
        full = min(full, middle)
        for t in study.neighbors(a):
            p = price(t)
            ball.add(key(t))
            if middle < start and p < middle:
                wide = min(wide, p)
            full = min(full, p)
    extra = list(crossings(original))
    unique = set(map(key, extra))
    check(
        len(unique) == len(extra) and not ball & unique, "unexpected crossing in ball"
    )
    check(
        all(any(key(t) in ball for t in study.neighbors(u)) for u in extra),
        "crossing outside distance three",
    )
    edges = len(first) // 2
    adjacent = len(extra) // 2
    check(
        len(ball) == 1 + 2 * edges + 2 * edges * (edges - 1) + 4 * adjacent,
        "unexpected radius-two size",
    )
    best = min(extra, key=price)
    cross = price(best)
    check(cross == score(best), "crossing price")
    key.cache_clear()
    return {
        "case": case,
        "action": action,
        "start": start,
        "wide": wide,
        "radius2": full,
        "cross": cross,
        "wide_plus": min(cross, wide),
        "radius2_plus": min(cross, full),
        "radius2_count": len(ball),
        "cross_count": len(extra),
    }


def read(path):
    with path.open() as handle:
        return list(csv.DictReader(handle, delimiter="\t"))


def summarize(rows):
    by_case = defaultdict(list)
    for row in rows:
        by_case[row["case"]].append(row)
    keys = ("start", "wide", "radius2", "wide_plus", "radius2_plus")

    def total(items):
        return {
            "count": len(items),
            **{k: sum(row[k] for row in items) for k in keys},
            "wide_wins": sum(r["wide_plus"] < r["wide"] for r in items),
            "radius2_wins": sum(r["radius2_plus"] < r["radius2"] for r in items),
        }

    minima = [{k: min(r[k] for r in group) for k in keys} for group in by_case.values()]
    return {"branches": total(rows), "founders": total(minima)}


def run(q, replay):
    shells()
    folder = q / "five"
    old = defaultdict(list)
    for row in read(folder / "induced.tsv"):
        old[row["case"]].append(row)
    historical = []
    for case, group in old.items():
        x = study.ft.data("literal-7719312/" + case)
        r = evaluate(case, "code-0", study.reconstruct(x, 0), x)
        check(r["radius2"] == min(int(v["nni"]) for v in group), "NNI union")
        check(
            r["radius2_plus"] == min(int(v["direct_total"]) for v in group),
            "native union",
        )
        historical.append(r)
    fresh = []
    for row in read(q / "panel/snapshots.tsv"):
        if row["candidate_id"] != row["representative"] or row["kind"] != "binary":
            continue
        path = Path(row["snapshot"]) / "witness.pb"
        check(
            hashlib.sha256(path.read_bytes()).hexdigest() == row["sha256"], "snapshot"
        )
        x = study.ft.data("literal-7719313/" + row["case"])
        r = evaluate(row["case"], row["candidate_id"], carrier.shape(path), x)
        check(r["start"] == int(row["job4"]), "snapshot price")
        fresh.append(r)
    summary = {"old": summarize(historical), "fresh": summarize(fresh)}
    ep.publish(
        folder,
        {
            "distances.tsv": ep.tsv(historical),
            "crossings.tsv": ep.tsv(fresh),
            "crossings.json": ep.encode(summary),
        },
        replay,
    )
    print(summary)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive, args.check)
