"""Reconcile paired historical candidates with the current replay and exact owners."""

from itertools import pairwise
from pathlib import Path

from directed_oracle import native, parse_tree
from frontier_actions import digest, ledger, read, require
from geo_actions_grade import checked_tree, replay
from reach_policy_limits import history
from reach_policy_plan import PANELS, PLAN
from reach_policy_run import location, purchase
from response_work import SESSION
from resume_policy_audit import basis, charges, producer_rows, retention


def checked_offer(folder, event, original):
    path = Path(event["path"])
    require(path.parent == folder, "proposal belongs to a different barrier")
    obj = native(path)
    leaves, _, _, score, ua = parse_tree(obj, literal=True)
    require(
        (obj.reference, leaves) == original
        and event["TOTAL"] == score
        and event.get("actual_UA", ua) == ua,
        ("unverified literal", path),
    )
    return {"file": str(path), "sha": digest(path), "score": score, "ua": ua}


def offers(run, key, states, jobs, original):
    out = []
    job = membership = 0
    for barrier, state in enumerate(states):
        if not barrier:
            continue
        folder = run / state["snapshot"]
        batch = []
        for e in ledger(folder):
            if e["event"] in ("enrichment-offer", "enrichment-offer-screened"):
                batch.append(e)
            if e["event"] != "enrichment-job":
                continue
            j = jobs[job]
            job += 1
            screened = 0
            active = 0
            for index, a in enumerate(batch):
                checked = checked_offer(folder, a, original)
                skipped = a["event"] == "enrichment-offer-screened"
                screened += skipped
                membership += a.get("membership_work", 0)
                active += a.get("admitted", False)
                if not skipped:
                    require(
                        a["generation"] == a["start_generation"] + int(a["admitted"]),
                        "admission generation",
                    )
                out.append(
                    {
                        **key,
                        "barrier": barrier,
                        "job": job,
                        "kind": j["kind"],
                        "index": index,
                        **checked,
                        "screened": int(skipped),
                        "reason": a.get("reason", ""),
                        "admitted": int(a.get("admitted", False)),
                        "unchanged": int(a.get("unchanged", False)),
                        "refusal": a.get("refusal", ""),
                        "start": a.get("start_TOTAL", j["input"]),
                        "settled": a.get("settled_TOTAL", ""),
                        "membership_work": a.get("membership_work", 0),
                        "recombined": int(a.get("recombined_strict", False)),
                    }
                )
            require(
                len(batch) - (screened if j["kind"] == "exchange" else 0)
                == j["offers"],
                "unrecorded offer",
            )
            j.update(proposals=len(batch), screened=screened, admitted=active)
            if j["kind"] == "exchange" and j["verified"]:
                checked_tree(
                    folder / f"exchange-{job:06}.pb",
                    original,
                    e["offered_TOTAL"],
                    e["offered_UA"],
                )
            batch = []
        require(
            not batch and membership == state["membership_work"], "unmatched membership"
        )
    return out


def timing(key, events, states, checkpoints):
    searches = [e for e in events if e["event"] == "search"]
    spec = PANELS[key["panel"]]
    require(
        len(searches) + 1 == len(states) <= spec["rounds"] + 1
        and states[0]["reason"] == "bootstrap"
        and states[-1]["jobs"] <= spec["rounds"] * spec["slice"],
        "wrong number of searches",
    )
    for i, (state, search) in enumerate(zip(states[1:], searches, strict=True)):
        require(
            state["snapshot"] == search["dir"]
            and state["reason"] == "search"
            and search["seed"] == PLAN["seed"] + i
            and search["seconds"] <= PLAN["search_seconds"]
            and not search["guided"]
            and not search["restart"],
            "unmatched search",
        )
        elapsed = search["elapsed_ns"]
        checkpoints[i + 1].update(
            elapsed_ns=elapsed,
            seconds=search["seconds"],
            over_ns=max(elapsed - search["seconds"] * 1_000_000_000, 0),
        )


def checked_profiles(events, original, checkpoints):
    """Retain an earlier independently checked offer through any pending chart."""
    barrier = 0
    best = None
    for event in events:
        if event["event"] == "profile" and event["kind"] == "checked":
            path = Path(event["file"])
            if best is None or event["total"] < best[0]:
                best = event["total"], path, event["actual_ua"]
        if event["event"] in ("commit", "pending"):
            row = checkpoints[barrier]
            if best is not None and best[0] < row["score"]:
                checked_tree(best[1], original, best[0], best[2])
                row.update(score=best[0], tree=str(best[1]), tree_sha=digest(best[1]))
            require(
                digest(Path(row["tree"])) == row["tree_sha"]
                and digest(Path(row["owner"]) / "proof.txt") == row["proof_sha"]
                and int(row["lower"]) <= row["score"],
                "unbound checkpoint",
            )
            barrier += 1
    require(
        all(
            a["score"] >= b["score"] and int(a["lower"]) <= int(b["lower"])
            for a, b in pairwise(checkpoints)
        ),
        "lost record",
    )


