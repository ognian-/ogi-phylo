"""Freeze and capture matched donor proofs for the offline cutoff queue study.

Each command reuses the d-series archived source and first donor. The fresh
cohort covers the six problems with a competitive ranking round in the earlier
study. Each solve and external replay runs under one pinned CPU.
"""

import argparse
import concurrent.futures
import hashlib
import json
import os
import subprocess
import sys
import time
from pathlib import Path

CASES = ("d2", "d9", "d6", "d8", "d7", "d4")
MODES = ("normal", "obligation", "obligation-shuffle")
CAPS = (60, 140, 300)
M = 1_000_000
VERIFY = 8_000 * M

PROTOCOL = {
    "primary": "Three fresh production levels on all six historical active cases. Exclude every trajectory of the tested problem from fitting, including all caps and schedulers.",
    "archive": "Original tight and large levels on all ten d-series problems supply additional training and secondary evaluation. Never include tuned headroom, ablations or extra placebo seeds.",
    "features": "Pre-cutoff logs of grammar dimensions, active sites, production allowance, advisory work, interval slack U-K, advisory distance to closing one or both arms, policy. Exclude final solver work, receipt sizes, remaining gap and actual prior decisions from the fit.",
    "labels": "Every active priced target K, including zero cases, is successful only if the corresponding receipt scope is excluded and the independent replay lower exceeds K. Predict native verifier cost once per job at first target.",
    "prediction": "Equal training weight per problem. Standardize on training inputs. Ridge-logistic forecast and ridge regression on log cost with penalty one. Compare smoothed prevalence and geometric mean, plus structural-only controls.",
    "metrics": "Mean per-problem Brier loss and log-cost absolute error. Compare exclusion probability divided by predicted native verification plus production cap at each matched first cutoff. Compare actual single-receipt envelopes on production plus native verification at every common jump. No interpolated receipt or summed floor.",
}


def require(ok, msg):
    if not ok:
        raise ValueError(msg)


def read(path):
    return Path(path).read_bytes()


def load(path):
    return json.loads(read(path))


def digest(path):
    with Path(path).open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def write(path, data):
    text = json.dumps(data, sort_keys=True, indent=2) + "\n"
    if path.exists():
        require(path.read_text() == text, f"mismatch at {path}")
    else:
        with path.open("x") as f:
            f.write(text)


def plan(dest, prior, install, cpus):
    basis = prior / "PLAN.json"
    old = load(basis)
    exe = install / "bin/larch3"
    replay = install / "share/larch3/larch3_joint_replay.py"
    files = [exe, replay, basis, Path(__file__).resolve(), prior / "runs.tsv"]
    pins = {str(f): digest(f) for f in files}
    tasks = {}
    seen = set()
    for i, problem in enumerate(CASES):
        for cap in CAPS:
            for j, mode in enumerate(MODES):
                key = f"{problem}/{cap}/{mode}"
                out = dest / key / "run"
                spec = old["tasks"][f"tight/{problem}/{mode}"]
                cmd = spec["solve"][:]
                cmd[0] = str(exe)
                for flag in ("--source", "--donor"):
                    name = cmd[cmd.index(flag) + 1]
                    value = digest(name)
                    require(value == old["pins"][name], name)
                    pins[name] = value
                    if flag == "--source":
                        seen.add(value)
                for flag, val in [
                    ("--out", out),
                    ("--proof-work", cap * M),
                    ("--seconds", 180),
                ]:
                    cmd[cmd.index(flag) + 1] = str(val)
                check = [
                    sys.executable,
                    "-B",
                    str(replay),
                    str(out),
                    "--larch3",
                    str(exe),
                    "--millis",
                    "180000",
                    "--work",
                    str(VERIFY),
                ]
                tasks[key] = {
                    "cpu": cpus[(i + j + CAPS.index(cap)) % len(cpus)],
                    "solve": cmd,
                    "replay": check,
                }
    require(len(seen) == len(CASES), "founder overlap")
    return {
        "pins": pins,
        "tasks": tasks,
        "cpus": cpus,
        "prior": str(prior),
        "protocol": PROTOCOL,
    }


def invoke(dest, spec, phase):
    path = dest / (phase + ".json")
    cmd = ["taskset", "-c", str(spec["cpu"]), "timeout", "-k", "5", "250", *spec[phase]]
    if path.exists():
        result = load(path)
    else:
        with (
            (dest / (phase + ".stdout")).open("xb") as out,
            (dest / (phase + ".stderr")).open("xb") as err,
        ):
            start = time.monotonic_ns()
            with subprocess.Popen(cmd, cwd=dest, stdout=out, stderr=err) as proc:
                _, status, usage = os.wait4(proc.pid, 0)
                proc.returncode = os.waitstatus_to_exitcode(status)
                wall = time.monotonic_ns() - start
        result = {
            "argv": cmd,
            "returncode": proc.returncode,
            "cpu_s": usage.ru_utime + usage.ru_stime,
            "wall_ns": wall,
            "rss_kib": usage.ru_maxrss,
        }
        write(path, result)
    require(
        result["argv"] == cmd
        and result["returncode"] in ((0, 3) if phase == "solve" else (0,)),
        (dest, phase),
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument(
        "--prior", type=Path, required=True, help="earlier proofs/ folder"
    )
    parser.add_argument("--install", type=Path, required=True)
    parser.add_argument("--cpus", default="10,11")
    args = parser.parse_args()
    cpus = list(map(int, args.cpus.split(",")))
    require(
        len(cpus) == len(set(cpus)) and cpus and set(cpus) <= os.sched_getaffinity(0),
        "unavailable CPU",
    )
    dest = args.out.resolve()
    dest.mkdir(parents=True, exist_ok=True)
    meta = plan(dest, args.prior.resolve(), args.install.resolve(), cpus)
    write(dest / "PLAN.json", meta)
    scripts = (
        Path(__file__).resolve(),
        Path(__file__).with_name("frontier_queue_model.py").resolve(),
    )
    stamp = "".join(f"{digest(path)}  {path.name}\n" for path in scripts)
    manifest = dest / "FROZEN.sha256"
    if manifest.exists():
        require(manifest.read_text() == stamp, "forecast sources changed")
    else:
        with manifest.open("x") as f:
            f.write(stamp)

    def lane(cpu):
        for key, spec in meta["tasks"].items():
            if spec["cpu"] != cpu:
                continue
            folder = dest / key
            folder.mkdir(parents=True, exist_ok=True)
            for phase in ("solve", "replay"):
                invoke(folder, spec, phase)
            # Do not export outcomes before the model script is frozen.
            print(key, cpu, "finished", flush=True)

    with concurrent.futures.ThreadPoolExecutor(len(cpus)) as pool:
        list(pool.map(lane, cpus))


if __name__ == "__main__":
    main()
