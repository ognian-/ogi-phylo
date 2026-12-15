"""Price physical submissions on the sealed t=2 slate and continue to t=3.

A launch freezes all candidate bytes before any solver starts. The held launch
only runs the predeclared slate and the native proof replay helper. Analysis
of held receipts separately requires the geometry model choice lock. See
realize_actions.md for invocation, blinding, work conventions and limitations.
"""

import argparse
import csv
import itertools
import json
import os
import queue
import shutil
import sys
from concurrent.futures import ProcessPoolExecutor, ThreadPoolExecutor
from pathlib import Path

from frontier_actions import (
    SETTINGS,
    command,
    digest,
    folded,
    inspect,
    invoke,
    ledger,
    read,
    require,
    table,
    write,
)

SESSION = (
    "chart_work",
    "membership_work",
    "producer_work",
    "publication_work",
    "trace_work",
)
SIZES = {"train": 80, "pilot": 4, "held": 60}
STAGES = {"train": "train", "pilot": "pilot", "held": "test"}


def assemble(base, stage, install):
    """Use only the preset t=2 action list and deterministic external donor."""
    from realize_trials import lineage

    physical = base / "physical"
    manifest = physical / (STAGES[stage] + ".jsonl")
    pins = {}

    def pin(path):
        path = path.resolve()
        if str(path) not in pins:
            pins[str(path)] = digest(path)
        return str(path)

    jobs = {}
    for row in map(json.loads, manifest.read_text().splitlines()):
        case = row["case"]
        require(
            row["split"] == STAGES[stage] and case == Path(case).name, "wrong founder"
        )
        names = lineage(case)
        prefix = [pin(physical / f) for f in row["prefix"]]
        for c in row["candidates"]:
            cid = c["id"]
            key = case + "/" + cid
            contacts = c["installed"]
            files = [pin(physical / f) for f in c["paths"]]
            require(
                key not in jobs and Path(cid).name == cid and cid not in (".", ".."),
                "repeated option",
            )
            require(
                len(contacts) == len(set(contacts)) <= 2
                and len(prefix) + len(files) <= 6,
                "invalid donor slate",
            )
            jobs[key] = {
                "case": case,
                "candidate_id": cid,
                "pack": c["pack"],
                "anchor": c["anchor"],
                "partner": c["partner"],
                "contacts": contacts,
                "tokens": [names[n] for n in contacts],
                "prefix": prefix,
                "actions": files,
                "next": pin(physical / "inputs" / case / "4.pb"),
            }
    cases = {j["case"] for j in jobs.values()}
    require(
        len(cases) == SIZES[stage] and len(jobs) == 12 * len(cases), "incomplete slate"
    )
    for case in cases:
        require(
            {j["candidate_id"] for j in jobs.values() if j["case"] == case}
            == {
                "hold",
                "anchor",
                "cross",
                *(
                    f"{i}-{pack}"
                    for i in range(3)
                    for pack in ("packed", "split", "graft")
                ),
            },
            "unexpected slate",
        )
    return {
        "stage": stage,
        "manifest": pin(manifest),
        "exe": pin(install / "bin/larch3"),
        "helper": pin(install / "share/larch3/larch3_joint_replay.py"),
        "settings": SETTINGS,
        "pins": pins,
        "driver": digest(Path(__file__)),
        "jobs": jobs,
    }


def run(folder, plan, cpus):
    work = queue.Queue()
    for entry in plan["jobs"].items():
        work.put(entry)

    def lane(cpu):
        while True:
            try:
                key, j = work.get_nowait()
            except queue.Empty:
                return
            root = folder / "runs" / key
            root.mkdir(parents=True)
            try:
                invoke(root, command(root, plan, j), cpu, "solve", (0, 3))
                invoke(
                    root,
                    [
                        sys.executable,
                        "-B",
                        plan["helper"],
                        root / "run",
                        "--larch3",
                        plan["exe"],
                    ],
                    cpu,
                    "check",
                    (0,),
                )
            except (OSError, ValueError, RuntimeError) as err:
                write(root / "failure.json", {"error": str(err)})
            print(key, flush=True)

    with ThreadPoolExecutor(max_workers=len(cpus)) as pool:
        list(pool.map(lane, cpus))
    # No held costs, endpoints or rankings are read here.
    write(
        folder / "SEALED.json",
        {
            "plan": digest(folder / "PLAN.json"),
            "attempted": len(plan["jobs"]),
            "failed": len(list((folder / "runs").glob("*/*/failure.json"))),
        },
    )


