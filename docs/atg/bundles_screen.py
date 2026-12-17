"""Reproduce the native d10 connectivity diagnostic with a fresh output directory."""

import argparse
import hashlib
import json
import resource
import subprocess
import time
from pathlib import Path


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def measure(binary, foundry, dest, arm, budget, case, point, quota):
    base = foundry / "release" / case
    dest.mkdir(parents=True, exist_ok=False)
    files = {
        "source.pb": base / "source.pb",
        "prior.txt": base / "prior.txt",
        "points.txt": foundry / "parity" / point,
        "input.bank": dest.parent / "screen" / "bank.txt"
        if arm == "replay"
        else base / "bank.txt",
    }
    args = [
        "joint",
        "--widen-counter",
        "source.pb",
        "prior.txt",
        "proof.txt",
        16,
        24000,
        0,
        300000000000,
        4294967296,
        600000,
        "--bank-out",
        "bank.txt",
        "--bank-in",
        "input.bank",
    ]
    if arm != "replay":
        args += [
            "--connectors",
            "--networks",
            32,
            quota if arm == "prefix" else 1000000,
            budget,
        ]
        if arm == "screen":
            args += ["--screen-networks", 1000000]
    args += [
        "--carry",
        "--devex",
        "--pivots",
        1,
        "--converge",
        "--points",
        "points.txt",
    ]
    args = list(map(str, args))
    cmd = {
        "binary": digest(binary),
        "inputs": {k: digest(f) for k, f in files.items()},
        "args": args,
    }
    (dest / "command.json").write_text(json.dumps(cmd, indent=2) + "\n")
    for k, f in files.items():
        (dest / k).symlink_to(f.resolve(strict=True))
    start = time.monotonic()
    t0 = resource.getrusage(resource.RUSAGE_CHILDREN)
    with (dest / "stdout").open("wb") as stdout, (dest / "stderr").open("wb") as stderr:
        subprocess.run(
            [binary, *args], cwd=dest, stdout=stdout, stderr=stderr, check=True
        )
    t1 = resource.getrusage(resource.RUSAGE_CHILDREN)
    report = {
        "arm": arm,
        "wall": time.monotonic() - start,
        "cpu": t1.ru_utime + t1.ru_stime - t0.ru_utime - t0.ru_stime,
    }
    fields = dict(i.split("=", 1) for i in (dest / "stdout").read_text().split()[1:])
    for k, v in fields.items():
        if k.startswith(("network_", "point_")) or k in (
            "lower",
            "bank_rows",
            "work",
            "peak_bytes",
            "published",
            "pivots",
        ):
            report[k] = int(v)
    assert (
        fields["status"] == "verified"
        and fields["stop"] == "none"
        and fields["bank_published"] == "1"
    )
    report["bank_sha256"] = digest(dest / "bank.txt")
    if arm == "replay":
        assert report["bank_sha256"] == cmd["inputs"]["input.bank"]
    (dest / "result.json").write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps(report), flush=True)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("binary", type=Path)
    p.add_argument("foundry", type=Path)
    p.add_argument("directory", type=Path)
    p.add_argument("arms", choices=["prefix", "all", "screen", "replay"], nargs="+")
    p.add_argument("--budget", type=int, default=2000000)
    p.add_argument("--prefix", type=int, default=500)
    p.add_argument("--bank", choices=["probe", "direct", "regrow"], default="probe")
    p.add_argument("--point", default="join-623.point")
    a = p.parse_args()
    for arm in a.arms:
        measure(
            a.binary.resolve(strict=True),
            a.foundry,
            a.directory / arm,
            arm,
            a.budget,
            a.bank,
            a.point,
            a.prefix,
        )
