"""Interleave retention forks with searches. Read the protocol in route_temporal.md."""

import argparse
import json
import random
import shutil
from concurrent.futures import ThreadPoolExecutor
from itertools import combinations
from pathlib import Path

from expand_generated import load_fixture, stress
from retention_trials import SEED, SETTINGS, SLOTS, digest, read, save, trial

CONTROLS = ("direct", "rank", "shuffled", "survival", "motion")
FOCUS = ("ties", "motion", "flip")
OFFSET = 711630


def create_held(path, i, asym):
    data = stress(OFFSET + i, asym)
    rng = random.Random(545260 + i)
    cols = list(range(len(data["reference"])))
    cols.extend(rng.choices(cols, k=len(cols) // 4))
    rng.shuffle(cols)
    if i % 2:
        data["trees"][1:] = reversed(data["trees"][1:])

    def seq(s):
        return "".join(s[k] for k in cols).encode()

    leaves = {n: seq(s) for n, s in data["leaves"].items()}
    for j, t in enumerate(data["trees"]):
        load_fixture(path / f"{j}.pb", seq(data["reference"]), leaves, [t])


def prepare(folder, src, install):
    folder.mkdir(exist_ok=True)
    split = {"train": [], "held": []}
    pins = {}
    for family, n, asym, stage in (
        ("stress", 24, False, "train"),
        ("asym", 24, True, "train"),
        ("route5", 16, False, "held"),
        ("route7", 16, True, "held"),
    ):
        for i in range(n):
            case = f"{family}-{i:03}"
            split[stage].append(case)
            path = folder / "inputs" / case
            path.mkdir(parents=True)
            if stage == "held":
                create_held(path, i, asym)
            else:
                for j in range(3):
                    shutil.copyfile(src / case / f"{j}.pb", path / f"{j}.pb")
            pins[case] = [digest(path / f"{j}.pb") for j in range(3)]
    exe = install / "bin/larch3"
    helper = install / "share/larch3/larch3_joint_replay.py"
    save(
        folder / "PLAN.json",
        {
            **split,
            "driver": digest(Path(__file__)),
            "exe": str(exe),
            "helper": str(helper),
            "inputs": str(folder / "inputs"),
            "binary": digest(exe),
            "replay": digest(helper),
            "pins": pins,
            "settings": SETTINGS,
            "slots": SLOTS,
            "batch": 1,
            "seed": SEED,
            "rank": 2,
            "ridge": 0.1,
            "controls": CONTROLS,
            "focus": FOCUS,
            "target": "search 4 TOTAL",
            "design": "sample one random feeder then one uniform differing-history equal-current pair at each actionable slot, else one uniform eligible. First draw propagates. Equal founder then slot then draw weight.",
        },
    )


def fork(folder, plan, case):
    rng = random.Random(f"interleave:{SEED}:{case}")
    actions = ["-"] * SLOTS
    base = trial(folder, plan, case, "hold", actions=actions, batch=1)
    draws = []
    for i in range(SLOTS):
        panel = read(base / f"retain-{i:06}.json")
        ledger = map(json.loads, (base / "LEDGER.jsonl").read_bytes().splitlines())
        event = next(e for e in ledger if e["event"] == "retention" and e["id"] == i)
        if event["searches"] != i or not event["complete"]:
            raise ValueError(f"unmatched search schedule {base}")
        if event["incumbent"] != panel["baseline"] or not panel["eligible"]:
            continue
        rows = [r for r in panel["rights"] if r["cost"] == panel["baseline"]]
        pairs = [
            (a, b)
            for a, b in combinations(range(len(rows)), 2)
            if rows[a]["features"][:12] == rows[b]["features"][:12]
            and rows[a]["features"][12:] != rows[b]["features"][12:]
        ]
        picks = list(rng.choice(pairs)) if pairs else [rng.randrange(len(rows))]
        rng.shuffle(picks)
        parent = base
        for j, k in enumerate(picks):
            branch = actions.copy()
            branch[i] = k
            run = trial(
                folder, plan, case, f"draw{i}{'ab'[j]}", actions=branch, batch=1
            )
            seen = read(run / f"retain-{i:06}.json")
            if (
                seen["rights"] != panel["rights"]
                or seen["rank"] != k
                or seen["mark"] != rows[k]["mark"]
            ):
                raise ValueError(f"rank mismatch {run}")
            draws.append(
                {
                    "slot": i,
                    "parent": parent.name,
                    "action": run.name,
                    "rank": k,
                    "mark": seen["mark"],
                    "eligible": len(rows),
                    "pairs": len(pairs),
                    "samples": len(picks),
                }
            )
            if not j:
                base = run
        actions[i] = picks[0]
    dest = base.parent / "draws.json"
    if not dest.exists():
        save(dest, draws)
    if read(dest) != draws:
        raise ValueError(f"schedule mismatch {case}")
    return case, len(draws)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("stage", choices=("prepare", "train", "held"))
    parser.add_argument("--install", type=Path)
    parser.add_argument("--inputs", type=Path)
    args = parser.parse_args()
    folder = args.folder.resolve()
    if args.stage == "prepare":
        prepare(folder, args.inputs.resolve(), args.install.resolve())
        return
    plan = read(folder / "PLAN.json")
    if (
        plan["driver"] != digest(Path(__file__))
        or plan["binary"] != digest(Path(plan["exe"]))
        or plan["replay"] != digest(Path(plan["helper"]))
    ):
        raise ValueError("unrecognized driver or tools")
    if args.stage == "held" and read(folder / "frozen.json")["plan"] != digest(
        folder / "PLAN.json"
    ):
        raise ValueError("not frozen")

    def run(case):
        if [digest(folder / "inputs" / case / f"{j}.pb") for j in range(3)] != plan[
            "pins"
        ][case]:
            raise ValueError(case)
        return fork(folder, plan, case)

    with ThreadPoolExecutor(max_workers=2) as pool:
        for j, result in enumerate(pool.map(run, plan[args.stage]), 1):
            print(j, *result, flush=True)


if __name__ == "__main__":
    main()
