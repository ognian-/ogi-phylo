"""Restart from each matching grammar and submit the two literal exploratory donors."""

import argparse
from itertools import pairwise
from pathlib import Path

import geo_panel as ep
from construct_panel_donors import lanes
from frontier_actions import digest, ledger, read, require, table
from geo_actions import affinity
from geo_actions_grade import checked_tree, replay
from phase_tie_repair import snapshot
from shift_policy_audit import charges, check_clock
from shift_policy_prefix import dispatch
from survive_predict import read_rows


def purchase(q, row, spec, cpu, check):
    root = q / "spectral/unseen" / row["case"]
    for k in ("neutral", "child"):
        require(digest(Path(row[k])) == row[k + "_sha"], "donor changed")
    calls = dispatch(
        root,
        q / "active-build/install",
        spec,
        cpu,
        check,
        ["--donor", row["neutral"], "--donor", row["child"], "--paths-after", "5"],
        4,
    )
    receipt = read(root / "check.stdout")
    run = root / "run"
    result = read(run / "RESULT.json")
    events = ledger(run)
    commits = [e for e in events if e["event"] == "commit"]
    proofs = replay(run, events, commits, result, receipt)
    _, basis, price = snapshot(Path(spec["snapshot"]) / "witness.pb")
    require(
        digest(run / "import/COMMIT.txt") == spec["commit"]
        and digest(run / "import/witness.pb") == spec["literal"]
        and digest(run / "source.pb") == spec["source_sha"]
        and receipt["scope"] == "all_topologies"
        and receipt["observations_sha256"] == spec["alignment"]
        and receipt["reference_sha256"] == spec["reference"],
        "wrong basis",
    )
    require(
        [c["reason"] for c in commits]
        == ["bootstrap", "donor", "donor", *(["search"] * 4)]
        and all(a["total"] >= b["total"] for a, b in pairwise(commits))
        and price == int(row["before"]) == commits[0]["total"]
        and commits[2]["total"] <= int(row["price"])
        and commits[-1]["jobs"] == 8
        and result["searches"] == 4
        and not result["pending"]
        and receipt["best_checked"]["TOTAL"] == commits[-1]["total"]
        and digest(run / "witness.pb") == receipt["best_checked"]["file_sha256"],
        "wrong trajectory",
    )
    for j, key in enumerate(("neutral", "child")):
        require(
            digest(run / f"donor-{j:06}.pb") == row[key + "_sha"]
            # Import can reserialize the donor. Require identical canonical named
            # topology, observations, reference and price as well as input bytes.
            and snapshot(run / commits[j + 1]["snapshot"] / "donor.pb")
            == snapshot(Path(row[key])),
            "wrong input",
        )
    for c in commits:
        checked_tree(run / c["snapshot"] / "witness.pb", basis, c["total"], c["ua"])
    jobs = [
        j
        for c in commits[3:]
        for j in ledger(run / c["snapshot"])
        if j["event"] == "enrichment-job"
    ]
    require(
        len(jobs) == 8 and sum(j["work"] for j in jobs) == commits[-1]["producer_work"],
        "jobs",
    )
    check_clock("ordinary", jobs)
    costs = charges(run, events, commits, result, proofs)
    return {
        "case": row["case"],
        "before": price,
        "quoted": row["price"],
        "tie_arrival": commits[1]["total"],
        "accepted": int(commits[2]["accepted"]),
        "arrival": commits[2]["total"],
        **{f"search{i}": c["total"] for i, c in enumerate(commits[3:], 1)},
        "score": commits[-1]["total"],
        "best_lower": receipt["lower_bound"],
        "work": costs[-1],
        "producer_work": commits[-1]["producer_work"],
        "cpu_s": calls[0]["cpu_s"],
        "check_s": calls[1]["cpu_s"],
        "peak_kib": max(c["rss_kib"] for c in calls),
        "receipt": digest(root / "check.stdout"),
    }


def collect(q, cpus, check):
    root = q / "spectral"
    lock = read(root / "unseen.json")
    ep.require_pins(root, lock["inputs"])
    ep.require_pins(root, lock["files"])
    install = q / "active-build/install"
    paths = [
        root / "unseen.json",
        install / "bin/larch3",
        install / "share/larch3/larch3_joint_replay.py",
        Path(__file__),
        Path(__file__).with_name("shift_policy_prefix.py"),
        Path(__file__).with_name("shift_policy_audit.py"),
    ]
    inputs = {"paid-lock.json": ep.encode({str(p): digest(p) for p in paths})}
    ep.publish(root, inputs, check or (root / "paid-lock.json").exists())
    specs = {r["case"]: r for r in read_rows(q / "policy/roster.tsv")}
    tasks = [r for r in read_rows(root / "unseen.tsv") if r["status"] == "offer"]
    data = lanes(
        tasks, cpus, lambda row, cpu: purchase(q, row, specs[row["case"]], cpu, check)
    )
    path = root / "paid.tsv"
    table(path, data, check=check or path.exists())
    print(len(data), digest(path))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--cpus", required=True)
    args = cli.parse_args()
    collect(args.archive.resolve(), affinity(args.cpus), args.check)
