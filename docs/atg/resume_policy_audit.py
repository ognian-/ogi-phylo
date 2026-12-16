"""Reconcile online receipts, cumulative charges and separately owned endpoints."""

from functools import lru_cache
from itertools import pairwise
from pathlib import Path

from directed_oracle import native, parse_tree
from frontier_actions import digest, ledger, read, require
from geo_actions_grade import checked_tree, replay
from response_work import SESSION, intake
from resume_policy_plan import PLAN
from resume_policy_roster import keep
from resume_policy_run import PROOF, VERIFY, WORK, location, purchase


@lru_cache(maxsize=12)
def basis(source, sha):
    path = Path(source)
    require(digest(path) == sha, "source bytes")
    g = native(path)
    leaves, _, _, _, _ = parse_tree(g, literal=True)
    return g.reference, leaves


def allocation(result, last, limit):
    """Match the actual partition and every billed component, including unused reserves."""
    settings = result["settings"]
    reserves = {
        label: limit // denominator
        for label, denominator in (
            ("intake_reserve", 6),
            ("chart_reserve", 12),
            ("membership_reserve", 24),
            ("publication_reserve", 48),
            ("trace_reserve", 96),
        )
    }
    reserves["producer_limit"] = limit - sum(reserves.values()) - PROOF - VERIFY
    require(
        all(settings[k] == v for k, v in reserves.items())
        and result["profile_work"] <= reserves["intake_reserve"]
        and last["producer_work"] <= reserves["producer_limit"]
        and all(
            last[k + "_work"] <= reserves[k + "_reserve"]
            for k in ("chart", "membership", "publication", "trace")
        ),
        "reserve overflow",
    )


def charges(run, events, states, result):
    commits = [e for e in states if e["event"] == "commit"]
    imported = run / "import"
    incoming = (
        sum(p.stat().st_size for p in imported.iterdir()) if imported.exists() else 0
    )
    require(
        result["profile_work"] == intake(run, events, commits) + incoming,
        "intake charge",
    )
    require(
        result["price_work"] == result["recovery_work"] == 0
        and not result.get("requests"),
        "unexpected price or recovery",
    )
    proofs = [p for p in events if p["event"] == "proof"]
    require(
        sum(p["work"] + p["guide_work"] for p in proofs)
        == result["fresh_proof_work"]
        <= PROOF
        and sum(p["verify_work"] for p in proofs)
        == result["fresh_verify_work"]
        <= VERIFY,
        "fresh proof debit",
    )
    accrued = incoming
    totals = []
    for event in events:
        if event["event"] == "profile":
            accrued += event["work"]
        if event["event"] in ("commit", "pending"):
            if event["event"] == "commit":
                folder = run / event["snapshot"]
                accrued += sum(
                    (folder / name).stat().st_size
                    for name in ("source.pb", "witness.pb", "trace.jsonl")
                )
            totals.append(accrued + sum(event[k] for k in SESSION))
            require(totals[-1] == event["online_used"], "unchecked checkpoint debit")
        if event["event"] == "proof":
            extra = event["work"] + event["guide_work"] + event["verify_work"]
            accrued += extra
            totals[-1] += extra
    expected = sum(states[-1][k] for k in SESSION) + sum(
        result[k] for k in ("fresh_proof_work", "fresh_verify_work", "profile_work")
    )
    require(
        expected == totals[-1] == result["online_used"]
        and all(x <= y for x, y in pairwise(totals)),
        "incomplete online accounting",
    )
    return totals


def frontier(job):
    """Report resumed work without double-charging the first tranche."""
    used = job.get("step_work", 0)
    saved = bool(job.get("step_saved", False))
    resumed = bool(job.get("step_resumed", False))
    require(
        0 <= used <= job["work"]
        and 0 <= job.get("step_publication", 0) <= job["publication_work"],
        "unreconciled step work",
    )
    return {
        "step_work": used,
        "step_gain": job.get("step_gain", 0),
        "step_publication": job.get("step_publication", 0),
        "step_saved": int(saved),
        "step_resumed": int(resumed),
        "step_reused": int(bool(job.get("step_reused", False))),
        "resumed_work": job["work"] - used if resumed else 0,
    }


