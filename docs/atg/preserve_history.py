"""Reissue sparse and priced donor runs on d1–d10 with matched archived controls."""

import argparse
import sys
from pathlib import Path

from construct_panel_donors import lanes, call, seal
from foundry_schedule import REPLAY, request, sources
from foundry_schedule_grade import account
from frontier_actions import digest, ledger, read, require, table
from survive_predict import read_rows


def measure(study, task, cpu, check):
    case, mode, old = task
    new = study / "history" / case / mode
    root = new / "run"
    base = study.parent / "atg-foundry.uqqJNBeF"
    prev = study.parent / "atg-bundles.I7Sm4FPE/history" / case / "pair/run"
    exe = study / "release/install/bin/larch3"
    source = sources(base, "history")[case]
    donor = base / "schedule/history" / case / "early5/0/run/grammar-000000/witness.pb"
    require(digest(source) == old["source"] and digest(donor) == old["seed_tree"], case)
    args = request(exe, source, new, "early5", None)
    args.extend(
        [
            "--coordinate-donors",
            mode,
            "--donor",
            donor,
            "--coordinate-work",
            2_000_000_000,
        ]
    )
    solve = call(new, args, cpu, "solve", (0, 3), check)
    call(
        new,
        [sys.executable, "-B", REPLAY, root, "--larch3", exe],
        cpu,
        "check",
        (0,),
        check,
    )
    result = read(root / "RESULT.json")
    replay = read(new / "check.stdout")
    events = ledger(root)
    (c,) = [e for e in events if e["event"] == "coordinate"]
    commits = [e for e in events if e["event"] == "commit"]
    initial = [e for e in commits if e["reason"] != "search"]
    charges = account(root, events, commits, result)
    require(
        c["work"] == result["coordinate_work"]
        and len(initial) == 3
        and commits[-1]["jobs"] == 4
        and commits[-1]["total"]
        == result["best_checked"]["TOTAL"]
        == replay["best_checked"]["TOTAL"]
        and replay["lower_bound"] == result["lower_bound"]
        and digest(root / "grammar-000000/witness.pb") == old["seed_tree"],
        case,
    )
    same = sum(
        digest(root / name) == digest(prev / name)
        for name in (
            "donor-000000.pb",
            "donor-000001.pb",
            "witness.pb",
            "search-000001/source.pb",
        )
    )
    if mode == "complement":
        require(
            same == 4
            and int(old["score"]) == commits[-1]["total"]
            and int(old["admission"]) == initial[-1]["total"]
            and old["lower"] == str(result["lower_bound"] or ""),
            ("sparse mismatch", case),
        )
    return {
        "case": case,
        "mode": mode,
        "old_work": int(old["work"]),
        "work": charges[-1] + c["work"],
        "old_pair": int(old["coordinate"]),
        "pair": c["work"],
        "peak": c["peak_bytes"],
        "changes": c["changes"],
        "reversed": c.get("reversed", 0),
        "improving": c.get("improving", 0),
        "singleton_gain": c.get("singleton_gain", 0),
        "literal_debt": c["literal0"] + c["literal1"] - c["free0"] - c["free1"],
        "initial": initial[0]["total"],
        "admission": initial[-1]["total"],
        "score": commits[-1]["total"],
        "lower": result["lower_bound"] or "",
        "matches": same,
        "cpu": solve["cpu_s"],
        "receipt": digest(new / "check.stdout"),
    }


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("--cpus", default="15")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    study = args.study.resolve()
    previous = study.parent / "atg-bundles.I7Sm4FPE/history/scores.tsv"
    dest = study / "history"
    dest.mkdir(exist_ok=True)
    seal(
        dest / "lock.json",
        [
            Path(__file__).resolve(),
            study / "release/install/bin/larch3",
            previous,
            REPLAY,
        ],
        args.check,
    )
    tasks = [
        (r["case"], mode, r)
        for r in read_rows(previous)
        if r["arm"] == "pair"
        for mode in ("complement", "priced")
    ]
    require(len(tasks) == 20, "historical extent")
    data = lanes(
        tasks,
        list(map(int, args.cpus.split(","))),
        lambda t, cpu: measure(study, t, cpu, args.check),
    )
    table(dest / "scores.tsv", data, check=args.check)