def inspect(install, root, r, arm, panel, cpu, *, budget=None, run_call=purchase):
    folder = location(root, r, arm, panel)
    run = folder / "run"
    key = {"panel": panel, "case": r["case"], "arm": arm}
    solve, check = run_call(install, root, r, arm, panel, cpu, True)
    base = {
        **key,
        "arrival": int(r["arrival"]),
        "prior": int(r["lower"]),
        "cap": PANELS[panel]["cap"] if budget is None else budget,
        "solve": solve["returncode"],
        "replay": check["returncode"] if check else "",
        "solve_cpu": solve["cpu_s"],
        "check_cpu": check["cpu_s"] if check else "",
        "rss_kib": max(solve["rss_kib"], check["rss_kib"] if check else 0),
        "wall_ns": solve["wall_ns"],
        "solve_over_ns": max(0, solve["wall_ns"] - PLAN["seconds"] * 1_000_000_000),
    }
    if not check or check["returncode"]:
        row = {
            **base,
            "score": base["arrival"],
            "lower": base["prior"],
            "tree": r["tree"],
            "owner": r["owner"],
            "stop": "failed_dispatch",
            "error": (folder / ("check.stderr" if check else "solve.stderr"))
            .read_text()[-500:]
            .strip(),
        }
        return row, [], [], [], []
    receipt = read(folder / "check.stdout")
    result = read(run / "RESULT.json")
    events = ledger(run)
    states = [e for e in events if e["event"] in ("commit", "pending")]
    commits = [e for e in states if e["event"] == "commit"]
    replay(run, events, commits, result, receipt)
    require(
        receipt["scope"] == "all_topologies"
        and receipt["observations_sha256"] == r["alignment"]
        and receipt["reference_sha256"] == r["reference"]
        and digest(run / "source.pb") == r["source_sha"]
        and commits[0]["total"] == base["arrival"]
        and result["online_work"] == base["cap"],
        "wrong input or bound",
    )
    totals = charges(run, events, states, result)
    literal_basis = {**r, "source": r["tree"], "source_sha": r["literal"]}
    original = basis(r["tree"], r["literal"])
    jobs = producer_rows(run, key, states, "resume", PANELS[panel]["slice"], original)
    snapshots = retention(run, key, literal_basis, events, states, totals, receipt)
    checked_profiles(events, original, snapshots)
    timing(key, events, states, snapshots)
    trace = history(run, key, events, result, states, jobs, snapshots, budget=budget)
    candidates = offers(run, key, states, jobs, original)
    final = snapshots[-1]
    require(final["score"] == receipt["best_checked"]["TOTAL"], "lost terminal tree")
    row = {
        **base,
        **{
            k: final[k]
            for k in (
                "score",
                "tree",
                "tree_sha",
                "lower",
                "owner",
                "proof_sha",
                "work",
                "jobs",
                "generation",
            )
        },
        **{k: states[-1][k] for k in SESSION},
        "same_start": int(commits[0]["witness_sha256"] == r["literal"]),
        "initial_nodes": commits[0]["nodes"],
        "initial_edges": commits[0]["edges"],
        "status": result["status"],
        "stop": result["stop"],
        "rounds": len(states) - 1,
        "pending": int(result["pending"]),
        "live_lower": receipt["lower_bound"],
        "profile_work": result["profile_work"],
        "proof_work": result["fresh_proof_work"],
        "verify_work": result["fresh_verify_work"],
        "transfers": len(trace),
        "to_producer": sum(e["to_producer"] for e in trace),
        "regional": sum(j["kind"] == "regional" for j in jobs),
        "exchange": sum(j["kind"] == "exchange" for j in jobs),
        "regional_work": sum(j["work"] for j in jobs if j["kind"] == "regional"),
        "exchange_work": sum(j["work"] for j in jobs if j["kind"] == "exchange"),
        "proposals": len(candidates),
        "admitted": sum(e["admitted"] for e in candidates),
        "screened": sum(e["screened"] for e in candidates),
        "refused": sum(bool(e["refusal"]) for e in candidates),
        "strict": sum(e["score"] < e["start"] for e in candidates),
        "recombined": sum(e["recombined"] for e in candidates),
        "search_over_count": sum(s.get("over_ns", 0) > 0 for s in snapshots),
        "search_max_over_ns": max(s.get("over_ns", 0) for s in snapshots),
        "native_wall_ns": result["wall_ns"],
        "receipt_sha": digest(folder / "check.stdout"),
    }
    return row, snapshots, jobs, candidates, trace
