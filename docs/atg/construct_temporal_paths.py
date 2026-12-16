"""Which historical paths require a lower initial gain even with all NNIs?"""

import argparse
import csv
from concurrent.futures import ProcessPoolExecutor
from functools import cache
from pathlib import Path

import phase_refine as ref
from construct_temporal import cases, neighbors, rooted, table
from directed_geometry import check


def audit(job):
    key, raw, expected = job
    lines = raw.decode().splitlines()
    n = int(lines[0].split()[1])
    score = cache(
        ref.score_function(
            {
                "reference": lines[1],
                "leaves": {str(i): row for i, row in enumerate(lines[2 : n + 2])},
            }
        )
    )
    result, offers = [], []
    for i, (line, prices) in enumerate(zip(lines[n + 2 :], expected, strict=True)):
        check(i == int(prices["index"]), "word order")
        t = rooted(list(map(int, line.split())), n)[-1]
        start = score(t)
        path = [
            (score(u), min(score(u), min(map(score, neighbors(u)), default=score(u))))
            for u in neighbors(t)
            if score(u) < start
        ] or [(start, start)]
        best_first, greedy = min(path)
        exact, least_costly = min((b, a) for a, b in path)
        offers.append([(a - best_first, b - exact) for a, b in path if a < start])
        check(len(offers[-1]) == int(prices["wide_offers"]), "strict menu changed")
        shallow = int(prices["lookahead_sixth"])
        check(
            start == int(prices["start"]) and exact == int(prices["wide_terminal"]),
            "input changed",
        )
        result.append(
            {
                "case": key,
                "index": i,
                "best_first": best_first,
                "greedy": greedy,
                "exact": exact,
                "shortfall": greedy - exact,
                "concession": least_costly - best_first,
                "shallow": shallow,
                "at_least_shallow": min(b for a, b in path if a <= shallow),
            }
        )
    return result, offers


def compare(args):
    folder = args.archive.resolve() / "temporal"
    history = {}
    for r in csv.DictReader(
        (folder / "words.tsv").read_text().splitlines(), delimiter="\t"
    ):
        if not r["case"].startswith("stars"):
            history.setdefault(r["case"], []).append(r)
    jobs = [
        (key, raw, history.pop(key))
        for key, raw, _ in cases(folder.parent.parent / "atg-directed.LnrCh2No")
        if key in history
    ]
    check(not history, "missing history")
    rows, offers = [], []
    with ProcessPoolExecutor(max_workers=args.workers) as pool:
        for group, menu in pool.map(audit, jobs):
            rows.extend(group)
            offers.extend(menu)
    table(folder / "paths.tsv", rows, args.check)
    for k in ("greedy", "at_least_shallow"):
        wins = [r for r in rows if r[k] > r["exact"]]
        print(
            k,
            "terminal",
            sum(r[k] for r in rows),
            "wins",
            len(wins),
            "batches",
            len({r["case"] for r in wins}),
            "improvement",
            sum(r[k] - r["exact"] for r in wins),
            "max",
            max(wins, key=lambda x: x[k] - x["exact"]),
        )
    print("band replies deficit missed_optima worst_loss")
    for d in range(1 + max(r["concession"] for r in rows)):
        bands = [[v for k, v in menu if k <= d] for menu in offers]
        loss = [min(values, default=0) for values in bands]
        check(
            sum(v > 0 for v in loss) == sum(r["concession"] > d for r in rows),
            "band drift",
        )
        print(d, sum(map(len, bands)), sum(loss), sum(v > 0 for v in loss), max(loss))
    print("full", sum(map(len, offers)), 0, 0, 0)


if __name__ == "__main__":
    cli = argparse.ArgumentParser()
    cli.add_argument("archive", type=Path)
    cli.add_argument("--workers", type=int, default=2)
    cli.add_argument("--check", action="store_true")
    compare(cli.parse_args())
