"""Reproduce the native d1 and d7 basis-transfer and Devex comparisons."""

import argparse
import hashlib
import json
import subprocess
import time
from pathlib import Path

from response_proof import audit

ARMS = {
    "base": [],
    "carry": ["--carry"],
    "devex": ["--devex"],
    "both": ["--carry", "--devex"],
}
TRIALS = {
    "d1": (
        "counter/release/highs",
        [
            "--warm",
            "hint.txt",
            "--modular",
            "2",
            "32",
            "--separate-projections",
            "2",
            "64",
        ],
    ),
    "d7": ("diversity/short/d7", ["--diversity", "6", "6", "500"]),
    "full": ("diversity/final/d7", []),
    "full64": ("diversity/final/d7", []),
    "d2": ("diversity/short/d2", ["--diversity", "18", "12", "280"]),
    "d8": ("diversity/long/d8", ["--diversity", "14", "32", "352"]),
}


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def stats(raw):
    out = {}
    for token in raw.split():
        if "=" in token:
            k, v = token.split("=", 1)
            out[k] = int(v) if v.isdigit() else v
    return out


def run(args, trial, mode):
    rel, options = TRIALS[trial]
    root = args.reach / rel
    dst = args.output / trial / mode
    files = ["source.pb", "prior.txt"]
    if trial == "d1":
        files.extend(["initial.txt", "hint.txt", "point.txt"])
    else:
        files.extend(["base.txt", "points.txt"])
    inp = {f: digest(root / f) for f in files}
    cmd = [
        "joint",
        "--widen-counter",
        "source.pb",
        "prior.txt",
        "proof.txt",
        "16",
        "24000",
        "0",
        "160000000000",
        "4294967296",
        "440000",
        "--bank-out",
        "bank.txt",
        "--bank-in",
        files[2],
        *options,
        *ARMS[mode],
    ]
    if trial == "full64":
        cmd.extend(["--pivots", "65536"])
    if trial != "d1":
        cmd.append("--converge")
    cmd.extend(["--points", files[-1]])
    if not args.check:
        dst.mkdir(parents=True)
        for f in files:
            (dst / f).write_bytes((root / f).read_bytes())
        t = time.monotonic()
        proc = subprocess.run(
            [args.binary, *cmd], check=False, capture_output=True, timeout=520, cwd=dst
        )
        (dst / "elapsed").write_text(f"{time.monotonic() - t:.6f}\n")
        (dst / "stdout").write_bytes(proc.stdout)
        (dst / "stderr").write_bytes(proc.stderr)
        proc.check_returncode()
    assert inp == {f: digest(dst / f) for f in files}
    s = stats((dst / "stdout").read_text())
    assert s["status"] == "verified" and s["stop"] == "none"
    assert s["work"] == sum(
        s[k + "_work"] for k in ("intake", "discovery", "replay", "write")
    )
    assert s["work"] <= int(cmd[8]) and s["peak_bytes"] <= int(cmd[9])
    assert s["bank_published"] and s["bank_bytes"] == (dst / "bank.txt").stat().st_size
    if "--carry" in cmd:
        assert s["carry_restores"] + s["carry_fallbacks"] == s["solves"] - 1
        assert s["carry_work"] <= s["discovery_work"]
    assert s.get("devex", 0) == int("--devex" in cmd)
    record = {
        "inputs": inp,
        "command": cmd,
        "binary": digest(args.binary),
        "stats": s,
        "bank": digest(dst / "bank.txt"),
    }
    if s["published"]:
        script = dst / "verify.l3"
        body = 'load(S,"source.pb");\ntopology_verify(S,"proof.txt",120000000000,4294967296,300000);\n'
        if not args.check:
            script.write_text(body)
        assert script.read_text() == body
        replay = subprocess.run(
            [args.binary, "--script-mode", "submission", "--script", script.name],
            cwd=dst,
            capture_output=True,
            check=True,
            timeout=360,
        )
        assert stats(replay.stdout.decode())["lower_bound"] == s["lower"]
        record["proof"] = digest(dst / "proof.txt")
        record["audit"] = audit(dst / "source.pb", dst / "proof.txt")
        assert record["audit"]["lower"] == s["lower"]
    else:
        assert s["prior"] == s["lower"] and not (dst / "proof.txt").exists()
    result = dst / "result.json"
    if not args.check:
        result.write_text(json.dumps(record, sort_keys=True, indent=2) + "\n")
    assert json.loads(result.read_text()) == record
    print(
        trial,
        mode,
        s["solves"],
        s["converged"],
        s["pivots"],
        s["work"],
        s["pack_n"] / s["pack_d"],
        s["lower"],
        flush=True,
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reach", type=Path)
    parser.add_argument("binary", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("trial", choices=TRIALS)
    parser.add_argument("modes", nargs="+", choices=ARMS)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    args.binary = args.binary.resolve(strict=True)
    for mode in args.modes:
        run(args, args.trial, mode)


if __name__ == "__main__":
    main()
