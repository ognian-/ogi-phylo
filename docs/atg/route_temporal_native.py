"""Run locked policies on held founders. Each native run gets its own proof replay."""

import argparse
import json
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from retention_grade import check
from retention_trials import digest, read, save


def policy(folder, binary, helper, case, arm, tokens):
    parent = folder / "runs" / case
    dest = parent / arm
    # Keep every exposure and budget fixed. Replace only policy arguments.
    old = read(parent / "hold" / "argv.json")
    argv = old[: old.index("--retain-order")]
    argv[0] = str(binary)
    argv[argv.index("--out") + 1] = str(dest)
    focus = arm.removeprefix("focus_") if arm.startswith("focus_") else None
    token = tokens["rank" if focus else arm.removeprefix("fit_").removeprefix("audit_")]
    argv.extend(["--retain-order", "predictive", "--retain-model", token])
    if focus:
        argv.extend(["--retain-base", tokens["direct"], "--retain-focus", focus])
    if not (dest / "replay.json").exists():
        status = subprocess.run(argv, capture_output=True, check=False, timeout=160)
        if status.returncode not in (0, 3):
            raise RuntimeError((case, arm, status.stderr[:500]))
        save(dest / "argv.json", argv)
        receipt = subprocess.check_output(
            [sys.executable, "-B", helper, dest, "--larch3", binary], timeout=120
        )
        save(dest / "replay.json", json.loads(receipt))
    check(read(dest / "argv.json") == argv, dest)
    replay = read(dest / "replay.json")
    r = read(dest / "RESULT.json")
    check(
        all(replay[k] == r[k] for k in ("lower_bound", "upper_bound", "gap", "status")),
        dest,
    )
    check(
        all(
            replay["best_checked"][k] == r["best_checked"][k]
            for k in ("TOTAL", "actual_UA", "literal_sha256")
        ),
        dest,
    )
    check(r["searches"] == 4 and not r["pending"] and r["stop"] == "round_limit", dest)
    check(r["settings"]["retain_model"] == token, dest)
    if focus:
        check(
            r["settings"]["retain_focus"] == focus
            and r["settings"]["retain_base"] == tokens["direct"],
            dest,
        )
    return case, arm


def arms(plan, stage):
    if stage == "fit":
        return ["fit_" + name for name in plan["controls"]]
    return ["audit_direct", *("focus_" + name for name in plan["focus"])]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("stage", choices=("fit", "focus"))
    parser.add_argument("--install", type=Path, required=True)
    args = parser.parse_args()
    folder = args.folder.resolve()
    install = args.install.resolve()
    binary, helper = (
        install / "bin/larch3",
        install / "share/larch3/larch3_joint_replay.py",
    )
    plan = read(folder / "PLAN.json")
    locked = read(folder / "frozen.json")
    check(locked["plan"] == digest(folder / "PLAN.json"), folder)
    check(locked["training"] == digest(folder / "train.tsv"), folder)
    pin = {
        "exe": str(binary),
        "binary": digest(binary),
        "helper": str(helper),
        "replay": digest(helper),
        "driver": digest(Path(__file__)),
        "frozen": digest(folder / "frozen.json"),
        "arms": arms(plan, args.stage),
    }
    path = folder / f"native-{args.stage}.json"
    if not path.exists():
        save(path, pin)
    check(read(path) == pin, path)

    def task(job):
        case, arm = job
        check(
            all(
                digest(folder / "inputs" / case / f"{j}.pb") == h
                for j, h in enumerate(plan["pins"][case])
            ),
            case,
        )
        return policy(folder, binary, helper, case, arm, locked["tokens"])

    with ThreadPoolExecutor(max_workers=2) as pool:
        jobs = ((case, arm) for case in plan["held"] for arm in pin["arms"])
        for j, result in enumerate(pool.map(task, jobs), 1):
            print(j, *result, flush=True)


if __name__ == "__main__":
    main()
