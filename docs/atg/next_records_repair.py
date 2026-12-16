"""Measure how little widening suffices for a residue gain on an archived recipe."""

import argparse
import subprocess
from pathlib import Path
from tempfile import TemporaryDirectory

from next_records import (
    encode,
    history,
    inputs,
    owner,
    prior,
    read,
    require,
    sha,
    table,
)
from response_proof import audit


def body(proof):
    return [
        line
        for line in proof.splitlines()
        if line.startswith(b"topology_certify_hybrid S ")
    ]


def replay(root, out, binary, spec):
    name = spec["case"]
    path = out / name
    path.mkdir()
    original = root / owner(spec, "record")
    source = spec["lower_source_file_sha256"]
    (path / "source.pb").write_bytes(read(original / "source.pb", source))
    proof = read(original / "proof.txt", spec["lower_proof_sha256"])
    with TemporaryDirectory() as work:
        entry = Path(work) / "input.txt"
        entry.write_bytes(proof)
        cmd = [
            "joint",
            "--widen",
            "source.pb",
            str(entry),
            "proof.txt",
            "2",
            "1",
            "1",
            "10000000000",
            "4294967296",
            "480000",
        ]
        result = subprocess.run(
            [binary, *cmd], cwd=path, capture_output=True, timeout=560, check=True
        )
    (path / "stdout").write_bytes(result.stdout)
    (path / "stderr").write_bytes(result.stderr)
    info = dict(v.split("=", 1) for v in result.stdout.decode().split()[1:])
    require(
        info["status"] == "verified"
        and info["stop"] == "none"
        and int(info["prior"]) == int(spec["lower"]),
        "invalid stop or prior",
    )
    end = path / "proof.txt"
    require(int(info["published"]) == int(end.exists()), "invalid publication")
    row = {
        "case": name,
        "prior": int(spec["lower"]),
        "verified": int(spec["lower"]),
        "work": int(info["work"]),
        "groups": int(info["groups"]),
        "added": int(info["added"]),
        "iterations": int(info["iterations"]),
        "identical_rows": None,
        "total": None,
        "extra": None,
        "digest": None,
    }
    if end.exists():
        digest = sha(end.read_bytes())
        replay = history.verify(out, binary, out, spec, name, source, digest)
        check = audit(path / "source.pb", end)
        require(replay["lower"] == check["lower"] == int(info["lower"]), "audit")
        changed = body(proof) != body(end.read_bytes())
        row.update(
            verified=check["lower"],
            identical_rows=int(not changed),
            total=check["total"],
            extra=check["extra"],
            digest=digest,
        )
        (path / "checked.json").write_bytes(encode({"audit": check, "replay": replay}))
    else:
        require(info["prior"] == info["lower"], "unpublished gain")
    return row


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("binary", type=Path)
    args = cli.parse_args()
    root, out, binary = (
        args.archive.resolve(),
        args.out.resolve(),
        args.binary.resolve(),
    )
    pin = sha(binary.read_bytes())
    (out / "logs").mkdir(parents=True)
    rows = [
        replay(root, out, binary, s) for s in inputs(root) if s["case"] in prior.COLD
    ]
    read(binary, pin)
    table(out / "summary.tsv", rows)
    (out / "binary").write_text(pin + "\n")
