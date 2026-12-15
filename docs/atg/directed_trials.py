"""Generate and run matched four-round directed grammar experiments.

python3 -B docs/atg/directed_trials.py STUDY prepare [--per-family 30]
python3 -B docs/atg/directed_trials.py STUDY run --install INSTALL --workers 8
python3 -B docs/atg/directed_report.py STUDY REPORT

The run stage freezes the native binary, independent replay, named arms and
cohort before launching any trial. Rerunning the command checks prior receipts.
"""

import argparse
import json
import os
import random
import subprocess
import sys
import tempfile
import time
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from rank_trials import CAP, PANEL, SETTINGS, digest, read, save, tools
from route_trials import load_fixture, stress

FIRST, AUGMENT, ORDER = 2_501_382, 354_239_871, 9_181_671


def generate(path, i, seven):
    """Use a separate seed stream for each family and alternate donor order."""
    data = stress(FIRST + i, seven)
    rng = random.Random(AUGMENT + i + 10_000 * seven)
    columns = list(range(len(data["reference"])))
    columns.extend(rng.choices(columns, k=len(columns) // 4))
    rng.shuffle(columns)
    if i % 2:
        data["trees"][1:] = reversed(data["trees"][1:])

    def seq(s):
        return "".join(s[k] for k in columns).encode()

    path.mkdir(parents=True)
    leaves = {n: seq(s) for n, s in data["leaves"].items()}
    for j, tree in enumerate(data["trees"]):
        load_fixture(path / f"{j}.pb", seq(data["reference"]), leaves, [tree])


def prepare(folder, per_family):
    cases, pins = [], {}
    for i in range(per_family):
        for family in (5, 7):
            case = f"directed{family}-{i:03d}"
            cases.append(case)
            generate(folder / "inputs" / case, i, family == 7)
            for k in range(3):
                rel = f"inputs/{case}/{k}.pb"
                pins[rel] = digest(folder / rel)
    if len(set(pins.values())) != len(pins):
        raise ValueError("duplicate observation")
    root = Path(__file__).resolve().parents[2]
    save(
        folder / "PLAN.json",
        {
            "cases": cases,
            "pins": pins,
            "settings": SETTINGS,
            "cap": CAP,
            "panel": PANEL,
            "first": FIRST,
            "augment": AUGMENT,
            "order": ORDER,
            "generator": {
                rel: digest(root / rel)
                for rel in (
                    "docs/atg/expand_generated.py",
                    "tests/topology_certify/repl.py",
                )
            },
        },
    )


def validate(folder):
    plan = read(folder / "PLAN.json")
    root = Path(__file__).resolve().parents[2]
    if plan["settings"] != SETTINGS or plan["cap"] != CAP or plan["panel"] != PANEL:
        raise ValueError("changed protocol")
    for base, key in ((folder, "pins"), (root, "generator")):
        for path, pin in plan[key].items():
            if digest(base / path) != pin:
                raise ValueError(f"changed {path}")
    return plan


ACCESS_WORK = 3_000_000
ACCESS = ("observe", "new", "screened", "single", "pair")
ARMS = (
    "exchange",
    "positive",
    "slots",
    "random",
    "parent8",
    "parent9",
    "context",
    *ACCESS,
    "changed",
    "shuffle",
)
CHARGES = {
    "route": "decision",
    "exchange": "exchange",
    "root_repair": "root",
    "request": "request",
    "condition": "conditional",
    "access": "access",
}


def options(arm):
    if arm == "exchange":
        return ["--route", arm]
    mode = (
        "parent"
        if arm.startswith("parent")
        else arm
        if arm in ("positive", "random", "context")
        else "slots"
    )
    opts = [
        "--route",
        "discover",
        "--neutral-mode",
        mode,
        "--neutral-panel",
        str(PANEL + int(arm == "parent9")),
        "--neutral-triples",
        "0",
    ]
    if arm in ACCESS:
        opts += [
            "--access-work",
            str(ACCESS_WORK),
            "--access-panel",
            "40",
            "--access-rounds",
            "1",
        ]
        if arm != "observe":
            opts += ["--post-request", "new" if arm == "screened" else arm]
        if arm == "screened":
            opts += ["--access-screen"]
    if arm in ("changed", "shuffle"):
        opts += ["--proof-priority", arm]
    return opts


def command(folder, pins, case, arm):
    dest = folder / "runs" / case / arm
    inputs = folder / "inputs" / case
    return [
        pins["exe"],
        "joint",
        "--shared-grammar",
        "--source",
        str(inputs / "0.pb"),
        "--donor",
        str(inputs / "1.pb"),
        "--donor",
        str(inputs / "2.pb"),
        "--out",
        str(dest),
        *SETTINGS,
        *options(arm),
    ]


def invoke(argv, accepted):
    # wait4 accounts only for this process tree even with simultaneous workers.
    start = time.monotonic_ns()
    with tempfile.TemporaryFile() as out, tempfile.TemporaryFile() as err:
        with subprocess.Popen(
            ["timeout", "-k", "5", "200", *argv], stdout=out, stderr=err
        ) as proc:
            _, status, usage = os.wait4(proc.pid, 0)
            proc.returncode = os.waitstatus_to_exitcode(status)
        if proc.returncode not in accepted:
            err.seek(0)
            raise RuntimeError((argv, proc.returncode, err.read(2000)))
        out.seek(0)
        return out.read(), {
            "argv": argv,
            "wall_ns": time.monotonic_ns() - start,
            "cpu_s": usage.ru_utime + usage.ru_stime,
            "rss_kib": usage.ru_maxrss,
            "returncode": proc.returncode,
        }


def receipt(dest):
    """Reconcile the independent proof replay, timeline and lifetime accounting."""
    r, proof = (read(dest / p) for p in ("RESULT.json", "replay.json"))
    events = [
        json.loads(line) for line in (dest / "LEDGER.jsonl").read_text().splitlines()
    ]
    if any(
        proof[k] != r[k]
        for k in (
            "lower_bound",
            "upper_bound",
            "gap",
            "status",
            "globally_optimal",
            "grammar",
            "observations_sha256",
            "reference_sha256",
        )
    ) or any(
        proof["best_checked"][k] != r["best_checked"][k]
        for k in ("TOTAL", "actual_UA", "literal_sha256")
    ):
        raise ValueError(f"unmatched replay {dest}")
    if (
        r["pending"]
        or not r["globally_optimal"]
        and (r["searches"] != 4 or r["stop"] != "round_limit")
    ):
        raise ValueError(f"incomplete {dest}")
    verified = [e for e in events if e["event"] == "proof" and e["verified"]]
    if proof["proofs"] != len(verified) or len(verified) != len(r["proofs"]):
        raise ValueError(f"missing proof {dest}")
    for e, p in zip(verified, proof["evidence"], strict=True):
        if any(e[k] != p[k] for k in ("dir", "snapshot", "lower_bound", "upper_bound")):
            raise ValueError(f"proof timeline {dest}")
    settings = r["settings"]
    arm = dest.name
    opts = options(arm)
    expected = {"shared_grammar": True, "access_screen": arm == "screened"}
    for args in (SETTINGS, [a for a in opts if a != "--access-screen"]):
        for k, v in zip(args[::2], args[1::2], strict=True):
            expected[k[2:].replace("-", "_")] = int(v) if v.isdigit() else v
    for k, v in expected.items():
        if settings.get(k, False if k == "access_screen" else None) != v:
            raise ValueError(f"{dest} protocol mismatch {k}")
    if ("access_work" in settings) != (arm in ACCESS) or (
        "proof_priority" in settings
    ) != (arm in ("changed", "shuffle")):
        raise ValueError(f"unplanned intervention {dest}")
    billed = Counter()
    routes = access = published = 0
    previous_stage = -1
    for e in events:
        kind = e["event"]
        if kind not in CHARGES:
            continue
        remaining = CAP - sum(billed.values())
        if kind == "route":
            if e["id"] != routes or e["budget"] != remaining or e["policy"] != opts[1]:
                raise ValueError(f"route {dest}")
            routes += 1
        elif kind == "access":
            stage = ("before", "repair", "request", "search").index(e["stage"])
            if (
                stage <= previous_stage
                or e["screened"] != (arm == "screened")
                or e["mode"]
                != (
                    settings.get("post_request", "observe")
                    if e["stage"] == "request"
                    else "observe"
                )
            ):
                raise ValueError(f"unexpected access stage {dest}")
            previous_stage = stage
            if e["complete"]:
                c = e["curve"]
                if not (
                    len(c) == 3
                    and c[0] >= c[1] >= c[2]
                    and (dest / e["trace"]).is_file()
                ):
                    raise ValueError(f"invalid access curve {dest}")
            if e["eligible"]:
                if not (
                    e["verified"]
                    and e["complete"]
                    and e["mode"] != "observe"
                    and e["total"] < e["incumbent"]
                ):
                    raise ValueError(f"invalid intervention {dest}")
                published += 1
            if (
                arm not in ACCESS
                or e["id"] != access
                or e["round"] != 0
                or e["allowance"] != min(ACCESS_WORK, remaining)
                or e["work"] > e["allowance"]
                or e["remaining"] != remaining - e["work"]
            ):
                raise ValueError((dest, e))
            access += 1
        elif not routes or e["route"] != routes - 1 or e["allowance"] != remaining:
            raise ValueError((dest, e))
        if not 0 <= e["work"] <= remaining:
            raise ValueError(f"over budget {dest}")
        billed[CHARGES[kind]] += e["work"]
    spent = sum(billed.values())
    if (
        not routes
        or routes != r["routes"]
        or access != r.get("access_calls", 0)
        or published != r.get("post_repairs", 0)
        or (arm in ACCESS and not access)
    ):
        raise ValueError(f"missing events {dest}")
    if (
        spent != r["route_work"]
        or CAP - spent != r["route_remaining"]
        or any(billed[k] != r.get(f"{k}_work", 0) for k in CHARGES.values())
    ):
        raise ValueError((dest, spent, billed, r["route_work"]))
    return r, events


def trial(folder, pins, job):
    case, arm = job
    dest = folder / "runs" / case / arm
    dest.parent.mkdir(parents=True, exist_ok=True)
    cmd = command(folder, pins, case, arm)
    check = [sys.executable, "-B", pins["helper"], str(dest), "--larch3", pins["exe"]]
    if not dest.exists():
        _, stats = invoke(cmd, (0, 3))
        save(dest / "argv.json", cmd)
        save(dest / "solve.json", stats)
    if read(dest / "argv.json") != cmd or read(dest / "solve.json")["argv"] != cmd:
        raise ValueError(f"changed invocation {dest}")
    if not (dest / "replay.json").exists():
        data, stats = invoke(check, (0,))
        save(dest / "check.json", stats)
        save(dest / "replay.json", json.loads(data))
    if read(dest / "check.json")["argv"] != check:
        raise ValueError(f"changed replay command {dest}")
    receipt(dest)
    return job


def jobs(cases, arms):
    for case in cases:
        order = list(arms)
        random.Random(f"{ORDER}:{case}").shuffle(order)
        for arm in order:
            yield case, arm


def run(folder, install, workers, arms, per_family):
    plan = validate(folder)
    cases = plan["cases"]
    if per_family:
        if per_family * 2 > len(cases):
            raise ValueError("insufficient inputs")
        cases = cases[: 2 * per_family]
    arms = list(arms or ARMS)
    if len(set(arms)) != len(arms):
        raise ValueError("duplicate arms")
    pins = tools(install)
    lock = {
        "cases": cases,
        "arms": arms,
        "options": {arm: options(arm) for arm in arms},
        "tools": pins,
        "driver": digest(Path(__file__)),
        "plan": digest(folder / "PLAN.json"),
    }
    path = folder / "run.json"
    if not path.exists():
        save(path, lock)
    if read(path) != lock:
        raise ValueError("changed run protocol")
    pool = ThreadPoolExecutor(max_workers=workers)
    try:
        for i, (case, arm) in enumerate(
            pool.map(lambda job: trial(folder, pins, job), jobs(cases, arms)), 1
        ):
            print(i, case, arm, flush=True)
    finally:
        pool.shutdown(cancel_futures=True)
    if tools(install) != pins or validate(folder) != plan:
        raise ValueError("build or cohort changed")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("stage", choices=("prepare", "run"))
    parser.add_argument("--per-family", type=int, choices=range(1, 31))
    parser.add_argument("--install", type=Path)
    parser.add_argument("--workers", type=int, choices=range(1, 17), default=8)
    parser.add_argument("--arms", nargs="+", choices=ARMS)
    args = parser.parse_args()
    folder = args.folder.resolve()
    if args.stage == "prepare":
        prepare(folder, args.per_family or 30)
        return
    if not args.install:
        parser.error("run requires --install")
    run(folder, args.install.resolve(), args.workers, args.arms, args.per_family)


if __name__ == "__main__":
    main()
