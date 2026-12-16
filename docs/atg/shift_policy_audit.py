"""Reconcile native restart, producer clocks, receipts and cumulative checkpoint costs."""

from itertools import pairwise
from pathlib import Path

from frontier_actions import digest, ledger, read, require
from geo_actions_grade import checked_tree, replay
from phase_tie_repair import snapshot
from response_work import SESSION, intake
from shift_policy_plan import PLAN
from shift_policy_run import POS


def menu(arm):
    jobs = [
        "pure0",
        "paid0",
        "repair0",
        "paid1",
        "repair1",
        "regional0",
        "paid2",
        "repair2",
    ]
    if POS[arm] != "off":
        jobs.insert(int(POS[arm]), "paths3")
    return jobs


def check_clock(arm, jobs):
    cursor = 0
    generation = None
    order = menu(arm)
    for job in jobs:
        if job["generation"] != generation:
            cursor = 0
            generation = job["generation"]
        require(
            cursor < len(order) and order[cursor] == job["kind"] + str(job["depth"]),
            "wrong producer order",
        )
        cursor += 1


def charges(run, events, commits, result, proofs):
    incoming = sum(f.stat().st_size for f in (run / "import").iterdir())
    require(
        result["profile_work"] == intake(run, events, commits) + incoming,
        "profile charge",
    )
    require(
        result["price_work"] == result["recovery_work"] == 0
        and not result.get("requests"),
        "unexpected price or recovery",
    )
    require(
        sum(p["work"] + p["guide_work"] for p in proofs)
        == result["fresh_proof_work"]
        <= PLAN["settings"]["production"]
        and sum(p["verify_work"] for p in proofs) == result["fresh_verify_work"]
        and all(p["verify_work"] <= PLAN["settings"]["verification"] for p in proofs),
        "proof charge",
    )
    totals = []
    accrued = incoming
    for event in events:
        if event["event"] == "profile":
            accrued += event["work"]
        if event["event"] == "commit":
            files = run / event["snapshot"]
            accrued += sum(
                (files / f).stat().st_size
                for f in ("source.pb", "witness.pb", "trace.jsonl")
            )
            totals.append(accrued + sum(event[k] for k in SESSION))
        if event["event"] == "proof":
            extra = event["work"] + event["guide_work"] + event["verify_work"]
            accrued += extra
            totals[-1] += extra
    expected = sum(commits[-1][k] for k in SESSION) + sum(
        result[k] for k in ("fresh_proof_work", "fresh_verify_work", "profile_work")
    )
    require(
        expected == totals[-1] and all(x <= y for x, y in pairwise(totals)),
        "incomplete cost",
    )
    return totals


def inspect(root, spec, arm, calls):
    run = root / "run"
    receipt = read(root / "check.stdout")
    result = read(run / "RESULT.json")
    events = ledger(run)
    commits = [e for e in events if e["event"] == "commit"]
    searches = [e for e in events if e["event"] == "search"]
    proofs = replay(run, events, commits, result, receipt)
    require(
        digest(run / "source.pb") == spec["source_sha"]
        and digest(run / "import/COMMIT.txt") == spec["commit"]
        and digest(run / "import/witness.pb") == spec["literal"],
        "different starting state",
    )
    require(
        receipt["scope"] == "all_topologies"
        and receipt["observations_sha256"] == spec["alignment"]
        and receipt["reference_sha256"] == spec["reference"],
        "basis",
    )
    _, basis, price = snapshot(Path(spec["snapshot"]) / "witness.pb")
    require(
        price == int(spec["admission"]) == commits[0]["total"]
        and receipt["best_checked"]["TOTAL"] == commits[-1]["total"],
        "scores",
    )
    require(
        commits[0]["reason"] == "bootstrap"
        and all(c["reason"] == "search" for c in commits[1:])
        and 1 + len(searches) == len(commits) <= 5,
        "commit sequence",
    )
    require(
        all(x["total"] >= y["total"] for x, y in pairwise(commits))
        and all(
            e["seed"] == PLAN["settings"]["seed"] + i for i, e in enumerate(searches)
        ),
        "unmatched trajectories",
    )
    require(
        all(
            p["commit_sha256"]
            == next(
                c["commit_sha256"] for c in commits if c["snapshot"] == p["snapshot"]
            )
            for p in receipt["evidence"]
        ),
        "owner",
    )
    totals = charges(run, events, commits, result, proofs)
    jobs = []
    stages = {}
    for i, c in enumerate(commits):
        folder = run / c["snapshot"]
        checked_tree(folder / "witness.pb", basis, c["total"], c["ua"])
        if i:
            recent = [e for e in ledger(folder) if e["event"] == "enrichment-job"]
            require(len(recent) <= 2 and recent, "invalid slice")
            jobs += recent
        require(
            c["jobs"] == len(jobs)
            and c["producer_work"] == sum(j["work"] for j in jobs)
            and c["publication_work"] == sum(j["publication_work"] for j in jobs),
            "producer charge",
        )
        stages.update(
            {
                f"search{i}": c["total"],
                f"producer{i}": c["producer_work"],
                f"work{i}": totals[i],
                f"generation{i}": c["generation"],
                f"jobs{i}": c["jobs"],
            }
        )
    check_clock(arm, jobs)
    initial = next(
        (e for e in receipt["evidence"] if e["snapshot"] == commits[0]["snapshot"]), {}
    )
    final = commits[-1]
    resultrow = {
        "seed": spec.get("seed", PLAN["seed"]),
        "case": spec["case"],
        "candidate_id": spec["candidate_id"],
        "method": arm,
        "position": POS[arm],
        "arrival": price,
        **stages,
        "score": final["total"],
        "jobs": len(jobs),
        "rounds": len(searches),
        "stop": result["stop"],
        "floor": initial.get("lower_bound"),
        "upper": initial.get("upper_bound"),
        "best_lower": receipt["lower_bound"],
        "best_upper": receipt["upper_bound"],
        "work": totals[-1],
        "producer_work": final["producer_work"],
        "chart_work": final["chart_work"],
        "proof_work": result["fresh_proof_work"],
        "verify_work": result["fresh_verify_work"],
        "profile_work": result["profile_work"],
        "paths": sum(j["kind"] == "paths" for j in jobs),
        "paths_work": sum(j["work"] for j in jobs if j["kind"] == "paths"),
        "path_offers": sum(j["offers"] for j in jobs if j["kind"] == "paths"),
        "producers": ",".join(j["kind"] + str(j["depth"]) for j in jobs),
        "ledger": str(run / "LEDGER.jsonl"),
        "receipt": digest(root / "check.stdout"),
        "terminal": final["snapshot"],
        "commit": final["commit_sha256"],
        "source_sha": final["source_sha256"],
        "witness_sha": final["witness_sha256"],
        "solve_cpu": calls[0]["cpu_s"],
        "check_cpu": calls[1]["cpu_s"],
        "rss_kib": max(c["rss_kib"] for c in calls),
        "retained_peak": result["retained_peak_bytes"],
    }
    return resultrow
