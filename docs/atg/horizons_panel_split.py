"""Exploratory production/verification split after the same price-selected commitment."""

from pathlib import Path
from unittest.mock import patch

import horizons_panel_proof as boost
from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import lanes, seal
from frontier_actions import digest, require
from horizons_panel_recover import retry
from horizons_panel_start import install, parser
from stitches_rights import save


def split(pre, folder, source, room):
    require(room >= 10_000_000, "insufficient split reserve")
    cmd = retry(pre, folder, source, room)
    cmd[cmd.index("--final-proofs") + 1] = "3000000/2000000"
    return cmd


def run(h, cpus, check):
    root = h / "boost"
    for path in ("retry.json", "summary.json"):
        verify_pins(root / path)
    plans = boost.design(h)
    jobs = [
        {
            **x,
            "production": 3_000_000 if x["room"] >= 10_000_000 else 0,
            "policy": "split",
        }
        for x in plans
        if x["policy"] == "first"
    ]
    save(root / "split-plan.tsv", jobs, check)
    seal(
        root / "split-lock.json",
        [
            root / "split-plan.tsv",
            root / "retry.json",
            root / "summary.json",
            Path(__file__).resolve(),
            install(h) / "bin/larch3",
        ],
        check,
    )
    with patch.object(boost, "proof_command", split):
        paid = lanes(jobs, cpus, lambda x, cpu: boost.issue(h, x, cpu, check))
    save(root / "split.tsv", paid, check)
    native = read_rows(root / "recovery.tsv")
    strong = [r for r in read_rows(root / "trajectories.tsv") if r["policy"] == "first"]
    paired = []
    for a, b, c in zip(native, paid, strong, strict=True):
        require(
            all(
                a[k] == str(b[k]) == c[k]
                for k in (
                    "case",
                    "group",
                    "horizon",
                    "used",
                    "source",
                    "pin",
                    "price",
                    "floor",
                )
            ),
            "different earlier owner",
        )
        require(
            int(c["attempts"]) == b["attempts"] <= int(a["attempts"]),
            "incomparable scope",
        )
        if b["attempts"]:
            require(
                b["production_used"] == int(a["production_used"]),
                "different production charge",
            )
            paired.append(
                {k: b[k] for k in ("case", "group", "horizon", "floor")}
                | {
                    f"{t}_{k}": int(x[k])
                    for t, x in zip(("small", "split", "large"), (a, b, c), strict=True)
                    for k in ("improved", "work", "verified")
                }
            )
    save(root / "matched.tsv", paired, check)
    seal(
        root / "split.json",
        [root / x for x in ("split-lock.json", "split.tsv", "matched.tsv")],
        check,
    )
    print(len(paired), digest(root / "split.json"))


if __name__ == "__main__":
    a = parser().parse_args()
    run(a.archive.resolve(), list(map(int, a.cpus.split(","))), a.check)
