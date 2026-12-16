"""Exploratory matched repricing of the same pre-search owner at the larger replay allowance."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from frontier_actions import digest, read, require, table
from geo_actions import affinity
from resume_policy_plan import PLAN
from resume_policy_run import launch
from resume_policy_terminal import certify
from survive_predict import read_rows


def owner(base, exe, r, cpu, check):
    path = Path(r["snapshot"]) / "source.pb"
    row = {
        "case": r["case"],
        "source": str(path),
        "owner_sha": digest(path),
        "tree": r["tree"],
        "literal_sha": r["literal"],
        "score": int(r["arrival"]),
        "source_total": int(r["arrival"]),
        "alignment": r["alignment"],
        "reference": r["reference"],
        "prior": r["lower"],
    }
    key = (r["case"], row["owner_sha"], r["literal"])
    [checked] = certify(base, exe, key, [row], cpu, check)
    return checked


def execute(q, cpus, check):
    base = q / "policy/fresh"
    install = Path(read(base / "launch.json")["install"])
    owners = launch(q, install, "fresh", True)

    def lane(i):
        return [
            owner(base / "control", install / "bin/larch3", r, cpus[i], check)
            for r in owners[i :: len(cpus)]
        ]

    with ThreadPoolExecutor(max_workers=len(cpus)) as pool:
        out = [r for group in pool.map(lane, range(len(cpus))) for r in group]
    out.sort(key=lambda r: r["case"])
    path = base / "control.tsv"
    table(path, out, check=check or path.exists())
    print(len(out), "starting receipts", digest(path), flush=True)
    controls = {r["case"]: r for r in out}
    terminal = read_rows(base / "terminal.tsv")
    matched = []
    for row in terminal:
        initial = controls[row["case"]]
        for col in ("alignment", "reference", "prior"):
            require(initial[col] == row[col], "changed initial basis")
        require(
            initial["terminal_status"] == row["terminal_status"] == "verified",
            "cannot compare missing receipts",
        )
        start = int(initial["terminal_lower"])
        stop = int(row["terminal_lower"])
        prior = int(row["prior"])
        matched.append(
            {
                "case": row["case"],
                "method": row["method"],
                "slice": row["slice"],
                "prior": prior,
                "start": start,
                "end": stop,
                "shift": stop - start,
                "prior_delta": max(start, prior) - prior,
                "added": max(0, stop - max(prior, start)),
                "start_verify": initial["verification"],
                "terminal_verify": row["verification"],
                "start_proof": initial["proof_sha"],
                "terminal_proof": row["proof_sha"],
            }
        )
    path = base / "matched.tsv"
    table(path, matched, check=check or path.exists())
    print(len(matched), "comparisons", digest(path))
    for m in PLAN["schedules"]:
        subset = [r for r in matched if r["method"] == m and r["slice"] == "1"]
        print(
            m,
            "prior delta",
            sum(r["prior_delta"] for r in subset),
            "wins ties losses",
            *(
                sum((r["shift"] > 0) - (r["shift"] < 0) == v for r in subset)
                for v in (1, 0, -1)
            ),
            "sum",
            sum(r["shift"] for r in subset),
            "retained extra",
            sum(r["added"] for r in subset),
        )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    execute(args.archive.resolve(), affinity(args.cpus), args.check)
