"""Reconcile each native two-step nomination, grammar checkpoint, and all proof owners."""

import argparse
from concurrent.futures import ProcessPoolExecutor
from itertools import pairwise
from pathlib import Path

from construct_panel_donors import seal
from frontier_actions import digest, ledger, read, require, table
from geo_actions_grade import checked_tree, replay
from phase_tie_repair import snapshot
from reach_panel import CONTROLS, SEED
from reach_panel_runs import CAP, jobs
from response_work import SESSION
from resume_panel_audit import rules
from resume_panel_owners import owner
from shift_policy_audit import charges, check_clock
from survive_predict import read_rows


def nominations(run, row, commits, offers, basis):
    mode = row["parent"]
    score = commits[0]["total"]
    if mode not in CONTROLS:
        require(not offers, "unregistered construction")
        for i, k in enumerate(("neutral", "child")):
            p = Path(row[k])
            c = commits[1 + i]
            original = snapshot(p)
            price = int(row["before" if not i else "price"])
            require(
                digest(p) == row[k + "_sha"] == digest(run / f"donor-{i:06}.pb")
                and c["reason"] == "donor"
                and c["offered_total"] == price
                and original == snapshot(run / c["snapshot"] / "donor.pb")
                and original[1:] == (basis, price)
                and c["total"] <= price,
                ("different nomination", run, k),
            )
        return 2, 0, int(row["price"]), "offer"
    expected = rules(mode)
    require(
        [e["policy"] for e in offers] == expected[: len(offers)]
        and bool(expected) == bool(offers),
        "unexpected native proposal",
    )
    paid = n = 0
    quote = score
    for i, e in enumerate(offers):
        paid += e["work"]
        require(
            e["pass"] == i
            and e["imported"] == (i == 0)
            and e.get("requested", mode) == mode
            and e.get("active", False) == (i == 1)
            and e["snapshot"] == commits[i]["snapshot"]
            and e["literal"] == score
            and e["remaining"] == CAP - paid
            and (not i or e["alternative"] == commits[i]["donor"]),
            "wrong native parent",
        )
        literal = run / f"construct-{i:06}.pb"
        if e["status"] != "offered":
            require(
                e["status"] == "skip" and not literal.exists() and i + 1 == len(offers),
                "unsupported native stop",
            )
            break
        c = commits[i + 1]
        quote = e["terminal"]
        require(
            c["reason"] == "construct"
            and quote == c["offered_total"]
            and c["total"] <= quote <= score
            and digest(literal) == digest(run / c["snapshot"] / "donor.pb")
            and snapshot(literal)[1:] == (basis, quote),
            "native readback",
        )
        n += 1
    require(
        len(offers) == len(expected) or offers[-1]["status"] == "skip" or quote < score,
        "incomplete active chain",
    )
    return n, paid, quote, offers[-1]["status"] if offers else "ordinary"


