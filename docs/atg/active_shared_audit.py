"""Cross-check block costs against the independent earlier diagrams and aggregate trials."""

import argparse
from pathlib import Path

import numpy as np

from active_shared import MEMORY
from frontier_actions import require, table
from survive_predict import read_rows


def audit(archive, check):
    root = archive / "shared"
    totals = []
    for i in range(1, 11):
        case = f"d{i}"
        folder = root / case
        owners = read_rows(folder / "models.tsv")
        require(
            len(owners) == 3 and all(r["incumbent"] == r["full"] for r in owners),
            "missing full optimum",
        )
        for task, moves in (
            ("spr12", "moves"),
            ("walk32", "moves"),
            ("uphill12", "second_options"),
        ):
            if case not in ("d3", "d4") and (
                task == "spr12" or case not in ("d1", "d10")
            ):
                continue
            rows = read_rows(folder / f"{task}.tsv")
            require(
                len(rows) == {"spr12": 12, "walk32": 64, "uphill12": 24}[task],
                "incomplete search",
            )
            totals.append(
                {
                    "case": case,
                    "test": task,
                    "scans": len(rows),
                    "placements": sum(int(t[moves]) for t in rows),
                    "strict": sum(int(t["strict"]) for t in rows),
                    "best": min(int(t["best"]) for t in rows),
                }
            )
        if case in ("d3", "d4"):
            prior = archive.parent / MEMORY / "shared" / case
            for k in (2, 3, 4):
                src = prior / (
                    "target.npz" if case == "d4" and k == 4 else f"block{k}.npz"
                )
                previous = np.load(src)
                result = np.load(folder / f"block{k}.npz")
                selected = (
                    previous["base"] > previous["release"] if k > 2 else slice(None)
                )
                for earlier, current in (("base", "base"), ("release", "merged")):
                    require(
                        np.array_equal(
                            previous[earlier][selected], result[current][:, 0]
                        ),
                        "different block optimum",
                    )
                b, q, r = result["merged"].T
                require(
                    np.array_equal(q == 0, r == 0)
                    and np.all(result["literal"] >= b + r),
                    "inconsistent full-score trace",
                )
                print(case, k, len(b), "unchanged block prices", flush=True)
    file = root / "search.tsv"
    table(file, totals, check=check or file.exists())
    print(
        sum(r["placements"] for r in totals),
        "placements,",
        sum(r["strict"] for r in totals),
        "strict",
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    audit(args.archive.resolve(), args.check)
