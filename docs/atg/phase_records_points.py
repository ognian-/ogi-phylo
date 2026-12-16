"""Reconstruct the archived advisory points and generate held and scrambled controls."""

import argparse
import json
from pathlib import Path
from random import Random

import phase_points
from phase_records import inputs, prior, require, sha, table


def permute(raw, seed):
    """Apply one common permutation on the coordinates ever used by the point set."""
    header, *body = raw.decode("ascii").splitlines()
    label, n, d = header.split()
    points = [list(map(int, p.split())) for p in body]
    require(
        label == "POINTS1"
        and len(points) == int(n)
        and all(len(p) == int(d) for p in points),
        "dimensions",
    )
    active = [j for j, c in enumerate(zip(*points, strict=True)) if any(c)]
    columns = active.copy()
    Random(seed).shuffle(columns)
    trials = []
    for p in points:
        q = p.copy()
        for i, j in zip(active, columns, strict=True):
            q[i] = p[j]
        trials.append(" ".join(map(str, q)))
    return ("\n".join([header, *trials]) + "\n").encode()


def setup(root, points, out, spec):
    name = spec["case"]
    meta = json.loads((points / f"{name}.json").read_bytes())
    sites, base, rows, kind = phase_points.basis(root, spec)
    panel = list(map(phase_points.decode, meta["points"]))
    lower = int(spec["lower"])
    expected = phase_points.checked(sites, rows, base, lower, panel)
    require(
        expected == (points / f"{name}.txt").read_bytes()
        and meta["file_sha256"] == sha(expected)
        and meta["receipt"] == spec["lower_proof_sha256"]
        and meta["case"] == name
        and meta["lower"] == lower
        and meta["kind"] == kind
        and meta["count"] == len(panel) == 16,
        "point archive mismatch",
    )
    (out / f"{name}.txt").write_bytes(expected)
    summary = {
        "case": name,
        "basis": kind,
        "rows": len(rows),
        "sites": sites,
        "objective": lower,
        "provided": len(panel),
        "training": sha(expected),
        "held": "",
        "shuffled": "",
    }
    if name in prior.COLD:
        index = int(name[1:])
        fresh = list(phase_points.orbit(rows, panel[0], 47852 + index, 17))[1:]
        held = phase_points.checked(sites, rows, base, lower, fresh)
        require(
            not (set(expected.splitlines()[1:]) & set(held.splitlines()[1:])),
            "duplicate held point",
        )
        null = permute(expected, 776102 + index)
        require(null != expected, "ineffective permutation")
        (out / f"held-{name}.txt").write_bytes(held)
        (out / f"shuffled-{name}.txt").write_bytes(null)
        summary.update(held=sha(held), shuffled=sha(null))
    print(name, summary, flush=True)
    return summary


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("points", type=Path)
    cli.add_argument("out", type=Path)
    args = cli.parse_args()
    args.out.mkdir(parents=True)
    data = [
        setup(args.archive, args.points, args.out, s)
        for s in inputs(args.archive)
        if s["case"] in prior.OPEN
    ]
    table(args.out / "inputs.tsv", data)
