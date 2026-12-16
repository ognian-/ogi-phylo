"""Price immediate path caps against the same paid work envelopes as the main study."""

import argparse
from collections import Counter
from pathlib import Path

from frontier_actions import digest, ledger, require, table
from shift_policy_curve import CAPS
from shift_policy_grade import contrast, paired, prefix
from survive_predict import read_rows


def price(rows, baseline):
    totals = {
        k: sum(int(r[k]) for r in rows)
        for k in (
            "score",
            "jobs",
            "work",
            "producer_work",
            "paths",
            "paths_work",
            "path_offers",
            "best_lower",
        )
        if all(r.get(k) for r in rows)
    }
    statuses = Counter()
    successful = 0
    for r in rows:
        run = Path(r["ledger"]).parent
        jobs = [
            j
            for p in sorted(run.glob("search-*"))
            for j in ledger(p)
            if j["event"] == "enrichment-job" and j["kind"] == "paths"
        ]
        statuses.update(j["stop"] for j in jobs)
        require(
            len(jobs) == int(r["paths"])
            and sum(j["work"] for j in jobs) == int(r["paths_work"]),
            "path receipt",
        )
        successful += sum(j["verified"] for j in jobs)
    totals.update(
        {
            "paths_verified": successful,
            "work_stops": statuses["repair_work_cap"] + statuses["work_cap"],
            "work_cap": statuses["work_cap"],
            "repair_work_cap": statuses["repair_work_cap"],
            "menu_complete": statuses["completed_declared_menu"],
            "strict_stops": statuses["found_strict_local_quote"],
            "other_stops": sum(
                v
                for k, v in statuses.items()
                if k
                not in (
                    "repair_work_cap",
                    "work_cap",
                    "completed_declared_menu",
                    "found_strict_local_quote",
                )
            ),
            "coverage": sum(bool(r["best_lower"]) for r in rows),
        }
    )
    return {
        **totals,
        **contrast([int(b["score"]) - int(r["score"]) for r, b in zip(rows, baseline)]),
    }


def execute(q, check):
    root = q / "policy"
    control = paired(read_rows(root / "history.tsv"))
    caprows = read_rows(root / "curve/history.tsv")
    baseline = [a["ordinary"] for a in control]
    methods = {m: [a[m] for a in control] for m in ("ordinary", "advance")}
    for mode in CAPS:
        methods[mode] = [r for r in caprows if r["method"] == mode]
    result = []
    for mode, rows in methods.items():
        require(
            len(rows) == 64
            and all(
                r["case"] == b["case"] and r["arrival"] == b["arrival"]
                for r, b in zip(rows, baseline)
            ),
            "unmatched starts",
        )
        relative = contrast(
            [
                int(a["score"]) - int(r["score"])
                for a, r in zip(methods["advance"], rows)
            ]
        )
        result.append(
            {
                "method": mode,
                "limit": "full",
                **price(rows, baseline),
                **{
                    "advance_" + k: relative[k]
                    for k in ("saving", "win", "tie", "loss")
                },
            }
        )
        for name in ("ordinary", "16M", "64M", "256M"):
            caps = [
                int(b["work"]) if name == "ordinary" else int(name[:-1]) * 1000000
                for b in baseline
            ]
            grouped = [
                (prefix(r, c), prefix(b, c)) for r, b, c in zip(rows, baseline, caps)
            ]
            deltas = [b[0] - x[0] for x, b in grouped]
            result.append(
                {
                    "method": mode,
                    "limit": name,
                    "score": sum(x[0] for x, _ in grouped),
                    "jobs": sum(x[1] for x, _ in grouped),
                    "work": sum(x[2] for x, _ in grouped),
                    "exposed": sum(x[1] > 0 for x, _ in grouped),
                    **contrast(deltas),
                }
            )
    path = root / "curve/summary.tsv"
    table(path, result, check=check or path.exists())
    for r in result:
        print(
            r["method"],
            r["limit"],
            r["score"],
            r["work"],
            r["saving"],
            r["win"],
            r["loss"],
        )
    print(len(result), digest(path))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    execute(args.archive.resolve(), args.check)