def verified_prefix(folder, serial, job, src):
    path = folder / f"prefix-{serial:06}.pb"
    if not job.get("step_saved"):
        require(not path.exists(), "orphan checkpoint")
        return {"prefix": "", "prefix_sha": "", "prefix_ua": ""}
    g = native(path)
    leaves, _, _, score, ua = parse_tree(g, literal=True)
    require(
        (g.reference, leaves) == src
        and job["step_gain"] > 0
        and job["input_TOTAL"] - score == job["step_gain"]
        and job["offered_TOTAL"] <= score
        and job["verified"],
        "intermediate witness",
    )
    if job["step_reused"]:
        require((job["offered_TOTAL"], job["offered_UA"]) == (score, ua), "path reuse")
    return {"prefix": str(path), "prefix_sha": digest(path), "prefix_ua": ua}


def producer_rows(run, key, states, method, slice_jobs, src):
    _, cap, step = PLAN["schedules"][method]
    rows = []
    for i, stage in enumerate(states):
        if i:
            folder = run / stage["snapshot"]
            events = ledger(folder)
            jobs = [j for j in events if j["event"] == "enrichment-job"]
            require(len(jobs) <= slice_jobs, "oversized slice")
            for j in jobs:
                tr = frontier(j)
                if j["kind"] == "paths":
                    require(
                        0 <= j["work"] <= cap and tr["step_work"] <= step,
                        "path overshoot",
                    )
                rows.append(
                    {
                        **key,
                        "barrier": i,
                        "job": len(rows) + 1,
                        "kind": j["kind"],
                        "depth": j["depth"],
                        "generation": j["generation"],
                        "input": j["input_TOTAL"],
                        "offered": j.get("offered_TOTAL", ""),
                        "work": j["work"],
                        "publication_work": j["publication_work"],
                        "verified": int(bool(j.get("verified"))),
                        "offers": j["offers"],
                        "stop": j["stop"],
                        **tr,
                        **verified_prefix(folder, len(rows) + 1, j, src),
                    }
                )
        require(
            stage["jobs"] == len(rows)
            and stage["producer_work"] == sum(j["work"] for j in rows)
            and stage["publication_work"] == sum(j["publication_work"] for j in rows),
            "unmatched producer",
        )
    return rows


def retention(run, key, r, events, states, totals, receipt):
    proofs = {e["dir"]: e for e in receipt["evidence"]}
    owners = {
        e["snapshot"]: e["commit_sha256"] for e in states if e["event"] == "commit"
    }
    targets = {}
    for e in events:
        if e["event"] == "proof" and e["verified"]:
            item = proofs[e["dir"]]
            require(
                item["commit_sha256"] == owners[e["snapshot"]]
                and item["snapshot"] == e["snapshot"],
                "unbound proof",
            )
            if item["lower_bound"] is not None:
                candidate = item["lower_bound"], run / e["dir"], item["proof_sha256"]
                targets[e["snapshot"]] = keep(targets.get(e["snapshot"]), candidate)
    incumbent = (
        (int(r["lower"]), Path(r["owner"]), r["proof_sha"]) if r["lower"] else None
    )
    price = int(r["arrival"])
    owner = Path(r["tree"])
    checked = set()
    original = basis(r["source"], r["source_sha"])
    out = []
    for i, (state, work) in enumerate(zip(states, totals, strict=True)):
        if state["event"] == "commit":
            path = run / state["snapshot"] / "witness.pb"
            marker = (state["witness_sha256"], state["total"], state["ua"])
            if marker not in checked:
                checked_tree(path, original, state["total"], state["ua"])
                checked.add(marker)
            if state["total"] < price:
                price, owner = state["total"], path
        if i == len(states) - 1:
            best = receipt["best_checked"]
            path = run / "witness.pb"
            marker = (best["file_sha256"], best["TOTAL"], best["actual_UA"])
            if marker not in checked:
                checked_tree(path, original, best["TOTAL"], best["actual_UA"])
            if best["TOTAL"] < price:
                price, owner = best["TOTAL"], path
            require(price == best["TOTAL"], "lost terminal tree")
        incumbent = keep(incumbent, targets.get(state["snapshot"]))
        require(not incumbent or incumbent[0] <= price, "invalid bracket")
        out.append(
            {
                **key,
                "barrier": i,
                "jobs": state["jobs"],
                "event": state["event"],
                "snapshot": state["snapshot"],
                "generation": state["generation"],
                "score": price,
                "tree": str(owner),
                "tree_sha": digest(owner),
                "lower": incumbent[0] if incumbent else "",
                "owner": str(incumbent[1]) if incumbent else "",
                "proof_sha": incumbent[2] if incumbent else "",
                "work": work,
                "producer_work": state["producer_work"],
                "stop": state["stop"],
            }
        )
    return out


