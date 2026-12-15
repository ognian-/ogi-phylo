"""Follow expansion through admission, subsequent search and independent replay."""

import argparse
import csv
import hashlib
import json
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ARMS = (
    "ordinary",
    "base",
    "direct",
    "random",
    "contraction",
    "spectral",
    "residual",
    "full",
)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def run(args, folder, arm):
    name = folder.name
    dest = args.out / name / arm
    dest.parent.mkdir(exist_ok=True)
    inputs = sorted(folder.glob("*.pb"))
    command = [args.binary, "joint", "--shared-grammar", "--source", inputs[0]]
    for donor in inputs[1:]:
        command.extend(["--donor", donor])
    command.extend(
        [
            "--out",
            dest,
            "--seed",
            str(args.seed),
            "--seconds",
            "60",
            "--search-seconds",
            "16",
            "--slice-jobs",
            "1",
            "--rounds",
            "1",
            "--proof-work",
            "5000000",
            "--proof-candidates",
            "0",
        ]
    )
    if arm != "ordinary":
        command.extend(["--root-work", "100000000"])
    if arm not in ("ordinary", "base"):
        command.extend(
            [
                "--root-expand",
                "65536" if arm == "full" else "3",
                "--root-order",
                "direct" if arm == "full" else arm,
            ]
        )
    status = subprocess.run(command, check=False, capture_output=True, timeout=90)
    if status.returncode not in (0, 3):
        raise RuntimeError((name, arm, status.stderr[:500]))
    summary = json.loads((dest / "RESULT.json").read_bytes())
    ledger = [
        json.loads(row) for row in (dest / "LEDGER.jsonl").read_bytes().splitlines()
    ]
    trial = next((e for e in ledger if e["event"] == "root_repair"), {})
    admission = next(
        (e for e in ledger if e["event"] == "commit" and e["reason"] == "root_repair"),
        {},
    )
    expansion = trial.get("expansion", {})
    replay = subprocess.check_output(
        [sys.executable, "-B", args.replay, dest, "--larch3", args.binary], timeout=90
    )
    (dest / "replay.json").write_bytes(replay)
    checked = json.loads(replay)
    if not all(
        summary[k] == checked[k]
        for k in ("lower_bound", "upper_bound", "gap", "status")
    ):
        raise ValueError((name, arm, checked))
    return {
        "case": name,
        "arm": arm,
        "root": trial.get("total"),
        "before": expansion.get("before"),
        "accepted": int(admission.get("accepted", False)),
        "admitted": admission.get("total"),
        "expansion": expansion.get("stop"),
        "winner": expansion.get("winner"),
        "work": trial.get("work", 0),
        "searches": summary["searches"],
        "proofs": checked["proofs"],
        "lower": checked["lower_bound"],
        "upper": checked["upper_bound"],
        "gap": checked["gap"],
        "total": summary["best_checked"]["TOTAL"],
        "ua": summary["best_checked"]["actual_UA"],
        "literal": summary["best_checked"]["literal_sha256"],
        "wall_ns": summary["wall_ns"],
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("replay", type=Path)
    parser.add_argument("generated", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--workers", type=int, default=4)
    parser.add_argument("--seed", type=int, default=799403361)
    args = parser.parse_args()
    args.binary = args.binary.resolve(strict=True)
    args.out = args.out.resolve()
    panels = [args.generated / "inputs", args.generated / "extra/inputs"]
    inputs = sorted(p for group in panels for p in group.iterdir() if p.is_dir())
    if len(inputs) != 288:
        raise ValueError("run both panels of expand_generated.py first")
    args.out.mkdir()
    pins = {str(f): digest(f) for group in inputs for f in group.glob("*.pb")}
    pins.update({str(f): digest(f) for f in [args.binary, args.replay, Path(__file__)]})
    (args.out / "PLAN.json").write_text(
        json.dumps({"argv": sys.argv, "arms": ARMS, "pins": pins}, indent=2)
    )
    jobs = [(folder, arm) for folder in inputs for arm in ARMS]
    with (
        (args.out / "calls.tsv").open("x") as stream,
        ThreadPoolExecutor(args.workers) as pool,
    ):
        for i, row in enumerate(pool.map(lambda job: run(args, *job), jobs)):
            if not i:
                writer = csv.DictWriter(stream, fieldnames=row, delimiter="\t")
                writer.writeheader()
            writer.writerow(row)
            if (i + 1) % len(ARMS) == 0:
                stream.flush()
                print(i + 1, row["case"], flush=True)


if __name__ == "__main__":
    main()
