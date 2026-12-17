"""Generate and execute the coordinated TBR search on the d10 site vectors."""

import argparse
import json
from pathlib import Path
from resource import RUSAGE_CHILDREN, getrusage
from subprocess import run
from time import monotonic

import numpy as np
from repairs_signal import D, digest, forest, require, serialize, table, vectors

PREVIOUS = "atg-repairs.F9LZ0XcE"
SEED = 891903
POLICIES = {
    "price": (0, 5),
    "single": (1, 1),
    "joint": (1, 5),
    "hard": (2, 5),
    "front": (3, 5),
    "cool": (4, 5),
}
CASES = ["last", "far"]
BANK = [
    "depth",
    "parents",
    "moves",
    "tested",
    "profiles",
    "through",
    "labels",
    "cheapest",
    "min_E",
    "missing",
    "labels_taken",
    "replicas",
    "unique",
]
TAKE = [
    "depth",
    "id",
    "parent",
    "price",
    "E",
    "hard",
    "missing",
    "label",
    "copy",
    "u",
    "v",
    "l",
    "a",
    "r",
    "b",
]


def sets(root, name):
    prev = root.parent / PREVIOUS
    g = forest(prev, "d10", True)
    base, minimum, _, _ = vectors(g, root.parent / D / "branch")
    source = {
        "last": prev / "branch/last.points",
        "far": root / "branch/distant.point",
    }.get(name, root / "signal" / f"{name}.points")
    data = np.loadtxt(source, skiprows=1, ndmin=2, dtype=int)[:, :667]
    goals = data[:, list(g.active)] + minimum
    require(np.all(goals.sum(1) == 628) and np.all(data >= 0), "target convention")
    return g, base, goals, source


def payload(g, goals, width, horizon, seed, cap, mode, reps):
    lines = serialize(g, [g.witness], horizon, seed).splitlines()
    lines[0] = (
        f"{g.n} {len(g.active)} {width} {horizon} {seed} {cap} {mode} {reps} {len(goals)}"
    )
    lines.extend(" ".join(map(str, row)) for row in goals)
    return "\n".join(lines) + "\n"


def issue(root, name, policy, seed, width, depth, cap, check=False):
    g, cost, goals, source = sets(root, name)
    mode, reps = POLICIES[policy]
    folder = root / "signal" / name / f"{policy}-{seed}-{width}-{depth}-{cap}"
    folder.mkdir(exist_ok=True, parents=True)
    data = payload(g, goals, width, depth, seed, cap, mode, reps)
    binary = root / "signal/seek"
    inp = folder / "input"
    log = folder / "trace"
    done = folder / "stats.json"
    if check or done.exists():
        stats = json.loads(done.read_text())
        require(
            inp.read_text() == data
            and stats["trace"] == digest(log)
            and stats["input"] == digest(inp)
            and stats["targets"] == digest(source)
            and stats["binary"] == digest(binary),
            "changed run",
        )
        return
    inp.write_text(data)
    before = getrusage(RUSAGE_CHILDREN)
    start = monotonic()
    with inp.open() as f, log.open("w") as dest:
        run([binary], stdin=f, stdout=dest, check=True)
    after = getrusage(RUSAGE_CHILDREN)
    lines = log.read_text().splitlines()
    banks = [
        dict(zip(BANK, map(int, x.split()[1:]), strict=True))
        for x in lines
        if x.startswith("bank ")
    ]
    table(folder / "summary.tsv", banks, check=False)
    initial = np.maximum(cost - goals, 0).sum(1)
    final = np.array(list(map(int, lines[-1].split()[2:])))
    stats = {
        "name": name,
        "policy": policy,
        "seed": seed,
        "width": width,
        "depth": depth,
        "cap": cap,
        "binary": digest(binary),
        "targets": digest(source),
        "input": digest(inp),
        "trace": digest(log),
        "cpu": after.ru_utime + after.ru_stime - before.ru_utime - before.ru_stime,
        "elapsed": monotonic() - start,
        "rss": after.ru_maxrss,
        "start": int(initial.min()),
        "mean_initial": float(initial.mean()),
        "best": min(r["cheapest"] for r in banks),
        "distance": int(final.min()),
        "mean_final": float(final.mean()),
        "min_missing": min(r["missing"] for r in banks),
        **{
            k: sum(r[k] for r in banks)
            for k in ["tested", "parents", "through", "labels", "replicas"]
        },
    }
    done.write_text(json.dumps(stats, indent=2, sort_keys=True) + "\n")
    print(
        folder.name,
        name,
        stats["best"],
        stats["distance"],
        stats["mean_final"],
        stats["min_missing"],
        stats["parents"],
        stats["tested"],
        round(stats["cpu"], 2),
        flush=True,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("cohort")
    cli.add_argument("policies")
    cli.add_argument("--seed", type=int, default=SEED)
    cli.add_argument("--width", type=int, default=20)
    cli.add_argument("--depth", type=int, default=16)
    cli.add_argument("--cap", type=int, default=631)
    cli.add_argument("--check", action="store_true")
    a = cli.parse_args()
    for cohort in a.cohort.split(","):
        for policy in a.policies.split(","):
            issue(
                a.archive.resolve(),
                cohort,
                policy,
                a.seed,
                a.width,
                a.depth,
                a.cap,
                a.check,
            )
