"""Reproduce the 11 native widening trials and check incremental row reuse."""

import argparse
import csv
import json
import subprocess
import sys
from pathlib import Path

import diverge_records as audit
from flow_records import SCRIPT, STABLE, STABLE_PIN, parse, read, require, sha


def run(binary, command, folder, name):
    process = subprocess.run(
        [binary, *command], cwd=folder, capture_output=True, timeout=540, check=False
    )
    (folder / f"{name}stdout").write_bytes(process.stdout)
    (folder / f"{name}stderr").write_bytes(process.stderr)
    require(process.returncode == 0, (folder, process.stderr[:200]))


def report(path):
    tag, *items = (path / "stdout").read_text().split()
    values = dict(x.split("=", 1) for x in items)
    require(
        tag == "widen"
        and len(values) == len(items)
        and values["status"] == "verified"
        and values["stop"] == "none"
        and values["published"] in ("0", "1"),
        path,
    )
    require(
        int(values["work"])
        == sum(
            int(values[f"{x}_work"]) for x in ("intake", "discovery", "replay", "write")
        ),
        "meter reconciliation",
    )
    return values


def compare(archive, output, binary):
    controls = archive / audit.ROOT
    read(archive / STABLE, STABLE_PIN)
    data = read(controls / "records/inputs.json", audit.RUN_PIN)
    pins = json.loads(data)
    for spec in audit.lines(archive):
        case = spec["case"]
        if case not in audit.OPEN:
            continue
        for phase in ["native", *(["cold"] if case in audit.COLD else [])]:
            tag = f"{phase}/{case}"
            original = controls / tag
            folder = output / tag
            if phase == "native":
                premise = archive / spec["lower_owner"] / "proof.txt"
                digest = spec["lower_proof_sha256"]
            else:
                owner, digest = audit.COLD[case]
                premise = archive / owner / "certify.stdout"
            read(premise, digest)
            source = read(original / "source.pb", spec["lower_source_file_sha256"])
            read(original / "stdout", pins[tag + "/stdout"])
            if binary:
                folder.mkdir(parents=True)
                (folder / "source.pb").write_bytes(source)
                args = ["joint", "--widen", "source.pb", str(premise), "proof.txt"]
                args += list(
                    map(str, (*audit.LIMITS[phase], 120000000000, 4294967296, 480000))
                )
                run(binary, args, folder, "")
                if (folder / "proof.txt").exists():
                    (folder / "verify.l3").write_text(SCRIPT)
                    run(
                        archive / STABLE,
                        ["--script-mode", "submission", "--script", "verify.l3"],
                        folder,
                        "verify.",
                    )
            require((folder / "source.pb").read_bytes() == source, tag)
            before, after = report(original), report(folder)
            ignore = {"work", "discovery_work", "peak_bytes"}
            require(
                {k: v for k, v in before.items() if k not in ignore}
                == {k: v for k, v in after.items() if k not in ignore},
                tag + " behavior changed",
            )
            proof = folder / "proof.txt"
            require(proof.exists() == (after["published"] == "1"), tag)
            if proof.exists():
                digest = sha(read(proof, pins[tag + "/proof.txt"]))
                v = parse((folder / "verify.stdout").read_text(), "topology_verify")
                require(
                    (v["status"], v["accepted"], v["lower_bound"], v["proof_version"])
                    == ("verified", "1", after["lower"], "5"),
                    tag,
                )
            else:
                digest = ""
            yield {
                "case": case,
                "phase": phase,
                "lower": after["lower"],
                "published": after["published"],
                "full": int(before["work"]),
                "incremental": int(after["work"]),
                "saved": int(before["work"]) - int(after["work"]),
                "full_bytes": int(before["peak_bytes"]),
                "incremental_bytes": int(after["peak_bytes"]),
                "proof_sha256": digest,
            }


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument(
        "output",
        type=Path,
        help="existing reuse folder, or new directory with --binary",
    )
    cli.add_argument(
        "--binary", type=Path, help="regenerate from the original frozen premises"
    )
    args = cli.parse_args()
    rows = list(
        compare(
            args.archive.resolve(),
            args.output.resolve(),
            args.binary.resolve() if args.binary else None,
        )
    )
    writer = csv.DictWriter(
        sys.stdout, fieldnames=list(rows[0]), delimiter="\t", lineterminator="\n"
    )
    writer.writeheader()
    writer.writerows(rows)