def verify_prefix(row, profile):
    """Check that the substrate is additive and no guide or named request ran."""
    events = ledger(row / "run")
    commits = [e for e in events if e["event"] == "commit"]
    profiles = [e for e in events if e["event"] == "profile"]
    proof = [e for e in events if e["event"] == "proof"]
    result = read(row / "run/RESULT.json")
    require(
        result["settings"]["unguided"] and not result["requests"],
        "unexpected guided action",
    )
    require(
        all(e["work"] <= 250000 and not e["guide_work"] for e in proof),
        "wrong proof policy",
    )
    require(
        not any(
            e["event"]
            in (
                "root_repair",
                "exchange",
                "access",
                "request",
                "retention",
                "proof_skip",
            )
            for e in events
        ),
        "unplanned intervention",
    )
    price = sum(e["work"] for e in profiles)
    for e in commits:
        d = row / "run" / e["snapshot"]
        price += sum(
            (d / f).stat().st_size for f in ("source.pb", "witness.pb", "trace.jsonl")
        )
    require(price == result["profile_work"], "unmatched intake")
    require(
        len(commits)
        == len(profile["prefix"]) + len(profile["actions"]) + 1 + result["searches"],
        "unexpected commit count",
    )
    require(
        all(a["total"] >= b["total"] for a, b in itertools.pairwise(commits)),
        "lost physical option",
    )
    for field in SESSION:
        charges = [s[field] for s in commits]
        require(charges == sorted(charges), "session reset")
    before = len(profile["prefix"])
    actions = commits[before : before + len(profile["actions"])]
    arrival = commits[before + len(actions)]
    offered = [s["offered_total"] for s in actions]
    extra = {k: commits[-1][k] for k in ("trace_work", "publication_work")}
    extra.update(
        donor_total=sum(offered),
        physical_donors=len(actions),
        chart_action_work=commits[before + len(actions) - 1]["chart_work"]
        - commits[before - 1]["chart_work"],
        nodes=commits[before + len(actions) - 1]["nodes"],
        edges=commits[before + len(actions) - 1]["edges"],
        arrival_source=arrival["source_sha256"],
        action_source=commits[before + len(actions) - 1]["source_sha256"],
        output_sha=result["best_checked"]["literal_sha256"],
        attempts=len(proof),
        recovery_work=result["recovery_work"],
        price_work=result["price_work"],
    )
    return extra


def price(args):
    folder, plan, key, job, stage = args
    line = {k: job[k] for k in ("case", "candidate_id", "pack", "anchor", "partner")}
    d = folder / "runs" / key
    if (d / "failure.json").exists():
        return {**line, "ok": 0, "error": read(d / "failure.json")["error"]}
    row = inspect(folder, plan, key, job)
    row.update(verify_prefix(d, job))
    require(
        row["complete"] == 1 and row["installed"] == len(job["contacts"]),
        "missing named installation",
    )
    row["work"] = sum(
        row[k]
        for k in (
            *SESSION,
            "profile_work",
            "recovery_work",
            "price_work",
            "proof_work",
            "verify_work",
        )
    )
    row["folded"] = folded(stage, job["contacts"])
    require(row["action"] >= row["folded"], "folded lower bound failed")
    row["alias_gap"] = row["action"] - row["folded"]
    return {**line, **row}


def pin_choices(base, folder, plan, check=False):
    source = base / "geometry/choices.tsv"
    seal = base / "geometry/freeze.json"
    frozen = read(seal)
    require(frozen["choices_sha256"] == digest(source), "unsealed choices")
    with source.open() as f:
        choices = list(csv.DictReader(f, delimiter="\t"))
    require(
        {x["case"] for x in choices} == {j["case"] for j in plan["jobs"].values()}
        and all(r["case"] + "/" + r["candidate_id"] in plan["jobs"] for r in choices),
        "missing held choices",
    )
    for p in (source, seal):
        saved = folder / p.name
        if not check and not saved.exists():
            shutil.copyfile(p, saved)
        require(digest(saved) == digest(p), "changed held decision")


