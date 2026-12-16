"""Reprice d3 and d4 natively with the optional extended warm phase."""

import argparse
import json
import subprocess
import tempfile
from pathlib import Path
from time import monotonic

import response_proof
from construct_records import encode, history, inputs, read, require, sha
from construct_records_run import CAPS, GROUPS, WIDTH, parse


def shapes(path):
    with path.open() as stream:
        return {
            tuple(zip(map(int, words[4::2]), map(int, words[5::2]), strict=True))
            for line in stream
            if line.startswith("P 4 ")
            for words in [line.split()]
        }


def retained_shapes(proof):
    with proof.open() as stream:
        return {
            tuple(
                tuple(map(int, x.split(":")))
                for x in line.split("terms=")[1].split(",")
            )
            for line in stream
            if line.startswith("topology_certify_hybrid S ") and " kind=q " in line
        }


def run(study, out, spec, mode, check):
    name = spec["case"]
    binary = study / "release/install/bin/larch3"
    original = study / "records" / name / "first"
    folder = out / name / mode
    base = study.parent / spec["lower_owner"]
    source = read(base / "source.pb", spec["lower_source_file_sha256"])
    prior = read(base / "proof.txt", spec["lower_proof_sha256"])
    prices = (original / "points.txt").read_bytes()
    require(source == (original / "source.pb").read_bytes(), "changed source")
    same = mode == "same"
    bank = original / "bank.txt"
    cmd = [
        "joint",
        "--widen-counter",
        "source.pb",
        "prior.txt",
        "proof.txt",
        *map(str, (WIDTH, GROUPS, int(not same), *CAPS)),
        "--bank-out",
        "bank.txt",
        *(["--bank-in", "first.txt"] if same else []),
        "--converge",
        "--points",
        "points.txt",
    ]
    files = {"source.pb": source, "prior.txt": prior, "points.txt": prices}
    if same:
        files["first.txt"] = bank.read_bytes()
    if not check:
        folder.mkdir(parents=True)
        for key, data in files.items():
            (folder / key).write_bytes(data)
        begin = monotonic()
        result = subprocess.run(
            [binary, *cmd], cwd=folder, capture_output=True, timeout=560, check=True
        )
        (folder / "elapsed").write_text(str(monotonic() - begin))
        (folder / "stdout").write_bytes(result.stdout)
        (folder / "stderr").write_bytes(result.stderr)
    require(
        all((folder / key).read_bytes() == value for key, value in files.items()),
        "changed inputs",
    )
    stats = parse(folder, spec, "start" if same else "first")
    require(
        stats["status"] == "verified"
        and stats["converge"] == 1
        and stats["pivot_limit"] == 16384
        and stats["pivots"] <= stats["solves"] * 16384,
        "incomplete solve",
    )
    snapshot = (folder / "bank.txt").read_bytes()
    original_sha = sha(bank.read_bytes())
    require(not same or sha(snapshot) == original_sha, "changed frozen bank")
    print(
        name,
        mode,
        stats["pivots"],
        stats["converged"],
        stats["lower"],
        stats["work"],
        flush=True,
    )
    data = {
        "command": cmd,
        "binary": sha(binary.read_bytes()),
        "stats": stats,
        "first": original_sha,
        "bank": sha(snapshot),
        "input": {k: sha(v) for k, v in files.items()},
    }
    proof = folder / "proof.txt"
    if stats["published"]:
        with tempfile.TemporaryDirectory() as tmp:
            target = Path(tmp) if check else out
            (target / "logs").mkdir(exist_ok=True)
            data["replay"] = history.verify(
                out,
                binary,
                target,
                spec,
                f"{name}/{mode}",
                sha(source),
                sha(proof.read_bytes()),
            )
        data["audit"] = response_proof.audit(folder / "source.pb", proof)
        old = shapes(original.parent / "start/bank.txt")
        admitted = shapes(folder / "bank.txt")
        kept = retained_shapes(proof)
        require(kept <= admitted, "retained shape outside snapshot")
        print(
            name,
            mode,
            "new shapes admitted, retained",
            len(admitted - old),
            len(kept - old),
            flush=True,
        )
        require(
            data["audit"]["lower"] == data["replay"]["lower"] == stats["lower"],
            "wrong endpoint",
        )
    path = folder / "result.json"
    if not check:
        path.write_bytes(encode(data))
    require(json.loads(path.read_bytes()) == data, "replay differs")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--cases", nargs="+", default=["d3", "d4"])
    cli.add_argument(
        "--modes", nargs="+", default=["fresh", "same"], choices=["fresh", "same"]
    )
    args = cli.parse_args()
    study = args.study.resolve()
    for spec in inputs(study.parent):
        if spec["case"] in args.cases:
            for mode in args.modes:
                run(study, args.out.resolve(), spec, mode, args.check)
