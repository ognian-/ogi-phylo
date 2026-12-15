"""Generate and run the matched lifetime-budget study.

Prepare with --prior /path/to/atg-route.../final/portfolio and --install
/path/to/atg-route.../conditional-build/install. Then run controls (blinded
progress only), train --install NEW, fit models.json with rank_grade.py,
and run held --install NEW. New builds are pinned independently of the
historical controls. The held stage also checks the old control receipts.
"""

import argparse
import json
import random
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from route_trials import CAP, SETTINGS, digest, load_fixture, read, save, stress
from route_trials import receipt as check_lifetime

PAID = ("wide", "exchange", "abstain")
CONTROLS = ("old_wide", "old_exchange", "old_joint")
PANEL = 8
RANK_WORK = 3_000_000
FIRST = 927360
AUGMENT = 246109219


def tools(install):
    exe = install / "bin/larch3"
    helper = install / "share/larch3/larch3_joint_replay.py"
    return {
        "exe": str(exe),
        "helper": str(helper),
        "binary": digest(exe),
        "replay": digest(helper),
    }


def fresh(path, i, seven):
    data = stress(FIRST + i, seven)
    rng = random.Random(AUGMENT + i)
    ref = data["reference"]
    columns = list(range(len(ref)))
    columns.extend(rng.choices(columns, k=len(columns) // 4))
    rng.shuffle(columns)
    if i % 2:
        data["trees"][1:] = reversed(data["trees"][1:])

    def seq(s):
        return "".join(s[k] for k in columns).encode()

    leaves = {n: seq(s) for n, s in data["leaves"].items()}
    path.mkdir(parents=True)
    for k, tree in enumerate(data["trees"]):
        load_fixture(path / f"{k}.pb", seq(ref), leaves, [tree])


def prepare(folder, prior, install):
    folder.mkdir(exist_ok=True)
    old = read(prior / "PLAN.json")
    pair = prior.parents[1] / "pair/pair.json"
    baseline = read(pair)
    previous = tools(install)
    if (
        baseline["exe"] != previous["binary"]
        or baseline["replay"] != previous["replay"]
    ):
        raise ValueError("use the installed two-arm baseline")
    plan = {
        "train": old["train"] + old["held"],
        "held": [],
        "prior": digest(prior / "PLAN.json"),
        "pair": digest(pair),
        "controls": CONTROLS,
        "old_joint": baseline["model"],
        "historical": previous,
        "arms": PAID,
        "settings": SETTINGS,
        "cap": CAP,
        "panel": PANEL,
        "rank_work": RANK_WORK,
        "first": FIRST,
        "augment": AUGMENT,
        "pins": {},
        "sources": {
            name: digest(Path(__file__).with_name(name))
            for name in (
                "rank_trials.py",
                "route_trials.py",
                "retention_trials.py",
                "expand_generated.py",
            )
        },
    }
    for case in plan["train"]:
        dest = folder / "inputs" / case
        dest.mkdir(parents=True)
        for k in range(3):
            rel = f"inputs/{case}/{k}.pb"
            shutil.copyfile(prior / rel, folder / rel)
            if digest(folder / rel) != old["pins"][rel]:
                raise ValueError(f"prior pin {rel}")
    for i in range(30):
        for seven in (False, True):
            case = f"fresh{7 if seven else 5}-{i:03}"
            plan["held"].append(case)
            fresh(folder / "inputs" / case, i, seven)
    for case in plan["train"] + plan["held"]:
        for k in range(3):
            rel = f"inputs/{case}/{k}.pb"
            plan["pins"][rel] = digest(folder / rel)
    if len(plan["train"]) != 96 or len(set(plan["pins"].values())) != 156 * 3:
        raise ValueError("unexpected duplicate input")
    save(folder / "PLAN.json", plan)


def validate(folder):
    plan = read(folder / "PLAN.json")
    for name, pin in plan["sources"].items():
        if digest(Path(__file__).with_name(name)) != pin:
            raise ValueError(f"changed driver {name}")
    for rel, pin in plan["pins"].items():
        if digest(folder / rel) != pin:
            raise ValueError(f"changed input {rel}")
    return plan


def receipt(dest):
    """Check all event charges and the independently replayed tree and interval."""
    r, events = check_lifetime(dest)
    proof = read(dest / "replay.json")
    if (
        proof["proofs"] != len(r["proofs"])
        or proof["grammar"]["source_sha256"] != r["grammar"]["source_sha256"]
    ):
        raise ValueError(f"incomplete proof replay {dest}")
    if r["settings"]["route_work"] != CAP or any(
        len(e["features"]) != 12 for e in events
    ):
        raise ValueError(f"wrong decision basis {dest}")
    if dest.name not in CONTROLS:
        q = events[0]["rank"]
        if not (0 <= q["work"] <= min(RANK_WORK, events[0]["work"])):
            raise ValueError(f"rank subcharge {dest}")
    return r, events


def trial(folder, pins, tokens, case, arm):
    dest = folder / "runs" / case / arm
    src = folder / "inputs" / case
    dest.parent.mkdir(parents=True, exist_ok=True)
    mode = (
        "auto"
        if arm == "old_joint"
        else arm[4:]
        if arm in CONTROLS
        else arm
        if arm in PAID
        else "rank"
    )
    argv = [
        pins["exe"],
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
        mode,
    ]
    if mode == "auto":
        argv += [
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
            "--uphill",
            "1",
            "--uphill-panel",
            "32",
            "--uphill-order",
            "dedup",
        ]
    if arm not in CONTROLS:
        argv += ["--rank-work", str(RANK_WORK), "--rank-panel", str(PANEL)]
    if arm in tokens:
        argv += ["--route-model", tokens[arm]]
    if not (dest / "replay.json").exists():
        status = subprocess.run(argv, check=False, capture_output=True, timeout=160)
        if status.returncode not in (0, 3):
            raise RuntimeError((case, arm, status.stderr[:300]))
        save(dest / "argv.json", argv)
        checked = subprocess.check_output(
            [sys.executable, "-B", pins["helper"], dest, "--larch3", pins["exe"]],
            timeout=120,
        )
        save(dest / "replay.json", json.loads(checked))
    if read(dest / "argv.json") != argv:
        raise ValueError(f"changed command {dest}")
    r, _ = receipt(dest)
    if r["settings"]["route"] != mode or r["settings"].get("route_model") != tokens.get(
        arm
    ):
        raise ValueError(f"changed policy {dest}")
    return case, arm


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("stage", choices=("prepare", "controls", "train", "held"))
    parser.add_argument("--prior", type=Path)
    parser.add_argument("--install", type=Path)
    parser.add_argument("--workers", type=int, choices=range(1, 5), default=4)
    args = parser.parse_args()
    folder = args.folder.resolve()
    stage = args.stage
    if stage == "prepare":
        if not args.prior or not args.install:
            parser.error("prepare needs --prior and --install")
        return prepare(folder, args.prior.resolve(), args.install.resolve())
    plan = validate(folder)
    tokens = {}
    arms = PAID
    if stage == "controls":
        arms = CONTROLS
        tokens = {"old_joint": plan["old_joint"]}
        pins = plan["historical"]
        if tools(Path(pins["exe"]).parents[1]) != pins:
            raise ValueError("changed historical executable")
    elif args.install:
        pins = tools(args.install.resolve())
    elif stage == "held":
        pins = read(folder / "train.json")["tools"]
    else:
        parser.error("train needs --install")
    if stage == "held":
        if (
            read(folder / "train.json")["tools"] != pins
            or tools(Path(pins["exe"]).parents[1]) != pins
        ):
            raise ValueError("changed training binary")
        model = read(folder / "models.json")
        if model["plan"] != digest(folder / "PLAN.json"):
            raise ValueError("changed plan")
        tokens = model["tokens"]
        if set(tokens).intersection((*PAID, *CONTROLS, "heuristic")) or not all(
            v.startswith("r1,") for v in tokens.values()
        ):
            raise ValueError("invalid learned arm names or tokens")
        arms = (*PAID, "heuristic", *tokens)
        for case in plan["held"]:
            for name in CONTROLS:
                receipt(folder / "runs" / case / name)
    lock = {"tools": pins, "plan": digest(folder / "PLAN.json"), "arms": list(arms)}
    if stage == "held":
        lock["models"] = digest(folder / "models.json")
    manifest = folder / f"{stage}.json"
    if not manifest.exists():
        save(manifest, lock)
    if read(manifest) != lock:
        raise ValueError(f"changed stage {stage}")
    cases = plan["train" if stage == "train" else "held"]
    with ThreadPoolExecutor(max_workers=args.workers) as pool:
        jobs = ((c, a) for c in cases for a in arms)
        for i, (case, arm) in enumerate(
            pool.map(lambda job: trial(folder, pins, tokens, *job), jobs), 1
        ):
            print(i, case, arm, flush=True)


if __name__ == "__main__":
    main()
