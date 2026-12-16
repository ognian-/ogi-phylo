"""Exercise the installed joint portfolio command, then audit held outcomes.

Launch operates only on the prefix model, proposed files and one common
arrival. After the branch directories and official replay logs exist,
grade may open the separate full-panel controls to check the decisions.
"""

import argparse
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from typing import NamedTuple

from frontier_actions import digest, invoke, read, require, table, write
from geo_actions import affinity
from next_confirm_fresh import SEED as CONFIRM
from next_fresh import CASES, SEED
from next_live_branch import TRACK, fingerprint, inspect
from next_policy_choice import parse
from response_schedule import panel_plan
from response_work import PRODUCTION, VERIFICATION
from survive_predict import ALL

ROSTER = CASES[:16]


class Study(NamedTuple):
    seed: int
    tags: tuple
    flags: tuple
    policy: str


ORIGINAL = Study(
    SEED,
    ("direct-plain", "direct-slot"),
    ("3", "--bellman", "--insurance"),
    "bellman3i",
)
REPLICATION = Study(
    CONFIRM, ("quartet_full-plain", "quartet_full-slot"), ("2", "--bellman"), "bellman2"
)


def commands(q, install, plan, tag, case, study):
    model = q / "policy" / tag / (case + ".model")
    expected = read(q / "policy/freeze.json")["models"][tag + "/" + model.name]
    require(digest(model) == expected, ("changed model", model))
    panel = parse(model)
    hold = plan["jobs"][case + "/hold"]
    for i, name in enumerate(ALL):
        job = plan["jobs"][case + "/" + name]
        require(
            job["actions"] == panel.paths[i]
            and job["prefix"] == hold["prefix"]
            and job["next"] == hold["next"],
            ("changed menu", case, name),
        )
        for path in (*job["prefix"], *job["actions"], job["next"]):
            require(digest(Path(path)) == plan["pins"][path], ("changed literal", path))
    exe = install / "bin/larch3"
    folder = q / "live" / tag / case
    source, *common = hold["prefix"]
    args = [
        exe,
        "joint",
        "--portfolio",
        model,
        hold["next"],
        *study.flags,
        "--shared-grammar",
        "--source",
        source,
        "--out",
        folder / "branches",
        *plan["settings"],
        "--proof-total-work",
        PRODUCTION,
        "--verify-total-work",
        VERIFICATION,
    ]
    for path in common:
        args += ["--donor", path]
    return folder, list(map(str, args)), model


def records(path):
    calls, stops = [], []
    for line in path.read_text().splitlines():
        if line.startswith(("portfolio_call ", "portfolio_stop ")):
            label, *tokens = line.split()
            parts = dict(t.split("=", 1) for t in tokens)
            require(
                not stops and len(parts) == len(tokens), ("invalid record", path, line)
            )
            row = {k: int(v) if v.isdecimal() else v for k, v in parts.items()}
            (calls if label == "portfolio_call" else stops).append(row)
    (stop,) = stops
    require(
        0 < len(calls) == stop["calls"] == len({c["action"] for c in calls}) <= 3, path
    )
    prior = 0
    for call in calls:
        require(
            prior < call["work"] <= stop["work"]
            and call["action"] < len(ALL)
            and call["total"] == call["score_4"],
            call,
        )
        prior = call["work"]
    best = min(calls, key=lambda c: c["total"])
    require(
        stop["best_action"] == best["action"] and stop["best_total"] == best["total"],
        stop,
    )
    return calls, stop


def execute(folder, cmd, cpu, name, launch):
    if launch:
        invoke(folder, cmd, cpu, name, (0,))
    rec = read(folder / (name + ".json"))
    pinned = list(map(str, cmd))
    if name.startswith("verify-"):
        pinned = pinned[1:]
    require(
        rec["returncode"] == 0 and rec["argv"][-len(pinned) :] == pinned,
        ("wrong invocation", folder, name),
    )
    return folder / (name + ".stdout")


