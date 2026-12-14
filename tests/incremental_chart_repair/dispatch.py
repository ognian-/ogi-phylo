"""Replay the adaptive chart policy on the 18 pinned Sources. No archive writes."""

import argparse
import csv
import hashlib
import itertools
import runpy
import statistics
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DATA = ROOT / "docs" / "atg"
MODES = ("off", "on", "auto")


def run(probe, source, mode, output=None, compare=False):
    command = [
        probe,
        "--source",
        source,
        "--chart-sparse-profiles",
        mode,
        "--chart-relaxation",
        "off",
        "--map-work",
        "600000000000",
        "--chart-work",
        "600000000000",
        "--chart-bytes",
        str(6 << 30),
        "--role-bytes",
        str(1 << 30),
    ]
    if compare:
        command += ["--frontier-comparison", "on", "--comparison-work", "20000000000"]
    else:
        command += ["--cold-comparison", "off"]
    if output:
        command += ["--output", output]
    rows = subprocess.run(
        command, check=True, capture_output=True, text=True
    ).stdout.splitlines()

    def fields(prefix):
        line = next(line for line in rows if line.startswith(prefix))
        return dict(x.split("=", 1) for x in line.split()[1:])

    x = fields("repair_probe_chart mode=retained label=solve ")
    if x["optimal"] != "1" or int(x["adaptive_profiles"]) != (mode == "auto"):
        raise ValueError(f"{source} incomplete or unexpected policy")
    if compare and fields("repair_probe_frontier_compare ")["equivalent"] != "1":
        raise ValueError(f"{source} frontier mismatch")
    if output and fields("repair_probe_whole ")["verified"] != "1":
        raise ValueError(f"{source} witness failed")
    return x, int(fields("repair_probe_timing ")["elapsed_ns"])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("probe", type=Path)
    parser.add_argument(
        "--archive", type=Path, default=ROOT.parent / "ogi-phylo-results"
    )
    parser.add_argument(
        "--timing",
        action="store_true",
        help="also measure six permutations of the three modes",
    )
    args = parser.parse_args()
    probe = args.probe.resolve()
    with (DATA / "native_sparse.tsv").open() as stream:
        controls = {r["case"]: r for r in csv.DictReader(stream, delimiter="\t")}
    sources = runpy.run_path(str(DATA / "native_sparse.py"))["cases"](args.archive)
    for name, path, _, _ in sources:
        ref = controls.pop(name)
        if hashlib.sha256(path.read_bytes()).hexdigest() != ref["source_sha256"]:
            raise ValueError(f"{name} input changed")
        base = name.split("/")[0]
        audit = base in ("d1", "d7", "d8", "d9")
        with tempfile.TemporaryDirectory() as tmp:
            witnesses = set()
            for mode in MODES if audit else ("auto",):
                output = Path(tmp) / f"{mode}.pb" if audit else None
                x, _ = run(probe, path, mode, output, compare=audit and mode == "auto")
                sparse = x["sparse_profiles"] == "1"
                policy = "sparse" if sparse else "dense"
                if not (
                    (mode == "auto" or sparse == (mode == "on"))
                    and x["upper"] == ref["total"]
                    and x["states"] == ref["states"]
                    and x["combinations"] == ref["combinations"]
                    and int(x["work"]) == int(ref[policy + "_work"]) + (mode == "auto")
                    and x["owner_peak_bytes"] == ref[policy + "_peak"]
                    and x["profile_bytes"] == ref[policy + "_profile_bytes"]
                ):
                    raise ValueError(f"{name} differs from its forced policy")
                if audit:
                    witnesses.add(hashlib.sha256(output.read_bytes()).digest())
            if audit and len(witnesses) != 1:
                raise ValueError(f"{name} emitted different witnesses")
        print(name, policy, x["upper"], x["work"], x["owner_peak_bytes"], flush=True)
        if args.timing and (audit or base == "d6"):
            times = {m: [] for m in MODES}
            for order in itertools.permutations(MODES):
                for m in order:
                    _, ns = run(probe, path, m)
                    times[m].append(ns / 1e6)
            print(
                "median ms",
                *(f"{m}={statistics.median(v):.3f}" for m, v in times.items()),
                flush=True,
            )
    if controls:
        raise ValueError("some controls were skipped")


if __name__ == "__main__":
    main()
