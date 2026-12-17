"""Pay the d10 tied fixed-position donor and reproduce both index reversals."""

import argparse
from pathlib import Path

from cursors_signal import BASE, Forest, require
from cursors_signal_grid import Scan, eligible, proposals
from cursors_signal_native import deliver
from cursors_signal_pay import pay
from frontier_actions import table
from survive_predict import read_rows


def run(root, check):
    folder = root / "signal"
    grid = read_rows(folder / "grid.tsv")
    report = []
    for case in ("d2", "d10"):
        g = Forest(root.parent / BASE / "integrated" / case / "run/grammar-000002")
        runner = Scan(g)
        for rule in ("distinct-near", "cuts"):
            arrivals = proposals(g, rule, False)
            trees = eligible(g, arrivals, 4)
            for t in trees:
                runner.profile(t)
            offer = runner.evaluate(trees, "direct2")
            src = offer["source"]
            j = offer["position"]
            label, dist, _ = next(x for x in arrivals if x[2] == src)
            row = next(
                r
                for r in grid
                if r["case"] == case
                and r["fan"] == "0"
                and r["rule"] == rule
                and r["slack"] == "4"
                and r["method"] == "direct2"
            )
            require(
                int(row["position"]) == j and int(row["best"]) == offer["best"],
                "wrong reversal",
            )
            report.append(
                dict(
                    case=case,
                    rule=rule,
                    label=label,
                    distance=dist,
                    parent=g.score(src),
                    index=j,
                    incumbent=runner.visits[g.witness]["exact"][j],
                    **{
                        k: runner.visits[src][k][j]
                        for k in ("direct", "clade", "exact")
                    },
                    source=row["source"],
                    winner=row["winner"],
                )
            )
        require(
            report[-1]["source"] == report[-2]["source"]
            and report[-1]["winner"] == report[-2]["winner"],
            "different label paths",
        )
    data = [
        r
        for r in grid
        if r["case"] == "d10"
        and r["rule"] == "distinct-near"
        and r["fan"] == "0"
        and r["method"] == "fixed4"
        and r["slack"] == "4"
    ]
    require(
        len(data) == 1 and data[0]["winner"] != report[-1]["winner"], "same d10 winner"
    )
    native = deliver(root, ("d10", [("fixed", data[0])]), 8, check)
    trial = pay(root, native[0], 8, check)
    for name, rows in [
        ("reversals", report),
        ("tie-native", native),
        ("tie-paid", [trial]),
    ]:
        path = folder / (name + ".tsv")
        table(path, rows, check=check or path.exists())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
