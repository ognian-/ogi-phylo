"""Price d1 complements and controls on one identical 15,799-row checkpoint."""

import argparse
import json
import subprocess
import tempfile
from fractions import Fraction
from math import ceil
from pathlib import Path
from time import monotonic

import numpy as np
import shift_points as study
from construct_records import encode, history, inputs, read, require, sha
from construct_records_run import CAPS, GROUPS, WIDTH, parse
from response_proof import audit

REGRESSION = (
    "base.old.0.all",
    "five.old.5.violating",
    "five.old.5.combined",
    "five.drops.5.violating",
    "five.drops.5.combined",
)
BROAD = tuple(
    f"pool.{panel}.{limit}.{mode}"
    for panel in ("old", "drops")
    for limit in (5, 16, 73)
    for mode in ("all", "violating", "combined")
    if panel == "old" or mode != "all"
)


FEEDBACK = (
    "pool.learned.5.violating",
    "pool.learned.5.combined",
    *(f"choice{i}.learned.5.all" for i in (20, 21, 58, 68)),
    "pool.learned.8.violating",
    *(
        f"pool.{panel}.8.{mode}"
        for panel in ("old", "drops")
        for mode in ("violating", "combined")
    ),
    "pool.learned.6.violating",
    "pool.learned.8.combined",
)
BRANCHES = (*REGRESSION, *BROAD, *FEEDBACK)


def report(args):
    """Make the five-row cardinality witness refer to the current native proof."""
    pool = study.pool("d1")
    names = {k: i for i, k in enumerate(pool)}
    bank_keys = set(study.records.names(study.source("d1"))[0])
    panel = study.banks.decode(
        (args.fixtures / "d1/learned.txt").read_bytes(), b"POINTS2"
    )
    old = study.banks.decode((args.fixtures / "d1/old.txt").read_bytes(), b"POINTS2")
    costs = study.evaluate(pool, panel)
    before = study.evaluate(pool, old)
    require(
        np.all(costs[[20, 21, 58, 68]] == costs[20])
        and np.all(before[[20, 21, 58, 68]] == 0),
        "not identical",
    )
    require(
        np.any(np.all(costs[(before < 0).any(axis=1)] >= 0, axis=0)),
        "old filter unexpectedly covers",
    )
    lines = [
        "branch\trows\ttight_only\teliminated\tconverged\tpacking\tprime\textra\tendpoint\tstanding\twork\tpeak_bytes\toffers"
    ]
    for branch in args.branches:
        folder = args.out / branch
        data = json.loads((folder / "result.json").read_bytes())
        v = data["stats"]
        require(v["pack_d"] > 0, "missing packing")
        value = Fraction(v["pack_n"], v["pack_d"])
        extra = Fraction(v["pack_extra"], v["pack_d"])
        endpoint = max(11006, ceil(value + extra))
        require(endpoint == v["lower"] <= 11007, "unexplained endpoint")
        keys = {study.checker.unkey(k, j) for k, j in data["selected"]}
        ids = sorted(names[k] for k in keys)
        if v["published"]:
            _, parsed = study.c.points.receipt((folder / "proof.txt").read_text())
            order = []
            for row in parsed["topology_certify_hybrid"]:
                order.append(study.c.recipe(row, order))
            require(set(order) - bank_keys <= keys, "unexpected proof terms")
            require(
                Fraction(data["audit"]["total"]) == value
                and Fraction(data["audit"]["extra"]) == extra,
                "receipt mismatch",
            )
            require(np.all(np.any(costs[ids] < 0, axis=0)), "surviving integer point")
        lines.append(
            "\t".join(
                map(
                    str,
                    (
                        branch,
                        len(ids),
                        v.get("proj_kept_tight", 0),
                        v["point_eliminated"],
                        v["converged"],
                        value,
                        v["pack_prime"],
                        extra,
                        endpoint,
                        max(11007, endpoint),
                        v["work"],
                        v["peak_bytes"],
                        ",".join(map(str, ids)),
                    ),
                )
            )
        )
    output = ("\n".join(lines) + "\n").encode()
    file = args.out / "details.tsv"
    if args.check:
        require(file.read_bytes() == output, "modified table")
    else:
        file.write_bytes(output)


