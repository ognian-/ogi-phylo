"""Generate, pin and run the delayed-action study on one native build.

Use a new folder. Run prepare --prior PREVIOUS/study, then train --install
INSTALL, freeze models.json and finally run held. Jobs interleave policies
within each founder. Saved receipts are checked again on a resumed run.
"""

import argparse
import json
import random
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from rank_trials import CAP, PANEL, RANK_WORK, SETTINGS, digest, read, save, tools
from route_trials import load_fixture, stress
from route_trials import receipt as check_lifetime

PAID = ("wide", "exchange", "abstain", "wait-wide", "wait-exchange")
CHEAP = tuple(f"cheap-{mode}" for mode in PAID)
DISCOVER = ("slots", "random", "positive", "slots4", "random4")
CONTROLS = (*CHEAP, *PAID, *DISCOVER, "old_joint")
FIRST, AUGMENT, ORDER = 1_461_780, 614_023_077, 918_003
PROBE = (
    "--rank-work",
    str(RANK_WORK),
    "--rank-panel",
    str(PANEL),
    "--rank-hub",
    "votes",
)
LEGACY = (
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
)


def fresh(path, i, seven):
    data = stress(FIRST + i, seven)
    rng = random.Random(AUGMENT + i)
    cols = list(range(len(data["reference"])))
    cols.extend(rng.choices(cols, k=len(cols) // 4))
    rng.shuffle(cols)
    if i % 2:
        data["trees"][1:] = reversed(data["trees"][1:])

    def seq(s):
        return "".join(s[k] for k in cols).encode()

    path.mkdir(parents=True)
    leaves = {n: seq(s) for n, s in data["leaves"].items()}
    for j, tree in enumerate(data["trees"]):
        load_fixture(path / f"{j}.pb", seq(data["reference"]), leaves, [tree])


def prepare(folder, prior, train_per_family=78):
    folder.mkdir(exist_ok=True)
    old = read(prior / "PLAN.json")
    cases = old["train"] + old["held"]
    if len(cases) != 156 or old["settings"] != SETTINGS:
        raise ValueError("unexpected prior design")
    plan = {
        "prior": digest(prior / "PLAN.json"),
        "old_joint": old["old_joint"],
        "train": cases[: 2 * train_per_family],
        "held": [],
        "settings": SETTINGS,
        "arms": PAID,
        "cheap": CHEAP,
        "controls": CONTROLS,
        "discover": DISCOVER,
        "probe": PROBE,
        "legacy": LEGACY,
        "rank_work": RANK_WORK,
        "panel": PANEL,
        "cap": CAP,
        "first": FIRST,
        "augment": AUGMENT,
        "order": ORDER,
        "pins": {},
        "sources": {
            name: digest(Path(__file__).with_name(name))
            for name in (
                "wait_trials.py",
                "rank_trials.py",
                "route_trials.py",
                "retention_trials.py",
                "expand_generated.py",
            )
        },
    }
    for case in plan["train"]:
        (folder / "inputs" / case).mkdir(parents=True)
        for k in range(3):
            rel = f"inputs/{case}/{k}.pb"
            shutil.copyfile(prior / rel, folder / rel)
            if digest(folder / rel) != old["pins"][rel]:
                raise ValueError(f"prior checksum {rel}")
    for i in range(30):
        for seven in (False, True):
            case = f"new{7 if seven else 5}-{i:03}"
            plan["held"].append(case)
            fresh(folder / "inputs" / case, i, seven)
    for case in plan["train"] + plan["held"]:
        for k in range(3):
            rel = f"inputs/{case}/{k}.pb"
            plan["pins"][rel] = digest(folder / rel)
    if len(set(plan["pins"].values())) != len(plan["pins"]):
        raise ValueError("duplicate input")
    save(folder / "PLAN.json", plan)


def validate(folder):
    plan = read(folder / "PLAN.json")
    for name, pin in plan["sources"].items():
        if digest(Path(__file__).with_name(name)) != pin:
            raise ValueError(f"changed driver {name}")
    for path, pin in plan["pins"].items():
        if digest(folder / path) != pin:
            raise ValueError(f"changed observation {path}")
    return plan


def gate(spec, case):
    """Use a frozen threshold or the preassigned per-founder purchase control."""
    token = spec.get("gate")
    assignment = spec.get("assignment")
    if assignment is None:
        return token
    if not token or not isinstance(assignment[case], bool):
        raise ValueError(f"invalid assignment {case}")
    version, _, body = token.split(",", 2)
    if version != "g1":
        raise ValueError("unknown purchase gate")
    return f"g1,{10**18 if assignment[case] else -1},{body}"


def arguments(arm, case, tokens, legacy):
    if arm in CHEAP:
        return ["--route", arm.removeprefix("cheap-")]
    if arm in PAID:
        return ["--route", arm, *PROBE]
    if arm in DISCOVER:
        return [
            "--route",
            "discover",
            "--neutral-mode",
            arm.removesuffix("4"),
            "--neutral-panel",
            str(PANEL),
            "--neutral-triples",
            "4" if arm.endswith("4") else "0",
        ]
    if arm == "old_joint":
        return ["--route", "auto", *LEGACY, "--route-model", legacy]
    spec = tokens[arm]
    threshold = gate(spec, case)
    tail = [] if threshold is None else ["--rank-gate", threshold]
    return ["--route", "rank", *PROBE, "--route-model", spec["model"], *tail]


def receipt(dest):
    """Reconcile the charged route events and the checked bound and witness."""
    r, events = check_lifetime(dest)
    proof = read(dest / "replay.json")
    if (
        proof["proofs"] != len(r["proofs"])
        or proof["grammar"]["source_sha256"] != r["grammar"]["source_sha256"]
    ):
        raise ValueError(f"incomplete proof replay {dest}")
    first = events[0]
    if r["settings"]["route_work"] != CAP or any(
        len(e["features"]) != 12 for e in events
    ):
        raise ValueError(f"unexpected route basis {dest}")
    if any("rank" in e or "gate" in e for e in events[1:]):
        raise ValueError(f"repeated decision {dest}")
    pilot = first.get("rank")
    if r.get("rank_work", 0) != (pilot["work"] if pilot else 0):
        raise ValueError(f"inconsistent rank work {dest}")
    if pilot and not 0 <= pilot["work"] <= min(
        RANK_WORK, pilot["allowance"], first["work"]
    ):
        raise ValueError(f"rank subcharge {dest}")
    return r, events


def trial(folder, pins, tokens, legacy, job):
    case, arm = job
    src = folder / "inputs" / case
    dest = folder / "runs" / case / arm
    dest.parent.mkdir(parents=True, exist_ok=True)
    opts = arguments(arm, case, tokens, legacy)
    cmd = [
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
        *opts,
    ]
    if not (dest / "replay.json").exists():
        status = subprocess.run(cmd, capture_output=True, check=False, timeout=160)
        if status.returncode not in (0, 3):
            raise RuntimeError((case, arm, status.stderr[:500]))
        save(dest / "argv.json", cmd)
        checked = subprocess.check_output(
            [sys.executable, "-B", pins["helper"], dest, "--larch3", pins["exe"]],
            timeout=120,
        )
        save(dest / "replay.json", json.loads(checked))
    if read(dest / "argv.json") != cmd:
        raise ValueError(f"changed command {dest}")
    r, events = receipt(dest)
    settings = r["settings"]
    if settings["route"] != opts[1] or (
        "--route-model" in opts
        and settings.get("route_model") != opts[opts.index("--route-model") + 1]
    ):
        raise ValueError(f"policy mismatch {dest}")
    if arm in PAID and "rank" not in events[0]:
        raise ValueError(f"missing pilot {dest}")
    if arm in CONTROLS and arm not in PAID and "rank" in events[0]:
        raise ValueError(f"unexpected pilot {dest}")
    return job


def jobs(cases, arms):
    for case in cases:
        order = list(arms)
        random.Random(f"{ORDER}:{case}").shuffle(order)
        for arm in order:
            yield case, arm


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("stage", choices=("prepare", "train", "held"))
    parser.add_argument("--prior", type=Path)
    parser.add_argument("--install", type=Path)
    parser.add_argument("--train-per-family", type=int, choices=(48, 78), default=78)
    parser.add_argument("--workers", type=int, choices=range(1, 17), default=10)
    args = parser.parse_args()
    folder = args.folder.resolve()
    stage = args.stage
    if stage == "prepare":
        if not args.prior:
            parser.error("prepare needs --prior")
        return prepare(folder, args.prior.resolve(), args.train_per_family)
    plan = validate(folder)
    tokens = {}
    arms = (*CHEAP, *PAID)
    if stage == "train":
        if not args.install:
            parser.error("train needs --install")
        pins = tools(args.install.resolve())
    else:
        pins = read(folder / "train.json")["tools"]
        install = (
            args.install.resolve() if args.install else Path(pins["exe"]).parents[1]
        )
        if tools(install) != pins:
            raise ValueError("changed training binary")
        model = read(folder / "models.json")
        if model["plan"] != digest(folder / "PLAN.json"):
            raise ValueError("changed plan")
        tokens = model["tokens"]
        if set(tokens).intersection(CONTROLS) or not all(
            v["model"].startswith("r2,") for v in tokens.values()
        ):
            raise ValueError("invalid learned arm names or tokens")
        arms = (*CONTROLS, *tokens)
    lock = {"tools": pins, "plan": digest(folder / "PLAN.json"), "arms": list(arms)}
    if stage == "held":
        lock["models"] = digest(folder / "models.json")
    manifest = folder / f"{stage}.json"
    if not manifest.exists():
        save(manifest, lock)
    if read(manifest) != lock:
        raise ValueError(f"changed stage {stage}")
    with ThreadPoolExecutor(max_workers=args.workers) as pool:
        run = pool.map(
            lambda job: trial(folder, pins, tokens, plan["old_joint"], job),
            jobs(plan[stage], arms),
        )
        for i, (case, arm) in enumerate(run, 1):
            print(i, case, arm, flush=True)


if __name__ == "__main__":
    main()
