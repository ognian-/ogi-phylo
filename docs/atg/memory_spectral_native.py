"""Common native continuation on the union of each arm's own earlier discoveries."""

import argparse
import resource
import subprocess
import time
from pathlib import Path

import memory_growth as growth
from construct_spectral_grade import extract
from frontier_actions import digest, read, require
from memory_spectral import SEEDS, paths, rr

ARMS = ("history", "residual", "direct", "shuffle", "random")


def extend(data, pool):
    lines = data.splitlines()
    header = lines[0].split()
    n, k = map(int, header[-2:])
    header[-2] = str(n + len(pool))
    added = [rr.record(dict.fromkeys(row, 1), b) for row, b in pool.items()]
    recipes = [
        f"P 5 {b} {len(row)} " + " ".join(f"{j + 1} 1" for j in row)
        for row, b in pool.items()
    ]
    return "\n".join(
        [
            " ".join(header),
            *lines[1 : n + 1],
            *added,
            *lines[n + 1 : 2 * n + k + 1],
            *recipes,
            *lines[2 * n + k + 1 :],
            "",
        ]
    )


def run(m, name, arm, check=False):
    exe = m / "basic/install/bin/larch3"
    binary = digest(exe)
    a = m / "spectral" / name / str(SEEDS[0]) / arm
    path, source, prior = paths(m, name)
    pts = prior.parent / "points.txt"
    pool = {}
    trace = read(a / "trajectory.json")
    for step in trace["records"]:
        for row, b, _ in step["outcomes"]:
            pool[tuple(row)] = b
    folded = extend(path.read_text(), pool)
    directory = m / "spectral/native" / name / arm
    if not check:
        directory.mkdir(parents=True, exist_ok=True)
        for key, f in (
            ("source.pb", source),
            ("prior.txt", prior),
            ("points.txt", pts),
        ):
            (directory / key).write_bytes(f.read_bytes())
        (directory / "base.txt").write_text(folded)
    for key, f in (("source.pb", source), ("prior.txt", prior), ("points.txt", pts)):
        require(digest(directory / key) == digest(f), "wrong source")
    require((directory / "base.txt").read_text() == folded, "wrong intervention")
    original = read(m / "growth/main" / name / "command.json")
    require(original["binary"] == binary, "binary changed")
    command = original["command"]
    lock = {
        "binary": binary,
        "command": command,
        "arm": arm,
        "name": name,
        "pool": len(pool),
        "input": digest(directory / "base.txt"),
        "history": digest(a / "trajectory.json"),
    }
    if not check:
        (directory / "input.json").write_bytes(rr.encode(lock))
        start = time.monotonic()
        old = resource.getrusage(resource.RUSAGE_CHILDREN)
        proc = subprocess.run(
            [exe, *command],
            cwd=directory,
            capture_output=True,
            timeout=560,
            check=False,
        )
        new = resource.getrusage(resource.RUSAGE_CHILDREN)
        (directory / "stdout").write_bytes(proc.stdout)
        (directory / "stderr").write_bytes(proc.stderr)
        (directory / "timing.json").write_bytes(
            rr.encode(
                {
                    "cpu": new.ru_utime + new.ru_stime - old.ru_utime - old.ru_stime,
                    "wall": time.monotonic() - start,
                }
            )
        )
        require(proc.returncode == 0, proc.stderr)
    require(read(directory / "input.json") == lock, "intervention lock")
    result = growth.stats(directory)
    require(
        result["status"] == "verified" and result["growth_scans"] == 24,
        "incomplete continuation",
    )
    spec = extract(Path(__file__).with_name("reach_intervals.tsv"), ("case",))[name,]
    if result["published"]:
        logs = directory.parent / "logs"
        logs.mkdir(exist_ok=True)
        receipt = rr.history.verify(
            directory.parent,
            exe,
            directory.parent,
            spec,
            arm,
            digest(source),
            digest(directory / "proof.txt"),
        )
        require(result["lower"] == receipt["lower"], "wrong proof")
    else:
        require(result["lower"] == int(spec["lower"]), "retained")
        receipt = None
    obj = {
        "outputs": result,
        "receipt": receipt,
        "prior": read(directory / "timing.json"),
        "command": lock,
    }
    if not check:
        (directory / "verified.json").write_bytes(rr.encode(obj))
    require(read(directory / "verified.json") == obj, "continuation mismatch")
    print(
        name,
        arm,
        "added",
        len(pool),
        "lower",
        result["lower"],
        "charge",
        result["pack_n"] / result["pack_d"],
        "time",
        obj["prior"],
        flush=True,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--case", choices=("d6", "d10"))
    cli.add_argument("--arm", choices=ARMS)
    args = cli.parse_args()
    for arm in [args.arm] if args.arm else ARMS:
        for case in [args.case] if args.case else ("d6", "d10"):
            run(args.archive.resolve(), case, arm, args.check)
