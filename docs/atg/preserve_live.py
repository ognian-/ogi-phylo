"""Sequential founder purchases. Read only the previous training cohort and paid outcomes.

The soft allowance governs admission of another solver call and publication.
An already dispatched call finishes. Report the full expense even on overrun.
"""

import argparse
import sys
import time
from pathlib import Path

from construct_panel_donors import call, lanes, seal
from frontier_actions import digest, ledger, read, require, table
from preserve_panel_starts import audit
from preserve_race_live import policy, training
from preserve_race_model import ARMS, CAPS, CASES, METHODS, calendar
from response_schedule import save
from survive_predict import read_rows


def acquire(t, path, owner, arm, step, offers, mode, cpu, check):
    install = t / "release/install"
    exe = install / "bin/larch3"
    replay = install / "share/larch3/larch3_joint_replay.py"
    snap = Path(owner["snapshot"])
    require(
        digest(snap / "COMMIT.txt") == owner["commit"]
        and digest(snap / "witness.pb") == owner["literal"],
        "stale import",
    )
    folder = path / arm / step
    run = folder / "run"
    rounds = 2 if step == "tail4" else 1
    args = [
        exe,
        "joint",
        "--shared-grammar",
        "--source",
        owner["source"],
        "--grammar-snapshot",
        snap,
        "--out",
        run,
        "--unguided",
        "--rounds",
        rounds,
        "--slice-jobs",
        2,
        "--seed",
        788039,
        "--proof-candidates",
        0,
        "--seconds",
        300,
        "--search-seconds",
        60,
        "--proof-work",
        3000000,
        "--proof-total-work",
        3000000,
        "--verify-work",
        120000000,
        "--proof-preflight",
        "--paths-after",
        0,
        "--path-work",
        5000000,
    ]
    coordinated = step == "step0" and arm == "shared"
    if step == "step0" and arm != "none":
        offer = offers[owner["case"], "natural" if coordinated else arm]
        if coordinated:
            args.extend(["--coordinate-donors", mode])
        for k in ["neutral"] if coordinated else ["neutral", "child"]:
            require(digest(Path(offer[k])) == offer[k + "_sha"], "donor changed")
            args.extend(["--donor", offer[k]])
    paid = call(folder, args, cpu, "solve", (0, 3), check)
    call(
        folder,
        [sys.executable, "-B", replay, run, "--larch3", exe],
        cpu,
        "check",
        (0,),
        check,
    )
    summary, marks, jobs, endpoint = audit(folder, owner, snap)
    events = ledger(run)
    coord = [e for e in events if e["event"] == "coordinate"]
    require(len(coord) == int(coordinated) and len(jobs) == 2 * rounds, "call shape")
    extra = sum(e["work"] for e in coord)
    require(
        extra == read(run / "RESULT.json").get("coordinate_work", 0),
        "coordination charge",
    )
    if coordinated and mode == "complement":
        require(
            summary["admission"] == int(offers[owner["case"], "shared"]["admission"]),
            "different opening",
        )
    files = {
        e["snapshot"]: e["dir"]
        for e in events
        if e["event"] == "proof" and e["verified"]
    }
    receipts = {e["dir"]: e for e in read(folder / "check.stdout")["evidence"]}
    for m in marks:
        m["work"] += extra
        m["proof"] = files.get(m["snapshot"], "")
        m["lower"] = receipts[m["proof"]]["lower_bound"] if m["proof"] else 0
    data = {
        **summary,
        "work": summary["work"] + extra,
        "coordinate": extra,
        "case": owner["case"],
        "arm": arm,
        "step": step,
        "start": int(owner["admission"]),
        "arrival": summary["admission"],
        "folder": str(folder),
        "count": len(jobs),
        "after": 0,
        "cap": 5000000,
        "j1": jobs[0]["gain"],
        "j2": jobs[1]["gain"],
        "paths": sum(e["kind"] == "paths" for e in jobs),
        "paid": sum(e["kind"] == "paid" for e in jobs),
        "receipt": digest(folder / "check.stdout"),
        "cpu": paid["cpu_s"],
    }
    current = {
        **owner,
        "snapshot": str(endpoint),
        "commit": digest(endpoint / "COMMIT.txt"),
        "literal": digest(endpoint / "witness.pb"),
        "admission": summary["score"],
    }
    return data, current, marks


