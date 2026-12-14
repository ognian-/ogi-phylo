"""Replay verified joint-run receipts and independently reconstruct the interval.

Use a trusted Larch3 executable. Only the data files are read from a run.
Each verification uses a new process, private copies and a generated script.
"""

import argparse
import hashlib
import json
import os
import re
import shutil
import stat
import subprocess
import sys
import tempfile
from contextlib import contextmanager
from pathlib import Path

SCOPE = "all_topologies"
SCORING = "unit_free_internal_fixed_reference_ua"
PINS = ("observations_sha256", "reference_sha256")
MAX_UINT = (1 << 64) - 1
READ_FLAGS = os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


@contextmanager
def directory(name, parent=None):
    """Keep the parent directory pinned while opening individual files."""
    fd = os.open(name, READ_FLAGS | os.O_DIRECTORY, dir_fd=parent)
    try:
        yield fd
    finally:
        os.close(fd)


def regular(parent, name):
    fd = os.open(name, READ_FLAGS, dir_fd=parent)
    if not stat.S_ISREG(os.fstat(fd).st_mode):
        os.close(fd)
        raise ValueError(f"{name} must be a regular file")
    return os.fdopen(fd, "rb")


def stage(parent, path, optional=False):
    """Hash precisely the bytes supplied to the subprocess."""
    try:
        source = regular(parent, path.name)
    except FileNotFoundError:
        if optional:
            return None
        raise
    digest = hashlib.sha256()
    with source, path.open("xb") as target:
        while chunk := source.read(1 << 20):
            target.write(chunk)
            digest.update(chunk)
    return digest.hexdigest()


def unique(pairs):
    result = {}
    for key, value in pairs:
        require(key not in result, f"duplicate field {key!r}")
        result[key] = value
    return result


def metadata(raw):
    def invalid(value):
        raise ValueError(f"invalid JSON number {value}")

    result = json.loads(raw, object_pairs_hook=unique, parse_constant=invalid)
    require(isinstance(result, dict), "expected a JSON object")
    return result


def identity(fields):
    result = tuple(fields[k] for k in PINS)
    for pin in result:
        require(
            isinstance(pin, str) and re.fullmatch("[0-9a-f]{64}", pin),
            "invalid observation or reference pin",
        )
    return result


def score(value):
    require(
        value is None or (type(value) is int and 0 <= value <= MAX_UINT),
        "expected a score or null",
    )
    return value


def proof_name(value):
    require(
        isinstance(value, str) and re.fullmatch("proof-[0-9]{6}", value),
        "invalid proof directory name",
    )
    return value


def records(run):
    with regular(run, "RESULT.json") as f:
        summary = metadata(f.read())
    require(summary["controller"] == "joint", "expected a joint run")
    names = summary["proofs"]
    require(isinstance(names, list), "expected a proof list")
    names = [proof_name(name) for name in names]
    require(len(names) == len(set(names)), "duplicate proof in RESULT.json")
    verified = {}
    attempts = set()
    with regular(run, "LEDGER.jsonl") as stream:
        for line in stream:
            entry = metadata(line)
            if entry["event"] != "proof":
                continue
            name = proof_name(entry["dir"])
            require(name not in attempts, f"repeated ledger entry for {name}")
            attempts.add(name)
            require(
                type(entry["verified"]) is bool, f"invalid verified flag for {name}"
            )
            if entry["verified"]:
                verified[name] = entry
    require(
        set(names) == verified.keys(),
        "verified proofs differ between RESULT.json and LEDGER.jsonl",
    )
    return summary, verified


def fields(path, command):
    # Match the native verifier's LF framing and exact three token blanks.
    # Python's generic splitlines and split accept additional separators.
    result = None
    with path.open("rb") as stream:
        for raw in stream:
            line = raw.removesuffix(b"\n").strip(b" \t\r")
            if not line.startswith(command) or line[
                len(command) : len(command) + 1
            ] not in (b" ", b"\t", b"\r"):
                continue
            tokens = re.split(rb"[ \t\r]+", line)
            if tokens[:2] == [command, b"S"]:
                require(result is None, f"multiple {command.decode()} headers for S")
                result = unique(
                    token.decode("ascii").split("=", 1) for token in tokens[2:]
                )
    require(result is not None, f"missing {command.decode()} header for S")
    return result


def native(folder, options, witness=False, census_work=None):
    args = "S,W" if witness else "S"
    command = b"topology_certify" if census_work is not None else b"topology_verify"
    script = 'load(S,"source.pb");\n'
    if witness:
        script += 'load(W,"witness.pb");\n'
    if census_work is not None:
        script += (
            f"topology_certify(S,{census_work},{options.bytes},{options.millis});\n"
        )
    else:
        script += f'topology_verify({args},"proof.txt",{options.work},{options.bytes},{options.millis});\n'
    (folder / "check.l3").write_text(script, encoding="ascii")
    output = folder / "output.txt"
    with output.open("wb") as stream:
        completed = subprocess.run(
            [options.larch3, "--script-mode", "submission", "--script", "check.l3"],
            cwd=folder,
            stdin=subprocess.DEVNULL,
            stdout=stream,
            stderr=subprocess.PIPE,
            timeout=30 + options.millis / 1000,
            check=False,
        )
    require(
        completed.returncode == 0,
        f"{command.decode()} failed in {folder.name}: {completed.stderr[:300]!r}",
    )
    result = fields(output, command)
    require(result["accepted"] == "1", f"{command.decode()} rejected {folder.name}")
    return result


