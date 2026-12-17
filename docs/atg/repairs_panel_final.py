"""One resident proof sequence on a paid literal, retaining earlier evidence on failure."""

import sys
from pathlib import Path

from construct_panel_donors import call
from frontier_actions import digest, ledger, read, require
from geo_actions_grade import checked_tree, replay
from realize_actions import SESSION
from repairs_panel_native import Cashier
from repairs_panel_plan import CAP, SHORT
from response_schedule import save
from response_work import intake


def purse(sequence):
    return (
        sum(p for p, _ in sequence),
        max(v for _, v in sequence),
        sum(v for _, v in sequence),
    )


def steps(events, sequence):
    proofs = [p for p in events if p["event"] == "proof"]
    require(len(proofs) == len(sequence), "incomplete final sequence")
    for j, (r, (p, v)) in enumerate(zip(proofs, sequence, strict=True)):
        require(
            r["final_step"] == j
            and r["reason"] == "final"
            and r["work"] <= r["proof_allowance"] == p
            and r["verify_work"] <= r["verify_allowance"] == v
            and not r["guide_work"],
            "final allowance",
        )
    return proofs


def final(buyer, directory, owner, limit, sequence):
    production, first, total = purse(sequence)
    require(2 * (production + total) <= limit <= CAP, "insufficient final allowance")
    source = Path(owner["witness"])
    require(digest(source) == owner["literal"], "changed winning tree")
    directory.mkdir(exist_ok=True, parents=True)
    spec = buyer.spec
    descriptor = ",".join(f"{p}/{v}" for p, v in sequence)
    save(
        directory / "request.json",
        {
            "arm": owner["arm"],
            "step": "terminal",
            "owner": owner["commit"],
            "limit": limit,
            "defer": False,
            "purse": [production, first, total],
            "sequence": descriptor,
        },
        buyer.check,
    )
    run = directory / "run"
    exe = buyer.loc.path / "bin/larch3"
    checker = buyer.loc.path / "share/larch3/larch3_joint_replay.py"
    args = [
        exe,
        "joint",
        "--source",
        source,
        "--out",
        run,
        "--shared-grammar",
        "--unguided",
        "--online-work",
        limit,
        "--online-release",
        "--rounds",
        0,
        "--final-proofs",
        descriptor,
    ]
    solved = call(directory, args, buyer.cpu, "solve", (0, 3), buyer.check)
    audited = call(
        directory,
        [sys.executable, "-B", checker, run, "--larch3", exe],
        buyer.cpu,
        "check",
        (0,),
        buyer.check,
    )
    result = read(run / "RESULT.json")
    receipt = read(directory / "check.stdout")
    events = ledger(run)
    commits = [e for e in events if e["event"] == "commit"]
    proofs = steps(events, sequence)
    require(
        replay(run, events, commits, result, receipt) == proofs and len(commits) == 1,
        "wrong proof sequence",
    )
    settings = result["settings"]
    require(
        settings["final_proofs"] == descriptor
        and settings["online_work"] == result["online_work"] == limit
        and settings["proof_total_work"] == production
        and settings["verify_total_work"] == total,
        "unfunded final",
    )
    require(
        receipt["scope"] == "all_topologies"
        and receipt["reference_sha256"] == spec["reference"]
        and receipt["observations_sha256"] == spec["alignment"]
        and receipt["source_file_sha256"] == owner["literal"],
        "misbound proof",
    )
    entry = commits[0]
    snap = run / entry["snapshot"]
    checked_tree(snap / "witness.pb", buyer.basis, entry["total"], entry["ua"])
    cost = {k: entry[k] for k in SESSION}
    cost.update(
        profile_work=intake(run, events, commits),
        proof_work=sum(p["work"] for p in proofs),
        verify_work=sum(p["verify_work"] for p in proofs),
        coordinate=0,
    )
    require(
        sum(cost.values()) == result["online_used"] <= limit
        and cost["proof_work"] == result["fresh_proof_work"]
        and cost["verify_work"] == result["fresh_verify_work"],
        "unpaid proof",
    )
    score = int(owner["score"])
    require(
        receipt["best_checked"]["TOTAL"] == entry["total"] == score, "changed price"
    )
    evidence = max(
        (e for e in receipt["evidence"] if e["lower_bound"] is not None),
        key=lambda e: e["lower_bound"],
        default=None,
    )
    require(
        receipt["lower_bound"] == (evidence["lower_bound"] if evidence else None),
        "proof ownership",
    )
    return {
        "case": spec["case"],
        "arm": owner["arm"],
        "step": "terminal",
        "folder": str(directory),
        "source": str(source),
        "limit": limit,
        "deferred": 0,
        "first": first,
        "purse": total,
        "work": result["online_used"],
        **cost,
        "score": score,
        "start": score,
        "arrival": score,
        "snapshot": str(snap),
        "witness": str(snap / "witness.pb"),
        "literal": digest(snap / "witness.pb"),
        "commit": digest(snap / "COMMIT.txt"),
        "ledger": digest(run / "LEDGER.jsonl"),
        "receipt": digest(directory / "check.stdout"),
        "lower": receipt["lower_bound"] or 0,
        "proof": str(run / evidence["dir"] / "proof.txt") if evidence else "",
        "unresolved": int(
            not evidence and any(p["stop"] == "verification_unresolved" for p in proofs)
        ),
        "attempts": len(proofs),
        "verified": receipt["proofs"],
        "stop": result["stop"],
        "jobs": 0,
        "complete": 1,
        "paths": 0,
        "paid": 0,
        "j1": 0,
        "j2": 0,
        "solve_cpu": solved["cpu_s"],
        "check_cpu": audited["cpu_s"],
        "rss_kib": max(solved["rss_kib"], audited["rss_kib"]),
        "cap": production,
    }


class Purchases(Cashier):
    def terminal(self, winner, limit):
        key = winner["arm"], "terminal", winner["commit"], limit, purse(SHORT)
        if key not in self.cache:
            directory = self.root / f"{len(self.cache):03d}-winner"
            self.cache[key] = final(self, directory, winner, limit, SHORT)
        return self.cache[key]
