"""Reconcile each completed restart, including its import, proof owners, literal and producer visits."""

import argparse
import time
from itertools import pairwise
from pathlib import Path

from directed_oracle import native, parse_tree
from foundry_panel_runs import BASE, CASES, EXPOSE
from frontier_actions import digest, ledger, read, require, table
from geo_actions_grade import checked_tree, replay
from realize_actions import SESSION
from shift_policy_audit import charges
from survive_predict import read_rows


def trace(folder, commit, before, n, pair):
    score = before
    obs = []
    offers = []
    screened = 0
    for event in ledger(folder):
        kind = event["event"]
        if kind == "enrichment-offer":
            offers.append(event)
        if kind == "enrichment-offer-screened":
            require(event["reason"] == "retention_allowance", "unknown screening")
            screened += 1
        if kind != "enrichment-job":
            continue
        require(
            event["input_TOTAL"] == score and event["offers"] == len(offers) + screened,
            ("job baseline", folder),
        )
        for o in offers:
            require(o["start_TOTAL"] == score, "wrong offer source")
            if "path" in o:
                path = Path(o["path"])
                require(path.parent == folder and path.is_file(), "missing offer")
            if o.get("settled"):
                score = o["settled_TOTAL"]
        obs.append(
            {
                "job": n + len(obs) + 1,
                "pair": pair,
                "kind": event["kind"],
                "depth": event["depth"],
                "generation": event["generation"],
                "start": event["input_TOTAL"],
                "end": score,
                "gain": event["input_TOTAL"] - score,
                "offers": event["offers"],
                "admitted": sum(int(o["admitted"]) for o in offers),
                "screened": screened,
                "work": event["work"],
                "publication_work": event["publication_work"],
                "wall_ns": event["wall_ns"],
                "method": event.get("method", ""),
                "path_joins": event.get("path_joins", 0),
                "stop": event["stop"],
            }
        )
        offers = []
        screened = 0
    require(
        not offers and not screened and score == commit["total"],
        ("unsettled offers", folder),
    )
    return obs


def clock(after, jobs):
    order = [
        "pure0",
        "paid0",
        "repair0",
        "paid1",
        "repair1",
        "regional0",
        "paid2",
        "repair2",
    ]
    if str(after) != "off":
        order.insert(int(after), "paths3")
    pointer = 0
    for i, job in enumerate(jobs):
        if i and job["generation"] != jobs[i - 1]["generation"]:
            if jobs[i - 1]["gain"] or job["pair"] != jobs[i - 1]["pair"]:
                pointer = 0
            else:
                require(
                    jobs[i - 1]["admitted"], "neutral generation jump without producer"
                )
        require(order[pointer] == job["kind"] + str(job["depth"]), ("cursor", jobs))
        pointer += 1


