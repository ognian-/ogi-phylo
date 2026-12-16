"""Reprice single-site exchanges with native verification on saved banks."""

import argparse
import json
import shutil
import subprocess
from pathlib import Path
from time import monotonic

import response_proof
from construct_records import encode, require, sha
from memory_growth import stats

BANKS = {
    "repeat": {
        "d10": "exchange/autonomous/d10/bank.txt",
        "d6": "exchange/autonomous/d6/bank.txt",
    },
    "more": {"d10": "exchange/extend/d10/bank.txt", "d6": "exchange/mini/d6/bank.txt"},
    "advance": {
        "d6": "parity/d6-cuts-parity1/bank.txt",
        "d10": "parity/d10-advance/bank.txt",
    },
    "mini": {"d6": "parity/pool.mini", "d10": "parity/ten.mini"},
    "main": {c: f"growth/main/{c}/bank.txt" for c in ("d6", "d10")},
    "late": {"d6": "parity/d6-push/bank.txt", "d10": "growth/extend/d10/bank.txt"},
    "strong": {"d6": "parity/d6-mini/bank.txt", "d10": "parity/d10-at11/bank.txt"},
}


def run(study, binary, trial, case, base, passes, limit, cuts):
    dest = study / "exchange" / trial / case
    start = study / "growth/main" / case
    dest.mkdir(parents=True)
    for name in ("source.pb", "points.txt", "prior.txt"):
        shutil.copyfile(start / name, dest / name)
    source = study / BANKS[base][case]
    shutil.copyfile(source, dest / "base.txt")
    args = json.loads((start / "command.json").read_bytes())["command"]
    args[8:11] = ["200000000000", "4294967296", "720000"]
    opts = ["--modular", "4", "32", "--parity", "4", "16"] if cuts else []
    args[args.index("--growth") : args.index("--converge")] = [
        *opts,
        "--exchange-growth",
        str(passes),
        str(limit),
        "--carry",
        "--devex",
        "--pivots",
        "65536",
    ]
    spec = {
        "command": args,
        "bank": BANKS[base][case],
        "binary": sha(binary.read_bytes()),
        "inputs": {p.name: sha(p.read_bytes()) for p in dest.iterdir()},
    }
    (dest / "plan.json").write_bytes(encode(spec))
    before = monotonic()
    proc = subprocess.run([binary, *args], cwd=dest, capture_output=True, check=False)
    (dest / "elapsed").write_text(str(monotonic() - before))
    (dest / "stdout").write_bytes(proc.stdout)
    (dest / "stderr").write_bytes(proc.stderr)
    require(proc.returncode == 0, proc.stderr)
    v = stats(dest)
    print(
        case,
        trial,
        v["status"],
        v.get("lower"),
        v["exchange_kept"],
        v["work"],
        flush=True,
    )
    require(v["status"] == "verified" and v["exchange_work"] <= v["discovery_work"], v)
    if v["published"]:
        proof = response_proof.audit(dest / "source.pb", dest / "proof.txt")
        require(proof["lower"] == v["lower"], "charge replay")
        (dest / "checked.json").write_bytes(encode(proof))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("binary", type=Path)
    cli.add_argument("trial")
    cli.add_argument("case", choices=("d6", "d10"))
    cli.add_argument("base", choices=BANKS)
    cli.add_argument("passes", type=int)
    cli.add_argument("limit", type=int)
    cli.add_argument("--cuts", action="store_true")
    args = cli.parse_args()
    run(
        args.study,
        args.binary.resolve(),
        args.trial,
        args.case,
        args.base,
        args.passes,
        args.limit,
        args.cuts,
    )