def provenance(header):
    require(
        header["scope"] == SCOPE and header["scoring"] == SCORING,
        "unsupported proof scope or scoring",
    )
    require(header["identity_available"] == "1", "source identity unavailable")
    return identity(header)


def replay_proof(run, name, entry, pins, options):
    with directory(name, run) as owner, tempfile.TemporaryDirectory() as tmp:
        folder = Path(tmp) / name
        folder.mkdir()
        source = stage(owner, folder / "source.pb")
        witness = stage(owner, folder / "witness.pb", optional=True)
        proof = stage(owner, folder / "proof.txt")
        header = fields(folder / "proof.txt", b"topology_certify")
        require(provenance(header) == pins, f"wrong source identity in {name}")
        checked = native(folder, options, witness=witness is not None)
        require(
            checked["status"] == "verified" and checked["stop"] == "none",
            f"unresolved proof {name}",
        )
        for key in (
            "proof_version",
            "lower_available",
            "upper_available",
            "lower_bound",
            "upper_bound",
            "ua_available",
            "actual_ua",
            "globally_optimal",
        ):
            require(checked[key] == header[key], f"{name} replay disagrees with {key}")
        version = int(checked["proof_version"])
        if "version" in entry:
            require(
                score(entry["version"]) == version,
                f"{name} differs from the ledger's proof version",
            )
        details = {
            "dir": name,
            "proof_version": version,
            "source_file_sha256": source,
            "witness_file_sha256": witness,
            "proof_sha256": proof,
        }
        for side in ("lower", "upper"):
            key = side + "_bound"
            value = int(checked[key]) if checked[side + "_available"] == "1" else None
            require(
                score(entry[key]) == value, f"{name} differs from the ledger's {key}"
            )
            details[key] = value
        return details


def replay(options):
    with directory(options.run) as run, tempfile.TemporaryDirectory() as tmp:
        summary, verified = records(run)
        pins = identity(summary)
        root = Path(tmp)
        source = stage(run, root / "source.pb")
        checked = [
            replay_proof(run, name, verified[name], pins, options)
            for name in summary["proofs"]
        ]
        if not any(proof["source_file_sha256"] == source for proof in checked):
            # Imported proofs can certify the same samples on different trees.
            # In that case bind the run's source independently. Only the intake
            # digests are used, so try a modest work limit before the full one.
            initial = min(options.work, 100_000_000)
            census = native(root, options, census_work=initial)
            if census["identity_available"] != "1" and initial < options.work:
                census = native(root, options, census_work=options.work)
            require(provenance(census) == pins, "run source identity differs")

    lo = max(
        (x["lower_bound"] for x in checked if x["lower_bound"] is not None),
        default=None,
    )
    hi = min(
        (x["upper_bound"] for x in checked if x["upper_bound"] is not None),
        default=None,
    )
    gap = hi - lo if lo is not None and hi is not None else None
    require(gap is None or gap >= 0, "verified endpoints contradict each other")
    status = "unresolved" if gap is None else "optimal" if gap == 0 else "bounded"
    for key, value in (("lower_bound", lo), ("upper_bound", hi), ("gap", gap)):
        require(
            score(summary[key]) == value, f"RESULT.json disagrees with replayed {key}"
        )
    for side, endpoint in (("lower", lo), ("upper", hi)):
        if side + "_proof" in summary:
            owner = proof_name(summary[side + "_proof"])
            require(
                endpoint is not None
                and owner in verified
                and verified[owner][side + "_bound"] == endpoint,
                f"RESULT.json cites the wrong {side} proof",
            )
    require(summary["status"] == status, "RESULT.json disagrees with replayed status")
    require(
        summary["globally_optimal"] is (gap == 0),
        "RESULT.json disagrees with replayed optimality",
    )
    return {
        "status": status,
        "lower_bound": lo,
        "upper_bound": hi,
        "gap": gap,
        "globally_optimal": gap == 0,
        "proofs": len(checked),
        "scope": SCOPE,
        "scoring": SCORING,
        "observations_sha256": pins[0],
        "reference_sha256": pins[1],
        "source_file_sha256": source,
        "evidence": checked,
    }


def limit(value):
    value = int(value)
    if not 0 < value < MAX_UINT:
        raise argparse.ArgumentTypeError("expected a positive finite integer limit")
    return value


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run", type=Path, help="joint run directory")
    parser.add_argument("--larch3", default="larch3", help="trusted Larch3 executable")
    parser.add_argument(
        "--work", type=limit, default=120_000_000_000, help="work limit per replay"
    )
    parser.add_argument(
        "--bytes", type=limit, default=4 << 30, help="scratch bytes per replay"
    )
    parser.add_argument(
        "--millis", type=limit, default=120_000, help="milliseconds per replay"
    )
    options = parser.parse_args()
    binary = shutil.which(options.larch3)
    if not binary:
        parser.error("pass --larch3 with the path to a trusted executable")
    options.larch3 = str(Path(binary).resolve())
    try:
        print(json.dumps(replay(options), sort_keys=True))
    except (
        OSError,
        ValueError,
        KeyError,
        TypeError,
        OverflowError,
        RecursionError,
        subprocess.TimeoutExpired,
    ) as exc:
        print(f"joint replay failed: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
