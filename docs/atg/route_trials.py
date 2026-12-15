"""Generate and run a matched producer portfolio with a lifetime work allowance."""

import argparse
import json
import random
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from retention_trials import digest, read, save
from temporal_trials import load_fixture, stress

ARMS = ["base", "expand", "wide", "retain", "uphill", "exchange"]
CAP = 12_000_000
TRAIN = 30
HELD = 18
SETTINGS = [
    "--seconds",
    "120",
    "--rounds",
    "4",
    "--slice-jobs",
    "1",
    "--search-seconds",
    "16",
    "--proof-candidates",
    "0",
    "--proof-work",
    "5000000",
    "--seed",
    "799403361",
    "--route-work",
    str(CAP),
]


def prepare(folder, install):
    folder.mkdir()
    exe = install / "bin/larch3"
    helper = install / "share/larch3/larch3_joint_replay.py"
    plan = {
        "exe": str(exe),
        "helper": str(helper),
        "binary": digest(exe),
        "replay": digest(helper),
        "driver": digest(Path(__file__)),
        "settings": SETTINGS,
        "arms": ARMS,
        "cap": CAP,
        "train": [],
        "held": [],
        "pins": {},
        "ridge": 0.25,
        "fees": {"free": 0, "priced": 0.2},
    }
    for split, first, n in [("train", 450000, TRAIN), ("held", 510000, HELD)]:
        for i in range(n):
            for seven in (False, True):
                case = f"{split}{7 if seven else 5}-{i:03}"
                plan[split].append(case)
                data = stress(first + i, seven)
                rng = random.Random(82290011 + first + i)
                ref = data["reference"]
                cols = list(range(len(ref)))
                cols.extend(
                    rng.choices(cols, k=len(cols) // (4 if split == "held" else 6))
                )
                rng.shuffle(cols)
                if i % 2:
                    data["trees"][1:] = reversed(data["trees"][1:])

                def seq(s, cols=cols):
                    return "".join(s[k] for k in cols).encode()

                leaves = {n: seq(s) for n, s in data["leaves"].items()}
                path = folder / "inputs" / case
                path.mkdir(parents=True)
                for k, tree in enumerate(data["trees"]):
                    file = path / f"{k}.pb"
                    load_fixture(file, seq(ref), leaves, [tree])
                    plan["pins"][str(file.relative_to(folder))] = digest(file)
    save(folder / "PLAN.json", plan)


def receipt(dest):
    checked = read(dest / "replay.json")
    result = read(dest / "RESULT.json")
    if any(
        checked[k] != result[k] for k in ("lower_bound", "upper_bound", "gap", "status")
    ) or any(
        checked["best_checked"][k] != result["best_checked"][k]
        for k in ("TOTAL", "actual_UA", "literal_sha256")
    ):
        raise ValueError(f"replay mismatch {dest}")
    if result["pending"] or (
        not result["globally_optimal"]
        and (result["searches"] != 4 or result["stop"] != "round_limit")
    ):
        raise ValueError(f"incomplete {dest}")
    routes = []
    spent = 0
    for line in (dest / "LEDGER.jsonl").read_text().splitlines():
        e = json.loads(line)
        if e["event"] == "route":
            if e["id"] != len(routes) or e["budget"] != CAP - spent:
                raise ValueError((dest, e))
            routes.append(e)
        elif e["event"] in (
            "root_repair",
            "retention",
            "uphill",
            "exchange",
            "request",
            "condition",
        ):
            if (
                not routes
                or e["route"] != len(routes) - 1
                or e["allowance"] != CAP - spent
            ):
                raise ValueError((dest, e))
        else:
            continue
        spent += e["work"]
        if spent > CAP:
            raise ValueError((dest, e))
    total = sum(
        result.get(k + "_work", 0)
        for k in (
            "decision",
            "root",
            "retention",
            "uphill",
            "exchange",
            "request",
            "conditional",
        )
    )
    if (
        not routes
        or len(routes) != result["routes"]
        or spent != total
        or spent != result["route_work"]
        or CAP - spent != result["route_remaining"]
    ):
        raise ValueError((dest, spent, total))
    return result, routes


def trial(folder, plan, case, arm, tokens):
    exe = plan["exe"]
    src = folder / "inputs" / case
    dest = folder / "runs" / case / arm
    dest.parent.mkdir(parents=True, exist_ok=True)
    label = arm if arm in ARMS else "auto"
    cmd = [
        exe,
        "joint",
        "--shared-grammar",
        "--source",
        str(src / "0.pb"),
        "--donor",
        str(src / "1.pb"),
        "--donor",
        str(src / "2.pb"),
        "--out",
        str(dest),
        *SETTINGS,
        "--route",
        label,
    ]
    if label in ("retain", "auto"):
        cmd += [
            "--retain",
            "3",
            "--retain-batch",
            "1",
            "--retain-panel",
            "32",
            "--retain-degree",
            "3",
            "--retain-order",
            "direct",
        ]
    if label in ("uphill", "auto"):
        cmd += ["--uphill", "1", "--uphill-panel", "32", "--uphill-order", "dedup"]
    if arm in tokens:
        cmd += ["--route-model", tokens[arm]]
    if (dest / "replay.json").exists():
        if read(dest / "argv.json") != cmd:
            raise ValueError(dest)
    else:
        status = subprocess.run(cmd, check=False, capture_output=True, timeout=160)
        if status.returncode not in (0, 3):
            raise RuntimeError((case, arm, status.stderr[:500]))
        save(dest / "argv.json", cmd)
        checked = subprocess.check_output(
            [sys.executable, "-B", plan["helper"], dest, "--larch3", exe], timeout=120
        )
        save(dest / "replay.json", json.loads(checked))
    result, routes = receipt(dest)
    print(
        case,
        arm,
        result["best_checked"]["TOTAL"],
        result["route_work"],
        [e["selected"] for e in routes],
        flush=True,
    )


def validate(folder):
    plan = read(folder / "PLAN.json")
    if (
        digest(Path(plan["exe"])) != plan["binary"]
        or digest(Path(plan["helper"])) != plan["replay"]
        or digest(Path(__file__)) != plan["driver"]
    ):
        raise ValueError("changed executable, replay or driver")
    for path, pin in plan["pins"].items():
        if digest(folder / path) != pin:
            raise ValueError(path)
    return plan


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("stage", choices=["prepare", "train", "held"])
    parser.add_argument("--install", type=Path)
    parser.add_argument("--workers", type=int, default=3)
    args = parser.parse_args()
    folder = args.folder.resolve()
    if args.stage == "prepare":
        if not args.install:
            parser.error("prepare needs --install")
        return prepare(folder, args.install.resolve())
    plan = validate(folder)
    tokens = {}
    arms = ARMS.copy()
    if args.stage == "held":
        model = read(folder / "models.json")
        if model["plan"] != digest(folder / "PLAN.json"):
            raise ValueError("changed plan")
        tokens = model["tokens"]
        arms += ["auto", *tokens]
    with ThreadPoolExecutor(max_workers=args.workers) as pool:
        jobs = [
            pool.submit(trial, folder, plan, case, arm, tokens)
            for case in plan[args.stage]
            for arm in arms
        ]
        for j in jobs:
            j.result()


if __name__ == "__main__":
    main()
