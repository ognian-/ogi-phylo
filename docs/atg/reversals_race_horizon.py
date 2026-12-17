"""Exploratory temporal transfer of short decisions to longer purchased trajectories."""

from pathlib import Path

from alternatives_rights import read_rows
from frontier_actions import ledger, require
from reversals_race_grade import run
from reversals_race_mix import LONG
from stitches_rights import owner


def pivots(root, key, policy):
    run = Path(root) / "live" / key[0] / key[1] / policy / "run"
    commits = [
        e for e in ledger(run) if e["event"] == "commit" and e["reason"] == "search"
    ]
    return [
        (e["total"], e["jobs"], e["witness_sha256"], e["source_sha256"])
        for e in commits
    ]


def horizon(root):
    def index(path):
        return {(owner(d), d["method"]): d for d in read_rows(path)}

    a = index(root / "race/selected.tsv")
    b = index(root / "race/long_selected.tsv")
    out = []
    h = root / "panel"
    for key in sorted({k for k, m in b}):
        rows = {}
        for i, p in enumerate(LONG):
            before = pivots(h, key, p[:4])
            after = pivots(h / "long", key, p)
            require(
                len(before) == 4 and len(after) == 8 and before[:2] == after[:2],
                "probe history differs",
            )
            rows["matched" + str(i)] = int(before == after[:4])
            rows["short" + str(i)] = before[-1][0]
            rows["half" + str(i)] = after[3][0]
            rows["long" + str(i)] = after[-1][0]
        u = rows["short0"] - rows["short1"]
        v = rows["long0"] - rows["long1"]
        require(
            u == int(a[key, "price"]["target"]) and v == int(b[key, "price"]["target"]),
            "trajectory endpoint",
        )
        for m in {name for k, name in a if k == key}:
            require(
                a[key, m]["choose"] == b[key, m]["choose"]
                and a[key, m]["margin"] == b[key, m]["margin"],
                "different prediction",
            )
        out.append(
            {
                "group": key[0],
                "case": key[1],
                **rows,
                "first": u,
                "second": v,
                "crossed": int(u * v < 0),
                "drift": v - u,
            }
        )
    return {"horizon": out}


if __name__ == "__main__":
    run(horizon)