def run(q, install, plan, tag, case, cpu, launch, study):
    folder, cmd, model = commands(q, install, plan, tag, case, study)
    if launch:
        folder.mkdir(parents=True)
    calls, stop = records(execute(folder, cmd, cpu, "portfolio", launch))
    parent = folder / "branches"
    require(not (parent / "RESULT.json").exists(), "unexpected umbrella certificate")
    require(
        {d.name for d in parent.glob("action-*")}
        == {f"action-{c['action']}" for c in calls},
        "changed branches",
    )
    results = []
    feedback = ["0 0 0 0 0 0 0"] * len(ALL)
    for i, c in enumerate(calls):
        index = c["action"]
        name = ALL[index]
        job = plan["jobs"][case + "/" + name]
        branch = parent / f"action-{index}"
        check = [
            sys.executable,
            "-B",
            install / "share/larch3/larch3_joint_replay.py",
            branch,
            "--larch3",
            cmd[0],
        ]
        report = execute(folder, check, cpu, f"verify-{index}", launch)
        result = inspect(branch, report, job, plan["pins"])
        slot = fingerprint(job, study.seed) if tag.endswith("-slot") else 0
        actual = [int(result["floor"] is not None), slot, *(result[k] for k in TRACK)]
        require(
            actual == [c["proof"], c["slot"], *(c[f"score_{k}"] for k in range(5))],
            ("actual feedback", c, actual),
        )
        if c["insurance"]:
            require(
                i
                and i + 1 == len(calls)
                and not any(r["floor"] is not None for r in results),
                "insurance eligibility",
            )
        feedback[index] = " ".join(map(str, actual))
        results.append(
            {
                "case": case,
                "tag": tag,
                "index": i,
                "name": name,
                **{
                    k: c[k]
                    for k in (
                        "slot",
                        "support",
                        "mass",
                        "matching",
                        "stalls",
                        "insurance",
                    )
                },
                "policy_work": c["work"],
                **result,
            }
        )
    # Dry replay observes only the chosen branches. Other rows contain no
    # score, proof or signal from the complete menu.
    path = folder / "paid.feedback"
    text = "\n".join(feedback) + "\n"
    if launch:
        path.write_text(text)
    require(path.read_text() == text, "changed feedback")
    dry = [cmd[0], "joint", "--portfolio-replay", model, path, *study.flags]
    dry_calls, dry_stop = records(execute(folder, dry, cpu, "dry", launch))
    parity(calls, stop, dry_calls, dry_stop)
    return results, stop


def parity(calls, stop, dry_calls, dry_stop):
    keys = (
        "action",
        "proof",
        "insurance",
        "slot",
        "mass",
        "support",
        "stalls",
        "matching",
        "work",
        *(f"score_{k}" for k in range(5)),
    )
    for a, b in zip(calls, dry_calls, strict=True):
        require(all(a[k] == b[k] for k in keys), ("changed choice", a, b))
    require(
        stop["work"] == dry_stop["work"] and not dry_stop["slot_work"], "policy meter"
    )


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("install", type=Path)
    cli.add_argument("--cpus", default="5,7")
    cli.add_argument(
        "--confirm",
        action="store_true",
        help="use the independent two-call confirmation panel",
    )
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--launch", action="store_true")
    mode.add_argument("--grade", action="store_true")
    mode.add_argument("--check", action="store_true")
    args = cli.parse_args()
    q, install = args.archive.resolve(), args.install.resolve()
    study = REPLICATION if args.confirm else ORIGINAL
    root = q / "live"
    plan = panel_plan(q, "producer")
    cpus = affinity(args.cpus) if not args.check else [0]
    panel = read(q / "schedule/producer/start.json")
    for path in (q / "fresh/actions/held/PLAN.json", q / "policy/freeze.json"):
        require(digest(path) == panel[str(path)], ("changed launch pin", path))
    pins = {
        str(f): digest(f)
        for f in (
            install / "bin/larch3",
            install / "share/larch3/larch3_joint_replay.py",
            q / "fresh/actions/held/PLAN.json",
            q / "policy/freeze.json",
        )
    }
    freeze = {
        "policy": list(study.flags),
        "cases": ROSTER,
        "models": list(study.tags),
        "pins": pins,
    }
    if args.launch:
        root.mkdir(exist_ok=True)
        require(not (root / "start.json").exists(), "preserve launch")
        write(root / "start.json", freeze)
    require(read(root / "start.json") == freeze, "changed launch")

    def lane(i):
        out = {}
        for case in ROSTER[i :: len(cpus)]:
            for tag in study.tags:
                out[tag, case] = run(
                    q, install, plan, tag, case, cpus[i], args.launch, study
                )
            print(case, flush=True)
        return out

    with ThreadPoolExecutor(max_workers=len(cpus)) as pool:
        results = {
            k: v for batch in pool.map(lane, range(len(cpus))) for k, v in batch.items()
        }
    ordered = [
        row for tag in study.tags for case in ROSTER for row in results[tag, case][0]
    ]
    table(root / "calls.tsv", ordered, not args.launch)
    if not args.launch:
        from next_live_grade import grade

        grade(q, install, plan, results, args.check, cpus[0], study)


if __name__ == "__main__":
    main()
