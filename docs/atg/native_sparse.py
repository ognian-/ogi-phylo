"""Audit native reference-relative chart responses against dense rows and whole witnesses."""

import argparse
import csv
import hashlib
import json
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def cases(archive):
    """Match the pinned cases and order of sparse_replay.py."""
    for cohort, names in (
        (
            "same-tree-drift-qualification.lvUGGl18/suite-v2",
            [f"d{i}/larch/cold" for i in range(1, 11)] + ["startmat/larch/cold"],
        ),
        ("20c-adaptive-comparison.i7hApPPB", ["adaptive/cold", "recovery/cold"]),
    ):
        for name in names:
            folder = archive / cohort / name
            pin = json.loads((folder / "PLAN.json").read_text())["source"]
            chart = json.loads((folder / "RESULT.json").read_text())["chart"]
            yield (
                name,
                archive / pin["path"].split("/ogi-phylo-results/")[1],
                pin,
                chart,
            )
    for name in (
        "merge-smoke",
        "raw-de-novo-union",
        "paired-de-novo-union",
        "full-original-graft-union",
        "historical-best-graft-source-union",
    ):
        folder = archive / "startmat-hamming-one.js9vnYuf" / name
        receipt = json.loads((folder / "FINAL.json").read_text())
        yield name, folder / "source.pb", receipt["source"], receipt["native_chart"]


def run(probe, log, source, mode):
    command = [
        probe,
        "--source",
        source,
        "--chart-relaxation",
        "off",
        "--chart-sparse-profiles",
        "on",
        "--map-work",
        "600000000000",
        "--chart-work",
        "600000000000",
        "--chart-bytes",
        str(6 << 30),
        "--role-bytes",
        str(1 << 30),
    ]
    if mode == "compare":
        command += ["--frontier-comparison", "on", "--comparison-work", "20000000000"]
    else:
        command += [
            "--cold-comparison",
            "off",
            "--output",
            log.with_suffix(".pb"),
            "--raw-bytes",
            str(1 << 30),
            "--output-bytes",
            str(1 << 30),
        ]
    with log.open("x") as stream:
        subprocess.run(command, stdout=stream, stderr=subprocess.STDOUT, check=True)
    records = {}
    for line in log.read_text().splitlines():
        tag, *fields = line.split()
        record = dict(field.split("=", 1) for field in fields)
        if tag == "repair_probe_chart":
            if record["label"] != "solve":
                continue
            tag = record["mode"]
        records[tag] = record
    print(f"{mode} done for {log.stem}", file=sys.stderr, flush=True)
    return records


def result(name, digest, chart, compared, witness):
    score = chart["chart_score"]
    a, b, w = compared["retained"], compared["cold_comparison"], witness["retained"]
    check = compared["repair_probe_frontier_compare"]
    whole = witness["repair_probe_whole"]
    if not (
        a["sparse_profiles"] == w["sparse_profiles"] == "1"
        and b["sparse_profiles"] == "0"
        and check["completed"] == check["equivalent"] == "1"
        and int(check["nodes"]) == int(a["nodes"]) - 1
        and whole["verified"] == witness["repair_probe_output"]["saved"] == "1"
        and int(whole["total"]) == score
        and all(
            row["optimal"] == row["completed"] == "1" and int(row["upper"]) == score
            for row in (a, b, w)
        )
        and all(
            a[k] == b[k] == w[k] == str(chart[k])
            for k in ("states", "combinations", "patterns")
        )
        and int(b["work"]) == chart["work"] - chart["materialization_work"]
        and a["work"] == w["work"]
    ):
        raise ValueError(
            f"{name} did not pass the dense, sparse and whole-witness checks"
        )
    return {
        "case": name,
        "total": score,
        "ua": whole["actual_ua"],
        "patterns": a["patterns"],
        "combinations": a["combinations"],
        "states": a["states"],
        "proper_nodes": check["nodes"],
        "compared_cells": check["profile_cells"],
        "sparse_products": a["sparse_join_products"],
        "dense_fallbacks": a["dense_join_products"],
        "sparse_visits": a["sparse_join_patterns"],
        "sparse_to_dense": a["sparse_to_dense"],
        "dense_to_sparse": a["dense_to_sparse"],
        "sparse_work": a["work"],
        "dense_work": b["work"],
        "sparse_profile_bytes": a["profile_bytes"],
        "dense_profile_bytes": b["profile_bytes"],
        "sparse_peak": a["owner_peak_bytes"],
        "dense_peak": b["owner_peak_bytes"],
        "sparse_ns": compared["repair_probe_timing"]["elapsed_ns"],
        "dense_ns": compared["repair_probe_compare"]["elapsed_ns"],
        "source_sha256": digest,
    }