def race(t, out, spec, opts, offers, train, cpu, check):
    case = spec["case"]
    path = out / case
    path.mkdir(exist_ok=True)
    total = int(spec["work"])
    limit = opts.cap * 10**6
    require(total <= limit, "bootstrap exceeds allowance")
    best = int(spec["admission"])
    lower = int(spec["floor"] or 0)
    tree = spec["snapshot"]
    receipt = Path(spec["ledger"]).parent.parent / "check.stdout"
    require(digest(receipt) == spec["receipt"], "wrong initial replay")
    proof = str(receipt) if lower else ""
    current = {}
    paid = []
    calls = []
    timeline = []
    plan = []
    planner = 0
    selected = []
    while total < limit:
        now = time.thread_time_ns()
        choice = policy(t, case, opts.cap, opts.method, paid, int(spec["work"]), train)
        planner += time.thread_time_ns() - now
        save(path / f"choice-{len(paid)}.json", choice, check)
        if choice["action"] == "continue":
            selected = [choice["incumbent"]] + (
                [choice["parent"]] if choice["parent"] else []
            )
            plan = calendar(*selected)
            break
        arm = choice["arm"]
        require(arm == ARMS[len(paid)], "noncontiguous opening")
        row, current[arm], marks = acquire(
            t, path, spec, arm, "step0", offers, opts.mode, cpu, check
        )
        calls.append((total, row, marks))
        total += row["work"]
        paid.append(row)
    for step, arm in plan:
        if total >= limit:
            break
        row, current[arm], marks = acquire(
            t, path, current[arm], arm, step, offers, opts.mode, cpu, check
        )
        calls.append((total, row, marks))
        total += row["work"]
    # Settle only paid checkpoints and preserve the best proof independently.
    for before, row, marks in calls:
        for m in marks:
            used = before + m["work"]
            root = Path(row["folder"]) / "run"
            if used <= limit:
                if m["price"] < best:
                    best = m["price"]
                    tree = str(root / m["snapshot"])
                if m["lower"] > lower:
                    lower = m["lower"]
                    proof = str(root / m["proof"])
            timeline.append(
                {
                    **m,
                    "used": used,
                    "arm": row["arm"],
                    "step": row["step"],
                    "affordable": int(used <= limit),
                }
            )
    require(total == timeline[-1]["used"] and lower <= best, "incorrect settlement")
    table(
        path / "calls.tsv",
        [r for _, r, _ in calls],
        check=check or (path / "calls.tsv").exists(),
    )
    table(
        path / "publications.tsv",
        timeline,
        check=check or (path / "publications.tsv").exists(),
    )
    if not check:
        (path / "planning_ns").write_text(str(planner) + "\n")
    record = {
        "case": case,
        "opened": ",".join(r["arm"] for r in paid),
        "selected": ",".join(selected),
        "calls": len(calls),
        "jobs": sum(r["count"] for _, r, _ in calls),
        "start": spec["admission"],
        "score": best,
        "lower": lower or "",
        "tree": tree,
        "proof": proof,
        "work": total,
        "overrun": max(0, total - limit),
        "planning_ns": int((path / "planning_ns").read_text()),
        "coordinate": paid[0]["coordinate"],
    }
    print(case, record["opened"], record["selected"], best, total, flush=True)
    return record


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--cpus", default="15")
    cli.add_argument("--mode", choices=("complement", "priced"), default="complement")
    cli.add_argument("--cap", type=int, choices=CAPS, default=256)
    cli.add_argument("--method", choices=METHODS, default="residual")
    cli.add_argument("--count", type=int, choices=range(1, 65), default=12)
    cli.add_argument("--check", action="store_true")
    opts = cli.parse_args()
    t, out = opts.study.resolve(), opts.out.resolve()
    out.mkdir(exist_ok=True)
    roster = t / "panel/roster.tsv"
    offers = t / "paired/offers.tsv"
    old = t.parent / "atg-bundles.I7Sm4FPE"
    lock = out / "lock.json"
    files = [
        Path(__file__).resolve(),
        Path(__file__).with_name("preserve_race_model.py"),
        Path(__file__).with_name("preserve_race_live.py"),
        t / "release/install/bin/larch3",
        old / "panel/checkpoints.tsv",
        old / "clock/features.tsv",
        roster,
        offers,
    ]
    seal(lock, files, opts.check or lock.exists())
    save(
        out / "plan.json",
        {
            "mode": opts.mode,
            "method": opts.method,
            "cap": opts.cap,
            "cases": list(CASES[: opts.count]),
        },
        opts.check,
    )
    specs = read_rows(roster)[: opts.count]
    require(tuple(s["case"] for s in specs) == CASES[: opts.count], "roster mismatch")
    menu = {(r["case"], r["method"]): r for r in read_rows(offers)}
    train = training(t)
    data = lanes(
        specs,
        list(map(int, opts.cpus.split(","))),
        lambda spec, cpu: race(t, out, spec, opts, menu, train, cpu, opts.check),
    )
    table(out / "runs.tsv", data, check=opts.check or (out / "runs.tsv").exists())


if __name__ == "__main__":
    main()
