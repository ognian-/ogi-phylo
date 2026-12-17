"""Exploratory challenge. Can an inferior paid branch supply the strongest certificate?"""

import argparse
import sys
from collections import defaultdict
from pathlib import Path

from construct_panel_donors import call, seal
from frontier_actions import digest, ledger, read, require, table
from geo_actions import affinity
from geo_actions_grade import checked_tree, replay
from preserve_panel_owners import credential
from reach_panel_runs import pin
from realize_actions import SESSION
from repairs_panel_final import steps
from response_work import intake
from stitches_panel_native import Cashier
from stitches_panel_plan import CAP, CASES, FINISH
from stitches_panel_runs import EXTRA
from survive_predict import read_rows
from turns_panel_native import workers


def attempt(buyer, folder, owner, restore):
    spec = buyer.spec
    snapshot = Path(owner["snapshot"])
    require(
        digest(snapshot / "COMMIT.txt") == owner["commit"]
        and digest(snapshot / "witness.pb") == owner["literal"],
        "changed earlier checkpoint",
    )
    source = Path(spec["source"] if restore else owner["witness"])
    folder.mkdir(exist_ok=True, parents=True)
    run = folder / "run"
    exe = buyer.loc.path / "bin/larch3"
    args = [
        exe,
        "joint",
        "--source",
        source,
        "--out",
        run,
        "--shared-grammar",
        "--unguided",
        "--rounds",
        0,
        "--online-release",
        "--online-work",
        EXTRA,
        "--final-proofs",
        "3000000/1000000",
    ]
    if restore:
        args += ["--grammar-snapshot", snapshot]
    solver = call(folder, args, buyer.cpu, "solve", (0, 3), buyer.check)
    checker = buyer.loc.path / "share/larch3/larch3_joint_replay.py"
    external = call(
        folder,
        [sys.executable, "-B", checker, run, "--larch3", exe],
        buyer.cpu,
        "check",
        (0,),
        buyer.check,
    )
    receipt = read(folder / "check.stdout")
    events = ledger(run)
    result = read(run / "RESULT.json")
    commits = [e for e in events if e["event"] == "commit"]
    sequence = steps(events, FINISH)
    require(
        replay(run, events, commits, result, receipt) == sequence and len(commits) == 1,
        "wrong proof count",
    )
    require(
        receipt["scope"] == "all_topologies"
        and receipt["reference_sha256"] == spec["reference"]
        and receipt["observations_sha256"] == spec["alignment"]
        and receipt["source_file_sha256"] == digest(source),
        "wrong problem",
    )
    imported = 0
    if restore:
        for name in ("COMMIT.txt", "source.pb", "witness.pb", "trace.jsonl"):
            archived = run / "import" / name
            require(
                digest(archived) == digest(snapshot / name), "incorrect restoration"
            )
            imported += archived.stat().st_size
    c = commits[0]
    checked_tree(run / c["snapshot"] / "witness.pb", buyer.basis, c["total"], c["ua"])
    require(
        receipt["best_checked"]["TOTAL"] == int(owner["score"]) == c["total"],
        "mismatched incumbent",
    )
    proof = sequence[0]
    profile = imported + intake(run, events, commits)
    work = sum(c[k] for k in SESSION) + proof["work"] + proof["verify_work"] + profile
    require(
        result["online_work"] == EXTRA
        and work == result["online_used"] <= EXTRA
        and profile == result["profile_work"]
        and proof["lower_bound"] == receipt["lower_bound"],
        "incorrect invoice",
    )
    lower = receipt["lower_bound"] or 0
    path = ""
    if lower:
        evidence = run / proof["dir"] / "proof.txt"
        n, sha = credential(evidence, spec["alignment"], spec["reference"])
        require(
            n == lower and sha == receipt["evidence"][0]["proof_sha256"],
            "stale evidence",
        )
        path = str(evidence)
    return {
        "arm": owner["arm"],
        "step": owner["step"],
        "commit": owner["commit"],
        "literal": owner["literal"],
        "price": owner["score"],
        "production": proof["work"],
        "verification": proof["verify_work"],
        "work": work,
        "lower": lower,
        "proof": path,
        "solve_cpu": solver["cpu_s"],
        "audit_cpu": external["cpu_s"],
        "receipt": digest(folder / "check.stdout"),
        "folder": str(folder),
    }


def prices(d, root, result, paid, spec, cpu, check):
    c = spec["case"]
    winner = result["owner"]
    others = set(result["continuation"].split(",")) - {winner, ""}
    candidates = [x for x in paid if x["arm"] in others and x["step"] != "terminal"]
    alt = (
        min(candidates, key=lambda x: (int(x["score"]), x["arm"]))["arm"]
        if candidates
        else ""
    )
    earlier = [
        x
        for stage in ("step2", "step0")
        for x in candidates
        if x["arm"] == alt and x["step"] == stage
    ]
    buyer = Cashier(d, spec, {}, cpu, check, "portfolio")
    batches = []
    records = []
    for mode in ("literal", "restored"):
        used = int(result["used"])
        lower = int(result["lower"])
        owner = result["proof"]
        base = {
            "case": c,
            "mode": mode,
            "score": result["score"],
            "winner": winner,
            "before": lower,
            "prior_used": used,
        }
        n = 0
        if not int(spec["trigger"]) and result["program"] == "finish":
            for item in earlier:
                if used + EXTRA > CAP:
                    break
                out = attempt(
                    buyer, root / mode / c / item["step"], item, mode == "restored"
                )
                used += out["work"]
                n += 1
                gain = max(0, out["lower"] - lower)
                if gain:
                    lower = out["lower"]
                    owner = out["proof"]
                batches.append(
                    {**base, **out, "used": used, "retained": lower, "gain": gain}
                )
        require(used <= CAP and lower <= int(result["score"]), "overrun")
        records.append(
            {
                **base,
                "attempts": n,
                "used": used,
                "lower": lower,
                "proof": owner,
                "gain": lower - int(result["lower"]),
            }
        )
    return batches, records


def run(d, cpus, check):
    root = d / "panel/portfolio"
    root.mkdir(exist_ok=True)
    panel = d / "panel/live"
    inputs = [panel / "summary.json", panel / "audit.json", d / "panel/report.json"]
    for path in inputs:
        pin(path)
    seal(root / "lock.json", [Path(__file__), *inputs], check)
    specs = {r["case"]: r for r in read_rows(d / "panel/roster.tsv")}
    labels = {
        r["case"]: r
        for r in read_rows(panel / "results.tsv")
        if r["method"] == "guarded"
    }
    calls = {r["folder"]: r for r in read_rows(panel / "calls.tsv")}
    purchases = defaultdict(list)
    for r in read_rows(panel / "usages.tsv"):
        if r["method"] == "guarded":
            purchases[r["case"]].append(calls[r["folder"]])
    outcomes = workers(
        CASES,
        cpus,
        lambda c, cpu: prices(d, root, labels[c], purchases[c], specs[c], cpu, check),
    )
    files = [root / "lock.json"]
    for i, tag in enumerate(("attempts", "results")):
        data = [r for group in outcomes for r in group[i]]
        path = root / (tag + ".tsv")
        table(path, data, check=check or path.exists())
        files.append(path)
        print(tag, len(data), digest(path))
    seal(root / "summary.json", files, check)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--check", action="store_true")
    p.add_argument("--cpus", default="2,3")
    args = p.parse_args()
    run(args.q.resolve(), affinity(args.cpus), args.check)
