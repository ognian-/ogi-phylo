"""Re-run all policies on two founders and compare rotating child assignments on sixty."""

import argparse
import json
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from wait_fit import write
from wait_report import audit
from wait_trials import CONTROLS, digest, read, receipt, save, tools, trial, validate


def stage(study, out, install, workers):
    plan = validate(study)
    pins = tools(install)
    tokens = read(study / "models.json")["tokens"]
    arms = (*CONTROLS, *tokens)
    out.mkdir()
    save(
        out / "plan.json",
        {
            "plan": digest(study / "PLAN.json"),
            "tools": pins,
            "models": digest(study / "models.json"),
            "arms": arms,
            "cases": plan["held"],
            "driver": digest(Path(__file__)),
        },
    )

    def run(case):
        shutil.copytree(study / "inputs" / case, out / "inputs" / case)
        for arm in arms if case in plan["held"][:2] else ("slots4",):
            trial(out, pins, tokens, plan["old_joint"], (case, arm))
        root = out / "runs" / case
        new = root / "rotate4"
        cmd = read(root / "slots4" / "argv.json")
        cmd[cmd.index("--out") + 1] = str(new)
        cmd.append("--neutral-rotate")
        status = subprocess.run(cmd, capture_output=True, check=False, timeout=160)
        if status.returncode not in (0, 3):
            raise RuntimeError((case, status.stderr[:300]))
        save(new / "argv.json", cmd)
        proof = subprocess.check_output(
            [sys.executable, "-B", pins["helper"], new, "--larch3", pins["exe"]],
            timeout=120,
        )
        save(new / "replay.json", json.loads(proof))
        receipt(new)
        return case

    with ThreadPoolExecutor(workers) as pool:
        for case in pool.map(run, plan["held"]):
            print(case, flush=True)


def check(study, out, capture):
    plan = validate(study)
    m = read(out / "plan.json")
    if (
        m["plan"] != digest(study / "PLAN.json")
        or m["models"] != digest(study / "models.json")
        or m["driver"] != digest(capture or Path(__file__))
        or m["tools"] != tools(Path(m["tools"]["exe"]).parents[1])
    ):
        raise ValueError("changed plan, driver or binary")
    if (
        capture
        and capture.read_bytes().split(b"\ndef check(")[0]
        != Path(__file__).read_bytes().split(b"\ndef check(")[0]
    ):
        raise ValueError("changed capture code")
    rows = []
    for case in plan["held"]:
        for arm in (
            *(m["arms"] if case in plan["held"][:2] else ("slots4",)),
            "rotate4",
        ):
            path = out / "runs" / case / arm
            r, events = receipt(path)
            if arm != "rotate4":
                previous = study / "runs" / case / arm
                ref, old = receipt(previous)
                # The two verified witness files necessarily live in different
                # output directories. Validate each absolute path locally.
                for result, directory in ((r, path), (ref, previous)):
                    if result["best_checked"].pop("path") != str(
                        directory / "witness.pb"
                    ):
                        raise ValueError(f"{case} {arm} witness location")
                keys = (
                    "grammar",
                    "lower_bound",
                    "upper_bound",
                    "gap",
                    "searches",
                    "proofs",
                    "best_checked",
                    "route_work",
                    "decision_work",
                    "root_work",
                    "exchange_work",
                    "request_work",
                    "conditional_work",
                    "rank_work",
                )
                if old != events or any(ref.get(k) != r.get(k) for k in keys):
                    raise ValueError(f"{case} {arm} differs")
            else:
                cmd = read(path.parent / "slots4" / "argv.json")
                cmd[cmd.index("--out") + 1] = str(path)
                if (
                    read(path / "argv.json") != [*cmd, "--neutral-rotate"]
                    or not r["settings"]["neutral_rotate"]
                ):
                    raise ValueError("changed rotation command")
            rows.append(
                {
                    "case": case,
                    "arm": arm,
                    "total": r["best_checked"]["TOTAL"],
                    "floor": r["lower_bound"],
                    "gap": r["gap"],
                    "work": r["route_work"],
                    "literal": r["best_checked"]["literal_sha256"],
                    "grammar": r["grammar"]["source_sha256"],
                    "proofs": len(r["proofs"]),
                    "optimal": r["globally_optimal"],
                }
            )
    save(out / "audit.json", audit(out, rows))
    write(out / "repeat.tsv", rows)
    print(len(rows), "verified trajectories")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("study", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument(
        "--install",
        type=Path,
        help="Generate trajectories, omit to check them after held runs finish",
    )
    parser.add_argument("--workers", type=int, choices=range(1, 17), default=2)
    parser.add_argument(
        "--capture", type=Path, help="Pinned driver if only the checker changed"
    )
    a = parser.parse_args()
    pair = a.study.resolve(), a.out.resolve()
    if a.install:
        if a.capture:
            parser.error("--capture is for checking archived runs")
        stage(*pair, a.install.resolve(), a.workers)
    else:
        check(*pair, a.capture)


if __name__ == "__main__":
    main()