def audit(q, install, r, m, k, cpu):
    key = {"scope": r["scope"], "case": r["case"], "method": m, "slice": k}
    root = location(q, r, m, k)
    run = root / "run"
    solve, check = purchase(q, install, r, m, k, cpu, True)
    base = {
        **key,
        "arrival": int(r["arrival"]),
        "previous_lower": r["lower"],
        "prior": r["owner"],
        "common_work": int(r["common_work"]),
        "limit": WORK[r["scope"]],
        "result": solve["returncode"],
        "solve_cpu": solve["cpu_s"],
    }
    if check is None:
        return (
            {
                **base,
                "score": base["arrival"],
                "lower": r["lower"],
                "owner": r["owner"],
                "tree": r["tree"],
                "status": "unresolved",
            },
            [],
            [],
        )
    receipt = read(root / "check.stdout")
    result = read(run / "RESULT.json")
    events = ledger(run)
    states = [e for e in events if e["event"] in ("commit", "pending")]
    commits = [e for e in states if e["event"] == "commit"]
    searches = [e for e in events if e["event"] == "search"]
    replay(run, events, commits, result, receipt)
    require(
        receipt["scope"] == "all_topologies"
        and receipt["observations_sha256"] == r["alignment"]
        and receipt["reference_sha256"] == r["reference"],
        "basis",
    )
    require(
        digest(run / "source.pb") == r["source_sha"]
        and commits[0]["total"] == base["arrival"],
        "changed start",
    )
    if r["snapshot"]:
        require(
            digest(run / "import/COMMIT.txt") == r["commit"]
            and digest(run / "import/witness.pb") == r["literal"],
            "wrong restore",
        )
    require(
        len(states) == len(searches) + 1
        and states[0]["reason"] == "bootstrap"
        and all(c["reason"] == "search" for c in states[1:])
        and all(e["seed"] == PLAN["search_seed"] + i for i, e in enumerate(searches)),
        "unmatched schedule",
    )
    require(
        all(b["total"] <= a["total"] for a, b in pairwise(commits))
        and states[-1]["jobs"] <= PLAN["jobs"],
        "trajectory",
    )
    allocation(result, states[-1], base["limit"])
    totals = charges(run, events, states, result)
    require(
        totals[-1] <= base["limit"]
        and result["online_work"] == result["settings"]["online_work"] == base["limit"],
        "online cap",
    )
    jobs = producer_rows(run, key, states, m, k, basis(r["source"], r["source_sha"]))
    checkpoints = retention(run, key, r, events, states, totals, receipt)
    final = checkpoints[-1]
    paths = [j for j in jobs if j["kind"] == "paths"]
    row = {
        **base,
        "score": final["score"],
        "tree": final["tree"],
        "lower": final["lower"],
        "owner": final["owner"],
        "live_lower": receipt["lower_bound"],
        "live_upper": receipt["upper_bound"],
        "status": result["status"],
        "stop": result["stop"],
        "rounds": len(searches),
        "jobs": len(jobs),
        "paths": len(paths),
        "checked_paths": sum(j["verified"] for j in paths),
        "max_path_work": max((j["work"] for j in paths), default=0),
        "prefixes": sum(j["step_work"] > 0 for j in paths),
        **{
            field: sum(j[field] for j in paths)
            for field in (
                "step_work",
                "step_publication",
                "step_saved",
                "step_resumed",
                "step_reused",
                "resumed_work",
            )
        },
        "work": totals[-1],
        "all_work": totals[-1] + int(r["common_work"]),
        "proof_work": result["fresh_proof_work"],
        "verify_work": result["fresh_verify_work"],
        "profile_work": result["profile_work"],
        **{field: states[-1][field] for field in SESSION},
        "check_cpu": check["cpu_s"],
        "rss_kib": max(solve["rss_kib"], check["rss_kib"]),
        "receipt": digest(root / "check.stdout"),
    }
    return row, checkpoints, jobs
