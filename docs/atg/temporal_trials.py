"""Generate, pin and run matched four-round trajectories. Use a fresh destination."""

import argparse
import csv
import hashlib
import json
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from random import Random

from expand_generated import load_fixture, stress


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def cohort():
    for kind, count in (("stress", 120), ("asym", 72), ("fresh5", 48), ("fresh7", 48)):
        for i in range(count):
            yield f"{kind}-{i:03d}", i, kind


def prepare(folder, binary, helper):
    # The old arms use the archived generators unchanged. The new cohort
    # changes column multiplicities and which donor is seen first.
    folder.mkdir()
    pins = {}
    for case, i, kind in cohort():
        fresh = kind.startswith("fresh")
        data = stress(i + (190200 if fresh else 0), kind in ("asym", "fresh7"))
        path = folder / "inputs" / case
        path.mkdir(parents=True)
        reference = data["reference"]
        columns = list(range(len(reference)))
        if fresh:
            rng = Random(2477291 + i)
            columns.extend(rng.choices(columns, k=len(columns) // 4))
            rng.shuffle(columns)
            if i % 2:
                data["trees"][1:] = reversed(data["trees"][1:])

        def sequence(s, sites=columns):
            return "".join(s[k] for k in sites).encode()

        leaves = {n: sequence(s) for n, s in data["leaves"].items()}
        for k, tree in enumerate(data["trees"]):
            file = path / f"{k}.pb"
            load_fixture(file, sequence(reference), leaves, [tree])
            pins[str(file.relative_to(folder))] = digest(file)
    plan = {
        "binary": str(binary),
        "helper": str(helper),
        "pins": pins,
        "exe": digest(binary),
        "replay": digest(helper),
        "driver": digest(Path(__file__)),
        "train": 192,
        "held": 96,
        "rank": 2,
        "ridge": 0.1,
        "target": "s4",
    }
    (folder / "PLAN.json").write_text(json.dumps(plan, indent=2))


def trial(job):
    folder, plan, case, arm, tokens = job
    exe = plan["binary"]
    inputs = folder / "inputs" / case
    dest = folder / arm / case
    dest.parent.mkdir(exist_ok=True)
    label = arm if arm in ("expand", "base", "direction", "temporal") else "expand"
    order = "temporal" if arm == "history3" else "direct"
    width = 3 if arm in ("history3", "direct3") else 65536
    extra = []
    if arm in tokens:
        label = "predictive"
        extra = ["--root-model", tokens[arm]]
    command = [
        exe,
        "joint",
        "--shared-grammar",
        "--source",
        inputs / "0.pb",
        "--donor",
        inputs / "1.pb",
        "--donor",
        inputs / "2.pb",
        "--out",
        dest,
        "--seconds",
        "120",
        "--search-seconds",
        "16",
        "--slice-jobs",
        "1",
        "--rounds",
        "4",
        "--proof-work",
        "5000000",
        "--proof-candidates",
        "0",
        "--root-work",
        "100000000",
        "--temporal",
        "--root-prefix-work",
        "100000000",
        "--root-expand",
        str(width),
        "--root-gate",
        label,
        "--root-order",
        order,
        *extra,
    ]
    status = subprocess.run(command, capture_output=True, check=False, timeout=160)
    if status.returncode not in (0, 3):
        raise RuntimeError((case, arm, status.stderr[:300]))
    result = json.loads((dest / "RESULT.json").read_bytes())
    proof = subprocess.check_output(
        [sys.executable, "-B", plan["helper"], dest, "--larch3", exe], timeout=120
    )
    (dest / "replay.json").write_bytes(proof)
    checked = json.loads(proof)
    if not all(
        checked[k] == result[k] for k in ("lower_bound", "upper_bound", "gap", "status")
    ) or not all(
        checked["best_checked"][k] == result["best_checked"][k]
        for k in ("TOTAL", "actual_UA", "literal_sha256")
    ):
        raise ValueError(f"receipt mismatch {dest}")
    if result["searches"] != 4 or result["pending"] or result["stop"] != "round_limit":
        raise ValueError(f"incomplete {dest}")
    events = [
        json.loads(line) for line in (dest / "LEDGER.jsonl").read_bytes().splitlines()
    ]
    roots = [e for e in events if e["event"] == "root_repair"]
    prefix = next(e for e in events if e["event"] == "root_prefix")
    searches = [e for e in events if e["event"] == "search"]
    if (
        prefix["stop"] != "no_strict_gain"
        or sum(e["work"] for e in [prefix, *roots]) != result["root_work"]
    ):
        raise ValueError(f"root accounting {dest}")
    t = roots[0]["temporal"]
    if label == "predictive":
        w = [int(a) for a in tokens[arm].split(",")[1:]]
        for e in roots:
            x = e["temporal"]
            value = w[0] + sum(k * v for k, v in zip(w[1:], x["features"], strict=True))
            if x["chosen"] != (x["evaluated"] and value > 0):
                raise ValueError(f"model mismatch {dest}")
    row = {
        "case": case,
        "arm": arm,
        "basis": result["observations_sha256"],
        "parent": roots[0]["snapshot"],
        "initial": roots[0]["incumbent"],
        "root": roots[0]["total"],
        "evaluated": int(t["evaluated"]),
        "chosen": int(t["chosen"]),
        "later": sum(e["temporal"]["evaluated"] for e in roots[1:]),
        "calls": len(roots),
        "matched": sum(e["temporal"]["matched"] for e in roots),
        "adopted": sum(e["temporal"]["adopted"] for e in roots),
        "root_work": result["root_work"],
        "prefix_work": prefix["work"],
        "request_work": result["request_work"],
        "preview_work": sum(e["temporal"]["preview_work"] for e in roots),
        "wall_ns": result["wall_ns"],
        "proofs": checked["proofs"],
        "lower": checked["lower_bound"],
        "upper": checked["upper_bound"],
        "total": checked["best_checked"]["TOTAL"],
        "literal": checked["best_checked"]["literal_sha256"],
    }
    row.update({f"s{j + 1}": e["total"] for j, e in enumerate(searches)})
    row.update({f"f{j}": v for j, v in enumerate(t["features"])})
    return row


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("stage", choices=["prepare", "train", "test", "menus"])
    parser.add_argument("--binary", type=Path)
    parser.add_argument("--helper", type=Path)
    parser.add_argument("--workers", type=int, default=5)
    args = parser.parse_args()
    folder = args.folder.resolve()
    if args.stage == "prepare":
        prepare(folder, args.binary.resolve(), args.helper.resolve())
        return
    plan = json.loads((folder / "PLAN.json").read_bytes())
    for k, file in [
        ("driver", __file__),
        ("exe", plan["binary"]),
        ("replay", plan["helper"]),
    ]:
        if digest(Path(file)) != plan[k]:
            raise ValueError(f"pin changed {file}")
    for path, pin in plan["pins"].items():
        if digest(folder / path) != pin:
            raise ValueError(f"input changed {path}")
    tokens = {}
    arms = ["base", "expand"]
    if args.stage == "test":
        tokens = json.loads((folder / "tokens.json").read_bytes())
        arms.extend(["direction", "temporal", *tokens])
    if args.stage == "menus":
        arms = ["history3", "direct3"]
    jobs = [
        (folder, plan, case, arm, tokens)
        for case, _, kind in cohort()
        if kind.startswith("fresh") == (args.stage != "train")
        for arm in arms
    ]
    Random(270511).shuffle(jobs)
    with (
        (folder / f"{args.stage}.tsv").open("x") as f,
        ThreadPoolExecutor(args.workers) as pool,
    ):
        for i, row in enumerate(pool.map(trial, jobs)):
            if not i:
                writer = csv.DictWriter(f, fieldnames=row, delimiter="\t")
                writer.writeheader()
            writer.writerow(row)
            if (i + 1) % 16 == 0:
                f.flush()
                print(i + 1, row["case"], flush=True)


if __name__ == "__main__":
    main()
