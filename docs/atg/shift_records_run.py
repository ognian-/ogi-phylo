"""Reprice fixed first-round banks with archived and freshly priced projections."""

import argparse
import json
import subprocess
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from time import monotonic

import construct_records as earlier
import construct_records_bank as banks
import construct_records_run as previous
from shift_records import PREVIOUS, RUN, SMALL, TRIALS, encode, read, require, sha

MODES = ("base", "all", "violating", "combined", "cells")
SUPPORT_LIMIT = 64


def panel(study, name):
    prior = study.parent.parent / PREVIOUS / "records"
    key = f"{name}/second/points.txt"
    pin = json.loads(read(prior / "run.json", RUN))["files"][key]
    blob = read(prior / key, pin)
    points = banks.decode(blob, b"POINTS2")
    bank = banks.load(study / name / "inputs/bank.txt")
    values = bank.verify(points)
    require(min(values) == max(values), "heterogeneous budget")
    return blob, int(values[0])


def proposal(study, name, mode):
    if mode == "base":
        return None
    if mode == "cells" or name in SMALL:
        cells = study / name / "cells"
        return read(
            cells / "pool.txt",
            json.loads((cells / "run.json").read_bytes())["pool_sha256"],
        )
    return (study.parent / "points" / name / "pool.txt").read_bytes()


def command(mode):
    cmd = [
        "joint",
        "--widen-counter",
        "source.pb",
        "../inputs/prior.txt",
        "proof.txt",
        *map(str, (previous.WIDTH, previous.GROUPS, 0, *previous.CAPS)),
        "--bank-out",
        "bank.txt",
        "--bank-in",
        "../inputs/bank.txt",
    ]
    if mode != "base":
        cap, policy = (2048, "all") if mode == "cells" else (SUPPORT_LIMIT, mode)
        cmd.extend(["--projections", "pool.txt", str(cap), policy])
    return [*cmd, "--converge", "--points", "../inputs/prices.txt"]


def trial(study, binary, spec, mode):
    name = spec["case"]
    path = study / name
    folder = path / mode
    if mode == "cells":
        folder = path / "expanded"
    folder.mkdir()
    cmd = command(mode)
    (folder / "argv.json").write_bytes(encode(cmd))
    (folder / "source.pb").write_bytes(
        read(path / "inputs/source.pb", spec["lower_source_file_sha256"])
    )
    proposals = proposal(study, name, mode)
    if proposals:
        (folder / "pool.txt").write_bytes(proposals)
    (folder / "producer").write_text(sha(binary.read_bytes()) + "\n")
    start = monotonic()
    p = subprocess.run(
        [binary, *cmd], cwd=folder, capture_output=True, timeout=560, check=False
    )
    (folder / "elapsed").write_text(str(monotonic() - start) + "\n")
    (folder / "stdout").write_bytes(p.stdout)
    (folder / "stderr").write_bytes(p.stderr)
    require(p.returncode == 0 and not p.stderr, (name, mode, p.returncode, p.stderr))
    v = previous.parse(folder, spec, "start")
    print(
        name,
        mode,
        v["status"],
        v.get("lower"),
        v["work"],
        v["converged"],
        v.get("proj_kept"),
        v["pack_n"],
        v["pack_d"],
        v["pack_extra"],
        flush=True,
    )


def run(study, binary, jobs):
    pin = sha(binary.read_bytes())
    specs = {s["case"]: s for s in earlier.inputs(study.parent.parent)}
    for name in TRIALS:
        wire, objective = panel(study, name)
        (study / name / "inputs/prices.txt").write_bytes(wire)
        print(name, "objective", objective, flush=True)
    with ThreadPoolExecutor(jobs) as pool:
        futures = [
            pool.submit(trial, study, binary, specs[name], mode)
            for mode in MODES
            for name in ("d3", "d4", "d7", "d10", "d8", "d6", "d2")
        ]
        for f in futures:
            f.result()
    read(binary, pin)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("binary", type=Path)
    cli.add_argument("--jobs", type=int, default=1)
    args = cli.parse_args()
    run(args.study.resolve(), args.binary.resolve(), args.jobs)
