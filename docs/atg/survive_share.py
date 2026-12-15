"""Reconcile one post-search discovery per founder with verified earlier floors.

Retrospective accounting for a *paid* portfolio. Each alternative's search
and pre-discovery receipts have already been produced. Only the selected
writer may contribute discovery receipts. Check the resulting interval in
a new native run, then replay using the previous release.
"""

import argparse
import json
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from directed_report import write
from directed_trials import digest, invoke, read, save, tools
from qualify_joint import require
from realize_actions import SESSION
from realize_joint_grade import records


def choose(rows):
    # No post-search floor, receipt cost or future oracle in the ranking.
    return min(
        rows,
        key=lambda r: (
            int(r["before_upper"]),
            not r["key"].endswith("/hold"),
            r["key"],
        ),
    )


def reconcile(plan, source, out, case, rows):
    selected = choose(rows)
    upper = int(selected["before_upper"])
    prior = {}
    basis = set()
    spent = credit = 0
    floors = []
    for row in rows:
        key = row["key"]
        d = source / "runs" / key
        audit = read(d / "replay.json")
        basis.add((audit["observations_sha256"], audit["reference_sha256"]))
        evidence = {r["dir"]: r for r in audit["evidence"]}
        events = [
            e
            for line in (d / "LEDGER.jsonl").read_text().splitlines()
            if (e := json.loads(line))["event"] == "proof"
        ]
        prefix = [e for e in events if e["reason"] != "discovery" and e["verified"]]
        suffix = [e for e in events if e["reason"] == "discovery"]
        floors.append(max(e["lower_bound"] for e in prefix))
        require(
            min(e["upper_bound"] for e in prefix)
            == int(row["before_upper"])
            == int(row["checked"]),
            key,
        )
        require(
            floors[-1] == int(row["before"]) and events[-len(suffix) :] == suffix, key
        )
        cost = sum(e["work"] + e["verify_work"] + e["guide_work"] for e in suffix)
        require(cost == int(row["discovery_charge"]), key)
        spent += cost
        if key == selected["key"]:
            credit = cost
        for e in events:
            if not e["verified"] or (
                key != selected["key"] and e["reason"] == "discovery"
            ):
                continue
            folder = d / e["dir"]
            receipt = evidence[e["dir"]]
            require(digest(folder / "proof.txt") == receipt["proof_sha256"], folder)
            for side in ("lower_bound", "upper_bound"):
                require(receipt[side] == e[side], key)
            if "L" not in prior or e["lower_bound"] > prior["L"][0]:
                prior["L"] = e["lower_bound"], folder
            if (
                key == selected["key"]
                and e["upper_bound"] == upper
                and "U" not in prior
            ):
                prior["U"] = upper, folder
    require(len(basis) == 1 and len(rows) == 12 and prior["U"][0] == upper, case)
    lower = prior["L"][0]
    target = out / case
    args = [
        plan["install"]["exe"],
        "joint",
        "--shared-grammar",
        "--source",
        str(source / "runs" / selected["key"] / "witness.pb"),
        "--out",
        str(target),
        "--rounds",
        "0",
        "--proof-candidates",
        "0",
        "--proof-work",
        "1",
    ]
    for folder in dict.fromkeys(p for _, p in prior.values()):
        args.extend(["--prior", str(folder)])
    check = [
        sys.executable,
        "-B",
        plan["legacy"]["helper"],
        str(target),
        "--larch3",
        plan["legacy"]["exe"],
    ]
    if not target.exists():
        _, stats = invoke(args, (0, 3))
        save(target / "solve.json", stats)
    if not (target / "replay.json").exists():
        data, stats = invoke(check, (0,))
        save(target / "check.json", stats)
        save(target / "replay.json", json.loads(data))
    result = read(target / "replay.json")
    require(
        (result["observations_sha256"], result["reference_sha256"]) in basis
        and result["lower_bound"] == lower
        and result["upper_bound"] == upper
        and read(target / "solve.json")["argv"] == args
        and read(target / "check.json")["argv"][1:] == check[1:],
        case,
    )
    ledger = [
        json.loads(line) for line in (target / "LEDGER.jsonl").read_text().splitlines()
    ]
    proofs = [e for e in ledger if e["event"] == "proof"]
    require(all(e["reason"] == "prior" for e in proofs if e["verified"]), case)
    result_work = read(target / "RESULT.json")
    verification = sum(e["work"] + e["guide_work"] + e["verify_work"] for e in proofs)
    commits = [e for e in ledger if e["event"] == "commit"]
    require(
        len(commits) == 1
        and not result_work["searches"]
        and not result_work["requests"],
        case,
    )
    verify_work = (
        verification
        + result_work["profile_work"]
        + result_work["price_work"]
        + result_work["recovery_work"]
        + sum(commits[0][f] for f in SESSION)
    )
    values = [int(r["lower_bound"]) for r in rows]
    return {
        "case": case,
        "selected": selected["key"],
        "lower_proof": str(prior["L"][1]),
        "upper_proof": str(prior["U"][1]),
        "before": max(floors),
        "other_founder_floor": int(max(floors) > int(selected["lower_bound"])),
        "lifted": int(lower > max(floors)),
        "lower": lower,
        "upper": upper,
        "all": max(values),
        "lost": max(values) - lower,
        "before_range": max(floors) - min(floors),
        "after_range": max(values) - min(values),
        "all_charge": spent,
        "one_charge": credit,
        "reconciliation": verify_work,
        "saved": spent - credit - verify_work,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--install", type=Path, required=True)
    parser.add_argument("--workers", type=int, default=3)
    a = parser.parse_args()
    source, out = a.source.resolve(), a.out.resolve()
    out.mkdir(exist_ok=True, parents=True)
    original = read(source / "PLAN.json")
    jobs = source / "jobs.tsv"
    groups = {}
    for r in records(jobs):
        groups.setdefault(r["key"].split("/")[0], []).append(r)
    require(
        sorted(r["key"] for group in groups.values() for r in group)
        == sorted(original["jobs"]),
        "unexpected jobs",
    )
    plan = {
        "driver": digest(Path(__file__)),
        "jobs": digest(jobs),
        "install": tools(a.install.resolve()),
        "legacy": original["legacy"],
        "selected": {c: choose(rows)["key"] for c, rows in groups.items()},
    }
    if not (out / "PLAN.json").exists():
        save(out / "PLAN.json", plan)
    require(read(out / "PLAN.json") == plan, "changed inputs")
    with ThreadPoolExecutor(a.workers) as pool:
        rows = list(
            pool.map(
                lambda c: reconcile(plan, source, out, c, groups[c]), sorted(groups)
            )
        )
    write(out / "portfolio.tsv", rows)
    print({k: sum(r[k] for r in rows) for k in rows[0] if type(rows[0][k]) is int})
    print(
        {
            k: sum(bool(r[k]) for r in rows)
            for k in ("before_range", "after_range", "lost")
        }
    )


if __name__ == "__main__":
    main()
