"""Exploratory 24-job grants from the same predecessor, under the same cap."""

from pathlib import Path
from unittest.mock import patch

import numpy as np
from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import lanes, seal
from frontier_actions import require
from futures_rights import CAP, RESERVE, SEED, configuration, installed
from futures_rights_grade import acquire, evaluate
from futures_rights_report import INTS, bootstrap, contrast, sumrows, trajectory
from futures_rights_run import POLICIES, argv
from stitches_rights import owner, purchase, save

METHOD = "tbr24"


def extend(archive, cpus, check):
    root = archive / "rights"
    base = root / "extended"
    pre = installed(archive)
    verify_pins(root / "dispatch.json")
    components = acquire(root)
    jobs = [
        {**r, "mode": METHOD, "rounds": 12}
        for r in read_rows(root / "schedule.tsv")
        if r["mode"] == "tbr12"
    ]
    schedule = base / "schedule.tsv"
    save(schedule, jobs, check)
    launch = base / "dispatch.json"
    seal(
        launch,
        [
            base / "plan.json",
            root / "dispatch.json",
            schedule,
            Path(__file__).resolve(),
            Path(__file__).resolve().with_name("futures_rights_grade.py"),
            Path(__file__).resolve().with_name("futures_rights_report.py"),
        ],
        check,
    )

    def submit(r, cpu):
        g, c = key = owner(r)
        target = base / g / c
        cmd = argv(archive, target, r)
        stats, steps = purchase(pre, target, cmd, cpu, check, components[key][0])
        require(steps[0]["total"] == int(r["restore_price"]), "restore")
        epochs = [v["total"] for v in steps]
        require(epochs == sorted(epochs, reverse=True), "price increase")
        at = {
            n: min(e["total"] for e in steps if e["jobs"] <= n) for n in range(0, 25, 2)
        }
        require(
            at[0] == int(r["current"]) and at[24] == stats["price"], "admission price"
        )
        used = int(r["spent"]) + stats["work"]
        require(
            stats["work"] <= int(r["remaining"])
            and used + RESERVE <= CAP
            and stats["jobs"] <= 24,
            "budget",
        )
        print(g, c, at[0], at[12], at[24], stats["jobs"], used, flush=True)
        return {
            **r,
            "admission": at[0],
            **{f"job{n}": q for n, q in at.items() if n},
            "order": "",
            "total": used,
            **stats,
        }

    outcomes = base / "runs.tsv"
    save(outcomes, lanes(jobs, cpus, submit), check)
    with patch.dict(POLICIES, {METHOD: 12}):
        scored = [evaluate(components[owner(r)], r) for r in read_rows(outcomes)]
    for r in scored:
        trajectory(r)
    result = base / "contrasts.tsv"
    save(result, scored, check)
    seal(base / "grade.json", [launch, outcomes, result], check)


def grade(archive, check):
    root = archive / "rights"
    base = root / "extended"
    for f in [root / "grade.json", base / "grade.json"]:
        verify_pins(f)
    data = {}
    for path in [root / "contrasts.tsv", base / "contrasts.tsv"]:
        for r in read_rows(path):
            data.setdefault(owner(r), {})[r["mode"]] = {
                **r,
                **{k: int(r[k]) for k in INTS},
            }
    pairs = []
    for group, n in [("base", 64), ("multi", 16)]:
        items = [v for k, v in sorted(data.items()) if k[0] == group]
        require(len(items) == n, "coverage")
        extra = [s[METHOD] for s in items]
        idx = np.random.default_rng(SEED).integers(n, size=(5000, n))
        for mode in POLICIES:
            comparisons = [contrast(s[METHOD], s[mode]) for s in items]
            pairs.append(
                {
                    "group": group,
                    "other": mode,
                    "n": n,
                    **sumrows(
                        extra,
                        (
                            "price",
                            "floor",
                            "final_floor",
                            "predecessor_gain",
                            "total",
                            "jobs",
                        ),
                    ),
                    "full": sum(s["jobs"] == 24 for s in extra),
                    "max_total": max(s["total"] for s in extra),
                    "terminal": sum(s["final_floor"] > 0 for s in extra),
                    **sumrows(comparisons),
                    **bootstrap(
                        comparisons, idx, ("saved", "floor_change", "saved_work")
                    ),
                }
            )
    dest = base / "pairs.tsv"
    save(dest, pairs, check)
    seal(
        base / "comparison.json",
        [base / "grade.json", root / "grade.json", dest],
        check,
    )


if __name__ == "__main__":
    cli = configuration()
    cli.add_argument("phase", choices=["execute", "grade"])
    args = cli.parse_args()
    if args.phase == "execute":
        extend(args.archive.resolve(), list(map(int, args.cpus.split(","))), args.check)
    else:
        grade(args.archive.resolve(), args.check)