def analyze(base, out, folder, stage, plan, workers, check):
    """Replay reporter. The held decision pin is checked before reading receipts."""
    if stage == "held":
        pin_choices(base, folder, plan, check)
    require(
        digest(folder / "PLAN.json") == read(folder / "SEALED.json")["plan"],
        "plan changed",
    )
    require(digest(folder / "driver.py") == plan["driver"], "changed launch driver")
    for path, pin in plan["pins"].items():
        require(digest(Path(path)) == pin, "pin mismatch " + path)
    stages = {
        r["case"]: r["stages"][2]
        for r in map(json.loads, Path(plan["manifest"]).read_text().splitlines())
    }

    def packets():
        for key, j in sorted(plan["jobs"].items()):
            sub = {k: plan[k] for k in ("settings", "exe")}
            sub["pins"] = {
                p: plan["pins"][p] for p in (*j["prefix"], *j["actions"], j["next"])
            }
            yield folder, sub, key, j, stages[j["case"]]

    with ProcessPoolExecutor(max_workers=workers) as pool:
        rows = list(pool.map(price, packets(), chunksize=4))
    stamps = {}
    for r in rows:
        if not r["ok"]:
            continue
        require(
            r["prefix_sha"] == stamps.setdefault(r["case"], r["prefix_sha"]),
            "prefix mismatch",
        )
    path = out / (stage + ".tsv")
    table(path, rows, check)
    summary = {
        "rows": len(rows),
        "founders": len(stamps),
        "plan": digest(folder / "PLAN.json"),
        "table": digest(path),
        "errors": sum(1 - r["ok"] for r in rows),
        "sums": {
            k: sum(r.get(k, 0) for r in rows)
            for k in (
                "proofs",
                "attempts",
                "searches",
                "donors",
                "accepted",
                "installed",
                "next_accepted",
                "work",
            )
        },
    }
    if stage == "held":
        summary["choices"] = digest(folder / "choices.tsv")
    if check:
        require(read(folder / "SUMMARY.json") == summary, "summary mismatch")
    else:
        write(folder / "SUMMARY.json", summary)
    print(summary, flush=True)


