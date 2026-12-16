"""Audit exact physical and rooted topology counts before and after the paired DAG arms."""

import argparse
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

from directed_oracle import native
from frontier_actions import digest, read, require, table
from reach_policy_language import compare, grammar
from survive_predict import read_rows


def measure(task):
    base, case, offers = task
    root = base / "runs" / case
    paths = []
    arms = ("base", "regions", "release")
    initial = None
    for arm in arms:
        folder = root / arm / "run"
        state = read(folder / "RESULT.json")["grammar"]
        prior = folder / "grammar-000000/source.pb"
        terminal = folder / state["snapshot"] / "source.pb"
        require(digest(terminal) == state["source_sha256"], "changed terminal source")
        if initial is None:
            initial = digest(prior)
            require(initial == digest(terminal), "changed control grammar")
        else:
            require(initial == digest(prior), "unmatched source")
        paths.append(terminal)
    donors = [set(), set()]
    for row in offers:
        if row["case"] == case and int(row["admitted"]):
            i = arms.index(row["arm"])
            require(i > 0 and digest(Path(row["file"])) == row["sha"], "changed donor")
            donors[i - 1].add(len(paths))
            paths.append(Path(row["file"]))
    grams = [grammar(native(f)) for f in paths]
    output = compare(grams, donors)
    return [
        {
            "case": case,
            "arm": arms[i + 1],
            "donors": len(donors[i]),
            "source_sha": initial,
            "terminal_sha": digest(paths[i + 1]),
            **row,
        }
        for i, row in enumerate(output)
    ]


def execute(root, n, check):
    cases = [r["case"] for r in read_rows(root / "history.tsv") if r["arm"] == "base"]
    offers = read_rows(root / "offers.tsv")
    with ProcessPoolExecutor(max_workers=n) as pool:
        out = [
            r
            for rows in pool.map(measure, [(root, c, offers) for c in cases])
            for r in rows
        ]
    path = root / "language.tsv"
    table(path, out, check=check or path.exists())
    print(len(out), "named comparisons", digest(path), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("panel", type=Path)
    cli.add_argument("--jobs", type=int, default=2)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    execute(args.panel.resolve(), args.jobs, args.check)
