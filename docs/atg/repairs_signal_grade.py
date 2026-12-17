"""Grade frozen quotes, strict move retention, d10 responses and paid closes."""

from argparse import ArgumentParser
from collections import Counter
from pathlib import Path
from subprocess import run

import numpy as np
from repairs_signal import (
    CASES,
    SPECIAL,
    D,
    forest,
    read_rows,
    require,
    serialize,
    table,
    vectors,
)


def frontier(root, check):
    folder = root / "signal"
    g = forest(root, "d10", True)
    log = folder / "front.log"
    result = run(
        [folder / "front"],
        input=serialize(g, [g.witness], 2, 788039),
        text=True,
        capture_output=True,
        check=True,
    )
    if log.exists() or check:
        require(log.read_text() == result.stdout, "different frontier")
    else:
        log.write_text(result.stdout)
    lines = result.stdout.splitlines()
    start, full, priced, n = map(int, lines[0].split())
    require(len(lines) == n + 1 and start == 629, "coverage")
    cost, minimum, targets, distances = vectors(g, root.parent / D / "branch")
    print("d10 coverage", full, priced, n, "distances", Counter(distances.tolist()))
    chosen = targets - cost
    index = np.asarray(list(g.active)) + 1
    print(
        "all increase",
        index[chosen.min(0) > 0],
        "all decrease",
        index[chosen.max(0) < 0],
    )
    step = np.zeros((n, len(cost)), dtype=int)
    count = np.zeros(n, dtype=int)
    for i, line in enumerate(lines[1:]):
        many, *delta = map(int, line.split())
        count[i] = many
        for p in delta:
            step[i, abs(p) - 1] = np.sign(p)
    require(
        np.all(cost + step >= minimum) and len(np.unique(step, axis=0)) == n, "deltas"
    )
    prices = start + step.sum(1)
    require(prices.min() == 629 and prices.max() == 631, "range")
    # Binarized action/site incidence applied to signed current residuals.
    new = (
        distances[np.newaxis, :]
        + (step > 0).astype(float) @ (chosen <= 0).T
        - (step < 0).astype(float) @ (chosen < 0).T
    )
    new = new.astype(int)
    require(
        np.array_equal(new[:10], np.maximum(step[:10, None] - chosen, 0).sum(2)),
        "response",
    )
    mandatory = np.flatnonzero(chosen.min(0) > 0)
    out = [{"target": i, "start": int(d)} for i, d in enumerate(distances)]
    for p in (629, 630, 631):
        take = prices == p
        samples = new[take]
        best = samples.min(0)
        hits = step[take][:, mandatory] > 0
        print(
            "front",
            p,
            "distinct",
            take.sum(),
            "moves",
            count[take].sum(),
            "best E",
            Counter(best.tolist()),
            "improve",
            sum(best < distances),
            "forced",
            hits.sum(0),
            hits.all(1).sum(),
        )
        for i, v in enumerate(best):
            out[i][f"e{p}"] = v
            out[i][f"count{p}"] = sum(samples[:, i] == v)
    path = folder / "responses.tsv"
    table(path, out, check=check or path.exists())


def grade(root, check):
    folder = root / "signal"
    allrows = read_rows(folder / "quotes.tsv")
    require(len(allrows) == 90, "incomplete")
    for s in ("prune", "tbr"):
        for k in (0, 32):
            rows = [
                r
                for r in allrows
                if r["solver"] == s and int(r["k"]) == k and r["case"] in CASES
            ]
            require(
                len(rows) == 10
                and all(r["best"] == r["oracle"] == r["start"] for r in rows),
                "panel",
            )
            print(
                s,
                k,
                *[
                    sum(int(r[f]) for r in rows)
                    for f in ("pairs", "evaluated", "pruned", "skipped", "work")
                ],
                round(sum(float(r["cpu_s"]) for r in rows), 3),
            )
    admissions = read_rows(folder / "admissions.tsv")
    require(
        len(admissions) == 16 and all(r["offer"] == r["total"] for r in admissions),
        "delivery",
    )
    print(
        "admissions",
        sum(int(r["accepted"]) for r in admissions),
        sum(int(r["work"]) for r in admissions),
        sum(int(r["proofs"]) for r in admissions),
    )
    cross = [r for r in read_rows(folder / "cross.tsv") if r["case"] in CASES]
    print(
        "swap", *[sum(int(r[k]) for r in cross) for k in ("tested", "equal", "strict")]
    )
    recap = []
    for case in SPECIAL:
        quotes = [r for r in allrows if r["solver"] == "prune" and r["case"] == case]
        print(
            case,
            "first native",
            min(
                int(r["k"])
                for r in quotes
                if int(r["k"]) > 0 and r["best"] == r["oracle"]
            ),
        )
        rows = [
            {k: int(v) for k, v in r.items()}
            for r in read_rows(folder / "audit" / case / "wins.tsv")
        ]
        for kind in ("cost", "bound", "conflict"):
            left = [r[kind + "L"] for r in rows]
            right = [r[kind + "R"] for r in rows]
            full = [max(a, b) for a, b in zip(left, right, strict=True)]
            half = [
                a if r["nleft"] <= r["nright"] else b
                for a, b, r in zip(left, right, rows, strict=True)
            ]
            print(case, kind, len(rows), min(full), min(half))
            for k in (1, 2, 4, 8, 16, 32):
                recap.append(
                    {
                        "case": case,
                        "kind": kind,
                        "k": k,
                        "wins": len(rows),
                        "symmetric": sum(a <= k for a in full),
                        "smaller": sum(a <= k for a in half),
                    }
                )
    path = folder / "recall.tsv"
    table(path, recap, check=check or path.exists())
    for arm in ["target", "descent", "control", "shuffle"]:
        scores = read_rows(folder / arm / "d10/summary.tsv")
        require(
            len(scores) == 16 and all(int(r["best"]) == 629 for r in scores),
            "weighted result",
        )
        print(arm, "tests", sum(int(r["tested"]) for r in scores))
        for group in [scores[:8], scores[8:]]:
            print(
                " distances",
                [
                    (k, sum(int(r[k]) for r in group), min(int(r[k]) for r in group))
                    for k in ["excess", "closest", "closest_at_best"]
                ],
            )
    combo = read_rows(folder / "combine/results.tsv")
    print(
        "combo",
        len(combo),
        sum(int(r["accepted"]) for r in combo),
        sum(int(r["delta_edges"]) for r in combo),
        min(int(r["total"]) for r in combo),
        sum(int(r["group_work"]) for r in combo if int(r["idx"]) == 0),
    )
    frontier(root, check)


if __name__ == "__main__":
    cli = ArgumentParser()
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    a = cli.parse_args()
    grade(a.archive.resolve(), a.check)