def pack_report(base, stage, check):
    """Match the finite alias oracle before contrasting fixed partner pairs."""
    folder = base / "actions" / stage
    plan = read(folder / "PLAN.json")
    if stage == "held":
        pin_choices(base, folder, plan, check)
    next_file = base / "physical" / (STAGES[stage] + "-next.jsonl")
    future = {
        (r["case"], x["id"]): x["physical"]
        for r in map(json.loads, next_file.read_text().splitlines())
        for x in r["next"]
    }
    current = {
        (r["case"], x["id"]): x
        for r in map(json.loads, Path(plan["manifest"]).read_text().splitlines())
        for x in r["candidates"]
    }
    path = folder.parent / (stage + ".tsv")
    require(digest(path) == read(folder / "SUMMARY.json")["table"], "altered results")
    with path.open() as f:
        rows = {
            (r["case"], r["candidate_id"]): r for r in csv.DictReader(f, delimiter="\t")
        }
    require(rows.keys() == future.keys() == current.keys(), "incomplete alias prices")
    outcomes = ("action", "arrival", "literal", "floor", "upper", "gap", "work")
    for key, r in rows.items():
        if r["ok"] != "1":
            continue
        oracle = current[key]["physical"]
        for k, v in (
            ("prefix", oracle["before"]),
            ("action", oracle["after"]),
            ("folded", oracle["folded"]),
            ("arrival", future[key]),
        ):
            require(int(r[k]) == v, (key, k, v, r[k]))
    cases = sorted({c for c, _ in rows})
    groups = []
    for cid in sorted({i for _, i in rows}):
        matched = [
            (rows[c, cid], rows[c, "hold"])
            for c in cases
            if rows[c, cid]["ok"] == rows[c, "hold"]["ok"] == "1"
        ]
        stats = {"candidate_id": cid, "paired": len(matched)}
        for k in (
            "donors",
            "accepted",
            "next_accepted",
            "installed",
            "folded",
            "alias_gap",
            *outcomes,
        ):
            stats[k] = sum(int(a[k]) for a, _ in matched)
        for k in ("action", "arrival", "literal", "gap"):
            diff = [int(b[k]) - int(a[k]) for a, b in matched]
            stats.update(
                {
                    k + "_saved": sum(diff),
                    k + "_wins": sum(x > 0 for x in diff),
                    k + "_losses": sum(x < 0 for x in diff),
                }
            )
        groups.append(stats)
    table(folder / "candidates.tsv", groups, check)
    pairs = []
    for c in cases:
        for i in range(3):
            key = c, f"{i}-packed"
            for mode in ("graft", "split"):
                other = c, f"{i}-{mode}"
                a, b = rows[other], rows[key]
                if a["ok"] != "1" or b["ok"] != "1":
                    continue
                require(
                    a["anchor"] == b["anchor"]
                    and a["partner"] == b["partner"]
                    and a["folded"] == b["folded"],
                    "mismatched target",
                )
                delta = {k: int(b[k]) - int(a[k]) for k in outcomes}
                pairs.append(
                    {
                        "case": c,
                        "slot": i,
                        "vs_packed": mode,
                        "stored_difference": int(a["donor_total"])
                        - int(b["donor_total"]),
                        "support_change": current[other]["features"]["support_size"]
                        - current[key]["features"]["support_size"],
                        **{k + "_saved": v for k, v in delta.items()},
                    }
                )
    table(folder / "packing.tsv", pairs, check)
    summary = {
        "truth_sha256": digest(next_file),
        "matches": sum(x["ok"] == "1" for x in rows.values()),
    }
    for mode in ("graft", "split"):
        kept = [p for p in pairs if p["vs_packed"] == mode]
        s = {
            "matched": len(kept),
            "same_arrival_diff_final": sum(
                not r["arrival_saved"] and r["literal_saved"] != 0 for r in kept
            ),
            "immediate_gain_final_loss": sum(
                r["action_saved"] > 0 and r["literal_saved"] < 0 for r in kept
            ),
            "arrival_gain_final_loss": sum(
                r["arrival_saved"] > 0 and r["literal_saved"] < 0 for r in kept
            ),
        }
        for k in outcomes:
            metric = k + "_saved"
            d = [p[metric] for p in kept]
            s[metric] = sum(d)
            s[k + "_lower"] = sum(x > 0 for x in d)
            s[k + "_higher"] = sum(x < 0 for x in d)
        summary[mode] = s
    if check:
        require(read(folder / "PACKING.json") == summary, "packing report changed")
    else:
        write(folder / "PACKING.json", summary)
    print(summary, flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("stage", choices=STAGES)
    parser.add_argument("--install", type=Path)
    parser.add_argument("--cpus", default=str(min(os.sched_getaffinity(0))))
    parser.add_argument("--launch", action="store_true")
    parser.add_argument("--grade", action="store_true")
    parser.add_argument("--check", action="store_true")
    parser.add_argument(
        "--report",
        action="store_true",
        help="compare physical scores and matched submissions",
    )
    args = parser.parse_args()
    require(args.launch or args.check or args.grade or args.report, "select operation")
    require(not args.check or not (args.grade or args.launch), "check is read only")
    cpus = list(map(int, args.cpus.split(",")))
    require(
        set(cpus) <= os.sched_getaffinity(0) and len(cpus) == len(set(cpus)),
        "invalid cpus",
    )
    os.sched_setaffinity(0, cpus)
    base = args.archive.resolve()
    out = base / "actions"
    folder = out / args.stage
    if args.stage == "held" and args.launch:
        require(
            not args.grade and not args.report,
            "grade separately after locking held choices",
        )
    if args.launch:
        require(args.install, "need --install to launch")
        plan = assemble(base, args.stage, args.install.resolve())
        folder.mkdir(parents=True)
        shutil.copyfile(Path(__file__), folder / "driver.py")
        write(folder / "PLAN.json", plan)
        run(folder, plan, cpus)
    if args.grade or args.check:
        analyze(
            base,
            out,
            folder,
            args.stage,
            read(folder / "PLAN.json"),
            len(cpus),
            args.check,
        )

    if args.report:
        pack_report(base, args.stage, args.check)


if __name__ == "__main__":
    main()
