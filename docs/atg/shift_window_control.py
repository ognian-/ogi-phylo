"""Audit ordinary search on the same installation as the shifted windows."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from frontier_actions import require, table
from geo_actions import affinity
from shift_policy_audit import inspect
from shift_policy_prefix import dispatch
from survive_predict import read_rows


def measure(q, cpus, check):
    specs = read_rows(q / "policy/roster.tsv")
    baseline = {
        r["case"]: r
        for r in read_rows(q / "policy/history.tsv")
        if r["method"] == "ordinary"
    }
    require(len(baseline) == len(specs) == 64, "roster")

    def lane(idx):
        result = []
        for spec in specs[idx :: len(cpus)]:
            case = spec["case"]
            directory = q / "survival" / case / "ordinary"
            calls = dispatch(
                directory,
                q / "window/install",
                spec,
                cpus[idx],
                check,
                ["--paths-after", "5"],
                4,
            )
            current = inspect(directory, spec, "ordinary", calls)
            old = baseline[case]
            for key in (
                "arrival",
                "jobs",
                "score",
                "witness_sha",
                "producers",
                "producer_work",
                "search1",
                "search2",
                "search3",
            ):
                require(
                    str(current[key]) == old[key], (case, key, current[key], old[key])
                )
            result.append(current)
        return result

    with ThreadPoolExecutor(max_workers=len(cpus)) as pool:
        rows = [r for part in pool.map(lane, range(len(cpus))) for r in part]
    out = q / "survival/ordinary.tsv"
    table(out, sorted(rows, key=lambda r: r["case"]), check=check or out.exists())
    for k in (
        "producer_work",
        "proof_work",
        "verify_work",
        "profile_work",
        "work",
        "best_lower",
    ):
        print(
            k,
            sum(int(v[k] or 0) for v in rows),
            sum(int(v[k] or 0) for v in baseline.values()),
        )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    measure(args.archive.resolve(), affinity(args.cpus), args.check)