def run(args, spec, branch, cache):
    pool, panel, count, mode = branch.split(".")
    source = study.c.ROOT / spec["lower_owner"]
    bank = study.source("d1")
    fixture = args.fixtures / "d1"
    files = {
        "source.pb": read(source / "source.pb", spec["lower_source_file_sha256"]),
        "prior.txt": read(source / "proof.txt", spec["lower_proof_sha256"]),
        "base.txt": bank.read_bytes(),
        "points.txt": (fixture / f"{panel}.txt").read_bytes(),
    }
    cmd = [
        "joint",
        "--widen-counter",
        "source.pb",
        "prior.txt",
        "proof.txt",
        *map(str, (WIDTH, GROUPS, 0, *CAPS)),
        "--bank-out",
        "bank.txt",
        "--bank-in",
        "base.txt",
    ]
    if pool != "base":
        files["import.txt"] = (fixture / f"{pool}.txt").read_bytes()
        cmd.extend(["--projections", "import.txt", count, mode])
    cmd.extend(["--converge", "--points", "points.txt"])
    folder = args.out / branch
    if not args.check:
        folder.mkdir(parents=True)
        for f, raw in files.items():
            (folder / f).write_bytes(raw)
        start = monotonic()
        result = subprocess.run(
            [args.binary, *cmd],
            cwd=folder,
            timeout=560,
            capture_output=True,
            check=False,
        )
        (folder / "elapsed").write_text(str(monotonic() - start))
        (folder / "stdout").write_bytes(result.stdout)
        (folder / "stderr").write_bytes(result.stderr)
        require(not result.returncode, f"{branch} failed: {result.stderr!r}")
    require(
        all((folder / f).read_bytes() == raw for f, raw in files.items()),
        "input mismatch",
    )
    stats = parse(folder, spec, "start")
    require(
        stats["status"] == "verified" and stats["converge"] == 1, "native incomplete"
    )
    before = study.banks.load(bank)
    after = study.banks.load(folder / "bank.txt")
    old = study.banks.decode(files["points.txt"], b"POINTS2")
    require(np.all(before.verify(old) == 11006), "old panel")
    delta = set(study.records.names(folder / "bank.txt")[0]) - set(
        study.records.names(bank)[0]
    )
    count = len(delta)
    n = stats.get("proj_kept", 0)
    require(n == count == len(after.rhs) - len(before.rhs), "wrong admission count")
    require(all(k[0] == "q" for k in delta), "unexpected discovery")
    stale = after.evaluate(old).min(axis=0) < 0
    require(
        len(old) == stats["point_initial"]
        and int(stale.sum()) == stats["point_eliminated"],
        "wrong exclusion count",
    )
    record = {
        "branch": branch,
        "command": cmd,
        "binary": sha(args.binary.read_bytes()),
        "input": {k: sha(v) for k, v in files.items()},
        "stats": stats,
        "bank": sha((folder / "bank.txt").read_bytes()),
        "selected": [study.c.describe(k) for k in sorted(delta)],
    }
    proof = folder / "proof.txt"
    print(
        branch,
        n,
        stats.get("proj_kept_tight"),
        int(stale.sum()),
        stats["converged"],
        stats["pack_n"],
        stats["pack_extra"],
        stats["pack_d"],
        stats["lower"],
        stats["work"],
        flush=True,
    )
    if stats["published"]:
        digest = sha(proof.read_bytes())
        if digest not in cache:
            with tempfile.TemporaryDirectory() as d:
                out = Path(d) if args.check else args.out
                (out / "logs").mkdir(exist_ok=True)
                verified = history.verify(
                    args.out,
                    args.binary,
                    out,
                    spec,
                    branch,
                    sha(files["source.pb"]),
                    digest,
                )
            cross = audit(folder / "source.pb", proof)
            require(
                verified["lower"] == cross["lower"] == stats["lower"], "verified charge"
            )
            cache[digest] = {**verified, "owner": digest}, cross
        record["replay"], record["audit"] = cache[digest]
    path = folder / "result.json"
    if not args.check:
        path.write_bytes(encode(record))
    require(path.read_bytes() == encode(record), "result mismatch")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("fixtures", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--branches", nargs="+", default=BRANCHES)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    args.binary = args.binary.resolve()
    args.out = args.out.resolve()
    spec = next(s for s in inputs(study.c.ROOT) if s["case"] == "d1")
    cache = {}
    for branch in args.branches:
        run(args, spec, branch, cache)
    if tuple(args.branches) == BRANCHES:
        report(args)


if __name__ == "__main__":
    main()
