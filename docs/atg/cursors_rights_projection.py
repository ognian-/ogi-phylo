"""Historical ceiling for merging the retained branches under the earlier restart clock."""

import argparse
from pathlib import Path

from alternatives_rights_pay import STAGES
from cursors_rights import OLD, read_rows, require, table, verify_pins
from cursors_rights_physical import Panel


def run(archive, check):
    root = archive / "rights"
    old = archive.parent / OLD / "rights"
    verify_pins(old / "grade/audit.json")
    mapping = {
        (r["case"], r["method"]): r["branch"] for r in read_rows(old / "mapping.tsv")
    }
    table_rows = {
        n: {(r["case"], r["branch"]): r for r in read_rows(old / ctl[2])}
        for n, ctl in STAGES.items()
    }
    active = [r for r in read_rows(root / "active.tsv") if r["group"] == "prior"]
    results = []
    for row in active:
        c = row["case"]
        panel = Panel("prior", c)
        for n in (0, 2, 4, 8):
            pair = []
            for m in ("all4", "incumbent"):
                r = table_rows[max(n, 2)][c, mapping[c, m]]
                path = (
                    Path(r["snapshot"])
                    if n
                    else Path(r["folder"]) / "run/grammar-000001"
                )
                edges = panel.structural(path / "source.pb")
                require(
                    panel.minimum(edges) == int(r["score"] if n else r["delivery"]),
                    "mismatch",
                )
                pair.append(edges)
            results.append({"case": c, "jobs_per_branch": n, **panel.union(*pair)})
    output = root / "prior-projection.tsv"
    table(output, results, check=check or output.exists())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
