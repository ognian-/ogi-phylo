"""Measure label, order and owner differences on matched native versus analytic proposals."""

import argparse
from pathlib import Path

from alternatives_signal import (
    SEED,
    digest,
    ft,
    native,
    ordered,
    read_rows,
    require,
    rooted,
    table,
)
from memory_temporal_physical import rights
from preserve_signal_delta import Delta


def compare(root, c, row, branches, hist):
    x = ft.data(f"literal-{SEED}/{c}")
    names = {k: 1 << i for i, k in enumerate(sorted(x["leaves"]))}
    initial = rights(native(Path(row["snapshot"]) / "source.pb"), names)
    witnesses = []
    numbers = []
    for rule in ("all4", "spectral"):
        action = branches[c, rule]
        branch = action["branch"]
        history = hist[c, branch]
        path = root / "rights/runs" / c / branch
        donor = Path(action["donor"] or row["witness"])
        if action["donor"]:
            require(digest(donor) == action["sha256"], "changed donor")
        offered = rights(native(donor), names)
        run = path / "step0/run"
        delivered = run / ("grammar-000001" if action["donor"] else "grammar-000000")
        bank = rights(native(delivered / "source.pb"), names)
        if action["donor"]:
            require(initial | offered == bank, "lost or added rights")
        else:
            require(initial == bank, "wrong initial grammar")
        files = [
            donor,
            delivered / "witness.pb",
            run / "search-000000/witness.pb",
            path / "step2/run/search-000000/witness.pb",
            path / "tail4/run/search-000000/witness.pb",
            path / "tail4/run/search-000001/witness.pb",
        ]
        scores = [
            int(history[h])
            for h in ["price", "delivery", "job2", "job4", "job6", "job8"]
        ]
        values = [ordered(f) for f in files]
        require(scores == [s for _, s in values], "wrong published score")
        witnesses.append((files, [t for t, _ in values], offered, bank))
        numbers.append(scores)
    (a, ta, pa, ga), (b, tb, pb, gb) = witnesses
    provenance = Delta(ga, gb).count[None]
    stage = {
        "case": c,
        "same_rights": int(pa == pb),
        "same_bank": int(ga == gb),
        "common": provenance.get(0, 0),
        "native_only": provenance.get(2, 0),
        "analytic_only": provenance.get(1, 0),
    }
    for j, key in enumerate(["price", "delivery", "job2", "job4", "job6", "job8"]):
        stage.update(
            {
                key + "_bytes": int(digest(a[j]) == digest(b[j])),
                key + "_shape": int(rooted(ta[j]) == rooted(tb[j])),
                key + "_order": int(ta[j] == tb[j]),
                key + "_native": numbers[0][j],
                key + "_analytic": numbers[1][j],
                key + "_saving": numbers[0][j] - numbers[1][j],
            }
        )
    return stage


def run(root, check):
    paths = root / "rights"
    rows = {r["case"]: r for r in read_rows(paths / "roster.tsv")}
    actions = {(r["case"], r["method"]): r for r in read_rows(paths / "mapping.tsv")}
    hist = {(r["case"], r["branch"]): r for r in read_rows(paths / "eight.tsv")}
    result = [compare(root, c, r, actions, hist) for c, r in sorted(rows.items())]
    require(len(result) == 64, "incomplete cohort")
    output = root / "signal" / "owners.tsv"
    table(output, result, check=check or output.exists())
    for name, predicate in [
        ("all", lambda r: True),
        ("shape", lambda r: r["price_shape"]),
        ("different", lambda r: not r["price_shape"]),
        ("physical", lambda r: r["same_rights"]),
    ]:
        rr = [r for r in result if predicate(r)]
        print(
            name,
            len(rr),
            *[
                sum(r[k] for r in rr)
                for k in (
                    "same_rights",
                    "same_bank",
                    "common",
                    "native_only",
                    "analytic_only",
                )
            ],
        )
        for h in ["price", "delivery", "job2", "job4", "job6", "job8"]:
            print(
                h,
                *[
                    sum(r[h + "_" + k] for r in rr)
                    for k in ("bytes", "shape", "order", "native", "analytic", "saving")
                ],
                sum(r[h + "_saving"] > 0 for r in rr),
                sum(r[h + "_saving"] < 0 for r in rr),
            )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