def exterior_panels(fixture, archive):
    """Audit the numerical one-port prices in the independent exterior study."""
    from exterior_width import panels

    queries = {}
    rows = []
    panel_count = ports = cells = sealed = 0
    for _, data, truth in panels(archive):
        panel_count += 1
        for port in data["ports"]:
            ports += 1
            outside = port["exterior"]
            defaults = {
                s: old for row in outside for s, old, _ in row["sparse_changes"]
            }
            refs = {s: old for s, old, _ in port["coordinate_baselines"]}

            def expand(row, base, coordinates=defaults):
                updates = {s: new for s, _, new in row["sparse_changes"]}
                return tuple(updates.get(s, base[s]) for s in coordinates)

            right = [expand(row, defaults) for row in outside]
            offsets = [row["cost"] - outside[0]["cost"] for row in outside]
            for i, row in enumerate(port["inside"]):
                left = expand(row, refs)
                keys = []
                for masks in right:
                    packed = bytes(
                        sorted(16 * a + b for a, b in zip(left, masks, strict=True))
                    )
                    keys.append(queries.setdefault(packed, len(queries)))
                cells += len(keys)
                expected = None
                if truth is not None:
                    expected = truth[port["port"]][i]
                    sealed += len(keys)
                if not i and row["witness_price"] != data["baseline"]:
                    raise ValueError("inconsistent port baseline")
                if not i and expected is None:
                    expected = [r["witness_price"] for r in outside]
                rows.append((row["witness_price"], offsets, keys, expected))
    payload = b"".join(record + b"\0" for record in queries)
    run_result = subprocess.run(
        [fixture.resolve(), "--exterior-histograms"],
        input=payload,
        stdout=subprocess.PIPE,
        check=True,
    )
    gaps = list(map(int, run_result.stdout.splitlines()))
    if len(gaps) != len(queries) or any(
        gaps[i] != sum(not ((pair >> 4) & (pair & 15)) for pair in packed)
        for packed, i in queries.items()
    ):
        raise ValueError("native exterior toll differs from direct counting")
    for anchor, offsets, keys, expected in rows:
        prices = [
            anchor + offset + gaps[k] - gaps[keys[0]]
            for offset, k in zip(offsets, keys, strict=True)
        ]
        if expected is not None and prices != expected:
            raise ValueError("reconstructed prices differ from archive")
    print(
        f"{panel_count} panels, {ports} ports, {cells} cells, {sealed} sealed, {len(queries)} native stars"
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("probe", type=Path, nargs="?")
    parser.add_argument(
        "--exterior-fixture",
        type=Path,
        help="audit numerical panels using the chart repair test executable",
    )
    parser.add_argument(
        "--archive", type=Path, default=ROOT.parent / "ogi-phylo-results"
    )
    parser.add_argument(
        "--jobs", type=int, default=1, help="probe processes to run concurrently"
    )
    parser.add_argument(
        "--keep", type=Path, help="new directory for probe logs and whole trees"
    )
    args = parser.parse_args()
    if args.exterior_fixture:
        if args.probe:
            parser.error("run the two audits separately")
        exterior_panels(args.exterior_fixture, args.archive)
        return
    if not args.probe:
        parser.error("supply the repair probe or --exterior-fixture")
    with (
        tempfile.TemporaryDirectory() as tmp,
        ThreadPoolExecutor(max_workers=args.jobs) as pool,
    ):
        out = args.keep or Path(tmp)
        if args.keep:
            args.keep.mkdir()
        runs = []
        for name, path, pin, chart in cases(args.archive):
            digest = hashlib.sha256(path.read_bytes()).hexdigest()
            if digest != pin["sha256"] or not chart["exact"]:
                raise ValueError(
                    f"{name} is missing the pinned Source or its exact result"
                )
            calls = [
                pool.submit(
                    run,
                    args.probe.resolve(),
                    out / f"{name.split('/')[0]}-{mode}.log",
                    path,
                    mode,
                )
                for mode in ("compare", "witness")
            ]
            runs.append((name, digest, chart, calls))
        writer = None
        for name, digest, chart, calls in runs:
            row = result(name, digest, chart, *(call.result() for call in calls))
            if writer is None:
                writer = csv.DictWriter(
                    sys.stdout, list(row), delimiter="\t", lineterminator="\n"
                )
                writer.writeheader()
            writer.writerow(row)
            sys.stdout.flush()


if __name__ == "__main__":
    main()
