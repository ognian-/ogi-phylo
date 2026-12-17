"""Cross-check each independent and race prefix against a run ending there."""

import argparse
from pathlib import Path

from cursors_rights_grade import get_arms, points, route
from cursors_rights_run import (
    digest,
    require,
    seal,
    simulate,
    sources,
    table,
    verify_pins,
    workers,
)


def prefixes(r, m):
    trace = points(r["folder"], r["receipt"], r["work"])
    return [e for e in trace if e["jobs"] <= m]


def run(archive, cpus, check):
    root = archive / "rights"
    base = root / "short"
    base.mkdir(exist_ok=True)
    pre = archive / "release/cursor"
    data = get_arms(root)
    index = sources(archive)
    plan = []
    for key, arms in data.items():
        for policy in ("independent", "race"):
            order = route(policy, arms)
            for m in ("solo_a", "solo_b"):
                plan.append((key, arms[m], policy, order.count(m)))
    lock = root / "grade/prices.json"
    verify_pins(lock)
    script = Path(__file__).resolve()
    seal(
        base / "dispatch.json",
        [
            lock,
            script,
            script.with_name("cursors_rights_run.py"),
            pre / "bin/larch3",
            pre / "share/larch3/larch3_joint_replay.py",
        ],
        check,
    )

    def pay(job, cpu):
        key, r, policy, rounds = job
        short = simulate(pre, base / policy, r, rounds, index[key], cpu, check)
        n = 2 * rounds
        prefix = prefixes(r, n)
        replay = prefixes(short, n)
        snapshot = f"run/search-{rounds - 1:06d}"

        def fingerprint(row):
            path = Path(row["folder"]) / snapshot
            return tuple(
                digest(path / f) for f in ("source.pb", "witness.pb", "trace.jsonl")
            )

        require(prefix[-1]["jobs"] == replay[-1]["jobs"] == n, "length")
        return {
            "group": key[0],
            "case": key[1],
            "policy": policy,
            "method": r["method"],
            "jobs": n,
            "score_diff": replay[-1]["score"] - prefix[-1]["score"],
            "work_diff": replay[-1]["paid"] - prefix[-1]["paid"],
            "floor_diff": replay[-1]["floor"] - prefix[-1]["floor"],
            "same_snapshot": int(fingerprint(short) == fingerprint(r)),
            "same_publications": int(prefix == replay),
            "folder": short["folder"],
            "receipt": short["receipt"],
        }

    path = base / "paired.tsv"
    table(path, workers(plan, cpus, pay), check=check or path.exists())
    seal(base / "finished.json", [base / "dispatch.json", path], check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", default="5,6")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), [int(x) for x in args.cpus.split(",")], args.check)
