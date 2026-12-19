#!/usr/bin/env python3
"""Extract and independently check the certificate of every R21 public launch."""

import argparse
import csv
import hashlib
import json
from pathlib import Path
import shutil
import subprocess


def require(condition, context):
    if not condition:
        raise ValueError(context)


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def read_table(path, key="trial"):
    with path.open() as stream:
        rows = list(csv.DictReader(stream, delimiter="\t"))
    by_key = {row[key]: row for row in rows}
    require(rows and len(rows) == len(by_key), path)
    return by_key


def extract(checker, dest, launch, run, source, target):
    trial, panel, name = launch["trial"], launch["panel"], launch["case"]
    require(launch["mode"] == "public" and name == run["case"], trial)
    require(launch["founder_sha256"] == run["source_sha256"] == target["source_sha256"], trial)
    require(run["lower_owner"] == "certificate" and run["upper_owner"] == "witness.pb", trial)
    require(run["tree"] == run["upper"] and run["replay_rc"] == "0", trial)
    directory = Path(source["path"])
    require(digest(directory / "SHA256SUMS") == source["manifest_sha256"], trial)
    proof = directory / "solution/certificate"
    folder = dest / panel / name
    folder.mkdir(parents=True)
    for filename, field in (("source.pb", "witness_sha256"), ("proof.txt", "proof_sha256")):
        path = folder / filename
        shutil.copyfile(proof / filename, path)
        require(digest(path) == run[field], path)
    # Only the literal and the proof are present when the second verifier runs.
    command = [checker, "verify", "--certificate", folder, "--seconds", "1200",
               "--memory-mib", "8192", "--verify-work", "120000000000"]
    raw = subprocess.check_output(command, env={"LC_ALL": "C", "PATH": "/nonexistent"})
    receipt = json.loads(raw)
    require(receipt["verified"] and receipt["ua_available"], trial)
    for field in ("observations_sha256", "reference_sha256"):
        require(receipt[field] == target[field] == run[field], trial)
    require(receipt["proof_sha256"] == run["proof_sha256"], trial)
    require(receipt["source_sha256"] == run["witness_sha256"], trial)
    for field, column in (("lower_bound", "lower"), ("upper_bound", "tree"),
                          ("actual_ua", "UA"), ("gap", "gap")):
        require(receipt[field] == int(run[column]), trial)
    hit = int(run["tree"]) <= int(target["tree"]) and int(run["lower"]) >= int(target["lower"])
    require(run["both"] == ("PASS" if hit else "FAIL"), trial)
    (dest / f"{panel}-{name}.json").write_bytes(raw)
    return dict(case=name, panel=panel, trial=trial, version=receipt["proof_version"],
                lower=run["lower"], tree=run["tree"], UA=run["UA"], gap=run["gap"],
                both=run["both"], work=receipt["verify_work"], proof_sha256=run["proof_sha256"],
                witness_sha256=run["witness_sha256"])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("checker", type=Path)
    parser.add_argument("report", type=Path, help="frozen public report from benchmark-r20-release.sh")
    parser.add_argument("output", type=Path, help="new proof directory")
    args = parser.parse_args()
    checker = args.checker.resolve(strict=True)
    report = args.report.resolve(strict=True)
    dest = args.output.resolve()
    identity = digest(checker)
    subprocess.run(["sha256sum", "--quiet", "-c", "SHA256SUMS"], cwd=report, check=True)
    pins = Path(__file__).with_name("benchmark-r20-release.tsv")
    require(digest(report / pins.name) == digest(pins), pins)
    targets = read_table(pins, "case")
    launches = read_table(report / "launches.tsv")
    runs = read_table(report / "runs.tsv")
    inputs = read_table(report / "inputs.tsv")
    require(launches.keys() == runs.keys() == inputs.keys(), report)
    require(len({row["binary_sha256"] for row in runs.values()}) == 1, report)
    expected = {(panel, name) for panel in ("cold", "repeat") for name in targets}
    require(len(launches) == len(expected) and
            {(row["panel"], row["case"]) for row in launches.values()} == expected, report)
    dest.mkdir()
    with (dest / "replay.tsv").open("x") as stream:
        for index, (trial, launch) in enumerate(launches.items()):
            row = extract(checker, dest, launch, runs[trial], inputs[trial], targets[launch["case"]])
            if not index:
                writer = csv.DictWriter(stream, row, delimiter="\t", lineterminator="\n")
                writer.writeheader()
            writer.writerow(row)
            stream.flush()
    require(digest(checker) == identity, checker)
    (dest / "checker.sha256").write_text(f"{identity}  larch3\n")
    files = sorted(path for path in dest.rglob("*") if path.is_file())
    with (dest / "SHA256SUMS").open("x") as stream:
        for path in files:
            stream.write(f"{digest(path)}  {path.relative_to(dest)}\n")


if __name__ == "__main__":
    main()
