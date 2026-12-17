"""Diagnose held common progress, arm contrasts and actual reversals post-lock."""

import argparse
from collections import defaultdict
from pathlib import Path

import numpy as np
from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import seal
from frontier_actions import require
from horizons_value_fit import SCALE, SEED
from stitches_rights import owner, save


def components(y, z):
    x = np.asarray(y, dtype=float)
    p = np.asarray(z, dtype=float)
    require(x.shape == p.shape and x.ndim == 2 and x.shape[1] == 2, "paired errors")
    d = p - x
    common = d.mean(1) ** 2
    action = ((d[:, 1] - d[:, 0]) / 2) ** 2
    require(np.allclose(common + action, (d * d).mean(1)), "decomposition")
    return common, action


def pairs(rows):
    by = defaultdict(dict)
    for r in rows:
        k = (r["group"], r["stage"], int(r["jobs"]), r["model"], r["case"], r["prefix"])
        by[k][int(r["cursor"])] = r
    joined = defaultdict(list)
    for k in sorted(by):
        a, b = by[k][0], by[k][1]
        joined[k[:4]].append(
            (
                int(a["gain"]),
                int(b["gain"]),
                int(a["return"]) / SCALE,
                int(b["return"]) / SCALE,
            )
        )
    summary = []
    for (g, stage, h, model), data in joined.items():
        if model.startswith("w"):
            continue
        y = np.array(data)[:, :2]
        z = np.array(data)[:, 2:]
        common, action = components(y, z)
        ref = np.array(joined[g, stage, h, "pooled"])
        require(np.array_equal(ref[:, :2], y), "targets")
        n = 64 if g == "base" else 16
        require(len(y) == n * (2 if stage == "review" else 1), "paired subjects")
        common0, action0 = components(y, ref[:, 2:])
        draws = np.random.default_rng(SEED).integers(0, n, (5000, n))
        result = {
            "group": g,
            "stage": stage,
            "jobs": h,
            "model": model,
            "pairs": len(y),
        }
        for label, metric, base in (
            ("shared", common, common0),
            ("contrast", action, action0),
        ):
            reduction = base - metric
            lo, hi = np.percentile(
                reduction.reshape(n, -1).mean(1)[draws].mean(1), [2.5, 97.5]
            )
            result.update(
                {
                    label + "_mse": float(metric.mean()),
                    label + "_delta": float(reduction.mean()),
                    label + "_lo": lo,
                    label + "_hi": hi,
                }
            )
        summary.append(result)
    return summary


def revisions(roots):
    votes = []
    accounts = []
    marks = []
    outcomes = []
    for q, study in roots:
        votes.append(
            {owner(r): r for r in read_rows(q / "votes.tsv") if r["prefix"] == "01"}
        )
        accounts.append(
            {(*owner(r), r["policy"]): r for r in read_rows(study / "accounts.tsv")}
        )
        marks.append(
            {
                (*owner(r), r["policy"], int(r["round"])): r
                for r in read_rows(study / "marks.tsv")
            }
        )
        outcomes.append(
            {(*owner(r), r["method"]): r for r in read_rows(q / "routes.tsv")}
        )
    data = []
    for g, c in sorted(votes[0]):
        fields = (
            "jobs",
            "cursor",
            "price",
            "left",
            "right",
            "binding",
            "witness",
            "source",
            "generation",
        )

        def same(i, j, t, g=g, c=c, fields=fields):
            return all(
                marks[0][g, c, i, t][f] == marks[1][g, c, j, t][f] for f in fields
            )

        start = all(same("01", "01", i) for i in (1, 2))
        matching = all(
            (g, c, a, i) in marks[0] and (g, c, b, i) in marks[1] and same(a, b, i)
            for a, b in (("0100", "01000000"), ("0111", "01111111"))
            for i in (3, 4)
        )
        prices = [
            [int(d[g, c, "01" + str(a) * jobs]["score"]) for a in range(2)]
            for d, jobs in zip(accounts, [2, 6], strict=True)
        ]
        short, long = [x[0] - x[1] for x in prices]
        for name in ("native", "kernel", "flat", "greedy4", "price", "local"):
            choices = [int(d[g, c, name + "_fixed"]["policy"][2]) for d in outcomes]
            a, b = choices
            data.append(
                {
                    "group": g,
                    "case": c,
                    "model": name,
                    "probe_match": int(start),
                    "both_four_match": int(matching),
                    "short": short,
                    "long": long,
                    "reversal": int(short * long < 0),
                    "selected_short": a,
                    "selected_long": b,
                    "changed": int(a != b),
                    "correct_reversal": int(
                        short * long < 0 and a == int(short > 0) and b == int(long > 0)
                    ),
                    "transfer_gain": prices[1][a] - prices[1][b],
                }
            )
    return data


def run(root, check):
    q = root / "value"
    roots = [(q / "short", root / "panel"), (q / "long", root / "panel/long")]
    files = [f / "results.json" for f, _ in roots]
    for f in files:
        verify_pins(f)
    errors = [
        {"horizon": folder.name, **x}
        for folder, _ in roots
        for x in pairs(read_rows(folder / "outcomes.tsv"))
    ]
    for name, rows in [("error", errors), ("revisions", revisions(roots))]:
        file = q / f"{name}.tsv"
        save(file, rows, check)
        files.append(file)
    seal(q / "revisions.json", [Path(__file__).resolve(), *files], check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
