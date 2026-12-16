"""Reprice d1 five-offer completions with independently proposed rounded cuts."""

import argparse
import subprocess
import tempfile
from fractions import Fraction
from math import ceil
from pathlib import Path
from time import monotonic

import numpy as np
import resume_points as policy
import shift_points as study
from construct_records import encode, history, inputs, read, require, sha
from construct_records_run import CAPS, GROUPS, WIDTH, parse
from response_proof import audit


def run(args, spec, choice, mode):
    code = f"{choice}-{mode}"
    archive = args.fixtures / f"release/choice{choice}.learned.5.all"
    src = study.c.ROOT / spec["lower_owner"]
    files = {
        "source.pb": read(src / "source.pb", spec["lower_source_file_sha256"]),
        "prior.txt": read(src / "proof.txt", spec["lower_proof_sha256"]),
        "base.txt": study.source("d1").read_bytes(),
        "import.txt": (args.fixtures / f"d1/choice{choice}.txt").read_bytes(),
        "points.txt": (args.fixtures / "d1/learned.txt").read_bytes(),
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
        "--projections",
        "import.txt",
        "5",
        "all",
    ]
    n = 0
    if mode != "base":
        proposals = args.study / (
            f"mass/{mode}.txt"
            if mode in ("common", "pair")
            else f"deep{choice}/{mode}.txt"
        )
        files["round.txt"] = proposals.read_bytes()
        n = int(files["round.txt"].splitlines()[0].split()[-1])
        cmd += ["--rounded", "round.txt"]
    cmd += ["--converge", "--points", "points.txt"]
    folder = args.out / code
    if not args.check:
        folder.mkdir(parents=True)
        for k, body in files.items():
            (folder / k).write_bytes(body)
        start = monotonic()
        result = subprocess.run(
            [args.binary, *cmd],
            cwd=folder,
            capture_output=True,
            timeout=560,
            check=False,
        )
        (folder / "elapsed").write_text(str(monotonic() - start))
        (folder / "stdout").write_bytes(result.stdout)
        (folder / "stderr").write_bytes(result.stderr)
        require(not result.returncode and not result.stderr, result)
    require(
        all((folder / k).read_bytes() == v for k, v in files.items()), "changed input"
    )
    stats = parse(folder, spec, "start")
    require(stats["status"] == "verified" and stats["converge"] == 1, stats)
    require(stats.get("round_read", 0) == n and stats["proj_kept"] == 5, "intake")
    require(
        stats["point_initial"] == stats["point_eliminated"] == 5, "incorrect exclusions"
    )
    prior = policy.banks.load(archive / "bank.txt")
    bank = policy.banks.load(folder / "bank.txt")
    point = policy.banks.decode(
        (args.fixtures / "d1/stop.txt").read_bytes(), b"POINTS2"
    )
    require(np.all(bank.verify(point) == 11007), "lost integer cap")
    N = len(prior.rhs)
    require(N + n == len(bank.rhs) == stats["bank_rows"], "row count")
    require(
        np.array_equal(bank.rhs[:N], prior.rhs)
        and not (prior.rows != bank.rows[:N]).nnz,
        "bank mismatch",
    )
    if n:
        terms = policy.parse(
            files["round.txt"], prior, policy.count(archive / "bank.txt")
        )
        require(
            sum(len(k) for _, k in terms) == stats["round_terms"], "multiplier count"
        )
        for j, request in enumerate(terms):
            require(
                policy.extract(bank, N + j) == policy.combine(prior, *request),
                "incorrect native image",
            )
    else:
        require(
            (folder / "bank.txt").read_bytes() == (archive / "bank.txt").read_bytes(),
            "changed baseline",
        )
    total = Fraction(stats["pack_n"], stats["pack_d"])
    extra = Fraction(stats["pack_extra"], stats["pack_d"])
    require(
        stats["lower"] == max(11006, ceil(total + extra)) <= 11007, "incorrect endpoint"
    )
    record = {
        "choice": choice,
        "mode": mode,
        "command": cmd,
        "binary": sha(args.binary.read_bytes()),
        "input": {k: sha(raw) for k, raw in files.items()},
        "stats": stats,
        "bank": sha((folder / "bank.txt").read_bytes()),
    }
    if stats["published"]:
        proof = folder / "proof.txt"
        with tempfile.TemporaryDirectory() as d:
            out = Path(d) if args.check else args.out
            (out / "logs").mkdir(exist_ok=True)
            record["replay"] = history.verify(
                args.out,
                args.binary,
                out,
                spec,
                code,
                sha(files["source.pb"]),
                sha(proof.read_bytes()),
            )
        cross = record["audit"] = audit(folder / "source.pb", proof)
        require(
            cross["lower"] == record["replay"]["lower"] == stats["lower"]
            and Fraction(cross["total"]) == total
            and Fraction(cross["extra"]) == extra,
            "replay mismatch",
        )
    dest = folder / "result.json"
    if not args.check:
        dest.write_bytes(encode(record))
    require(dest.read_bytes() == encode(record), "changed ledger")
    print(
        code,
        n,
        total,
        extra,
        stats["lower"],
        stats["work"],
        stats["peak_bytes"],
        flush=True,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("fixtures", type=Path)
    cli.add_argument("study", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("binary", type=Path)
    cli.add_argument(
        "--modes", nargs="+", default=("base", "active", "pool", "common", "pair")
    )
    cli.add_argument("--choices", nargs="+", type=int, default=(20, 58))
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    args.binary = args.binary.resolve()
    spec = next(s for s in inputs(study.c.ROOT) if s["case"] == "d1")
    for choice in args.choices:
        for mode in args.modes:
            run(args, spec, choice, mode)
