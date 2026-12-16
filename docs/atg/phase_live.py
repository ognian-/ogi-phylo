"""Reconcile the public joint controller with independently scored menus."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from unittest.mock import patch

import numpy as np

import next_live
import phase_policy_choice as choice
from frontier_actions import digest, read, require, table
from geo_actions import affinity
from next_live import ROSTER, Study
from next_live_branch import KEYS, TRACK
from next_policy_feedback import lookup, payload
from phase_fresh import SEED
from response_schedule import panel_plan, save
from survive_predict import ALL

TAGS = ("depth", "spectral")
commands = next_live.commands


def menu(q, install, plan, tag, case, study):
    # The earlier pilot encodes slot availability in its directory names.
    return commands(q, install, plan, tag.removesuffix("-slot"), case, study)


def execute(q, launch, cpus):
    root, install = q / "live", q / "final/install"
    plan = panel_plan(q, "producer")
    dispatch = q / "schedule/producer/start.json"
    frozen = read(dispatch)
    for file in (
        root / "study.md",
        q / "policy/freeze.json",
        q / "fresh/actions/held/PLAN.json",
    ):
        require(digest(file) == frozen[str(file)], "changed study inputs")
    save(
        root / "start.json",
        {
            "cases": ROSTER,
            "models": list(TAGS),
            "seed": SEED,
            "pins": {
                str(f): digest(f)
                for f in (
                    install / "bin/larch3",
                    install / "share/larch3/larch3_joint_replay.py",
                    dispatch,
                    Path(__file__).resolve(),
                    Path(next_live.__file__),
                )
            },
        },
        not launch,
    )

    def lane(i):
        results = {}
        for case in ROSTER[i :: len(cpus)]:
            for tag in TAGS:
                joint = ("--joint-steering",) if tag == "spectral" else ()
                study = Study(SEED, TAGS, ("2", "--bellman", *joint), "bellman2")
                results[tag, case] = next_live.run(
                    q, install, plan, tag + "-slot", case, cpus[i], launch, study
                )
            print(case, flush=True)
        return results

    with (
        patch.multiple(next_live, parse=choice.parse, commands=menu),
        ThreadPoolExecutor(max_workers=len(cpus)) as pool,
    ):
        results = {
            k: v for batch in pool.map(lane, range(len(cpus))) for k, v in batch.items()
        }
    rows = [r for tag in TAGS for case in ROSTER for r in results[tag, case][0]]
    table(root / "calls.tsv", rows, not launch)
    return results


def grade(q, results, check):
    base = q / "schedule/producer/actions"
    root, exe = q / "live", q / "final/install/bin/larch3"
    slots = lookup(q / "slots/native.tsv")
    held = lookup(base / "held.tsv")
    summary = []
    for case in ROSTER:
        panel = [held[case, a] for a in ALL]
        actual = np.asarray([[int(r[k]) for k in TRACK] for r in panel])
        proof = np.asarray([bool(r["floor"]) for r in panel])
        signal = np.asarray(
            [int(slots[case, a]["slot_signal"]) for a in ALL], dtype=np.uint64
        )
        for tag in TAGS:
            bought, stop = results[tag, case]
            model = q / "policy" / tag / (case + ".model")
            parsed = choice.parse(model)
            require(parsed.joint == (tag == "spectral"), "wrong advice version")
            events, _ = choice.decide(parsed, actual, signal, proof, "bellman2")
            file = root / tag / case / "control.feedback"
            expected = payload(proof, signal, actual)
            if not check and not file.exists():
                file.write_text(expected)
            require(file.read_text() == expected, "changed feedback")
            work, _ = choice.audit(exe, model, file, "bellman2", parsed.joint, events)
            require(work == stop["work"], "replay work")
            for event, b in zip(events, bought, strict=True):
                a = ALL[event["action"]]
                control = held[case, a]
                witness = base / "held/runs" / case / a / "run/witness.pb"
                require(
                    a == b["name"]
                    and digest(witness) == b["witness_sha"]
                    and all(
                        control[k] == ("" if b[k] is None else str(b[k])) for k in KEYS
                    )
                    and all(
                        b[k] == event[k]
                        for k in ("support", "mass", "matching", "stalls", "slot")
                    ),
                    ("live disagreement", case, tag, a),
                )
            require(
                sum(int(slots[case, b["name"]]["work"]) for b in bought)
                == stop["slot_work"],
                "slot work",
            )
            summary.append(
                {
                    "case": case,
                    "tag": tag,
                    "calls": len(bought),
                    "price": stop["best_total"],
                    "oracle": int(actual[:, -1].min()),
                    "bound": max((b["floor"] or 0) for b in bought),
                    "proofs": sum(b["proofs"] for b in bought),
                    "work": sum(b["work"] for b in bought),
                    "slot_work": stop["slot_work"],
                    "policy_work": work,
                }
            )
    table(root / "results.tsv", summary, check or (root / "results.tsv").exists())
    for tag in TAGS:
        rows = [r for r in summary if r["tag"] == tag]
        print(
            tag,
            sum(bool(r["bound"]) for r in rows),
            "covered",
            {
                k: sum(r[k] for r in rows)
                for k in summary[0]
                if k not in ("case", "tag", "bound")
            },
        )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", default="6,7")
    mode = cli.add_mutually_exclusive_group(required=True)
    for name in ("launch", "grade", "check"):
        mode.add_argument("--" + name, action="store_true")
    args = cli.parse_args()
    q = args.archive.resolve()
    data = execute(q, args.launch, affinity(args.cpus))
    if not args.launch:
        grade(q, data, args.check)