def inspect(args):
    folder, spec, hold, row, call = args
    run = folder / "run"
    result, receipt = read(run / "RESULT.json"), read(folder / "check.stdout")
    events = ledger(run)
    commits = [e for e in events if e["event"] == "commit"]
    offers = [e for e in events if e["event"] == "construct"]
    searches = [e for e in events if e["event"] == "search"]
    proofs = replay(run, events, commits, result, receipt)
    _, basis, before = snapshot(run / "import/witness.pb")
    require(
        call["case"] == spec["case"] == row["case"]
        and call["parent"] == row["parent"]
        and digest(folder / "check.stdout") == call["receipt"]
        and digest(run / "LEDGER.jsonl") == call["ledger"]
        and before == commits[0]["total"] == int(spec["admission"])
        and digest(run / "import/witness.pb") == spec["literal"]
        and digest(run / "import/COMMIT.txt") == spec["commit"]
        and digest(run / "source.pb") == spec["source_sha"]
        and receipt["observations_sha256"] == spec["alignment"]
        and receipt["reference_sha256"] == spec["reference"],
        ("different starting point", run),
    )
    count, construct, quoted, status = nominations(run, row, commits, offers, basis)
    start = commits[count]
    later = commits[count + 1 :]
    require(
        commits[0]["reason"] == "bootstrap"
        and len(later) == len(searches) == result["searches"] == 4
        and not result["pending"]
        and not result["deferred_donors"]
        and all(c["reason"] == "search" for c in later)
        and all(a["total"] >= b["total"] for a, b in pairwise(commits))
        and receipt["best_checked"]["TOTAL"] == commits[-1]["total"],
        ("different schedule", run),
    )
    costs = charges(run, events, commits, result, proofs)
    for c in commits:
        checked_tree(run / c["snapshot"] / "witness.pb", basis, c["total"], c["ua"])
    for proof in receipt["evidence"]:
        (commit,) = (c for c in commits if c["snapshot"] == proof["snapshot"])
        require(proof["commit_sha256"] == commit["commit_sha256"], "wrong proof owner")
    jobs = []
    stages = {"work0": costs[count] + construct, "search0": start["total"]}
    for i, (c, s) in enumerate(zip(later, searches, strict=True), start=1):
        block = [
            e for e in ledger(run / c["snapshot"]) if e["event"] == "enrichment-job"
        ]
        jobs.extend(block)
        require(
            s["seed"] == 788039 + i - 1
            and s["dir"] == c["snapshot"]
            and not s["guided"]
            and s["exact"]
            and len(block) == 2
            and len(jobs) == c["jobs"]
            and sum(j["work"] for j in jobs) == c["producer_work"]
            and sum(j["publication_work"] for j in jobs) == c["publication_work"],
            "producer mismatch",
        )
        stages.update(
            {f"work{i}": costs[count + i] + construct, f"search{i}": c["total"]}
        )
    check_clock("ordinary", jobs)
    last = commits[-1]
    prior = [int(v) for v in (hold["floor"], spec["floor"]) if v]
    all_floors = prior + [r["lower_bound"] for r in receipt["evidence"]]
    require(not all_floors or max(all_floors) <= last["total"], "crossed proof")
    menu = row["parent"] not in CONTROLS
    return {
        "seed": SEED,
        "case": spec["case"],
        "parent": row["parent"],
        "method": row["parent"],
        "before": before,
        "quoted": quoted,
        "first": commits[min(1, count)]["total"],
        "arrival": start["total"],
        **stages,
        "score": last["total"],
        "status": status,
        "admitted": count,
        "accepted": sum(c["accepted"] for c in commits[1 : count + 1]),
        "neutral_sha": row["neutral_sha"] if menu else "",
        "child_sha": row["child_sha"] if menu else "",
        "first_edges": commits[min(1, count)]["edges"] - commits[0]["edges"],
        "first_changed": int(
            commits[min(1, count)]["witness_sha256"] != commits[0]["witness_sha256"]
        ),
        "first_grammar": commits[min(1, count)]["source_sha256"],
        "grammar_sha": start["source_sha256"],
        "admission_sha": start["witness_sha256"],
        "witness_sha": last["witness_sha256"],
        "best_lower": receipt["lower_bound"],
        "best_upper": receipt["upper_bound"],
        "proofs": receipt["proofs"],
        "prior_lower": max(prior, default=None),
        "retained_lower": max(all_floors, default=None),
        "jobs": len(jobs),
        "producers": ",".join(j["kind"] + str(j["depth"]) for j in jobs),
        "work": costs[-1] + construct,
        "construct_work": construct,
        **{k: last[k] for k in SESSION},
        "profile_work": result["profile_work"],
        "proof_work": result["fresh_proof_work"],
        "verify_work": result["fresh_verify_work"],
        "common_work": int(spec["acquisition_work"]) + int(spec["work"]),
        **call,
    }


def evidence(root, rows, specs, holds):
    for s in specs:
        case = s["case"]
        runs = [
            ("hold", holds[case], root / "runs" / case / "hold"),
            ("wide", s, Path(s["ledger"]).parent.parent),
        ]
        ordered = sorted(
            (r for r in rows if r["case"] == case),
            key=lambda r: (r["parent"] not in CONTROLS, r["parent"]),
        )
        runs.extend(
            (r["parent"], r, root / "branches" / case / r["parent"]) for r in ordered
        )
        checked = [owner(mode, row, path, s) for mode, row, path in runs]
        for group, limit in (
            ("prefix", 2),
            ("controls", 2 + len(CONTROLS)),
            ("all", len(runs)),
        ):
            selected = checked[:limit]
            tree = min((t for t, _ in selected), key=lambda t: t["tree"])
            proof = max(
                (p for _, p in selected if p), key=lambda p: p["lower"], default={}
            )
            require(
                not proof or proof["lower"] <= tree["tree"] <= proof["proof_upper"],
                "cross-run contradiction",
            )
            yield {
                "case": case,
                "group": group,
                "alignment": s["alignment"],
                "reference": s["reference"],
                **tree,
                **proof,
            }


def main(q, workers, check):
    root = q / "panel"
    tasks = jobs(q, True)
    calls = read_rows(root / "calls.tsv")
    hold = {r["case"]: r for r in read_rows(root / "snapshots.tsv")}
    specs = read_rows(q / "policy/roster.tsv")
    runs = [
        (root / "branches" / s["case"] / r["parent"], s, hold[s["case"]], r, call)
        for (s, r), call in zip(tasks, calls, strict=True)
    ]
    with ProcessPoolExecutor(workers) as pool:
        rows = list(pool.map(inspect, runs, chunksize=4))
    files = [
        root / "launch.json",
        root / "calls.tsv",
        Path(__file__),
        Path(__file__).with_name("resume_panel_owners.py"),
    ]
    for name in ("history", "owners"):
        path = root / (name + ".tsv")
        data = rows if name == "history" else list(evidence(root, rows, specs, hold))
        table(path, data, check=check or path.exists())
        files.append(path)
        print(path, len(data), digest(path), flush=True)
    seal(root / "audit.json", files, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--workers", type=int, default=4)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.workers, args.check)