def segment(folder, source, previous, basis):
    run = folder / "run"
    result = read(run / "RESULT.json")
    receipt = read(folder / "check.stdout")
    events = ledger(run)
    commits = [e for e in events if e["event"] == "commit"]
    searches = [e for e in events if e["event"] == "search"]
    proposals = [e for e in events if e["event"] == "construct"]
    proofs = replay(run, events, commits, result, receipt)
    settings = result["settings"]
    require(
        settings["proof_work"] == settings["proof_total_work"] == 3000000
        and settings["verify_work"] == 120000000
        and settings["proof_preflight"]
        and settings["seed"] == 788039
        and not result["pending"],
        "different funding",
    )
    require(
        digest(run / "source.pb") == source["source_sha"]
        and digest(run / "import/COMMIT.txt") == digest(previous / "COMMIT.txt")
        and digest(run / "import/witness.pb") == digest(previous / "witness.pb"),
        ("import", folder),
    )
    require(
        receipt["scope"] == "all_topologies"
        and receipt["reference_sha256"] == source["reference"]
        and receipt["observations_sha256"] == source["alignment"],
        "wrong proof identity",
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
    require(
        commits[0]["reason"] == "bootstrap"
        and all(c["total"] >= d["total"] for c, d in pairwise(commits))
        and receipt["best_checked"]["TOTAL"] == commits[-1]["total"],
        "nonmonotone commit",
    )
    require(
        len(searches) == result["searches"]
        and all(
            e["seed"] == 788039 + i and e["exact"] and not e["guided"]
            for i, e in enumerate(searches)
        ),
        "unmatched search",
    )
    quote = sum(e["work"] for e in proposals)
    costs = charges(run, events, commits, result, proofs)
    jobs = []
    checkpoints = []
    admission = None
    pair = 0
    for i, c in enumerate(commits):
        child = run / c["snapshot"]
        checked_tree(child / "witness.pb", basis, c["total"], c["ua"])
        if c["reason"] == "search":
            pair += 1
            require(searches[pair - 1]["dir"] == c["snapshot"], "missing search")
            jobs += trace(child, c, commits[i - 1]["total"], len(jobs), pair)
        else:
            require(not pair, "late admission")
            admission = c["total"]
        require(
            c["jobs"] == len(jobs)
            and c["producer_work"] == sum(j["work"] for j in jobs)
            and c["publication_work"] == sum(j["publication_work"] for j in jobs),
            "producer charge",
        )
        checkpoints.append(
            {
                "snapshot": c["snapshot"],
                "reason": c["reason"],
                "price": c["total"],
                "jobs": len(jobs),
                "work": costs[i] + quote,
                "sha": c["commit_sha256"],
                "nodes": c["nodes"],
                "edges": c["edges"],
            }
        )
    clock(settings["paths_after"], jobs)
    require(
        pair == len(searches) == settings["rounds"]
        and len(jobs) == pair * settings["slice_jobs"],
        "incomplete segment",
    )
    summary = {
        "before": commits[0]["total"],
        "admission": admission,
        "score": commits[-1]["total"],
        "proofs": receipt["proofs"],
        "lower": receipt["lower_bound"],
        "work": checkpoints[-1]["work"],
        "profile_work": result["profile_work"],
        "proof_work": result["fresh_proof_work"],
        "verify_work": result["fresh_verify_work"],
        "construct_work": quote,
        "construct_status": proposals[0]["status"] if proposals else "",
        **{k: commits[-1][k] for k in SESSION},
    }
    return summary, checkpoints, jobs, child


def requests(q):
    root = q / "panel"
    assignments = read_rows(root / "guided-map.tsv")
    for s in read_rows(root / "roster.tsv"):
        case = s["case"]
        guided = tuple(
            r["arm"]
            for r in assignments
            if r["case"] == case and r["actual"] == r["arm"]
        )
        for arm in BASE + guided + ("refine",) + (EXPOSE if case in CASES[:16] else ()):
            suffixes = (
                ["step0", "step1", "step2", "step3"]
                if arm in EXPOSE
                else ["step0", "step2"]
            )
            if case in CASES[:16]:
                suffixes.append("tail2")
            suffixes.append("tail4")
            yield s, arm, suffixes


def inspect(root, s, arm, suffixes):
    case = s["case"]
    graph = native(Path(s["source"]))
    obs, *_ = parse_tree(graph, literal=True)
    basis = graph.reference, obs
    links = {0: Path(s["snapshot"])}
    prices = {0: int(s["admission"])}
    segments = []
    jobs = []
    costs = []
    for suffix in suffixes:
        folder = root / "branches" / case / arm / suffix
        stage = int(suffix[-1])
        prefix = {"case": case, "arm": arm, "segment": suffix, "folder": str(folder)}
        scores, states, steps, child = segment(folder, s, links[stage], basis)
        require(prices[stage] == scores["before"], ("checkpoint", folder))
        if suffix.startswith("step"):
            links[stage + len(steps)] = child
            prices[stage + len(steps)] = scores["score"]
        segments.append(
            {
                **prefix,
                **scores,
                "ledger": digest(folder / "run/LEDGER.jsonl"),
                "receipt": digest(folder / "check.stdout"),
            }
        )
        costs.extend({**prefix, **e} for e in states)
        jobs.extend({**prefix, **e} for e in steps)
    return segments, costs, jobs


def main(q, check, watch):
    root = q / "panel"
    tasks = list(requests(q))
    collected = {}
    while len(collected) < len(tasks):
        before = len(collected)
        for k, (spec, arm, suffixes) in enumerate(tasks):
            if k in collected:
                continue
            path = root / "branches" / spec["case"] / arm / "tail4/check.json"
            if watch and not path.is_file():
                continue
            collected[k] = inspect(root, spec, arm, suffixes)
        if before != len(collected):
            print("reconciled", len(collected), len(tasks), flush=True)
        elif watch:
            time.sleep(8)
    for i, name in enumerate(("segments", "checkpoints", "jobs")):
        path = root / (name + ".tsv")
        rows = [r for k in range(len(tasks)) for r in collected[k][i]]
        table(path, rows, check=check or path.exists())
        print(name, len(rows), digest(path), flush=True)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--check", action="store_true")
    p.add_argument("--watch", action="store_true")
    a = p.parse_args()
    main(a.q.resolve(), a.check, a.watch)
