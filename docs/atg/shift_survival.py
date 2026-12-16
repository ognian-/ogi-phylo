"""Pay for independent window admissions and continue ordinary search after wide."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from itertools import pairwise
from pathlib import Path

from construct_panel_snapshots import tree
from frontier_actions import digest, ledger, read, require, table
from geo_actions import affinity
from geo_actions_grade import checked_tree, replay
from shift_policy_audit import charges
from shift_policy_prefix import dispatch
from survive_predict import read_rows


def measure(q, spec, quote, cpu, check):
    case = spec["case"]
    mode = quote["mode"]
    root = q / "survival" / case / mode
    run = root / "run"
    dispatch(
        root,
        q / "window/install",
        spec,
        cpu,
        check,
        ["--construct", mode, "--paths-after", "5"],
        4,
    )
    receipt = read(root / "check.stdout")
    result = read(run / "RESULT.json")
    events = ledger(run)
    commits = [r for r in events if r["event"] == "commit"]
    proofs = replay(run, events, commits, result, receipt)
    (offer,) = [r for r in events if r["event"] == "construct"]
    require(
        offer["policy"] == mode
        and offer["status"] == quote["status"]
        and offer["work"] == int(quote["work"])
        and offer["terminal"] == int(quote["terminal"]),
        "proposal",
    )
    require(
        receipt["observations_sha256"] == spec["alignment"]
        and receipt["reference_sha256"] == spec["reference"],
        "basis",
    )
    _, basis, price, _, _ = tree(Path(spec["snapshot"]) / "witness.pb")
    active = offer["status"] == "offered"
    admitted = commits[int(active)]
    if active:
        donor = run / "construct-000000.pb"
        require(
            admitted["reason"] == "construct"
            and admitted["total"] <= offer["terminal"]
            and digest(donor) == quote["donor"],
            "offer",
        )
        require(tree(donor)[1:3] == (basis, offer["terminal"]), "donor")
    require(
        price == commits[0]["total"] == int(spec["admission"])
        and all(a["total"] >= b["total"] for a, b in pairwise(commits))
        and receipt["best_checked"]["TOTAL"] == commits[-1]["total"],
        "prices",
    )
    for row in commits:
        checked_tree(
            run / row["snapshot"] / "witness.pb", basis, row["total"], row["ua"]
        )
    totals = charges(run, events, commits, result, proofs)
    after = [r for r in commits if r["reason"] == "search"]
    require(len(after) == 4 and commits[-1]["jobs"] == 8, "incomplete")
    return {
        "case": case,
        "mode": mode,
        "before": price,
        "quoted": offer["terminal"],
        "offered": int(active),
        "accepted": int(active and admitted["accepted"]),
        "arrival": admitted["total"],
        **{f"job{2 * (i + 1)}": r["total"] for i, r in enumerate(after)},
        "lower": max((e["lower_bound"] for e in receipt["evidence"]), default=""),
        "proposal_work": offer["work"],
        "work": totals[-1] + offer["work"],
        "replay": digest(root / "check.stdout"),
        "terminal": digest(run / "witness.pb"),
    }


def study(q, cpus, check):
    specs = {r["case"]: r for r in read_rows(q / "policy/roster.tsv")}
    tasks = [
        (specs[r["case"][6:]], r)
        for r in read_rows(q / "window/prices.tsv")
        if r["case"].startswith("after-")
    ]
    require(len(tasks) == 256, "panel")

    def lane(i):
        result = []
        for spec, quote in tasks[i :: len(cpus)]:
            result.append(measure(q, spec, quote, cpus[i], check))
            if len(result) % 12 == 0:
                print(i, len(result), flush=True)
        return result

    with ThreadPoolExecutor(max_workers=len(cpus)) as pool:
        rows = [r for part in pool.map(lane, range(len(cpus))) for r in part]
    target = q / "survival/rows.tsv"
    table(
        target,
        sorted(rows, key=lambda r: (r["case"], r["mode"])),
        check=check or target.exists(),
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    study(args.archive.resolve(), affinity(args.cpus), args.check)
