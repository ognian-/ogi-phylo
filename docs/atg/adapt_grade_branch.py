"""Reconstruct action charges and checked scores from native call artifacts.

The solver and external verifier have already run. This independent pass reads
the stored results, proof bytes and execution ledgers without rerunning timers.
"""

from flow_lineage import topology
from frontier_actions import digest, ledger, read, require

SESSION = (
    "chart_work",
    "membership_work",
    "publication_work",
    "producer_work",
    "trace_work",
)


def match(record, wanted):
    for k, v in wanted.items():
        expected = "" if v is None else str(v)
        require(record[k] == expected, ("branch mismatch", k, record[k], v))


def check_proofs(folder, events, snapshots, receipt):
    records = {e["dir"]: e for e in receipt["evidence"]}
    require(
        len(records) == len(receipt["evidence"]) == receipt["proofs"], "repeated proof"
    )
    lowers = []
    uppers = []
    for event in events:
        if not event["verified"]:
            continue
        name = event["dir"]
        proof = records.pop(name)
        s = snapshots[event["snapshot"]]
        require(
            all(
                proof[k] == event[k] for k in ("lower_bound", "upper_bound", "snapshot")
            )
            and proof["commit_sha256"] == s["commit_sha256"]
            and proof["source_file_sha256"] == s["source_sha256"]
            and proof["witness_file_sha256"] == s["witness_sha256"]
            and proof["proof_sha256"] == digest(folder / name / "proof.txt"),
            "incorrect proof owner",
        )
        if event["lower_bound"] is not None:
            lowers.append(event["lower_bound"])
        if event["upper_bound"] is not None:
            uppers.append(event["upper_bound"])
    require(not records, "unmatched proof")
    require(
        receipt["lower_bound"] == max(lowers, default=None)
        and receipt["upper_bound"] == min(uppers, default=None),
        "wrong endpoint aggregation",
    )


def inspect(base, record, plan, jobs):
    folder = base / "run"
    key = record["case"] + "/" + record["candidate_id"]
    job = plan["jobs"][key]
    inputs = [*job["prefix"], *job["actions"], job["next"]]
    require(len(job["prefix"]) == 4, "inconsistent prefix")
    for i, src in enumerate(inputs):
        target = folder / ("source.pb" if not i else f"donor-{i - 1:06}.pb")
        require(digest(target) == plan["pins"][src], "incorrect source")
    solve, check = read(base / "solve.json"), read(base / "check.json")
    opts = list(plan["settings"])
    opts[opts.index("--slice-jobs") + 1] = str(jobs)
    command = [
        plan["exe"],
        "joint",
        "--shared-grammar",
        "--source",
        inputs[0],
        "--out",
        str(folder),
        *opts,
        "--proof-total-work",
        "1250000",
        "--verify-total-work",
        "7000000",
        *(word for path in inputs[1:] for word in ("--donor", path)),
    ]
    require(
        solve["returncode"] in (0, 3)
        and check["returncode"] == 0
        and solve["argv"][-len(command) :] == command
        and check["argv"][-5:]
        == ["-B", plan["helper"], str(folder), "--larch3", plan["exe"]]
        and min(solve["cpu_s"], check["cpu_s"]) > 0,
        "failed or incorrect process",
    )
    result = read(folder / "RESULT.json")
    receipt = read(base / "check.stdout")
    events = ledger(folder)
    commits = [e for e in events if e["event"] == "commit"]
    snapshots = {e["snapshot"]: e for e in commits}
    profiles = [e for e in events if e["event"] == "profile"]
    proofs = [e for e in events if e["event"] == "proof"]
    require(
        len(commits) == len(snapshots) == len(inputs) + 4 == receipt["grammar_commits"]
        and [c["reason"] for c in commits]
        == ["bootstrap"] + ["donor"] * (len(inputs) - 1) + ["search"] * 4
        and [e["jobs"] for e in commits[-5:]] == [i * jobs for i in range(5)]
        and result["settings"]["slice_jobs"] == jobs
        and result["searches"] == 4,
        "improper continuation",
    )
    for k in ("reference_sha256", "observations_sha256"):
        require(
            {p[k] for p in profiles} == {result[k]} == {receipt[k]},
            "different observations",
        )
    check_proofs(folder, proofs, snapshots, receipt)
    final = commits[-1]
    best = receipt["best_checked"]
    require(
        best["TOTAL"] == final["total"] == result["best_checked"]["TOTAL"]
        and best["file_sha256"] == digest(folder / "witness.pb")
        and best["actual_UA"] == final["ua"]
        and receipt["scope"] == "all_topologies",
        "incorrect witness",
    )
    charge = {
        **{k: final[k] for k in SESSION},
        "proof_work": sum(p["work"] + p["guide_work"] for p in proofs),
        "verify_work": sum(p["verify_work"] for p in proofs),
        "profile_work": sum(p["work"] for p in profiles)
        + sum(
            (folder / s / f).stat().st_size
            for s in snapshots
            for f in ("source.pb", "witness.pb", "trace.jsonl")
        ),
        **{k: result[k] for k in ("recovery_work", "price_work")},
    }
    require(
        all(type(v) is int and v >= 0 for v in charge.values())
        and 0 < sum(charge.values()) <= 16_000_000
        and charge["proof_work"] == result["fresh_proof_work"] <= 1_250_000
        and charge["verify_work"] == result["fresh_verify_work"] <= 7_000_000
        and charge["profile_work"] == result["profile_work"],
        "unreconciled work",
    )
    match(
        record,
        {
            **charge,
            "work": sum(charge.values()),
            "prefix": commits[3]["total"],
            "prefix_sha": commits[3]["source_sha256"],
            "action": commits[-6]["total"],
            "arrival": commits[-5]["total"],
            "arrival_sha": commits[-5]["witness_sha256"],
            **{f"search{i}": s["total"] for i, s in enumerate(commits[-4:], 1)},
            "score": best["TOTAL"],
            "literal": best["TOTAL"],
            "ua": best["actual_UA"],
            "output_sha": best["literal_sha256"],
            "floor": receipt["lower_bound"],
            "upper": receipt["upper_bound"],
            "proofs": receipt["proofs"],
            "attempts": len(proofs),
            "solve_cpu": solve["cpu_s"],
            "check_cpu": check["cpu_s"],
        },
    )
    witness = folder / commits[-6]["snapshot"] / "witness.pb"
    require(
        digest(witness) == commits[-6]["witness_sha256"], "changed pre-arrival tree"
    )
    return (receipt["observations_sha256"], receipt["reference_sha256"]), topology(
        witness.read_bytes()
    )[1]
