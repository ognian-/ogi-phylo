"""Resample candidate points after restoring all ordinary rows of the v5 receipt."""

import argparse
import json
from pathlib import Path

import phase_points
import phase_points_complete
from phase_records import inputs, prior, require, sha, table


def resample(root, points, out, spec):
    name = spec["case"]
    origin = "complete" if name == "d1" else "feasible"
    prefix = points / origin
    archived = (prefix / f"{name}.json").read_bytes()
    meta = json.loads(archived)
    sites, base, hybrid, kind = phase_points.basis(root, spec)
    ordinary = phase_points_complete.augment(root, spec, hybrid)
    full = hybrid | ordinary
    lower = int(spec["lower"])
    seeds = list(map(phase_points.decode, meta["points"]))
    initial = phase_points.checked(sites, full, base, lower, seeds)
    require(
        kind == "stored-v5"
        and meta["case"] == name
        and meta["receipt"] == spec["lower_proof_sha256"]
        and meta["rows"] == len(full)
        and meta["ordinary"] == len(ordinary)
        and meta["file_sha256"] == sha(initial)
        and initial == (prefix / f"{name}.txt").read_bytes(),
        "restored input",
    )
    panel, seen = [], set()
    for point in phase_points.orbit(full, seeds[0], 75211 + int(name[1:]), 128):
        key = frozenset((k, v) for k, v in point.items() if isinstance(k, int))
        if key in seen:
            continue
        seen.add(key)
        panel.append(point)
        if len(panel) == 16:
            break
    wire = phase_points.checked(sites, full, base, lower, panel)
    require(wire.splitlines()[1] == initial.splitlines()[1], "seed missing")
    (out / f"{name}.txt").write_bytes(wire)
    record = {
        "case": name,
        "hybrid": len(hybrid),
        "ordinary": len(ordinary),
        "combined": len(full),
        "count": len(panel),
        "prior_missing_min": min(meta["missed"]),
        "prior_missing_max": max(meta["missed"]),
        "source": origin,
        "source_sha256": sha(archived),
        "restored": sha(wire),
    }
    print(record, flush=True)
    return record


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("points", type=Path)
    cli.add_argument("out", type=Path)
    args = cli.parse_args()
    args.out.mkdir(parents=True)
    data = [
        resample(args.archive, args.points, args.out, spec)
        for spec in inputs(args.archive)
        if spec["case"] in prior.COLD
    ]
    table(args.out / "inputs.tsv", data)
