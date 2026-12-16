"""Reissue or audit d1 native restarts, including a no-hint control."""

import argparse
import json
import subprocess
from fractions import Fraction as F
from pathlib import Path
from tempfile import TemporaryDirectory

import construct_counter_ceiling as ceiling
import construct_records_bank as banks
from construct_records import encode, history, inputs, read, require, sha, table
from construct_records_run import CAPS, GROUPS, WIDTH, parse
from response_proof import audit

BANK = "8c033957c3f5770943a230a2dd2991a6f20e7af91c35b3fe37ff6a5dd9741d33"
OLD = "atg-resume.GAZBbePV"
CASES = ("cold", "warm", "basis", "positive", "highs")


def command(tag):
    return [
        "joint",
        "--widen-counter",
        "source.pb",
        "prior.txt",
        "proof.txt",
        *map(str, (WIDTH, GROUPS, 0, *CAPS)),
        "--bank-out",
        "bank.txt",
        "--bank-in",
        "initial.txt",
        *(["--warm", "hint.txt"] if tag != "cold" else []),
        "--points",
        "point.txt",
    ]


def run(args, spec, tag, cache):
    path = args.out / tag
    old = args.study.parent / OLD / "points"
    source = read(old / "endorse/source.pb", spec["lower_source_file_sha256"])
    prior = read(old / "endorse/prior.txt", spec["lower_proof_sha256"])
    files = {
        "source.pb": source,
        "prior.txt": prior,
        "point.txt": (old / "endorse/point.txt").read_bytes(),
        "initial.txt": read(old / "merged/bank.txt", BANK),
    }
    if tag != "cold":
        files["hint.txt"] = (args.hints / (tag + ".txt")).read_bytes()
    binary = (
        args.binary
        or args.study
        / ("basic" if tag == "highs" else "restart")
        / "install/bin/larch3"
    )
    cmd = command(tag)
    if args.issue:
        path.mkdir()
        for f, raw in files.items():
            (path / f).write_bytes(raw)
        proc = subprocess.run(
            [binary, *cmd], cwd=path, capture_output=True, timeout=560, check=False
        )
        (path / "stdout").write_bytes(proc.stdout)
        (path / "stderr").write_bytes(proc.stderr)
        require(proc.returncode == 0, "native run")
    for f, raw in files.items():
        read(path / f, sha(raw))
    require(not (path / "stderr").read_bytes(), "diagnostic")
    read(path / "bank.txt", BANK)
    stats = parse(path, spec, "start")
    require(
        stats["status"] == "verified"
        and stats["point_stale"] == 1
        and stats["bank_rows"] == 17761,
        "premise",
    )
    result = {
        "tag": tag,
        "command": cmd,
        "binary": sha(binary.read_bytes()),
        "input": {f: sha(raw) for f, raw in files.items()},
        "stats": stats,
    }
    charge = F(stats["pack_n"], stats["pack_d"])
    extra = F(stats["pack_extra"], stats["pack_d"])
    if tag == "cold":
        require(not stats["published"] and stats["lower"] == 11006, "cold")
    else:
        basis = tag != "warm"
        require(
            stats["warm_count"]
            == {"basis": 881, "warm": 881, "positive": 880, "highs": 1190}[tag]
            and stats["warm_used"] == 1
            and stats["warm_basis"] == stats["warm_restarted"] == basis
            and stats["warm_bytes"] == len(files["hint.txt"])
            and stats["warm_pivots"] == basis * stats["warm_count"],
            "basis",
        )
        require(
            charge == F(stats["warm_n"], stats["warm_d"]) == F(519724206301, 47187365)
            and extra == F(127144, 47187365)
            and stats["pack_prime"] == 5
            and stats["lower"] == 11015,
            "refit",
        )
        if tag == "highs":
            require(
                stats["converged"] == 1
                and stats["pivots"] == 1190
                and stats["iterations"] == 1
                and stats["selected"] == 880,
                "full basis",
            )
        pin = sha((path / "proof.txt").read_bytes())
        if pin not in cache:
            with TemporaryDirectory() as work:
                tmp = Path(work)
                (tmp / "logs").mkdir()
                replay = history.verify(
                    args.out, args.verifier, tmp, spec, tag, sha(source), pin
                )
            independent = audit(path / "source.pb", path / "proof.txt")
            require(
                replay["lower"] == independent["lower"] == 11015
                and F(independent["total"]) == charge
                and F(independent["extra"]) == extra,
                "replay",
            )
            cache[pin] = (replay, independent)
        result["replay"], result["independent"] = cache[pin]
    record = path / "result.json"
    if not args.check:
        with record.open("xb") as f:
            f.write(encode(result))
    require(json.loads(record.read_bytes()) == result, "changed result")
    diag = {
        "tag": tag,
        "hint_rows": stats.get("warm_count", 0),
        "paid": stats["selected"],
        "pivots": stats["pivots"],
        "iterations": stats["iterations"],
        "converged": stats["converged"],
        "charge": str(charge),
        "bonus": str(extra),
        "lower": stats["lower"],
        "work": stats["work"],
        "peak_bytes": stats["peak_bytes"],
    }
    print(*diag.values(), flush=True)
    return diag


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("--out", type=Path)
    cli.add_argument("--hints", type=Path)
    cli.add_argument("--binary", type=Path)
    cli.add_argument("--verifier", type=Path)
    group = cli.add_mutually_exclusive_group()
    group.add_argument("--issue", action="store_true")
    group.add_argument("--check", action="store_true")
    args = cli.parse_args()
    args.study = args.study.resolve()
    args.verifier = (args.verifier or args.study / "basic/install/bin/larch3").resolve()
    args.out = args.out or args.study / "counter/release"
    args.hints = args.hints or args.study / "counter"
    if args.binary:
        args.binary = args.binary.resolve()
    args.out.mkdir(exist_ok=True, parents=True)
    spec = next(s for s in inputs(args.study.parent) if s["case"] == "d1")
    cache = {}
    rows = [run(args, spec, tag, cache) for tag in CASES]
    witness = json.loads((args.hints / "cover.json").read_bytes())
    bank = banks.load(args.out / "highs/bank.txt")
    require(
        ceiling.validate(bank, witness["denominator"], witness["prices"])
        == F(rows[-1]["charge"]),
        "unmatched covering point",
    )
    if args.check and args.out == args.study / "counter/release":
        matched = args.study / "counter/matched"
        for tag in ("cold", "positive"):
            path = matched / tag
            for f in ("source.pb", "prior.txt", "initial.txt", "bank.txt", "point.txt"):
                require(
                    (path / f).read_bytes() == (args.out / tag / f).read_bytes(),
                    "changed matched input",
                )
            measured = parse(path, spec, "start")
            expected = json.loads((args.out / tag / "result.json").read_bytes())[
                "stats"
            ]
            require(
                all(
                    measured[k] == v
                    for k, v in expected.items()
                    if k not in ("discovery_work", "work", "peak_bytes")
                ),
                "control mismatch",
            )
        require(
            (matched / "positive/proof.txt").read_bytes()
            == (args.out / "highs/proof.txt").read_bytes(),
            "different matched proof",
        )
    require(
        (args.out / "positive/proof.txt").read_bytes()
        == (args.out / "highs/proof.txt").read_bytes(),
        "different proof",
    )
    with TemporaryDirectory() as work:
        temp = Path(work) / "trials.tsv"
        table(temp, rows)
        output = args.out / "trials.tsv"
        if not args.check:
            with output.open("xb") as f:
                f.write(temp.read_bytes())
        read(output, sha(temp.read_bytes()))
