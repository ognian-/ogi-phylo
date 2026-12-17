"""One independently witnessed, budget-enforced incumbent or challenger call."""

import sys
from pathlib import Path

from construct_panel_donors import call
from cursors_panel_plan import FINAL
from foundry_panel_audit import trace
from frontier_actions import digest, ledger, read, require
from geo_actions_grade import checked_tree, replay
from realize_actions import SESSION
from response_work import intake

MINIMUM = 12_000_000
ROUNDS = {"initial": 0, "step0": 1, "step2": 1, "tail4": 2, "terminal": 0}


def allowances(limit, step, defer):
    if step == "terminal":
        require(limit >= FINAL, "missing final reserve")
        return 128_000, 1_000_000, 1_000_000
    require(limit >= MINIMUM, "below minimum call")
    if defer:
        return 1, 1, 1
    production = 3_000_000
    purse = min(60_000_000, limit // 2 - production)
    return production, purse - 1_000_000, purse


def native(w, folder, spec, basis, arm, step, owner, limit, defer, offers, cpu, check):
    install = w / "release/budget"
    exe = install / "bin/larch3"
    verifier = install / "share/larch3/larch3_joint_replay.py"
    source = Path(owner["witness"] if step == "terminal" else spec["source"])
    rounds = ROUNDS[step]
    cap, first, purse = allowances(limit, step, defer)
    run = folder / "run"
    args = [
        exe,
        "joint",
        "--shared-grammar",
        "--source",
        source,
        "--out",
        run,
        "--unguided",
        "--rounds",
        rounds,
        "--slice-jobs",
        2,
        "--seed",
        788039,
        "--seconds",
        300,
        "--search-seconds",
        60,
        "--proof-candidates",
        0,
        "--proof-work",
        cap,
        "--proof-total-work",
        cap,
        "--verify-work",
        first,
        "--verify-total-work",
        purse,
        "--proof-preflight",
        "--online-work",
        limit,
        "--online-release",
    ]
    if rounds:
        snap = Path(owner["snapshot"])
        require(
            digest(snap / "COMMIT.txt") == owner["commit"]
            and digest(snap / "witness.pb") == owner["literal"],
            "stale opening",
        )
        args.extend(
            ["--grammar-snapshot", snap, "--paths-after", 0, "--path-work", 5_000_000]
        )
    pair = step == "step0" and arm == "shared"
    if step == "step0" and arm != "none":
        offer = offers[spec["case"], "natural" if pair else arm]
        if pair:
            args.extend(["--coordinate-donors", "complement"])
        for k in ("neutral",) if pair else ("neutral", "child"):
            require(digest(Path(offer[k])) == offer[k + "_sha"], "donor changed")
            args.extend(["--donor", offer[k]])
    paid = call(folder, args, cpu, "solve", (0, 3), check)
    external = call(
        folder,
        [sys.executable, "-B", verifier, run, "--larch3", exe],
        cpu,
        "check",
        (0,),
        check,
    )
    result = read(run / "RESULT.json")
    receipt = read(folder / "check.stdout")
    events = ledger(run)
    commits = [e for e in events if e["event"] == "commit"]
    proofs = replay(run, events, commits, result, receipt)
    settings = result["settings"]
    require(
        result["online_work"] == settings["online_work"] == limit
        and settings["online_release"]
        and settings["unguided"]
        and settings["proof_preflight"]
        and settings["proof_work"] == settings["proof_total_work"] == cap
        and settings["verify_work"] == first
        and settings["verify_total_work"] == purse
        and result["fresh_proof_work"]
        == sum(p["work"] + p["guide_work"] for p in proofs)
        <= cap
        and result["fresh_verify_work"]
        == sum(p["verify_work"] for p in proofs)
        <= purse
        and all(p["verify_work"] <= first for p in proofs),
        "proof purse",
    )
    require(
        digest(run / "source.pb") == digest(source)
        and receipt["scope"] == "all_topologies"
        and receipt["reference_sha256"] == spec["reference"]
        and receipt["observations_sha256"] == spec["alignment"],
        "observation identity",
    )
    imported = 0
    if rounds:
        imported = sum(f.stat().st_size for f in (run / "import").iterdir())
        for name in ("source.pb", "witness.pb", "trace.jsonl", "COMMIT.txt"):
            require(
                digest(run / "import" / name) == digest(snap / name), "import changed"
            )
        require(commits[0]["total"] == owner["score"], "wrong restart price")
    coord = [e for e in events if e["event"] == "coordinate"]
    require(
        len(coord) == int(pair)
        and not result["pending"]
        and all(e["mode"] == "complement" for e in coord),
        "unsettled call or wrong coordination",
    )
    coordinate = sum(e["work"] for e in coord)
    require(
        result.get("coordinate_work", 0) == coordinate
        and result["profile_work"] == imported + intake(run, events, commits),
        "unaccounted intake",
    )
    end = commits[-1]
    charges = {
        **{k: end[k] for k in SESSION},
        "profile_work": result["profile_work"],
        "proof_work": result["fresh_proof_work"],
        "verify_work": result["fresh_verify_work"],
        "coordinate": coordinate,
    }
    require(sum(charges.values()) == result["online_used"] <= limit, "online meter")
    moves = []
    admission = None
    previous = commits[0]["total"]
    n = 0
    for event in commits:
        child = run / event["snapshot"]
        checked_tree(child / "witness.pb", basis, event["total"], event["ua"])
        if event["reason"] == "search":
            n += 1
            moves += trace(child, event, previous, len(moves), n)
        else:
            require(not n, "late donor")
            admission = event["total"]
        require(
            event["total"] <= previous
            and event["jobs"] == len(moves)
            and event["producer_work"] == sum(j["work"] for j in moves)
            and event["publication_work"] == sum(j["publication_work"] for j in moves),
            "wrong producer bill",
        )
        previous = event["total"]
    require(
        len(moves) <= 2 * rounds
        and result["searches"] == n
        and receipt["best_checked"]["TOTAL"] == end["total"],
        "best receipt",
    )
    if step == "step0" and arm != "none":
        require(
            admission == int(offers[spec["case"], arm]["admission"]),
            "different opening",
        )
    best = max(
        (r for r in receipt["evidence"] if r["lower_bound"] is not None),
        key=lambda r: r["lower_bound"],
        default=None,
    )
    require(
        (best["lower_bound"] if best else None) == receipt["lower_bound"], "wrong proof"
    )
    return {
        "case": spec["case"],
        "arm": arm,
        "step": step,
        "folder": str(folder),
        "source": str(source),
        "limit": limit,
        "deferred": int(defer),
        "first": first,
        "purse": purse,
        "work": result["online_used"],
        **charges,
        "score": end["total"],
        "start": commits[0]["total"],
        "arrival": admission,
        "snapshot": str(child),
        "witness": str(child / "witness.pb"),
        "literal": digest(child / "witness.pb"),
        "commit": digest(child / "COMMIT.txt"),
        "ledger": digest(run / "LEDGER.jsonl"),
        "receipt": digest(folder / "check.stdout"),
        "lower": best["lower_bound"] if best else 0,
        "proof": str(run / best["dir"] / "proof.txt") if best else "",
        "unresolved": int(
            not best and any(e["stop"] == "verification_unresolved" for e in proofs)
        ),
        "attempts": len(proofs),
        "verified": receipt["proofs"],
        "stop": result["stop"],
        "jobs": len(moves),
        "complete": int(len(moves) == 2 * rounds),
        "paths": sum(j["kind"] == "paths" for j in moves),
        "paid": sum(j["kind"] == "paid" for j in moves),
        "j1": moves[0]["gain"] if moves else 0,
        "j2": moves[1]["gain"] if len(moves) >= 2 else 0,
        "solve_cpu": paid["cpu_s"],
        "check_cpu": external["cpu_s"],
        "rss_kib": max(paid["rss_kib"], external["rss_kib"]),
    }
