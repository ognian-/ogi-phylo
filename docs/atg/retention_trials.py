"""Generate and independently replay longitudinal interventions. Use fresh destinations."""

import argparse
import json
import random
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from temporal_trials import cohort, digest

SLOTS = 3
SEED = 799403361
CONTROLS = ("direct", "rank", "ridge", "shuffled", "no_transport", "no_direction")
POLICIES = ("direct", "random", "pair", "triple", "temporal")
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
    "--root-work",
    "100000000",
    "--seed",
    str(SEED),
]


def read(path):
    return json.loads(path.read_bytes())


def save(path, data):
    with path.open("x") as stream:
        json.dump(data, stream, indent=2, allow_nan=False)
        stream.write("\n")


def prepare(folder, inputs, install):
    folder.mkdir()
    exe = install / "bin/larch3"
    helper = install / "share/larch3/larch3_joint_replay.py"
    train, held, pins = [], [], {}
    for case, _, family in cohort():
        (held if family.startswith("fresh") else train).append(case)
        pins[case] = [digest(inputs / case / f"{i}.pb") for i in range(3)]
    save(
        folder / "PLAN.json",
        {
            "exe": str(exe),
            "helper": str(helper),
            "inputs": str(inputs),
            "pins": pins,
            "driver": digest(Path(__file__)),
            "binary": digest(exe),
            "replay": digest(helper),
            "train": train,
            "held": held,
            "seed": SEED,
            "slots": SLOTS,
            "controls": CONTROLS,
            "policies": POLICIES,
            "rank": 2,
            "ridge": 0.1,
            "target": "fourth search TOTAL",
            "settings": SETTINGS,
        },
    )


def trial(
    folder, plan, case, arm, *, order="direct", actions=None, token=None, batch=SLOTS
):
    exe = plan["exe"]
    src = Path(plan["inputs"]) / case
    dest = folder / "runs" / case / arm
    dest.parent.mkdir(parents=True, exist_ok=True)
    command = [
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
    ]
    if arm != "off":
        command += [
            "--retain",
            str(SLOTS),
            "--retain-batch",
            str(batch),
            "--retain-panel",
            "64",
            "--retain-degree",
            "3",
            "--retain-work",
            "100000000",
            "--retain-order",
            order,
        ]
        if actions is not None:
            command += ["--retain-plan", ",".join(map(str, actions))]
        if token:
            command += ["--retain-model", token]
    receipt = dest / "replay.json"
    if receipt.exists():
        if read(dest / "argv.json") != command:
            raise ValueError(f"mismatched invocation {dest}")
    else:
        status = subprocess.run(command, capture_output=True, check=False, timeout=160)
        if status.returncode not in (0, 3):
            raise RuntimeError((case, arm, status.stderr[:500]))
        save(dest / "argv.json", command)
        checked = subprocess.check_output(
            [sys.executable, "-B", plan["helper"], dest, "--larch3", exe], timeout=120
        )
        save(receipt, json.loads(checked))
    checked = read(receipt)
    result = read(dest / "RESULT.json")
    if any(
        checked[k] != result[k] for k in ("lower_bound", "upper_bound", "gap", "status")
    ) or any(
        checked["best_checked"][k] != result["best_checked"][k]
        for k in ("TOTAL", "actual_UA", "literal_sha256")
    ):
        raise ValueError(f"replay mismatch {dest}")
    if result["searches"] != 4 or result["pending"] or result["stop"] != "round_limit":
        raise ValueError(f"incomplete {dest}")
    return dest


def interventions(folder, plan, case):
    # Uniform draws without replacement within a decision. Only the
    # primary draw propagates to the next decision. Never consult outcomes.
    rng = random.Random(f"{SEED}:{case}")
    actions = ["-"] * SLOTS
    base = trial(folder, plan, case, "hold", actions=actions)
    schedule = []
    for i in range(SLOTS):
        panel = read(base / f"retain-{i:06}.json")
        n = panel["eligible"]
        if not n:
            break
        two = int(case.split("-")[1]) < 12
        picks = rng.sample(range(n), min(2 if two else 1, n))
        parent = base
        for j, index in enumerate(picks):
            branch = actions.copy()
            branch[i] = index
            run = trial(folder, plan, case, f"draw{i}{'ab'[j]}", actions=branch)
            observed = read(run / f"retain-{i:06}.json")
            if observed["rights"] != panel["rights"] or observed["rank"] != index:
                raise ValueError(f"intervention mismatch {run}")
            schedule.append(
                {
                    "slot": i,
                    "parent": parent.name,
                    "action": run.name,
                    "rank": index,
                    "eligible": n,
                    "inclusion": len(picks) / n,
                    "mark": observed["mark"],
                }
            )
            if not j:
                base = run
        actions[i] = picks[0]
    dest = folder / "runs" / case / "draws.json"
    if dest.exists():
        if read(dest) != schedule:
            raise ValueError(f"changed schedule {case}")
    else:
        save(dest, schedule)


def experiment(folder, plan, case, stage, tokens):
    inputs = Path(plan["inputs"]) / case
    if plan["pins"][case] != [digest(inputs / f"{i}.pb") for i in range(3)]:
        raise ValueError(f"changed inputs {case}")
    if stage in ("train", "forks"):
        interventions(folder, plan, case)
    elif stage == "policy":
        trial(folder, plan, case, "hold", actions=["-"] * SLOTS)
        trial(folder, plan, case, "off")
        for arm in POLICIES:
            trial(folder, plan, case, arm, order=arm)
        for arm in CONTROLS:
            trial(
                folder, plan, case, "fit_" + arm, order="predictive", token=tokens[arm]
            )
    else:
        trial(folder, plan, case, "spread_hold", actions=["-"] * SLOTS, batch=1)
        trial(folder, plan, case, "spread_triple", order="triple", batch=1)
        trial(
            folder,
            plan,
            case,
            "spread_rank",
            order="predictive",
            token=tokens["rank"],
            batch=1,
        )
    return case


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument(
        "stage", choices=("prepare", "train", "forks", "policy", "spread")
    )
    parser.add_argument("--install", type=Path)
    parser.add_argument("--inputs", type=Path)
    parser.add_argument("--workers", type=int, default=6)
    args = parser.parse_args()
    folder = args.folder.resolve()
    if args.stage == "prepare":
        if not (args.install and args.inputs):
            parser.error("prepare needs --install and --inputs")
        prepare(folder, args.inputs.resolve(), args.install.resolve())
        return
    plan = read(folder / "PLAN.json")
    if (
        digest(Path(plan["exe"])) != plan["binary"]
        or digest(Path(plan["helper"])) != plan["replay"]
        or digest(Path(__file__)) != plan["driver"]
    ):
        raise ValueError("driver, executable or replay helper changed")
    cases = plan["train"] if args.stage == "train" else plan["held"]
    tokens = {}
    if args.stage != "train":
        frozen = read(folder / "frozen.json")
        if frozen["plan"] != digest(folder / "PLAN.json"):
            raise ValueError("unexpected policy plan")
        tokens = frozen["tokens"]
    with ThreadPoolExecutor(max_workers=args.workers) as pool:
        for i, case in enumerate(
            pool.map(lambda c: experiment(folder, plan, c, args.stage, tokens), cases),
            1,
        ):
            print(i, case, flush=True)


if __name__ == "__main__":
    main()
