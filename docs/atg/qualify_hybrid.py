"""Stage and replay mixed certificates against the d-series research archive."""

import argparse
import concurrent.futures
import csv
import hashlib
import json
import shutil
import subprocess
from fractions import Fraction
from pathlib import Path
from time import monotonic

from native_hybrid import attach

HERE = Path(__file__).resolve().parent
ARCHIVE = HERE.parents[2] / "ogi-phylo-results"
PANEL = ARCHIVE / "topology-native-port.XbBPZMJT" / "panel-private-qualified"
SERIES = ARCHIVE / "atg-d-series.LJznLdHb"
CASES = {
    # Case, packing, independent prime, residual, expected native lower.
    "d4-width": ("d4", "width", 3, "1/3", 11004),
    "d1": ("d1", None, 2, "0", 10996),
    "d3": ("d3", None, 3, "13/1371", 7858),
    "d4": ("d4", "final", 2, "1/12", 10961),
    "d4-third": ("d4", "d4.3", 2, "53/120", 10957),
    "d4-fourth": ("d4", "d4.4", 2, "169/862", 10959),
    "d4-original": ("d4", None, 5, "0", 10663),
    "d2": ("d2", None, 2, "0", 490),
    "d6": ("d6", None, 2, "0", 839),
    "d7": ("d7", None, 2, "0", 4205),
    "d8": ("d8", None, 2, "0", 2212),
    "d10": ("d10", None, 2, "0", 604),
}


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def stage(binary, root, name):
    d, alternate, prime, residue, expected = CASES[name]
    out = root / name
    out.mkdir(parents=True)
    if alternate == "width":
        # Regenerate the partition from the archived DAG, with no supplied
        # search plan, external tree, or access to the mixed proof.
        base = out / "automatic"
        base.mkdir()
        shutil.copyfile(PANEL / d / "source.pb", base / "source.pb")
        (base / "certify.l3").write_text(
            'load(S,"source.pb");\ntopology_certify(S,12000000000,1073741824,240000);\n'
        )
        with (base / "certify.stdout").open("wb") as stream:
            subprocess.run(
                [binary, "--script-mode", "submission", "--script", "certify.l3"],
                cwd=base,
                stdout=stream,
                timeout=300,
                check=True,
            )
        proposal = HERE / "d4-width.json"
    elif alternate:
        base = SERIES / "combined" / d
        proposal = SERIES / "extension" / (alternate + ".json")
    else:
        base = PANEL / d
        proposal = HERE / "hybrid.json"
    shutil.copyfile(base / "source.pb", out / "source.pb")
    prefix = 'load(S,"source.pb");\n'
    objs = "S"
    if alternate and alternate != "width":
        shutil.copyfile(base / "witness.pb", out / "witness.pb")
        prefix += 'load(W,"witness.pb");\n'
        objs += ",W"
    prefix += f'topology_verify({objs},"proof.txt",120000000000,4294967296,240000);\n'
    (out / "verify.l3").write_text(prefix)
    proof = json.loads(proposal.read_text())[d]
    raw = (base / "certify.stdout").read_text()
    (h,) = [
        dict(t.split("=", 1) for t in s.split()[2:])
        for s in raw.splitlines()
        if s.startswith("topology_certify S ")
    ]
    if alternate == "width" and int(h["lower_bound"]) != 10920:
        raise RuntimeError(
            f"unexpected d4 structural search, lower={h['lower_bound']} stop={h['stop']}"
        )
    extended = attach(raw, proof, prime, Fraction(residue))
    (out / "proof.txt").write_text(extended)
    return {
        "case": name,
        "base": int(h["lower_bound"]),
        "objective": proof["total"],
        "prime": prime,
        "extra": residue,
        "expected": expected,
        "upper": int(h["upper_bound"]),
        "receipt_sha256": digest(out / "proof.txt"),
    }


def run(binary, root, name):
    row = stage(binary, root, name)
    out = root / name
    start = monotonic()
    proc = subprocess.run(
        [binary, "--script-mode", "submission", "--script", "verify.l3"],
        cwd=out,
        capture_output=True,
        text=True,
        timeout=300,
        check=False,
    )
    (out / "stdout").write_text(proc.stdout)
    (out / "stderr").write_text(proc.stderr)
    seconds = round(monotonic() - start, 3)
    (result,) = [
        dict(t.split("=", 1) for t in s.split()[2:])
        for s in proc.stdout.splitlines()
        if s.startswith("topology_verify S ")
    ]
    if (
        proc.returncode
        or result["status"] != "verified"
        or result["accepted"] != "1"
        or result["proof_version"] != "5"
        or int(result["lower_bound"]) != row["expected"]
        or int(result["upper_bound"]) != row["upper"]
        or result["actual_ua"] != "0"
    ):
        raise RuntimeError(f"{name} {result} {proc.stderr[:500]}")
    row.update(seconds=seconds, work=result["work"], peak_bytes=result["peak_bytes"])
    print(name, row["expected"], row["upper"], seconds, flush=True)
    return row


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--jobs", type=int, default=1)
    parser.add_argument("--case", action="append", choices=CASES)
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    (args.out / "binary.sha256").write_text(digest(args.binary) + "\n")
    with concurrent.futures.ThreadPoolExecutor(args.jobs) as pool:
        rows = list(
            pool.map(
                lambda name: run(args.binary.resolve(), args.out, name),
                args.case or CASES,
            )
        )
    with (args.out / "results.tsv").open("w") as stream:
        writer = csv.DictWriter(
            stream, fieldnames=rows[0], delimiter="\t", lineterminator="\n"
        )
        writer.writeheader()
        writer.writerows(rows)
