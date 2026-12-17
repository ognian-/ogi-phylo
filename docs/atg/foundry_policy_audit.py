"""Cross-check predicted stages against physically paid initial grammar commits."""

import argparse
from pathlib import Path

from foundry_policy_live import (
    digest,
    grammar,
    ledger,
    native,
    read,
    read_rows,
    require,
    table,
)


def audit(archive, check):
    root, panel = archive / "policy", archive / "panel"
    pins = read(root / "lock.json")
    require(all(digest(Path(p)) == h for p, h in pins.items()), "stale menu")
    offers = {(r["case"], r["parent"]): r for r in read_rows(root / "offers.tsv")}
    stages = {
        (r["case"], r["parent"], int(r["stage"])): r
        for r in read_rows(root / "stages.tsv")
    }
    rows = read_rows(panel / "guided-map.tsv")
    paid = {}
    out = []
    for r in rows:
        case, arm, parent = r["case"], r["actual"], r["parent"]
        if not parent:
            require(r["arm"] == "adaptive", "missing opening")
            continue
        path = panel / "branches" / case / arm / "step0/run"
        if path not in paid:
            stages_paid = [
                e for e in ledger(path) if e["event"] == "commit" and not e["jobs"]
            ]
            require(
                len(stages_paid) == 3 and stages_paid[0]["reason"] == "bootstrap",
                f"missing prefix at {path}",
            )
            files = [digest(path / f"donor-{i:06d}.pb") for i in [0, 1]]
            for i, stage in enumerate(stages_paid):
                if i:
                    require(
                        stage["reason"] == "donor" and stage["accepted"],
                        "admission rejected",
                    )
                g = path / stage["snapshot"]
                require(
                    digest(g / "source.pb") == stage["source_sha256"], "wrong commit"
                )
                stage["count"] = grammar(native(g / "source.pb")).paths
                stage["exact"] = int(read(g / "RESULT.json")["terminal_chart_exact"])
            paid[path] = stages_paid, files
        cells, files = paid[path]
        offer = offers[case, parent]
        require(
            files == [offer["neutral_sha"], offer["child_sha"]], "opened wrong donor"
        )
        for i, stage in enumerate(cells):
            pred = stages[case, parent, i]
            expected = (
                int(pred["best"]),
                int(pred["count"]),
                int(pred["physical_nodes"]) + 28,
                int(pred["edges"]),
            )
            actual = tuple(stage[k] for k in ("total", "count", "nodes", "edges"))
            require(expected == actual, (case, arm, parent, i, expected, actual))
            out.append(
                {
                    **r,
                    "stage": i,
                    "total": stage["total"],
                    "count": stage["count"],
                    "nodes": stage["nodes"],
                    "edges": stage["edges"],
                    "exact": stage["exact"],
                    "source_sha256": stage["source_sha256"],
                }
            )
    require(len(out) == 64 * 6 * 3, "incomplete guided opening")
    print(
        "Physical pairs",
        len(paid),
        "policy instances",
        len(out) // 3,
        "exact checks",
        sum(v["exact"] for v in out),
    )
    dest = root / "uptake.tsv"
    table(dest, out, check=check or dest.exists())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    audit(args.archive.resolve(), args.check)
